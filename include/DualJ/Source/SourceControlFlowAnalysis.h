#ifndef DUALJ_SOURCE_SOURCECONTROLFLOWANALYSIS_H
#define DUALJ_SOURCE_SOURCECONTROLFLOWANALYSIS_H

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "DualJ/Semantics/DataflowState.h"
#include "DualJ/Source/CallableInvocation.h"
#include "DualJ/Source/SourceLexicalResolution.h"
#include "DualJ/Source/SourceSyntax.h"

namespace dualj::source {

class SourceAuthorityObservationRecorder;

struct SourceLoopTargetIdTag;
using SourceLoopTargetId = semantics::StrongId<SourceLoopTargetIdTag>;

enum class SourceFlowValueTypeKind : std::uint8_t { Unit, Mvm };

struct SourceFlowValueType {
  SourceFlowValueTypeKind kind;
  std::optional<semantics::SemanticType> mvmType;

  [[nodiscard]] static constexpr SourceFlowValueType unit() {
    return {SourceFlowValueTypeKind::Unit, std::nullopt};
  }
  [[nodiscard]] static constexpr SourceFlowValueType
  mvm(semantics::SemanticType type) {
    return {SourceFlowValueTypeKind::Mvm, type};
  }

  friend constexpr bool operator==(SourceFlowValueType,
                                   SourceFlowValueType) = default;
};

enum class SourceFlowIterationResolutionKind : std::uint8_t {
  KnownFreshOwnedElement,
  Unknown,
  Unsupported,
  Invalid,
};

struct SourceFlowIterationResolution {
  SourceFlowIterationResolutionKind kind =
      SourceFlowIterationResolutionKind::Unknown;
  std::optional<semantics::SemanticType> elementType;
};

// This interface is deliberately effect-oriented. A call/iterator not proved
// by the embedding authority is unavailable; the analysis never assumes it is
// flow-neutral.
class SourceControlFlowAuthority : public CanonicalCallableAuthority {
public:
  virtual ~SourceControlFlowAuthority() = default;

  [[nodiscard]] virtual SourceFlowIterationResolution
  resolveIteration(SourceFlowValueType iterable, SourceSpan span) const = 0;
};

enum class SourceAbsentCause : std::uint8_t {
  NeverInitialized = 1,
  MovedFrom = 2,
};

struct SourceAbsentCauseSummary {
  std::uint8_t bits = 0;
  std::optional<SourceSpan> neverInitializedWitness;
  std::optional<SourceSpan> movedFromWitness;

  [[nodiscard]] constexpr bool contains(SourceAbsentCause cause) const {
    return (bits & static_cast<std::uint8_t>(cause)) != 0;
  }

  friend constexpr bool operator==(const SourceAbsentCauseSummary &,
                                   const SourceAbsentCauseSummary &) = default;
};

// Ownership is an authority attachment, not a second permission lattice.
// It is needed only to keep cleanup/Move conservative when a parameter is
// conditionally rebound from caller-borrowed to locally owned.
enum class SourceOwnershipFlowState : std::uint8_t {
  NotApplicable,
  Borrowed,
  Owned,
  MaybeOwned,
};

struct SourceBindingFlowFact {
  semantics::DataflowBindingFact core;
  SourceAbsentCauseSummary absentCauses;
  SourceSpan declarationSpan;
  SourceOwnershipFlowState ownership = SourceOwnershipFlowState::NotApplicable;
  semantics::IdentityState lifetimeRoot = semantics::IdentityState::unknown();
  CallCapabilityValidity capabilityValidity = CallCapabilityValidity::Valid;

