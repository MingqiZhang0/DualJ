#include "DualJ/Runtime/RuntimeValueRootAccounting.h"

#include <iostream>
#include <source_location>
#include <vector>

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
    std::cerr << "RM-R1 accounting assertion failed at " << where.line()
              << '\n';
  }
  return condition;
}

RuntimeValueInstanceId mintInt(RuntimeValueStore &store, std::int64_t value) {
  return store.mintScalar(BuiltinTypeKind::Int64,
                          RuntimeScalarPayload::int64(value));
}

bool atomicMoveAndBorrowCertificate() {
  RuntimeValueStore store;
  RuntimeValueRootAccounting accounting;
  store.setResearchObserver(&accounting);
  const auto value = mintInt(store, 1);
  accounting.publishOwner(value, RuntimeValueOwnerRootKind::Evaluator);
  accounting.transferOwner(value, RuntimeValueOwnerRootKind::Evaluator,
                           RuntimeValueOwnerRootKind::Slot);
  accounting.beginBorrow(value, RuntimeValueBorrowPinKind::SourceRead);
  accounting.transferBorrow(value, RuntimeValueBorrowPinKind::SourceRead,
                            RuntimeValueBorrowPinKind::BorrowedSlot);
  accounting.endBorrow(value, RuntimeValueBorrowPinKind::BorrowedSlot);
  accounting.transferOwner(value, RuntimeValueOwnerRootKind::Slot,
                           RuntimeValueOwnerRootKind::Staging);
  accounting.transferOwner(value, RuntimeValueOwnerRootKind::Staging,
                           RuntimeValueOwnerRootKind::Evaluator);
  accounting.releaseOwner(value, RuntimeValueOwnerRootKind::Evaluator);
  const auto report = accounting.snapshot(store.populationSnapshot(), 0, true);
  return expect(report.consistent) && expect(report.totalMinted == 1) &&
         expect(report.retainedStoreEntries == 1) &&
         expect(report.atomicOwnerTransfers == 3) &&
         expect(report.highWaterAddressableValues == 1) &&
         expect(report.currentOwnerRoots == 0) &&
         expect(report.transitiveAddressableValueInstances == 0);
}

