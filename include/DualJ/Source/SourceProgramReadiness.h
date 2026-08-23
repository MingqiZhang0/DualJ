#ifndef DUALJ_SOURCE_SOURCEPROGRAMREADINESS_H
#define DUALJ_SOURCE_SOURCEPROGRAMREADINESS_H

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "DualJ/Source/CallableInvocation.h"
#include "DualJ/Source/SourceCallableContractFormation.h"
#include "DualJ/Source/SourceNominalConstruction.h"

namespace dualj::source {

// Step 238 + Step 238-A program layer. This header implements the whole-source
// program semantic gate:
//
//   compilation-unit check status (reason-aggregated, reachability-blind)
//   entry selection / resolution / eligibility (selection is a tool/product
//     fact; downstream identity is CallableSymbolId only)
//   resolved-identity call graph + reachability + semantic closure
//   execution readiness against an execution-capability authority
//
// The program layer consumes existing artifacts only: parse/lexical/result
// diagnostics, formation records, and the applied-call evidence recorded by
// the Step 236 call path. It never re-parses, never re-resolves names, and
// never treats a contract as an executable implementation.

// ---------------------------------------------------------------------------
// Program-analysis-instance provenance (Step 238-B)
// ---------------------------------------------------------------------------

// Opaque, process-local, non-semantic provenance token. It answers exactly
// one question: do these program-layer artifacts come from the same
// SourceProgramSemanticAnalysis lineage. It is NOT a CallableSymbolId, a
// compilation-unit id, a source hash, a program fingerprint, a
// serialization id, or a user-visible id, and it carries no ordering and no
// persistent meaning. It never participates in source validity,
// diagnostics, entry selection, call graphs, contracts, or any semantic
// equality: two independent analyses of the same source are semantically
// identical but provenance-distinct, and a copy/move of one analysis
// preserves its lineage. It is an in-process artifact-pairing guard, not a
// security token.
class ProgramAnalysisInstanceId {
public:
  // The unissued/default token. An unissued token never establishes a
  // provenance match, not even against another unissued token.
  constexpr ProgramAnalysisInstanceId() = default;

  [[nodiscard]] constexpr bool issued() const { return value_ != 0; }

  friend constexpr bool operator==(ProgramAnalysisInstanceId,
                                   ProgramAnalysisInstanceId) = default;

private:
  friend ProgramAnalysisInstanceId issueProgramAnalysisInstanceId();

  constexpr explicit ProgramAnalysisInstanceId(std::uint64_t value)
      : value_(value) {}