  friend constexpr bool operator==(const SourceBindingFlowFact &,
                                   const SourceBindingFlowFact &) = default;
};

class FlowSlot {
public:
  [[nodiscard]] constexpr std::uint32_t value() const { return value_; }
  friend constexpr bool operator==(FlowSlot, FlowSlot) = default;

private:
  friend class SourceFlowSchema;
  friend class FlowStateArena;
  constexpr explicit FlowSlot(std::uint32_t value) : value_(value) {}
  std::uint32_t value_;
};

class DomainId {
public:
  [[nodiscard]] constexpr std::uint32_t value() const { return value_; }
  friend constexpr bool operator==(DomainId, DomainId) = default;

private:
  friend class FlowStateArena;
  constexpr explicit DomainId(std::uint32_t value) : value_(value) {}
  std::uint32_t value_;
};

class PageId {
public:
  [[nodiscard]] constexpr std::uint32_t value() const { return value_; }
  friend constexpr bool operator==(PageId, PageId) = default;

private:
  friend class FlowStateArena;
  constexpr explicit PageId(std::uint32_t value) : value_(value) {}
  std::uint32_t value_;
};

class StateRootId {
public:
  [[nodiscard]] constexpr std::uint32_t value() const { return value_; }
  friend constexpr bool operator==(StateRootId, StateRootId) = default;

private:
  friend class FlowStateArena;
  constexpr explicit StateRootId(std::uint32_t value) : value_(value) {}
  std::uint32_t value_;
};

class FlowStateId {
public:
  [[nodiscard]] constexpr std::uint32_t value() const { return value_; }
  friend constexpr bool operator==(FlowStateId, FlowStateId) = default;

private:
  friend class FlowStateArena;
  friend class SourceFlowEnvironment;
  friend struct SourceFlowPoint;
  friend struct SourceControlFlowFunctionResult;
  constexpr explicit FlowStateId(std::uint32_t value) : value_(value) {}
  std::uint32_t value_;
};

class SourceFlowSchema;
class FlowStateArena;
struct Qv006ResearchAccess;
struct FlowValidationAccess;

// Derived proof certificate only. The canonical environment and full
// predicate remain semantic authority; Unknown always requires recomputation.
enum class FlowStateValidation : std::uint8_t {
  Unknown,
  Valid,
  Invalid,
};

enum class FlowStateValidationOrigin : std::uint8_t {
  Empty,
  Insert,
  Update,
  Project,
  JoinExistingLhs,
  JoinExistingRhs,
  JoinDerived,
  StandaloneUnknown,
  CrossArenaUnknown,
  UnprovenUnknown,
  FullRecompute,
};

struct SourceFlowValidationCertificateDebugInfo {
  FlowStateValidation validation = FlowStateValidation::Unknown;
  FlowStateValidationOrigin origin =
      FlowStateValidationOrigin::UnprovenUnknown;
  const void *arenaIdentity = nullptr;
  std::uint32_t stateId = 0;
  std::size_t bindingCount = 0;
  std::size_t certificateBytesPerState = 0;
  std::size_t embeddedStateBytes = 0;
  bool hasFrozenAuthority = false;
};

class SourceFlowEnvironment {
public:
  SourceFlowEnvironment();
  explicit SourceFlowEnvironment(std::vector<SourceBindingFlowFact> bindings);

  SourceFlowEnvironment(const SourceFlowEnvironment &) = default;
  SourceFlowEnvironment(SourceFlowEnvironment &&) noexcept = default;
  SourceFlowEnvironment &operator=(const SourceFlowEnvironment &) = default;
  SourceFlowEnvironment &operator=(SourceFlowEnvironment &&) noexcept = default;
  ~SourceFlowEnvironment() = default;

  // Canonical lexical declaration order. Materialization is a cold
  // compatibility/debug operation; production point snapshots retain only the
  // compact state identity below.
  [[nodiscard]] std::vector<SourceBindingFlowFact> bindings() const;
  [[nodiscard]] std::size_t size() const;
  [[nodiscard]] bool empty() const { return size() == 0; }
  [[nodiscard]] std::optional<SourceBindingFlowFact>
  find(semantics::BindingId binding) const;
  [[nodiscard]] bool contains(semantics::BindingId binding) const;

  // Persistent updates replace this handle with a newly allocated immutable
  // state. Full semantic equality is tested first; a no-op preserves the exact
  // FlowStateId.
  void set(SourceBindingFlowFact fact);
  void project(std::span<const semantics::BindingId> retained);

  [[nodiscard]] FlowStateId stateId() const { return state_; }
  [[nodiscard]] DomainId domainId() const;
  [[nodiscard]] bool sharesArenaWith(const SourceFlowEnvironment &other) const;
  [[nodiscard]] std::optional<SourceFlowEnvironment>
  structurallyJoin(const SourceFlowEnvironment &other) const;

