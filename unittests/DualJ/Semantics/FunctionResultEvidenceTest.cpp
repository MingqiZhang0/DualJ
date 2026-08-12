#include "DualJ/Semantics/FunctionResultEvidence.h"

#include <array>
#include <cstddef>
#include <cstdlib>

using namespace dualj::semantics;

namespace {

constexpr auto resultType =
    FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64);

constexpr auto incompleteCompletion =
    FunctionCompletionAnalysis{
        FunctionExitCoverage::Incomplete,
        FunctionResultTypeAnalysis::uniform(resultType),
        false,
    };

constexpr auto completeCompletion =
    FunctionCompletionAnalysis{
        FunctionExitCoverage::Complete,
        FunctionResultTypeAnalysis::uniform(resultType),
        false,
    };

constexpr auto independent =
    FunctionResultRelation::semanticallyIndependent();
constexpr auto same10 =
    FunctionResultRelation::sameValueInstanceAs(
        ValueInstanceId{10});
constexpr auto same20 =
    FunctionResultRelation::sameValueInstanceAs(
        ValueInstanceId{20});
constexpr auto view10 =
    FunctionResultRelation::viewOf(ValueInstanceId{10});
constexpr auto view20 =
    FunctionResultRelation::viewOf(ValueInstanceId{20});

constexpr std::array<FunctionResultOwnershipAnalysis, 7>
    ownershipStates{
        FunctionResultOwnershipAnalysis::unknown(),
        FunctionResultOwnershipAnalysis::uniform(
            FunctionExitCoverage::Incomplete,
            FunctionResultOwnership::Owned),
        FunctionResultOwnershipAnalysis::uniform(
            FunctionExitCoverage::Incomplete,
            FunctionResultOwnership::Borrowed),
        FunctionResultOwnershipAnalysis::uniform(
            FunctionExitCoverage::Complete,
            FunctionResultOwnership::Owned),
        FunctionResultOwnershipAnalysis::uniform(
            FunctionExitCoverage::Complete,
            FunctionResultOwnership::Borrowed),
        FunctionResultOwnershipAnalysis::provenConflict(
            FunctionExitCoverage::Incomplete),
        FunctionResultOwnershipAnalysis::provenConflict(
            FunctionExitCoverage::Complete),
    };

constexpr std::array<FunctionResultRelation, 5>
    relationWitnesses{
        independent,
        same10,
        same20,
        view10,
        view20,
    };

constexpr std::array<FunctionResultRelationAnalysis, 13>
makeRelationStates() {
  std::array<FunctionResultRelationAnalysis, 13> states{};
  std::size_t next = 0;
  states[next++] = FunctionResultRelationAnalysis::unknown();
  for (const auto relation : relationWitnesses) {
    states[next++] = FunctionResultRelationAnalysis::uniform(
        FunctionExitCoverage::Incomplete,
        relation);
    states[next++] = FunctionResultRelationAnalysis::uniform(
        FunctionExitCoverage::Complete,
        relation);
  }
  states[next++] = FunctionResultRelationAnalysis::provenNonUniform(
      FunctionExitCoverage::Incomplete);
  states[next++] = FunctionResultRelationAnalysis::provenNonUniform(
      FunctionExitCoverage::Complete);
  return states;
}

const std::array<FunctionResultLifetimeAnalysis, 7>
    lifetimeStates{
        FunctionResultLifetimeAnalysis::unknown(),
        FunctionResultLifetimeAnalysis::uniform(
            FunctionExitCoverage::Incomplete,
            ValueInstanceId{10}),
        FunctionResultLifetimeAnalysis::uniform(
            FunctionExitCoverage::Incomplete,
            ValueInstanceId{20}),
        FunctionResultLifetimeAnalysis::uniform(
            FunctionExitCoverage::Complete,
            ValueInstanceId{10}),
        FunctionResultLifetimeAnalysis::uniform(
            FunctionExitCoverage::Complete,
            ValueInstanceId{20}),
        FunctionResultLifetimeAnalysis::provenNonUniform(
            FunctionExitCoverage::Incomplete,
            {ValueInstanceId{10}, ValueInstanceId{20}}),
        FunctionResultLifetimeAnalysis::provenNonUniform(
            FunctionExitCoverage::Complete,
            {ValueInstanceId{10}, ValueInstanceId{20}}),
    };

