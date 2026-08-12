#ifndef DUALJ_SEMANTICS_FUNCTIONRESULTEVIDENCE_H
#define DUALJ_SEMANTICS_FUNCTIONRESULTEVIDENCE_H

#include "DualJ/Semantics/FunctionCompletionAnalysis.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace dualj::semantics {

// Internal function-result ownership. This is upstream semantic evidence,
// not the public CCIR ResultOwnership enum.
enum class FunctionResultOwnership : std::uint8_t {
  Owned,
  Borrowed,
};

enum class FunctionResultOwnershipEvidenceKind : std::uint8_t {
  None,
  Uniform,
  ProvenConflict,
};

struct FunctionResultOwnershipAnalysis {
  FunctionExitCoverage coverage;
  FunctionResultOwnershipEvidenceKind evidence;
  std::optional<FunctionResultOwnership> witness;

  [[nodiscard]] static constexpr
  FunctionResultOwnershipAnalysis unknown() {
    return FunctionResultOwnershipAnalysis{
        FunctionExitCoverage::Incomplete,
        FunctionResultOwnershipEvidenceKind::None,
        std::nullopt,
    };
  }

  [[nodiscard]] static constexpr
  FunctionResultOwnershipAnalysis noProducedResult() {
    return FunctionResultOwnershipAnalysis{
        FunctionExitCoverage::Complete,
        FunctionResultOwnershipEvidenceKind::None,
        std::nullopt,
    };
  }

  [[nodiscard]] static constexpr
  FunctionResultOwnershipAnalysis uniform(
      FunctionExitCoverage coverage,
      FunctionResultOwnership ownership) {
    return FunctionResultOwnershipAnalysis{
        coverage,
        FunctionResultOwnershipEvidenceKind::Uniform,
        ownership,
    };
  }

  [[nodiscard]] static constexpr
  FunctionResultOwnershipAnalysis provenConflict(
      FunctionExitCoverage coverage) {
    return FunctionResultOwnershipAnalysis{
        coverage,
        FunctionResultOwnershipEvidenceKind::ProvenConflict,
        std::nullopt,
    };
  }

  friend constexpr bool operator==(
      const FunctionResultOwnershipAnalysis&,
      const FunctionResultOwnershipAnalysis&) = default;
};

// Internal result relation witnesses use semantic value identity. Compiler
// identities are projected to caller-visible parameter positions only at the
// public boundary.
enum class FunctionResultRelationKind : std::uint8_t {
  SemanticallyIndependent,
  SameValueInstanceAs,
  ViewOf,
};

struct FunctionResultRelation {
  FunctionResultRelationKind kind;

  // Present exactly for SameValueInstanceAs and ViewOf.
  std::optional<ValueInstanceId> source;

  [[nodiscard]] static constexpr FunctionResultRelation
  semanticallyIndependent() {
    return FunctionResultRelation{
        FunctionResultRelationKind::SemanticallyIndependent,
        std::nullopt,
    };
  }

  [[nodiscard]] static constexpr FunctionResultRelation
  sameValueInstanceAs(ValueInstanceId source) {
    return FunctionResultRelation{
        FunctionResultRelationKind::SameValueInstanceAs,
        source,
    };
  }

  [[nodiscard]] static constexpr FunctionResultRelation
  viewOf(ValueInstanceId source) {
    return FunctionResultRelation{
        FunctionResultRelationKind::ViewOf,
        source,
    };
  }

  friend constexpr bool operator==(
      const FunctionResultRelation&,
      const FunctionResultRelation&) = default;
};

enum class FunctionResultRelationEvidenceKind : std::uint8_t {
  None,
  Uniform,
  ProvenNonUniform,
};

struct FunctionResultRelationAnalysis {
  FunctionExitCoverage coverage;
  FunctionResultRelationEvidenceKind evidence;
  std::optional<FunctionResultRelation> witness;

  [[nodiscard]] static constexpr
  FunctionResultRelationAnalysis unknown() {
    return FunctionResultRelationAnalysis{
        FunctionExitCoverage::Incomplete,
        FunctionResultRelationEvidenceKind::None,
        std::nullopt,
    };
  }

  [[nodiscard]] static constexpr
  FunctionResultRelationAnalysis noProducedResult() {
    return FunctionResultRelationAnalysis{
        FunctionExitCoverage::Complete,
        FunctionResultRelationEvidenceKind::None,
        std::nullopt,
    };
  }

