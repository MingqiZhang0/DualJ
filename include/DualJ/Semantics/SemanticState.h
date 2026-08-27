#ifndef DUALJ_SEMANTICS_SEMANTICSTATE_H
#define DUALJ_SEMANTICS_SEMANTICSTATE_H

#include "DualJ/Semantics/SemanticTypes.h"
#include "DualJ/Tool/PerfDetail.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <type_traits>
#include <variant>
#include <vector>

namespace dualj::semantics {

enum class UninitializedCause : std::uint8_t {
  NeverInitialized,
  MovedFrom,
};

struct UninitializedDiagnosticFact {
  BindingId binding;
  UninitializedCause cause;

  friend constexpr bool operator==(
      const UninitializedDiagnosticFact&,
      const UninitializedDiagnosticFact&) = default;
};

struct BindingFact {
  BindingId binding;
  SemanticType type;
  InitState init;
  IdentityState identity;
  // Gate D: present IFF this binding was introduced by the dedicated
  // `Rational ? Irrational` declaration. The declared domain is binding
  // metadata; `type` then holds the canonical first domain member
  // (Rational) purely as a path-invariant join/equality key - every
  // type-QUERY path (read, assignment compatibility) must consult
  // declaredDomain first and never trust `type` alone for such a
  // binding. Ordinary bindings always carry std::nullopt here.
  std::optional<DeclaredExactClassDomain> declaredDomain = std::nullopt;

  friend constexpr bool operator==(const BindingFact&,
                                   const BindingFact&) = default;
};

struct UninitializedBindingResult {
  BindingFact binding;
  UninitializedDiagnosticFact diagnostic;

  friend constexpr bool operator==(
      const UninitializedBindingResult&,
      const UninitializedBindingResult&) = default;
};

[[nodiscard]] constexpr UninitializedBindingResult
declareUninitializedBinding(
    BindingId binding,
    SemanticType type) {
  return UninitializedBindingResult{
      BindingFact{
          binding,
          type,
          InitState::Uninitialized,
          IdentityState::none(),
      },
      UninitializedDiagnosticFact{
          binding,
          UninitializedCause::NeverInitialized,
      },
  };
}

// Gate D: declaration of ONE persistent exact-classification binding
// (`Rational ? Irrational x`). The slot state begins Uninitialized -
// there is NO value and U is not observable as one. `type` holds the
// canonical first domain member (Rational) as the path-invariant key;
// the declaredDomain tag is the authoritative domain fact.
[[nodiscard]] constexpr UninitializedBindingResult
declareUninitializedExactClassBinding(BindingId binding) {
  auto result = declareUninitializedBinding(
      binding, SemanticType::builtin(BuiltinTypeKind::Rational));
  result.binding.declaredDomain = DeclaredExactClassDomain{};
  return result;
}

[[nodiscard]] constexpr bool
isStraightLineBindingFactWellFormed(const BindingFact& fact) {
  switch (fact.init) {
  case InitState::Uninitialized:
    return fact.identity.kind() == IdentityState::Kind::None;

  case InitState::Initialized:
    return fact.identity.kind() == IdentityState::Kind::Exact &&
           fact.identity.exactValue().has_value();

  case InitState::MaybeInitialized:
    return false;
  }

  return false;
}

struct ValueRecord {
  ValueInstanceId value;
  SemanticType type;
  std::optional<StorageObjectId> storage;

  friend constexpr bool operator==(const ValueRecord&,
                                   const ValueRecord&) = default;
};

// An owning production registry whose construction API makes ValueInstanceId
// uniqueness an incremental invariant. Records remain in their canonical
// publication order; a separate sorted identity index proves uniqueness and
// supports exact lookup without imposing an ordering semantic on the records.
// The generic predicate below remains the fail-closed authority for unproven
// external/adversarial spans.
class IndexedValueRegistry {
public:
  using const_iterator = std::vector<ValueRecord>::const_iterator;

  [[nodiscard]] bool tryPushBack(const ValueRecord& record) {
    const auto position =
        std::lower_bound(identities_.begin(), identities_.end(), record.value);
    if (position != identities_.end() && *position == record.value)
      return false;
    records_.push_back(record);
    identities_.insert(position, record.value);
    appendResearchShadow(record, records_.size() - 1);
    return true;
  }

  void push_back(const ValueRecord& record) {
    if (!tryPushBack(record))
      std::abort(); // internal construction-invariant violation
  }

