#include "DualJ/Semantics/PublicContractExplain.h"

#include <array>
#include <optional>
#include <span>
#include <string>

using namespace dualj::semantics;

namespace {

constexpr ContractParameterIndex parameter0{0};
constexpr ContractParameterIndex parameter1{1};

constexpr auto parameter0Entity =
    ContractEntityRef::parameter(parameter0);

constexpr auto parameter1Entity =
    ContractEntityRef::parameter(parameter1);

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
    ResultRelation::unspecified(),
};

constexpr LifetimeDependency
    resultDependsOnParameter0{
        resultEntity,
        parameter0Entity,
    };

constexpr LifetimeDependency
    resultDependsOnParameter1{
        resultEntity,
        parameter1Entity,
    };

constexpr std::array<LifetimeDependency, 2>
    orderedLifetimeDependencies{
        resultDependsOnParameter0,
        resultDependsOnParameter1,
    };

constexpr std::array<LifetimeDependency, 2>
    reversedLifetimeDependencies{
        resultDependsOnParameter1,
        resultDependsOnParameter0,
    };

constexpr auto resultLifetimeAnchor =
    RetirementAnchor::entityLifetime(
        resultEntity);

constexpr CapabilityRetention
    retentionOfParameter0{
        parameter0Entity,
        AccessPermission::Read,
        resultLifetimeAnchor,
    };

constexpr CapabilityRetention
    retentionOfParameter1{
        parameter1Entity,
        AccessPermission::Mutate,
        resultLifetimeAnchor,
    };

constexpr std::array<CapabilityRetention, 2>
    orderedRetentions{
        retentionOfParameter0,
        retentionOfParameter1,
    };

constexpr std::array<CapabilityRetention, 2>
    reversedRetentions{
        retentionOfParameter1,
        retentionOfParameter0,
    };

constexpr CallableUseContract callable0{
    parameter0,
    RetirementAnchor::callBoundary(),
    InvocationPhase::DuringCall,
    InvocationConcurrency::Serial,
    InvocationCardinality::ZeroOrOne,
};

constexpr CallableUseContract callable1{
    parameter1,
    RetirementAnchor::callBoundary(),
    InvocationPhase::DuringCall,
    InvocationConcurrency::Serial,
    InvocationCardinality::ExactlyOne,
};

constexpr std::array<CallableUseContract, 2>
    orderedCallableUses{
        callable0,
        callable1,
    };

constexpr std::array<CallableUseContract, 2>
    reversedCallableUses{
        callable1,
        callable0,
    };

constexpr ObservableSemantics observable{
    IoPermission::NoIO,
    PanicPermission::NoPanic,
    NumericContract::Strict,
};

constexpr CanonicalFunctionContractView
    orderedContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            parameters},
        resultContract,
        std::span<const LifetimeDependency>{
            orderedLifetimeDependencies},
        std::span<const CapabilityRetention>{
            orderedRetentions},
        std::span<const CallableUseContract>{
            orderedCallableUses},
        observable,
        CallableCompletion::NormalOnly,
    };

constexpr CanonicalFunctionContractView
    reversedContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            parameters},
        resultContract,
        std::span<const LifetimeDependency>{
            reversedLifetimeDependencies},
        std::span<const CapabilityRetention>{
            reversedRetentions},
        std::span<const CallableUseContract>{
            reversedCallableUses},
        observable,
        CallableCompletion::NormalOnly,
    };

static_assert(
    isCanonicalFunctionContractWellFormed(
        orderedContract));

static_assert(
    isCanonicalFunctionContractWellFormed(
        reversedContract));

constexpr std::array<ParameterContractOrigin, 2>
    parameterOrigins{
        ParameterContractOrigin{
            parameter0,
            ContractOrigin::TypeDerived,
            ContractOrigin::Explicit,
            ContractOrigin::Inferred,
            ContractOrigin::Inferred,
        },
        ParameterContractOrigin{
            parameter1,
            ContractOrigin::TypeDerived,
            ContractOrigin::Inferred,
            ContractOrigin::Explicit,
            ContractOrigin::ExternalAsserted,
        },
    };

constexpr ResultContractOrigin resultOrigin{
    ContractOrigin::Explicit,
    ContractOrigin::Inferred,
};

constexpr LifetimeDependencyOrigin
    lifetimeOrigin0{
        resultDependsOnParameter0,
        ContractOrigin::Explicit,
    };

constexpr LifetimeDependencyOrigin
    lifetimeOrigin1{
        resultDependsOnParameter1,
        ContractOrigin::Inferred,
    };

constexpr std::array<LifetimeDependencyOrigin, 2>
    orderedLifetimeOrigins{
        lifetimeOrigin0,
        lifetimeOrigin1,
    };

constexpr std::array<LifetimeDependencyOrigin, 2>
    reversedLifetimeOrigins{
        lifetimeOrigin1,
        lifetimeOrigin0,
    };

constexpr CapabilityRetentionOrigin
    retentionOrigin0{
        parameter0Entity,
        ContractOrigin::Inferred,
        ContractOrigin::Explicit,
    };

constexpr CapabilityRetentionOrigin
    retentionOrigin1{
        parameter1Entity,
        ContractOrigin::ExternalAsserted,
        ContractOrigin::Inferred,
    };

constexpr std::array<CapabilityRetentionOrigin, 2>
    orderedRetentionOrigins{
        retentionOrigin0,
        retentionOrigin1,
    };

constexpr std::array<CapabilityRetentionOrigin, 2>
    reversedRetentionOrigins{
        retentionOrigin1,
        retentionOrigin0,
    };

constexpr CallableUseContractOrigin
    callableOrigin0{
        parameter0,
        ContractOrigin::Inferred,
        ContractOrigin::Explicit,
        ContractOrigin::Inferred,
        ContractOrigin::Inferred,
    };

constexpr CallableUseContractOrigin
    callableOrigin1{
        parameter1,
        ContractOrigin::Inferred,
        ContractOrigin::Inferred,
        ContractOrigin::ExternalAsserted,
        ContractOrigin::Explicit,
    };

constexpr std::array<CallableUseContractOrigin, 2>
    orderedCallableOrigins{
        callableOrigin0,
        callableOrigin1,
    };

constexpr std::array<CallableUseContractOrigin, 2>
    reversedCallableOrigins{
        callableOrigin1,
        callableOrigin0,
    };

constexpr ObservableSemanticsOrigin
    observableOrigin{
        ContractOrigin::Explicit,
        ContractOrigin::Inferred,
        ContractOrigin::TypeDerived,
    };

constexpr ContractOriginMetadataView
    orderedMetadata{
        ContractOriginMetadataSchemaV0,
        std::span<const ParameterContractOrigin>{
            parameterOrigins},
        resultOrigin,
        std::span<const LifetimeDependencyOrigin>{
            orderedLifetimeOrigins},
        std::span<const CapabilityRetentionOrigin>{
            orderedRetentionOrigins},
        std::span<const CallableUseContractOrigin>{
            orderedCallableOrigins},
        observableOrigin,
    };

constexpr ContractOriginMetadataView
    reversedMetadata{
        ContractOriginMetadataSchemaV0,
        std::span<const ParameterContractOrigin>{
            parameterOrigins},
        resultOrigin,
        std::span<const LifetimeDependencyOrigin>{
            reversedLifetimeOrigins},
        std::span<const CapabilityRetentionOrigin>{
            reversedRetentionOrigins},
        std::span<const CallableUseContractOrigin>{
            reversedCallableOrigins},
        observableOrigin,
    };

static_assert(
    isContractOriginMetadataWellFormed(
        orderedContract,
        orderedMetadata));

static_assert(
    isContractOriginMetadataWellFormed(
        reversedContract,
        reversedMetadata));

const std::string expectedSemanticExplain =
    "contract schema=0 explain-format=0\n"
    "parameter 0 ownership=caller-retains"
    " access=read"
    " shape=shape-stable"
    " storage=storage-stable\n"
    "parameter 1 ownership=caller-retains"
    " access=mutate"
    " shape=may-change-shape"
    " storage=may-replace-storage\n"
    "result ownership=borrowed"
    " relation=unspecified\n"
    "lifetime result depends-on parameter 0\n"
    "lifetime result depends-on parameter 1\n"
    "retention parameter 0"
    " access=read"
    " retirement=entity-lifetime(result)\n"
    "retention parameter 1"
    " access=mutate"
    " retirement=entity-lifetime(result)\n"
    "callable parameter 0"
    " retirement=call-boundary"
    " phase=during-call"
    " concurrency=serial"
    " cardinality=zero-or-one\n"
    "callable parameter 1"
    " retirement=call-boundary"
    " phase=during-call"
    " concurrency=serial"
    " cardinality=exactly-one\n"
    "observable io=no-io"
    " panic=no-panic"
    " numerics=strict\n";

