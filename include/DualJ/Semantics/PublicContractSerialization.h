#ifndef DUALJ_SEMANTICS_PUBLICCONTRACTSERIALIZATION_H
#define DUALJ_SEMANTICS_PUBLICCONTRACTSERIALIZATION_H

#include "DualJ/Semantics/PublicContract.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dualj::semantics {

// Canonical contract schema and canonical byte encoding are versioned
// independently.
//
// Schema version describes semantic fields/invariants.
// Encoding version describes the deterministic byte representation.
//
// Lifecycle boundary: both V0 identifiers are currently PRE-FREEZE
// development interfaces.  They do not yet promise cross-compiler-revision
// byte stability, and pre-freeze evolution is permitted while no persisted
// consumer, stable external artifact contract, or explicit freeze gate
// exists.  The first explicit Contract Core V0 freeze gate establishes the
// golden canonical bytes and fingerprints; after that freeze, semantic-field
// changes require a schema-version bump and deterministic-byte-layout
// changes require an encoding-version bump.  See
// docs/research/STEP_236B_PRE_FREEZE_CONTRACT_SCHEMA_FINALIZATION.md.
inline constexpr std::uint32_t
    CanonicalContractCoreEncodingVersionV0 = 0;

namespace contract_encoding_detail {

struct CountingByteSink {
  std::size_t count = 0;

  [[nodiscard]] constexpr bool push(std::uint8_t) {
    ++count;
    return true;
  }
};

struct SpanByteSink {
  std::span<std::uint8_t> output;
  std::size_t offset = 0;

