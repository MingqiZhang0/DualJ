#include "DualJ/Semantics/ResultAnalysis.h"

#include <array>
#include <cstddef>

using namespace dualj::semantics;

namespace {

constexpr ContractParameterIndex parameter0{0};
constexpr ContractParameterIndex parameter1{1};

constexpr auto same0 =
    ResultRelation::sameValueInstanceAs(
        parameter0);

constexpr auto same1 =
    ResultRelation::sameValueInstanceAs(
        parameter1);

constexpr auto independent =
    ResultRelation::semanticallyIndependent();

constexpr bool relationJoinLawsHold() {
  constexpr std::array<ResultRelationAnalysis, 9>
      states{
          ResultRelationAnalysis::unknown(),
          ResultRelationAnalysis::partialUniform(
              same0),
          ResultRelationAnalysis::partialUniform(
              same1),
          ResultRelationAnalysis::partialUniform(
              independent),
          ResultRelationAnalysis::completeUniform(
              same0),
          ResultRelationAnalysis::completeUniform(
              same1),
          ResultRelationAnalysis::completeUniform(
              independent),
          ResultRelationAnalysis::provenNonUniform(
              ResultAnalysisCoverage::Incomplete),
          ResultRelationAnalysis::provenNonUniform(
              ResultAnalysisCoverage::Complete),
      };

  for (const auto& a : states) {
    const auto aa =
        joinResultRelationAnalysis(
            a,
            a,
            2);

    if (!aa.has_value() ||
        *aa != a)
      return false;

    for (const auto& b : states) {
      const auto ab =
          joinResultRelationAnalysis(
              a,
              b,
              2);

      const auto ba =
          joinResultRelationAnalysis(
              b,
              a,
              2);

      if (!ab.has_value() ||
          !ba.has_value() ||
          *ab != *ba)
        return false;

      for (const auto& c : states) {
        const auto abFirst =
            joinResultRelationAnalysis(
                a,
                b,
                2);

        const auto bcFirst =
            joinResultRelationAnalysis(
                b,
                c,
                2);

        if (!abFirst.has_value() ||
            !bcFirst.has_value())
          return false;

        const auto left =
            joinResultRelationAnalysis(
                *abFirst,
                c,
                2);

        const auto right =
            joinResultRelationAnalysis(
                a,
                *bcFirst,
                2);

        if (!left.has_value() ||
            !right.has_value() ||
            *left != *right)
          return false;
      }
    }
  }

  return true;
}

constexpr bool ownershipJoinLawsHold() {
  constexpr std::array<ResultOwnershipAnalysis, 7>
      states{
          ResultOwnershipAnalysis::unknown(),
          ResultOwnershipAnalysis::partialUniform(
              ResultOwnership::Owned),
          ResultOwnershipAnalysis::partialUniform(
              ResultOwnership::Borrowed),
          ResultOwnershipAnalysis::completeUniform(
              ResultOwnership::Owned),
          ResultOwnershipAnalysis::completeUniform(
              ResultOwnership::Borrowed),
          ResultOwnershipAnalysis::provenConflict(
              ResultAnalysisCoverage::Incomplete),
          ResultOwnershipAnalysis::provenConflict(
              ResultAnalysisCoverage::Complete),
      };

  for (const auto& a : states) {
    const auto aa =
        joinResultOwnershipAnalysis(
            a,
            a);

    if (!aa.has_value() ||
        *aa != a)
      return false;

    for (const auto& b : states) {
      const auto ab =
          joinResultOwnershipAnalysis(
              a,
              b);

      const auto ba =
          joinResultOwnershipAnalysis(
              b,
              a);

      if (!ab.has_value() ||
          !ba.has_value() ||
          *ab != *ba)
        return false;

      for (const auto& c : states) {
        const auto abFirst =
            joinResultOwnershipAnalysis(
                a,
                b);

        const auto bcFirst =
            joinResultOwnershipAnalysis(
                b,
                c);

        if (!abFirst.has_value() ||
            !bcFirst.has_value())
          return false;

        const auto left =
            joinResultOwnershipAnalysis(
                *abFirst,
                c);

        const auto right =
            joinResultOwnershipAnalysis(
                a,
                *bcFirst);

        if (!left.has_value() ||
            !right.has_value() ||
            *left != *right)
          return false;
      }
    }
  }

  return true;
}

static_assert(
    relationJoinLawsHold());

static_assert(
    ownershipJoinLawsHold());

static_assert(
    isResultRelationAnalysisWellFormed(
        ResultRelationAnalysis::unknown(),
        2));

static_assert(
    isResultRelationAnalysisWellFormed(
        ResultRelationAnalysis::completeUniform(
            same0),
        2));

static_assert(
    !isResultRelationAnalysisWellFormed(
        ResultRelationAnalysis::completeUniform(
            ResultRelation::unspecified()),
        2));

static_assert(
    !isResultRelationAnalysisWellFormed(
        ResultRelationAnalysis{
            ResultAnalysisCoverage::Complete,
            ResultRelationEvidenceKind::None,
            std::nullopt,
        },
        2));

static_assert(
    !isResultRelationAnalysisWellFormed(
        ResultRelationAnalysis::completeUniform(
            ResultRelation::sameValueInstanceAs(
                ContractParameterIndex{2})),
        2));

constexpr auto partialDifferentRelations =
    joinResultRelationAnalysis(
        ResultRelationAnalysis::partialUniform(
            same0),
        ResultRelationAnalysis::completeUniform(
            same1),
        2);

static_assert(
    partialDifferentRelations.has_value());

static_assert(
    partialDifferentRelations->coverage ==
    ResultAnalysisCoverage::Incomplete);

static_assert(
    partialDifferentRelations->evidence ==
    ResultRelationEvidenceKind::
        ProvenNonUniform);

constexpr auto nonUniformPlusUnknown =
    joinResultRelationAnalysis(
        *partialDifferentRelations,
        ResultRelationAnalysis::unknown(),
        2);

static_assert(
    nonUniformPlusUnknown.has_value());

static_assert(
    nonUniformPlusUnknown->evidence ==
    ResultRelationEvidenceKind::
        ProvenNonUniform);

static_assert(
    isResultOwnershipAnalysisWellFormed(
        ResultOwnershipAnalysis::unknown()));

static_assert(
    isResultOwnershipAnalysisWellFormed(
        ResultOwnershipAnalysis::completeUniform(
            ResultOwnership::Owned)));

static_assert(
    !isResultOwnershipAnalysisWellFormed(
        ResultOwnershipAnalysis{
            ResultAnalysisCoverage::Complete,
            ResultOwnershipEvidenceKind::None,
            std::nullopt,
        }));

constexpr auto partialOwnershipConflict =
    joinResultOwnershipAnalysis(
        ResultOwnershipAnalysis::partialUniform(
            ResultOwnership::Owned),
        ResultOwnershipAnalysis::completeUniform(
            ResultOwnership::Borrowed));

static_assert(
    partialOwnershipConflict.has_value());

static_assert(
    partialOwnershipConflict->coverage ==
    ResultAnalysisCoverage::Incomplete);

static_assert(
    partialOwnershipConflict->evidence ==
    ResultOwnershipEvidenceKind::
        ProvenConflict);

constexpr auto conflictPlusUnknown =
    joinResultOwnershipAnalysis(
        *partialOwnershipConflict,
        ResultOwnershipAnalysis::unknown());

static_assert(
    conflictPlusUnknown.has_value());

static_assert(
    conflictPlusUnknown->evidence ==
    ResultOwnershipEvidenceKind::
        ProvenConflict);

static_assert(
    !isResultRelationAnalysisConclusive(
        ResultRelationAnalysis::unknown(),
        2));

static_assert(
    !isResultRelationAnalysisConclusive(
        ResultRelationAnalysis::partialUniform(
            same0),
        2));

static_assert(
    isResultRelationAnalysisConclusive(
        ResultRelationAnalysis::completeUniform(
            same0),
        2));

static_assert(
    isResultRelationAnalysisConclusive(
        ResultRelationAnalysis::provenNonUniform(
            ResultAnalysisCoverage::Incomplete),
        2));

static_assert(
    !isResultOwnershipAnalysisConclusive(
        ResultOwnershipAnalysis::unknown()));

static_assert(
    !isResultOwnershipAnalysisConclusive(
        ResultOwnershipAnalysis::partialUniform(
            ResultOwnership::Owned)));

static_assert(
    isResultOwnershipAnalysisConclusive(
        ResultOwnershipAnalysis::completeUniform(
            ResultOwnership::Owned)));

static_assert(
    isResultOwnershipAnalysisConclusive(
        ResultOwnershipAnalysis::provenConflict(
            ResultAnalysisCoverage::Incomplete)));

static_assert(
    joinResultAnalysisCoverage(
        ResultAnalysisCoverage::Complete,
        ResultAnalysisCoverage::Complete) ==
    ResultAnalysisCoverage::Complete);

static_assert(
    joinResultAnalysisCoverage(
        ResultAnalysisCoverage::Complete,
        ResultAnalysisCoverage::Incomplete) ==
    ResultAnalysisCoverage::Incomplete);

} // namespace