const std::string expectedOriginExplain =
    "contract schema=0 explain-format=0\n"
    "parameter 0"
    " ownership=caller-retains [type-derived]"
    " access=read [explicit]"
    " shape=shape-stable [inferred]"
    " storage=storage-stable [inferred]\n"
    "parameter 1"
    " ownership=caller-retains [type-derived]"
    " access=mutate [inferred]"
    " shape=may-change-shape [explicit]"
    " storage=may-replace-storage [external-asserted]\n"
    "result"
    " ownership=borrowed [explicit]"
    " relation=unspecified [inferred]\n"
    "lifetime result depends-on parameter 0 [explicit]\n"
    "lifetime result depends-on parameter 1 [inferred]\n"
    "retention parameter 0"
    " access=read [inferred]"
    " retirement=entity-lifetime(result) [explicit]\n"
    "retention parameter 1"
    " access=mutate [external-asserted]"
    " retirement=entity-lifetime(result) [inferred]\n"
    "callable parameter 0"
    " retirement=call-boundary [inferred]"
    " phase=during-call [explicit]"
    " concurrency=serial [inferred]"
    " cardinality=zero-or-one [inferred]\n"
    "callable parameter 1"
    " retirement=call-boundary [inferred]"
    " phase=during-call [inferred]"
    " concurrency=serial [external-asserted]"
    " cardinality=exactly-one [explicit]\n"
    "observable"
    " io=no-io [explicit]"
    " panic=no-panic [inferred]"
    " numerics=strict [type-derived]\n";

[[nodiscard]] bool
explainTestsHold() {
  const auto semanticOrdered =
      explainCanonicalFunctionContract(
          orderedContract);

  const auto semanticReversed =
      explainCanonicalFunctionContract(
          reversedContract);

  if (!semanticOrdered.has_value() ||
      !semanticReversed.has_value())
    return false;

  if (*semanticOrdered !=
          expectedSemanticExplain ||
      *semanticReversed !=
          expectedSemanticExplain)
    return false;

  // Set-like declaration order must not affect Explain output.
  if (*semanticOrdered !=
      *semanticReversed)
    return false;

  const auto originOrdered =
      explainCanonicalFunctionContract(
          orderedContract,
          orderedMetadata);

  const auto originReversed =
      explainCanonicalFunctionContract(
          reversedContract,
          reversedMetadata);

  if (!originOrdered.has_value() ||
      !originReversed.has_value())
    return false;

  if (*originOrdered !=
          expectedOriginExplain ||
      *originReversed !=
          expectedOriginExplain)
    return false;

  if (*originOrdered !=
      *originReversed)
    return false;

  // Provenance changes only the provenance-aware explanation.
  // Semantic-only explanation remains origin-free.
  if (semanticOrdered->find("[explicit]") !=
          std::string::npos ||
      semanticOrdered->find("[inferred]") !=
          std::string::npos ||
      semanticOrdered->find("[type-derived]") !=
          std::string::npos ||
      semanticOrdered->find("[external-asserted]") !=
          std::string::npos)
    return false;

  constexpr CanonicalFunctionContractView
      invalidContract{
          CanonicalPublicContractSchemaV0 + 1,
          std::span<const ParameterContract>{
              parameters},
          resultContract,
          std::span<const LifetimeDependency>{
              orderedLifetimeDependencies},
          std::span<const CapabilityRetention>{
              orderedRetentions},
          std::span<const CallableUseContract>{
              orderedCallableUses},
          observable,
          CallableCompletion::NormalOnly,
      };

  if (explainCanonicalFunctionContract(
          invalidContract)
          .has_value())
    return false;

  constexpr ContractOriginMetadataView
      invalidMetadata{
          ContractOriginMetadataSchemaV0 + 1,
          std::span<const ParameterContractOrigin>{
              parameterOrigins},
          resultOrigin,
          std::span<const LifetimeDependencyOrigin>{
              orderedLifetimeOrigins},
          std::span<const CapabilityRetentionOrigin>{
              orderedRetentionOrigins},
          std::span<const CallableUseContractOrigin>{
              orderedCallableOrigins},
          observableOrigin,
      };

  if (explainCanonicalFunctionContract(
          orderedContract,
          invalidMetadata)
          .has_value())
    return false;

  return true;
}

} // namespace

int main() {
  return explainTestsHold() ? 0 : 1;
}
