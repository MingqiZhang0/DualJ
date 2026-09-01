#include "DualJ/Runtime/ReferenceRuntimeValue.h"

#include <algorithm>
#include <set>
#include <utility>

namespace dualj::runtime {

void RuntimeValueStore::noteMinted() {
  highWaterEntries_ = std::max(highWaterEntries_, values_.size());
}

RuntimeValueInstanceId
RuntimeValueStore::mintScalar(semantics::SemanticType type,
                              RuntimeScalarPayload payload) {
  const RuntimeValueInstanceId id{nextId_++};
  values_.emplace(id.value(),
                  StoredValue{type, RuntimeValueOwnershipKind::Unpublished,
                              payload});
  noteMinted();
  if (researchObserver_ != nullptr)
    researchObserver_->valueMinted(id, RuntimeStoredValueKind::Scalar, {});
  return id;
}

std::optional<RuntimeValueInstanceId>
RuntimeValueStore::mintAggregate(
    semantics::SemanticType type,
    std::vector<RuntimeValueInstanceId> children) {
  const RuntimeValueInstanceId id{nextId_};
  // RM-R2 exclusive-tree enforcement, validated BEFORE any mutation and
  // failing closed: every child must exist, must not be the parent, must
  // occur exactly once, must have no existing aggregate parent, and must
  // be currently transferable (unpublished transaction state or an
  // evaluation-owned temporary). A freshly minted parent id plus these
  // facts structurally excludes cycles.
  std::set<std::uint64_t> uniqueChildren;
  for (const auto child : children) {
    if (child.value() == id.value() || !uniqueChildren.insert(child.value()).second)
      return std::nullopt;
    const auto found = values_.find(child.value());
    if (found == values_.end())
      return std::nullopt;
    const auto ownership = found->second.ownership;
    if (ownership != RuntimeValueOwnershipKind::Unpublished &&
        ownership != RuntimeValueOwnershipKind::Evaluator)
      return std::nullopt;
  }
  static_cast<void>(nextId_++);
  values_.emplace(
      id.value(),
      StoredValue{type, RuntimeValueOwnershipKind::Unpublished,
                  std::make_shared<const RuntimeAggregateValue>(
                      RuntimeAggregateValue{type, std::move(children)})});
  noteMinted();
  for (const auto child :
       std::get<std::shared_ptr<const RuntimeAggregateValue>>(
           values_.at(id.value()).payload)
           ->children)
    values_.at(child.value()).ownership =
        RuntimeValueOwnershipKind::AggregateChild;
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
      StoredValue{type, RuntimeValueOwnershipKind::Unpublished,
                  std::make_shared<const RuntimeStringPayload>(
                      RuntimeStringPayload{std::move(bytes)})});
  noteMinted();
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
                  RuntimeValueOwnershipKind::Unpublished,
                  RuntimeTypeInfoPayload{observed}});
  noteMinted();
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
  values_.emplace(id.value(),
                  StoredValue{type, RuntimeValueOwnershipKind::Unpublished,
                              std::move(payload)});
  noteMinted();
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

bool RuntimeValueStore::transitionOwnership(RuntimeValueInstanceId value,
                                            RuntimeValueOwnershipKind from,
                                            RuntimeValueOwnershipKind to) {
  const auto found = values_.find(value.value());
  if (found == values_.end() || found->second.ownership != from)
    return false;
  // Publication consumes Unpublished transaction state; a carrier
  // transfer moves between carrier roots. Re-rooting through any other
  // shape (e.g. INTO AggregateChild outside mintAggregate adoption, or
  // back into Unpublished) is not a valid production transition.
  const auto isCarrier = [](RuntimeValueOwnershipKind kind) {
    return kind == RuntimeValueOwnershipKind::Evaluator ||
           kind == RuntimeValueOwnershipKind::Slot ||
           kind == RuntimeValueOwnershipKind::Staging;
  };
  if (!isCarrier(to))
    return false;
  if (from != RuntimeValueOwnershipKind::Unpublished && !isCarrier(from))
    return false;
  found->second.ownership = to;
  return true;
}

bool RuntimeValueStore::retireOwnedTree(
    RuntimeValueInstanceId value, RuntimeValueOwnershipKind expectedOwner) {
  // The public authority retires only a carrier-owned root. Unpublished
  // transaction state dies through rollbackUnpublishedAfter, and an
  // aggregate child dies only through its parent's recursive retirement.
  if (expectedOwner != RuntimeValueOwnershipKind::Evaluator &&
      expectedOwner != RuntimeValueOwnershipKind::Slot &&
      expectedOwner != RuntimeValueOwnershipKind::Staging)
    return false;
  return retireTreeRecursive(value, expectedOwner);
}

bool RuntimeValueStore::retireTreeRecursive(
    RuntimeValueInstanceId value, RuntimeValueOwnershipKind expectedOwner) {
  const auto found = values_.find(value.value());
  if (found == values_.end() || found->second.ownership != expectedOwner)
    return false; // fail closed: unknown, double retirement, wrong carrier
  std::vector<RuntimeValueInstanceId> children;
  if (const auto *aggregatePayload =
          std::get_if<std::shared_ptr<const RuntimeAggregateValue>>(
              &found->second.payload);
      aggregatePayload != nullptr && *aggregatePayload != nullptr)
    children = (*aggregatePayload)->children;
  // Deterministic post-order: exclusive children retire before the parent.
  for (const auto child : children)
    if (!retireTreeRecursive(child, RuntimeValueOwnershipKind::AggregateChild))
      return false; // exclusive-tree invariant violation
  values_.erase(found);
  return true;
}

bool RuntimeValueStore::rollbackUnpublishedAfter(std::uint64_t checkpoint) {
  // Transaction roots are the UNPUBLISHED entries above the checkpoint;
  // their exclusive aggregate children retire recursively. Published
  // carrier-owned entries above the checkpoint (e.g. a propagated
  // outcome minted by a nested call) belong to other live flows and are
  // deliberately left untouched.
  std::vector<RuntimeValueInstanceId> roots;
  for (auto it = values_.upper_bound(checkpoint); it != values_.end(); ++it)
    if (it->second.ownership == RuntimeValueOwnershipKind::Unpublished)
      roots.push_back(RuntimeValueInstanceId{it->first});
  for (const auto root : roots)
    if (!retireTreeRecursive(root, RuntimeValueOwnershipKind::Unpublished))
      return false; // inconsistent unpublished transaction tree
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

RuntimeValueStorePopulation RuntimeValueStore::populationSnapshot() const {
  RuntimeValueStorePopulation result;
  result.totalMintedIdentities = nextId_ - 1;
  result.retainedStoreEntries = values_.size();
  result.highWaterRetainedStoreEntries = highWaterEntries_;
  for (const auto &[id, stored] : values_) {
    (void)id;
    if (std::holds_alternative<RuntimeScalarPayload>(stored.payload)) {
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
  // Transactional: a failed recursive Copy rolls back every partially
  // minted unpublished prefix entry; the source tree is unchanged and
  // nextId_ stays advanced (ids are never reused).
  const auto checkpoint = nextId_ - 1;
  auto copy = copyValueRecursive(source);
  if (!copy.has_value())
    static_cast<void>(rollbackUnpublishedAfter(checkpoint));
  return copy;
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
    values_.emplace(id.value(),
                    StoredValue{stored.type,
                                RuntimeValueOwnershipKind::Unpublished,
                                *exactPayload});
    noteMinted();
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