  [[nodiscard]] constexpr bool push(std::uint8_t value) {
    if (offset >= output.size())
      return false;

    output[offset++] = value;
    return true;
  }
};

template <typename Sink>
[[nodiscard]] constexpr bool
emitU32LE(Sink& sink, std::uint32_t value) {
  for (unsigned shift = 0; shift < 32; shift += 8) {
    if (!sink.push(
            static_cast<std::uint8_t>(
                (value >> shift) & 0xffU)))
      return false;
  }

  return true;
}

template <typename Sink>
[[nodiscard]] constexpr bool
emitU64LE(Sink& sink, std::uint64_t value) {
  for (unsigned shift = 0; shift < 64; shift += 8) {
    if (!sink.push(
            static_cast<std::uint8_t>(
                (value >> shift) & 0xffULL)))
      return false;
  }

  return true;
}

// Wire tags are explicit and intentionally independent of the C++ enum
// underlying values. Reordering an enum declaration must not silently
// rewrite package metadata or fingerprints.
[[nodiscard]] constexpr std::optional<std::uint8_t>
canonicalTag(BoundaryOwnership value) {
  switch (value) {
  case BoundaryOwnership::CallerRetains:
    return 0x01;
  case BoundaryOwnership::OwnershipTransferred:
    return 0x02;
  }

  return std::nullopt;
}

[[nodiscard]] constexpr std::optional<std::uint8_t>
canonicalTag(AccessPermission value) {
  switch (value) {
  case AccessPermission::Read:
    return 0x11;
  case AccessPermission::Mutate:
    return 0x12;
  }

  return std::nullopt;
}

[[nodiscard]] constexpr std::optional<std::uint8_t>
canonicalTag(ShapePermission value) {
  switch (value) {
  case ShapePermission::ShapeStable:
    return 0x21;
  case ShapePermission::MayChangeShape:
    return 0x22;
  }

  return std::nullopt;
}

[[nodiscard]] constexpr std::optional<std::uint8_t>
canonicalTag(StoragePermission value) {
  switch (value) {
  case StoragePermission::StorageStable:
    return 0x31;
  case StoragePermission::MayReplaceStorage:
    return 0x32;
  }

  return std::nullopt;
}

[[nodiscard]] constexpr std::optional<std::uint8_t>
canonicalTag(ResultOwnership value) {
  switch (value) {
  case ResultOwnership::Owned:
    return 0x41;
  case ResultOwnership::Borrowed:
    return 0x42;
  }

  return std::nullopt;
}

[[nodiscard]] constexpr std::optional<std::uint8_t>
canonicalTag(ResultRelation::Kind value) {
  switch (value) {
  case ResultRelation::Kind::SemanticallyIndependent:
    return 0x51;
  case ResultRelation::Kind::SameValueInstanceAsParameter:
    return 0x52;
  case ResultRelation::Kind::ViewOfParameter:
    return 0x53;
  case ResultRelation::Kind::Unspecified:
    return 0x54;
  }

  return std::nullopt;
}

[[nodiscard]] constexpr std::optional<std::uint8_t>
canonicalTag(ContractEntityKind value) {
  switch (value) {
  case ContractEntityKind::Parameter:
    return 0x61;
  case ContractEntityKind::Result:
    return 0x62;
  }

  return std::nullopt;
}

[[nodiscard]] constexpr std::optional<std::uint8_t>
canonicalTag(RetirementAnchorKind value) {
  switch (value) {
  case RetirementAnchorKind::CallBoundary:
    return 0x71;
  case RetirementAnchorKind::EntityLifetime:
    return 0x72;
  }

  return std::nullopt;
}

[[nodiscard]] constexpr std::optional<std::uint8_t>
canonicalTag(IoPermission value) {
  switch (value) {
  case IoPermission::NoIO:
    return 0x81;
  case IoPermission::MayIO:
    return 0x82;
  }

  return std::nullopt;
}

[[nodiscard]] constexpr std::optional<std::uint8_t>
canonicalTag(PanicPermission value) {
  switch (value) {
  case PanicPermission::NoPanic:
    return 0x91;
  case PanicPermission::MayPanic:
    return 0x92;
  }

  return std::nullopt;
}

[[nodiscard]] constexpr std::optional<std::uint8_t>
canonicalTag(CallableCompletion value) {
  switch (value) {
  case CallableCompletion::NormalOnly:
    return 0xe1;
  case CallableCompletion::MayDiverge:
    return 0xe2;
  case CallableCompletion::AlwaysDiverges:
    return 0xe3;
  }

  return std::nullopt;
}

[[nodiscard]] constexpr std::optional<std::uint8_t>
canonicalTag(NumericContract value) {
  switch (value) {
  case NumericContract::Strict:
    return 0xa1;
  }

  return std::nullopt;
}

[[nodiscard]] constexpr std::optional<std::uint8_t>
canonicalTag(InvocationPhase value) {
  switch (value) {
  case InvocationPhase::DuringCall:
    return 0xb1;
  case InvocationPhase::MayAfterReturn:
    return 0xb2;
  }

  return std::nullopt;
}

[[nodiscard]] constexpr std::optional<std::uint8_t>
canonicalTag(InvocationConcurrency value) {
  switch (value) {
  case InvocationConcurrency::Serial:
    return 0xc1;
  case InvocationConcurrency::MayOverlap:
    return 0xc2;
  }

  return std::nullopt;
}

[[nodiscard]] constexpr std::optional<std::uint8_t>
canonicalTag(InvocationCardinality value) {
  switch (value) {
  case InvocationCardinality::ZeroOrOne:
    return 0xd1;
  case InvocationCardinality::ExactlyOne:
    return 0xd2;
  case InvocationCardinality::ZeroOrMore:
    return 0xd3;
  case InvocationCardinality::OneOrMore:
    return 0xd4;
  }

  return std::nullopt;
}

template <typename Sink, typename Enum>
[[nodiscard]] constexpr bool
emitEnum(Sink& sink, Enum value) {
  const auto tag = canonicalTag(value);

  return tag.has_value() &&
         sink.push(*tag);
}

template <typename Sink>
[[nodiscard]] constexpr bool
emitEntity(
    Sink& sink,
    ContractEntityRef entity) {
  if (!emitEnum(sink, entity.kind()))
    return false;

  switch (entity.kind()) {
  case ContractEntityKind::Result:
    return !entity.parameterIndex().has_value();

  case ContractEntityKind::Parameter: {
    const auto parameter =
        entity.parameterIndex();

    return parameter.has_value() &&
           emitU32LE(
               sink,
               parameter->value());
  }
  }

  return false;
}

template <typename Sink>
[[nodiscard]] constexpr bool
emitRetirementAnchor(
    Sink& sink,
    const RetirementAnchor& anchor) {
  if (!emitEnum(sink, anchor.kind()))
    return false;

  switch (anchor.kind()) {
  case RetirementAnchorKind::CallBoundary:
    return !anchor.entity().has_value();

  case RetirementAnchorKind::EntityLifetime:
    return anchor.entity().has_value() &&
           emitEntity(
               sink,
               *anchor.entity());
  }

  return false;
}

template <typename Sink>
[[nodiscard]] constexpr bool
emitResultRelation(
    Sink& sink,
    const ResultRelation& relation) {
  if (!emitEnum(sink, relation.kind()))
    return false;

  switch (relation.kind()) {
  case ResultRelation::Kind::SemanticallyIndependent:
  case ResultRelation::Kind::Unspecified:
    return !relation.parameterIndex().has_value();

  case ResultRelation::Kind::SameValueInstanceAsParameter:
  case ResultRelation::Kind::ViewOfParameter:
    return relation.parameterIndex().has_value() &&
           emitU32LE(
               sink,
               relation.parameterIndex()->value());
  }

  return false;
}

[[nodiscard]] constexpr const LifetimeDependency*
findLifetimeDependencyForSourceParameter(
    std::span<const LifetimeDependency> dependencies,
    ContractParameterIndex parameter) {
  const auto source =
      ContractEntityRef::parameter(parameter);

  for (const auto& dependency : dependencies) {
    if (dependency.dependent ==
            ContractEntityRef::result() &&
        dependency.source == source)
      return &dependency;
  }

  return nullptr;
}

template <typename Sink>
[[nodiscard]] constexpr bool
emitCanonicalContractCoreV0(
    Sink& sink,
    const CanonicalFunctionContractView& contract) {
  // Fixed ASCII magic: "DUJCCIR0"
  constexpr std::array<std::uint8_t, 8> magic{
      static_cast<std::uint8_t>('D'),
      static_cast<std::uint8_t>('U'),
      static_cast<std::uint8_t>('J'),
      static_cast<std::uint8_t>('C'),
      static_cast<std::uint8_t>('C'),
      static_cast<std::uint8_t>('I'),
      static_cast<std::uint8_t>('R'),
      static_cast<std::uint8_t>('0'),
  };

  for (const auto byte : magic) {
    if (!sink.push(byte))
      return false;
  }

  if (!emitU32LE(
          sink,
          CanonicalContractCoreEncodingVersionV0))
    return false;

  if (!emitU32LE(
          sink,
          contract.schemaVersion))
    return false;

  if (!emitU64LE(
          sink,
          static_cast<std::uint64_t>(
              contract.parameters.size())))
    return false;

  // Parameter order is semantically positional and therefore preserved.
  for (const auto& parameter : contract.parameters) {
    if (!emitU32LE(
            sink,
            parameter.parameter.value()))
      return false;

    if (!emitEnum(
            sink,
            parameter.boundaryOwnership))
      return false;

    if (parameter.retainedAccess.has_value()) {
      if (!sink.push(0x01))
        return false;

      if (!emitEnum(
              sink,
              *parameter.retainedAccess))
        return false;
    } else {
      if (!sink.push(0x00))
        return false;
    }

    if (!emitEnum(
            sink,
            parameter.shapePermission))
      return false;

    if (!emitEnum(
            sink,
            parameter.storagePermission))
      return false;
  }

  if (!emitEnum(
          sink,
          contract.result.ownership))
    return false;

  if (!emitResultRelation(
          sink,
          contract.result.relation))
    return false;

  // Lifetime dependency declarations are semantically a set.
  // Encode them in source-parameter order, independent of declaration order.
  if (!emitU64LE(
          sink,
          static_cast<std::uint64_t>(
              contract.lifetimeDependencies.size())))
    return false;

  for (std::size_t i = 0;
       i < contract.parameters.size();
       ++i) {
    const ContractParameterIndex parameter{
        static_cast<std::uint32_t>(i)};

    const auto* dependency =
        findLifetimeDependencyForSourceParameter(
            contract.lifetimeDependencies,
            parameter);

    if (dependency == nullptr)
      continue;

    if (!emitEntity(
            sink,
            dependency->dependent))
      return false;

    if (!emitEntity(
            sink,
            dependency->source))
      return false;
  }

  // Retentions are keyed by source parameter. Their declaration order is
  // non-semantic.
  if (!emitU64LE(
          sink,
          static_cast<std::uint64_t>(
              contract.capabilityRetentions.size())))
    return false;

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

    if (!emitEntity(
            sink,
            retention->source))
      return false;

    if (!emitEnum(
            sink,
            retention->access))
      return false;

    if (!emitRetirementAnchor(
            sink,
            retention->retirement))
      return false;
  }

  // Callable uses are likewise keyed by callback parameter.
  if (!emitU64LE(
          sink,
          static_cast<std::uint64_t>(
              contract.callableUses.size())))
    return false;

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

    if (!emitU32LE(
            sink,
            callable->parameter.value()))
      return false;

    if (!emitRetirementAnchor(
            sink,
            callable->retirement))
      return false;

    if (!emitEnum(
            sink,
            callable->phase))
      return false;

    if (!emitEnum(
            sink,
            callable->concurrency))
      return false;

    if (!emitEnum(
            sink,
            callable->cardinality))
      return false;
  }

  if (!emitEnum(
          sink,
          contract.observable.io))
    return false;

  if (!emitEnum(
          sink,
          contract.observable.panic))
    return false;

  if (!emitEnum(
          sink,
          contract.observable.numerics))
    return false;

  if (!emitEnum(
          sink,
          contract.completion))
    return false;

  // Fixed terminator is part of encoding v0 and provides a cheap truncation
  // sanity marker. Length/count fields remain authoritative.
  return sink.push(0xee);
}

} // namespace contract_encoding_detail

// Returns nullopt for an invalid/unencodable CCIR value.
//
// The returned size covers the exact encoding-v0 byte sequence.
[[nodiscard]] constexpr std::optional<std::size_t>
canonicalContractCoreV0SerializedSize(
    const CanonicalFunctionContractView& contract) {
  if (!isCanonicalFunctionContractWellFormed(contract))
    return std::nullopt;

  contract_encoding_detail::CountingByteSink sink;

  if (!contract_encoding_detail::
          emitCanonicalContractCoreV0(
              sink,
              contract))
    return std::nullopt;

  return sink.count;
}

