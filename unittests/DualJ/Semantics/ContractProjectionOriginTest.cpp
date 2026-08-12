#include "DualJ/Semantics/ContractProjectionOrigin.h"
#include "DualJ/Semantics/PublicContractSerialization.h"

#include <array>
#include <optional>
#include <span>
#include <variant>

using namespace dualj::semantics;

namespace {

constexpr ContractParameterIndex parameter0{0};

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
    lifetimeDependencies{
        resultDependsOnParameter0,
    };

constexpr std::array<CapabilityRetention, 0>
    noRetentions{};

constexpr std::array<CallableUseContract, 0>
    noCallableUses{};

constexpr std::array<ParameterBoundarySummary, 1>
    boundary{
        ParameterBoundarySummary{
            parameter0,
            AnalysisFact<BoundaryOwnership>::known(
                BoundaryOwnership::CallerRetains),
        },
    };

constexpr std::array<ParameterBodySummary, 1>
    bodyParameters{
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
    body{
        std::span<const ParameterBodySummary>{
            bodyParameters},
        ResultBodySummary{
            ResultOwnershipAnalysis::completeUniform(
                ResultOwnership::Borrowed),
            ResultRelationAnalysis::completeUniform(
                ResultRelation::
                    sameValueInstanceAs(parameter0)),
        },
        AnalysisSetView<LifetimeDependency>::known(
            std::span<const LifetimeDependency>{
                lifetimeDependencies}),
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
    input{
        std::span<const ParameterBoundarySummary>{
            boundary},
        body,
        AnalysisFact<CallableCompletion>::known(
            CallableCompletion::NormalOnly),
    };

constexpr std::array<ParameterContractOrigin, 1>
    inferredParameterOrigins{
        ParameterContractOrigin{
            parameter0,

            // Current fixture policy:
            // default function-boundary rule.
            ContractOrigin::TypeDerived,

            // Body-analysis facts.
            std::optional<ContractOrigin>{
                ContractOrigin::Inferred},
            ContractOrigin::Inferred,
            ContractOrigin::Inferred,
        },
    };

constexpr ResultContractOrigin
    inferredResultOrigin{
        ContractOrigin::Inferred,
        ContractOrigin::Inferred,
    };

constexpr std::array<LifetimeDependencyOrigin, 1>
    inferredLifetimeOrigins{
        LifetimeDependencyOrigin{
            resultDependsOnParameter0,
            ContractOrigin::Inferred,
        },
    };

constexpr std::array<CapabilityRetentionOrigin, 0>
    noRetentionOrigins{};

constexpr std::array<CallableUseContractOrigin, 0>
    noCallableOrigins{};

constexpr ObservableSemanticsOrigin
    inferredObservableOrigin{
        ContractOrigin::Inferred,
        ContractOrigin::Inferred,

        // Current fixture policy:
        // Strict comes from the v0 language numeric mode.
        ContractOrigin::TypeDerived,
    };

constexpr ContractOriginMetadataView
    inferredMetadata{
        ContractOriginMetadataSchemaV0,
        std::span<const ParameterContractOrigin>{
            inferredParameterOrigins},
        inferredResultOrigin,
        std::span<const LifetimeDependencyOrigin>{
            inferredLifetimeOrigins},
        std::span<const CapabilityRetentionOrigin>{
            noRetentionOrigins},
        std::span<const CallableUseContractOrigin>{
            noCallableOrigins},
        inferredObservableOrigin,
    };

// Same semantics, different provenance. This must remain legal because
// provenance is diagnostic/API metadata, not semantic authority.
constexpr std::array<ParameterContractOrigin, 1>
    explicitParameterOrigins{
        ParameterContractOrigin{
            parameter0,
            ContractOrigin::Explicit,
            std::optional<ContractOrigin>{
                ContractOrigin::Explicit},
            ContractOrigin::Explicit,
            ContractOrigin::Explicit,
        },
    };

constexpr ResultContractOrigin
    explicitResultOrigin{
        ContractOrigin::Explicit,
        ContractOrigin::Explicit,
    };

constexpr std::array<LifetimeDependencyOrigin, 1>
    explicitLifetimeOrigins{
        LifetimeDependencyOrigin{
            resultDependsOnParameter0,
            ContractOrigin::Explicit,
        },
    };

constexpr ObservableSemanticsOrigin
    explicitObservableOrigin{
        ContractOrigin::Explicit,
        ContractOrigin::Explicit,
        ContractOrigin::Explicit,
    };

constexpr ContractOriginMetadataView
    explicitMetadata{
        ContractOriginMetadataSchemaV0,
        std::span<const ParameterContractOrigin>{
            explicitParameterOrigins},
        explicitResultOrigin,
        std::span<const LifetimeDependencyOrigin>{
            explicitLifetimeOrigins},
        std::span<const CapabilityRetentionOrigin>{
            noRetentionOrigins},
        std::span<const CallableUseContractOrigin>{
            noCallableOrigins},
        explicitObservableOrigin,
    };

constexpr std::array<ParameterContractOrigin, 1>
    missingAccessOrigin{
        ParameterContractOrigin{
            parameter0,
            ContractOrigin::TypeDerived,
            std::nullopt,
            ContractOrigin::Inferred,
            ContractOrigin::Inferred,
        },
    };

constexpr ContractOriginMetadataView
    invalidMissingAccessMetadata{
        ContractOriginMetadataSchemaV0,
        std::span<const ParameterContractOrigin>{
            missingAccessOrigin},
        inferredResultOrigin,
        std::span<const LifetimeDependencyOrigin>{
            inferredLifetimeOrigins},
        std::span<const CapabilityRetentionOrigin>{
            noRetentionOrigins},
        std::span<const CallableUseContractOrigin>{
            noCallableOrigins},
        inferredObservableOrigin,
    };

bool originProjectionTestsHold() {
  const auto semanticResult =
      projectInferredCanonicalFunctionContract(
          input);

  if (!std::holds_alternative<
          ProjectedCanonicalFunctionContract>(
          semanticResult))
    return false;

  const auto& semantic =
      std::get<
          ProjectedCanonicalFunctionContract>(
              semanticResult);

  const auto semanticBytes =
      canonicalContractCoreV0Bytes(
          semantic.view());

  if (!semanticBytes.has_value())
    return false;

  const auto inferredResult =
      projectContractOriginMetadata(
          semantic,
          inferredMetadata);

  if (!std::holds_alternative<
          ProjectedContractOriginMetadata>(
          inferredResult))
    return false;

  const auto& inferred =
      std::get<
          ProjectedContractOriginMetadata>(
              inferredResult);

  if (!isContractOriginMetadataWellFormed(
          semantic.view(),
          inferred.view()))
    return false;

  const auto explicitResult =
      projectContractOriginMetadata(
          semantic,
          explicitMetadata);

  if (!std::holds_alternative<
          ProjectedContractOriginMetadata>(
          explicitResult))
    return false;

  const auto& explicitOrigin =
      std::get<
          ProjectedContractOriginMetadata>(
              explicitResult);

  if (!isContractOriginMetadataWellFormed(
          semantic.view(),
          explicitOrigin.view()))
    return false;

  // Changing provenance cannot change semantic canonical bytes.
  const auto semanticBytesAfterOrigins =
      canonicalContractCoreV0Bytes(
          semantic.view());

  if (!semanticBytesAfterOrigins.has_value() ||
      *semanticBytesAfterOrigins !=
          *semanticBytes)
    return false;

  const auto invalidResult =
      projectContractOriginMetadata(
          semantic,
          invalidMissingAccessMetadata);

  if (!std::holds_alternative<
          ContractOriginProjectionFailure>(
          invalidResult))
    return false;

  const auto& failure =
      std::get<
          ContractOriginProjectionFailure>(
              invalidResult);

  if (failure.kind !=
      ContractOriginProjectionFailureKind::
          InvalidMetadata)
    return false;

  return true;
}

} // namespace

int main() {
  return originProjectionTestsHold() ? 0 : 1;
}
