#ifndef DUALJ_SEMANTICS_PUBLICCONTRACTORIGIN_H
#define DUALJ_SEMANTICS_PUBLICCONTRACTORIGIN_H

#include "DualJ/Semantics/PublicContract.h"

#include <cstdint>
#include <optional>
#include <span>

namespace dualj::semantics {

// Origin metadata is diagnostic/provenance information only.
//
// It does NOT participate in:
//   - canonical semantic serialization,
//   - semantic fingerprint,
//   - caller legality,
//   - compatibility classification,
//   - backend optimization authorization.
//
// In particular, ExternalAsserted records where a contract fact came from;
// it does not by itself establish trust or safety.
enum class ContractOrigin : std::uint8_t {
  Explicit,
  Inferred,
  TypeDerived,
  ExternalAsserted,
};


[[nodiscard]] constexpr bool
isContractOriginValueWellFormed(
    ContractOrigin origin) {
  switch (origin) {
  case ContractOrigin::Explicit:
  case ContractOrigin::Inferred:
  case ContractOrigin::TypeDerived:
  case ContractOrigin::ExternalAsserted:
    return true;
  }

  return false;
}

inline constexpr std::uint32_t
    ContractOriginMetadataSchemaV0 = 0;

struct ParameterContractOrigin {
  ContractParameterIndex parameter;

  ContractOrigin boundaryOwnership;

  // Present exactly when ParameterContract.retainedAccess is present.
  std::optional<ContractOrigin> retainedAccess;

  ContractOrigin shapePermission;
  ContractOrigin storagePermission;

  friend constexpr bool operator==(
      const ParameterContractOrigin&,
      const ParameterContractOrigin&) = default;
};

struct ResultContractOrigin {
  ContractOrigin ownership;
  ContractOrigin relation;

  friend constexpr bool operator==(
      const ResultContractOrigin&,
      const ResultContractOrigin&) = default;
};

struct LifetimeDependencyOrigin {
  LifetimeDependency dependency;
  ContractOrigin origin;

  friend constexpr bool operator==(
      const LifetimeDependencyOrigin&,
      const LifetimeDependencyOrigin&) = default;
};

struct CapabilityRetentionOrigin {
  ContractEntityRef source;
  ContractOrigin access;
  ContractOrigin retirement;

  friend constexpr bool operator==(
      const CapabilityRetentionOrigin&,
      const CapabilityRetentionOrigin&) = default;
};

struct CallableUseContractOrigin {
  ContractParameterIndex parameter;

  ContractOrigin retirement;
  ContractOrigin phase;
  ContractOrigin concurrency;
  ContractOrigin cardinality;

  friend constexpr bool operator==(
      const CallableUseContractOrigin&,
      const CallableUseContractOrigin&) = default;
};

struct ObservableSemanticsOrigin {
  ContractOrigin io;
  ContractOrigin panic;
  ContractOrigin numerics;

  friend constexpr bool operator==(
      const ObservableSemanticsOrigin&,
      const ObservableSemanticsOrigin&) = default;
};

// The metadata mirrors the semantic contract structurally, but is not part
// of that semantic contract.
//
// Set-like semantic collections are matched by semantic key rather than
// declaration position, so their metadata order is also non-semantic.
struct ContractOriginMetadataView {
  std::uint32_t schemaVersion;

  std::span<const ParameterContractOrigin> parameters;

  ResultContractOrigin result;

  std::span<const LifetimeDependencyOrigin>
      lifetimeDependencies;

  std::span<const CapabilityRetentionOrigin>
      capabilityRetentions;

  std::span<const CallableUseContractOrigin>
      callableUses;

