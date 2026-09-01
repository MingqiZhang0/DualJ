#include "DualJ/Runtime/RuntimeValueRootAccounting.h"

#include <iostream>
#include <source_location>
#include <vector>

// RM-R1 shadow accounting + RM-R2 production reclamation certificates.
// Every certificate drives the shadow model and the production
// retirement authority IN LOCKSTEP through the same proven lifetime
// transitions, then proves the two agree: retained production entries
// equal the shadow addressable/unpublished census at every observation,
// and normal completion leaves an empty store.

using namespace dualj::runtime;
using namespace dualj::semantics;

namespace {

std::size_t assertions = 0;
std::size_t failures = 0;

bool expect(bool condition,
            std::source_location where = std::source_location::current()) {
  ++assertions;
  if (!condition) {
    ++failures;
    std::cerr << "RM root accounting assertion failed at " << where.line()
              << '\n';
  }
  return condition;
}

constexpr auto kInt64 = RuntimeValueOwnershipKind::Unpublished;

RuntimeValueInstanceId mintInt(RuntimeValueStore &store, std::int64_t value) {
  return store.mintScalar(BuiltinTypeKind::Int64,
                          RuntimeScalarPayload::int64(value));
}

[[nodiscard]] RuntimeValueOwnershipKind
storeKind(RuntimeValueOwnerRootKind kind) {
  switch (kind) {
  case RuntimeValueOwnerRootKind::Evaluator:
    return RuntimeValueOwnershipKind::Evaluator;
  case RuntimeValueOwnerRootKind::Slot:
    return RuntimeValueOwnershipKind::Slot;
  case RuntimeValueOwnerRootKind::Staging:
    return RuntimeValueOwnershipKind::Staging;
  }
  return RuntimeValueOwnershipKind::Unpublished; // unreachable
}

// Lockstep dual transitions: shadow model first (it validates borrow /
// cleanup pins and graph invariants), then the production retirement
// authority performs the same carrier transition.
void publish(RuntimeValueStore &store, RuntimeValueRootAccounting &accounting,
             RuntimeValueInstanceId value, RuntimeValueOwnerRootKind kind) {
  accounting.publishOwner(value, kind);
  expect(store.transitionOwnership(value, kInt64, storeKind(kind)));
}

void transfer(RuntimeValueStore &store,
              RuntimeValueRootAccounting &accounting,
              RuntimeValueInstanceId value, RuntimeValueOwnerRootKind from,
              RuntimeValueOwnerRootKind to) {
  accounting.transferOwner(value, from, to);
  expect(store.transitionOwnership(value, storeKind(from), storeKind(to)));
}

void release(RuntimeValueStore &store, RuntimeValueRootAccounting &accounting,
             RuntimeValueInstanceId value, RuntimeValueOwnerRootKind kind) {
  accounting.releaseOwner(value, kind);
  expect(store.retireOwnedTree(value, storeKind(kind)));
  expect(!store.contains(value));
}

bool atomicMoveAndBorrowCertificate() {
  RuntimeValueStore store;
  RuntimeValueRootAccounting accounting;
  store.setResearchObserver(&accounting);
  const auto value = mintInt(store, 1);
  publish(store, accounting, value, RuntimeValueOwnerRootKind::Evaluator);
  transfer(store, accounting, value, RuntimeValueOwnerRootKind::Evaluator,
           RuntimeValueOwnerRootKind::Slot);
  accounting.beginBorrow(value, RuntimeValueBorrowPinKind::SourceRead);
  accounting.transferBorrow(value, RuntimeValueBorrowPinKind::SourceRead,
                            RuntimeValueBorrowPinKind::BorrowedSlot);
  accounting.endBorrow(value, RuntimeValueBorrowPinKind::BorrowedSlot);
  transfer(store, accounting, value, RuntimeValueOwnerRootKind::Slot,
           RuntimeValueOwnerRootKind::Staging);
  transfer(store, accounting, value, RuntimeValueOwnerRootKind::Staging,
           RuntimeValueOwnerRootKind::Evaluator);
  release(store, accounting, value, RuntimeValueOwnerRootKind::Evaluator);
  const auto report = accounting.snapshot(store.populationSnapshot(), 0, true);
  return expect(report.consistent) && expect(report.totalMinted == 1) &&
         expect(report.retainedStoreEntries == 0) &&
         expect(report.atomicOwnerTransfers == 3) &&
         expect(report.highWaterAddressableValues == 1) &&
         expect(report.highWaterRetainedStoreEntries == 1) &&
         expect(report.currentOwnerRoots == 0) &&
         expect(report.transitiveAddressableValueInstances == 0) &&
         expect(store.totalMintedIdentities() == 1);
}

bool aggregateCopyTreeCertificate() {
  RuntimeValueStore store;
  RuntimeValueRootAccounting accounting;
  store.setResearchObserver(&accounting);

  const auto leaf = mintInt(store, 7);
  publish(store, accounting, leaf, RuntimeValueOwnerRootKind::Evaluator);
  const auto inner = store.mintAggregate(
      SemanticType::builtin(BuiltinTypeKind::Int64),
      std::vector<RuntimeValueInstanceId>{leaf});
  expect(inner.has_value());
  if (!inner)
    return false;
  publish(store, accounting, *inner, RuntimeValueOwnerRootKind::Evaluator);
  const auto extra = mintInt(store, 5);
  publish(store, accounting, extra, RuntimeValueOwnerRootKind::Evaluator);
  const auto outer = store.mintAggregate(
      SemanticType::builtin(BuiltinTypeKind::Int64),
      std::vector<RuntimeValueInstanceId>{*inner, extra});
  expect(outer.has_value());
  if (!outer)
    return false;
  publish(store, accounting, *outer, RuntimeValueOwnerRootKind::Slot);

  const auto copy = store.copyValue(*outer);
  expect(copy.has_value() && *copy != *outer);
  if (!copy)
    return false;
  publish(store, accounting, *copy, RuntimeValueOwnerRootKind::Evaluator);
  const auto *copiedOuter = store.aggregate(*copy);
  expect(copiedOuter != nullptr && copiedOuter->children.size() == 2);
  if (copiedOuter != nullptr) {
    expect(copiedOuter->children[0] != *inner);
    expect(copiedOuter->children[1] != extra);
    const auto *copiedInner = store.aggregate(copiedOuter->children[0]);
    expect(copiedInner != nullptr && copiedInner->children[0] != leaf);
  }
  auto live = accounting.snapshot(store.populationSnapshot(), 0, false);
  expect(live.consistent);
  expect(live.currentOwnerRoots == 2);
  expect(live.currentAggregateEdges == 6);
  expect(live.transitiveAddressableValueInstances == 8);
  expect(live.highWaterAddressableValues == 8);
  expect(live.retainedStoreEntries == 8);

  // Recursive retirement of the copied tree: children leave the
  // production store before the parent, deterministically.
  release(store, accounting, *copy, RuntimeValueOwnerRootKind::Evaluator);
  expect(!store.contains(copiedOuter->children[0]));
  expect(store.contains(*outer) && store.contains(*inner) &&
         store.contains(leaf) && store.contains(extra));
  release(store, accounting, *outer, RuntimeValueOwnerRootKind::Slot);
  const auto closed = accounting.snapshot(store.populationSnapshot(), 0, true);
  return expect(closed.consistent) && expect(closed.totalMinted == 8) &&
         expect(closed.retainedStoreEntries == 0) &&
         expect(closed.highWaterRetainedStoreEntries == 8) &&
         expect(closed.currentAggregateEdges == 0) &&
         expect(closed.transitiveAddressableValueInstances == 0) &&
         expect(store.totalMintedIdentities() == 8);
}

bool cleanupOrderingCertificate() {
  RuntimeValueStore store;
  RuntimeValueRootAccounting accounting;
  store.setResearchObserver(&accounting);
  const auto value = store.mintString(BuiltinTypeKind::String, "owned");
  publish(store, accounting, value, RuntimeValueOwnerRootKind::Slot);
  accounting.establishCleanupPin(value);
  auto active = accounting.snapshot(store.populationSnapshot(), 1, false);
  expect(active.consistent && active.currentCleanupPins == 1);
  expect(store.liveStringPayloadCount() == 1);
  accounting.transferCleanupPin(value);
  accounting.retireCleanupPin(value);
  // RM-R2: after the cleanup duty/pin retires and the last strong owner
  // ends, the production entry is erased (the dynamic String payload is
  // finalized by the erasure) -- no permanent tombstone is kept.
  release(store, accounting, value, RuntimeValueOwnerRootKind::Slot);
  expect(store.liveStringPayloadCount() == 0);
  const auto closed = accounting.snapshot(store.populationSnapshot(), 0, true);
  return expect(closed.consistent) && expect(!store.contains(value)) &&
         expect(closed.retainedStoreEntries == 0) &&
         expect(store.totalMintedIdentities() == 1);
}

bool partialRecursiveCopyCertificate() {
  RuntimeValueStore store;
  RuntimeValueRootAccounting accounting;
  store.setResearchObserver(&accounting);
  const auto first = mintInt(store, 1);
  publish(store, accounting, first, RuntimeValueOwnerRootKind::Evaluator);
  const auto second = store.mintString(BuiltinTypeKind::String, "field");
  publish(store, accounting, second, RuntimeValueOwnerRootKind::Evaluator);
  const auto parent = store.mintAggregate(
      SemanticType::builtin(BuiltinTypeKind::Int64),
      std::vector<RuntimeValueInstanceId>{first, second});
  expect(parent.has_value());
  if (!parent)
    return false;
  publish(store, accounting, *parent, RuntimeValueOwnerRootKind::Slot);

  // Recursive Copy mints the field-0 prefix, then fails closed at the
  // Move-only String field. The store-internal transactional rollback
  // must erase the partially minted production prefix; the source tree
  // is unchanged and the prefix id is never reused.
  const auto checkpoint = accounting.mintCheckpoint();
  const auto mintedBefore = store.totalMintedIdentities();
  expect(!store.copyValue(*parent).has_value());
  expect(store.totalMintedIdentities() == mintedBefore + 1);
  expect(store.contains(first) && store.contains(second) &&
         store.contains(*parent));
  auto partial = accounting.snapshot(store.populationSnapshot(), 0, false);
  // Intermediate shadow-only observation: the shadow prefix record still
  // exists (abandoned below), while the production prefix is already
  // gone (store-internal rollback) -- the retained/addressable census
  // cross-check deliberately does not hold at this point.
  expect(partial.currentOrphanMintedValues == 1);
  expect(partial.retainedStoreEntries == 3);
  accounting.abandonUnpublishedAfter(checkpoint);
  partial = accounting.snapshot(store.populationSnapshot(), 0, false);
  expect(partial.consistent && partial.currentOrphanMintedValues == 0 &&
         partial.partialFailureValues == 1);
  expect(partial.retainedStoreEntries == 3);
  release(store, accounting, *parent, RuntimeValueOwnerRootKind::Slot);
  expect(store.populationSnapshot().retainedStoreEntries == 0);
  return expect(accounting.snapshot(store.populationSnapshot(), 0, true)
                    .consistent);
}

bool adversarialInvariantCertificates() {
  {
    RuntimeValueStore store;
    RuntimeValueRootAccounting accounting;
    store.setResearchObserver(&accounting);
    const auto value = mintInt(store, 1);
    publish(store, accounting, value, RuntimeValueOwnerRootKind::Slot);
    accounting.beginBorrow(value, RuntimeValueBorrowPinKind::SourceRead);
    accounting.releaseOwner(value, RuntimeValueOwnerRootKind::Slot);
    expect(!accounting.consistent());
  }
  {
    // Shadow: a slot-owned child cannot be adopted (shared ownership).
    RuntimeValueStore store;
    RuntimeValueRootAccounting accounting;
    store.setResearchObserver(&accounting);
    const auto child = mintInt(store, 1);
    accounting.publishOwner(child, RuntimeValueOwnerRootKind::Slot);
    static_cast<void>(store.mintAggregate(
        SemanticType::builtin(BuiltinTypeKind::Int64),
        std::vector<RuntimeValueInstanceId>{child}));
    expect(!accounting.consistent());
  }
  {
    // Production enforcement (RM-R2): the same adoption fails closed at
    // the live-store mutation boundary even with verification disabled.
    RuntimeValueStore store;
    const auto child = mintInt(store, 1);
    expect(store.transitionOwnership(child, kInt64,
                                     RuntimeValueOwnershipKind::Slot));
    expect(!store.mintAggregate(
               SemanticType::builtin(BuiltinTypeKind::Int64),
               std::vector<RuntimeValueInstanceId>{child})
                .has_value());
    // The failed adoption mutated nothing: the child keeps its carrier.
    expect(store.contains(child));
    expect(store.retireOwnedTree(child, RuntimeValueOwnershipKind::Slot));
    expect(store.populationSnapshot().retainedStoreEntries == 0);
  }
  {
    // Production enforcement: duplicate and unknown children fail closed.
    RuntimeValueStore store;
    const auto child = mintInt(store, 1);
    expect(!store.mintAggregate(
               SemanticType::builtin(BuiltinTypeKind::Int64),
               std::vector<RuntimeValueInstanceId>{child, child})
                .has_value());
    expect(!store.mintAggregate(
               SemanticType::builtin(BuiltinTypeKind::Int64),
               std::vector<RuntimeValueInstanceId>{
                   RuntimeValueInstanceId{999}})
                .has_value());
    // Double adoption: once the child is an aggregate child it has an
    // existing parent and cannot be adopted again.
    const auto parent = store.mintAggregate(
        SemanticType::builtin(BuiltinTypeKind::Int64),
        std::vector<RuntimeValueInstanceId>{child});
    expect(parent.has_value());
    expect(!store.mintAggregate(
               SemanticType::builtin(BuiltinTypeKind::Int64),
               std::vector<RuntimeValueInstanceId>{child})
                .has_value());
    expect(parent.has_value() &&
           store.retireOwnedTree(*parent, kInt64) == false);
    // Unpublished root retirement goes through the rollback authority or
    // publication; an unpublished tree is abandoned transactionally.
    expect(store.rollbackUnpublishedAfter(0));
    expect(store.populationSnapshot().retainedStoreEntries == 0);
  }
  {
    RuntimeValueStore store;
    RuntimeValueRootAccounting accounting;
    store.setResearchObserver(&accounting);
    const auto checkpoint = accounting.mintCheckpoint();
    static_cast<void>(mintInt(store, 1));
    auto open = accounting.snapshot(store.populationSnapshot(), 0, false);
    expect(open.consistent && open.currentOrphanMintedValues == 1);
    accounting.abandonUnpublishedAfter(checkpoint);
    expect(store.rollbackUnpublishedAfter(checkpoint));
    open = accounting.snapshot(store.populationSnapshot(), 0, false);
    expect(open.consistent && open.partialFailureValues == 1 &&
           open.currentOrphanMintedValues == 0);
    expect(open.retainedStoreEntries == 0);
    accounting.closeExecutionUnwind();
    expect(accounting.snapshot(store.populationSnapshot(), 0, true).consistent);
  }
  return true;
}

bool retirementAuthorityCertificates() {
  RuntimeValueStore store;
  // Double retirement fails closed; retired ids are never reused.
  const auto value = mintInt(store, 1);
  expect(store.transitionOwnership(value, kInt64,
                                   RuntimeValueOwnershipKind::Evaluator));
  expect(store.retireOwnedTree(value, RuntimeValueOwnershipKind::Evaluator));
  expect(!store.retireOwnedTree(value, RuntimeValueOwnershipKind::Evaluator));
  expect(!store.contains(value));
  expect(store.typeOf(value) == nullptr);
  expect(store.scalar(value) == nullptr);
  const auto after = mintInt(store, 2);
  expect(after.value() == value.value() + 1);
  expect(store.totalMintedIdentities() == 2);
  // Wrong-carrier retirement fails closed and erases nothing.
  expect(!store.retireOwnedTree(after, RuntimeValueOwnershipKind::Slot));
  expect(store.contains(after));
  expect(store.transitionOwnership(after, kInt64,
                                   RuntimeValueOwnershipKind::Slot));
  expect(!store.retireOwnedTree(after, RuntimeValueOwnershipKind::Evaluator));
  expect(store.retireOwnedTree(after, RuntimeValueOwnershipKind::Slot));
  // Rollback skips a published value above the checkpoint (it belongs to
  // another live flow) and still erases the unpublished prefix.
  const auto checkpoint = store.totalMintedIdentities();
  const auto abandoned = mintInt(store, -1);
  const auto published = mintInt(store, 3);
  expect(store.transitionOwnership(published, kInt64,
                                   RuntimeValueOwnershipKind::Evaluator));
  expect(store.rollbackUnpublishedAfter(checkpoint));
  expect(!store.contains(abandoned));
  expect(store.contains(published));
  expect(store.retireOwnedTree(published,
                               RuntimeValueOwnershipKind::Evaluator));
  expect(store.populationSnapshot().retainedStoreEntries == 0);
  return true;
}

} // namespace

int main() {
  atomicMoveAndBorrowCertificate();
  aggregateCopyTreeCertificate();
  cleanupOrderingCertificate();
  partialRecursiveCopyCertificate();
  adversarialInvariantCertificates();
  retirementAuthorityCertificates();
  if (failures != 0) {
    std::cerr << "RUNTIME_VALUE_ROOT_ACCOUNTING_FAIL assertions=" << assertions
              << " failures=" << failures << '\n';
    return 1;
  }
  std::cout << "RUNTIME_VALUE_ROOT_ACCOUNTING_PASS assertions=" << assertions
            << '\n';
  return 0;
}