  [[nodiscard]] static constexpr
  FunctionResultRelationAnalysis uniform(
      FunctionExitCoverage coverage,
      FunctionResultRelation relation) {
    return FunctionResultRelationAnalysis{
        coverage,
        FunctionResultRelationEvidenceKind::Uniform,
        relation,
    };
  }

  [[nodiscard]] static constexpr
  FunctionResultRelationAnalysis provenNonUniform(
      FunctionExitCoverage coverage) {
    return FunctionResultRelationAnalysis{
        coverage,
        FunctionResultRelationEvidenceKind::ProvenNonUniform,
        std::nullopt,
    };
  }

  friend constexpr bool operator==(
      const FunctionResultRelationAnalysis&,
      const FunctionResultRelationAnalysis&) = default;
};

// The lifetime witness is the root semantic ValueInstance on which a
// borrowed result depends. Its eventual classification as caller-retained,
// local, consumed, or unknown belongs to lifetime-provenance resolution.
enum class FunctionResultLifetimeEvidenceKind : std::uint8_t {
  None,
  Uniform,
  ProvenNonUniform,
};

struct FunctionResultLifetimeAnalysis {
  FunctionExitCoverage coverage;
  FunctionResultLifetimeEvidenceKind evidence;
  std::optional<ValueInstanceId> source;

  // Sorted, duplicate-free, and present exactly for ProvenNonUniform.
  // Unlike relation non-uniformity, lifetime roots remain individually
  // relevant because CCIR can publish multiple lifetime dependencies.
  std::vector<ValueInstanceId> nonUniformSources;

  [[nodiscard]] static constexpr
  FunctionResultLifetimeAnalysis unknown() {
    return FunctionResultLifetimeAnalysis{
        FunctionExitCoverage::Incomplete,
        FunctionResultLifetimeEvidenceKind::None,
        std::nullopt,
        {},
    };
  }

  [[nodiscard]] static constexpr
  FunctionResultLifetimeAnalysis noProducedResult() {
    return FunctionResultLifetimeAnalysis{
        FunctionExitCoverage::Complete,
        FunctionResultLifetimeEvidenceKind::None,
        std::nullopt,
        {},
    };
  }

  [[nodiscard]] static constexpr
  FunctionResultLifetimeAnalysis uniform(
      FunctionExitCoverage coverage,
      ValueInstanceId source) {
    return FunctionResultLifetimeAnalysis{
        coverage,
        FunctionResultLifetimeEvidenceKind::Uniform,
        source,
        {},
    };
  }

  [[nodiscard]] static constexpr
  FunctionResultLifetimeAnalysis provenNonUniform(
      FunctionExitCoverage coverage,
      std::vector<ValueInstanceId> sources) {
    for (std::size_t i = 0; i < sources.size(); ++i) {
      for (std::size_t j = i + 1; j < sources.size(); ++j) {
        if (sources[j] < sources[i]) {
          const auto temporary = sources[i];
          sources[i] = sources[j];
          sources[j] = temporary;
        }
      }
    }

    std::vector<ValueInstanceId> unique;
    unique.reserve(sources.size());
    for (const auto source : sources) {
      if (unique.empty() || unique.back() != source)
        unique.push_back(source);
    }

    return FunctionResultLifetimeAnalysis{
        coverage,
        FunctionResultLifetimeEvidenceKind::ProvenNonUniform,
        std::nullopt,
        std::move(unique),
    };
  }

  friend constexpr bool operator==(
      const FunctionResultLifetimeAnalysis&,
      const FunctionResultLifetimeAnalysis&) = default;
};

// One producer-supplied exit fact. NormalTail and ExplicitReturn remain
// distinct channels, while ownership/relation/lifetime facts are attached
// only to value-producing exits. A future CFG implementation can emit these
// facts without becoming a second semantic authority.
struct FunctionResultExitObservation {
  FunctionExitObservation completion;
  std::optional<FunctionResultOwnership> ownership;
  std::optional<FunctionResultRelation> relation;
  std::optional<ValueInstanceId> lifetimeSource;

  [[nodiscard]] static constexpr FunctionResultExitObservation normalTail(
      FunctionResultValueType type,
      FunctionResultOwnership ownership,
      FunctionResultRelation relation,
      std::optional<ValueInstanceId> lifetimeSource = std::nullopt) {
    return FunctionResultExitObservation{
        FunctionExitObservation::normalTail(type),
        ownership,
        relation,
        lifetimeSource,
    };
  }