// The output span must have exactly the canonical serialized size.
//
// Exact sizing prevents callers from accidentally treating trailing bytes as
// part of semantic identity.
[[nodiscard]] constexpr bool
serializeCanonicalContractCoreV0Into(
    const CanonicalFunctionContractView& contract,
    std::span<std::uint8_t> output) {
  const auto expectedSize =
      canonicalContractCoreV0SerializedSize(
          contract);

  if (!expectedSize.has_value() ||
      output.size() != *expectedSize)
    return false;

  contract_encoding_detail::SpanByteSink sink{
      output,
      0,
  };

  if (!contract_encoding_detail::
          emitCanonicalContractCoreV0(
              sink,
              contract))
    return false;

  return sink.offset == output.size();
}

[[nodiscard]] inline
std::optional<std::vector<std::uint8_t>>
canonicalContractCoreV0Bytes(
    const CanonicalFunctionContractView& contract) {
  const auto size =
      canonicalContractCoreV0SerializedSize(
          contract);

  if (!size.has_value())
    return std::nullopt;

  std::vector<std::uint8_t> bytes(*size);

  if (!serializeCanonicalContractCoreV0Into(
          contract,
          std::span<std::uint8_t>{bytes}))
    return std::nullopt;

  return bytes;
}

// Contract Core v0 deliberately uses the complete canonical byte sequence as
// its exact semantic fingerprint.
//
// This is not a lossy hash, so equality has no hash-collision caveat:
//
//   equal fingerprint bytes
//       => equal modeled Contract Core v0 semantic identity
//
// It is still NOT a compatibility oracle. Unequal fingerprints must be
// compared with classifyCanonicalFunctionContractCompatibility().
//
// A compact cryptographic digest may later be derived from these bytes for
// indexing/package metadata without becoming the semantic authority.
struct CanonicalContractCoreV0Fingerprint {
  std::vector<std::uint8_t> canonicalBytes;

  friend bool operator==(
      const CanonicalContractCoreV0Fingerprint&,
      const CanonicalContractCoreV0Fingerprint&) = default;
};

[[nodiscard]] inline
std::optional<CanonicalContractCoreV0Fingerprint>
computeCanonicalContractCoreV0Fingerprint(
    const CanonicalFunctionContractView& contract) {
  const auto bytes =
      canonicalContractCoreV0Bytes(contract);

  if (!bytes.has_value())
    return std::nullopt;

  return CanonicalContractCoreV0Fingerprint{
      *bytes,
  };
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_PUBLICCONTRACTSERIALIZATION_H
