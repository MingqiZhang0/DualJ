#include "DualJ/Semantics/ContractProjection.h"
#include "DualJ/Semantics/PublicContractSerialization.h"

#include <array>
#include <optional>
#include <span>
#include <variant>

using namespace dualj::semantics;

namespace {

constexpr ContractParameterIndex parameter0{0};
constexpr ContractParameterIndex parameter1{1};

constexpr auto parameter0Entity =
    ContractEntityRef::parameter(
        parameter0);

constexpr auto resultEntity =
    ContractEntityRef::result();

constexpr LifetimeDependency
    resultDependsOnParameter0{
        resultEntity,
        parameter0Entity,
    };

constexpr std::array<LifetimeDependency, 1>
    resultLifetimeDependencies{
        resultDependsOnParameter0,
    };

constexpr std::array<LifetimeDependency, 0>
    noLifetimeDependencies{};

constexpr std::array<CapabilityRetention, 0>
    noRetentions{};

constexpr std::array<CallableUseContract, 0>
    noCallableUses{};

constexpr std::array<ParameterBoundarySummary, 1>
    callerRetainsBoundary{
        ParameterBoundarySummary{
            parameter0,
            AnalysisFact<BoundaryOwnership>::known(
                BoundaryOwnership::
                    CallerRetains),
        },
    };

constexpr std::array<ParameterBodySummary, 1>
    completeBorrowedBodyParameters{
        ParameterBodySummary{
            parameter0,
            AnalysisFact<AccessPermission>::known(
                AccessPermission::Read),
            AnalysisFact<ShapePermission>::known(
                ShapePermission::ShapeStable),
            AnalysisFact<StoragePermission>::known(
                StoragePermission::StorageStable),
        },
    };

constexpr FunctionBodySummaryView
    completeBorrowedBody{
        std::span<const ParameterBodySummary>{
            completeBorrowedBodyParameters},
        ResultBodySummary{
            ResultOwnershipAnalysis::completeUniform(
                ResultOwnership::Borrowed),
            ResultRelationAnalysis::completeUniform(
                ResultRelation::
                    sameValueInstanceAs(
                        parameter0)),
        },
        AnalysisSetView<LifetimeDependency>::known(
            std::span<const LifetimeDependency>{
                resultLifetimeDependencies}),
        AnalysisSetView<CapabilityRetention>::known(
            std::span<const CapabilityRetention>{
                noRetentions}),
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

constexpr FunctionContractProjectionInputView
    completeBorrowedInput{
        std::span<const ParameterBoundarySummary>{
            callerRetainsBoundary},
        completeBorrowedBody,
        AnalysisFact<CallableCompletion>::known(
            CallableCompletion::NormalOnly),
    };

constexpr std::array<ParameterBodySummary, 1>
    unknownBodyParameters{
        ParameterBodySummary{
            parameter0,
            AnalysisFact<AccessPermission>::unknown(),
            AnalysisFact<ShapePermission>::unknown(),
            AnalysisFact<StoragePermission>::unknown(),
        },
    };

constexpr FunctionBodySummaryView
    unknownBody{
        std::span<const ParameterBodySummary>{
            unknownBodyParameters},
        ResultBodySummary{
            ResultOwnershipAnalysis::unknown(),
            ResultRelationAnalysis::unknown(),
        },
        AnalysisSetView<LifetimeDependency>::unknown(),
        AnalysisSetView<CapabilityRetention>::unknown(),
        AnalysisSetView<CallableUseContract>::unknown(),
        ObservableBodySummary{
            AnalysisFact<IoPermission>::unknown(),
            AnalysisFact<PanicPermission>::unknown(),
            AnalysisFact<NumericContract>::unknown(),
        },
    };

constexpr FunctionContractProjectionInputView
    incompleteInput{
        std::span<const ParameterBoundarySummary>{
            callerRetainsBoundary},
        unknownBody,
        AnalysisFact<CallableCompletion>::unknown(),
    };

constexpr std::array<ParameterBoundarySummary, 1>
    wrongBoundary{
        ParameterBoundarySummary{
            parameter1,
            AnalysisFact<BoundaryOwnership>::known(
                BoundaryOwnership::
                    CallerRetains),
        },
    };

constexpr FunctionContractProjectionInputView
    invalidInput{
        std::span<const ParameterBoundarySummary>{
            wrongBoundary},
        completeBorrowedBody,
        AnalysisFact<CallableCompletion>::known(
            CallableCompletion::NormalOnly),
    };

// Knowledge-complete but semantically inconsistent:
// a Borrowed SameValueInstanceAs(parameter0) result has no lifetime support.
constexpr FunctionBodySummaryView
    completeButInvalidBody{
        std::span<const ParameterBodySummary>{
            completeBorrowedBodyParameters},
        ResultBodySummary{
            ResultOwnershipAnalysis::completeUniform(
                ResultOwnership::Borrowed),
            ResultRelationAnalysis::completeUniform(
                ResultRelation::
                    sameValueInstanceAs(
                        parameter0)),
        },
        AnalysisSetView<LifetimeDependency>::known(
            std::span<const LifetimeDependency>{
                noLifetimeDependencies}),
        AnalysisSetView<CapabilityRetention>::known(
            std::span<const CapabilityRetention>{
                noRetentions}),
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

constexpr FunctionContractProjectionInputView
    completeButInvalidInput{
        std::span<const ParameterBoundarySummary>{
            callerRetainsBoundary},
        completeButInvalidBody,
        AnalysisFact<CallableCompletion>::known(
            CallableCompletion::NormalOnly),
    };

constexpr std::array<ParameterBoundarySummary, 1>
    transferredBoundary{
        ParameterBoundarySummary{
            parameter0,
            AnalysisFact<BoundaryOwnership>::known(
                BoundaryOwnership::
                    OwnershipTransferred),
        },
    };

constexpr std::array<ParameterBodySummary, 1>
    transferredBodyParameters{
        ParameterBodySummary{
            parameter0,

            // Caller-retained access is not required after transfer.
            AnalysisFact<AccessPermission>::unknown(),

            AnalysisFact<ShapePermission>::known(
                ShapePermission::ShapeStable),

            AnalysisFact<StoragePermission>::known(
                StoragePermission::StorageStable),
        },
    };

constexpr FunctionBodySummaryView
    transferredBody{
        std::span<const ParameterBodySummary>{
            transferredBodyParameters},
        ResultBodySummary{
            ResultOwnershipAnalysis::completeUniform(
                ResultOwnership::Owned),
            ResultRelationAnalysis::completeUniform(
                ResultRelation::
                    sameValueInstanceAs(
                        parameter0)),
        },
        AnalysisSetView<LifetimeDependency>::known(
            std::span<const LifetimeDependency>{
                noLifetimeDependencies}),
        AnalysisSetView<CapabilityRetention>::known(
            std::span<const CapabilityRetention>{
                noRetentions}),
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

constexpr FunctionContractProjectionInputView
    transferredInput{
        std::span<const ParameterBoundarySummary>{
            transferredBoundary},
        transferredBody,
        AnalysisFact<CallableCompletion>::known(
            CallableCompletion::NormalOnly),
    };

bool projectionTestsHold() {
  const auto projectedResult =
      projectInferredCanonicalFunctionContract(
          completeBorrowedInput);

  if (!std::holds_alternative<
          ProjectedCanonicalFunctionContract>(
          projectedResult))
    return false;

  const auto& projected =
      std::get<
          ProjectedCanonicalFunctionContract>(
              projectedResult);

  const auto view =
      projected.view();

  if (!isCanonicalFunctionContractWellFormed(
          view))
    return false;

  if (view.parameters.size() != 1)
    return false;

  const auto& parameter =
      view.parameters[0];

  if (parameter.parameter !=
          parameter0 ||
      parameter.boundaryOwnership !=
          BoundaryOwnership::CallerRetains ||
      parameter.retainedAccess !=
          std::optional<AccessPermission>{
              AccessPermission::Read} ||
      parameter.shapePermission !=
          ShapePermission::ShapeStable ||
      parameter.storagePermission !=
          StoragePermission::StorageStable)
    return false;

  if (view.result.ownership !=
          ResultOwnership::Borrowed ||
      view.result.relation !=
          ResultRelation::
              sameValueInstanceAs(
                  parameter0))
    return false;

  if (view.lifetimeDependencies.size() != 1 ||
      view.lifetimeDependencies[0] !=
          resultDependsOnParameter0)
    return false;

  if (!view.capabilityRetentions.empty() ||
      !view.callableUses.empty())
    return false;

  if (view.observable.io !=
          IoPermission::NoIO ||
      view.observable.panic !=
          PanicPermission::NoPanic ||
      view.observable.numerics !=
          NumericContract::Strict)
    return false;

  // The projected semantic contract must participate in the existing
  // canonical serialization/fingerprint domain without special treatment.
  const auto bytes =
      canonicalContractCoreV0Bytes(
          view);

  if (!bytes.has_value() ||
      bytes->empty())
    return false;

  const auto incompleteResult =
      projectInferredCanonicalFunctionContract(
          incompleteInput);

  if (!std::holds_alternative<
          ContractProjectionFailure>(
          incompleteResult))
    return false;

  const auto& incompleteFailure =
      std::get<ContractProjectionFailure>(
          incompleteResult);

  if (!isContractProjectionFailureWellFormed(
          incompleteFailure))
    return false;

  if (incompleteFailure.kind !=
          ContractProjectionFailureKind::
              KnowledgeIncomplete)
    return false;

  if (!incompleteFailure
           .firstKnowledgeGap
           .has_value())
    return false;

  if (incompleteFailure
          .firstKnowledgeGap
          ->kind !=
      ContractProjectionKnowledgeGapKind::
          ParameterAccess)
    return false;

  const auto invalidResult =
      projectInferredCanonicalFunctionContract(
          invalidInput);

  if (!std::holds_alternative<
          ContractProjectionFailure>(
          invalidResult))
    return false;

  const auto& invalidFailure =
      std::get<ContractProjectionFailure>(
          invalidResult);

  if (invalidFailure.kind !=
          ContractProjectionFailureKind::
              InvalidInput ||
      invalidFailure
          .firstKnowledgeGap
          .has_value())
    return false;

  // Knowledge completeness and semantic validity are separate questions.
  const auto readyButInvalid =
      isFunctionContractProjectionKnowledgeReady(
          completeButInvalidInput);

  if (!readyButInvalid.has_value() ||
      !*readyButInvalid)
    return false;

  const auto semanticallyInvalidResult =
      projectInferredCanonicalFunctionContract(
          completeButInvalidInput);

  if (!std::holds_alternative<
          ContractProjectionFailure>(
          semanticallyInvalidResult))
    return false;

  const auto& semanticFailure =
      std::get<ContractProjectionFailure>(
          semanticallyInvalidResult);

  if (semanticFailure.kind !=
          ContractProjectionFailureKind::
              ProjectedContractInvalid ||
      semanticFailure
          .firstKnowledgeGap
          .has_value())
    return false;

  // OwnershipTransferred does not require caller-retained Access knowledge.
  const auto transferredReady =
      isFunctionContractProjectionKnowledgeReady(
          transferredInput);

  if (!transferredReady.has_value() ||
      !*transferredReady)
    return false;

  const auto transferredResult =
      projectInferredCanonicalFunctionContract(
          transferredInput);

  if (!std::holds_alternative<
          ProjectedCanonicalFunctionContract>(
          transferredResult))
    return false;

  const auto transferredView =
      std::get<
          ProjectedCanonicalFunctionContract>(
              transferredResult)
          .view();

  if (!isCanonicalFunctionContractWellFormed(
          transferredView))
    return false;

  if (transferredView.parameters.size() != 1)
    return false;

  if (transferredView.parameters[0]
          .boundaryOwnership !=
          BoundaryOwnership::
              OwnershipTransferred)
    return false;

  if (transferredView.parameters[0]
          .retainedAccess.has_value())
    return false;

  if (transferredView.result.ownership !=
          ResultOwnership::Owned ||
      transferredView.result.relation !=
          ResultRelation::
              sameValueInstanceAs(
                  parameter0))
    return false;

  return true;
}

// Completion is proven semantic evidence, never a default.  These
// certificates pin the Step 236-B hardening:
//
//   A. complete NormalOnly evidence     -> canonical NormalOnly
//   B. complete MayDiverge evidence     -> canonical MayDiverge
//   C. complete AlwaysDiverges evidence -> canonical AlwaysDiverges
//   D. missing completion evidence      -> no complete canonical view
//   E. incomplete completion evidence   -> KnowledgeIncomplete
//   F. no path silently defaults NormalOnly

constexpr FunctionContractProjectionInputView
    completeMayDivergeInput{
        std::span<const ParameterBoundarySummary>{
            callerRetainsBoundary},
        completeBorrowedBody,
        AnalysisFact<CallableCompletion>::known(
            CallableCompletion::MayDiverge),
    };

constexpr FunctionContractProjectionInputView
    completeAlwaysDivergesInput{
        std::span<const ParameterBoundarySummary>{
            callerRetainsBoundary},
        completeBorrowedBody,
        AnalysisFact<CallableCompletion>::known(
            CallableCompletion::AlwaysDiverges),
    };

constexpr FunctionContractProjectionInputView
    unknownCompletionInput{
        std::span<const ParameterBoundarySummary>{
            callerRetainsBoundary},
        completeBorrowedBody,
        AnalysisFact<CallableCompletion>::unknown(),
    };

[[nodiscard]] bool projectedCompletionIs(
    const FunctionContractProjectionInputView& input,
    CallableCompletion expected) {
  const auto result =
      projectInferredCanonicalFunctionContract(input);

  if (!std::holds_alternative<
          ProjectedCanonicalFunctionContract>(
          result))
    return false;

  const auto view =
      std::get<ProjectedCanonicalFunctionContract>(
          result)
          .view();

  return isCanonicalFunctionContractWellFormed(
             view) &&
         view.completion == expected;
}

bool completionEvidenceTestsHold() {
  // A.
  if (!projectedCompletionIs(
          completeBorrowedInput,
          CallableCompletion::NormalOnly))
    return false;

  // B.
  if (!projectedCompletionIs(
          completeMayDivergeInput,
          CallableCompletion::MayDiverge))
    return false;

  // C.
  if (!projectedCompletionIs(
          completeAlwaysDivergesInput,
          CallableCompletion::AlwaysDiverges))
    return false;

  // D./E./F.  A knowledge-complete body with unknown completion evidence
  // is not ready and projects no canonical contract at all.
  const auto ready =
      isFunctionContractProjectionKnowledgeReady(
          unknownCompletionInput);

  if (!ready.has_value() || *ready)
    return false;

  const auto gap =
      contractProjectionKnowledgeGapAt(
          unknownCompletionInput,
          0);

  if (!gap.has_value() ||
      gap->kind !=
          ContractProjectionKnowledgeGapKind::Completion ||
      gap->parameter.has_value())
    return false;

  const auto result =
      projectInferredCanonicalFunctionContract(
          unknownCompletionInput);

  if (!std::holds_alternative<
          ContractProjectionFailure>(result))
    return false;

  const auto& failure =
      std::get<ContractProjectionFailure>(result);

  if (failure.kind !=
          ContractProjectionFailureKind::
              KnowledgeIncomplete ||
      !failure.firstKnowledgeGap.has_value() ||
      failure.firstKnowledgeGap->kind !=
          ContractProjectionKnowledgeGapKind::Completion)
    return false;

  return true;
}

} // namespace

int main() {
  return projectionTestsHold() &&
                 completionEvidenceTestsHold()
             ? 0
             : 1;
}