constexpr auto relationStates = makeRelationStates();

template <typename T, std::size_t N, typename Join, typename Validator>
constexpr bool pairJoinLawsHold(
    const std::array<T, N>& states,
    Join join,
    Validator validator) {
  for (const auto& a : states) {
    if (!validator(a))
      return false;

    const auto aa = join(a, a);
    if (!aa.has_value() || *aa != a)
      return false;

    for (const auto& b : states) {
      const auto ab = join(a, b);
      const auto ba = join(b, a);
      if (!ab.has_value() || !ba.has_value() || *ab != *ba)
        return false;
    }
  }
  return true;
}

template <std::size_t LeftIndex, typename T, std::size_t N,
          typename Join>
constexpr bool associativityForLeft(
    const std::array<T, N>& states,
    Join join) {
  const auto& a = states[LeftIndex];
  for (const auto& b : states) {
    for (const auto& c : states) {
      const auto ab = join(a, b);
      const auto bc = join(b, c);
      if (!ab.has_value() || !bc.has_value())
        return false;
      const auto left = join(*ab, c);
      const auto right = join(a, *bc);
      if (!left.has_value() || !right.has_value() || *left != *right)
        return false;
    }
  }
  return true;
}

static_assert(pairJoinLawsHold(
    ownershipStates,
    joinFunctionResultOwnershipAnalysis,
    isFunctionResultOwnershipAnalysisWellFormed));
static_assert(pairJoinLawsHold(
    relationStates,
    joinFunctionResultRelationAnalysis,
    isFunctionResultRelationAnalysisWellFormed));
#define DUALJ_ASSERT_ASSOCIATIVE_FOR_7_STATES(states, join)                 \
  static_assert(associativityForLeft<0>(states, join));                    \
  static_assert(associativityForLeft<1>(states, join));                    \
  static_assert(associativityForLeft<2>(states, join));                    \
  static_assert(associativityForLeft<3>(states, join));                    \
  static_assert(associativityForLeft<4>(states, join));                    \
  static_assert(associativityForLeft<5>(states, join));                    \
  static_assert(associativityForLeft<6>(states, join))

DUALJ_ASSERT_ASSOCIATIVE_FOR_7_STATES(
    ownershipStates,
    joinFunctionResultOwnershipAnalysis);

#define DUALJ_ASSERT_RELATION_ASSOCIATIVE(index)                           \
  static_assert(associativityForLeft<index>(                               \
      relationStates,                                                      \
      joinFunctionResultRelationAnalysis))

DUALJ_ASSERT_RELATION_ASSOCIATIVE(0);
DUALJ_ASSERT_RELATION_ASSOCIATIVE(1);
DUALJ_ASSERT_RELATION_ASSOCIATIVE(2);
DUALJ_ASSERT_RELATION_ASSOCIATIVE(3);
DUALJ_ASSERT_RELATION_ASSOCIATIVE(4);
DUALJ_ASSERT_RELATION_ASSOCIATIVE(5);
DUALJ_ASSERT_RELATION_ASSOCIATIVE(6);
DUALJ_ASSERT_RELATION_ASSOCIATIVE(7);
DUALJ_ASSERT_RELATION_ASSOCIATIVE(8);
DUALJ_ASSERT_RELATION_ASSOCIATIVE(9);
DUALJ_ASSERT_RELATION_ASSOCIATIVE(10);
DUALJ_ASSERT_RELATION_ASSOCIATIVE(11);
DUALJ_ASSERT_RELATION_ASSOCIATIVE(12);