  std::uint64_t value_ = 0;
};

// Issues a fresh provenance token. Called exactly once per fresh
// SourceProgramSemanticAnalysis by the canonical analysis factory; never
// called by readiness, entry selection, or any future preparation (those
// copy the analysis token). Thread-safe issuance; never silently reuses a
// live token.
[[nodiscard]] ProgramAnalysisInstanceId issueProgramAnalysisInstanceId();

// The canonical provenance comparison seam. Fails closed: an unissued token
// never matches anything, including another unissued token. This compares
// provenance only; it re-checks no readiness semantics, and a match is a
// necessary pairing condition, never an authorization.
[[nodiscard]] constexpr bool
isProgramAnalysisProvenanceMatch(ProgramAnalysisInstanceId lhs,
                                 ProgramAnalysisInstanceId rhs) {
  return lhs.issued() && lhs == rhs;
}

namespace detail {

// INTERNAL issuance transition primitive (Step 238-B1). Claims one value
// from a monotone issuance counter without ever publishing 0 or wrapping
// into the previously issued range: the exhausted sentinel UINT64_MAX is
// detected BEFORE any state mutation, so the counter's final state is the
// sentinel itself and 0 is unreachable from every transition. Returns the
// claimed raw value, or std::nullopt once the counter is exhausted (a
// sticky state: every later call also returns std::nullopt).
//
// This operates on raw counters only — it cannot forge
// ProgramAnalysisInstanceId tokens. It exists as a separate primitive so
// boundary tests exercise the exact production transition. The
// linearization point of one claim is its successful compare_exchange.
[[nodiscard]] inline std::optional<std::uint64_t>
tryClaimProgramAnalysisIssuanceValue(std::atomic<std::uint64_t> &next) {
  auto current = next.load(std::memory_order_relaxed);
  for (;;) {
    if (current == 0 || current == UINT64_MAX)
      return std::nullopt;
    if (next.compare_exchange_weak(current, current + 1,
                                   std::memory_order_relaxed,
                                   std::memory_order_relaxed))
      return current;
  }
}

} // namespace detail

// ---------------------------------------------------------------------------
// Compilation-unit check status (Step 238-A section 8)
// ---------------------------------------------------------------------------

enum class CompilationUnitCheckStatus : std::uint8_t {
  // Every declaration in the unit was fully verified: no source contradiction
  // and no recognized-but-unimplemented semantic capability anywhere.
  Valid,
  // The source contradicts frozen semantics somewhere in the unit. Unit-wide
  // and reachability-blind: an unreachable broken function still invalidates.
  Invalid,
  // No source contradiction was found, but the compiler recognizes a semantic
  // structure it cannot currently certify. This is NOT a Valid certificate.
  AnalysisUnavailable,
};

// Typed program-level disposition of one existing diagnostic. Program
// aggregation classifies diagnostic reasons; it never re-states them.
enum class SourceProgramDiagnosticDisposition : std::uint8_t {
  // The source contradicts frozen language semantics (a real defect).
  SourceInvalid,
  // The semantics are recognized but the compiler cannot currently certify
  // them (a capability boundary, never a Valid certificate).
  SemanticAnalysisUnavailable,
};

// Exhaustive classification of every existing diagnostic family. The switches
// deliberately have no default case: a future diagnostic kind that is not
// explicitly classified fails to compile cleanly (-Wswitch), which is the
// no-default-to-valid certificate required by the Step 238 mission.
[[nodiscard]] SourceProgramDiagnosticDisposition
classifySourceProgramDiagnostic(SourceSyntaxDiagnosticKind kind);
[[nodiscard]] SourceProgramDiagnosticDisposition
classifySourceProgramDiagnostic(SourceLexicalDiagnosticKind kind);
[[nodiscard]] SourceProgramDiagnosticDisposition
classifySourceProgramDiagnostic(SourceDiagnosticKind kind);
[[nodiscard]] SourceProgramDiagnosticDisposition
classifySourceProgramDiagnostic(SourceContractFormationDiagnosticKind kind);
[[nodiscard]] SourceProgramDiagnosticDisposition
classifySourceProgramDiagnostic(SourceNominalFormationDiagnosticKind kind);

// ---------------------------------------------------------------------------
// Program call graph evidence
// ---------------------------------------------------------------------------

// One resolved call dependency. The caller is a source-defined callable
// identity; the callee is the resolved identity recorded by the Step 236
// applied-call evidence (internal CallableSymbolId or external
// ExternalCallableId). Edges are recorded only for calls that were actually
// resolved and applied during whole-program result analysis; nothing here is
// recovered from spelling or AST scans.
struct SourceProgramCallEdge {
  CallableSymbolId caller;
  ResolvedCallableIdentity callee;
  SourceSpan span;
};

// Whole-program semantic analysis: the existing per-function authorities plus
// the derived program-layer facts (unit check status and the resolved call
// graph). Engine and entry selection are deliberately NOT inputs here: the
// same source yields the same semantic analysis under every tool mode.
//
// N1.5.1 third pass: this is a closed invariant-bearing value type, NOT a
// public aggregate. The provenance pairing law
//
//   matching issued provenance => same SourceProgramSemanticAnalysis lineage
//
// is sound only if every semantic fact covered by the lineage is immutable
// after issuance (adversaries G1/G2/G3: a copied-and-premise-mutated
// analysis otherwise obtains authentic certificates from the mutated
// premises under the SAME token). The canonical factory is the ONLY
// construction authority; copies/moves preserve every fact and the
// provenance token; callers observe through const accessors and cannot
// mutate the premises. No fresh token is minted on copy: the model is
// "copy of an immutable semantic snapshot -> same provenance".
class SourceProgramSemanticAnalysis {
public:
  // The per-function authorities (type context, formation, program
  // results). Const: the pipeline's outputs are immutable lineage facts.
  [[nodiscard]] const SourceProgramContractAnalysis &analysis() const {
    return analysis_;
  }
  [[nodiscard]] CompilationUnitCheckStatus unitStatus() const {
    return unitStatus_;
  }
  // Provenance of THIS analysis lineage, issued once by the canonical
  // factory. Copies/moves preserve it; re-analyzing the same source
  // issues a fresh one.
  [[nodiscard]] ProgramAnalysisInstanceId instanceId() const {
    return instanceId_;
  }
  // Deterministic order: callable declaration preorder, then applied-call
  // recording order within each function.
  [[nodiscard]] std::span<const SourceProgramCallEdge> callEdges() const {
    return callEdges_;
  }
  // Step 240: the SAME parse and nominal-construction resolution artifacts
  // the pipeline consumed (immutable, shared, provenance-tied to this
  // lineage). Execution preparation projects authoritative facts from
  // these retained artifacts; it never re-parses, never re-resolves names,
  // and never re-derives semantics.
  [[nodiscard]] const std::shared_ptr<const SourceParseResult> &
  parsed() const {
    return parsed_;
  }
  [[nodiscard]] const std::shared_ptr<const SourceNominalConstructionResolution> &
  constructions() const {
    return constructions_;
  }
  // N1.5.1 second pass: the canonical external callable declarations this
  // analysis lineage resolved against, COPIED from the semantic
  // authorities at factory time. Runtime preparation joins host
  // IMPLEMENTATION bindings by ExternalCallableId and validates them
  // against these retained contracts — a runtime binding never becomes a
  // second contract authority. Legacy SourceKnownCallable adapters are
  // canonicalized ONLY inside the resolver; they are not retained here,
  // so legacy-minted identities fail closed at the host join.
  [[nodiscard]] std::span<const SourceCanonicalCallableDeclaration>
  externalDeclarations() const {
    return externalDeclarations_;
  }

