#ifndef DUALJ_SEMANTICS_FUNCTIONRESULTLIFETIMEPROVENANCE_H
#define DUALJ_SEMANTICS_FUNCTIONRESULTLIFETIMEPROVENANCE_H

#include "DualJ/Semantics/FunctionSemantics.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace dualj::semantics {

// Internal provenance is attached to ValueInstanceId so carrier-changing
// Move does not erase it.
enum class ValueLifetimeProvenanceKind : std::uint8_t {
  Unknown,
  LocalRoot,
  ParameterRoot,
  Derived,
};

struct ValueLifetimeProvenance {
  ValueInstanceId value;
  ValueLifetimeProvenanceKind kind;

  // Present exactly for Derived.
  std::optional<ValueInstanceId> source;

  // Present exactly for ParameterRoot.
  std::optional<FunctionParameterIndex> parameter;

  [[nodiscard]] static constexpr ValueLifetimeProvenance unknown(
      ValueInstanceId value) {
    return ValueLifetimeProvenance{
        value,
        ValueLifetimeProvenanceKind::Unknown,
        std::nullopt,
        std::nullopt,
    };
  }

  [[nodiscard]] static constexpr ValueLifetimeProvenance localRoot(
      ValueInstanceId value) {
    return ValueLifetimeProvenance{
        value,
        ValueLifetimeProvenanceKind::LocalRoot,
        std::nullopt,
        std::nullopt,
    };
  }

  [[nodiscard]] static constexpr ValueLifetimeProvenance parameterRoot(
      ValueInstanceId value,
      FunctionParameterIndex parameter) {
    return ValueLifetimeProvenance{
        value,
        ValueLifetimeProvenanceKind::ParameterRoot,
        std::nullopt,
        parameter,
    };
  }

  [[nodiscard]] static constexpr ValueLifetimeProvenance derived(
      ValueInstanceId value,
      ValueInstanceId source) {
    return ValueLifetimeProvenance{
        value,
        ValueLifetimeProvenanceKind::Derived,
        source,
        std::nullopt,
    };
  }

  friend constexpr bool operator==(
      const ValueLifetimeProvenance&,
      const ValueLifetimeProvenance&) = default;
};

namespace function_result_lifetime_provenance_detail {

[[nodiscard]] constexpr bool isKnown(ValueLifetimeProvenanceKind kind) {
  switch (kind) {
  case ValueLifetimeProvenanceKind::Unknown:
  case ValueLifetimeProvenanceKind::LocalRoot:
  case ValueLifetimeProvenanceKind::ParameterRoot:
  case ValueLifetimeProvenanceKind::Derived:
    return true;
  }
  return false;
}

[[nodiscard]] constexpr std::optional<std::size_t>
findRecord(
    std::span<const ValueLifetimeProvenance> records,
    ValueInstanceId value) {
  for (std::size_t i = 0; i < records.size(); ++i) {
    if (records[i].value == value)
      return i;
  }
  return std::nullopt;
}

} // namespace function_result_lifetime_provenance_detail

[[nodiscard]] constexpr bool
isValueLifetimeProvenanceWellFormed(
    const ValueLifetimeProvenance& provenance,
    const FunctionSignatureSemanticView& signature) {
  using namespace function_result_lifetime_provenance_detail;

  if (!isFunctionSignatureSemanticWellFormed(signature) ||
      !isKnown(provenance.kind))
    return false;

  switch (provenance.kind) {
  case ValueLifetimeProvenanceKind::Unknown:
  case ValueLifetimeProvenanceKind::LocalRoot:
    return !provenance.source.has_value() &&
           !provenance.parameter.has_value();

  case ValueLifetimeProvenanceKind::ParameterRoot:
    return !provenance.source.has_value() &&
           provenance.parameter.has_value() &&
           provenance.parameter->value() < signature.parameters.size();

  case ValueLifetimeProvenanceKind::Derived:
    return provenance.source.has_value() &&
           *provenance.source != provenance.value &&
           !provenance.parameter.has_value();
  }

  return false;
}

[[nodiscard]] constexpr bool
isValueLifetimeProvenanceRegistryWellFormed(
    std::span<const ValueLifetimeProvenance> records,
    const FunctionSignatureSemanticView& signature) {
  using namespace function_result_lifetime_provenance_detail;

  if (!isFunctionSignatureSemanticWellFormed(signature))
    return false;

  for (std::size_t i = 0; i < records.size(); ++i) {
    if (!isValueLifetimeProvenanceWellFormed(records[i], signature))
      return false;
    for (std::size_t j = i + 1; j < records.size(); ++j) {
      if (records[i].value == records[j].value)
        return false;
    }
  }

  // Missing derived roots mean incomplete knowledge and are valid. A cycle
  // made entirely from present records is structurally malformed.
  for (const auto& start : records) {
    auto cursor = start.value;
    std::size_t traversed = 0;
    while (true) {
      const auto index = findRecord(records, cursor);
      if (!index.has_value())
        break;
      const auto& current = records[*index];
      if (current.kind != ValueLifetimeProvenanceKind::Derived)
        break;
      if (++traversed > records.size())
        return false;
      cursor = *current.source;
    }
  }

  return true;
}

