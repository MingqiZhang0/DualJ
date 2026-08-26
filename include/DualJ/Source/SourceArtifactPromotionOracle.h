#ifndef DUALJ_SOURCE_SOURCEARTIFACTPROMOTIONORACLE_H
#define DUALJ_SOURCE_SOURCEARTIFACTPROMOTIONORACLE_H

#include "DualJ/Source/SourceResultProducer.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dualj::source {

// F7-4R2A is an observation-only proof gate.  These modes never authorize
// formation artifacts and never suppress the production analysis.
enum class SourcePromotionResearchMode : std::uint8_t {
  Disabled,
  WitnessOnly,
  DifferentialOracle,
};

enum class SourceAuthorityObservationPhase : std::uint8_t { Flow, Result };

enum class SourceAuthorityQueryKind : std::uint8_t {
  ResolveInternalCallable,
  ResolveExternalCallable,
  ResolveFlowIteration,
  ResolveResultIteration,
  QueryDiscardability,
  OwnParameterBoundaryOwnership,
  OwnParameterRetainedAccess,
};

// Internal-call observations retain the formation state that selected the
// answer.  Equal contract fields do not erase provisional/cyclic provenance.
enum class SourceFormationObservationOrigin : std::uint8_t {
  NotApplicable,
  Complete,
  Provisional,
  CyclicWithoutProvisional,
  DemandFormedComplete,
  DemandFormationFailed,
  AlreadyFailed,
  Missing,
};

// One deliberately explicit sum record keeps every normalized query input and
// result owning.  Only the fields selected by kind participate in comparison.
// It contains no pointer, Frame identity, flow-arena identity, or raw
// ValueInstanceId.
struct SourceAuthorityObservation {
  SourceAuthorityQueryKind kind;
  SourceAuthorityObservationPhase phase;
  SourceSpan functionSpan;
  SourceSpan querySpan;
  SourceFormationObservationOrigin formationOrigin =
      SourceFormationObservationOrigin::NotApplicable;

  std::optional<CallableSymbolId> internalSymbol;
  std::string externalSpelling;
  std::optional<std::size_t> parameterIndex;
  std::vector<semantics::FunctionResultValueType> argumentTypes;
  std::optional<SourceFlowValueType> flowIterable;
  std::optional<SourceIterationQuery> resultIterationQuery;
  std::optional<SourceDiscardQuery> discardQuery;

  std::optional<CallableResolution> callableResolution;
  std::optional<SourceFlowIterationResolution> flowIterationResolution;
  std::optional<SourceIterationResolution> resultIterationResolution;
  std::optional<SourceDiscardabilityDecision> discardDecision;
  std::optional<semantics::BoundaryOwnership> boundaryOwnership;
  std::optional<semantics::AccessPermission> retainedAccess;
};

struct AuthorityObservationWitness {
  CallableSymbolId function{0};
  LexicalCallableId callable{0};
  SourceSpan functionSpan;
  bool syntaxComplete = false;
  bool typeContextPresent = false;
  bool constructionAuthorityPresent = false;
  std::vector<SourceAuthorityObservation> observations;
  std::vector<std::string> unsupportedDependencies;
};

// The only callbacks needed outside authority decorators are own-contract
// reads.  Flow/result code exposes no raw own-contract result to R2A: each
// actually consumed coordinate is recorded at its centralized accessor.
class SourceAuthorityObservationRecorder {
public:
  virtual ~SourceAuthorityObservationRecorder() = default;

  virtual void observeOwnParameterBoundaryOwnership(
      SourceAuthorityObservationPhase phase, SourceSpan functionSpan,
      std::size_t parameterIndex,
      semantics::BoundaryOwnership observed) = 0;
  virtual void observeOwnParameterRetainedAccess(
      SourceAuthorityObservationPhase phase, SourceSpan functionSpan,
      std::size_t parameterIndex,
      semantics::AccessPermission observed) = 0;
};

struct SourcePromotionCandidate {
  CallableSymbolId function{0};
  LexicalCallableId callable{0};
  std::string name;
  SourceSpan span;
  bool formationComplete = false;
  AuthorityObservationWitness witness;
  std::optional<SourceControlFlowFunctionResult> formationFlow;
  std::optional<SourceFunctionResultAnalysis> formationResult;
  std::uint64_t formationFlowNs = 0;
  std::uint64_t formationResultNs = 0;
  std::size_t retainedFlowBytes = 0;
  std::size_t retainedResultBytes = 0;
  std::size_t witnessBytes = 0;
};

struct SourceArtifactPromotionResearchState {
  SourcePromotionResearchMode mode = SourcePromotionResearchMode::Disabled;
  std::vector<SourcePromotionCandidate> candidates;
};

struct SourcePromotionFunctionOracleResult {
  CallableSymbolId function{0};
  LexicalCallableId callable{0};
  std::string name;
  std::size_t witnessObservations = 0;
  std::size_t witnessBytes = 0;
  std::size_t retainedFlowBytes = 0;
  std::size_t retainedResultBytes = 0;
  std::size_t retainedBytes = 0;
  std::uint64_t formationFlowNs = 0;
  std::uint64_t formationResultNs = 0;
  bool witnessMatch = false;
  bool flowEquivalent = false;
  bool resultEquivalent = false;
  bool diagnosticsEquivalent = false;
  bool callEffectsEquivalent = false;
  bool artifactEquivalent = false;
  bool hypotheticallyPromotable = false;
  std::vector<std::string> missReasons;
};

struct SourcePromotionOracleReport {
  std::vector<SourcePromotionFunctionOracleResult> functions;
  std::size_t witnessMatches = 0;
  std::size_t artifactMatches = 0;
  std::size_t witnessMatchArtifactMismatch = 0;
  std::size_t promotableFunctions = 0;
  std::size_t retainedBytes = 0;
  std::size_t productionFlowFunctions = 0;
  std::size_t composableFlowFunctions = 0;
  bool wholeProgramFlowComposable = false;
};

[[nodiscard]] SourcePromotionResearchMode sourcePromotionResearchMode();

[[nodiscard]] std::size_t
estimateAuthorityWitnessBytes(const AuthorityObservationWitness &witness);
[[nodiscard]] std::size_t estimateFlowArtifactBytes(
    const SourceControlFlowFunctionResult &flow);
[[nodiscard]] std::size_t estimateResultArtifactBytes(
    const SourceFunctionResultAnalysis &result);

// Re-queries the final authorities and compares the retained formation
// artifacts with the already-computed production reference.  It does not
// mutate or replace either result.
[[nodiscard]] SourcePromotionOracleReport evaluateSourcePromotionCandidates(
    const SourceArtifactPromotionResearchState &research,
    const SourceProgramResultAnalysis &production,
    const SourceSemanticAuthorities &finalAuthorities,
    const SourceProgramTypeContext *typeContext);

void emitSourcePromotionOracleReport(const SourcePromotionOracleReport &report);

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCEARTIFACTPROMOTIONORACLE_H