  [[nodiscard]] const SourceCallableContractFormationRecord *
  findFormationRecord(CallableSymbolId symbol) const;
  // The result analysis of the function whose declaration produced the given
  // symbol, or nullptr when no such function exists (for example a selection
  // symbol that does not belong to this unit).
  [[nodiscard]] const SourceFunctionResultAnalysis *
  findFunctionAnalysis(CallableSymbolId symbol) const;
  // True when the symbol's function-symbol declaration lives in the program
  // root scope (Step 233 lexical evidence; never a spelling test).
  [[nodiscard]] bool isRootLevelCallable(CallableSymbolId symbol) const;

  SourceProgramSemanticAnalysis(const SourceProgramSemanticAnalysis &) =
      default;
  SourceProgramSemanticAnalysis &
  operator=(const SourceProgramSemanticAnalysis &) = default;
  SourceProgramSemanticAnalysis(SourceProgramSemanticAnalysis &&) = default;
  SourceProgramSemanticAnalysis &
  operator=(SourceProgramSemanticAnalysis &&) = default;

private:
  friend SourceProgramSemanticAnalysis analyzeDualJSourceProgramSemantics(
      std::string_view source, const SourceSemanticAuthorities &authorities,
      std::span<const std::pair<CallableSymbolId,
                                semantics::CanonicalCallableContract>>
          declaredContracts);

  SourceProgramSemanticAnalysis(
      SourceProgramContractAnalysis analysis,
      CompilationUnitCheckStatus unitStatus,
      ProgramAnalysisInstanceId instanceId,
      std::vector<SourceProgramCallEdge> callEdges,
      std::shared_ptr<const SourceParseResult> parsed,
      std::shared_ptr<const SourceNominalConstructionResolution>
          constructions,
      std::vector<SourceCanonicalCallableDeclaration> externalDeclarations)
      : analysis_(std::move(analysis)), unitStatus_(unitStatus),
        instanceId_(instanceId), callEdges_(std::move(callEdges)),
        parsed_(std::move(parsed)), constructions_(std::move(constructions)),
        externalDeclarations_(std::move(externalDeclarations)) {}

  SourceProgramContractAnalysis analysis_;
  CompilationUnitCheckStatus unitStatus_ = CompilationUnitCheckStatus::Valid;
  ProgramAnalysisInstanceId instanceId_;
  std::vector<SourceProgramCallEdge> callEdges_;
  std::shared_ptr<const SourceParseResult> parsed_;
  std::shared_ptr<const SourceNominalConstructionResolution> constructions_;
  std::vector<SourceCanonicalCallableDeclaration> externalDeclarations_;
};

// Runs the existing program pipeline (parse, nominal type formation,
// lexical resolution, contract formation, whole-program result analysis)
// and derives the compilation-unit check status plus the resolved-
// identity call graph. No entry selection and no execution engine
// participate. Every analysis owns a fresh process-unique semantic
// identity domain (see analyzeDualJSourceProgram).
[[nodiscard]] SourceProgramSemanticAnalysis analyzeDualJSourceProgramSemantics(
    std::string_view source, const SourceSemanticAuthorities &authorities,
    std::span<const std::pair<CallableSymbolId,
                              semantics::CanonicalCallableContract>>
        declaredContracts = {});

// Derives the unit check status from the typed diagnostic reasons of every
// existing analysis stream. Invalid dominates AnalysisUnavailable.
[[nodiscard]] CompilationUnitCheckStatus deriveCompilationUnitCheckStatus(
    const SourceProgramContractAnalysis &analysis);

// ---------------------------------------------------------------------------
// Reachability
// ---------------------------------------------------------------------------

// The least reachable set of a selected entry under the resolved call edges.
// Output vectors are sorted by identity value: deterministic regardless of
// edge order. Traversal is iterative over a visited set, so self-edges and
// cycles terminate; no call paths are stored.
struct SourceProgramReachability {
  std::vector<CallableSymbolId> reachableInternal;
  std::vector<ExternalCallableId> reachableExternal;
};

[[nodiscard]] SourceProgramReachability computeProgramReachability(
    CallableSymbolId entry, std::span<const SourceProgramCallEdge> edges);

// ---------------------------------------------------------------------------
// Entry selection (Step 238-A section 5)
// ---------------------------------------------------------------------------

// Entry-ness is a tool/product selection fact, never a callable-intrinsic
// property. The request is typed: a raw CLI string never reaches this layer.
enum class SourceEntrySelectionRequestKind : std::uint8_t {
  // No entry selected: the unit may still be Valid (a library unit).
  None,
  // An already-resolved explicit selection (future CLI --entry resolution
  // happens in the tool layer and hands over a CallableSymbolId).
  ExplicitSymbol,
  // TOOL DEFAULT POLICY: select the root-level function whose ordinary
  // lexical name is "main" and resolve it through ordinary Step 233
  // declaration evidence. The spelling is confined to this policy; once
  // resolved, all downstream logic uses CallableSymbolId only.
  DefaultRootMain,
};

struct SourceEntrySelectionRequest {
  SourceEntrySelectionRequestKind kind = SourceEntrySelectionRequestKind::None;
  std::optional<CallableSymbolId> symbol;

  [[nodiscard]] static SourceEntrySelectionRequest none() { return {}; }
  [[nodiscard]] static SourceEntrySelectionRequest
  explicitSymbol(CallableSymbolId symbol) {
    return {SourceEntrySelectionRequestKind::ExplicitSymbol, symbol};
  }
  [[nodiscard]] static SourceEntrySelectionRequest defaultRootMain() {
    return {SourceEntrySelectionRequestKind::DefaultRootMain, std::nullopt};
  }
};

enum class SourceEntryResolutionKind : std::uint8_t {
  NoSelection,
  // The selection request resolved to no callable of this unit. This is a
  // NotExecutable fact, never a source UnknownCallable diagnostic.
  SelectionNotFound,
  Selected,
};

struct SourceEntryResolution {
  SourceEntryResolutionKind kind = SourceEntryResolutionKind::NoSelection;
  std::optional<CallableSymbolId> symbol;
};

// Resolves a selection request against the program. DefaultRootMain inspects
// root-level Step 233 declarations only; a nested or shadowed spelling is a
// different declaration and never a candidate. NoSelection never falls back
// to the first function.
[[nodiscard]] SourceEntryResolution resolveProgramEntry(
    const SourceProgramSemanticAnalysis &program,
    const SourceEntrySelectionRequest &request);

// ---------------------------------------------------------------------------
// Entry eligibility (Step 238-A section 6)
// ---------------------------------------------------------------------------

// Typed eligibility failure reasons, reported in the fixed check order below.
enum class SourceEntryEligibilityFailure : std::uint8_t {
  // The selected callable is not a program-root-level declaration.
  NotRootLevel,
  // A capture-candidate use is owned by the selected callable. Current
  // root-level structure cannot produce this; the check never defaults to
  // capture-free on missing evidence.
  CapturedEntry,
  // The selected callable has source parameters. No argc/argv/environment
  // injection authority exists.
  HasSourceParameters,
  // The result expectation provenance is not Explicit (Step 223 6D: a real
  // boundary requires an explicit return declaration).
  ExplicitReturnRequired,
  // The declared result is not accepted by the sealed termination contract
  // (v0 implemented minimum: Unit; Never is reserved but not represented).
  UnsupportedTerminationResult,
  // The canonical contract is not Complete, so entry facts cannot be
  // certified from it.
  ContractIncomplete,
  // A normal result would be Borrowed; the program boundary has no
  // caller-retained root to borrow from.
  BorrowedEntryResult,
};

struct SourceEntryEligibility {
  // Fixed deterministic check order; empty means eligible.
  std::vector<SourceEntryEligibilityFailure> failures;