  friend bool operator==(const SourceFlowEnvironment &,
                         const SourceFlowEnvironment &);

private:
  friend class FlowStateArena;
  friend struct Qv006ResearchAccess;
  friend struct FlowValidationAccess;
  friend struct SourceFlowPoint;
  friend struct SourceControlFlowFunctionResult;
  SourceFlowEnvironment(FlowStateArena *arena, FlowStateId state,
                        std::shared_ptr<FlowStateArena> owner = {});

  FlowStateArena *arena_;
  FlowStateId state_;
  // Non-empty only for a standalone/publicly constructed environment. The
  // production FunctionResult owns its one arena at result level.
  std::shared_ptr<FlowStateArena> standaloneOwner_;
};

// F7-7R2: the complete production eligibility predicate for identity scope
// projection. FlowStateId is arena-local, so the arena firewall must remain
// the left operand and no caller may trust raw identity without it.
[[nodiscard]] bool isSourceFlowProjectionIdentityNoop(
    const SourceFlowEnvironment &source,
    const SourceFlowEnvironment &domain);

// Debug/research inspection only; callers must never treat this as a semantic
// query. It intentionally exposes provenance without providing mutation.
[[nodiscard]] SourceFlowValidationCertificateDebugInfo
inspectSourceFlowValidationCertificate(
    const SourceFlowEnvironment &environment);

struct SourceNormalFlow {
  std::optional<SourceFlowEnvironment> environment;

