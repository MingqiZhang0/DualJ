#include "DualJ/Runtime/ReferenceRuntimeValue.h"

#include <utility>

namespace dualj::runtime {

RuntimeValueInstanceId
RuntimeValueStore::mintScalar(semantics::SemanticType type,
                              RuntimeScalarPayload payload) {
  const RuntimeValueInstanceId id{nextId_++};
  values_.emplace(id.value(),
                  StoredValue{type, payload});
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
  // String v0 is a MOVE value: the frozen Copy law has no String copy,
  // and a Copy of a String source fails closed instead of fabricating
  // fresh bytes (prepared semantics never take this path).
  const auto *stringPayload =
      std::get_if<std::shared_ptr<const RuntimeStringPayload>>(
          &stored.payload);
  if (stringPayload != nullptr && *stringPayload != nullptr)
    return std::nullopt;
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
