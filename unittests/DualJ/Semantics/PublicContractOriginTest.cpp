#include "DualJ/Semantics/PublicContractOrigin.h"
#include "DualJ/Semantics/PublicContractSerialization.h"

#include <array>
#include <optional>
#include <span>

using namespace dualj::semantics;

namespace {

constexpr ContractParameterIndex parameter0{0};
constexpr ContractParameterIndex parameter1{1};

constexpr auto parameter0Entity =
    ContractEntityRef::parameter(parameter0);

constexpr auto resultEntity =
    ContractEntityRef::result();

constexpr ParameterContract parameterContract0{
    parameter0,
    BoundaryOwnership::CallerRetains,
    std::optional<AccessPermission>{
        AccessPermission::Read},
    ShapePermission::ShapeStable,
    StoragePermission::StorageStable,
};

constexpr ParameterContract parameterContract1{
    parameter1,
    BoundaryOwnership::CallerRetains,
    std::optional<AccessPermission>{
        AccessPermission::Mutate},
    ShapePermission::MayChangeShape,
    StoragePermission::MayReplaceStorage,
};

constexpr std::array<ParameterContract, 2>
    parameters{
        parameterContract0,
        parameterContract1,
    };

constexpr ResultContract resultContract{
    ResultOwnership::Borrowed,
    ResultRelation::viewOf(parameter0),
};

constexpr LifetimeDependency resultDependsOnParameter0{
    resultEntity,
    parameter0Entity,
};

constexpr std::array<LifetimeDependency, 1>
    lifetimeDependencies{
        resultDependsOnParameter0,
    };

constexpr CapabilityRetention
    retentionOfParameter0{
        parameter0Entity,
        AccessPermission::Read,
        RetirementAnchor::entityLifetime(
            resultEntity),
    };

constexpr std::array<CapabilityRetention, 1>
    capabilityRetentions{
        retentionOfParameter0,
    };

constexpr CallableUseContract callableUse0{
    parameter0,
    RetirementAnchor::callBoundary(),
    InvocationPhase::DuringCall,
    InvocationConcurrency::Serial,
    InvocationCardinality::ZeroOrOne,
};

constexpr std::array<CallableUseContract, 1>
    callableUses{
        callableUse0,
    };

constexpr ObservableSemantics observable{
    IoPermission::NoIO,
    PanicPermission::NoPanic,
    NumericContract::Strict,
};

constexpr CanonicalFunctionContractView contract{
    CanonicalPublicContractSchemaV0,
    std::span<const ParameterContract>{parameters},
    resultContract,
    std::span<const LifetimeDependency>{
        lifetimeDependencies},
    std::span<const CapabilityRetention>{
        capabilityRetentions},
    std::span<const CallableUseContract>{
        callableUses},
    observable,
    CallableCompletion::NormalOnly,
};

static_assert(
    isCanonicalFunctionContractWellFormed(contract));

constexpr std::array<ParameterContractOrigin, 2>
    inferredParameterOrigins{
        ParameterContractOrigin{
            parameter0,
            ContractOrigin::TypeDerived,
            ContractOrigin::Inferred,
            ContractOrigin::Inferred,
            ContractOrigin::Inferred,
        },
        ParameterContractOrigin{
            parameter1,
            ContractOrigin::TypeDerived,
            ContractOrigin::Inferred,
            ContractOrigin::Inferred,
            ContractOrigin::Inferred,
        },
    };

constexpr ResultContractOrigin inferredResultOrigin{
    ContractOrigin::TypeDerived,
    ContractOrigin::Inferred,
};

constexpr std::array<LifetimeDependencyOrigin, 1>
    inferredLifetimeOrigins{
        LifetimeDependencyOrigin{
            resultDependsOnParameter0,
            ContractOrigin::Inferred,
        },
    };

constexpr std::array<CapabilityRetentionOrigin, 1>
    inferredRetentionOrigins{
        CapabilityRetentionOrigin{
            parameter0Entity,
            ContractOrigin::Inferred,
            ContractOrigin::Inferred,
        },
    };

constexpr std::array<CallableUseContractOrigin, 1>
    inferredCallableOrigins{
        CallableUseContractOrigin{
            parameter0,
            ContractOrigin::Inferred,
            ContractOrigin::Inferred,
            ContractOrigin::Inferred,
            ContractOrigin::Inferred,
        },
    };

constexpr ObservableSemanticsOrigin
    inferredObservableOrigin{
        ContractOrigin::Inferred,
        ContractOrigin::Inferred,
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
            inferredRetentionOrigins},
        std::span<const CallableUseContractOrigin>{
            inferredCallableOrigins},
        inferredObservableOrigin,
    };