  [[nodiscard]] static SourceNormalFlow noNormalFlow() { return {}; }
  [[nodiscard]] static SourceNormalFlow reachable(SourceFlowEnvironment env) {
    return {std::move(env)};
  }
  [[nodiscard]] bool reachable() const { return environment.has_value(); }
};

enum class SourceAbruptFlowKind : std::uint8_t {
  Return,
  Break,
  Continue,
  Divergence,
  StructuredPropagation,
};

struct SourceAbruptFlow {
  SourceAbruptFlowKind kind;
  std::optional<SourceLoopTargetId> loopTarget;
  SourceFlowEnvironment environment;
  SourceSpan span;
  // Present for result-dependent exits. This is semantic alternative
  // identity and role, never a physical runtime tag.
  std::optional<semantics::FunctionResultAlternative> resultAlternative;
};

enum class SourceFlowCompleteness : std::uint8_t {
  Complete,
  Unavailable,
  Invalid,
  Incomplete,
};

enum class SourceControlFlowDiagnosticKind : std::uint8_t {
  UseOfUninitializedBinding,
  PossiblyUninitializedUse,
  UseAfterMove,
  PossiblyMovedUse,
  LoopCarriedMovedValue,
  AssignmentTypeMismatch,
  AssignmentTransferUnavailable,
  ExpressionEffectUnavailable,
  IterableEffectUnavailable,
  InvalidOperandType,
  UnknownCallable,
  CallArgumentMismatch,
  BreakOutsideLoop,
  ContinueOutsideLoop,
  EnvironmentDomainMismatch,
  EnvironmentTypeMismatch,
  MissingVisibleBinding,
  FixedPointInvariantFailure,
  OwnershipTransferUnavailable,
  LifetimeViolation,
  AliasConsumeConflict,
  UseAfterConsume,
  // DualJ STEP236-AFRESH: the evaluated argument's semantic authority
  // expired before the outer boundary (consumed/retired/replaced by a
  // later argument expression).
  ArgumentAuthorityExpired,
  ResultRelationUnavailable,
  // Phase 5B.1-A: a Call-shaped S() classified as zero-field nominal
  // construction (or as ambiguous) must NOT enter call flow — fail
  // closed with these kinds until construction evaluation exists.
  ConstructionEvaluationUnavailable,
  AmbiguousCallConstructionHead,
  // Struct v0 Closure S2: field projection failures (non-Binding root,
  // non-nominal root, unknown field, invalid nested projection). The
  // flow owns these canonical diagnostics; the result producer never
  // re-emits them.
  FieldProjectionUnavailable,
  InvalidTypeObservation,
  AnalysisIncomplete,
  // DualJ PARAM-BOUNDARY-SURFACE: the call site consumes a caller-
  // visible named source without the required `consuming`
  // acknowledgement (emitted only after every independent blocker was
  // cleared by the kernel) / the call site acknowledges a transfer for
  // a slot whose canonical contract does not transfer ownership.
  MissingOwnershipTransferAcknowledgement,
  UnexpectedOwnershipTransferAcknowledgement,
};

struct SourceControlFlowDiagnostic {
  SourceControlFlowDiagnosticKind kind;
  SourceSpan span;
  std::string message;
  std::optional<semantics::BindingId> binding;
};

enum class SourceCleanupFlowActionKind : std::uint8_t {
  RetireCurrent,
  TransferCurrent,
  DischargeCurrent,
  StageCurrentResult,
};

enum class SourceCleanupGuardKind : std::uint8_t {
  Always,
  CurrentValuePresent,
  OwnedCleanupResponsibilityPresent,
  CurrentValueAndOwnedCleanupResponsibilityPresent,
};

struct SourceCleanupRuntimeFacts {
  bool currentValuePresent;
  bool ownedCleanupResponsibilityPresent;
};

[[nodiscard]] constexpr bool
sourceCleanupGuardSatisfied(SourceCleanupGuardKind guard,
                            SourceCleanupRuntimeFacts facts) {
  switch (guard) {
  case SourceCleanupGuardKind::Always:
    return true;
  case SourceCleanupGuardKind::CurrentValuePresent:
    return facts.currentValuePresent;
  case SourceCleanupGuardKind::OwnedCleanupResponsibilityPresent:
    return facts.ownedCleanupResponsibilityPresent;
  case SourceCleanupGuardKind::CurrentValueAndOwnedCleanupResponsibilityPresent:
    return facts.currentValuePresent && facts.ownedCleanupResponsibilityPresent;
  }
  return false;
}

// Struct v0 Closure S4: cleanup-guard classification over the supplied
// authoritative TypeSemantics (resolved by the caller from the shared
// program type context). Unavailable semantics classify as no guard —
// never a guessed cleanup-free one.
[[nodiscard]] std::optional<SourceCleanupGuardKind>
classifySourceOwnedCurrentCleanupGuard(
    const SourceBindingFlowFact &binding,
    std::optional<semantics::TypeSemantics> semantics);

// Legacy builtin-only convenience overload: intrinsic TypeSemantics,
// then the SAME classification above. Nominal callers supply
// authoritative semantics through the two-argument form.
[[nodiscard]] std::optional<SourceCleanupGuardKind>
classifySourceOwnedCurrentCleanupGuard(const SourceBindingFlowFact &binding);

enum class SourceCleanupFlowEdgeKind : std::uint8_t {
  Normal,
  Return,
  Break,
  Continue,
  LoopBackedge,
  ScopeExit,
};

// A cleanup action names the runtime carrier by BindingId. It never names
// Choice/Unknown and never allocates a ValueInstanceId. Value presence and
// owned cleanup responsibility are independent runtime facts: an initialized
// borrowed parameter has a current value but no callee cleanup responsibility.
struct SourceCleanupFlowAction {
  SourceCleanupFlowActionKind action;
  SourceCleanupGuardKind guard;
  SourceCleanupFlowEdgeKind edge;
  semantics::BindingId binding;
  std::optional<semantics::BindingId> destination;
  std::optional<SourceLoopTargetId> loopTarget;
  SourceSpan span;
};

struct SourceFlowPoint {
  SourceSpan span;
  SourceSyntaxKind syntaxKind;

  [[nodiscard]] bool beforeReachable() const;
  [[nodiscard]] bool afterReachable() const;

private:
  friend struct SourceControlFlowFunctionResult;
  SourceFlowPoint(SourceSpan span, SourceSyntaxKind syntaxKind,
                  FlowStateId before,
                  FlowStateId after, std::uint8_t reachability)
      : span(span), syntaxKind(syntaxKind), before_(before), after_(after),
        reachability_(reachability) {}

