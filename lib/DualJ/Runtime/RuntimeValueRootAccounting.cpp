#include "DualJ/Runtime/RuntimeValueRootAccounting.h"

#include <algorithm>
#include <limits>
#include <set>
#include <utility>

namespace dualj::runtime {

std::size_t
RuntimeValueRootAccounting::ownerIndex(RuntimeValueOwnerRootKind kind) {
  return static_cast<std::size_t>(kind);
}

std::size_t
RuntimeValueRootAccounting::borrowIndex(RuntimeValueBorrowPinKind kind) {
  return static_cast<std::size_t>(kind);
}

std::size_t
RuntimeValueRootAccounting::ownerRootCount(const Record &record) {
  return record.ownerRoots[0] + record.ownerRoots[1] + record.ownerRoots[2];
}

std::size_t
RuntimeValueRootAccounting::borrowPinCount(const Record &record) {
  return record.borrowPins[0] + record.borrowPins[1] + record.borrowPins[2];
}

RuntimeValueRootAccounting::Record *
RuntimeValueRootAccounting::find(RuntimeValueInstanceId value) {
  const auto found = active_.find(value.value());
  return found == active_.end() ? nullptr : &found->second;
}

const RuntimeValueRootAccounting::Record *
RuntimeValueRootAccounting::find(RuntimeValueInstanceId value) const {
  const auto found = active_.find(value.value());
  return found == active_.end() ? nullptr : &found->second;
}

void RuntimeValueRootAccounting::setError(std::string error) {
  if (error_.empty())
    error_ = std::move(error);
}

void RuntimeValueRootAccounting::updateHighWater() {
  highWaterOwnerRoots_ =
      std::max(highWaterOwnerRoots_, currentOwnerRoots_);
  highWaterBorrowPins_ =
      std::max(highWaterBorrowPins_, currentBorrowPins_);
  highWaterAggregateEdges_ =
      std::max(highWaterAggregateEdges_, currentAggregateEdges_);
  highWaterAddressableValues_ =
      std::max(highWaterAddressableValues_, currentAddressableValues_);
}

void RuntimeValueRootAccounting::valueMinted(
    RuntimeValueInstanceId value, RuntimeStoredValueKind kind,
    std::span<const RuntimeValueInstanceId> aggregateChildren) {
  ++transitionCount_;
  if (value.value() == 0 || value.value() != totalMinted_ + 1) {
    setError("non-monotonic RuntimeValueInstanceId mint observation");
    return;
  }
  ++totalMinted_;
  Record parent;
  parent.kind = kind;
  parent.children.reserve(aggregateChildren.size());
  for (const auto child : aggregateChildren)
    parent.children.push_back(child.value());
  const auto [inserted, unique] = active_.emplace(value.value(), std::move(parent));
  if (!unique) {
    setError("duplicate active RuntimeValueInstanceId mint observation");
    return;
  }
  ++currentOrphans_;

  if (kind != RuntimeStoredValueKind::Aggregate) {
    if (!aggregateChildren.empty())
      setError("non-aggregate mint carried aggregate child edges");
    updateHighWater();
    return;
  }

  std::set<std::uint64_t> uniqueChildren;
  for (const auto childId : inserted->second.children) {
    if (childId == value.value()) {
      setError("aggregate mint attempted a self edge");
      return;
    }
    if (!uniqueChildren.insert(childId).second) {
      setError("aggregate mint attempted duplicate child identity");
      return;
    }
    const auto found = active_.find(childId);
    if (found == active_.end()) {
      setError("aggregate mint referenced an unknown or retired child");
      return;
    }
    const auto &child = found->second;
    const bool unpublished = child.state == State::Unpublished &&
                             !child.parent.has_value() &&
                             ownerRootCount(child) == 0;
    const bool evaluatorOwned =
        child.state == State::Live && !child.parent.has_value() &&
        child.ownerRoots[ownerIndex(RuntimeValueOwnerRootKind::Evaluator)] ==
            1 &&
        ownerRootCount(child) == 1 && borrowPinCount(child) == 0 &&
        child.cleanupPins == 0;
    if (!unpublished && !evaluatorOwned) {
      setError("aggregate mint violated exclusive child ownership");
      return;
    }
  }

  for (const auto childId : inserted->second.children) {
    auto &child = active_.at(childId);
    if (child.state == State::Live) {
      const auto evaluator =
          ownerIndex(RuntimeValueOwnerRootKind::Evaluator);
      child.ownerRoots[evaluator] = 0;
      --ownerRootsByKind_[evaluator];
      --currentOwnerRoots_;
      --currentRootedValues_;
      makeTreePending(childId);
    } else {
      child.state = State::PendingAggregateEdge;
    }
    child.parent = value.value();
    ++currentAggregateEdges_;
  }
  updateHighWater();
}

void RuntimeValueRootAccounting::makeTreePending(std::uint64_t value) {
  auto &record = active_.at(value);
  if (record.state != State::Live) {
    setError("non-live aggregate subtree became pending");
    return;
  }
  record.state = State::PendingAggregateEdge;
  --currentAddressableValues_;
  ++currentOrphans_;
  for (const auto child : record.children)
    makeTreePending(child);
}

void RuntimeValueRootAccounting::activateTree(std::uint64_t value) {
  auto &record = active_.at(value);
  if (record.state != State::Unpublished &&
      record.state != State::PendingAggregateEdge) {
    setError("published aggregate subtree was not pending");
    return;
  }
  record.state = State::Live;
  --currentOrphans_;
  ++currentAddressableValues_;
  for (const auto child : record.children)
    activateTree(child);
}

void RuntimeValueRootAccounting::publishOwner(
    RuntimeValueInstanceId value, RuntimeValueOwnerRootKind kind) {
  ++transitionCount_;
  auto *record = find(value);
  if (record == nullptr || record->state != State::Unpublished ||
      record->parent.has_value() || ownerRootCount(*record) != 0) {
    setError("owner publication did not consume one unpublished root");
    return;
  }
  const auto index = ownerIndex(kind);
  record->ownerRoots[index] = 1;
  ++ownerRootsByKind_[index];
  ++currentOwnerRoots_;
  ++currentRootedValues_;
  activateTree(value.value());
  updateHighWater();
}

void RuntimeValueRootAccounting::transferOwner(
    RuntimeValueInstanceId value, RuntimeValueOwnerRootKind from,
    RuntimeValueOwnerRootKind to) {
  ++transitionCount_;
  auto *record = find(value);
  const auto fromIndex = ownerIndex(from);
  const auto toIndex = ownerIndex(to);
  if (record == nullptr || record->state != State::Live ||
      record->parent.has_value() || ownerRootCount(*record) != 1 ||
      record->ownerRoots[fromIndex] != 1 || borrowPinCount(*record) != 0) {
    setError("atomic owner transfer source invariant failed");
    return;
  }
  if (fromIndex != toIndex) {
    record->ownerRoots[fromIndex] = 0;
    record->ownerRoots[toIndex] = 1;
    --ownerRootsByKind_[fromIndex];
    ++ownerRootsByKind_[toIndex];
  }
  ++atomicOwnerTransfers_;
  updateHighWater();
}

bool RuntimeValueRootAccounting::validateRetireTree(
    std::uint64_t value, std::vector<std::uint64_t> &visiting) const {
  if (std::find(visiting.begin(), visiting.end(), value) != visiting.end())
    return false;
  const auto found = active_.find(value);
  if (found == active_.end() || found->second.state != State::Live ||
      borrowPinCount(found->second) != 0 || found->second.cleanupPins != 0)
    return false;
  visiting.push_back(value);
  for (const auto child : found->second.children)
    if (!validateRetireTree(child, visiting))
      return false;
  visiting.pop_back();
  return true;
}

void RuntimeValueRootAccounting::retireTree(
    std::uint64_t value, bool removeDirectOwner,
    RuntimeValueOwnerRootKind directKind) {
  auto found = active_.find(value);
  if (found == active_.end()) {
    setError("shadow retirement reached an unknown value");
    return;
  }
  const auto children = found->second.children;
  if (removeDirectOwner) {
    const auto index = ownerIndex(directKind);
    --ownerRootsByKind_[index];
    --currentOwnerRoots_;
    --currentRootedValues_;
  }
  --currentAddressableValues_;
  for (const auto child : children) {
    --currentAggregateEdges_;
    retireTree(child, false, RuntimeValueOwnerRootKind::Evaluator);
  }
  active_.erase(value);
}

void RuntimeValueRootAccounting::releaseOwner(
    RuntimeValueInstanceId value, RuntimeValueOwnerRootKind kind) {
  ++transitionCount_;
  auto *record = find(value);
  const auto index = ownerIndex(kind);
  if (record == nullptr || record->state != State::Live ||
      record->parent.has_value() || ownerRootCount(*record) != 1 ||
      record->ownerRoots[index] != 1) {
    setError("owner release invariant failed (unknown, double, or wrong kind)");
    return;
  }
  std::vector<std::uint64_t> visiting;
  if (!validateRetireTree(value.value(), visiting)) {
    setError("owner release occurred under borrow/cleanup pin or invalid edge");
    return;
  }
  retireTree(value.value(), true, kind);
  updateHighWater();
}

void RuntimeValueRootAccounting::beginBorrow(
    RuntimeValueInstanceId value, RuntimeValueBorrowPinKind kind) {
  ++transitionCount_;
  auto *record = find(value);
  if (record == nullptr || record->state != State::Live) {
    setError("borrow began without an addressable semantic owner/edge");
    return;
  }
  const auto index = borrowIndex(kind);
  if (record->borrowPins[index] == std::numeric_limits<std::uint8_t>::max()) {
    setError("borrow pin count overflow");
    return;
  }
  ++record->borrowPins[index];
  ++currentBorrowPins_;
  updateHighWater();
}

void RuntimeValueRootAccounting::transferBorrow(
    RuntimeValueInstanceId value, RuntimeValueBorrowPinKind from,
    RuntimeValueBorrowPinKind to) {
  ++transitionCount_;
  auto *record = find(value);
  const auto fromIndex = borrowIndex(from);
  const auto toIndex = borrowIndex(to);
  if (record == nullptr || record->state != State::Live ||
      record->borrowPins[fromIndex] == 0) {
    setError("borrow-pin transfer source invariant failed");
    return;
  }
  if (fromIndex != toIndex) {
    if (record->borrowPins[toIndex] ==
        std::numeric_limits<std::uint8_t>::max()) {
      setError("borrow-pin transfer target overflow");
      return;
    }
    --record->borrowPins[fromIndex];
    ++record->borrowPins[toIndex];
  }
}

void RuntimeValueRootAccounting::endBorrow(
    RuntimeValueInstanceId value, RuntimeValueBorrowPinKind kind) {
  ++transitionCount_;
  auto *record = find(value);
  const auto index = borrowIndex(kind);
  if (record == nullptr || record->state != State::Live ||
      record->borrowPins[index] == 0) {
    setError("borrow-pin release was missing, double, or wrong-kind");
    return;
  }
  --record->borrowPins[index];
  --currentBorrowPins_;
}

void RuntimeValueRootAccounting::establishCleanupPin(
    RuntimeValueInstanceId value) {
  ++transitionCount_;
  auto *record = find(value);
  if (record == nullptr || record->state != State::Live ||
      record->cleanupPins != 0) {
    setError("cleanup pin establishment lacked addressability or was doubled");
    return;
  }
  record->cleanupPins = 1;
  ++currentCleanupPins_;
}

void RuntimeValueRootAccounting::transferCleanupPin(
    RuntimeValueInstanceId value) {
  ++transitionCount_;
  const auto *record = find(value);
  if (record == nullptr || record->state != State::Live ||
      record->cleanupPins != 1)
    setError("cleanup pin transfer lacked one active cleanup pin");
}

void RuntimeValueRootAccounting::retireCleanupPin(
    RuntimeValueInstanceId value) {
  ++transitionCount_;
  auto *record = find(value);
  if (record == nullptr || record->state != State::Live ||
      record->cleanupPins != 1) {
    setError("cleanup pin retirement lacked one active cleanup pin");
    return;
  }
  record->cleanupPins = 0;
  --currentCleanupPins_;
}

void RuntimeValueRootAccounting::abandonTree(std::uint64_t value) {
  const auto found = active_.find(value);
  if (found == active_.end()) {
    setError("partial rollback reached an unknown shadow value");
    return;
  }
  if (found->second.state == State::Live ||
      ownerRootCount(found->second) != 0 ||
      borrowPinCount(found->second) != 0 ||
      found->second.cleanupPins != 0) {
    setError("partial rollback attempted to retire a published value");
    return;
  }
  const auto children = found->second.children;
  --currentOrphans_;
  ++partialFailureValues_;
  for (const auto child : children) {
    --currentAggregateEdges_;
    abandonTree(child);
  }
  active_.erase(value);
}

void RuntimeValueRootAccounting::abandonUnpublishedAfter(
    std::uint64_t checkpoint) {
  ++transitionCount_;
  std::vector<std::uint64_t> roots;
  for (const auto &[id, record] : active_)
    if (id > checkpoint && !record.parent.has_value() &&
        (record.state == State::Unpublished ||
         record.state == State::PendingAggregateEdge))
      roots.push_back(id);
  for (const auto root : roots)
    abandonTree(root);
  updateHighWater();
}

void RuntimeValueRootAccounting::closeExecutionUnwind() {
  ++transitionCount_;
  unwindClosed_ = true;
  unwindRetiredValues_ += active_.size();
  active_.clear();
  currentOwnerRoots_ = 0;
  ownerRootsByKind_ = {};
  currentBorrowPins_ = 0;
  currentCleanupPins_ = 0;
  currentAggregateEdges_ = 0;
  currentRootedValues_ = 0;
  currentAddressableValues_ = 0;
  currentOrphans_ = 0;
}

bool RuntimeValueRootAccounting::verifyGraph(std::string &error) const {
  std::set<std::uint64_t> visited;
  std::vector<std::uint64_t> work;
  std::size_t ownerRoots = 0;
  std::size_t borrows = 0;
  std::size_t cleanups = 0;
  std::size_t edges = 0;
  std::size_t orphans = 0;
  for (const auto &[id, record] : active_) {
    ownerRoots += ownerRootCount(record);
    borrows += borrowPinCount(record);
    cleanups += record.cleanupPins;
    edges += record.children.size();
    if (record.state != State::Live)
      ++orphans;
    if (ownerRootCount(record) != 0) {
      if (record.state != State::Live || record.parent.has_value() ||
          ownerRootCount(record) != 1) {
        error = "direct owner root multiplicity/state invariant failed";
        return false;
      }
      work.push_back(id);
    }
    if ((borrowPinCount(record) != 0 || record.cleanupPins != 0) &&
        record.state != State::Live) {
      error = "borrow/cleanup pin referenced a non-live value";
      return false;
    }
  }
  while (!work.empty()) {
    const auto id = work.back();
    work.pop_back();
    if (!visited.insert(id).second) {
      error = "aggregate graph contains sharing or a cycle";
      return false;
    }
    const auto found = active_.find(id);
    if (found == active_.end() || found->second.state != State::Live) {
      error = "root traversal reached an unknown/non-live value";
      return false;
    }
    for (const auto child : found->second.children) {
      const auto childRecord = active_.find(child);
      if (childRecord == active_.end() ||
          childRecord->second.parent != id ||
          childRecord->second.state != State::Live) {
        error = "aggregate edge reciprocity/addressability invariant failed";
        return false;
      }
      work.push_back(child);
    }
  }
  if (ownerRoots != currentOwnerRoots_ || borrows != currentBorrowPins_ ||
      cleanups != currentCleanupPins_ || edges != currentAggregateEdges_ ||
      orphans != currentOrphans_ ||
      visited.size() != currentAddressableValues_) {
    error = "incremental root-accounting counters disagree with graph census";
    return false;
  }
  return true;
}

RuntimeValueRootAccountingSnapshot RuntimeValueRootAccounting::snapshot(
    const RuntimeValueStorePopulation &store,
    std::size_t activeCleanupDuties, bool requireClosed) const {
  RuntimeValueRootAccountingSnapshot result;
  result.totalMinted = totalMinted_;
  result.retainedStoreEntries = store.retainedStoreEntries;
  result.highWaterRetainedStoreEntries = store.highWaterRetainedStoreEntries;
  result.currentOwnerRoots = currentOwnerRoots_;
  result.currentEvaluatorRoots =
      ownerRootsByKind_[ownerIndex(RuntimeValueOwnerRootKind::Evaluator)];
  result.currentSlotOwnerRoots =
      ownerRootsByKind_[ownerIndex(RuntimeValueOwnerRootKind::Slot)];
  result.currentStagingRoots =
      ownerRootsByKind_[ownerIndex(RuntimeValueOwnerRootKind::Staging)];
  result.currentBorrowPins = currentBorrowPins_;
  result.currentCleanupPins = currentCleanupPins_;
  result.currentAggregateEdges = currentAggregateEdges_;
  result.currentRootedValueInstances = currentRootedValues_;
  result.transitiveAddressableValueInstances = currentAddressableValues_;
  result.currentOrphanMintedValues = currentOrphans_;
  result.highWaterOwnerRoots = highWaterOwnerRoots_;
  result.highWaterBorrowPins = highWaterBorrowPins_;
  result.highWaterAggregateEdges = highWaterAggregateEdges_;
  result.highWaterAddressableValues = highWaterAddressableValues_;
  result.activeCleanupDuties = activeCleanupDuties;
  result.transitionCount = transitionCount_;
  result.atomicOwnerTransfers = atomicOwnerTransfers_;
  result.partialFailureValues = partialFailureValues_;
  result.unwindRetiredValues = unwindRetiredValues_;
  result.error = error_;

  std::string graphError;
  if (result.error.empty() && totalMinted_ != store.totalMintedIdentities)
    result.error = "shadow total_minted disagrees with RuntimeValueStore";
  // RM-R2: production retention must equal the addressable live set plus
  // bounded unpublished transaction state -- never execution history.
  // Whole-engine unwind teardown (closeExecutionUnwind) is a different
  // mechanism: the shadow domain is already closed while the production
  // store still holds the mid-flight entries its own destructor is
  // about to release, so the census cross-check does not apply there.
  if (result.error.empty() && !unwindClosed_ &&
      store.retainedStoreEntries !=
          currentAddressableValues_ + currentOrphans_)
    result.error = "retained store entries disagree with shadow "
                   "addressable/unpublished census";
  if (result.error.empty() && currentCleanupPins_ != activeCleanupDuties)
    result.error = "cleanup pins disagree with active cleanup duties";
  if (result.error.empty() && !verifyGraph(graphError))
    result.error = std::move(graphError);
  if (result.error.empty() && requireClosed &&
      (currentOwnerRoots_ != 0 || currentBorrowPins_ != 0 ||
       currentCleanupPins_ != 0 || currentAggregateEdges_ != 0 ||
       currentAddressableValues_ != 0 || currentOrphans_ != 0))
    result.error = "normal execution ended with non-closed shadow roots/edges";
  result.consistent = result.error.empty();
  return result;
}

} // namespace dualj::runtime
