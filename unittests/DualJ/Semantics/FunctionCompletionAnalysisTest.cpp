#include "DualJ/Semantics/FunctionCompletionAnalysis.h"

#include <array>
#include <cstddef>
#include <span>

using namespace dualj::semantics;

namespace {

constexpr auto unitType =
    FunctionResultValueType::unit();

constexpr auto floatType =
    FunctionResultValueType::mvm(
        MvmTypeKind::Float64);

constexpr auto vectorType =
    FunctionResultValueType::mvm(
        MvmTypeKind::VectorFloat64);

static_assert(unitType != floatType);
static_assert(floatType != vectorType);

constexpr auto normalFloat =
    FunctionExitObservation::normalTail(
        floatType);

constexpr auto returnFloat =
    FunctionExitObservation::explicitReturn(
        floatType);

constexpr auto normalUnit =
    FunctionExitObservation::normalTail(
        unitType);

constexpr auto diverges =
    FunctionExitObservation::diverges();

static_assert(
    isFunctionExitObservationWellFormed(
        normalFloat));

static_assert(
    isFunctionExitObservationWellFormed(
        returnFloat));

static_assert(
    isFunctionExitObservationWellFormed(
        normalUnit));

static_assert(
    isFunctionExitObservationWellFormed(
        diverges));

constexpr FunctionExitObservation
    invalidObservationKind{
        static_cast<
            FunctionCompletionObservationKind>(
            0xff),
        std::nullopt,
    };

static_assert(
    !isFunctionExitObservationWellFormed(
        invalidObservationKind));

constexpr FunctionExitObservation
    invalidNormalWithoutType{
        FunctionCompletionObservationKind::
            NormalTail,
        std::nullopt,
    };

static_assert(
    !isFunctionExitObservationWellFormed(
        invalidNormalWithoutType));

constexpr FunctionExitObservation
    invalidDivergesWithType{
        FunctionCompletionObservationKind::
            Diverges,
        unitType,
    };

static_assert(
    !isFunctionExitObservationWellFormed(
        invalidDivergesWithType));

constexpr FunctionResultValueType
    malformedResultType{
        FunctionResultValueTypeKind::Mvm,
        std::nullopt,
    };

constexpr FunctionExitObservation
    invalidNormalMalformedType{
        FunctionCompletionObservationKind::
            NormalTail,
        malformedResultType,
    };

static_assert(
    !isFunctionExitObservationWellFormed(
        invalidNormalMalformedType));

constexpr auto noTypeEvidence =
    FunctionResultTypeAnalysis::noEvidence();

constexpr auto uniformFloat =
    FunctionResultTypeAnalysis::uniform(
        floatType);

constexpr auto uniformUnit =
    FunctionResultTypeAnalysis::uniform(
        unitType);

constexpr auto typeConflict =
    FunctionResultTypeAnalysis::
        provenConflict();

static_assert(
    isFunctionResultTypeAnalysisWellFormed(
        noTypeEvidence));

static_assert(
    isFunctionResultTypeAnalysisWellFormed(
        uniformFloat));

static_assert(
    isFunctionResultTypeAnalysisWellFormed(
        uniformUnit));

static_assert(
    isFunctionResultTypeAnalysisWellFormed(
        typeConflict));

constexpr FunctionResultTypeAnalysis
    invalidNoneWithWitness{
        FunctionResultTypeEvidenceKind::None,
        floatType,
    };

static_assert(
    !isFunctionResultTypeAnalysisWellFormed(
        invalidNoneWithWitness));

constexpr FunctionResultTypeAnalysis
    invalidUniformWithoutWitness{
        FunctionResultTypeEvidenceKind::Uniform,
        std::nullopt,
    };

static_assert(
    !isFunctionResultTypeAnalysisWellFormed(
        invalidUniformWithoutWitness));

constexpr FunctionResultTypeAnalysis
    invalidConflictWithWitness{
        FunctionResultTypeEvidenceKind::
            ProvenConflict,
        unitType,
    };

static_assert(
    !isFunctionResultTypeAnalysisWellFormed(
        invalidConflictWithWitness));

constexpr auto joinedSameType =
    joinFunctionResultTypeAnalysis(
        uniformFloat,
        uniformFloat);

static_assert(joinedSameType.has_value());
static_assert(*joinedSameType == uniformFloat);

constexpr auto joinedDifferentTypes =
    joinFunctionResultTypeAnalysis(
        uniformFloat,
        uniformUnit);

static_assert(
    joinedDifferentTypes.has_value());

static_assert(
    joinedDifferentTypes->evidence ==
    FunctionResultTypeEvidenceKind::
        ProvenConflict);

constexpr auto conflictPlusNone =
    joinFunctionResultTypeAnalysis(
        typeConflict,
        noTypeEvidence);

static_assert(conflictPlusNone.has_value());
static_assert(*conflictPlusNone == typeConflict);

constexpr auto unknownCompletion =
    FunctionCompletionAnalysis::unknown();

constexpr auto allDivergingCompletion =
    FunctionCompletionAnalysis::
        allDiverging();

static_assert(
    isFunctionCompletionAnalysisWellFormed(
        unknownCompletion));

static_assert(
    isFunctionCompletionAnalysisWellFormed(
        allDivergingCompletion));

static_assert(
    isFunctionCompletionAllDiverging(
        allDivergingCompletion));

static_assert(
    !isFunctionCompletionAllDiverging(
        unknownCompletion));

constexpr FunctionCompletionAnalysis
    invalidCompleteNoResultNoDivergence{
        FunctionExitCoverage::Complete,
        FunctionResultTypeAnalysis::noEvidence(),
        false,
    };

static_assert(
    !isFunctionCompletionAnalysisWellFormed(
        invalidCompleteNoResultNoDivergence));

constexpr FunctionCompletionAnalysis
    invalidCoverage{
        static_cast<FunctionExitCoverage>(0xff),
        FunctionResultTypeAnalysis::uniform(
            floatType),
        false,
    };

static_assert(
    !isFunctionCompletionAnalysisWellFormed(
        invalidCoverage));

constexpr std::array<
    FunctionExitObservation,
    1>
    normalFloatObservations{
        normalFloat,
    };

constexpr std::array<
    FunctionExitObservation,
    1>
    returnFloatObservations{
        returnFloat,
    };

constexpr auto normalFloatComplete =
    analyzeFunctionCompletionObservations(
        std::span<
            const FunctionExitObservation>{
            normalFloatObservations},
        FunctionExitCoverage::Complete);

constexpr auto returnFloatComplete =
    analyzeFunctionCompletionObservations(
        std::span<
            const FunctionExitObservation>{
            returnFloatObservations},
        FunctionExitCoverage::Complete);

static_assert(
    normalFloatComplete.has_value());

static_assert(
    returnFloatComplete.has_value());

// Completion channel must not alter result-type analysis.
static_assert(
    *normalFloatComplete ==
    *returnFloatComplete);

static_assert(
    normalFloatComplete->resultType.evidence ==
    FunctionResultTypeEvidenceKind::Uniform);

static_assert(
    normalFloatComplete->resultType.witness ==
    floatType);

static_assert(
    !normalFloatComplete
         ->observedDivergence);

static_assert(
    isFunctionCompletionResultTypeConclusive(
        *normalFloatComplete));

constexpr std::array<
    FunctionExitObservation,
    2>
    producingPlusDivergence{
        normalFloat,
        diverges,
    };

constexpr auto producingPlusDivergenceComplete =
    analyzeFunctionCompletionObservations(
        std::span<
            const FunctionExitObservation>{
            producingPlusDivergence},
        FunctionExitCoverage::Complete);

static_assert(
    producingPlusDivergenceComplete.has_value());

static_assert(
    producingPlusDivergenceComplete
        ->resultType.witness ==
    floatType);

static_assert(
    producingPlusDivergenceComplete
        ->observedDivergence);

static_assert(
    !isFunctionCompletionAllDiverging(
        *producingPlusDivergenceComplete));

static_assert(
    isFunctionCompletionResultTypeConclusive(
        *producingPlusDivergenceComplete));

constexpr std::array<
    FunctionExitObservation,
    2>
    allDivergingObservations{
        diverges,
        diverges,
    };

constexpr auto allDivergingObserved =
    analyzeFunctionCompletionObservations(
        std::span<
            const FunctionExitObservation>{
            allDivergingObservations},
        FunctionExitCoverage::Complete);

static_assert(
    allDivergingObserved.has_value());

static_assert(
    *allDivergingObserved ==
    FunctionCompletionAnalysis::
        allDiverging());

static_assert(
    isFunctionCompletionAllDiverging(
        *allDivergingObserved));

static_assert(
    !isFunctionCompletionResultTypeConclusive(
        *allDivergingObserved));

constexpr auto partialDivergence =
    analyzeFunctionCompletionObservations(
        std::span<
            const FunctionExitObservation>{
            allDivergingObservations},
        FunctionExitCoverage::Incomplete);

static_assert(partialDivergence.has_value());

static_assert(
    partialDivergence->coverage ==
    FunctionExitCoverage::Incomplete);

static_assert(
    partialDivergence->resultType.evidence ==
    FunctionResultTypeEvidenceKind::None);

static_assert(
    partialDivergence->observedDivergence);

static_assert(
    !isFunctionCompletionAllDiverging(
        *partialDivergence));

constexpr auto partialFloat =
    analyzeFunctionCompletionObservations(
        std::span<
            const FunctionExitObservation>{
            normalFloatObservations},
        FunctionExitCoverage::Incomplete);

static_assert(partialFloat.has_value());

static_assert(
    partialFloat->resultType.witness ==
    floatType);

static_assert(
    !isFunctionCompletionResultTypeConclusive(
        *partialFloat));

constexpr std::array<
    FunctionExitObservation,
    2>
    conflictingObservations{
        normalFloat,
        normalUnit,
    };

constexpr auto partialConflict =
    analyzeFunctionCompletionObservations(
        std::span<
            const FunctionExitObservation>{
            conflictingObservations},
        FunctionExitCoverage::Incomplete);

static_assert(partialConflict.has_value());

static_assert(
    partialConflict->resultType.evidence ==
    FunctionResultTypeEvidenceKind::
        ProvenConflict);

// Conflict is decisive even while coverage remains incomplete.
static_assert(
    isFunctionCompletionResultTypeConclusive(
        *partialConflict));

constexpr auto completeConflict =
    analyzeFunctionCompletionObservations(
        std::span<
            const FunctionExitObservation>{
            conflictingObservations},
        FunctionExitCoverage::Complete);

static_assert(completeConflict.has_value());

static_assert(
    completeConflict->resultType.evidence ==
    FunctionResultTypeEvidenceKind::
        ProvenConflict);

constexpr std::array<
    FunctionExitObservation,
    0>
    emptyObservations{};

constexpr auto emptyIncomplete =
    analyzeFunctionCompletionObservations(
        std::span<
            const FunctionExitObservation>{
            emptyObservations},
        FunctionExitCoverage::Incomplete);

static_assert(emptyIncomplete.has_value());

static_assert(
    *emptyIncomplete ==
    FunctionCompletionAnalysis::unknown());

// Complete coverage with neither a produced result nor divergence evidence is
// not a valid completed function-body analysis.
constexpr auto emptyComplete =
    analyzeFunctionCompletionObservations(
        std::span<
            const FunctionExitObservation>{
            emptyObservations},
        FunctionExitCoverage::Complete);

static_assert(!emptyComplete.has_value());

constexpr auto invalidCoverageAnalysis =
    analyzeFunctionCompletionObservations(
        std::span<
            const FunctionExitObservation>{
            normalFloatObservations},
        static_cast<FunctionExitCoverage>(0xff));

static_assert(
    !invalidCoverageAnalysis.has_value());

constexpr std::array<
    FunctionCompletionAnalysis,
    13>
    joinLawStates{
        FunctionCompletionAnalysis::unknown(),
        FunctionCompletionAnalysis{
            FunctionExitCoverage::Incomplete,
            FunctionResultTypeAnalysis::noEvidence(),
            true,
        },
        FunctionCompletionAnalysis{
            FunctionExitCoverage::Incomplete,
            FunctionResultTypeAnalysis::uniform(
                floatType),
            false,
        },
        FunctionCompletionAnalysis{
            FunctionExitCoverage::Incomplete,
            FunctionResultTypeAnalysis::uniform(
                floatType),
            true,
        },
        FunctionCompletionAnalysis{
            FunctionExitCoverage::Incomplete,
            FunctionResultTypeAnalysis::uniform(
                unitType),
            false,
        },
        FunctionCompletionAnalysis{
            FunctionExitCoverage::Incomplete,
            FunctionResultTypeAnalysis::
                provenConflict(),
            false,
        },
        FunctionCompletionAnalysis{
            FunctionExitCoverage::Incomplete,
            FunctionResultTypeAnalysis::
                provenConflict(),
            true,
        },
        FunctionCompletionAnalysis{
            FunctionExitCoverage::Complete,
            FunctionResultTypeAnalysis::uniform(
                floatType),
            false,
        },
        FunctionCompletionAnalysis{
            FunctionExitCoverage::Complete,
            FunctionResultTypeAnalysis::uniform(
                floatType),
            true,
        },
        FunctionCompletionAnalysis{
            FunctionExitCoverage::Complete,
            FunctionResultTypeAnalysis::uniform(
                unitType),
            false,
        },
        FunctionCompletionAnalysis{
            FunctionExitCoverage::Complete,
            FunctionResultTypeAnalysis::
                provenConflict(),
            false,
        },
        FunctionCompletionAnalysis{
            FunctionExitCoverage::Complete,
            FunctionResultTypeAnalysis::
                provenConflict(),
            true,
        },
        FunctionCompletionAnalysis::
            allDiverging(),
    };

// Pair laws are evaluated independently from associativity so the compile-time
// certificate stays within the compiler's default constexpr step budget.
//
// This does not reduce the state space.
constexpr bool completionJoinPairLawsHold() {
  for (const auto& a : joinLawStates) {
    if (!isFunctionCompletionAnalysisWellFormed(a))
      return false;

    const auto aa =
        joinFunctionCompletionAnalysis(
            a,
            a);

    if (!aa.has_value() ||
        *aa != a)
      return false;

    for (const auto& b : joinLawStates) {
      if (!isFunctionCompletionAnalysisWellFormed(b))
        return false;

      const auto ab =
          joinFunctionCompletionAnalysis(
              a,
              b);

      const auto ba =
          joinFunctionCompletionAnalysis(
              b,
              a);

      if (!ab.has_value() ||
          !ba.has_value() ||
          *ab != *ba)
        return false;
    }
  }

  return true;
}

static_assert(completionJoinPairLawsHold());

// Preserve the complete 13^3 associativity certificate, but partition it by
// the left-hand state.
//
// A single 13^3 constexpr evaluation exceeds Clang's default step budget
// because every join also performs nested well-formedness validation.
// Partitioning resets that implementation budget for each independent
// static_assert without dropping any semantic case.
template <std::size_t LeftIndex>
constexpr bool
completionJoinAssociativityForLeft() {
  static_assert(
      LeftIndex < joinLawStates.size());

  const auto& a =
      joinLawStates[LeftIndex];

  if (!isFunctionCompletionAnalysisWellFormed(a))
    return false;

  for (const auto& b : joinLawStates) {
    if (!isFunctionCompletionAnalysisWellFormed(b))
      return false;

    for (const auto& c : joinLawStates) {
      if (!isFunctionCompletionAnalysisWellFormed(c))
        return false;

      const auto ab =
          joinFunctionCompletionAnalysis(
              a,
              b);

      const auto bc =
          joinFunctionCompletionAnalysis(
              b,
              c);

      if (!ab.has_value() ||
          !bc.has_value())
        return false;

      const auto left =
          joinFunctionCompletionAnalysis(
              *ab,
              c);

      const auto right =
          joinFunctionCompletionAnalysis(
              a,
              *bc);

      if (!left.has_value() ||
          !right.has_value() ||
          *left != *right)
        return false;
    }
  }

  return true;
}

// 13 independent constant evaluations:
//
//   13 * (13 * 13) = 2197
//
// so this is exactly the same exhaustive associativity state space as the
// original monolithic certificate.
static_assert(
    completionJoinAssociativityForLeft<0>());
static_assert(
    completionJoinAssociativityForLeft<1>());
static_assert(
    completionJoinAssociativityForLeft<2>());
static_assert(
    completionJoinAssociativityForLeft<3>());
static_assert(
    completionJoinAssociativityForLeft<4>());
static_assert(
    completionJoinAssociativityForLeft<5>());
static_assert(
    completionJoinAssociativityForLeft<6>());
static_assert(
    completionJoinAssociativityForLeft<7>());
static_assert(
    completionJoinAssociativityForLeft<8>());
static_assert(
    completionJoinAssociativityForLeft<9>());
static_assert(
    completionJoinAssociativityForLeft<10>());
static_assert(
    completionJoinAssociativityForLeft<11>());
static_assert(
    completionJoinAssociativityForLeft<12>());

} // namespace
