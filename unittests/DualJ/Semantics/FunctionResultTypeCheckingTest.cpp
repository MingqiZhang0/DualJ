#include "DualJ/Semantics/FunctionResultTypeChecking.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>

using namespace dualj::semantics;

namespace {

constexpr auto unitType =
    FunctionResultValueType::unit();

constexpr auto floatType =
    FunctionResultValueType::mvm(
        MvmTypeKind::Float64);

constexpr auto infer =
    FunctionResultExpectation::infer();

constexpr auto explicitFloat =
    FunctionResultExpectation::explicitType(
        floatType);

constexpr auto explicitUnit =
    FunctionResultExpectation::explicitType(
        unitType);

constexpr auto unknownCompletion =
    FunctionCompletionAnalysis::unknown();

constexpr FunctionCompletionAnalysis
    incompleteDivergenceOnly{
        FunctionExitCoverage::Incomplete,
        FunctionResultTypeAnalysis::noEvidence(),
        true,
    };

constexpr FunctionCompletionAnalysis
    incompleteFloat{
        FunctionExitCoverage::Incomplete,
        FunctionResultTypeAnalysis::uniform(
            floatType),
        false,
    };

constexpr FunctionCompletionAnalysis
    completeFloat{
        FunctionExitCoverage::Complete,
        FunctionResultTypeAnalysis::uniform(
            floatType),
        false,
    };

constexpr FunctionCompletionAnalysis
    completeFloatWithDivergence{
        FunctionExitCoverage::Complete,
        FunctionResultTypeAnalysis::uniform(
            floatType),
        true,
    };

constexpr FunctionCompletionAnalysis
    incompleteUnit{
        FunctionExitCoverage::Incomplete,
        FunctionResultTypeAnalysis::uniform(
            unitType),
        false,
    };

constexpr FunctionCompletionAnalysis
    completeUnit{
        FunctionExitCoverage::Complete,
        FunctionResultTypeAnalysis::uniform(
            unitType),
        false,
    };

constexpr FunctionCompletionAnalysis
    incompleteConflict{
        FunctionExitCoverage::Incomplete,
        FunctionResultTypeAnalysis::
            provenConflict(),
        false,
    };

constexpr FunctionCompletionAnalysis
    completeConflict{
        FunctionExitCoverage::Complete,
        FunctionResultTypeAnalysis::
            provenConflict(),
        false,
    };

constexpr auto allDiverging =
    FunctionCompletionAnalysis::allDiverging();

static_assert(
    isFunctionCompletionAnalysisWellFormed(
        incompleteDivergenceOnly));

static_assert(
    isFunctionCompletionAnalysisWellFormed(
        incompleteFloat));

static_assert(
    isFunctionCompletionAnalysisWellFormed(
        completeFloat));

static_assert(
    isFunctionCompletionAnalysisWellFormed(
        completeFloatWithDivergence));

static_assert(
    isFunctionCompletionAnalysisWellFormed(
        incompleteUnit));

static_assert(
    isFunctionCompletionAnalysisWellFormed(
        completeUnit));

static_assert(
    isFunctionCompletionAnalysisWellFormed(
        incompleteConflict));

static_assert(
    isFunctionCompletionAnalysisWellFormed(
        completeConflict));

constexpr auto inferUnknown =
    checkFunctionResultExpectation(
        infer,
        unknownCompletion);

static_assert(inferUnknown.has_value());
static_assert(
    *inferUnknown ==
    FunctionResultExpectationCheck::incomplete());

constexpr auto inferIncompleteFloat =
    checkFunctionResultExpectation(
        infer,
        incompleteFloat);

static_assert(inferIncompleteFloat.has_value());
static_assert(
    *inferIncompleteFloat ==
    FunctionResultExpectationCheck::incomplete());

constexpr auto inferCompleteFloat =
    checkFunctionResultExpectation(
        infer,
        completeFloat);

static_assert(inferCompleteFloat.has_value());
static_assert(
    *inferCompleteFloat ==
    FunctionResultExpectationCheck::satisfied(
        floatType));

constexpr auto inferCompleteFloatWithDivergence =
    checkFunctionResultExpectation(
        infer,
        completeFloatWithDivergence);

static_assert(
    inferCompleteFloatWithDivergence.has_value());
static_assert(
    *inferCompleteFloatWithDivergence ==
    FunctionResultExpectationCheck::satisfied(
        floatType));

constexpr auto inferIncompleteConflict =
    checkFunctionResultExpectation(
        infer,
        incompleteConflict);

static_assert(inferIncompleteConflict.has_value());
static_assert(
    *inferIncompleteConflict ==
    FunctionResultExpectationCheck::
        inferredTypeConflict());

constexpr auto inferCompleteConflict =
    checkFunctionResultExpectation(
        infer,
        completeConflict);

static_assert(inferCompleteConflict.has_value());
static_assert(
    *inferCompleteConflict ==
    FunctionResultExpectationCheck::
        inferredTypeConflict());

constexpr auto inferAllDiverging =
    checkFunctionResultExpectation(
        infer,
        allDiverging);

static_assert(inferAllDiverging.has_value());
static_assert(
    *inferAllDiverging ==
    FunctionResultExpectationCheck::
        inferenceUnavailableAllDiverging());

constexpr auto explicitFloatIncompleteFloat =
    checkFunctionResultExpectation(
        explicitFloat,
        incompleteFloat);

static_assert(
    explicitFloatIncompleteFloat.has_value());
static_assert(
    *explicitFloatIncompleteFloat ==
    FunctionResultExpectationCheck::incomplete());

constexpr auto explicitFloatIncompleteUnit =
    checkFunctionResultExpectation(
        explicitFloat,
        incompleteUnit);

static_assert(
    explicitFloatIncompleteUnit.has_value());
static_assert(
    *explicitFloatIncompleteUnit ==
    FunctionResultExpectationCheck::
        explicitTypeMismatch());

constexpr auto explicitFloatIncompleteConflict =
    checkFunctionResultExpectation(
        explicitFloat,
        incompleteConflict);

static_assert(
    explicitFloatIncompleteConflict.has_value());
static_assert(
    *explicitFloatIncompleteConflict ==
    FunctionResultExpectationCheck::
        explicitTypeMismatch());

constexpr auto explicitFloatCompleteFloat =
    checkFunctionResultExpectation(
        explicitFloat,
        completeFloat);

static_assert(
    explicitFloatCompleteFloat.has_value());
static_assert(
    *explicitFloatCompleteFloat ==
    FunctionResultExpectationCheck::satisfied(
        floatType));

constexpr auto explicitFloatCompleteUnit =
    checkFunctionResultExpectation(
        explicitFloat,
        completeUnit);

static_assert(
    explicitFloatCompleteUnit.has_value());
static_assert(
    *explicitFloatCompleteUnit ==
    FunctionResultExpectationCheck::
        explicitTypeMismatch());

constexpr auto explicitFloatCompleteConflict =
    checkFunctionResultExpectation(
        explicitFloat,
        completeConflict);

static_assert(
    explicitFloatCompleteConflict.has_value());
static_assert(
    *explicitFloatCompleteConflict ==
    FunctionResultExpectationCheck::
        explicitTypeMismatch());

constexpr auto explicitFloatAllDiverging =
    checkFunctionResultExpectation(
        explicitFloat,
        allDiverging);

static_assert(
    explicitFloatAllDiverging.has_value());
static_assert(
    *explicitFloatAllDiverging ==
    FunctionResultExpectationCheck::satisfied(
        floatType));

constexpr auto explicitUnitAllDiverging =
    checkFunctionResultExpectation(
        explicitUnit,
        allDiverging);

static_assert(explicitUnitAllDiverging.has_value());
static_assert(
    *explicitUnitAllDiverging ==
    FunctionResultExpectationCheck::satisfied(
        unitType));

// Signature authority resolves Explicit(T) + AllDiverging without changing
// the independently preserved body completion state.
static_assert(
    allDiverging ==
    FunctionCompletionAnalysis::allDiverging());
static_assert(
    allDiverging.resultType.evidence ==
    FunctionResultTypeEvidenceKind::None);

constexpr auto explicitFloatIncompleteDivergenceOnly =
    checkFunctionResultExpectation(
        explicitFloat,
        incompleteDivergenceOnly);

static_assert(
    explicitFloatIncompleteDivergenceOnly.has_value());
static_assert(
    *explicitFloatIncompleteDivergenceOnly ==
    FunctionResultExpectationCheck::incomplete());

static_assert(
    isFunctionResultExpectationCheckWellFormed(
        FunctionResultExpectationCheck::incomplete()));

static_assert(
    isFunctionResultExpectationCheckWellFormed(
        FunctionResultExpectationCheck::satisfied(
            floatType)));

static_assert(
    isFunctionResultExpectationCheckWellFormed(
        FunctionResultExpectationCheck::
            inferenceUnavailableAllDiverging()));

static_assert(
    isFunctionResultExpectationCheckWellFormed(
        FunctionResultExpectationCheck::
            inferredTypeConflict()));

static_assert(
    isFunctionResultExpectationCheckWellFormed(
        FunctionResultExpectationCheck::
            explicitTypeMismatch()));

constexpr FunctionResultExpectationCheck
    invalidSatisfiedWithoutType{
        FunctionResultExpectationCheckKind::Satisfied,
        std::nullopt,
    };

static_assert(
    !isFunctionResultExpectationCheckWellFormed(
        invalidSatisfiedWithoutType));

constexpr FunctionResultExpectationCheck
    invalidNonSatisfiedWithType{
        FunctionResultExpectationCheckKind::Incomplete,
        floatType,
    };

static_assert(
    !isFunctionResultExpectationCheckWellFormed(
        invalidNonSatisfiedWithType));

constexpr FunctionResultValueType malformedType{
    FunctionResultValueTypeKind::Mvm,
    std::nullopt,
};

constexpr FunctionResultExpectationCheck
    invalidSatisfiedWithMalformedType{
        FunctionResultExpectationCheckKind::Satisfied,
        malformedType,
    };

static_assert(
    !isFunctionResultExpectationCheckWellFormed(
        invalidSatisfiedWithMalformedType));

constexpr FunctionResultExpectationCheck
    invalidCheckKind{
        static_cast<
            FunctionResultExpectationCheckKind>(0xff),
        std::nullopt,
    };

static_assert(
    !isFunctionResultExpectationCheckWellFormed(
        invalidCheckKind));

constexpr FunctionResultExpectation
    malformedExpectation{
        FunctionResultExpectationKind::Explicit,
        std::nullopt,
    };

static_assert(
    !checkFunctionResultExpectation(
         malformedExpectation,
         completeFloat)
         .has_value());

constexpr FunctionResultExpectation
    invalidExpectationKind{
        static_cast<
            FunctionResultExpectationKind>(0xff),
        std::nullopt,
    };

static_assert(
    !checkFunctionResultExpectation(
         invalidExpectationKind,
         completeFloat)
         .has_value());

constexpr FunctionCompletionAnalysis
    malformedCompletion{
        FunctionExitCoverage::Complete,
        FunctionResultTypeAnalysis::noEvidence(),
        false,
    };

static_assert(
    !checkFunctionResultExpectation(
         infer,
         malformedCompletion)
         .has_value());

constexpr FunctionCompletionAnalysis
    invalidCoverageCompletion{
        static_cast<FunctionExitCoverage>(0xff),
        FunctionResultTypeAnalysis::uniform(
            floatType),
        false,
    };

static_assert(
    !checkFunctionResultExpectation(
         infer,
         invalidCoverageCompletion)
         .has_value());

constexpr FunctionCompletionAnalysis
    invalidEvidenceCompletion{
        FunctionExitCoverage::Incomplete,
        FunctionResultTypeAnalysis{
            static_cast<
                FunctionResultTypeEvidenceKind>(0xff),
            std::nullopt,
        },
        false,
    };

static_assert(
    !checkFunctionResultExpectation(
         explicitFloat,
         invalidEvidenceCompletion)
         .has_value());

// Exhaustive finite-state certificate for every currently legal function
// result value type and every well-formed representative completion state.
// The expected answer is computed by an independent oracle which does not
// call checkFunctionResultExpectation().
constexpr std::array<FunctionResultValueType, 5>
    allResultTypes{
        FunctionResultValueType::unit(),
        FunctionResultValueType::mvm(
            MvmTypeKind::Float64),
        FunctionResultValueType::mvm(
            MvmTypeKind::Int64),
        FunctionResultValueType::mvm(
            MvmTypeKind::Bool),
        FunctionResultValueType::mvm(
            MvmTypeKind::VectorFloat64),
    };

constexpr std::array<FunctionResultExpectation, 6>
makeAllExpectations() {
  return {
      FunctionResultExpectation::infer(),
      FunctionResultExpectation::explicitType(
          allResultTypes[0]),
      FunctionResultExpectation::explicitType(
          allResultTypes[1]),
      FunctionResultExpectation::explicitType(
          allResultTypes[2]),
      FunctionResultExpectation::explicitType(
          allResultTypes[3]),
      FunctionResultExpectation::explicitType(
          allResultTypes[4]),
  };
}

constexpr std::array<FunctionCompletionAnalysis, 27>
makeAllRepresentativeCompletionStates() {
  std::array<FunctionCompletionAnalysis, 27>
      states{};
  std::size_t next = 0;

  for (const auto type : allResultTypes) {
    for (const auto coverage : {
             FunctionExitCoverage::Incomplete,
             FunctionExitCoverage::Complete}) {
      for (const bool divergence : {false, true}) {
        states[next++] = FunctionCompletionAnalysis{
            coverage,
            FunctionResultTypeAnalysis::uniform(
                type),
            divergence,
        };
      }
    }
  }

  for (const bool divergence : {false, true}) {
    states[next++] = FunctionCompletionAnalysis{
        FunctionExitCoverage::Incomplete,
        FunctionResultTypeAnalysis::noEvidence(),
        divergence,
    };
  }

  for (const auto coverage : {
           FunctionExitCoverage::Incomplete,
           FunctionExitCoverage::Complete}) {
    for (const bool divergence : {false, true}) {
      states[next++] = FunctionCompletionAnalysis{
          coverage,
          FunctionResultTypeAnalysis::provenConflict(),
          divergence,
      };
    }
  }

  states[next++] =
      FunctionCompletionAnalysis::allDiverging();

  return states;
}

constexpr FunctionResultExpectationCheck
independentExpectationOracle(
    const FunctionResultExpectation& expectation,
    const FunctionCompletionAnalysis& completion) {
  const bool explicitExpectation =
      expectation.kind ==
      FunctionResultExpectationKind::Explicit;

  if (completion.resultType.evidence ==
      FunctionResultTypeEvidenceKind::ProvenConflict) {
    return explicitExpectation
               ? FunctionResultExpectationCheck::
                     explicitTypeMismatch()
               : FunctionResultExpectationCheck::
                     inferredTypeConflict();
  }

  if (completion.resultType.evidence ==
      FunctionResultTypeEvidenceKind::None) {
    if (completion.coverage ==
            FunctionExitCoverage::Complete &&
        completion.observedDivergence) {
      return explicitExpectation
                 ? FunctionResultExpectationCheck::satisfied(
                       *expectation.valueType)
                 : FunctionResultExpectationCheck::
                       inferenceUnavailableAllDiverging();
    }

    return FunctionResultExpectationCheck::incomplete();
  }

  const auto observedType =
      *completion.resultType.witness;

  if (explicitExpectation &&
      observedType != *expectation.valueType) {
    return FunctionResultExpectationCheck::
        explicitTypeMismatch();
  }

  if (completion.coverage ==
      FunctionExitCoverage::Incomplete) {
    return FunctionResultExpectationCheck::incomplete();
  }

  return FunctionResultExpectationCheck::satisfied(
      explicitExpectation
          ? *expectation.valueType
          : observedType);
}

constexpr auto allExpectations =
    makeAllExpectations();

constexpr auto allCompletionStates =
    makeAllRepresentativeCompletionStates();

constexpr bool exhaustiveExpectationMatrixHolds() {
  for (const auto& completion :
       allCompletionStates) {
    if (!isFunctionCompletionAnalysisWellFormed(
            completion))
      return false;

    for (const auto& expectation :
         allExpectations) {
      if (!isFunctionResultExpectationWellFormed(
              expectation))
        return false;

      const auto actual =
          checkFunctionResultExpectation(
              expectation,
              completion);

      if (!actual.has_value() ||
          !isFunctionResultExpectationCheckWellFormed(
              *actual) ||
          *actual != independentExpectationOracle(
                         expectation,
                         completion))
        return false;

      if (expectation.kind ==
              FunctionResultExpectationKind::Explicit &&
          actual->kind ==
              FunctionResultExpectationCheckKind::Satisfied &&
          actual->resolvedFunctionResultType !=
              expectation.valueType)
        return false;

      if (expectation.kind ==
              FunctionResultExpectationKind::Infer &&
          isFunctionCompletionAllDiverging(
              completion) &&
          actual->resolvedFunctionResultType.has_value())
        return false;
    }
  }

  return true;
}

// 27 completion states * 6 expectations = 162 exact cells.
static_assert(exhaustiveExpectationMatrixHolds());

constexpr bool divergenceDoesNotChangeUniformOutcome() {
  for (const auto type : allResultTypes) {
    for (const auto coverage : {
             FunctionExitCoverage::Incomplete,
             FunctionExitCoverage::Complete}) {
      const FunctionCompletionAnalysis withoutDivergence{
          coverage,
          FunctionResultTypeAnalysis::uniform(type),
          false,
      };

      const FunctionCompletionAnalysis withDivergence{
          coverage,
          FunctionResultTypeAnalysis::uniform(type),
          true,
      };

      for (const auto& expectation :
           allExpectations) {
        if (checkFunctionResultExpectation(
                expectation,
                withoutDivergence) !=
            checkFunctionResultExpectation(
                expectation,
                withDivergence))
          return false;
      }
    }
  }

  return true;
}

static_assert(divergenceDoesNotChangeUniformOutcome());

constexpr bool completionChannelsTypeCheckIdentically() {
  for (const auto type : allResultTypes) {
    const std::array<FunctionExitObservation, 1>
        normalTail{
            FunctionExitObservation::normalTail(type),
        };

    const std::array<FunctionExitObservation, 1>
        explicitReturn{
            FunctionExitObservation::explicitReturn(type),
        };

    const auto tailAnalysis =
        analyzeFunctionCompletionObservations(
            std::span<const FunctionExitObservation>{
                normalTail},
            FunctionExitCoverage::Complete);

    const auto returnAnalysis =
        analyzeFunctionCompletionObservations(
            std::span<const FunctionExitObservation>{
                explicitReturn},
            FunctionExitCoverage::Complete);

    if (!tailAnalysis.has_value() ||
        !returnAnalysis.has_value() ||
        *tailAnalysis != *returnAnalysis)
      return false;

    for (const auto& expectation :
         allExpectations) {
      if (checkFunctionResultExpectation(
              expectation,
              *tailAnalysis) !=
          checkFunctionResultExpectation(
              expectation,
              *returnAnalysis))
        return false;
    }
  }

  return true;
}

// 5 result types * 6 expectations = 30 channel-equivalence cells.
static_assert(completionChannelsTypeCheckIdentically());

} // namespace
