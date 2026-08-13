#ifndef DUALJ_SEMANTICS_FUNCTIONRESULTPROJECTIONBRIDGE_H
#define DUALJ_SEMANTICS_FUNCTIONRESULTPROJECTIONBRIDGE_H

#include "DualJ/Semantics/ContractProjection.h"
#include "DualJ/Semantics/CanonicalCallableContract.h"
#include "DualJ/Semantics/FunctionResultEvidence.h"
#include "DualJ/Semantics/FunctionResultLifetimeProvenance.h"
#include "DualJ/Semantics/FunctionResultTypeChecking.h"

#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

namespace dualj::semantics {

// Owning bridge output. Compiler-local identities have been eliminated;
// only Step 229 body-summary/public-boundary types remain.
//
// completion carries the authoritative completion evidence projection:
// unknown when the upstream FunctionCompletionAnalysis is incomplete, never
// an invented NormalOnly.
struct BridgedFunctionResultSummary {
  ResultBodySummary result;
  std::vector<LifetimeDependency> lifetimeDependencies;
  AnalysisFact<CallableCompletion> completion;
};

using FunctionResultBridgeResult =
    std::variant<BridgedFunctionResultSummary, ContractProjectionFailure>;

namespace function_result_projection_bridge_detail {

[[nodiscard]] inline ContractProjectionFailure failure(
    ContractProjectionFailureKind kind) {
  return ContractProjectionFailure{kind, std::nullopt};
}

[[nodiscard]] inline ContractProjectionFailure knowledgeGap(
    ContractProjectionKnowledgeGapKind kind) {
  return ContractProjectionFailure{
      ContractProjectionFailureKind::KnowledgeIncomplete,
      ContractProjectionKnowledgeGap{kind, std::nullopt},
  };
}

[[nodiscard]] constexpr ResultAnalysisCoverage
toResultAnalysisCoverage(FunctionExitCoverage coverage) {
  return coverage == FunctionExitCoverage::Complete
             ? ResultAnalysisCoverage::Complete
             : ResultAnalysisCoverage::Incomplete;
}

[[nodiscard]] constexpr ResultOwnership
toPublicOwnership(FunctionResultOwnership ownership) {
  return ownership == FunctionResultOwnership::Owned
             ? ResultOwnership::Owned
             : ResultOwnership::Borrowed;
}

[[nodiscard]] constexpr ContractParameterIndex
toContractParameter(FunctionParameterIndex parameter) {
  return ContractParameterIndex{parameter.value()};
}

struct ResolvedPublicSource {
  BorrowedResultLifetimeOutcomeKind kind;
  std::optional<ContractParameterIndex> parameter;
};

[[nodiscard]] constexpr std::optional<ResolvedPublicSource>
resolvePublicSource(
    std::span<const ValueLifetimeProvenance> provenance,
    ValueInstanceId source,
    const FunctionSignatureSemanticView& signature) {
  const auto resolved = resolveBorrowedResultLifetime(
      provenance,
      source,
      signature);
  if (!resolved.has_value() ||
      !isBorrowedResultLifetimeOutcomeWellFormed(*resolved))
    return std::nullopt;

  return ResolvedPublicSource{
      resolved->kind,
      resolved->parameter.has_value()
          ? std::optional<ContractParameterIndex>{
                toContractParameter(*resolved->parameter)}
          : std::nullopt,
  };
}

} // namespace function_result_projection_bridge_detail

// Reduce upstream result semantics into the existing Step 229 body-summary
// domain. Analysis Unknown is a KnowledgeIncomplete failure; only proven
// relation non-uniformity becomes public Unspecified.
[[nodiscard]] inline FunctionResultBridgeResult
bridgeFunctionResultEvidenceToBodySummary(
    const FunctionResultEvidence& evidence,
    const FunctionSignatureSemanticView& signature,
    std::span<const ValueLifetimeProvenance> provenance) {
  using namespace function_result_projection_bridge_detail;

  if (!isFunctionResultEvidenceWellFormed(evidence) ||
      !isFunctionSignatureSemanticWellFormed(signature) ||
      !isValueLifetimeProvenanceRegistryWellFormed(
          provenance,
          signature)) {
    return failure(ContractProjectionFailureKind::InvalidInput);
  }

  // AllDiverging is fully known upstream, but this result-bearing
  // projection layer has no result contract for a function with no normal
  // completion route, even though canonical CCIR can now name
  // AlwaysDiverges.
  if (isFunctionCompletionAllDiverging(evidence.completion)) {
    return failure(ContractProjectionFailureKind::NotRepresentable);
  }

  // Completion evidence comes from the authoritative upstream
  // FunctionCompletionAnalysis via the canonical projection.  Incomplete or
  // conflicting evidence stays unknown; it is never defaulted to
  // NormalOnly.
  AnalysisFact<CallableCompletion> completion =
      AnalysisFact<CallableCompletion>::unknown();

  if (const auto projectedCompletion =
          projectCallableCompletion(evidence.completion);
      projectedCompletion.has_value()) {
    // AllDiverging was rejected above; a divergence-only projection here
    // would have no representable result contract.
    if (*projectedCompletion ==
        CallableCompletion::AlwaysDiverges) {
      return failure(
          ContractProjectionFailureKind::NotRepresentable);
    }

    completion =
        AnalysisFact<CallableCompletion>::known(
            *projectedCompletion);
  }

  // Decisive ownership conflict survives incomplete completion/type
  // coverage and therefore precedes ordinary knowledge-gap handling.
  if (evidence.ownership.evidence ==
      FunctionResultOwnershipEvidenceKind::ProvenConflict) {
    return failure(ContractProjectionFailureKind::NotRepresentable);
  }

  const auto typeCheck = checkFunctionResultExpectation(
      signature.resultExpectation,
      evidence.completion);
  if (!typeCheck.has_value())
    return failure(ContractProjectionFailureKind::InvalidInput);

  switch (typeCheck->kind) {
  case FunctionResultExpectationCheckKind::Incomplete:
    return knowledgeGap(
        ContractProjectionKnowledgeGapKind::ResultOwnership);

  case FunctionResultExpectationCheckKind::Satisfied:
    break;

  case FunctionResultExpectationCheckKind::
      InferenceUnavailableAllDiverging:
    return failure(ContractProjectionFailureKind::NotRepresentable);

  case FunctionResultExpectationCheckKind::InferredTypeConflict:
  case FunctionResultExpectationCheckKind::ExplicitTypeMismatch:
    return failure(
        ContractProjectionFailureKind::ProjectedContractInvalid);
  }

  if (evidence.ownership.coverage != FunctionExitCoverage::Complete ||
      evidence.ownership.evidence !=
          FunctionResultOwnershipEvidenceKind::Uniform ||
      !evidence.ownership.witness.has_value()) {
    return knowledgeGap(
        ContractProjectionKnowledgeGapKind::ResultOwnership);
  }

  if (evidence.relation.evidence ==
      FunctionResultRelationEvidenceKind::None) {
    return knowledgeGap(
        ContractProjectionKnowledgeGapKind::ResultRelation);
  }

  const auto ownership = *evidence.ownership.witness;
  std::optional<ResultRelation> publicRelation;
  std::vector<LifetimeDependency> dependencies;

  if (evidence.relation.evidence ==
      FunctionResultRelationEvidenceKind::ProvenNonUniform) {
    publicRelation = ResultRelation::unspecified();
  } else {
    if (evidence.relation.coverage != FunctionExitCoverage::Complete ||
        !evidence.relation.witness.has_value()) {
      return knowledgeGap(
          ContractProjectionKnowledgeGapKind::ResultRelation);
    }

    const auto relation = *evidence.relation.witness;
    switch (relation.kind) {
    case FunctionResultRelationKind::SemanticallyIndependent:
      if (ownership == FunctionResultOwnership::Borrowed) {
        return failure(
            ContractProjectionFailureKind::ProjectedContractInvalid);
      }
      publicRelation = ResultRelation::semanticallyIndependent();
      break;

    case FunctionResultRelationKind::SameValueInstanceAs:
    case FunctionResultRelationKind::ViewOf: {
      const auto resolved = resolvePublicSource(
          provenance,
          *relation.source,
          signature);
      if (!resolved.has_value())
        return failure(ContractProjectionFailureKind::InvalidInput);

      if (resolved->kind ==
          BorrowedResultLifetimeOutcomeKind::UnknownIncomplete) {
        return knowledgeGap(
            ContractProjectionKnowledgeGapKind::ResultRelation);
      }

      // An owned result rooted in a callee local is independent of every
      // caller-visible parameter: the local's identity cannot name a
      // contract parameter, and Move staging delivers that value to the
      // caller as a fresh boundary value. This is the Step 231 owned-local
      // Move tail rule; a borrowed result rooted in a local remains an
      // invalid escape below.
      if (resolved->kind ==
              BorrowedResultLifetimeOutcomeKind::InvalidLocalSource &&
          ownership == FunctionResultOwnership::Owned &&
          relation.kind == FunctionResultRelationKind::SameValueInstanceAs) {
        publicRelation = ResultRelation::semanticallyIndependent();
        break;
      }

      if (!resolved->parameter.has_value()) {
        return failure(
            ContractProjectionFailureKind::ProjectedContractInvalid);
      }

      if (ownership == FunctionResultOwnership::Owned) {
        if (relation.kind == FunctionResultRelationKind::ViewOf ||
            resolved->kind !=
                BorrowedResultLifetimeOutcomeKind::ConsumedParameterSource) {
          return failure(
              ContractProjectionFailureKind::ProjectedContractInvalid);
        }
        publicRelation = ResultRelation::sameValueInstanceAs(
            *resolved->parameter);
        break;
      }

      if (resolved->kind !=
          BorrowedResultLifetimeOutcomeKind::CallerRetainedParameter) {
        return failure(
            ContractProjectionFailureKind::ProjectedContractInvalid);
      }

      publicRelation = relation.kind ==
                               FunctionResultRelationKind::SameValueInstanceAs
                           ? ResultRelation::sameValueInstanceAs(
                                 *resolved->parameter)
                           : ResultRelation::viewOf(*resolved->parameter);
      break;
    }
    }
  }

  if (ownership == FunctionResultOwnership::Borrowed) {
    if (evidence.lifetime.evidence ==
            FunctionResultLifetimeEvidenceKind::None ||
        evidence.lifetime.coverage != FunctionExitCoverage::Complete) {
      return knowledgeGap(
          ContractProjectionKnowledgeGapKind::ResultRelation);
    }

    std::vector<ValueInstanceId> lifetimeSources;
    if (evidence.lifetime.source.has_value())
      lifetimeSources.push_back(*evidence.lifetime.source);
    lifetimeSources.insert(
        lifetimeSources.end(),
        evidence.lifetime.nonUniformSources.begin(),
        evidence.lifetime.nonUniformSources.end());

    for (const auto source : lifetimeSources) {
      const auto lifetime = resolvePublicSource(
          provenance,
          source,
          signature);
      if (!lifetime.has_value())
        return failure(ContractProjectionFailureKind::InvalidInput);

      switch (lifetime->kind) {
      case BorrowedResultLifetimeOutcomeKind::UnknownIncomplete:
        return knowledgeGap(
            ContractProjectionKnowledgeGapKind::ResultRelation);

      case BorrowedResultLifetimeOutcomeKind::InvalidLocalSource:
      case BorrowedResultLifetimeOutcomeKind::ConsumedParameterSource:
        return failure(
            ContractProjectionFailureKind::ProjectedContractInvalid);

      case BorrowedResultLifetimeOutcomeKind::CallerRetainedParameter:
        if (!lifetime->parameter.has_value())
          return failure(ContractProjectionFailureKind::InvalidInput);

        bool alreadyPresent = false;
        for (const auto& dependency : dependencies) {
          if (dependency.source == ContractEntityRef::parameter(
                                       *lifetime->parameter)) {
            alreadyPresent = true;
            break;
          }
        }
        if (!alreadyPresent) {
          dependencies.push_back(LifetimeDependency{
              ContractEntityRef::result(),
              ContractEntityRef::parameter(*lifetime->parameter),
          });
        }
        break;
      }
    }

    // For a precise parameter relation, lifetime and relation must identify
    // the same caller-retained root.
    if (publicRelation->kind() ==
            ResultRelation::Kind::SameValueInstanceAsParameter ||
        publicRelation->kind() == ResultRelation::Kind::ViewOfParameter) {
      if (dependencies.size() != 1 ||
          dependencies[0].source.parameterIndex() !=
              publicRelation->parameterIndex()) {
        return failure(
            ContractProjectionFailureKind::ProjectedContractInvalid);
      }
    }
  } else if (evidence.lifetime.evidence !=
             FunctionResultLifetimeEvidenceKind::None) {
    return failure(
        ContractProjectionFailureKind::ProjectedContractInvalid);
  }

  const auto coverage = toResultAnalysisCoverage(
      evidence.completion.coverage);

  ResultRelationAnalysis relationAnalysis =
      evidence.relation.evidence ==
              FunctionResultRelationEvidenceKind::ProvenNonUniform
          ? ResultRelationAnalysis::provenNonUniform(coverage)
          : ResultRelationAnalysis::completeUniform(*publicRelation);

  return BridgedFunctionResultSummary{
      ResultBodySummary{
          ResultOwnershipAnalysis::completeUniform(
              toPublicOwnership(ownership)),
          relationAnalysis,
      },
      std::move(dependencies),
      completion,
  };
}

// End-to-end adapter into the existing Step 229 projection. The supplied
// input contributes every non-result body fact; its result and lifetime set
// are replaced by the authoritative Step 230 bridge output.
[[nodiscard]] inline ContractProjectionResult
projectCanonicalFunctionContractWithResultEvidence(
    const FunctionContractProjectionInputView& input,
    const FunctionResultEvidence& evidence,
    const FunctionSignatureSemanticView& signature,
    std::span<const ValueLifetimeProvenance> provenance) {
  if (input.body.parameters.size() != signature.parameters.size() ||
      input.boundaryParameters.size() != signature.parameters.size()) {
    return ContractProjectionFailure{
        ContractProjectionFailureKind::InvalidInput,
        std::nullopt,
    };
  }

  const auto bridge = bridgeFunctionResultEvidenceToBodySummary(
      evidence,
      signature,
      provenance);

  if (std::holds_alternative<ContractProjectionFailure>(bridge))
    return std::get<ContractProjectionFailure>(bridge);

  const auto& bridged =
      std::get<BridgedFunctionResultSummary>(bridge);

  std::vector<LifetimeDependency> lifetimeDependencies;
  AnalysisSetView<LifetimeDependency> lifetimeView =
      AnalysisSetView<LifetimeDependency>::unknown();

  if (input.body.lifetimeDependencies.isKnown()) {
    lifetimeDependencies.assign(
        input.body.lifetimeDependencies.values().begin(),
        input.body.lifetimeDependencies.values().end());

    for (const auto& dependency : bridged.lifetimeDependencies) {
      bool alreadyPresent = false;
      for (const auto& existing : lifetimeDependencies) {
        if (existing == dependency) {
          alreadyPresent = true;
          break;
        }
      }
      if (!alreadyPresent)
        lifetimeDependencies.push_back(dependency);
    }

    lifetimeView = AnalysisSetView<LifetimeDependency>::known(
        std::span<const LifetimeDependency>{lifetimeDependencies});
  }

  const FunctionBodySummaryView body{
      input.body.parameters,
      bridged.result,
      lifetimeView,
      input.body.capabilityRetentions,
      input.body.callableUses,
      input.body.observable,
  };

  return projectInferredCanonicalFunctionContract(
      FunctionContractProjectionInputView{
          input.boundaryParameters,
          body,
          // Completion follows the authoritative Step 230-side evidence
          // bridge output, like the result and lifetime facts.
          bridged.completion,
      });
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_FUNCTIONRESULTPROJECTIONBRIDGE_H