  template <typename Iterator>
  [[nodiscard]] bool tryAppend(Iterator first, Iterator last) {
    std::vector<ValueRecord> appended(first, last);
    if (appended.empty())
      return true;
    std::vector<ValueInstanceId> additions;
    additions.reserve(appended.size());
    for (const auto& record : appended)
      additions.push_back(record.value);
    std::sort(additions.begin(), additions.end());
    if (std::adjacent_find(additions.begin(), additions.end()) !=
        additions.end())
      return false;
    for (const auto value : additions)
      if (std::binary_search(identities_.begin(), identities_.end(), value))
        return false;
    std::vector<ValueInstanceId> merged;
    merged.reserve(identities_.size() + additions.size());
    std::merge(identities_.begin(), identities_.end(), additions.begin(),
               additions.end(), std::back_inserter(merged));
    const std::size_t firstOrdinal = records_.size();
    records_.insert(records_.end(), appended.begin(), appended.end());
    identities_ = std::move(merged);
    for (std::size_t index = 0; index < appended.size(); ++index)
      appendResearchShadow(appended[index], firstOrdinal + index);
    return true;
  }

  template <typename Iterator>
  void insert(const_iterator position, Iterator first, Iterator last) {
    if (position != records_.end() || !tryAppend(first, last))
      std::abort(); // internal construction-invariant violation
  }

  [[nodiscard]] bool contains(ValueInstanceId value) const {
    return std::binary_search(identities_.begin(), identities_.end(), value);
  }

  // F7-5R1 only: a dense ValueInstanceId -> canonical registry ordinal
  // shadow. It is absent unless DUALJ_RS009_RESEARCH is enabled and is never
  // consulted by semantic mutation. max(size_t) denotes a consumed-but-not-
  // published ID hole; vector reallocation cannot invalidate an ordinal.
  [[nodiscard]] std::optional<std::size_t>
  researchShadowOrdinal(ValueInstanceId value) const {
    if (!tool::PerfDetail::rs009ResearchEnabled())
      return std::nullopt;
    const auto raw = value.value();
    if (raw >= researchOrdinalByValue_.size())
      return std::nullopt;
    const auto ordinal = researchOrdinalByValue_[raw];
    if (ordinal == noOrdinal || ordinal >= records_.size() ||
        records_[ordinal].value != value)
      return std::nullopt;
    return ordinal;
  }

  [[nodiscard]] std::span<const ValueRecord> records() const {
    return records_;
  }

  [[nodiscard]] operator std::span<const ValueRecord>() const {
    return records();
  }

  [[nodiscard]] bool empty() const { return records_.empty(); }
  [[nodiscard]] std::size_t size() const { return records_.size(); }
  [[nodiscard]] const_iterator begin() const { return records_.begin(); }
  [[nodiscard]] const_iterator end() const { return records_.end(); }

private:
  void appendResearchShadow(const ValueRecord& record, std::size_t ordinal) {
    if (!tool::PerfDetail::rs009ResearchEnabled())
      return;
    const auto start = std::chrono::steady_clock::now();
    const auto raw = record.value.value();
    if (raw > researchOrdinalByValue_.max_size() - 1)
      std::abort();
    if (researchOrdinalByValue_.size() <= raw)
      researchOrdinalByValue_.resize(static_cast<std::size_t>(raw + 1),
                                     noOrdinal);
    if (researchOrdinalByValue_[raw] != noOrdinal)
      std::abort();
    researchOrdinalByValue_[raw] = ordinal;
    ++researchShadowPopulated_;
    const auto elapsed =
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - start)
            .count();
    tool::PerfDetail::observeRs009ShadowInsertion(
        researchOrdinalByValue_.capacity(), researchShadowPopulated_, elapsed);
  }

  static constexpr std::size_t noOrdinal =
      std::numeric_limits<std::size_t>::max();
  std::vector<ValueRecord> records_;
  std::vector<ValueInstanceId> identities_;
  std::vector<std::size_t> researchOrdinalByValue_;
  std::size_t researchShadowPopulated_ = 0;
};

struct LocatedValueRecord {
  ValueRecord record;
  std::size_t ordinal;
};

