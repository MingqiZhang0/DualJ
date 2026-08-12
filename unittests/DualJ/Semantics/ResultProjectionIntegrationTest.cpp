#include "DualJ/Semantics/ContractProjection.h"
#include "DualJ/Semantics/PublicContractSerialization.h"

#include <array>
#include <iostream>
#include <span>
#include <variant>

using namespace dualj::semantics;

namespace {

constexpr std::array<ParameterBodySummary, 0>
    noBodyParameters{};

constexpr std::array<ParameterBoundarySummary, 0>
    noBoundaryParameters{};

constexpr std::array<LifetimeDependency, 0>
    noLifetimeDependencies{};

constexpr std::array<CapabilityRetention, 0>
    noCapabilityRetentions{};

constexpr std::array<CallableUseContract, 0>
    noCallableUses{};

[[nodiscard]]
constexpr FunctionBodySummaryView
makeBody(
    ResultOwnershipAnalysis ownership,
    ResultRelationAnalysis relation) {
  return FunctionBodySummaryView{
      std::span<const ParameterBodySummary>{
          noBodyParameters},
      ResultBodySummary{
          ownership,
          relation,
      },
      AnalysisSetView<LifetimeDependency>::known(
          std::span<const LifetimeDependency>{
              noLifetimeDependencies}),
      AnalysisSetView<CapabilityRetention>::known(
          std::span<const CapabilityRetention>{
              noCapabilityRetentions}),
      AnalysisSetView<CallableUseContract>::known(
          std::span<const CallableUseContract>{
              noCallableUses}),
      ObservableBodySummary{
          AnalysisFact<IoPermission>::known(
              IoPermission::NoIO),
          AnalysisFact<PanicPermission>::known(
              PanicPermission::NoPanic),
          AnalysisFact<NumericContract>::known(
              NumericContract::Strict),
      },
  };
}

[[nodiscard]]
constexpr FunctionContractProjectionInputView
makeInput(
    const FunctionBodySummaryView& body) {
  return FunctionContractProjectionInputView{
      std::span<const ParameterBoundarySummary>{
          noBoundaryParameters},
      body,
      AnalysisFact<CallableCompletion>::known(
          CallableCompletion::NormalOnly),
  };
}

bool runTests() {
  // Proven relation non-uniformity is enough to publish Unspecified,
  // even when relation coverage itself remains incomplete.
  constexpr auto nonUniformBody =
      makeBody(
          ResultOwnershipAnalysis::completeUniform(
              ResultOwnership::Owned),
          ResultRelationAnalysis::provenNonUniform(
              ResultAnalysisCoverage::Incomplete));

  const auto nonUniformResult =
      projectInferredCanonicalFunctionContract(
          makeInput(nonUniformBody));

  if (!std::holds_alternative<
          ProjectedCanonicalFunctionContract>(
              nonUniformResult))
    return false;

  const auto nonUniformContract =
      std::get<ProjectedCanonicalFunctionContract>(
          nonUniformResult)
          .view();

  if (nonUniformContract.result.ownership !=
          ResultOwnership::Owned ||
      nonUniformContract.result.relation.kind() !=
          ResultRelation::Kind::Unspecified)
    return false;

  if (!isCanonicalFunctionContractWellFormed(
          nonUniformContract))
    return false;

  // Proven Owned/Borrowed conflict is decisive and cannot be repaired by
  // learning an unrelated missing relation fact.
  constexpr auto conflictBody =
      makeBody(
          ResultOwnershipAnalysis::provenConflict(
              ResultAnalysisCoverage::Incomplete),
          ResultRelationAnalysis::unknown());

  const auto conflictResult =
      projectInferredCanonicalFunctionContract(
          makeInput(conflictBody));

  if (!std::holds_alternative<
          ContractProjectionFailure>(
              conflictResult))
    return false;

  const auto& conflictFailure =
      std::get<ContractProjectionFailure>(
          conflictResult);

  if (!isContractProjectionFailureWellFormed(
          conflictFailure) ||
      conflictFailure.kind !=
          ContractProjectionFailureKind::
              NotRepresentable ||
      conflictFailure.firstKnowledgeGap.has_value())
    return false;

  // Incomplete uniform ownership has no decisive conflict and therefore
  // remains a real knowledge gap.
  constexpr auto partialOwnershipBody =
      makeBody(
          ResultOwnershipAnalysis::partialUniform(
              ResultOwnership::Owned),
          ResultRelationAnalysis::completeUniform(
              ResultRelation::
                  semanticallyIndependent()));

  const auto partialOwnershipResult =
      projectInferredCanonicalFunctionContract(
          makeInput(partialOwnershipBody));

  if (!std::holds_alternative<
          ContractProjectionFailure>(
              partialOwnershipResult))
    return false;

  const auto& partialOwnershipFailure =
      std::get<ContractProjectionFailure>(
          partialOwnershipResult);

  if (partialOwnershipFailure.kind !=
          ContractProjectionFailureKind::
              KnowledgeIncomplete ||
      !partialOwnershipFailure
           .firstKnowledgeGap
           .has_value() ||
      partialOwnershipFailure
              .firstKnowledgeGap
              ->kind !=
          ContractProjectionKnowledgeGapKind::
              ResultOwnership)
    return false;

  // Axis reduction does not steal final CCIR cross-invariant authority.
  // Borrowed + SemanticallyIndependent is representable as enum values,
  // but invalid as a complete public contract.
  constexpr auto crossInvalidBody =
      makeBody(
          ResultOwnershipAnalysis::completeUniform(
              ResultOwnership::Borrowed),
          ResultRelationAnalysis::completeUniform(
              ResultRelation::
                  semanticallyIndependent()));

  const auto crossInvalidResult =
      projectInferredCanonicalFunctionContract(
          makeInput(crossInvalidBody));

  if (!std::holds_alternative<
          ContractProjectionFailure>(
              crossInvalidResult))
    return false;

  const auto& crossInvalidFailure =
      std::get<ContractProjectionFailure>(
          crossInvalidResult);

  if (crossInvalidFailure.kind !=
          ContractProjectionFailureKind::
              ProjectedContractInvalid ||
      crossInvalidFailure
          .firstKnowledgeGap
          .has_value())
    return false;

  // Proven relation non-uniformity is conclusive for the relation axis,
  // but it cannot manufacture a missing ownership fact.
  constexpr auto nonUniformWithUnknownOwnershipBody =
      makeBody(
          ResultOwnershipAnalysis::unknown(),
          ResultRelationAnalysis::provenNonUniform(
              ResultAnalysisCoverage::Incomplete));

  const auto nonUniformWithUnknownOwnershipResult =
      projectInferredCanonicalFunctionContract(
          makeInput(
              nonUniformWithUnknownOwnershipBody));

  if (!std::holds_alternative<
          ContractProjectionFailure>(
              nonUniformWithUnknownOwnershipResult))
    return false;

  const auto& nonUniformWithUnknownOwnershipFailure =
      std::get<ContractProjectionFailure>(
          nonUniformWithUnknownOwnershipResult);

  if (!isContractProjectionFailureWellFormed(
          nonUniformWithUnknownOwnershipFailure) ||
      nonUniformWithUnknownOwnershipFailure.kind !=
          ContractProjectionFailureKind::
              KnowledgeIncomplete ||
      !nonUniformWithUnknownOwnershipFailure
           .firstKnowledgeGap
           .has_value() ||
      nonUniformWithUnknownOwnershipFailure
              .firstKnowledgeGap
              ->kind !=
          ContractProjectionKnowledgeGapKind::
              ResultOwnership)
    return false;

  // NotRepresentable is a complete projection outcome, not a knowledge gap.
  constexpr ContractProjectionFailure
      malformedNotRepresentableFailure{
          ContractProjectionFailureKind::
              NotRepresentable,
          ContractProjectionKnowledgeGap{
              ContractProjectionKnowledgeGapKind::
                  ResultRelation,
              std::nullopt,
          },
      };

  if (isContractProjectionFailureWellFormed(
          malformedNotRepresentableFailure))
    return false;

  constexpr ContractProjectionFailure
      validNotRepresentableFailure{
          ContractProjectionFailureKind::
              NotRepresentable,
          std::nullopt,
      };

  if (!isContractProjectionFailureWellFormed(
          validNotRepresentableFailure))
    return false;

  // A projected public Unspecified relation must enter the existing
  // canonical serialization domain exactly like any other public CCIR value.
  const auto nonUniformBytes =
      canonicalContractCoreV0Bytes(
          nonUniformContract);

  if (!nonUniformBytes.has_value() ||
      nonUniformBytes->empty())
    return false;

  // Structurally malformed result-analysis state is InvalidInput.
  constexpr auto malformedBody =
      makeBody(
          ResultOwnershipAnalysis{
              ResultAnalysisCoverage::Complete,
              ResultOwnershipEvidenceKind::None,
              std::nullopt,
          },
          ResultRelationAnalysis::completeUniform(
              ResultRelation::
                  semanticallyIndependent()));

  constexpr auto malformedRelationWithConflictBody =
      makeBody(
          ResultOwnershipAnalysis::provenConflict(
              ResultAnalysisCoverage::Incomplete),
          ResultRelationAnalysis{
              ResultAnalysisCoverage::Complete,
              ResultRelationEvidenceKind::None,
              std::nullopt,
          });

  const auto malformedRelationWithConflictResult =
      projectInferredCanonicalFunctionContract(
          makeInput(
              malformedRelationWithConflictBody));

  if (!std::holds_alternative<
          ContractProjectionFailure>(
              malformedRelationWithConflictResult))
    return false;

  const auto& malformedRelationWithConflictFailure =
      std::get<ContractProjectionFailure>(
          malformedRelationWithConflictResult);

  if (malformedRelationWithConflictFailure.kind !=
          ContractProjectionFailureKind::
              InvalidInput ||
      malformedRelationWithConflictFailure
          .firstKnowledgeGap
          .has_value())
    return false;

  const auto malformedResult =
      projectInferredCanonicalFunctionContract(
          makeInput(malformedBody));

  if (!std::holds_alternative<
          ContractProjectionFailure>(
              malformedResult))
    return false;

  const auto& malformedFailure =
      std::get<ContractProjectionFailure>(
          malformedResult);

  if (malformedFailure.kind !=
          ContractProjectionFailureKind::
              InvalidInput ||
      malformedFailure
          .firstKnowledgeGap
          .has_value())
    return false;

  return true;
}

} // namespace

int main() {
  if (!runTests())
    return 1;

  std::cout
      << "RESULT_PROJECTION_INTEGRATION_PASS\n";

  return 0;
}