#undef DUALJ_ASSERT_RELATION_ASSOCIATIVE
#undef DUALJ_ASSERT_ASSOCIATIVE_FOR_7_STATES

const std::array<FunctionResultEvidence, 8>
    aggregateStates{
        FunctionResultEvidence::unknown(),
        FunctionResultEvidence::allDiverging(),
        FunctionResultEvidence{
            incompleteCompletion,
            FunctionResultOwnershipAnalysis::uniform(
                FunctionExitCoverage::Incomplete,
                FunctionResultOwnership::Owned),
            FunctionResultRelationAnalysis::uniform(
                FunctionExitCoverage::Incomplete,
                independent),
            FunctionResultLifetimeAnalysis::unknown(),
        },
        FunctionResultEvidence{
            incompleteCompletion,
            FunctionResultOwnershipAnalysis::uniform(
                FunctionExitCoverage::Incomplete,
                FunctionResultOwnership::Borrowed),
            FunctionResultRelationAnalysis::uniform(
                FunctionExitCoverage::Incomplete,
                view10),
            FunctionResultLifetimeAnalysis::uniform(
                FunctionExitCoverage::Incomplete,
                ValueInstanceId{10}),
        },
        FunctionResultEvidence{
            incompleteCompletion,
            FunctionResultOwnershipAnalysis::provenConflict(
                FunctionExitCoverage::Incomplete),
            FunctionResultRelationAnalysis::provenNonUniform(
                FunctionExitCoverage::Incomplete),
            FunctionResultLifetimeAnalysis::provenNonUniform(
                FunctionExitCoverage::Incomplete,
                {ValueInstanceId{10}, ValueInstanceId{20}}),
        },
        FunctionResultEvidence{
            completeCompletion,
            FunctionResultOwnershipAnalysis::uniform(
                FunctionExitCoverage::Complete,
                FunctionResultOwnership::Owned),
            FunctionResultRelationAnalysis::uniform(
                FunctionExitCoverage::Complete,
                independent),
            FunctionResultLifetimeAnalysis::noProducedResult(),
        },
        FunctionResultEvidence{
            completeCompletion,
            FunctionResultOwnershipAnalysis::uniform(
                FunctionExitCoverage::Complete,
                FunctionResultOwnership::Borrowed),
            FunctionResultRelationAnalysis::uniform(
                FunctionExitCoverage::Complete,
                view10),
            FunctionResultLifetimeAnalysis::uniform(
                FunctionExitCoverage::Complete,
                ValueInstanceId{10}),
        },
        FunctionResultEvidence{
            completeCompletion,
            FunctionResultOwnershipAnalysis::uniform(
                FunctionExitCoverage::Complete,
                FunctionResultOwnership::Borrowed),
            FunctionResultRelationAnalysis::uniform(
                FunctionExitCoverage::Complete,
                view20),
            FunctionResultLifetimeAnalysis::uniform(
                FunctionExitCoverage::Complete,
                ValueInstanceId{20}),
        },
    };

constexpr FunctionResultRelation malformedRelation{
    FunctionResultRelationKind::SemanticallyIndependent,
    ValueInstanceId{10},
};
static_assert(!isFunctionResultRelationWellFormed(malformedRelation));

constexpr FunctionResultOwnershipAnalysis malformedOwnership{
    FunctionExitCoverage::Complete,
    static_cast<FunctionResultOwnershipEvidenceKind>(0xff),
    std::nullopt,
};
static_assert(!isFunctionResultOwnershipAnalysisWellFormed(malformedOwnership));

constexpr auto normalOwnedObservation =
    FunctionResultExitObservation::normalTail(
        resultType,
        FunctionResultOwnership::Owned,
        independent);
constexpr auto returnedOwnedObservation =
    FunctionResultExitObservation::explicitReturn(
        resultType,
        FunctionResultOwnership::Owned,
        independent);
