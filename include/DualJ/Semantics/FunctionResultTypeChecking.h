#ifndef DUALJ_SEMANTICS_FUNCTIONRESULTTYPECHECKING_H
#define DUALJ_SEMANTICS_FUNCTIONRESULTTYPECHECKING_H

#include "DualJ/Semantics/FunctionCompletionAnalysis.h"

#include <cstdint>
#include <optional>

namespace dualj::semantics {

// Result of checking signature result authority against function-body
// completion evidence.
//
// Incomplete:
//   observed evidence is compatible so far, but uncovered exits may still
//   change the answer.
//
// Satisfied:
//   a function result value type is resolved. For an inferred result it comes
//   from complete uniform body evidence. For an explicit all-diverging
//   function it comes solely from signature authority.
//
// InferenceUnavailableAllDiverging:
//   completion is known to be all-diverging, so there is no produced value
//   type from which an inferred function result could be resolved.
//
// InferredTypeConflict and ExplicitTypeMismatch are decisive even when exit
// coverage is incomplete.
enum class FunctionResultExpectationCheckKind
    : std::uint8_t {
  Incomplete,
  Satisfied,
  InferenceUnavailableAllDiverging,
  InferredTypeConflict,
  ExplicitTypeMismatch,
};

struct FunctionResultExpectationCheck {
  FunctionResultExpectationCheckKind kind;

  // Present exactly for Satisfied.
  std::optional<FunctionResultValueType>
      resolvedFunctionResultType;

  [[nodiscard]] static constexpr
  FunctionResultExpectationCheck incomplete() {
    return FunctionResultExpectationCheck{
        FunctionResultExpectationCheckKind::Incomplete,
        std::nullopt,
    };
  }

  [[nodiscard]] static constexpr
  FunctionResultExpectationCheck satisfied(
      FunctionResultValueType type) {
    return FunctionResultExpectationCheck{
        FunctionResultExpectationCheckKind::Satisfied,
        type,
    };
  }

  [[nodiscard]] static constexpr
  FunctionResultExpectationCheck
  inferenceUnavailableAllDiverging() {
    return FunctionResultExpectationCheck{
        FunctionResultExpectationCheckKind::
            InferenceUnavailableAllDiverging,
        std::nullopt,
    };
  }

  [[nodiscard]] static constexpr
  FunctionResultExpectationCheck
  inferredTypeConflict() {
    return FunctionResultExpectationCheck{
        FunctionResultExpectationCheckKind::
            InferredTypeConflict,
        std::nullopt,
    };
  }

  [[nodiscard]] static constexpr
  FunctionResultExpectationCheck
  explicitTypeMismatch() {
    return FunctionResultExpectationCheck{
        FunctionResultExpectationCheckKind::
            ExplicitTypeMismatch,
        std::nullopt,
    };
  }

  friend constexpr bool operator==(
      const FunctionResultExpectationCheck&,
      const FunctionResultExpectationCheck&) = default;
};

namespace function_result_type_checking_detail {

[[nodiscard]] constexpr bool
isKnown(
    FunctionResultExpectationCheckKind kind) {
  switch (kind) {
  case FunctionResultExpectationCheckKind::Incomplete:
  case FunctionResultExpectationCheckKind::Satisfied:
  case FunctionResultExpectationCheckKind::
      InferenceUnavailableAllDiverging:
  case FunctionResultExpectationCheckKind::
      InferredTypeConflict:
  case FunctionResultExpectationCheckKind::
      ExplicitTypeMismatch:
    return true;
  }

  return false;
}

} // namespace function_result_type_checking_detail

[[nodiscard]] constexpr bool
isFunctionResultExpectationCheckWellFormed(
    const FunctionResultExpectationCheck& check) {
  using namespace
      function_result_type_checking_detail;

  if (!isKnown(check.kind))
    return false;

  switch (check.kind) {
  case FunctionResultExpectationCheckKind::Satisfied:
    return check.resolvedFunctionResultType.has_value() &&
           isFunctionResultValueTypeWellFormed(
               *check.resolvedFunctionResultType);

  case FunctionResultExpectationCheckKind::Incomplete:
  case FunctionResultExpectationCheckKind::
      InferenceUnavailableAllDiverging:
  case FunctionResultExpectationCheckKind::
      InferredTypeConflict:
  case FunctionResultExpectationCheckKind::
      ExplicitTypeMismatch:
    return !check.resolvedFunctionResultType.has_value();
  }

  return false;
}

// Check signature result expectation against completion/type evidence.
//
// This function does not modify either input authority. In particular, an
// explicit result type satisfying an all-diverging body remains signature
// authority and is not written back as Uniform body evidence.
[[nodiscard]] constexpr
std::optional<FunctionResultExpectationCheck>
checkFunctionResultExpectation(
    const FunctionResultExpectation& expectation,
    const FunctionCompletionAnalysis& completion) {
  if (!isFunctionResultExpectationWellFormed(
          expectation) ||
      !isFunctionCompletionAnalysisWellFormed(
          completion))
    return std::nullopt;

  switch (expectation.kind) {
  case FunctionResultExpectationKind::Infer:
    switch (completion.resultType.evidence) {
    case FunctionResultTypeEvidenceKind::None:
      if (isFunctionCompletionAllDiverging(
              completion))
        return FunctionResultExpectationCheck::
            inferenceUnavailableAllDiverging();

      return FunctionResultExpectationCheck::
          incomplete();

    case FunctionResultTypeEvidenceKind::Uniform:
      if (completion.coverage ==
          FunctionExitCoverage::Incomplete)
        return FunctionResultExpectationCheck::
            incomplete();

      return FunctionResultExpectationCheck::satisfied(
          *completion.resultType.witness);

    case FunctionResultTypeEvidenceKind::ProvenConflict:
      return FunctionResultExpectationCheck::
          inferredTypeConflict();
    }

    return std::nullopt;

  case FunctionResultExpectationKind::Explicit: {
    const auto expectedType = *expectation.valueType;

    switch (completion.resultType.evidence) {
    case FunctionResultTypeEvidenceKind::None:
      if (isFunctionCompletionAllDiverging(
              completion))
        return FunctionResultExpectationCheck::satisfied(
            expectedType);

      return FunctionResultExpectationCheck::
          incomplete();

    case FunctionResultTypeEvidenceKind::Uniform:
      if (*completion.resultType.witness !=
          expectedType)
        return FunctionResultExpectationCheck::
            explicitTypeMismatch();

      if (completion.coverage ==
          FunctionExitCoverage::Incomplete)
        return FunctionResultExpectationCheck::
            incomplete();

      return FunctionResultExpectationCheck::satisfied(
          expectedType);

    case FunctionResultTypeEvidenceKind::ProvenConflict:
      return FunctionResultExpectationCheck::
          explicitTypeMismatch();
    }

    return std::nullopt;
  }
  }

  return std::nullopt;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_FUNCTIONRESULTTYPECHECKING_H