  FlowStateId before_{0};
  FlowStateId after_{0};
  std::uint8_t reachability_ = 0;
};

static_assert(sizeof(SourceFlowPoint) <= 48);

struct SourceLoopFixedPointRecord {
  SourceLoopTargetId target;
  SourceSpan span;
  SourceFlowEnvironment head;
  std::size_t iterations;
  std::size_t iterationBudget;
};

struct SourceControlFlowFunctionResult {
  // Declared first so it is destroyed last: every non-owning environment
  // handle below remains backed for its complete lifetime. Individual
  // pages/roots never carry shared ownership.
  std::shared_ptr<FlowStateArena> flowStateArena;
  LexicalCallableId callable{0};
  SourceSpan span;
  SourceNormalFlow normal;
  std::vector<SourceAbruptFlow> abrupt;
  std::vector<SourceFlowPoint> flowPoints;
  std::vector<SourceCleanupFlowAction> cleanup;
  std::vector<SourceLoopFixedPointRecord> loops;
  std::vector<SourceControlFlowDiagnostic> diagnostics;
  SourceFlowCompleteness completeness = SourceFlowCompleteness::Complete;
  std::size_t valueInstanceAllocations = 0;

  void appendFlowPoint(SourceSyntaxKind kind, SourceSpan span,
                       const SourceNormalFlow &before,
                       const SourceNormalFlow &after);
  void finalizeFlowPointLookup();
  [[nodiscard]] std::optional<SourceFlowEnvironment>
  beforeEnvironment(const SourceFlowPoint &point) const;
  [[nodiscard]] std::optional<SourceFlowEnvironment>
  afterEnvironment(const SourceFlowPoint &point) const;
  [[nodiscard]] std::optional<SourceBindingFlowFact>
  findBefore(const SourceFlowPoint &point,
             semantics::BindingId binding) const;
  [[nodiscard]] std::optional<SourceBindingFlowFact>
  findAfter(const SourceFlowPoint &point,
            semantics::BindingId binding) const;

  [[nodiscard]] const SourceFlowPoint *
  findFlowPoint(SourceSpan span, SourceSyntaxKind kind) const;

  // F7-4R2A research-only structural accounting. Counts retained container
  // capacities in the shared persistent arena once; allocator bookkeeping is
  // intentionally not claimed exact.
  [[nodiscard]] std::size_t estimatedRetainedBytes() const;

private:
  // Canonical semantic storage remains in flowPoints. This non-semantic
  // sidecar stores canonical indices only, so result copies, moves, and
  // flowPoints vector growth cannot leave cached element pointers dangling.
  std::vector<std::size_t> flowPointLookupOrder_;
};

struct SourceControlFlowAnalysisResult {
  std::vector<SourceControlFlowFunctionResult> functions;