enum class BorrowedResultLifetimeOutcomeKind : std::uint8_t {
  CallerRetainedParameter,
  InvalidLocalSource,
  ConsumedParameterSource,
  UnknownIncomplete,
};

// This boundary-ready attribution deliberately contains no ValueInstanceId.
struct BorrowedResultLifetimeOutcome {
  BorrowedResultLifetimeOutcomeKind kind;

  // Present for CallerRetainedParameter and ConsumedParameterSource.
  std::optional<FunctionParameterIndex> parameter;

  friend constexpr bool operator==(
      const BorrowedResultLifetimeOutcome&,
      const BorrowedResultLifetimeOutcome&) = default;
};

[[nodiscard]] constexpr bool
isBorrowedResultLifetimeOutcomeWellFormed(
    const BorrowedResultLifetimeOutcome& outcome) {
  switch (outcome.kind) {
  case BorrowedResultLifetimeOutcomeKind::CallerRetainedParameter:
  case BorrowedResultLifetimeOutcomeKind::ConsumedParameterSource:
    return outcome.parameter.has_value();

  case BorrowedResultLifetimeOutcomeKind::InvalidLocalSource:
  case BorrowedResultLifetimeOutcomeKind::UnknownIncomplete:
    return !outcome.parameter.has_value();
  }
  return false;
}

[[nodiscard]] constexpr std::optional<BorrowedResultLifetimeOutcome>
resolveBorrowedResultLifetime(
    std::span<const ValueLifetimeProvenance> records,
    ValueInstanceId resultLifetimeSource,
    const FunctionSignatureSemanticView& signature) {
  using namespace function_result_lifetime_provenance_detail;

  if (!isValueLifetimeProvenanceRegistryWellFormed(records, signature))
    return std::nullopt;

  auto cursor = resultLifetimeSource;
  for (std::size_t traversed = 0;
       traversed <= records.size();
       ++traversed) {
    const auto index = findRecord(records, cursor);
    if (!index.has_value()) {
      return BorrowedResultLifetimeOutcome{
          BorrowedResultLifetimeOutcomeKind::UnknownIncomplete,
          std::nullopt,
      };
    }

    const auto& current = records[*index];
    switch (current.kind) {
    case ValueLifetimeProvenanceKind::Unknown:
      return BorrowedResultLifetimeOutcome{
          BorrowedResultLifetimeOutcomeKind::UnknownIncomplete,
          std::nullopt,
      };

    case ValueLifetimeProvenanceKind::LocalRoot:
      return BorrowedResultLifetimeOutcome{
          BorrowedResultLifetimeOutcomeKind::InvalidLocalSource,
          std::nullopt,
      };

    case ValueLifetimeProvenanceKind::ParameterRoot: {
      const auto parameter = *current.parameter;
      const auto disposition =
          signature.parameters[parameter.value()].entryDisposition;
      return BorrowedResultLifetimeOutcome{
          disposition == FunctionParameterEntryDisposition::Borrow
              ? BorrowedResultLifetimeOutcomeKind::CallerRetainedParameter
              : BorrowedResultLifetimeOutcomeKind::ConsumedParameterSource,
          parameter,
      };
    }

    case ValueLifetimeProvenanceKind::Derived:
      cursor = *current.source;
      break;
    }
  }

  return std::nullopt;
}

// Move changes the owner carrier but preserves ValueInstance and therefore
// preserves the provenance record byte-for-byte.
[[nodiscard]] constexpr std::optional<ValueLifetimeProvenance>
preserveLifetimeProvenanceForMove(
    const ValueLifetimeProvenance& provenance,
    ValueInstanceId movedValue) {
  if (provenance.value != movedValue)
    return std::nullopt;
  return provenance;
}

// Copy creates a fresh semantic value and severs source attribution. This
// says nothing about whether backing storage is shared.
[[nodiscard]] constexpr std::optional<ValueLifetimeProvenance>
lifetimeProvenanceForCopy(
    std::span<const ValueLifetimeProvenance> records,
    ValueInstanceId freshValue,
    const FunctionSignatureSemanticView& signature) {
  using namespace function_result_lifetime_provenance_detail;
  if (!isValueLifetimeProvenanceRegistryWellFormed(records, signature) ||
      findRecord(records, freshValue).has_value())
    return std::nullopt;
  return ValueLifetimeProvenance::localRoot(freshValue);
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_FUNCTIONRESULTLIFETIMEPROVENANCE_H