static_assert(
    isContractOriginMetadataWellFormed(
        contract,
        inferredMetadata));

// The exact same semantic contract may have a completely different
// provenance history.
constexpr std::array<ParameterContractOrigin, 2>
    mixedParameterOrigins{
        ParameterContractOrigin{
            parameter0,
            ContractOrigin::TypeDerived,
            ContractOrigin::Explicit,
            ContractOrigin::Explicit,
            ContractOrigin::Inferred,
        },
        ParameterContractOrigin{
            parameter1,
            ContractOrigin::ExternalAsserted,
            ContractOrigin::Explicit,
            ContractOrigin::Inferred,
            ContractOrigin::ExternalAsserted,
        },
    };

constexpr ResultContractOrigin mixedResultOrigin{
    ContractOrigin::Explicit,
    ContractOrigin::Explicit,
};

constexpr std::array<LifetimeDependencyOrigin, 1>
    mixedLifetimeOrigins{
        LifetimeDependencyOrigin{
            resultDependsOnParameter0,
            ContractOrigin::Explicit,
        },
    };

constexpr std::array<CapabilityRetentionOrigin, 1>
    mixedRetentionOrigins{
        CapabilityRetentionOrigin{
            parameter0Entity,
            ContractOrigin::Explicit,
            ContractOrigin::ExternalAsserted,
        },
    };

constexpr std::array<CallableUseContractOrigin, 1>
    mixedCallableOrigins{
        CallableUseContractOrigin{
            parameter0,
            ContractOrigin::Explicit,
            ContractOrigin::Explicit,
            ContractOrigin::ExternalAsserted,
            ContractOrigin::Inferred,
        },
    };

constexpr ObservableSemanticsOrigin
    mixedObservableOrigin{
        ContractOrigin::Explicit,
        ContractOrigin::Inferred,
        ContractOrigin::TypeDerived,
    };

constexpr ContractOriginMetadataView
    mixedMetadata{
        ContractOriginMetadataSchemaV0,
        std::span<const ParameterContractOrigin>{
            mixedParameterOrigins},
        mixedResultOrigin,
        std::span<const LifetimeDependencyOrigin>{
            mixedLifetimeOrigins},
        std::span<const CapabilityRetentionOrigin>{
            mixedRetentionOrigins},
        std::span<const CallableUseContractOrigin>{
            mixedCallableOrigins},
        mixedObservableOrigin,
    };

static_assert(
    isContractOriginMetadataWellFormed(
        contract,
        mixedMetadata));

// Provenance changes do not require a different semantic contract or
// semantic fingerprint input.
constexpr auto semanticBytes =
    canonicalContractCoreV0SerializedSize(contract);

static_assert(semanticBytes.has_value());

// retainedAccess origin must structurally match retainedAccess semantics.
constexpr std::array<ParameterContractOrigin, 2>
    missingAccessOrigin{
        ParameterContractOrigin{
            parameter0,
            ContractOrigin::TypeDerived,
            std::nullopt,
            ContractOrigin::Inferred,
            ContractOrigin::Inferred,
        },
        inferredParameterOrigins[1],
    };

constexpr ContractOriginMetadataView
    invalidMissingAccessOriginMetadata{
        ContractOriginMetadataSchemaV0,
        std::span<const ParameterContractOrigin>{
            missingAccessOrigin},
        inferredResultOrigin,
        std::span<const LifetimeDependencyOrigin>{
            inferredLifetimeOrigins},
        std::span<const CapabilityRetentionOrigin>{
            inferredRetentionOrigins},
        std::span<const CallableUseContractOrigin>{
            inferredCallableOrigins},
        inferredObservableOrigin,
    };

static_assert(
    !isContractOriginMetadataWellFormed(
        contract,
        invalidMissingAccessOriginMetadata));

// Parameter metadata remains positional.
constexpr std::array<ParameterContractOrigin, 2>
    wrongParameterOrigins{
        ParameterContractOrigin{
            parameter1,
            ContractOrigin::Inferred,
            ContractOrigin::Inferred,
            ContractOrigin::Inferred,
            ContractOrigin::Inferred,
        },
        inferredParameterOrigins[1],
    };