  [[nodiscard]] const SourceControlFlowFunctionResult *
  findFunction(LexicalCallableId callable) const;
};

class SourceProgramTypeContext;

// Struct v0 Closure S4: environment well-formedness resolves per-binding
// TypeSemantics through the shared program type context (builtin intrinsic
// + finalized nominal). TD-01 closure: the program type context is a
// REQUIRED reference on every context-sensitive production entry point, so
// a context-owning caller can never silently select the intrinsic-only
// mode by omitting an argument (the historical BUG D seam). Tests that
// deliberately exercise builtin-only semantics must call the explicitly
// named ...IntrinsicOnly forms; those keep nominal facts fail-closed.
[[nodiscard]] bool
isSourceFlowEnvironmentWellFormed(
    const SourceFlowEnvironment &environment,
    const SourceProgramTypeContext &typeContext);

[[nodiscard]] bool
isSourceFlowEnvironmentWellFormedIntrinsicOnly(
    const SourceFlowEnvironment &environment);

[[nodiscard]] std::optional<SourceFlowEnvironment>
joinSourceFlowEnvironments(
    const SourceFlowEnvironment &lhs, const SourceFlowEnvironment &rhs,
    const SourceProgramTypeContext &typeContext);

[[nodiscard]] std::optional<SourceFlowEnvironment>
joinSourceFlowEnvironmentsIntrinsicOnly(
    const SourceFlowEnvironment &lhs, const SourceFlowEnvironment &rhs);

[[nodiscard]] SourceNormalFlow
joinSourceNormalFlows(const SourceNormalFlow &lhs, const SourceNormalFlow &rhs,
                      const SourceProgramTypeContext &typeContext);

[[nodiscard]] SourceNormalFlow
joinSourceNormalFlowsIntrinsicOnly(const SourceNormalFlow &lhs,
                                   const SourceNormalFlow &rhs);

struct SourceNominalConstructionResolution;

// The optional construction resolution (Phase 5B.1-A) is the ONE
// shared zero-clause classification consumed by call flow: a
// Call-shaped S() classified ZeroFieldConstruction or Ambiguous
// fails closed here and never enters ordinary call semantics.
// Phase 5B.2-R: the type context supplies authoritative
// nominal TypeSemantics (Copy/Move/cleanup) to the abstract solver;
// the ...IntrinsicOnly forms keep nominal semantics conservatively
// unknown and never grant a guessed permission. The abstract solver
// never allocates concrete ValueInstanceIds.
[[nodiscard]] SourceControlFlowAnalysisResult
analyzeSourceControlFlow(
    const SourceParseResult &syntax,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext &typeContext);

[[nodiscard]] SourceControlFlowAnalysisResult
analyzeSourceControlFlowIntrinsicOnly(
    const SourceParseResult &syntax,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    const SourceNominalConstructionResolution *constructions = nullptr);

// Declared-contract-aware whole-program analysis: a declared/formed
// canonical contract supplies the entry ownership semantics (Borrow versus
// Consume) for each function's parameters. Ordinary unmarked parameters keep
// the frozen Borrow declaration semantics.
[[nodiscard]] SourceControlFlowAnalysisResult
analyzeSourceControlFlow(
    const SourceParseResult &syntax,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    std::span<const std::pair<CallableSymbolId,
                              semantics::CanonicalCallableContract>>
        declaredContracts,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext &typeContext);

[[nodiscard]] SourceControlFlowAnalysisResult
analyzeSourceControlFlowIntrinsicOnly(
    const SourceParseResult &syntax,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    std::span<const std::pair<CallableSymbolId,
                              semantics::CanonicalCallableContract>>
        declaredContracts,
    const SourceNominalConstructionResolution *constructions = nullptr);

// Analyzes one function body as an independent callable. The whole-program
// driver above analyzes only top-level roots; contract formation uses this
// entry for demand-driven per-function analysis (including nested callables,
// which the result producer already treats as independent entries). Returns
// nullopt when the node is not a function or has no lexical callable record.
// A non-null declared contract supplies the parameter entry ownership
// semantics for the body (the provisional/public declaration path).
[[nodiscard]] std::optional<SourceControlFlowFunctionResult>
analyzeSourceFunctionControlFlow(
    const SourceSyntaxNode &function,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    const semantics::CanonicalCallableContract *declared,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext &typeContext);

[[nodiscard]] std::optional<SourceControlFlowFunctionResult>
analyzeSourceFunctionControlFlowIntrinsicOnly(
    const SourceSyntaxNode &function,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    const semantics::CanonicalCallableContract *declared = nullptr,
    const SourceNominalConstructionResolution *constructions = nullptr);

namespace detail {

// Cross-translation-unit implementation entries used by the analysis
// machinery itself (callable-contract formation drives per-function flow
// and result analysis; whole-program result analysis drives whole-program
// flow). A null typeContext selects intrinsic-only mode. These exist so
// the internal machinery can forward a mode it already validated at the
// public boundary; new public callers must use the reference-taking or
// ...IntrinsicOnly forms above, never these pointers.
[[nodiscard]] SourceControlFlowAnalysisResult
analyzeSourceControlFlowImpl(
    const SourceParseResult &syntax,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    std::span<const std::pair<CallableSymbolId,
                              semantics::CanonicalCallableContract>>
        declaredContracts,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext *typeContext,
    SourceAuthorityObservationRecorder *observationRecorder = nullptr);

[[nodiscard]] std::optional<SourceControlFlowFunctionResult>
analyzeSourceFunctionControlFlowImpl(
    const SourceSyntaxNode &function,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    const semantics::CanonicalCallableContract *declared,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext *typeContext,
    SourceAuthorityObservationRecorder *observationRecorder = nullptr);

} // namespace detail

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCECONTROLFLOWANALYSIS_H
