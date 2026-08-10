#ifndef DUALJ_SEMANTICS_CONTRACTPROJECTIONORIGIN_H
#define DUALJ_SEMANTICS_CONTRACTPROJECTIONORIGIN_H

#include "DualJ/Semantics/ContractProjection.h"
#include "DualJ/Semantics/PublicContractOrigin.h"

#include <cstdint>
#include <span>
#include <utility>
#include <variant>
#include <vector>

namespace dualj::semantics {

// Provenance is not inferred from the semantic value.
//
// For example:
//
//   BoundaryOwnership::CallerRetains
//
// might be TypeDerived today, Explicit in a future source contract, or
// ExternalAsserted at a foreign boundary. This layer validates and preserves
// provenance supplied by the fact-producing layer; it does not invent it.
class ProjectedContractOriginMetadata {
public:
  ProjectedContractOriginMetadata(
      std::vector<ParameterContractOrigin> parameters,
      ResultContractOrigin result,
      std::vector<LifetimeDependencyOrigin>
          lifetimeDependencies,
      std::vector<CapabilityRetentionOrigin>
          capabilityRetentions,
      std::vector<CallableUseContractOrigin>
          callableUses,
      ObservableSemanticsOrigin observable)
      : parameters_(std::move(parameters)),
        result_(result),
        lifetimeDependencies_(
            std::move(lifetimeDependencies)),
        capabilityRetentions_(
            std::move(capabilityRetentions)),
        callableUses_(
            std::move(callableUses)),
        observable_(observable) {}

  [[nodiscard]]
  ContractOriginMetadataView view() const {
    return ContractOriginMetadataView{
        ContractOriginMetadataSchemaV0,
        std::span<const ParameterContractOrigin>{
            parameters_},
        result_,
        std::span<const LifetimeDependencyOrigin>{
            lifetimeDependencies_},
        std::span<const CapabilityRetentionOrigin>{
            capabilityRetentions_},
        std::span<const CallableUseContractOrigin>{
            callableUses_},
        observable_,
    };
  }

private:
  std::vector<ParameterContractOrigin>
      parameters_;

  ResultContractOrigin result_;

  std::vector<LifetimeDependencyOrigin>
      lifetimeDependencies_;

  std::vector<CapabilityRetentionOrigin>
      capabilityRetentions_;

  std::vector<CallableUseContractOrigin>
      callableUses_;

  ObservableSemanticsOrigin observable_;
};

enum class ContractOriginProjectionFailureKind
    : std::uint8_t {
  InvalidProjectedContract,
  InvalidMetadata,
};

struct ContractOriginProjectionFailure {
  ContractOriginProjectionFailureKind kind;

  friend bool operator==(
      const ContractOriginProjectionFailure&,
      const ContractOriginProjectionFailure&) = default;
};

using ContractOriginProjectionResult =
    std::variant<
        ProjectedContractOriginMetadata,
        ContractOriginProjectionFailure>;

// Validates provenance against an already projected semantic contract and
// copies it into stable owning storage.
//
// This function deliberately does not infer ContractOrigin from semantic
// values. The producer of each fact owns its provenance classification.
[[nodiscard]]
inline ContractOriginProjectionResult
projectContractOriginMetadata(
    const ProjectedCanonicalFunctionContract& contract,
    const ContractOriginMetadataView& metadata) {
  const auto semanticView =
      contract.view();

  if (!isCanonicalFunctionContractWellFormed(
          semanticView)) {
    return ContractOriginProjectionFailure{
        ContractOriginProjectionFailureKind::
            InvalidProjectedContract,
    };
  }

  if (!isContractOriginMetadataWellFormed(
          semanticView,
          metadata)) {
    return ContractOriginProjectionFailure{
        ContractOriginProjectionFailureKind::
            InvalidMetadata,
    };
  }

  return ProjectedContractOriginMetadata{
      std::vector<ParameterContractOrigin>{
          metadata.parameters.begin(),
          metadata.parameters.end()},
      metadata.result,
      std::vector<LifetimeDependencyOrigin>{
          metadata.lifetimeDependencies.begin(),
          metadata.lifetimeDependencies.end()},
      std::vector<CapabilityRetentionOrigin>{
          metadata.capabilityRetentions.begin(),
          metadata.capabilityRetentions.end()},
      std::vector<CallableUseContractOrigin>{
          metadata.callableUses.begin(),
          metadata.callableUses.end()},
      metadata.observable,
  };
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_CONTRACTPROJECTIONORIGIN_H
