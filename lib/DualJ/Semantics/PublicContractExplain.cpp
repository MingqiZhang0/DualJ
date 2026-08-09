#include "DualJ/Semantics/PublicContractExplain.h"

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

namespace dualj::semantics {
namespace {

[[nodiscard]] bool
appendUnsigned(
    std::string& output,
    std::uint32_t value) {
  std::array<char, 16> buffer{};

  const auto result =
      std::to_chars(
          buffer.data(),
          buffer.data() + buffer.size(),
          value);

  if (result.ec != std::errc{})
    return false;

  output.append(
      buffer.data(),
      static_cast<std::size_t>(
          result.ptr - buffer.data()));

  return true;
}

[[nodiscard]] bool
appendToken(
    std::string& output,
    std::optional<std::string_view> token) {
  if (!token.has_value())
    return false;

  output.append(
      token->data(),
      token->size());

  return true;
}

[[nodiscard]] constexpr
std::optional<std::string_view>
boundaryOwnershipText(
    BoundaryOwnership value) {
  switch (value) {
  case BoundaryOwnership::CallerRetains:
    return "caller-retains";

  case BoundaryOwnership::OwnershipTransferred:
    return "ownership-transferred";
  }

  return std::nullopt;
}

[[nodiscard]] constexpr
std::optional<std::string_view>
accessPermissionText(
    AccessPermission value) {
  switch (value) {
  case AccessPermission::Read:
    return "read";

  case AccessPermission::Mutate:
    return "mutate";
  }

  return std::nullopt;
}

[[nodiscard]] constexpr
std::optional<std::string_view>
shapePermissionText(
    ShapePermission value) {
  switch (value) {
  case ShapePermission::ShapeStable:
    return "shape-stable";

  case ShapePermission::MayChangeShape:
    return "may-change-shape";
  }

  return std::nullopt;
}

[[nodiscard]] constexpr
std::optional<std::string_view>
storagePermissionText(
    StoragePermission value) {
  switch (value) {
  case StoragePermission::StorageStable:
    return "storage-stable";

  case StoragePermission::MayReplaceStorage:
    return "may-replace-storage";
  }

  return std::nullopt;
}

[[nodiscard]] constexpr
std::optional<std::string_view>
resultOwnershipText(
    ResultOwnership value) {
  switch (value) {
  case ResultOwnership::Owned:
    return "owned";

  case ResultOwnership::Borrowed:
    return "borrowed";
  }

  return std::nullopt;
}

[[nodiscard]] constexpr
std::optional<std::string_view>
ioPermissionText(
    IoPermission value) {
  switch (value) {
  case IoPermission::NoIO:
    return "no-io";

  case IoPermission::MayIO:
    return "may-io";
  }

  return std::nullopt;
}

[[nodiscard]] constexpr
std::optional<std::string_view>
panicPermissionText(
    PanicPermission value) {
  switch (value) {
  case PanicPermission::NoPanic:
    return "no-panic";

  case PanicPermission::MayPanic:
    return "may-panic";
  }

  return std::nullopt;
}

[[nodiscard]] constexpr
std::optional<std::string_view>
numericContractText(
    NumericContract value) {
  switch (value) {
  case NumericContract::Strict:
    return "strict";
  }

  return std::nullopt;
}

[[nodiscard]] constexpr
std::optional<std::string_view>
invocationPhaseText(
    InvocationPhase value) {
  switch (value) {
  case InvocationPhase::DuringCall:
    return "during-call";

  case InvocationPhase::MayAfterReturn:
    return "may-after-return";
  }

  return std::nullopt;
}

[[nodiscard]] constexpr
std::optional<std::string_view>
invocationConcurrencyText(
    InvocationConcurrency value) {
  switch (value) {
  case InvocationConcurrency::Serial:
    return "serial";

  case InvocationConcurrency::MayOverlap:
    return "may-overlap";
  }

  return std::nullopt;
}

[[nodiscard]] constexpr
std::optional<std::string_view>
invocationCardinalityText(
    InvocationCardinality value) {
  switch (value) {
  case InvocationCardinality::ZeroOrOne:
    return "zero-or-one";

  case InvocationCardinality::ExactlyOne:
    return "exactly-one";

  case InvocationCardinality::ZeroOrMore:
    return "zero-or-more";

  case InvocationCardinality::OneOrMore:
    return "one-or-more";
  }

  return std::nullopt;
}

[[nodiscard]] constexpr
std::optional<std::string_view>
contractOriginText(
    ContractOrigin value) {
  switch (value) {
  case ContractOrigin::Explicit:
    return "explicit";

  case ContractOrigin::Inferred:
    return "inferred";

  case ContractOrigin::TypeDerived:
    return "type-derived";

  case ContractOrigin::ExternalAsserted:
    return "external-asserted";
  }

  return std::nullopt;
}

[[nodiscard]] bool
appendOriginSuffix(
    std::string& output,
    const ContractOrigin* origin) {
  if (origin == nullptr)
    return true;

  const auto text =
      contractOriginText(*origin);

  if (!text.has_value())
    return false;

  output.append(" [");
  output.append(
      text->data(),
      text->size());
  output.push_back(']');

  return true;
}

[[nodiscard]] bool
appendEntity(
    std::string& output,
    ContractEntityRef entity) {
  switch (entity.kind()) {
  case ContractEntityKind::Result:
    if (entity.parameterIndex().has_value())
      return false;

    output.append("result");
    return true;

  case ContractEntityKind::Parameter: {
    const auto parameter =
        entity.parameterIndex();

    if (!parameter.has_value())
      return false;

    output.append("parameter ");

    return appendUnsigned(
        output,
        parameter->value());
  }
  }

  return false;
}

[[nodiscard]] bool
appendRetirementAnchor(
    std::string& output,
    const RetirementAnchor& anchor) {
  switch (anchor.kind()) {
  case RetirementAnchorKind::CallBoundary:
    if (anchor.entity().has_value())
      return false;

    output.append("call-boundary");
    return true;

  case RetirementAnchorKind::EntityLifetime:
    if (!anchor.entity().has_value())
      return false;

    output.append("entity-lifetime(");

    if (!appendEntity(
            output,
            *anchor.entity()))
      return false;

    output.push_back(')');
    return true;
  }

  return false;
}

[[nodiscard]] bool
appendResultRelation(
    std::string& output,
    const ResultRelation& relation) {
  switch (relation.kind()) {
  case ResultRelation::Kind::SemanticallyIndependent:
    if (relation.parameterIndex().has_value())
      return false;

    output.append("semantically-independent");
    return true;

  case ResultRelation::Kind::SameValueInstanceAsParameter: {
    const auto parameter =
        relation.parameterIndex();

    if (!parameter.has_value())
      return false;

    output.append(
        "same-value-instance-as(parameter ");

    if (!appendUnsigned(
            output,
            parameter->value()))
      return false;

    output.push_back(')');
    return true;
  }

  case ResultRelation::Kind::ViewOfParameter: {
    const auto parameter =
        relation.parameterIndex();

    if (!parameter.has_value())
      return false;

    output.append("view-of(parameter ");

    if (!appendUnsigned(
            output,
            parameter->value()))
      return false;

    output.push_back(')');
    return true;
  }

  case ResultRelation::Kind::Unspecified:
    if (relation.parameterIndex().has_value())
      return false;

    output.append("unspecified");
    return true;
  }

  return false;
}

[[nodiscard]] constexpr const LifetimeDependency*
findResultLifetimeDependency(
    std::span<const LifetimeDependency> dependencies,
    ContractParameterIndex sourceParameter) {
  const auto dependent =
      ContractEntityRef::result();

  const auto source =
      ContractEntityRef::parameter(
          sourceParameter);

  for (const auto& dependency : dependencies) {
    if (dependency.dependent == dependent &&
        dependency.source == source)
      return &dependency;
  }

  return nullptr;
}

[[nodiscard]]
std::optional<std::string>
explainImpl(
    const CanonicalFunctionContractView& contract,
    const ContractOriginMetadataView* metadata) {
  if (!isCanonicalFunctionContractWellFormed(
          contract))
    return std::nullopt;

  if (metadata != nullptr &&
      !isContractOriginMetadataWellFormed(
          contract,
          *metadata))
    return std::nullopt;

  std::string output;

  output.append("contract schema=");

  if (!appendUnsigned(
          output,
          contract.schemaVersion))
    return std::nullopt;

  output.append(" explain-format=");

  if (!appendUnsigned(
          output,
          CanonicalContractExplainFormatV0))
    return std::nullopt;

  output.push_back('\n');

  for (std::size_t i = 0;
       i < contract.parameters.size();
       ++i) {
    const auto& parameter =
        contract.parameters[i];

    const ParameterContractOrigin*
        parameterOrigin =
            metadata == nullptr
                ? nullptr
                : &metadata->parameters[i];

    output.append("parameter ");

    if (!appendUnsigned(
            output,
            parameter.parameter.value()))
      return std::nullopt;

    output.append(" ownership=");

    if (!appendToken(
            output,
            boundaryOwnershipText(
                parameter.boundaryOwnership)))
      return std::nullopt;

    if (!appendOriginSuffix(
            output,
            parameterOrigin == nullptr
                ? nullptr
                : &parameterOrigin->
                      boundaryOwnership))
      return std::nullopt;

    output.append(" access=");

    if (parameter.retainedAccess.has_value()) {
      if (!appendToken(
              output,
              accessPermissionText(
                  *parameter.retainedAccess)))
        return std::nullopt;

      const ContractOrigin* accessOrigin =
          nullptr;

      if (parameterOrigin != nullptr) {
        if (!parameterOrigin->
                retainedAccess.has_value())
          return std::nullopt;

        accessOrigin =
            &*parameterOrigin->retainedAccess;
      }

      if (!appendOriginSuffix(
              output,
              accessOrigin))
        return std::nullopt;
    } else {
      output.append("none");
    }

    output.append(" shape=");

    if (!appendToken(
            output,
            shapePermissionText(
                parameter.shapePermission)))
      return std::nullopt;

    if (!appendOriginSuffix(
            output,
            parameterOrigin == nullptr
                ? nullptr
                : &parameterOrigin->
                      shapePermission))
      return std::nullopt;

    output.append(" storage=");

    if (!appendToken(
            output,
            storagePermissionText(
                parameter.storagePermission)))
      return std::nullopt;

    if (!appendOriginSuffix(
            output,
            parameterOrigin == nullptr
                ? nullptr
                : &parameterOrigin->
                      storagePermission))
      return std::nullopt;

    output.push_back('\n');
  }

  output.append("result ownership=");

  if (!appendToken(
          output,
          resultOwnershipText(
              contract.result.ownership)))
    return std::nullopt;

  if (!appendOriginSuffix(
          output,
          metadata == nullptr
              ? nullptr
              : &metadata->result.ownership))
    return std::nullopt;

  output.append(" relation=");

  if (!appendResultRelation(
          output,
          contract.result.relation))
    return std::nullopt;

  if (!appendOriginSuffix(
          output,
          metadata == nullptr
              ? nullptr
              : &metadata->result.relation))
    return std::nullopt;

  output.push_back('\n');

  // Lifetime dependencies are a semantic set.
  // Explain them in stable source-parameter order.
  for (std::size_t i = 0;
       i < contract.parameters.size();
       ++i) {
    const ContractParameterIndex parameter{
        static_cast<std::uint32_t>(i)};

    const auto* dependency =
        findResultLifetimeDependency(
            contract.lifetimeDependencies,
            parameter);

    if (dependency == nullptr)
      continue;

    output.append("lifetime ");

    if (!appendEntity(
            output,
            dependency->dependent))
      return std::nullopt;

    output.append(" depends-on ");

    if (!appendEntity(
            output,
            dependency->source))
      return std::nullopt;

    const LifetimeDependencyOrigin* origin =
        metadata == nullptr
            ? nullptr
            : findLifetimeDependencyOrigin(
                  metadata->lifetimeDependencies,
                  *dependency);

    if (metadata != nullptr &&
        origin == nullptr)
      return std::nullopt;

    if (!appendOriginSuffix(
            output,
            origin == nullptr
                ? nullptr
                : &origin->origin))
      return std::nullopt;

    output.push_back('\n');
  }

  // Capability retentions are keyed by source parameter.
  for (std::size_t i = 0;
       i < contract.parameters.size();
       ++i) {
    const auto source =
        ContractEntityRef::parameter(
            ContractParameterIndex{
                static_cast<std::uint32_t>(i)});

    const auto* retention =
        findCapabilityRetention(
            contract.capabilityRetentions,
            source);

    if (retention == nullptr)
      continue;

    const CapabilityRetentionOrigin* origin =
        metadata == nullptr
            ? nullptr
            : findCapabilityRetentionOrigin(
                  metadata->capabilityRetentions,
                  source);

    if (metadata != nullptr &&
        origin == nullptr)
      return std::nullopt;

    output.append("retention ");

    if (!appendEntity(
            output,
            retention->source))
      return std::nullopt;

    output.append(" access=");

    if (!appendToken(
            output,
            accessPermissionText(
                retention->access)))
      return std::nullopt;

    if (!appendOriginSuffix(
            output,
            origin == nullptr
                ? nullptr
                : &origin->access))
      return std::nullopt;

    output.append(" retirement=");

    if (!appendRetirementAnchor(
            output,
            retention->retirement))
      return std::nullopt;

    if (!appendOriginSuffix(
            output,
            origin == nullptr
                ? nullptr
                : &origin->retirement))
      return std::nullopt;

    output.push_back('\n');
  }

  // Callable uses are likewise keyed by parameter.
  for (std::size_t i = 0;
       i < contract.parameters.size();
       ++i) {
    const ContractParameterIndex parameter{
        static_cast<std::uint32_t>(i)};

    const auto* callable =
        findCallableUse(
            contract.callableUses,
            parameter);

    if (callable == nullptr)
      continue;

    const CallableUseContractOrigin* origin =
        metadata == nullptr
            ? nullptr
            : findCallableUseOrigin(
                  metadata->callableUses,
                  parameter);

    if (metadata != nullptr &&
        origin == nullptr)
      return std::nullopt;

    output.append("callable parameter ");

    if (!appendUnsigned(
            output,
            callable->parameter.value()))
      return std::nullopt;

    output.append(" retirement=");

    if (!appendRetirementAnchor(
            output,
            callable->retirement))
      return std::nullopt;

    if (!appendOriginSuffix(
            output,
            origin == nullptr
                ? nullptr
                : &origin->retirement))
      return std::nullopt;

    output.append(" phase=");

    if (!appendToken(
            output,
            invocationPhaseText(
                callable->phase)))
      return std::nullopt;

    if (!appendOriginSuffix(
            output,
            origin == nullptr
                ? nullptr
                : &origin->phase))
      return std::nullopt;

    output.append(" concurrency=");

    if (!appendToken(
            output,
            invocationConcurrencyText(
                callable->concurrency)))
      return std::nullopt;

    if (!appendOriginSuffix(
            output,
            origin == nullptr
                ? nullptr
                : &origin->concurrency))
      return std::nullopt;

    output.append(" cardinality=");

    if (!appendToken(
            output,
            invocationCardinalityText(
                callable->cardinality)))
      return std::nullopt;

    if (!appendOriginSuffix(
            output,
            origin == nullptr
                ? nullptr
                : &origin->cardinality))
      return std::nullopt;

    output.push_back('\n');
  }

  output.append("observable io=");

  if (!appendToken(
          output,
          ioPermissionText(
              contract.observable.io)))
    return std::nullopt;

  if (!appendOriginSuffix(
          output,
          metadata == nullptr
              ? nullptr
              : &metadata->observable.io))
    return std::nullopt;

  output.append(" panic=");

  if (!appendToken(
          output,
          panicPermissionText(
              contract.observable.panic)))
    return std::nullopt;

  if (!appendOriginSuffix(
          output,
          metadata == nullptr
              ? nullptr
              : &metadata->observable.panic))
    return std::nullopt;

  output.append(" numerics=");

  if (!appendToken(
          output,
          numericContractText(
              contract.observable.numerics)))
    return std::nullopt;

  if (!appendOriginSuffix(
          output,
          metadata == nullptr
              ? nullptr
              : &metadata->observable.numerics))
    return std::nullopt;

  output.push_back('\n');

  return output;
}

} // namespace

std::optional<std::string>
explainCanonicalFunctionContract(
    const CanonicalFunctionContractView& contract) {
  return explainImpl(
      contract,
      nullptr);
}

std::optional<std::string>
explainCanonicalFunctionContract(
    const CanonicalFunctionContractView& contract,
    const ContractOriginMetadataView& metadata) {
  return explainImpl(
      contract,
      &metadata);
}

} // namespace dualj::semantics