// The current production lookup remains this exact canonical-order linear
// scan. For an IndexedValueRegistry only, R1 measures the loop and compares
// its result with the opt-in derived dense ordinal shadow. The returned value
// is always copied from the linear result; shadow data cannot affect success,
// failure, diagnostics, cleanup, provenance, or mutation.
[[nodiscard]] inline std::optional<LocatedValueRecord>
findValueRecordLinearForScalarOverwrite(
    const IndexedValueRegistry& valueRegistry, ValueInstanceId sought,
    tool::PerfDetail::Rs009LookupKind kind) {
  const bool observe = tool::PerfDetail::rs009LookupScopeActive();
  const auto start = observe ? std::chrono::steady_clock::now()
                             : std::chrono::steady_clock::time_point{};
  std::uint64_t examined = 0;
  std::optional<LocatedValueRecord> linear;
  const auto records = valueRegistry.records();
  for (std::size_t ordinal = 0; ordinal < records.size(); ++ordinal) {
    ++examined;
    if (records[ordinal].value == sought) {
      linear = LocatedValueRecord{records[ordinal], ordinal};
      break;
    }
  }
  if (observe) {
    const auto linearElapsed =
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - start)
            .count();
    const auto shadowStart = std::chrono::steady_clock::now();
    const auto shadow = valueRegistry.researchShadowOrdinal(sought);
    const auto shadowElapsed =
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - shadowStart)
            .count();
    tool::PerfDetail::observeRs009Lookup(
        kind, records.size(), examined, linearElapsed,
        linear.has_value()
            ? std::optional<std::size_t>{linear->ordinal}
            : std::nullopt,
        shadow, shadowElapsed);
  }
  return linear;
}

template <typename ValueRegistry>
[[nodiscard]] constexpr std::optional<ValueRecord>
findValueRecordForScalarOverwrite(
    const ValueRegistry& valueRegistry, ValueInstanceId sought,
    tool::PerfDetail::Rs009LookupKind kind) {
  if constexpr (std::is_same_v<std::remove_cvref_t<ValueRegistry>,
                               IndexedValueRegistry>) {
    const auto located =
        findValueRecordLinearForScalarOverwrite(valueRegistry, sought, kind);
    if (!located.has_value())
      return std::nullopt;
    return located->record;
  } else {
    // Generic/adversarial registries retain the original constexpr scan and
    // are not claimed as Frame-lifecycle shadow evidence.
    for (const auto& record : valueRegistry)
      if (record.value == sought)
        return record;
    return std::nullopt;
  }
}

// ValueInstanceId uniqueness over an arbitrary span. F7-3I1: same
// predicate as the reference pairwise scan -- a duplicate identity exists
// iff two equal identities are adjacent after sorting a scratch copy
// (totality of the StrongId ordering). No ordering, uniqueness, or
// well-formedness property of the input span is assumed; the accept /
// reject result is identical on every input, including adversarial ones.
[[nodiscard]] constexpr bool
isValueRegistryWellFormed(
    std::span<const ValueRecord> valueRegistry) {
  std::vector<ValueInstanceId> identities;
  identities.reserve(valueRegistry.size());
  for (const auto& record : valueRegistry)
    identities.push_back(record.value);
  std::sort(identities.begin(), identities.end());
  return std::adjacent_find(identities.begin(), identities.end()) ==
         identities.end();
}

[[nodiscard]] inline bool
isValueRegistryWellFormed(const IndexedValueRegistry&) {
  // The owner exposes no identity mutation and admits an identity only after
  // proving it absent from the immutable-to-callers side index.
  return true;
}

[[nodiscard]] constexpr bool
isFreshValueInstanceId(std::span<const ValueRecord> valueRegistry,
                       ValueInstanceId candidate) {
  for (const auto& record : valueRegistry) {
    if (record.value == candidate)
      return false;
  }

  return true;
}

[[nodiscard]] inline bool
isFreshValueInstanceId(const IndexedValueRegistry& valueRegistry,
                       ValueInstanceId candidate) {
  return !valueRegistry.contains(candidate);
}

struct CopyAssignmentResult {
  BindingFact source;
  BindingFact destination;
  ValueRecord createdValue;

  friend constexpr bool operator==(const CopyAssignmentResult&,
                                   const CopyAssignmentResult&) = default;
};

template <typename ValueRegistry>
[[nodiscard]] constexpr std::optional<CopyAssignmentResult>
copyAssignIntoUninitialized(const ValueRegistry& valueRegistry,
                            const BindingFact& source,
                            const BindingFact& destination,
                            ValueInstanceId freshValue) {
  if (!isValueRegistryWellFormed(valueRegistry))
    return std::nullopt;

  if (!isStraightLineBindingFactWellFormed(source) ||
      !isStraightLineBindingFactWellFormed(destination))
    return std::nullopt;

  if (source.init != InitState::Initialized ||
      destination.init != InitState::Uninitialized)
    return std::nullopt;

  if (source.binding == destination.binding)
    return std::nullopt;

  if (source.type != destination.type)
    return std::nullopt;

  const auto sourceSemantics =
      intrinsicTypeSemantics(source.type);
  if (!sourceSemantics.has_value() ||
      sourceSemantics->assignmentMode != AssignmentMode::Copy)
    return std::nullopt;

  const auto sourceValue = source.identity.exactValue();
  if (!sourceValue.has_value())
    return std::nullopt;

  const auto sourceRecord = findValueRecordForScalarOverwrite(
      valueRegistry, *sourceValue,
      tool::PerfDetail::Rs009LookupKind::sourceValue);
  if (!sourceRecord.has_value() || sourceRecord->type != source.type)
    return std::nullopt;

  if (!isFreshValueInstanceId(valueRegistry, freshValue))
    return std::nullopt;

  return CopyAssignmentResult{
      source,
      BindingFact{
          destination.binding,
          destination.type,
          InitState::Initialized,
          IdentityState::exact(freshValue),
      },
      ValueRecord{
          freshValue,
          destination.type,
          std::nullopt,
      },
  };
}