  ObservableSemanticsOrigin observable;
};

[[nodiscard]] constexpr const LifetimeDependencyOrigin*
findLifetimeDependencyOrigin(
    std::span<const LifetimeDependencyOrigin> origins,
    const LifetimeDependency& dependency) {
  for (const auto& origin : origins) {
    if (origin.dependency == dependency)
      return &origin;
  }

  return nullptr;
}

[[nodiscard]] constexpr const CapabilityRetentionOrigin*
findCapabilityRetentionOrigin(
    std::span<const CapabilityRetentionOrigin> origins,
    ContractEntityRef source) {
  for (const auto& origin : origins) {
    if (origin.source == source)
      return &origin;
  }

  return nullptr;
}

[[nodiscard]] constexpr const CallableUseContractOrigin*
findCallableUseOrigin(
    std::span<const CallableUseContractOrigin> origins,
    ContractParameterIndex parameter) {
  for (const auto& origin : origins) {
    if (origin.parameter == parameter)
      return &origin;
  }

  return nullptr;
}

[[nodiscard]] constexpr bool
isContractOriginMetadataWellFormed(
    const CanonicalFunctionContractView& contract,
    const ContractOriginMetadataView& metadata) {
  if (!isCanonicalFunctionContractWellFormed(contract))
    return false;

  if (metadata.schemaVersion !=
      ContractOriginMetadataSchemaV0)
    return false;

  if (!isContractOriginValueWellFormed(
          metadata.result.ownership) ||
      !isContractOriginValueWellFormed(
          metadata.result.relation) ||
      !isContractOriginValueWellFormed(
          metadata.observable.io) ||
      !isContractOriginValueWellFormed(
          metadata.observable.panic) ||
      !isContractOriginValueWellFormed(
          metadata.observable.numerics))
    return false;

  if (metadata.parameters.size() !=
      contract.parameters.size())
    return false;

  for (std::size_t i = 0;
       i < contract.parameters.size();
       ++i) {
    const auto& semantic =
        contract.parameters[i];

    const auto& origin =
        metadata.parameters[i];

    if (!isContractOriginValueWellFormed(
            origin.boundaryOwnership) ||
        !isContractOriginValueWellFormed(
            origin.shapePermission) ||
        !isContractOriginValueWellFormed(
            origin.storagePermission))
      return false;

    if (origin.retainedAccess.has_value() &&
        !isContractOriginValueWellFormed(
            *origin.retainedAccess))
      return false;

    if (origin.parameter != semantic.parameter)
      return false;

    if (origin.retainedAccess.has_value() !=
        semantic.retainedAccess.has_value())
      return false;
  }

  if (metadata.lifetimeDependencies.size() !=
      contract.lifetimeDependencies.size())
    return false;

  for (std::size_t i = 0;
       i < metadata.lifetimeDependencies.size();
       ++i) {
    const auto& origin =
        metadata.lifetimeDependencies[i];

    if (!isContractOriginValueWellFormed(
            origin.origin))
      return false;

    // Origin validation depends only on the public semantic relation,
    // never on canonical-serialization implementation details.
    if (!containsLifetimeDependency(
            contract.lifetimeDependencies,
            origin.dependency.dependent,
            origin.dependency.source))
      return false;

    for (std::size_t j = i + 1;
         j < metadata.lifetimeDependencies.size();
         ++j) {
      if (metadata.lifetimeDependencies[j].dependency ==
          origin.dependency)
        return false;
    }
  }

  if (metadata.capabilityRetentions.size() !=
      contract.capabilityRetentions.size())
    return false;

  for (std::size_t i = 0;
       i < metadata.capabilityRetentions.size();
       ++i) {
    const auto& origin =
        metadata.capabilityRetentions[i];

    if (!isContractOriginValueWellFormed(
            origin.access) ||
        !isContractOriginValueWellFormed(
            origin.retirement))
      return false;

    if (findCapabilityRetention(
            contract.capabilityRetentions,
            origin.source) ==
        nullptr)
      return false;

    for (std::size_t j = i + 1;
         j < metadata.capabilityRetentions.size();
         ++j) {
      if (metadata.capabilityRetentions[j].source ==
          origin.source)
        return false;
    }
  }

  if (metadata.callableUses.size() !=
      contract.callableUses.size())
    return false;

  for (std::size_t i = 0;
       i < metadata.callableUses.size();
       ++i) {
    const auto& origin =
        metadata.callableUses[i];

    if (!isContractOriginValueWellFormed(
            origin.retirement) ||
        !isContractOriginValueWellFormed(
            origin.phase) ||
        !isContractOriginValueWellFormed(
            origin.concurrency) ||
        !isContractOriginValueWellFormed(
            origin.cardinality))
      return false;

    if (findCallableUse(
            contract.callableUses,
            origin.parameter) ==
        nullptr)
      return false;

    for (std::size_t j = i + 1;
         j < metadata.callableUses.size();
         ++j) {
      if (metadata.callableUses[j].parameter ==
          origin.parameter)
        return false;
    }
  }

  return true;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_PUBLICCONTRACTORIGIN_H
