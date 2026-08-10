#ifndef DUALJ_SEMANTICS_PARAMETERACCESSANALYSIS_H
#define DUALJ_SEMANTICS_PARAMETERACCESSANALYSIS_H

#include "DualJ/Semantics/FunctionBodySummary.h"

#include <cstdint>
#include <optional>

namespace dualj::semantics {

// Coverage describes whether the access analyzer has accounted for every
// operation that could affect the caller-visible logical value through the
// parameter capability.
//
// Incomplete is NOT an AccessPermission and is NOT public Contract
// Unspecified. It is analysis knowledge state only.
enum class ParameterAccessCoverage : std::uint8_t {
  Incomplete,
  Complete,
};

// Final axis-local evidence collected for one parameter.
//
// callerVisibleMutationObserved is positive evidence only.
//
// false means:
//   "no caller-visible logical mutation has been observed"
//
// not:
//   "caller-visible logical mutation has been proven impossible"
//
// Therefore false permits Known(Read) only when coverage is Complete.
struct ParameterAccessEvidence {
  ParameterAccessCoverage coverage;
  bool callerVisibleMutationObserved;

  friend constexpr bool operator==(
      const ParameterAccessEvidence&,
      const ParameterAccessEvidence&) = default;
};

namespace parameter_access_analysis_detail {

[[nodiscard]] constexpr bool
isKnown(ParameterAccessCoverage coverage) {
  switch (coverage) {
  case ParameterAccessCoverage::Incomplete:
  case ParameterAccessCoverage::Complete:
    return true;
  }

  return false;
}

} // namespace parameter_access_analysis_detail

// Convert completed axis-local evidence into FunctionBodySummary knowledge.
//
// AccessPermission is a ceiling:
//
//   Read
//     no caller-visible logical mutation is permitted through this parameter.
//     Actual reads are not required; an unused parameter may still be Read.
//
//   Mutate
//     caller-visible logical mutation is permitted.
//
// Positive mutation evidence saturates the current Access axis at Mutate,
// even if other portions of the body remain uncovered.
//
// Incomplete coverage without mutation evidence must remain Unknown.
[[nodiscard]] constexpr
std::optional<AnalysisFact<AccessPermission>>
analyzeParameterAccess(
    const ParameterAccessEvidence& evidence) {
  if (!parameter_access_analysis_detail::
          isKnown(evidence.coverage))
    return std::nullopt;

  if (evidence.callerVisibleMutationObserved) {
    return AnalysisFact<AccessPermission>::known(
        AccessPermission::Mutate);
  }

  if (evidence.coverage ==
      ParameterAccessCoverage::Complete) {
    return AnalysisFact<AccessPermission>::known(
        AccessPermission::Read);
  }

  return AnalysisFact<AccessPermission>::unknown();
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_PARAMETERACCESSANALYSIS_H
