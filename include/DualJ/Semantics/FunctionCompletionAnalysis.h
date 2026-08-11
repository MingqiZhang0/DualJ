#ifndef DUALJ_SEMANTICS_FUNCTIONCOMPLETIONANALYSIS_H
#define DUALJ_SEMANTICS_FUNCTIONCOMPLETIONANALYSIS_H

#include "DualJ/Semantics/FunctionSemantics.h"

#include <cstdint>
#include <optional>
#include <span>

namespace dualj::semantics {

// Semantic completion channels observed on function-body control-flow paths.
//
// NormalTail and ExplicitReturn remain distinguishable observations because
// later source/HIR diagnostics and result-discipline rules care how a function
// completed. They contribute identically to result-type evidence.
//
// Diverges contributes no produced value and is not a disguised Never value.
enum class FunctionCompletionObservationKind
    : std::uint8_t {
  NormalTail,
  ExplicitReturn,
  Diverges,
};

struct FunctionExitObservation {
  FunctionCompletionObservationKind kind;

  // Present exactly for value-producing completion channels.
  //
  // Diverges never carries a FunctionResultValueType.
  std::optional<FunctionResultValueType> valueType;

  [[nodiscard]] static constexpr
  FunctionExitObservation normalTail(
      FunctionResultValueType type) {
    return FunctionExitObservation{
        FunctionCompletionObservationKind::NormalTail,
        type,
    };
  }

  [[nodiscard]] static constexpr
  FunctionExitObservation explicitReturn(
      FunctionResultValueType type) {
    return FunctionExitObservation{
        FunctionCompletionObservationKind::ExplicitReturn,
        type,
    };
  }

  [[nodiscard]] static constexpr
  FunctionExitObservation diverges() {
    return FunctionExitObservation{
        FunctionCompletionObservationKind::Diverges,
        std::nullopt,
    };
  }

  friend constexpr bool operator==(
      const FunctionExitObservation&,
      const FunctionExitObservation&) = default;
};

// Coverage of the function-completion paths summarized by an analysis.
//
// This is deliberately independent of ResultAnalysisCoverage. Function
// completion/type authority is upstream of public-contract projection.
enum class FunctionExitCoverage
    : std::uint8_t {
  Incomplete,
  Complete,
};

// Result-type evidence from value-producing completion paths.
//
// None:
//   no producing exit has supplied result-type evidence yet.
//
// Uniform:
//   every producing exit observed so far has the same precise result type.
//
// ProvenConflict:
//   at least two producing exits have different result types. Additional
//   unknown paths cannot undo this fact.
enum class FunctionResultTypeEvidenceKind
    : std::uint8_t {
  None,
  Uniform,
  ProvenConflict,
};

struct FunctionResultTypeAnalysis {
  FunctionResultTypeEvidenceKind evidence;

  // Present exactly for Uniform.
  std::optional<FunctionResultValueType> witness;

  [[nodiscard]] static constexpr
  FunctionResultTypeAnalysis noEvidence() {
    return FunctionResultTypeAnalysis{
        FunctionResultTypeEvidenceKind::None,
        std::nullopt,
    };
  }

  [[nodiscard]] static constexpr
  FunctionResultTypeAnalysis uniform(
      FunctionResultValueType type) {
    return FunctionResultTypeAnalysis{
        FunctionResultTypeEvidenceKind::Uniform,
        type,
    };
  }

  [[nodiscard]] static constexpr
  FunctionResultTypeAnalysis provenConflict() {
    return FunctionResultTypeAnalysis{
        FunctionResultTypeEvidenceKind::ProvenConflict,
        std::nullopt,
    };
  }

  friend constexpr bool operator==(
      const FunctionResultTypeAnalysis&,
      const FunctionResultTypeAnalysis&) = default;
};

// Joint completion state.
//
// Result-type evidence and divergence evidence remain separate axes:
//
//   Uniform(T) + Diverges
//
// is still a T-producing function domain with at least one diverging path.
//
// AllDiverging is the distinguished state:
//
//   coverage == Complete
//   resultType.evidence == None
//   observedDivergence == true
//
// It is not Unit, not an inferred Never value, and not analysis Unknown.
struct FunctionCompletionAnalysis {
  FunctionExitCoverage coverage;
  FunctionResultTypeAnalysis resultType;
  bool observedDivergence;

  [[nodiscard]] static constexpr
  FunctionCompletionAnalysis unknown() {
    return FunctionCompletionAnalysis{
        FunctionExitCoverage::Incomplete,
        FunctionResultTypeAnalysis::noEvidence(),
        false,
    };
  }

  [[nodiscard]] static constexpr
  FunctionCompletionAnalysis allDiverging() {
    return FunctionCompletionAnalysis{
        FunctionExitCoverage::Complete,
        FunctionResultTypeAnalysis::noEvidence(),
        true,
    };
  }

  friend constexpr bool operator==(
      const FunctionCompletionAnalysis&,
      const FunctionCompletionAnalysis&) = default;
};

namespace function_completion_analysis_detail {

[[nodiscard]] constexpr bool
isKnown(
    FunctionCompletionObservationKind kind) {
  switch (kind) {
  case FunctionCompletionObservationKind::NormalTail:
  case FunctionCompletionObservationKind::ExplicitReturn:
  case FunctionCompletionObservationKind::Diverges:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(
    FunctionExitCoverage coverage) {
  switch (coverage) {
  case FunctionExitCoverage::Incomplete:
  case FunctionExitCoverage::Complete:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(
    FunctionResultTypeEvidenceKind evidence) {
  switch (evidence) {
  case FunctionResultTypeEvidenceKind::None:
  case FunctionResultTypeEvidenceKind::Uniform:
  case FunctionResultTypeEvidenceKind::ProvenConflict:
    return true;
  }

  return false;
}

} // namespace function_completion_analysis_detail

[[nodiscard]] constexpr bool
isFunctionExitObservationWellFormed(
    const FunctionExitObservation& observation) {
  using namespace
      function_completion_analysis_detail;

  if (!isKnown(observation.kind))
    return false;

  switch (observation.kind) {
  case FunctionCompletionObservationKind::NormalTail:
  case FunctionCompletionObservationKind::ExplicitReturn:
    return observation.valueType.has_value() &&
           isFunctionResultValueTypeWellFormed(
               *observation.valueType);

  case FunctionCompletionObservationKind::Diverges:
    return !observation.valueType.has_value();
  }

  return false;
}

[[nodiscard]] constexpr bool
isFunctionResultTypeAnalysisWellFormed(
    const FunctionResultTypeAnalysis& analysis) {
  using namespace
      function_completion_analysis_detail;

  if (!isKnown(analysis.evidence))
    return false;

  switch (analysis.evidence) {
  case FunctionResultTypeEvidenceKind::None:
  case FunctionResultTypeEvidenceKind::ProvenConflict:
    return !analysis.witness.has_value();

  case FunctionResultTypeEvidenceKind::Uniform:
    return analysis.witness.has_value() &&
           isFunctionResultValueTypeWellFormed(
               *analysis.witness);
  }

  return false;
}

[[nodiscard]] constexpr
std::optional<FunctionResultTypeAnalysis>
joinFunctionResultTypeAnalysis(
    const FunctionResultTypeAnalysis& lhs,
    const FunctionResultTypeAnalysis& rhs) {
  if (!isFunctionResultTypeAnalysisWellFormed(lhs) ||
      !isFunctionResultTypeAnalysisWellFormed(rhs))
    return std::nullopt;

  if (lhs.evidence ==
          FunctionResultTypeEvidenceKind::
              ProvenConflict ||
      rhs.evidence ==
          FunctionResultTypeEvidenceKind::
              ProvenConflict)
    return FunctionResultTypeAnalysis::
        provenConflict();

  if (lhs.evidence ==
      FunctionResultTypeEvidenceKind::None)
    return rhs;

  if (rhs.evidence ==
      FunctionResultTypeEvidenceKind::None)
    return lhs;

  if (!lhs.witness.has_value() ||
      !rhs.witness.has_value())
    return std::nullopt;

  if (*lhs.witness == *rhs.witness)
    return lhs;

  return FunctionResultTypeAnalysis::
      provenConflict();
}

[[nodiscard]] constexpr FunctionExitCoverage
joinFunctionExitCoverage(
    FunctionExitCoverage lhs,
    FunctionExitCoverage rhs) {
  return lhs == FunctionExitCoverage::Complete &&
                 rhs == FunctionExitCoverage::Complete
             ? FunctionExitCoverage::Complete
             : FunctionExitCoverage::Incomplete;
}

[[nodiscard]] constexpr bool
isFunctionCompletionAnalysisWellFormed(
    const FunctionCompletionAnalysis& analysis) {
  using namespace
      function_completion_analysis_detail;

  if (!isKnown(analysis.coverage) ||
      !isFunctionResultTypeAnalysisWellFormed(
          analysis.resultType))
    return false;

  // A complete function-completion analysis with no producing result evidence
  // must have observed divergence. This is the explicit AllDiverging state.
  //
  // Complete + None + no divergence is not a valid completed function-body
  // analysis.
  if (analysis.coverage ==
          FunctionExitCoverage::Complete &&
      analysis.resultType.evidence ==
          FunctionResultTypeEvidenceKind::None)
    return analysis.observedDivergence;

  return true;
}

[[nodiscard]] constexpr
std::optional<FunctionCompletionAnalysis>
joinFunctionCompletionAnalysis(
    const FunctionCompletionAnalysis& lhs,
    const FunctionCompletionAnalysis& rhs) {
  if (!isFunctionCompletionAnalysisWellFormed(lhs) ||
      !isFunctionCompletionAnalysisWellFormed(rhs))
    return std::nullopt;

  const auto joinedResultType =
      joinFunctionResultTypeAnalysis(
          lhs.resultType,
          rhs.resultType);

  if (!joinedResultType.has_value())
    return std::nullopt;

  const FunctionCompletionAnalysis joined{
      joinFunctionExitCoverage(
          lhs.coverage,
          rhs.coverage),
      *joinedResultType,
      lhs.observedDivergence ||
          rhs.observedDivergence,
  };

  if (!isFunctionCompletionAnalysisWellFormed(
          joined))
    return std::nullopt;

  return joined;
}

// Summarize a producer-supplied set of semantic exit observations.
//
// This is not a CFG producer. The caller must explicitly state whether the
// supplied observation set is complete. Future HIR/CFG analysis may become
// such a producer without changing this algebra.
[[nodiscard]] constexpr
std::optional<FunctionCompletionAnalysis>
analyzeFunctionCompletionObservations(
    std::span<const FunctionExitObservation>
        observations,
    FunctionExitCoverage coverage) {
  using namespace
      function_completion_analysis_detail;

  if (!isKnown(coverage))
    return std::nullopt;

  auto resultType =
      FunctionResultTypeAnalysis::noEvidence();

  bool observedDivergence = false;

  for (const auto& observation : observations) {
    if (!isFunctionExitObservationWellFormed(
            observation))
      return std::nullopt;

    if (observation.kind ==
        FunctionCompletionObservationKind::
            Diverges) {
      observedDivergence = true;
      continue;
    }

    if (!observation.valueType.has_value())
      return std::nullopt;

    const auto joined =
        joinFunctionResultTypeAnalysis(
            resultType,
            FunctionResultTypeAnalysis::uniform(
                *observation.valueType));

    if (!joined.has_value())
      return std::nullopt;

    resultType = *joined;
  }

  const FunctionCompletionAnalysis analysis{
      coverage,
      resultType,
      observedDivergence,
  };

  if (!isFunctionCompletionAnalysisWellFormed(
          analysis))
    return std::nullopt;

  return analysis;
}

[[nodiscard]] constexpr bool
isFunctionCompletionAllDiverging(
    const FunctionCompletionAnalysis& analysis) {
  return isFunctionCompletionAnalysisWellFormed(
             analysis) &&
         analysis.coverage ==
             FunctionExitCoverage::Complete &&
         analysis.resultType.evidence ==
             FunctionResultTypeEvidenceKind::None &&
         analysis.observedDivergence;
}

// A type conflict is decisive even under incomplete coverage.
//
// A uniform witness becomes conclusive for type inference only when exit
// coverage is complete.
[[nodiscard]] constexpr bool
isFunctionCompletionResultTypeConclusive(
    const FunctionCompletionAnalysis& analysis) {
  if (!isFunctionCompletionAnalysisWellFormed(
          analysis))
    return false;

  switch (analysis.resultType.evidence) {
  case FunctionResultTypeEvidenceKind::None:
    return false;

  case FunctionResultTypeEvidenceKind::Uniform:
    return analysis.coverage ==
           FunctionExitCoverage::Complete;

  case FunctionResultTypeEvidenceKind::ProvenConflict:
    return true;
  }

  return false;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_FUNCTIONCOMPLETIONANALYSIS_H