  [[nodiscard]] bool eligible() const { return failures.empty(); }
};

// Evaluates the entry predicate for a selected symbol from selection +
// source declaration evidence (Step 233 scope structure, parameter
// declarations, FunctionResultExpectation provenance) + the canonical
// contract. v0 functions are monomorphic by construction: the source grammar
// has no generic parameterization, so no monomorphicity evidence beyond the
// resolved declaration exists or is required.
[[nodiscard]] SourceEntryEligibility evaluateSourceEntryEligibility(
    const SourceProgramSemanticAnalysis &program, CallableSymbolId entry);

// ---------------------------------------------------------------------------
// Semantic closure (Step 238 section 7, Step 238-A section 9)
// ---------------------------------------------------------------------------

enum class SourceSemanticClosureStatus : std::uint8_t {
  // Every reachable internal callable has a Complete canonical contract and
  // every reachable external dependency resolved against a complete canonical
  // declaration during analysis.
  Closed,
  // At least one reachable internal callable lacks a Complete contract.
  Incomplete,
};

struct SourceSemanticClosure {
  SourceSemanticClosureStatus status = SourceSemanticClosureStatus::Closed;
  SourceProgramReachability reachability;
  // Reachable internal callables whose formation state is not Complete,
  // sorted by symbol value.
  std::vector<CallableSymbolId> blockingCallables;

  [[nodiscard]] bool closed() const {
    return status == SourceSemanticClosureStatus::Closed;
  }
};

[[nodiscard]] SourceSemanticClosure evaluateSourceSemanticClosure(
    const SourceProgramSemanticAnalysis &program, CallableSymbolId entry);

// ---------------------------------------------------------------------------
// Execution capability authority (Step 238 section 12)
// ---------------------------------------------------------------------------

enum class SourceExecutionAvailability : std::uint8_t {
  Supported,
  Unavailable,
};

struct SourceExecutionAvailabilityAnswer {
  SourceExecutionAvailability availability =
      SourceExecutionAvailability::Unavailable;
  std::string reason;

  [[nodiscard]] bool supported() const {
    return availability == SourceExecutionAvailability::Supported;
  }
};

// Bounded seam between certified semantics and executable implementations.
// It answers exactly one question: does the selected execution engine have an
// executable implementation for this already-resolved callable. It never
// supplies types, ownership, effects, result semantics, or entry semantics,
// and a complete canonical contract never implies availability.
class SourceExecutionCapabilityAuthority {
public:
  virtual ~SourceExecutionCapabilityAuthority() = default;

