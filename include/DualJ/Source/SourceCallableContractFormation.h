#ifndef DUALJ_SOURCE_SOURCECALLABLECONTRACTFORMATION_H
#define DUALJ_SOURCE_SOURCECALLABLECONTRACTFORMATION_H

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "DualJ/Semantics/CanonicalCallableContract.h"
#include "DualJ/Source/SourceProgramTypeContext.h"
#include "DualJ/Source/SourceResultProducer.h"

namespace dualj::source {

struct SourceArtifactPromotionResearchState;

// Step 237 contract formation lifecycle for one source-defined callable.
//
//   Unanalyzed -> Declared -> Analyzing -> Complete
//                          -> AnalyzingWithProvisional -> Complete
//
// Failure states are deliberately distinct:
//   Incomplete  = required evidence is missing (knowledge gap),
//   Invalid     = available evidence contradicts the declaration/contract,
//   Unavailable = the v0 analysis cannot support this structure (for example
//                 recursion without a provisional contract or unavailable
//                 capture semantics).
enum class SourceContractFormationState : std::uint8_t {
  Unanalyzed,
  Declared,
  Analyzing,
  AnalyzingWithProvisional,
  Complete,
  Incomplete,
  Invalid,
  Unavailable,
};

enum class SourceContractFormationDiagnosticKind : std::uint8_t {
  MissingDeclarationEvidence,
  IncompleteBodyEvidence,
  ContractNotRepresentable,
  ProjectedContractInvalid,
  ContractViolation,
  OwnershipRequirementViolation,
  RecursiveContractRequired,
  RecursiveContractMismatch,
  CallableStructureUnavailable,
  // DualJ PARAM-BOUNDARY-SURFACE: an explicit `consuming` source
  // modifier contradicts an explicitly supplied declared contract that
  // keeps caller ownership of the same slot.
  BoundaryOwnershipDeclarationMismatch,
};

struct SourceContractFormationDiagnostic {
  SourceContractFormationDiagnosticKind kind;
  SourceSpan span;
  std::string message;
};

// One formation record per resolved callable identity. The contract is
// published only in the Complete state; a declared contract is typed
// declaration evidence (the future source contract clause / recursive
// provisional surface) installed before body analysis.
struct SourceCallableContractFormationRecord {
  CallableSymbolId symbol{0};
  LexicalCallableId callable{0};
  std::string name;
  SourceSpan span = {};
  bool nested = false;
  SourceContractFormationState state = SourceContractFormationState::Unanalyzed;
  std::optional<semantics::CanonicalCallableContract> declared;
  std::optional<semantics::CanonicalCallableContract> contract;
  bool selfCallObserved = false;
  bool cyclicContractDemand = false;
  std::vector<SourceContractFormationDiagnostic> diagnostics;
};

// The formation result owns every formed contract. completeContracts is the
// only resolvable view: Step 236 call application consumes Complete
// contracts keyed by CallableSymbolId, never partial evidence or spellings.
struct SourceCallableContractFormationResult {
  std::vector<SourceCallableContractFormationRecord> records;
  std::vector<std::pair<CallableSymbolId, semantics::CanonicalCallableContract>>
      completeContracts;

  // F7-4R2A opt-in shadow evidence. Empty when the research mode is disabled;
  // never consulted by production semantics or readiness.
  std::shared_ptr<SourceArtifactPromotionResearchState> promotionResearch;

  [[nodiscard]] const SourceCallableContractFormationRecord *
  find(CallableSymbolId symbol) const;

  [[nodiscard]] std::span<
      const std::pair<CallableSymbolId, semantics::CanonicalCallableContract>>
  completeContractsSpan() const {
    return completeContracts;
  }
};

// Forms canonical contracts for every source-defined callable in the
// program. declaredContracts is typed declaration evidence keyed by resolved
// callable identity: an installed contract makes formation check body
// conformance (public clause / recursive provisional path). The exact source
// spelling of such declarations remains a frozen-research YELLOW; this API
// is the semantic representation only.
//
// Phase 5B.2-R1: the construction resolution and program type context must
// come from the SAME parse/lexical/type lineage the caller formed them from.
// TD-01 closure: a production construction-aware caller MUST pass both, and
// the type context is a required reference so the context-owning pipeline
// can never silently fall back to intrinsic-only semantics. The explicitly
// named IntrinsicOnly form exists only for construction-free compatibility
// callers and builtin-only tests.
[[nodiscard]] SourceCallableContractFormationResult formSourceCallableContracts(
    const SourceParseResult &parsed,
    const SourceLexicalResolutionResult &lexical,
    const SourceSemanticAuthorities &authorities,
    std::span<const std::pair<CallableSymbolId,
                              semantics::CanonicalCallableContract>>
        declaredContracts,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext &typeContext);

[[nodiscard]] SourceCallableContractFormationResult
formSourceCallableContractsIntrinsicOnly(
    const SourceParseResult &parsed,
    const SourceLexicalResolutionResult &lexical,
    const SourceSemanticAuthorities &authorities,
    std::span<const std::pair<CallableSymbolId,
                              semantics::CanonicalCallableContract>>
        declaredContracts = {},
    const SourceNominalConstructionResolution *constructions = nullptr);

struct SourceProgramContractAnalysis {
  // The semantic type authority of this program: owns the one
  // TypeUniverse (one TypeUniverseId domain) and the formed nominal
  // type descriptors. Always present. Shared as a const handle so the
  // analysis bundle stays copyable; every copy refers to the SAME
  // single universe object -- the authority itself is never copied.
  std::shared_ptr<const SourceProgramTypeContext> typeContext;
  SourceCallableContractFormationResult formation;
  SourceProgramResultAnalysis program;
};

// End-to-end source program analysis: parse, nominal type formation,
// lexical resolution, contract formation, then whole-program result
// analysis whose internal callables are served by the formation table.
// Real source-defined local calls on this path never require
// host-injected internal contracts.
//
// Every analysis owns a fresh semantic identity domain (minted
// process-locally inside its program type context): one analysis = one
// domain = one coherent TypeUniverse authority. Identity allocation is
// an implementation detail -- no caller-visible domain or issuer
// parameter exists. Repeated analysis of the same source produces
// structurally equivalent but identity-distinct nominal types.
[[nodiscard]] SourceProgramContractAnalysis analyzeDualJSourceProgram(
    std::string_view source, const SourceSemanticAuthorities &authorities,
    std::span<const std::pair<CallableSymbolId,
                              semantics::CanonicalCallableContract>>
        declaredContracts = {});

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCECALLABLECONTRACTFORMATION_H
