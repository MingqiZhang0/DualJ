#ifndef DUALJ_SEMANTICS_RESULTANALYSIS_H
#define DUALJ_SEMANTICS_RESULTANALYSIS_H

#include "DualJ/Semantics/PublicContract.h"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace dualj::semantics {

// Coverage and evidence are deliberately independent.
//
// Coverage answers:
//
//   Have all reachable result-producing paths relevant to this analysis
//   been accounted for?
//
// Evidence answers:
//
//   What has already been proved by the paths that are known?
//
// Keeping these axes separate lets incomplete analysis preserve decisive
// evidence. In particular:
//
//   - two different precise result relations permanently prove
//     non-uniformity,
//   - both Owned and Borrowed permanently prove an ownership conflict.
//
// Unknown future paths cannot undo either fact.
enum class ResultAnalysisCoverage : std::uint8_t {
  Incomplete,
  Complete,
};

[[nodiscard]] constexpr bool
isKnownResultAnalysisCoverage(
    ResultAnalysisCoverage coverage) {
  switch (coverage) {
  case ResultAnalysisCoverage::Incomplete:
  case ResultAnalysisCoverage::Complete:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr ResultAnalysisCoverage
joinResultAnalysisCoverage(
    ResultAnalysisCoverage lhs,
    ResultAnalysisCoverage rhs) {
  return lhs == ResultAnalysisCoverage::Complete &&
                 rhs == ResultAnalysisCoverage::Complete
             ? ResultAnalysisCoverage::Complete
             : ResultAnalysisCoverage::Incomplete;
}

enum class ResultRelationEvidenceKind : std::uint8_t {
  None,
  Uniform,
  ProvenNonUniform,
};

[[nodiscard]] constexpr bool
isKnownResultRelationEvidenceKind(
    ResultRelationEvidenceKind kind) {
  switch (kind) {
  case ResultRelationEvidenceKind::None:
  case ResultRelationEvidenceKind::Uniform:
  case ResultRelationEvidenceKind::ProvenNonUniform:
    return true;
  }

  return false;
}

struct ResultRelationAnalysis {
  ResultAnalysisCoverage coverage;
  ResultRelationEvidenceKind evidence;

  // Present exactly for Uniform.
  //
  // The witness must be a precise body-analysis relation.
  // Public ResultRelation::Unspecified is never a Uniform analysis witness.
  std::optional<ResultRelation> witness;

  [[nodiscard]] static constexpr ResultRelationAnalysis
  unknown() {
    return ResultRelationAnalysis{
        ResultAnalysisCoverage::Incomplete,
        ResultRelationEvidenceKind::None,
        std::nullopt,
    };
  }

  [[nodiscard]] static constexpr ResultRelationAnalysis
  partialUniform(
      ResultRelation relation) {
    return ResultRelationAnalysis{
        ResultAnalysisCoverage::Incomplete,
        ResultRelationEvidenceKind::Uniform,
        relation,
    };
  }

  [[nodiscard]] static constexpr ResultRelationAnalysis
  completeUniform(
      ResultRelation relation) {
    return ResultRelationAnalysis{
        ResultAnalysisCoverage::Complete,
        ResultRelationEvidenceKind::Uniform,
        relation,
    };
  }

  [[nodiscard]] static constexpr ResultRelationAnalysis
  provenNonUniform(
      ResultAnalysisCoverage coverage) {
    return ResultRelationAnalysis{
        coverage,
        ResultRelationEvidenceKind::ProvenNonUniform,
        std::nullopt,
    };
  }

  friend constexpr bool operator==(
      const ResultRelationAnalysis&,
      const ResultRelationAnalysis&) = default;
};

[[nodiscard]] constexpr bool
isPreciseResultAnalysisRelation(
    const ResultRelation& relation,
    std::size_t parameterCount) {
  switch (relation.kind()) {
  case ResultRelation::Kind::SemanticallyIndependent:
    return !relation.parameterIndex().has_value();

  case ResultRelation::Kind::SameValueInstanceAsParameter:
  case ResultRelation::Kind::ViewOfParameter: {
    const auto parameter =
        relation.parameterIndex();

    return parameter.has_value() &&
           parameter->value() <
               parameterCount;
  }

  case ResultRelation::Kind::Unspecified:
    // Public Unspecified is an intentional contract envelope,
    // not a precise body-analysis witness.
    return false;
  }

  return false;
}

[[nodiscard]] constexpr bool
isResultRelationAnalysisWellFormed(
    const ResultRelationAnalysis& analysis,
    std::size_t parameterCount) {
  if (!isKnownResultAnalysisCoverage(
          analysis.coverage) ||
      !isKnownResultRelationEvidenceKind(
          analysis.evidence))
    return false;

  switch (analysis.evidence) {
  case ResultRelationEvidenceKind::None:
    // Complete + None would mean complete analysis of a result-producing
    // domain with no result witness. All-diverging flow remains a separate
    // control-flow state and must not be smuggled into this analysis value.
    return analysis.coverage ==
               ResultAnalysisCoverage::Incomplete &&
           !analysis.witness.has_value();

  case ResultRelationEvidenceKind::Uniform:
    return analysis.witness.has_value() &&
           isPreciseResultAnalysisRelation(
               *analysis.witness,
               parameterCount);

  case ResultRelationEvidenceKind::ProvenNonUniform:
    return !analysis.witness.has_value();
  }

  return false;
}

[[nodiscard]] constexpr
std::optional<ResultRelationAnalysis>
joinResultRelationAnalysis(
    const ResultRelationAnalysis& lhs,
    const ResultRelationAnalysis& rhs,
    std::size_t parameterCount) {
  if (!isResultRelationAnalysisWellFormed(
          lhs,
          parameterCount) ||
      !isResultRelationAnalysisWellFormed(
          rhs,
          parameterCount))
    return std::nullopt;

  const auto coverage =
      joinResultAnalysisCoverage(
          lhs.coverage,
          rhs.coverage);

  if (lhs.evidence ==
          ResultRelationEvidenceKind::
              ProvenNonUniform ||
      rhs.evidence ==
          ResultRelationEvidenceKind::
              ProvenNonUniform) {
    return ResultRelationAnalysis::
        provenNonUniform(coverage);
  }

  if (lhs.evidence ==
      ResultRelationEvidenceKind::None) {
    return ResultRelationAnalysis{
        coverage,
        rhs.evidence,
        rhs.witness,
    };
  }

  if (rhs.evidence ==
      ResultRelationEvidenceKind::None) {
    return ResultRelationAnalysis{
        coverage,
        lhs.evidence,
        lhs.witness,
    };
  }

  if (!lhs.witness.has_value() ||
      !rhs.witness.has_value())
    return std::nullopt;

  if (*lhs.witness == *rhs.witness) {
    return ResultRelationAnalysis{
        coverage,
        ResultRelationEvidenceKind::Uniform,
        lhs.witness,
    };
  }

  return ResultRelationAnalysis::
      provenNonUniform(coverage);
}

[[nodiscard]] constexpr bool
isResultRelationAnalysisConclusive(
    const ResultRelationAnalysis& analysis,
    std::size_t parameterCount) {
  if (!isResultRelationAnalysisWellFormed(
          analysis,
          parameterCount))
    return false;

  switch (analysis.evidence) {
  case ResultRelationEvidenceKind::None:
    return false;

  case ResultRelationEvidenceKind::Uniform:
    return analysis.coverage ==
           ResultAnalysisCoverage::Complete;

  case ResultRelationEvidenceKind::ProvenNonUniform:
    return true;
  }

  return false;
}

enum class ResultOwnershipEvidenceKind : std::uint8_t {
  None,
  Uniform,
  ProvenConflict,
};

[[nodiscard]] constexpr bool
isKnownResultOwnershipEvidenceKind(
    ResultOwnershipEvidenceKind kind) {
  switch (kind) {
  case ResultOwnershipEvidenceKind::None:
  case ResultOwnershipEvidenceKind::Uniform:
  case ResultOwnershipEvidenceKind::ProvenConflict:
    return true;
  }

  return false;
}

struct ResultOwnershipAnalysis {
  ResultAnalysisCoverage coverage;
  ResultOwnershipEvidenceKind evidence;

  // Present exactly for Uniform.
  std::optional<ResultOwnership> witness;

  [[nodiscard]] static constexpr ResultOwnershipAnalysis
  unknown() {
    return ResultOwnershipAnalysis{
        ResultAnalysisCoverage::Incomplete,
        ResultOwnershipEvidenceKind::None,
        std::nullopt,
    };
  }

  [[nodiscard]] static constexpr ResultOwnershipAnalysis
  partialUniform(
      ResultOwnership ownership) {
    return ResultOwnershipAnalysis{
        ResultAnalysisCoverage::Incomplete,
        ResultOwnershipEvidenceKind::Uniform,
        ownership,
    };
  }

  [[nodiscard]] static constexpr ResultOwnershipAnalysis
  completeUniform(
      ResultOwnership ownership) {
    return ResultOwnershipAnalysis{
        ResultAnalysisCoverage::Complete,
        ResultOwnershipEvidenceKind::Uniform,
        ownership,
    };
  }

  [[nodiscard]] static constexpr ResultOwnershipAnalysis
  provenConflict(
      ResultAnalysisCoverage coverage) {
    return ResultOwnershipAnalysis{
        coverage,
        ResultOwnershipEvidenceKind::ProvenConflict,
        std::nullopt,
    };
  }

  friend constexpr bool operator==(
      const ResultOwnershipAnalysis&,
      const ResultOwnershipAnalysis&) = default;
};

[[nodiscard]] constexpr bool
isKnownResultAnalysisOwnership(
    ResultOwnership ownership) {
  switch (ownership) {
  case ResultOwnership::Owned:
  case ResultOwnership::Borrowed:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isResultOwnershipAnalysisWellFormed(
    const ResultOwnershipAnalysis& analysis) {
  if (!isKnownResultAnalysisCoverage(
          analysis.coverage) ||
      !isKnownResultOwnershipEvidenceKind(
          analysis.evidence))
    return false;

  switch (analysis.evidence) {
  case ResultOwnershipEvidenceKind::None:
    return analysis.coverage ==
               ResultAnalysisCoverage::Incomplete &&
           !analysis.witness.has_value();

  case ResultOwnershipEvidenceKind::Uniform:
    return analysis.witness.has_value() &&
           isKnownResultAnalysisOwnership(
               *analysis.witness);

  case ResultOwnershipEvidenceKind::ProvenConflict:
    return !analysis.witness.has_value();
  }

  return false;
}

[[nodiscard]] constexpr
std::optional<ResultOwnershipAnalysis>
joinResultOwnershipAnalysis(
    const ResultOwnershipAnalysis& lhs,
    const ResultOwnershipAnalysis& rhs) {
  if (!isResultOwnershipAnalysisWellFormed(lhs) ||
      !isResultOwnershipAnalysisWellFormed(rhs))
    return std::nullopt;

  const auto coverage =
      joinResultAnalysisCoverage(
          lhs.coverage,
          rhs.coverage);

  if (lhs.evidence ==
          ResultOwnershipEvidenceKind::
              ProvenConflict ||
      rhs.evidence ==
          ResultOwnershipEvidenceKind::
              ProvenConflict) {
    return ResultOwnershipAnalysis::
        provenConflict(coverage);
  }

  if (lhs.evidence ==
      ResultOwnershipEvidenceKind::None) {
    return ResultOwnershipAnalysis{
        coverage,
        rhs.evidence,
        rhs.witness,
    };
  }

  if (rhs.evidence ==
      ResultOwnershipEvidenceKind::None) {
    return ResultOwnershipAnalysis{
        coverage,
        lhs.evidence,
        lhs.witness,
    };
  }

  if (!lhs.witness.has_value() ||
      !rhs.witness.has_value())
    return std::nullopt;

  if (*lhs.witness == *rhs.witness) {
    return ResultOwnershipAnalysis{
        coverage,
        ResultOwnershipEvidenceKind::Uniform,
        lhs.witness,
    };
  }

  return ResultOwnershipAnalysis::
      provenConflict(coverage);
}

[[nodiscard]] constexpr bool
isResultOwnershipAnalysisConclusive(
    const ResultOwnershipAnalysis& analysis) {
  if (!isResultOwnershipAnalysisWellFormed(
          analysis))
    return false;

  switch (analysis.evidence) {
  case ResultOwnershipEvidenceKind::None:
    return false;

  case ResultOwnershipEvidenceKind::Uniform:
    return analysis.coverage ==
           ResultAnalysisCoverage::Complete;

  case ResultOwnershipEvidenceKind::ProvenConflict:
    return true;
  }

  return false;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_RESULTANALYSIS_H