constexpr auto divergenceObservation =
    FunctionResultExitObservation::diverges();

static_assert(isFunctionResultExitObservationWellFormed(
    normalOwnedObservation));
static_assert(isFunctionResultExitObservationWellFormed(
    returnedOwnedObservation));
static_assert(isFunctionResultExitObservationWellFormed(
    divergenceObservation));

constexpr std::array<FunctionResultExitObservation, 1> normalOnly{
    normalOwnedObservation,
};
constexpr std::array<FunctionResultExitObservation, 1> returnOnly{
    returnedOwnedObservation,
};
constexpr auto normalSummary = analyzeFunctionResultExitObservations(
    normalOnly,
    FunctionExitCoverage::Complete);
constexpr auto returnSummary = analyzeFunctionResultExitObservations(
    returnOnly,
    FunctionExitCoverage::Complete);
static_assert(normalSummary.has_value());
static_assert(returnSummary.has_value());
static_assert(*normalSummary == *returnSummary);

constexpr auto borrowed10 = FunctionResultExitObservation::normalTail(
    resultType,
    FunctionResultOwnership::Borrowed,
    view10,
    ValueInstanceId{10});
constexpr auto borrowed20 = FunctionResultExitObservation::explicitReturn(
    resultType,
    FunctionResultOwnership::Borrowed,
    view20,
    ValueInstanceId{20});
constexpr std::array<FunctionResultExitObservation, 3> pathOrderA{
    borrowed10,
    divergenceObservation,
    borrowed20,
};
constexpr std::array<FunctionResultExitObservation, 3> pathOrderB{
    borrowed20,
    borrowed10,
    divergenceObservation,
};
const auto pathSummaryA = analyzeFunctionResultExitObservations(
    pathOrderA,
    FunctionExitCoverage::Complete);
const auto pathSummaryB = analyzeFunctionResultExitObservations(
    pathOrderB,
    FunctionExitCoverage::Complete);
constexpr std::array<FunctionResultExitObservation, 3> conflictPaths{
    normalOwnedObservation,
    borrowed10,
    divergenceObservation,
};
constexpr auto incompleteConflictSummary =
    analyzeFunctionResultExitObservations(
        conflictPaths,
        FunctionExitCoverage::Incomplete);
static_assert(incompleteConflictSummary.has_value());
static_assert(incompleteConflictSummary->ownership.evidence ==
              FunctionResultOwnershipEvidenceKind::ProvenConflict);
static_assert(incompleteConflictSummary->completion.observedDivergence);

constexpr std::array<FunctionResultExitObservation, 1> divergenceOnly{
    divergenceObservation,
};
constexpr auto completeDivergenceOnly =
    analyzeFunctionResultExitObservations(
        divergenceOnly,
        FunctionExitCoverage::Complete);
constexpr auto incompleteDivergenceOnly =
    analyzeFunctionResultExitObservations(
        divergenceOnly,
        FunctionExitCoverage::Incomplete);
static_assert(completeDivergenceOnly.has_value());
static_assert(*completeDivergenceOnly == FunctionResultEvidence::allDiverging());
static_assert(incompleteDivergenceOnly.has_value());
static_assert(!isFunctionCompletionAllDiverging(
    incompleteDivergenceOnly->completion));

constexpr FunctionResultExitObservation malformedBorrowedWithoutLifetime{
    FunctionExitObservation::normalTail(resultType),
    FunctionResultOwnership::Borrowed,
    view10,
    std::nullopt,
};
static_assert(!isFunctionResultExitObservationWellFormed(
    malformedBorrowedWithoutLifetime));

constexpr FunctionResultRelationAnalysis malformedUniformRelation{
    FunctionExitCoverage::Incomplete,
    FunctionResultRelationEvidenceKind::Uniform,
    std::nullopt,
};
static_assert(!isFunctionResultRelationAnalysisWellFormed(
    malformedUniformRelation));