constexpr ContractOriginMetadataView
    invalidWrongParameterMetadata{
        ContractOriginMetadataSchemaV0,
        std::span<const ParameterContractOrigin>{
            wrongParameterOrigins},
        inferredResultOrigin,
        std::span<const LifetimeDependencyOrigin>{
            inferredLifetimeOrigins},
        std::span<const CapabilityRetentionOrigin>{
            inferredRetentionOrigins},
        std::span<const CallableUseContractOrigin>{
            inferredCallableOrigins},
        inferredObservableOrigin,
    };

static_assert(
    !isContractOriginMetadataWellFormed(
        contract,
        invalidWrongParameterMetadata));

constexpr std::array<LifetimeDependencyOrigin, 0>
    noLifetimeOrigins{};

constexpr ContractOriginMetadataView
    invalidMissingLifetimeOriginMetadata{
        ContractOriginMetadataSchemaV0,
        std::span<const ParameterContractOrigin>{
            inferredParameterOrigins},
        inferredResultOrigin,
        std::span<const LifetimeDependencyOrigin>{
            noLifetimeOrigins},
        std::span<const CapabilityRetentionOrigin>{
            inferredRetentionOrigins},
        std::span<const CallableUseContractOrigin>{
            inferredCallableOrigins},
        inferredObservableOrigin,
    };

static_assert(
    !isContractOriginMetadataWellFormed(
        contract,
        invalidMissingLifetimeOriginMetadata));

constexpr std::array<LifetimeDependencyOrigin, 2>
    duplicateLifetimeOrigins{
        inferredLifetimeOrigins[0],
        inferredLifetimeOrigins[0],
    };

constexpr ContractOriginMetadataView
    invalidDuplicateLifetimeOriginMetadata{
        ContractOriginMetadataSchemaV0,
        std::span<const ParameterContractOrigin>{
            inferredParameterOrigins},
        inferredResultOrigin,
        std::span<const LifetimeDependencyOrigin>{
            duplicateLifetimeOrigins},
        std::span<const CapabilityRetentionOrigin>{
            inferredRetentionOrigins},
        std::span<const CallableUseContractOrigin>{
            inferredCallableOrigins},
        inferredObservableOrigin,
    };

static_assert(
    !isContractOriginMetadataWellFormed(
        contract,
        invalidDuplicateLifetimeOriginMetadata));

constexpr ContractOriginMetadataView
    invalidOriginSchemaMetadata{
        ContractOriginMetadataSchemaV0 + 1,
        std::span<const ParameterContractOrigin>{
            inferredParameterOrigins},
        inferredResultOrigin,
        std::span<const LifetimeDependencyOrigin>{
            inferredLifetimeOrigins},
        std::span<const CapabilityRetentionOrigin>{
            inferredRetentionOrigins},
        std::span<const CallableUseContractOrigin>{
            inferredCallableOrigins},
        inferredObservableOrigin,
    };

static_assert(
    !isContractOriginMetadataWellFormed(
        contract,
        invalidOriginSchemaMetadata));

} // namespace

// === Origin discriminant validity tests ===

constexpr auto invalidOriginDiscriminant =
    static_cast<ContractOrigin>(0xff);

static_assert(
    !isContractOriginValueWellFormed(
        invalidOriginDiscriminant));

constexpr std::array<ParameterContractOrigin, 2>
    invalidDiscriminantParameterOrigins{
        ParameterContractOrigin{
            parameter0,
            invalidOriginDiscriminant,
            ContractOrigin::Inferred,
            ContractOrigin::Inferred,
            ContractOrigin::Inferred,
        },
        inferredParameterOrigins[1],
    };

constexpr ContractOriginMetadataView
    invalidOriginDiscriminantMetadata{
        ContractOriginMetadataSchemaV0,
        std::span<const ParameterContractOrigin>{
            invalidDiscriminantParameterOrigins},
        inferredResultOrigin,
        std::span<const LifetimeDependencyOrigin>{
            inferredLifetimeOrigins},
        std::span<const CapabilityRetentionOrigin>{
            inferredRetentionOrigins},
        std::span<const CallableUseContractOrigin>{
            inferredCallableOrigins},
        inferredObservableOrigin,
    };

static_assert(
    !isContractOriginMetadataWellFormed(
        contract,
        invalidOriginDiscriminantMetadata));