bool aggregateCopyTreeCertificate() {
  RuntimeValueStore store;
  RuntimeValueRootAccounting accounting;
  store.setResearchObserver(&accounting);

  const auto leaf = mintInt(store, 7);
  accounting.publishOwner(leaf, RuntimeValueOwnerRootKind::Evaluator);
  const auto inner = store.mintAggregate(
      SemanticType::builtin(BuiltinTypeKind::Int64),
      std::vector<RuntimeValueInstanceId>{leaf});
  accounting.publishOwner(inner, RuntimeValueOwnerRootKind::Evaluator);
  const auto extra = mintInt(store, 5);
  accounting.publishOwner(extra, RuntimeValueOwnerRootKind::Evaluator);
  const auto outer = store.mintAggregate(
      SemanticType::builtin(BuiltinTypeKind::Int64),
      std::vector<RuntimeValueInstanceId>{inner, extra});
  accounting.publishOwner(outer, RuntimeValueOwnerRootKind::Slot);

  const auto copy = store.copyValue(outer);
  expect(copy.has_value() && *copy != outer);
  if (!copy)
    return false;
  accounting.publishOwner(*copy, RuntimeValueOwnerRootKind::Evaluator);
  const auto *copiedOuter = store.aggregate(*copy);
  expect(copiedOuter != nullptr && copiedOuter->children.size() == 2);
  if (copiedOuter != nullptr) {
    expect(copiedOuter->children[0] != inner);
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

  accounting.releaseOwner(*copy, RuntimeValueOwnerRootKind::Evaluator);
  accounting.releaseOwner(outer, RuntimeValueOwnerRootKind::Slot);
  const auto closed = accounting.snapshot(store.populationSnapshot(), 0, true);
  return expect(closed.consistent) && expect(closed.totalMinted == 8) &&
         expect(closed.retainedStoreEntries == 8) &&
         expect(closed.currentAggregateEdges == 0) &&
         expect(closed.transitiveAddressableValueInstances == 0);
}

bool cleanupOrderingCertificate() {
  RuntimeValueStore store;
  RuntimeValueRootAccounting accounting;
  store.setResearchObserver(&accounting);
  const auto value = store.mintString(BuiltinTypeKind::String, "owned");
  accounting.publishOwner(value, RuntimeValueOwnerRootKind::Slot);
  accounting.establishCleanupPin(value);
  auto active = accounting.snapshot(store.populationSnapshot(), 1, false);
  expect(active.consistent && active.currentCleanupPins == 1);
  accounting.transferCleanupPin(value);
  accounting.retireCleanupPin(value);
  expect(store.releaseDynamicPayload(value));
  accounting.releaseOwner(value, RuntimeValueOwnerRootKind::Slot);
  const auto closed = accounting.snapshot(store.populationSnapshot(), 0, true);
  return expect(closed.consistent) && expect(store.payloadReleased(value)) &&
         expect(closed.retainedStoreEntries == 1);
}

bool partialRecursiveCopyCertificate() {
  RuntimeValueStore store;
  RuntimeValueRootAccounting accounting;
  store.setResearchObserver(&accounting);
  const auto first = mintInt(store, 1);
  accounting.publishOwner(first, RuntimeValueOwnerRootKind::Evaluator);
  const auto second = store.mintString(BuiltinTypeKind::String, "field");
  accounting.publishOwner(second, RuntimeValueOwnerRootKind::Evaluator);
  const auto parent = store.mintAggregate(
      SemanticType::builtin(BuiltinTypeKind::Int64),
      std::vector<RuntimeValueInstanceId>{first, second});
  accounting.publishOwner(parent, RuntimeValueOwnerRootKind::Slot);

  // Deliberately violate production discipline through the low-level API so
  // recursive Copy succeeds for field 0, then fails at released field 1.
  expect(store.releaseDynamicPayload(second));
  const auto checkpoint = accounting.mintCheckpoint();
  expect(!store.copyValue(parent).has_value());
  auto partial = accounting.snapshot(store.populationSnapshot(), 0, false);
  expect(partial.consistent && partial.currentOrphanMintedValues == 1);
  accounting.abandonUnpublishedAfter(checkpoint);
  partial = accounting.snapshot(store.populationSnapshot(), 0, false);
  expect(partial.consistent && partial.currentOrphanMintedValues == 0 &&
         partial.partialFailureValues == 1);
  accounting.releaseOwner(parent, RuntimeValueOwnerRootKind::Slot);
  return expect(accounting.snapshot(store.populationSnapshot(), 0, true)
                    .consistent);
}

bool adversarialInvariantCertificates() {
  {
    RuntimeValueStore store;
    RuntimeValueRootAccounting accounting;
    store.setResearchObserver(&accounting);
    const auto value = mintInt(store, 1);
    accounting.publishOwner(value, RuntimeValueOwnerRootKind::Slot);
    accounting.beginBorrow(value, RuntimeValueBorrowPinKind::SourceRead);
    accounting.releaseOwner(value, RuntimeValueOwnerRootKind::Slot);
    expect(!accounting.consistent());
  }
  {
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
    RuntimeValueStore store;
    RuntimeValueRootAccounting accounting;
    store.setResearchObserver(&accounting);
    const auto checkpoint = accounting.mintCheckpoint();
    static_cast<void>(mintInt(store, 1));
    auto open = accounting.snapshot(store.populationSnapshot(), 0, false);
    expect(open.consistent && open.currentOrphanMintedValues == 1);
    accounting.abandonUnpublishedAfter(checkpoint);
    open = accounting.snapshot(store.populationSnapshot(), 0, false);
    expect(open.consistent && open.partialFailureValues == 1 &&
           open.currentOrphanMintedValues == 0);
    accounting.closeExecutionUnwind();
    expect(accounting.snapshot(store.populationSnapshot(), 0, true).consistent);
  }
  return true;
}

} // namespace

int main() {
  atomicMoveAndBorrowCertificate();
  aggregateCopyTreeCertificate();
  cleanupOrderingCertificate();
  partialRecursiveCopyCertificate();
  adversarialInvariantCertificates();
  if (failures != 0) {
    std::cerr << "RUNTIME_VALUE_ROOT_ACCOUNTING_FAIL assertions=" << assertions
              << " failures=" << failures << '\n';
    return 1;
  }
  std::cout << "RUNTIME_VALUE_ROOT_ACCOUNTING_PASS assertions=" << assertions
            << '\n';
  return 0;
}