struct MoveBindingResult {
  BindingFact source;
  BindingFact destination;
  ValueInstanceId movedValue;
  UninitializedDiagnosticFact sourceDiagnostic;

  friend constexpr bool operator==(const MoveBindingResult&,
                                   const MoveBindingResult&) = default;
};

template <typename ValueRegistry>
[[nodiscard]] constexpr std::optional<MoveBindingResult>
moveBindingIdentityIntoUninitialized(
    const ValueRegistry& valueRegistry,
    const BindingFact& source,
    const BindingFact& destination) {
  if (!isValueRegistryWellFormed(valueRegistry))
    return std::nullopt;

  if (!isStraightLineBindingFactWellFormed(source) ||
      !isStraightLineBindingFactWellFormed(destination))
    return std::nullopt;

  if (source.init != InitState::Initialized ||
      destination.init != InitState::Uninitialized)
    return std::nullopt;

  if (source.binding == destination.binding)
    return std::nullopt;

  if (source.type != destination.type)
    return std::nullopt;

  const auto sourceSemantics =
      intrinsicTypeSemantics(source.type);
  if (!sourceSemantics.has_value() ||
      sourceSemantics->assignmentMode != AssignmentMode::Move)
    return std::nullopt;

  const auto sourceValue = source.identity.exactValue();
  if (!sourceValue.has_value())
    return std::nullopt;

  const auto sourceRecord = findValueRecordForScalarOverwrite(
      valueRegistry, *sourceValue,
      tool::PerfDetail::Rs009LookupKind::sourceValue);
  if (!sourceRecord.has_value() || sourceRecord->type != source.type)
    return std::nullopt;

  return MoveBindingResult{
      BindingFact{
          source.binding,
          source.type,
          InitState::Uninitialized,
          IdentityState::none(),
      },
      BindingFact{
          destination.binding,
          destination.type,
          InitState::Initialized,
          IdentityState::exact(*sourceValue),
      },
      *sourceValue,
      UninitializedDiagnosticFact{
          source.binding,
          UninitializedCause::MovedFrom,
      },
  };
}

using OwnerCarrier = std::variant<BindingId, StagingId>;

struct CleanupObligation {
  ValueInstanceId value;
  CleanupScopeId scope;
  OwnerCarrier carrier;
  bool active;

  friend constexpr bool operator==(const CleanupObligation&,
                                   const CleanupObligation&) = default;
};

[[nodiscard]] constexpr bool
isCleanupRegistryWellFormed(
    std::span<const CleanupObligation> cleanupRegistry) {
  for (std::size_t i = 0; i < cleanupRegistry.size(); ++i) {
    for (std::size_t j = i + 1; j < cleanupRegistry.size(); ++j) {
      if (cleanupRegistry[i].value == cleanupRegistry[j].value)
        return false;
    }
  }

  return true;
}

[[nodiscard]] constexpr std::optional<CleanupObligation>
transferActiveCleanupCarrierForMove(
    std::span<const CleanupObligation> cleanupRegistry,
    ValueInstanceId movedValue,
    BindingId sourceBinding,
    BindingId destinationBinding) {
  if (!isCleanupRegistryWellFormed(cleanupRegistry))
    return std::nullopt;

  if (sourceBinding == destinationBinding)
    return std::nullopt;

  for (const auto& obligation : cleanupRegistry) {
    if (obligation.value != movedValue)
      continue;

    if (!obligation.active)
      return std::nullopt;

    if (!std::holds_alternative<BindingId>(obligation.carrier))
      return std::nullopt;

    if (std::get<BindingId>(obligation.carrier) != sourceBinding)
      return std::nullopt;

    return CleanupObligation{
        obligation.value,
        obligation.scope,
        destinationBinding,
        true,
    };
  }

  return std::nullopt;
}

[[nodiscard]] constexpr std::optional<BindingFact>
retireDestinationBindingForOverwrite(
    const BindingFact& destination) {
  if (!isStraightLineBindingFactWellFormed(destination))
    return std::nullopt;

  if (destination.init != InitState::Initialized)
    return std::nullopt;

  if (!destination.identity.exactValue().has_value())
    return std::nullopt;

  return BindingFact{
      destination.binding,
      destination.type,
      InitState::Uninitialized,
      IdentityState::none(),
  };
}

[[nodiscard]] constexpr std::optional<CleanupObligation>
retireActiveCleanupForOverwrite(
    std::span<const CleanupObligation> cleanupRegistry,
    ValueInstanceId overwrittenValue,
    BindingId destinationBinding) {
  if (!isCleanupRegistryWellFormed(cleanupRegistry))
    return std::nullopt;

  for (const auto& obligation : cleanupRegistry) {
    if (obligation.value != overwrittenValue)
      continue;

    if (!obligation.active)
      return std::nullopt;

    if (!std::holds_alternative<BindingId>(obligation.carrier))
      return std::nullopt;

    if (std::get<BindingId>(obligation.carrier) != destinationBinding)
      return std::nullopt;

    return CleanupObligation{
        obligation.value,
        obligation.scope,
        obligation.carrier,
        false,
    };
  }

  return std::nullopt;
}

struct OldDestinationRetirementResult {
  BindingFact destination;
  ValueInstanceId overwrittenValue;
  std::optional<CleanupObligation> cleanup;

  friend constexpr bool operator==(
      const OldDestinationRetirementResult&,
      const OldDestinationRetirementResult&) = default;
};

template <typename ValueRegistry>
[[nodiscard]] constexpr std::optional<OldDestinationRetirementResult>
retireOldDestinationForOverwrite(
    const ValueRegistry& valueRegistry,
    std::span<const CleanupObligation> cleanupRegistry,
    const BindingFact& destination) {
  if (!isValueRegistryWellFormed(valueRegistry) ||
      !isCleanupRegistryWellFormed(cleanupRegistry))
    return std::nullopt;

  if (!isStraightLineBindingFactWellFormed(destination) ||
      destination.init != InitState::Initialized)
    return std::nullopt;

  const auto overwrittenValue =
      destination.identity.exactValue();
  if (!overwrittenValue.has_value())
    return std::nullopt;

  const auto valueRecord = findValueRecordForScalarOverwrite(
      valueRegistry, *overwrittenValue,
      tool::PerfDetail::Rs009LookupKind::retireDestination);
  if (!valueRecord.has_value() || valueRecord->type != destination.type)
    return std::nullopt;

  const auto retiredDestination =
      retireDestinationBindingForOverwrite(destination);
  if (!retiredDestination.has_value())
    return std::nullopt;

  const auto destinationSemantics =
      intrinsicTypeSemantics(destination.type);
  if (!destinationSemantics.has_value())
    return std::nullopt;

  if (destinationSemantics->requiresCleanup) {
    const auto retiredCleanup =
        retireActiveCleanupForOverwrite(
            cleanupRegistry,
            *overwrittenValue,
            destination.binding);

    if (!retiredCleanup.has_value())
      return std::nullopt;

    return OldDestinationRetirementResult{
        *retiredDestination,
        *overwrittenValue,
        *retiredCleanup,
    };
  }

  for (const auto& obligation : cleanupRegistry) {
    if (obligation.value == *overwrittenValue)
      return std::nullopt;
  }

  return OldDestinationRetirementResult{
      *retiredDestination,
      *overwrittenValue,
      std::nullopt,
  };
}

struct CopyOverwriteResult {
  BindingFact source;
  BindingFact destination;
  ValueInstanceId overwrittenValue;
  ValueRecord createdValue;

  friend constexpr bool operator==(const CopyOverwriteResult&,
                                   const CopyOverwriteResult&) = default;
};

template <typename ValueRegistry>
[[nodiscard]] constexpr std::optional<CopyOverwriteResult>
copyAssignOverwritingInitializedDestination(
    const ValueRegistry& valueRegistry,
    std::span<const CleanupObligation> cleanupRegistry,
    const BindingFact& source,
    const BindingFact& destination,
    ValueInstanceId freshValue) {
  if (source.type != destination.type)
    return std::nullopt;

  const auto copySemantics =
      intrinsicTypeSemantics(source.type);
  if (!copySemantics.has_value() ||
      copySemantics->assignmentMode != AssignmentMode::Copy)
    return std::nullopt;

  const auto retirement =
      retireOldDestinationForOverwrite(
          valueRegistry,
          cleanupRegistry,
          destination);

  if (!retirement.has_value())
    return std::nullopt;

  if (retirement->cleanup.has_value())
    return std::nullopt;

  const auto copy =
      copyAssignIntoUninitialized(
          valueRegistry,
          source,
          retirement->destination,
          freshValue);

  if (!copy.has_value())
    return std::nullopt;

  return CopyOverwriteResult{
      copy->source,
      copy->destination,
      retirement->overwrittenValue,
      copy->createdValue,
  };
}

struct MoveAssignmentResult {
  BindingFact source;
  BindingFact destination;
  ValueInstanceId movedValue;
  CleanupObligation cleanup;
  UninitializedDiagnosticFact sourceDiagnostic;

  friend constexpr bool operator==(const MoveAssignmentResult&,
                                   const MoveAssignmentResult&) = default;
};

template <typename ValueRegistry>
[[nodiscard]] constexpr std::optional<MoveAssignmentResult>
moveAssignIntoUninitialized(
    const ValueRegistry& valueRegistry,
    std::span<const CleanupObligation> cleanupRegistry,
    const BindingFact& source,
    const BindingFact& destination) {
  const auto bindingMove =
      moveBindingIdentityIntoUninitialized(
          valueRegistry,
          source,
          destination);

  if (!bindingMove.has_value())
    return std::nullopt;

  const auto cleanupTransfer =
      transferActiveCleanupCarrierForMove(
          cleanupRegistry,
          bindingMove->movedValue,
          source.binding,
          destination.binding);

  if (!cleanupTransfer.has_value())
    return std::nullopt;

  return MoveAssignmentResult{
      bindingMove->source,
      bindingMove->destination,
      bindingMove->movedValue,
      *cleanupTransfer,
      bindingMove->sourceDiagnostic,
  };
}

struct MoveOverwriteResult {
  BindingFact source;
  BindingFact destination;
  ValueInstanceId movedValue;
  ValueInstanceId overwrittenValue;
  CleanupObligation retiredCleanup;
  CleanupObligation movedCleanup;
  UninitializedDiagnosticFact sourceDiagnostic;

  friend constexpr bool operator==(const MoveOverwriteResult&,
                                   const MoveOverwriteResult&) = default;
};

template <typename ValueRegistry>
[[nodiscard]] constexpr std::optional<MoveOverwriteResult>
moveAssignOverwritingInitializedDestination(
    const ValueRegistry& valueRegistry,
    std::span<const CleanupObligation> cleanupRegistry,
    const BindingFact& source,
    const BindingFact& destination) {
  if (source.type != destination.type)
    return std::nullopt;

  const auto moveSemantics =
      intrinsicTypeSemantics(source.type);
  if (!moveSemantics.has_value() ||
      moveSemantics->assignmentMode != AssignmentMode::Move)
    return std::nullopt;

  const auto retirement =
      retireOldDestinationForOverwrite(
          valueRegistry,
          cleanupRegistry,
          destination);

  if (!retirement.has_value())
    return std::nullopt;

  if (!retirement->cleanup.has_value())
    return std::nullopt;

  const auto move =
      moveAssignIntoUninitialized(
          valueRegistry,
          cleanupRegistry,
          source,
          retirement->destination);

  if (!move.has_value())
    return std::nullopt;

  return MoveOverwriteResult{
      move->source,
      move->destination,
      move->movedValue,
      retirement->overwrittenValue,
      *retirement->cleanup,
      move->cleanup,
      move->sourceDiagnostic,
  };
}

struct SelfAssignmentStageResult {
  BindingFact binding;
  ValueInstanceId stagedValue;
  CleanupObligation cleanup;

  friend constexpr bool operator==(const SelfAssignmentStageResult&,
                                   const SelfAssignmentStageResult&) = default;
};

template <typename ValueRegistry>
[[nodiscard]] constexpr std::optional<SelfAssignmentStageResult>
stageVectorSelfAssignment(
    const ValueRegistry& valueRegistry,
    std::span<const CleanupObligation> cleanupRegistry,
    const BindingFact& binding,
    StagingId staging) {
  if (!isValueRegistryWellFormed(valueRegistry) ||
      !isCleanupRegistryWellFormed(cleanupRegistry))
    return std::nullopt;

  if (!isStraightLineBindingFactWellFormed(binding) ||
      binding.init != InitState::Initialized)
    return std::nullopt;

  const auto stagingSemantics =
      intrinsicTypeSemantics(binding.type);
  if (!stagingSemantics.has_value() ||
      stagingSemantics->assignmentMode != AssignmentMode::Move ||
      !stagingSemantics->requiresCleanup)
    return std::nullopt;

  const auto value = binding.identity.exactValue();
  if (!value.has_value())
    return std::nullopt;

  const auto matchingValueRecord = findValueRecordForScalarOverwrite(
      valueRegistry, *value,
      tool::PerfDetail::Rs009LookupKind::selfStage);
  if (!matchingValueRecord.has_value() ||
      matchingValueRecord->type != binding.type)
    return std::nullopt;

  for (const auto& obligation : cleanupRegistry) {
    if (obligation.value != *value)
      continue;

    if (!obligation.active)
      return std::nullopt;

    if (!std::holds_alternative<BindingId>(obligation.carrier))
      return std::nullopt;

    if (std::get<BindingId>(obligation.carrier) != binding.binding)
      return std::nullopt;

    return SelfAssignmentStageResult{
        BindingFact{
            binding.binding,
            binding.type,
            InitState::Uninitialized,
            IdentityState::none(),
        },
        *value,
        CleanupObligation{
            obligation.value,
            obligation.scope,
            staging,
            true,
        },
    };
  }

  return std::nullopt;
}

