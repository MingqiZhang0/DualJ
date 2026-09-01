#include "DualJ/Runtime/ReferenceRuntimeValue.h"

#include <utility>

namespace dualj::runtime {

RuntimeValueInstanceId
RuntimeValueStore::mintScalar(semantics::SemanticType type,
                              RuntimeScalarPayload payload) {
  const RuntimeValueInstanceId id{nextId_++};
  values_.emplace(id.value(),
                  StoredValue{type, payload});
  if (researchObserver_ != nullptr)
    researchObserver_->valueMinted(id, RuntimeStoredValueKind::Scalar, {});
  return id;
}

RuntimeValueInstanceId
RuntimeValueStore::mintAggregate(
    semantics::SemanticType type,
    std::vector<RuntimeValueInstanceId> children) {
  const RuntimeValueInstanceId id{nextId_++};
  values_.emplace(
      id.value(),
      StoredValue{type, std::make_shared<const RuntimeAggregateValue>(
                            RuntimeAggregateValue{type, std::move(children)})});
  if (researchObserver_ != nullptr) {
    const auto *published = aggregate(id);
    researchObserver_->valueMinted(id, RuntimeStoredValueKind::Aggregate,
                                   published->children);
  }
  return id;
}

bool RuntimeValueStore::contains(RuntimeValueInstanceId value) const {
  return values_.contains(value.value());
}

const RuntimeScalarPayload *
RuntimeValueStore::scalar(RuntimeValueInstanceId value) const {
  const auto found = values_.find(value.value());
  if (found == values_.end())
    return nullptr;
  return std::get_if<RuntimeScalarPayload>(&found->second.payload);
}

const RuntimeAggregateValue *
RuntimeValueStore::aggregate(RuntimeValueInstanceId value) const {
  const auto found = values_.find(value.value());
  if (found == values_.end())
    return nullptr;
  const auto *stored =
      std::get_if<std::shared_ptr<const RuntimeAggregateValue>>(
          &found->second.payload);
  return stored == nullptr ? nullptr : stored->get();
}

RuntimeValueInstanceId
RuntimeValueStore::mintString(semantics::SemanticType type, std::string bytes) {
  const RuntimeValueInstanceId id{nextId_++};
  values_.emplace(
      id.value(),
      StoredValue{type, std::make_shared<const RuntimeStringPayload>(
                            RuntimeStringPayload{std::move(bytes)})});
  if (researchObserver_ != nullptr)
    researchObserver_->valueMinted(id, RuntimeStoredValueKind::String, {});
  return id;
}

const RuntimeStringPayload *
RuntimeValueStore::string(RuntimeValueInstanceId value) const {
  const auto found = values_.find(value.value());
  if (found == values_.end())
    return nullptr;
  const auto *stored =
      std::get_if<std::shared_ptr<const RuntimeStringPayload>>(
          &found->second.payload);
  return stored == nullptr ? nullptr : stored->get();
}

RuntimeValueInstanceId
RuntimeValueStore::mintTypeInfo(semantics::ObservedType observed) {
  const RuntimeValueInstanceId id{nextId_++};
  values_.emplace(
      id.value(),
      StoredValue{semantics::SemanticType::builtin(
                      semantics::BuiltinTypeKind::TypeInfo),
                  RuntimeTypeInfoPayload{observed}});
  if (researchObserver_ != nullptr)
    researchObserver_->valueMinted(id, RuntimeStoredValueKind::TypeInfo, {});
  return id;
}

const RuntimeTypeInfoPayload *
RuntimeValueStore::typeInfo(RuntimeValueInstanceId value) const {
  const auto found = values_.find(value.value());
  if (found == values_.end())
    return nullptr;
  return std::get_if<RuntimeTypeInfoPayload>(&found->second.payload);
}

std::optional<RuntimeValueInstanceId> RuntimeValueStore::mintExactReal(
    semantics::SemanticType type,
    std::shared_ptr<const RuntimeExactRealPayload> payload) {
  // Construction Authority gate (N1.3): the claimed semantic class must
  // be one of the exact-real classification classes, the payload must
  // exist, and the payload's recorded classification must match the
  // claim exactly. Anything else fails closed — the store never repairs
  // an inconsistent state and never fabricates a semantic class.
  const auto builtin = type.asBuiltin();
  if (!builtin.has_value() || payload == nullptr)
    return std::nullopt;
  if (*builtin != semantics::BuiltinTypeKind::Rational &&
      *builtin != semantics::BuiltinTypeKind::Irrational)
    return std::nullopt;
  const auto classification = payload->classification();
  if (*builtin == semantics::BuiltinTypeKind::Rational &&
      classification != ExactRealClassification::Rational)
    return std::nullopt;
  if (*builtin == semantics::BuiltinTypeKind::Irrational &&
      classification != ExactRealClassification::Irrational)
    return std::nullopt;
  const RuntimeValueInstanceId id{nextId_++};
  values_.emplace(id.value(), StoredValue{type, std::move(payload)});
  if (researchObserver_ != nullptr)
    researchObserver_->valueMinted(id, RuntimeStoredValueKind::ExactReal, {});
  return id;
}

const RuntimeExactRealPayload *
RuntimeValueStore::exactReal(RuntimeValueInstanceId value) const {
  const auto found = values_.find(value.value());
  if (found == values_.end())
    return nullptr;
  const auto *stored =
      std::get_if<std::shared_ptr<const RuntimeExactRealPayload>>(
          &found->second.payload);
  return stored == nullptr ? nullptr : stored->get();
}

bool RuntimeValueStore::releaseExactRealPayload(RuntimeValueInstanceId value) {
  const auto found = values_.find(value.value());
  if (found == values_.end())
    return false;
  if (!std::holds_alternative<std::shared_ptr<const RuntimeExactRealPayload>>(
          found->second.payload))
    return false; // unknown, already released, or not an exact real
  // Drop only the payload REFERENCE; the identity tombstone (id + type
  // + released state) survives. A shared payload stays alive through
  // the remaining references.
  found->second.payload = std::monostate{};
  return true;
}

bool RuntimeValueStore::releaseDynamicPayload(RuntimeValueInstanceId value) {
  const auto found = values_.find(value.value());
  if (found == values_.end())
    return false;
  if (std::holds_alternative<std::monostate>(found->second.payload))
    return false; // double release fails closed
  // Drop the dynamic payload; the identity tombstone (id + type +
  // released state) survives for historical identity and audit.
  found->second.payload = std::monostate{};
  return true;
}

std::size_t RuntimeValueStore::liveStringPayloadCount() const {
  std::size_t count = 0;
  for (const auto &entry : values_)
    if (const auto *stored =
            std::get_if<std::shared_ptr<const RuntimeStringPayload>>(
                &entry.second.payload);
        stored != nullptr && *stored != nullptr)
      ++count;
  return count;
}

bool RuntimeValueStore::payloadReleased(RuntimeValueInstanceId value) const {
  const auto found = values_.find(value.value());
  if (found == values_.end())
    return false;
  return std::holds_alternative<std::monostate>(found->second.payload);
}

RuntimeValueStorePopulation RuntimeValueStore::populationSnapshot() const {
  RuntimeValueStorePopulation result;
  result.totalMintedIdentities = nextId_ - 1;
  result.retainedStoreEntries = values_.size();
  for (const auto &[id, stored] : values_) {
    (void)id;
    if (std::holds_alternative<std::monostate>(stored.payload)) {
      ++result.releasedTombstones;
    } else if (std::holds_alternative<RuntimeScalarPayload>(stored.payload)) {
      ++result.retainedScalarEntries;
    } else if (const auto *aggregate =
                   std::get_if<std::shared_ptr<const RuntimeAggregateValue>>(
                       &stored.payload)) {
      ++result.retainedAggregateEntries;
      if (*aggregate != nullptr)
        result.aggregateChildEdges += (*aggregate)->children.size();
    } else if (std::holds_alternative<
                   std::shared_ptr<const RuntimeStringPayload>>(
                   stored.payload)) {
      ++result.retainedStringEntries;
    } else if (std::holds_alternative<RuntimeTypeInfoPayload>(
                   stored.payload)) {
      ++result.retainedTypeInfoEntries;
    } else if (std::holds_alternative<
                   std::shared_ptr<const RuntimeExactRealPayload>>(
                   stored.payload)) {
      ++result.retainedExactRealEntries;
    }
  }
  return result;
}

const semantics::SemanticType *
RuntimeValueStore::typeOf(RuntimeValueInstanceId value) const {
  const auto found = values_.find(value.value());
  if (found == values_.end())
    return nullptr;
  return &found->second.type;
}

std::optional<RuntimeValueInstanceId>
RuntimeValueStore::copyValue(RuntimeValueInstanceId source) {
  if (!contains(source))
    return std::nullopt;
  return copyValueRecursive(source);
}

std::optional<RuntimeValueInstanceId>
RuntimeValueStore::copyValueRecursive(RuntimeValueInstanceId source) {
  const auto found = values_.find(source.value());
  if (found == values_.end())
    return std::nullopt;
  const auto &stored = found->second;
  if (const auto *scalarPayload =
          std::get_if<RuntimeScalarPayload>(&stored.payload)) {
    return mintScalar(stored.type, *scalarPayload);
  }
  if (const auto *typeInfoPayload =
          std::get_if<RuntimeTypeInfoPayload>(&stored.payload)) {
    return mintTypeInfo(typeInfoPayload->observed);
  }
  // String v0 is a MOVE value: the frozen Copy law has no String copy,
  // and a Copy of a String source fails closed instead of fabricating
  // fresh bytes (prepared semantics never take this path).
  const auto *stringPayload =
      std::get_if<std::shared_ptr<const RuntimeStringPayload>>(
          &stored.payload);
  if (stringPayload != nullptr && *stringPayload != nullptr)
    return std::nullopt;
  // Exact real (N1.3): fresh ValueInstance identity sharing the same
  // immutable payload object (see the copyValue contract comment).
  const auto *exactPayload =
      std::get_if<std::shared_ptr<const RuntimeExactRealPayload>>(
          &stored.payload);
  if (exactPayload != nullptr && *exactPayload != nullptr) {
    const RuntimeValueInstanceId id{nextId_++};
    values_.emplace(id.value(), StoredValue{stored.type, *exactPayload});
    if (researchObserver_ != nullptr)
      researchObserver_->valueMinted(id, RuntimeStoredValueKind::ExactReal,
                                     {});
    return id;
  }
  const auto *aggregatePayload =
      std::get_if<std::shared_ptr<const RuntimeAggregateValue>>(
          &stored.payload);
  if (aggregatePayload == nullptr || *aggregatePayload == nullptr)
    return std::nullopt;
  // Recursively fresh children: a Copy NEVER aliases source identity.
  std::vector<RuntimeValueInstanceId> freshChildren;
  freshChildren.reserve((*aggregatePayload)->children.size());
  for (const auto child : (*aggregatePayload)->children) {
    const auto freshChild = copyValueRecursive(child);
    if (!freshChild.has_value())
      return std::nullopt;
    freshChildren.push_back(*freshChild);
  }
  return mintAggregate(stored.type, std::move(freshChildren));
}

} // namespace dualj::runtime