  [[nodiscard]] static constexpr FunctionResultExitObservation explicitReturn(
      FunctionResultValueType type,
      FunctionResultOwnership ownership,
      FunctionResultRelation relation,
      std::optional<ValueInstanceId> lifetimeSource = std::nullopt) {
    return FunctionResultExitObservation{
        FunctionExitObservation::explicitReturn(type),
        ownership,
        relation,
        lifetimeSource,
    };
  }

  [[nodiscard]] static constexpr FunctionResultExitObservation diverges() {
    return FunctionResultExitObservation{
        FunctionExitObservation::diverges(),
        std::nullopt,
        std::nullopt,
        std::nullopt,
    };
  }

  friend constexpr bool operator==(
      const FunctionResultExitObservation&,
      const FunctionResultExitObservation&) = default;
};

namespace function_result_evidence_detail {

[[nodiscard]] constexpr bool
isKnown(FunctionResultOwnership ownership) {
  switch (ownership) {
  case FunctionResultOwnership::Owned:
  case FunctionResultOwnership::Borrowed:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(FunctionResultOwnershipEvidenceKind evidence) {
  switch (evidence) {
  case FunctionResultOwnershipEvidenceKind::None:
  case FunctionResultOwnershipEvidenceKind::Uniform:
  case FunctionResultOwnershipEvidenceKind::ProvenConflict:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(FunctionResultRelationKind kind) {
  switch (kind) {
  case FunctionResultRelationKind::SemanticallyIndependent:
  case FunctionResultRelationKind::SameValueInstanceAs:
  case FunctionResultRelationKind::ViewOf:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(FunctionResultRelationEvidenceKind evidence) {
  switch (evidence) {
  case FunctionResultRelationEvidenceKind::None:
  case FunctionResultRelationEvidenceKind::Uniform:
  case FunctionResultRelationEvidenceKind::ProvenNonUniform:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(FunctionResultLifetimeEvidenceKind evidence) {
  switch (evidence) {
  case FunctionResultLifetimeEvidenceKind::None:
  case FunctionResultLifetimeEvidenceKind::Uniform:
  case FunctionResultLifetimeEvidenceKind::ProvenNonUniform:
    return true;
  }

  return false;
}

} // namespace function_result_evidence_detail

[[nodiscard]] constexpr bool
isFunctionResultOwnershipAnalysisWellFormed(
    const FunctionResultOwnershipAnalysis& analysis) {
  using namespace function_result_evidence_detail;

  if (!function_completion_analysis_detail::isKnown(
          analysis.coverage) ||
      !isKnown(analysis.evidence))
    return false;

  switch (analysis.evidence) {
  case FunctionResultOwnershipEvidenceKind::None:
  case FunctionResultOwnershipEvidenceKind::ProvenConflict:
    return !analysis.witness.has_value();

  case FunctionResultOwnershipEvidenceKind::Uniform:
    return analysis.witness.has_value() &&
           isKnown(*analysis.witness);
  }

  return false;
}

[[nodiscard]] constexpr bool
isFunctionResultRelationWellFormed(
    const FunctionResultRelation& relation) {
  using namespace function_result_evidence_detail;

  if (!isKnown(relation.kind))
    return false;

  switch (relation.kind) {
  case FunctionResultRelationKind::SemanticallyIndependent:
    return !relation.source.has_value();

  case FunctionResultRelationKind::SameValueInstanceAs:
  case FunctionResultRelationKind::ViewOf:
    return relation.source.has_value();
  }

  return false;
}

[[nodiscard]] constexpr bool
isFunctionResultRelationAnalysisWellFormed(
    const FunctionResultRelationAnalysis& analysis) {
  using namespace function_result_evidence_detail;

  if (!function_completion_analysis_detail::isKnown(
          analysis.coverage) ||
      !isKnown(analysis.evidence))
    return false;

  switch (analysis.evidence) {
  case FunctionResultRelationEvidenceKind::None:
  case FunctionResultRelationEvidenceKind::ProvenNonUniform:
    return !analysis.witness.has_value();

  case FunctionResultRelationEvidenceKind::Uniform:
    return analysis.witness.has_value() &&
           isFunctionResultRelationWellFormed(
               *analysis.witness);
  }

  return false;
}

[[nodiscard]] constexpr bool
isFunctionResultLifetimeAnalysisWellFormed(
    const FunctionResultLifetimeAnalysis& analysis) {
  using namespace function_result_evidence_detail;

  if (!function_completion_analysis_detail::isKnown(
          analysis.coverage) ||
      !isKnown(analysis.evidence))
    return false;

  switch (analysis.evidence) {
  case FunctionResultLifetimeEvidenceKind::None:
    return !analysis.source.has_value() &&
           analysis.nonUniformSources.empty();

  case FunctionResultLifetimeEvidenceKind::Uniform:
    return analysis.source.has_value() &&
           analysis.nonUniformSources.empty();

  case FunctionResultLifetimeEvidenceKind::ProvenNonUniform:
    if (analysis.source.has_value() ||
        analysis.nonUniformSources.size() < 2)
      return false;
    for (std::size_t i = 1;
         i < analysis.nonUniformSources.size();
         ++i) {
      if (!(analysis.nonUniformSources[i - 1] <
            analysis.nonUniformSources[i]))
        return false;
    }
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isFunctionResultExitObservationWellFormed(
    const FunctionResultExitObservation& observation) {
  if (!isFunctionExitObservationWellFormed(observation.completion))
    return false;

  if (observation.completion.kind ==
      FunctionCompletionObservationKind::Diverges) {
    return !observation.ownership.has_value() &&
           !observation.relation.has_value() &&
           !observation.lifetimeSource.has_value();
  }

  if (!observation.ownership.has_value() ||
      !function_result_evidence_detail::isKnown(*observation.ownership) ||
      !observation.relation.has_value() ||
      !isFunctionResultRelationWellFormed(*observation.relation))
    return false;

  return *observation.ownership == FunctionResultOwnership::Borrowed
             ? observation.lifetimeSource.has_value()
             : !observation.lifetimeSource.has_value();
}

[[nodiscard]] constexpr
std::optional<FunctionResultOwnershipAnalysis>
joinFunctionResultOwnershipAnalysis(
    const FunctionResultOwnershipAnalysis& lhs,
    const FunctionResultOwnershipAnalysis& rhs) {
  if (!isFunctionResultOwnershipAnalysisWellFormed(lhs) ||
      !isFunctionResultOwnershipAnalysisWellFormed(rhs))
    return std::nullopt;

  const auto coverage = joinFunctionExitCoverage(
      lhs.coverage,
      rhs.coverage);

  if (lhs.evidence ==
          FunctionResultOwnershipEvidenceKind::ProvenConflict ||
      rhs.evidence ==
          FunctionResultOwnershipEvidenceKind::ProvenConflict) {
    return FunctionResultOwnershipAnalysis::provenConflict(
        coverage);
  }

  if (lhs.evidence == FunctionResultOwnershipEvidenceKind::None) {
    return FunctionResultOwnershipAnalysis{
        coverage,
        rhs.evidence,
        rhs.witness,
    };
  }

  if (rhs.evidence == FunctionResultOwnershipEvidenceKind::None) {
    return FunctionResultOwnershipAnalysis{
        coverage,
        lhs.evidence,
        lhs.witness,
    };
  }

  if (*lhs.witness == *rhs.witness) {
    return FunctionResultOwnershipAnalysis::uniform(
        coverage,
        *lhs.witness);
  }

  return FunctionResultOwnershipAnalysis::provenConflict(
      coverage);
}

[[nodiscard]] constexpr
std::optional<FunctionResultRelationAnalysis>
joinFunctionResultRelationAnalysis(
    const FunctionResultRelationAnalysis& lhs,
    const FunctionResultRelationAnalysis& rhs) {
  if (!isFunctionResultRelationAnalysisWellFormed(lhs) ||
      !isFunctionResultRelationAnalysisWellFormed(rhs))
    return std::nullopt;

  const auto coverage = joinFunctionExitCoverage(
      lhs.coverage,
      rhs.coverage);

  if (lhs.evidence ==
          FunctionResultRelationEvidenceKind::ProvenNonUniform ||
      rhs.evidence ==
          FunctionResultRelationEvidenceKind::ProvenNonUniform) {
    return FunctionResultRelationAnalysis::provenNonUniform(
        coverage);
  }

  if (lhs.evidence == FunctionResultRelationEvidenceKind::None) {
    return FunctionResultRelationAnalysis{
        coverage,
        rhs.evidence,
        rhs.witness,
    };
  }

  if (rhs.evidence == FunctionResultRelationEvidenceKind::None) {
    return FunctionResultRelationAnalysis{
        coverage,
        lhs.evidence,
        lhs.witness,
    };
  }

  if (*lhs.witness == *rhs.witness) {
    return FunctionResultRelationAnalysis::uniform(
        coverage,
        *lhs.witness);
  }

  return FunctionResultRelationAnalysis::provenNonUniform(
      coverage);
}

[[nodiscard]] constexpr
std::optional<FunctionResultLifetimeAnalysis>
joinFunctionResultLifetimeAnalysis(
    const FunctionResultLifetimeAnalysis& lhs,
    const FunctionResultLifetimeAnalysis& rhs) {
  if (!isFunctionResultLifetimeAnalysisWellFormed(lhs) ||
      !isFunctionResultLifetimeAnalysisWellFormed(rhs))
    return std::nullopt;

  const auto coverage = joinFunctionExitCoverage(
      lhs.coverage,
      rhs.coverage);

  std::vector<ValueInstanceId> sources;
  const auto appendSources = [&sources](
                                 const FunctionResultLifetimeAnalysis& value) {
    if (value.source.has_value())
      sources.push_back(*value.source);
    sources.insert(
        sources.end(),
        value.nonUniformSources.begin(),
        value.nonUniformSources.end());
  };
  appendSources(lhs);
  appendSources(rhs);

  if (sources.empty()) {
    return FunctionResultLifetimeAnalysis{
        coverage,
        FunctionResultLifetimeEvidenceKind::None,
        std::nullopt,
        {},
    };
  }

  bool allSame = true;
  for (const auto source : sources) {
    if (source != sources.front()) {
      allSame = false;
      break;
    }
  }

  if (allSame)
    return FunctionResultLifetimeAnalysis::uniform(
        coverage,
        sources.front());

  return FunctionResultLifetimeAnalysis::provenNonUniform(
      coverage,
      std::move(sources));
}

// The smallest upstream aggregate consumed by future exit/CFG producers.
// Each axis remains independently inspectable and independently joinable.
struct FunctionResultEvidence {
  FunctionCompletionAnalysis completion;
  FunctionResultOwnershipAnalysis ownership;
  FunctionResultRelationAnalysis relation;
  FunctionResultLifetimeAnalysis lifetime;

  [[nodiscard]] static constexpr FunctionResultEvidence unknown() {
    return FunctionResultEvidence{
        FunctionCompletionAnalysis::unknown(),
        FunctionResultOwnershipAnalysis::unknown(),
        FunctionResultRelationAnalysis::unknown(),
        FunctionResultLifetimeAnalysis::unknown(),
    };
  }

  [[nodiscard]] static constexpr FunctionResultEvidence allDiverging() {
    return FunctionResultEvidence{
        FunctionCompletionAnalysis::allDiverging(),
        FunctionResultOwnershipAnalysis::noProducedResult(),
        FunctionResultRelationAnalysis::noProducedResult(),
        FunctionResultLifetimeAnalysis::noProducedResult(),
    };
  }

  friend constexpr bool operator==(
      const FunctionResultEvidence&,
      const FunctionResultEvidence&) = default;
};

[[nodiscard]] constexpr bool
isFunctionResultEvidenceWellFormed(
    const FunctionResultEvidence& evidence) {
  if (!isFunctionCompletionAnalysisWellFormed(
          evidence.completion) ||
      !isFunctionResultOwnershipAnalysisWellFormed(
          evidence.ownership) ||
      !isFunctionResultRelationAnalysisWellFormed(
          evidence.relation) ||
      !isFunctionResultLifetimeAnalysisWellFormed(
          evidence.lifetime))
    return false;

  if (evidence.ownership.coverage != evidence.completion.coverage ||
      evidence.relation.coverage != evidence.completion.coverage ||
      evidence.lifetime.coverage != evidence.completion.coverage)
    return false;

  if (isFunctionCompletionAllDiverging(evidence.completion)) {
    return evidence.ownership.evidence ==
               FunctionResultOwnershipEvidenceKind::None &&
           evidence.relation.evidence ==
               FunctionResultRelationEvidenceKind::None &&
           evidence.lifetime.evidence ==
               FunctionResultLifetimeEvidenceKind::None;
  }

  // Complete value-producing evidence cannot leave ownership or relation
  // absent. Lifetime evidence is required exactly for a uniform Borrowed
  // result; Owned result lifetime is not transferred to the caller.
  if (evidence.completion.coverage == FunctionExitCoverage::Complete) {
    if (evidence.ownership.evidence ==
            FunctionResultOwnershipEvidenceKind::None ||
        evidence.relation.evidence ==
            FunctionResultRelationEvidenceKind::None)
      return false;

    if (evidence.ownership.evidence ==
            FunctionResultOwnershipEvidenceKind::Uniform &&
        evidence.ownership.witness == FunctionResultOwnership::Borrowed) {
      return evidence.lifetime.evidence !=
             FunctionResultLifetimeEvidenceKind::None;
    }

    if (evidence.ownership.evidence ==
            FunctionResultOwnershipEvidenceKind::Uniform &&
        evidence.ownership.witness == FunctionResultOwnership::Owned) {
      return evidence.lifetime.evidence ==
             FunctionResultLifetimeEvidenceKind::None;
    }
  }

  return true;
}

[[nodiscard]] constexpr std::optional<FunctionResultEvidence>
joinFunctionResultEvidence(
    const FunctionResultEvidence& lhs,
    const FunctionResultEvidence& rhs) {
  if (!isFunctionResultEvidenceWellFormed(lhs) ||
      !isFunctionResultEvidenceWellFormed(rhs))
    return std::nullopt;

  const auto completion = joinFunctionCompletionAnalysis(
      lhs.completion,
      rhs.completion);
  const auto ownership = joinFunctionResultOwnershipAnalysis(
      lhs.ownership,
      rhs.ownership);
  const auto relation = joinFunctionResultRelationAnalysis(
      lhs.relation,
      rhs.relation);
  const auto lifetime = joinFunctionResultLifetimeAnalysis(
      lhs.lifetime,
      rhs.lifetime);

  if (!completion.has_value() ||
      !ownership.has_value() ||
      !relation.has_value() ||
      !lifetime.has_value())
    return std::nullopt;

  const FunctionResultEvidence joined{
      *completion,
      *ownership,
      *relation,
      *lifetime,
  };

  if (!isFunctionResultEvidenceWellFormed(joined))
    return std::nullopt;

  return joined;
}

[[nodiscard]] constexpr std::optional<FunctionResultEvidence>
analyzeFunctionResultExitObservations(
    std::span<const FunctionResultExitObservation> observations,
    FunctionExitCoverage coverage) {
  if (!function_completion_analysis_detail::isKnown(coverage))
    return std::nullopt;

  auto type = FunctionResultTypeAnalysis::noEvidence();
  auto ownership = FunctionResultOwnershipAnalysis{
      coverage,
      FunctionResultOwnershipEvidenceKind::None,
      std::nullopt,
  };
  auto relation = FunctionResultRelationAnalysis{
      coverage,
      FunctionResultRelationEvidenceKind::None,
      std::nullopt,
  };
  auto lifetime = FunctionResultLifetimeAnalysis{
      coverage,
      FunctionResultLifetimeEvidenceKind::None,
      std::nullopt,
      {},
  };
  bool observedDivergence = false;

  for (const auto& observation : observations) {
    if (!isFunctionResultExitObservationWellFormed(observation))
      return std::nullopt;

    if (observation.completion.kind ==
        FunctionCompletionObservationKind::Diverges) {
      observedDivergence = true;
      continue;
    }

    const auto joinedType = joinFunctionResultTypeAnalysis(
        type,
        FunctionResultTypeAnalysis::uniform(
            *observation.completion.valueType));
    const auto joinedOwnership = joinFunctionResultOwnershipAnalysis(
        ownership,
        FunctionResultOwnershipAnalysis::uniform(
            coverage,
            *observation.ownership));
    const auto joinedRelation = joinFunctionResultRelationAnalysis(
        relation,
        FunctionResultRelationAnalysis::uniform(
            coverage,
            *observation.relation));

    if (!joinedType.has_value() ||
        !joinedOwnership.has_value() ||
        !joinedRelation.has_value())
      return std::nullopt;

    type = *joinedType;
    ownership = *joinedOwnership;
    relation = *joinedRelation;

    if (observation.lifetimeSource.has_value()) {
      const auto joinedLifetime = joinFunctionResultLifetimeAnalysis(
          lifetime,
          FunctionResultLifetimeAnalysis::uniform(
              coverage,
              *observation.lifetimeSource));
      if (!joinedLifetime.has_value())
        return std::nullopt;
      lifetime = *joinedLifetime;
    }
  }

  const FunctionResultEvidence evidence{
      FunctionCompletionAnalysis{
          coverage,
          type,
          observedDivergence,
      },
      ownership,
      relation,
      lifetime,
  };

  if (!isFunctionResultEvidenceWellFormed(evidence))
    return std::nullopt;
  return evidence;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_FUNCTIONRESULTEVIDENCE_H