constexpr FunctionResultLifetimeAnalysis malformedLifetimePayload{
    FunctionExitCoverage::Incomplete,
    FunctionResultLifetimeEvidenceKind::None,
    ValueInstanceId{10},
    {},
};
static_assert(!isFunctionResultLifetimeAnalysisWellFormed(
    malformedLifetimePayload));

constexpr FunctionResultEvidence mismatchedCoverage{
    completeCompletion,
    FunctionResultOwnershipAnalysis::uniform(
        FunctionExitCoverage::Incomplete,
        FunctionResultOwnership::Owned),
    FunctionResultRelationAnalysis::uniform(
        FunctionExitCoverage::Complete,
        independent),
    FunctionResultLifetimeAnalysis::noProducedResult(),
};
static_assert(!isFunctionResultEvidenceWellFormed(mismatchedCoverage));

constexpr FunctionResultEvidence borrowedWithoutLifetime{
    completeCompletion,
    FunctionResultOwnershipAnalysis::uniform(
        FunctionExitCoverage::Complete,
        FunctionResultOwnership::Borrowed),
    FunctionResultRelationAnalysis::uniform(
        FunctionExitCoverage::Complete,
        view10),
    FunctionResultLifetimeAnalysis::noProducedResult(),
};
static_assert(!isFunctionResultEvidenceWellFormed(borrowedWithoutLifetime));

constexpr FunctionResultEvidence ownedWithLifetime{
    completeCompletion,
    FunctionResultOwnershipAnalysis::uniform(
        FunctionExitCoverage::Complete,
        FunctionResultOwnership::Owned),
    FunctionResultRelationAnalysis::uniform(
        FunctionExitCoverage::Complete,
        independent),
    FunctionResultLifetimeAnalysis::uniform(
        FunctionExitCoverage::Complete,
        ValueInstanceId{10}),
};
static_assert(!isFunctionResultEvidenceWellFormed(ownedWithLifetime));

template <typename T, std::size_t N, typename Join>
bool allAssociativityLawsHold(
    const std::array<T, N>& states,
    Join join) {
  for (const auto& a : states) {
    for (const auto& b : states) {
      for (const auto& c : states) {
        const auto ab = join(a, b);
        const auto bc = join(b, c);
        if (!ab.has_value() || !bc.has_value())
          return false;
        const auto left = join(*ab, c);
        const auto right = join(a, *bc);
        if (!left.has_value() || !right.has_value() || *left != *right)
          return false;
      }
    }
  }
  return true;
}

bool dynamicEvidenceCertificatesHold() {
  if (!pairJoinLawsHold(
          lifetimeStates,
          joinFunctionResultLifetimeAnalysis,
          isFunctionResultLifetimeAnalysisWellFormed) ||
      !allAssociativityLawsHold(
          lifetimeStates,
          joinFunctionResultLifetimeAnalysis) ||
      !pairJoinLawsHold(
          aggregateStates,
          joinFunctionResultEvidence,
          isFunctionResultEvidenceWellFormed) ||
      !allAssociativityLawsHold(
          aggregateStates,
          joinFunctionResultEvidence))
    return false;

  if (!pathSummaryA.has_value() ||
      !pathSummaryB.has_value() ||
      *pathSummaryA != *pathSummaryB ||
      !pathSummaryA->completion.observedDivergence ||
      pathSummaryA->relation.evidence !=
          FunctionResultRelationEvidenceKind::ProvenNonUniform ||
      pathSummaryA->lifetime.evidence !=
          FunctionResultLifetimeEvidenceKind::ProvenNonUniform ||
      pathSummaryA->lifetime.nonUniformSources.size() != 2)
    return false;

  return true;
}

struct DynamicEvidenceCertificateGuard {
  DynamicEvidenceCertificateGuard() {
    if (!dynamicEvidenceCertificatesHold())
      std::abort();
  }
};

const DynamicEvidenceCertificateGuard dynamicEvidenceCertificateGuard{};

} // namespace