struct SelfAssignmentReinstallResult {
  BindingFact binding;
  ValueInstanceId reinstalledValue;
  CleanupObligation cleanup;

  friend constexpr bool operator==(const SelfAssignmentReinstallResult&,
                                   const SelfAssignmentReinstallResult&) = default;
};

template <typename ValueRegistry>
[[nodiscard]] constexpr std::optional<SelfAssignmentReinstallResult>
reinstallVectorSelfAssignmentFromStaging(
    const ValueRegistry& valueRegistry,
    std::span<const CleanupObligation> cleanupRegistry,
    const BindingFact& binding,
    ValueInstanceId stagedValue,
    StagingId staging) {
  if (!isValueRegistryWellFormed(valueRegistry) ||
      !isCleanupRegistryWellFormed(cleanupRegistry))
    return std::nullopt;

  if (!isStraightLineBindingFactWellFormed(binding) ||
      binding.init != InitState::Uninitialized ||
      binding.identity != IdentityState::none())
    return std::nullopt;

  const auto reinstallSemantics =
      intrinsicTypeSemantics(binding.type);
  if (!reinstallSemantics.has_value() ||
      reinstallSemantics->assignmentMode != AssignmentMode::Move ||
      !reinstallSemantics->requiresCleanup)
    return std::nullopt;

  const auto matchingValueRecord = findValueRecordForScalarOverwrite(
      valueRegistry, stagedValue,
      tool::PerfDetail::Rs009LookupKind::selfReinstall);
  if (!matchingValueRecord.has_value() ||
      matchingValueRecord->type != binding.type)
    return std::nullopt;

  for (const auto& obligation : cleanupRegistry) {
    if (obligation.value != stagedValue)
      continue;

    if (!obligation.active)
      return std::nullopt;

    if (!std::holds_alternative<StagingId>(obligation.carrier))
      return std::nullopt;

    if (std::get<StagingId>(obligation.carrier) != staging)
      return std::nullopt;

    return SelfAssignmentReinstallResult{
        BindingFact{
            binding.binding,
            binding.type,
            InitState::Initialized,
            IdentityState::exact(stagedValue),
        },
        stagedValue,
        CleanupObligation{
            obligation.value,
            obligation.scope,
            binding.binding,
            true,
        },
    };
  }

  return std::nullopt;
}

struct VectorSelfAssignmentResult {
  BindingFact binding;
  ValueInstanceId value;
  CleanupObligation cleanup;

  friend constexpr bool operator==(const VectorSelfAssignmentResult&,
                                   const VectorSelfAssignmentResult&) = default;
};

template <typename ValueRegistry>
[[nodiscard]] constexpr std::optional<VectorSelfAssignmentResult>
selfAssignVectorWithStaging(
    const ValueRegistry& valueRegistry,
    std::span<const CleanupObligation> cleanupRegistry,
    const BindingFact& binding,
    StagingId staging) {
  const auto staged =
      stageVectorSelfAssignment(
          valueRegistry,
          cleanupRegistry,
          binding,
          staging);

  if (!staged.has_value())
    return std::nullopt;

  const std::array<CleanupObligation, 1> stagedCleanupRegistry{{
      staged->cleanup,
  }};

  const auto reinstalled =
      reinstallVectorSelfAssignmentFromStaging(
          valueRegistry,
          std::span<const CleanupObligation>{stagedCleanupRegistry},
          staged->binding,
          staged->stagedValue,
          staging);

  if (!reinstalled.has_value())
    return std::nullopt;

  return VectorSelfAssignmentResult{
      reinstalled->binding,
      reinstalled->reinstalledValue,
      reinstalled->cleanup,
  };
}

struct FreshInitializationResult {
  BindingFact binding;
  ValueRecord createdValue;
  std::optional<CleanupObligation> cleanup;
  std::optional<UninitializedDiagnosticFact> diagnostic;

  friend constexpr bool operator==(const FreshInitializationResult&,
                                   const FreshInitializationResult&) = default;
};

template <typename ValueRegistry>
[[nodiscard]] constexpr std::optional<FreshInitializationResult>
initializeFreshValueIntoUninitializedBinding(
    const ValueRegistry& valueRegistry,
    std::span<const CleanupObligation> cleanupRegistry,
    const BindingFact& binding,
    ValueInstanceId freshValue,
    CleanupScopeId cleanupScope) {
  if (!isValueRegistryWellFormed(valueRegistry) ||
      !isCleanupRegistryWellFormed(cleanupRegistry))
    return std::nullopt;

  if (!isStraightLineBindingFactWellFormed(binding) ||
      binding.init != InitState::Uninitialized ||
      binding.identity != IdentityState::none())
    return std::nullopt;

  if (!isFreshValueInstanceId(valueRegistry, freshValue))
    return std::nullopt;

  for (const auto& obligation : cleanupRegistry) {
    if (obligation.value == freshValue)
      return std::nullopt;
  }

  const ValueRecord createdValue{
      freshValue,
      binding.type,
      std::nullopt,
  };

  const BindingFact initializedBinding{
      binding.binding,
      binding.type,
      InitState::Initialized,
      IdentityState::exact(freshValue),
  };

  const auto initializedBindingSemantics =
      intrinsicTypeSemantics(binding.type);
  if (!initializedBindingSemantics.has_value())
    return std::nullopt;

  if (initializedBindingSemantics->requiresCleanup) {
    return FreshInitializationResult{
        initializedBinding,
        createdValue,
        CleanupObligation{
            freshValue,
            cleanupScope,
            binding.binding,
            true,
        },
        std::nullopt,
    };
  }

  return FreshInitializationResult{
      initializedBinding,
      createdValue,
      std::nullopt,
      std::nullopt,
  };
}

enum class BindingUseStatus : std::uint8_t {
  Valid,
  UseOfUninitialized,
  UseAfterMove,
};

[[nodiscard]] constexpr std::optional<BindingUseStatus>
classifyBindingUse(
    const BindingFact& binding,
    std::optional<UninitializedDiagnosticFact> diagnostic) {
  if (!isStraightLineBindingFactWellFormed(binding))
    return std::nullopt;

  if (binding.init == InitState::Initialized) {
    if (diagnostic.has_value())
      return std::nullopt;

    return BindingUseStatus::Valid;
  }

  if (!diagnostic.has_value())
    return std::nullopt;

  if (diagnostic->binding != binding.binding)
    return std::nullopt;

  switch (diagnostic->cause) {
  case UninitializedCause::NeverInitialized:
    return BindingUseStatus::UseOfUninitialized;

  case UninitializedCause::MovedFrom:
    return BindingUseStatus::UseAfterMove;
  }

  std::abort();
}

struct CopySelfAssignmentResult {
  BindingFact binding;
  ValueInstanceId overwrittenValue;
  ValueRecord createdValue;

  friend constexpr bool operator==(const CopySelfAssignmentResult&,
                                   const CopySelfAssignmentResult&) = default;
};

template <typename ValueRegistry>
[[nodiscard]] constexpr std::optional<CopySelfAssignmentResult>
selfAssignCopyWithFreshValue(
    const ValueRegistry& valueRegistry,
    std::span<const CleanupObligation> cleanupRegistry,
    const BindingFact& binding,
    ValueInstanceId freshValue) {
  if (!isStraightLineBindingFactWellFormed(binding) ||
      binding.init != InitState::Initialized)
    return std::nullopt;

  const auto selfAssignSemantics =
      intrinsicTypeSemantics(binding.type);
  if (!selfAssignSemantics.has_value() ||
      selfAssignSemantics->assignmentMode != AssignmentMode::Copy ||
      selfAssignSemantics->requiresCleanup)
    return std::nullopt;

  const auto retirement =
      retireOldDestinationForOverwrite(
          valueRegistry,
          cleanupRegistry,
          binding);

  if (!retirement.has_value() ||
      retirement->cleanup.has_value())
    return std::nullopt;

  if (!isFreshValueInstanceId(valueRegistry, freshValue))
    return std::nullopt;

  return CopySelfAssignmentResult{
      BindingFact{
          binding.binding,
          binding.type,
          InitState::Initialized,
          IdentityState::exact(freshValue),
      },
      retirement->overwrittenValue,
      ValueRecord{
          freshValue,
          binding.type,
          std::nullopt,
      },
  };
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_SEMANTICSTATE_H