  [[nodiscard]] virtual SourceExecutionAvailabilityAnswer
  queryExecutionAvailability(ResolvedCallableIdentity callable) const = 0;
};

// The honest production default: no execution engine exists yet, so every
// callable is unavailable. This is not an optimistic fallback; it is the
// explicit no-engine answer.
class AbsentExecutionCapabilityAuthority final
    : public SourceExecutionCapabilityAuthority {
public:
  [[nodiscard]] SourceExecutionAvailabilityAnswer
  queryExecutionAvailability(ResolvedCallableIdentity callable) const override;
};

// ---------------------------------------------------------------------------
// Execution readiness (Step 238-A section 9)
// ---------------------------------------------------------------------------

enum class SourceProgramReadinessDiagnosticKind : std::uint8_t {
  // A source contradiction exists somewhere in the unit (reachability-blind).
  UnitInvalid,
  // A recognized-but-unimplemented semantic capability exists somewhere in
  // the unit; no Valid certificate was issued, so no readiness certificate
  // can exist either.
  UnitAnalysisUnavailable,
  NoEntrySelection,
  EntrySelectionNotFound,
  EntryNotRootLevel,
  EntryCaptured,
  EntryHasSourceParameters,
  ExplicitReturnContractRequired,
  UnsupportedTerminationResult,
  EntryContractIncomplete,
  BorrowedEntryResult,
  // A reachable callable has no Complete canonical contract.
  SemanticClosureIncomplete,
  // A reachable callable has no executable implementation under the selected
  // engine (source-defined feature gap or missing external runtime binding).
  ReachableExecutionBindingMissing,
};

struct SourceProgramReadinessDiagnostic {
  SourceProgramReadinessDiagnosticKind kind;
  // The callable the diagnostic is about, when applicable.
  std::optional<ResolvedCallableIdentity> related;
  std::string message;
};

struct SourceProgramExecutionReadiness;

// Proof that every program/entry/closure/engine condition held. Created only
// on full success; there is no certificate-with-ready=false representation.
// It certifies eligibility for handoff to an execution engine; it does not
// run anything and it copies no source semantics into itself.
//
// N1.5.1 second pass: this is an invariant-bearing VALUE TYPE, not a public
// aggregate. Only analyzeProgramExecutionReadiness constructs one; callers
// may copy an authentic certificate and observe its proof statement, but
// cannot mutate or hand-forge one. The requirement vectors ARE the proof:
// letting a caller shrink them would let a certificate outrun the readiness
// analysis that issued it. ProgramAnalysisInstanceId stays exactly what its
// frozen docs say — a process-local analysis-lineage pairing guard, not a
// security capability, not semantic identity, not authorization.
class SourceExecutionReadinessCertificate {
public:
  // Verbatim copy of the issuing analysis's provenance. Never regenerated
  // at issuance; a future prepared program must bind the same token.
  [[nodiscard]] ProgramAnalysisInstanceId instanceId() const {
    return instanceId_;
  }
  [[nodiscard]] CallableSymbolId entry() const { return entry_; }
  // The complete execution obligations certified by readiness: Req(C) =
  // Reach_A(entry) at issuance. Read-only; spans into this certificate.
  [[nodiscard]] std::span<const CallableSymbolId> reachableInternal() const {
    return reachableInternal_;
  }
  [[nodiscard]] std::span<const ExternalCallableId> reachableExternal() const {
    return reachableExternal_;
  }

  SourceExecutionReadinessCertificate(
      const SourceExecutionReadinessCertificate &) = default;
  SourceExecutionReadinessCertificate &
  operator=(const SourceExecutionReadinessCertificate &) = default;
  SourceExecutionReadinessCertificate(
      SourceExecutionReadinessCertificate &&) = default;
  SourceExecutionReadinessCertificate &
  operator=(SourceExecutionReadinessCertificate &&) = default;

private:
  friend SourceProgramExecutionReadiness analyzeProgramExecutionReadiness(
      const SourceProgramSemanticAnalysis &program,
      const SourceEntrySelectionRequest &selection,
      const SourceExecutionCapabilityAuthority &capability);

  SourceExecutionReadinessCertificate(
      ProgramAnalysisInstanceId instanceId, CallableSymbolId entry,
      std::vector<CallableSymbolId> reachableInternal,
      std::vector<ExternalCallableId> reachableExternal)
      : instanceId_(instanceId), entry_(entry),
        reachableInternal_(std::move(reachableInternal)),
        reachableExternal_(std::move(reachableExternal)) {}

  ProgramAnalysisInstanceId instanceId_;
  CallableSymbolId entry_{0};
  std::vector<CallableSymbolId> reachableInternal_;
  std::vector<ExternalCallableId> reachableExternal_;
};

struct SourceProgramExecutionReadiness {
  SourceEntryResolution entryResolution;
  // Present iff Ready(entry, engine) was proven in full.
  std::optional<SourceExecutionReadinessCertificate> certificate;
  // Deterministic order: unit status, entry selection, entry eligibility,
  // closure, engine bindings.
  std::vector<SourceProgramReadinessDiagnostic> diagnostics;

  [[nodiscard]] bool ready() const { return certificate.has_value(); }
};

// Evaluates execution readiness for one selection request against one
// execution-capability authority. The unit must be Valid (Invalid and
// AnalysisUnavailable both block, reachability-blind); the entry must
// resolve and be eligible; the reachable semantic closure must be complete;
// and every reachable callable must be supported by the authority.
[[nodiscard]] SourceProgramExecutionReadiness analyzeProgramExecutionReadiness(
    const SourceProgramSemanticAnalysis &program,
    const SourceEntrySelectionRequest &selection,
    const SourceExecutionCapabilityAuthority &capability);

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCEPROGRAMREADINESS_H
