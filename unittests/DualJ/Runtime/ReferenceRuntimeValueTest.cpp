// DualJ STEP 240-B/240-D low-level runtime unit tests: concrete value
// store (inline scalar payloads, aggregate identity, recursive Copy
// freshness) and the semantic cleanup ledger (exactly-one establishment,
// exactly-one transfer, exactly-one retirement, EngineFault-style
// double-cleanup rejection). These drive the runtime entities directly;
// end-to-end certificates live in ReferenceExecutionTest.cpp.

#include "DualJ/Runtime/ReferenceExecutionContext.h"
#include "DualJ/Runtime/ReferenceRuntimeValue.h"

#include <cstdint>
#include <iostream>
#include <source_location>
#include <vector>

using namespace dualj::semantics;
using namespace dualj::runtime;

namespace {

std::size_t assertionCount = 0;
std::size_t failureCount = 0;

[[nodiscard]] bool
expect(bool condition,
       std::source_location location = std::source_location::current()) {
  ++assertionCount;
  if (!condition) {
    ++failureCount;
    std::cerr << "failed reference-runtime-value assertion at "
              << location.line() << "\n";
  }
  return condition;
}

const auto int64Type = SemanticType::builtin(BuiltinTypeKind::Int64);

// ---------------------------------------------------------------------
// RuntimeValueStore: scalar payloads are inline; identity is minted
// fresh per value; Copy mints a FRESH identity (proof-preservingly
// erasable for scalars, mandatory for aggregates).
// ---------------------------------------------------------------------

bool scalarStore() {
  RuntimeValueStore store;
  const auto a = store.mintScalar(int64Type, RuntimeScalarPayload::int64(42));
  expect(store.contains(a));
  const auto *payload = store.scalar(a);
  expect(payload != nullptr && payload->kind == RuntimeScalarKind::Int64 &&
         payload->int64Value == 42);
  expect(store.aggregate(a) == nullptr);

  const auto copy = store.copyValue(a);
  expect(copy.has_value() && *copy != a); // Copy is a FRESH identity
  const auto *copied = store.scalar(*copy);
  expect(copied != nullptr && copied->int64Value == 42);
  // Source unchanged; two distinct identities with equal payloads.
  expect(store.scalar(a)->int64Value == 42);
  const auto population = store.populationSnapshot();
  expect(population.totalMintedIdentities == 2);
  expect(population.retainedStoreEntries == 2);
  expect(population.retainedScalarEntries == 2);
  expect(population.retainedAggregateEntries == 0);
  expect(population.highWaterRetainedStoreEntries == 2);

  // Copy of an unknown identity never fabricates a value.
  expect(!store.copyValue(RuntimeValueInstanceId{999}).has_value());
  return true;
}

bool aggregateCopyFreshness() {
  RuntimeValueStore store;
  const auto nominal = int64Type; // the store never derives semantics
                                  // from type identity; no nominal mint
                                  // exists outside a TypeUniverse
  const auto x = store.mintScalar(int64Type, RuntimeScalarPayload::int64(1));
  const auto y = store.mintScalar(int64Type, RuntimeScalarPayload::int64(2));
  const auto parent = store.mintAggregate(nominal, {x, y});
  expect(parent.has_value());
  if (!parent)
    return false;
  const auto *aggregate = store.aggregate(*parent);
  expect(aggregate != nullptr && aggregate->children.size() == 2);
  expect(aggregate->children[0] == x && aggregate->children[1] == y);

  const auto copy = store.copyValue(*parent);
  expect(copy.has_value() && *copy != *parent); // fresh parent
  const auto *copied = store.aggregate(*copy);
  expect(copied != nullptr && copied->children.size() == 2);
  expect(copied->children[0] != x); // recursively fresh children
  expect(copied->children[1] != y);
  expect(store.scalar(copied->children[0])->int64Value == 1);
  expect(store.scalar(copied->children[1])->int64Value == 2);
  // Source graph untouched.
  expect(store.aggregate(*parent)->children[0] == x);
  const auto population = store.populationSnapshot();
  expect(population.totalMintedIdentities == 6);
  expect(population.retainedStoreEntries == 6);
  expect(population.retainedScalarEntries == 4);
  expect(population.retainedAggregateEntries == 2);
  expect(population.aggregateChildEdges == 4);
  return true;
}

bool nestedAggregateCopy() {
  RuntimeValueStore store;
  const auto nominal = int64Type;
  const auto leaf = store.mintScalar(int64Type, RuntimeScalarPayload::int64(7));
  const auto inner = store.mintAggregate(nominal, {leaf});
  expect(inner.has_value());
  if (!inner)
    return false;
  const auto outer = store.mintAggregate(nominal, {*inner});
  expect(outer.has_value());
  if (!outer)
    return false;
  const auto copy = store.copyValue(*outer);
  expect(copy.has_value() && *copy != *outer);
  const auto *outerCopy = store.aggregate(*copy);
  expect(outerCopy != nullptr && outerCopy->children.size() == 1);
  const auto *innerCopy = store.aggregate(outerCopy->children[0]);
  expect(innerCopy != nullptr && innerCopy != store.aggregate(*inner));
  expect(innerCopy->children[0] != leaf);
  expect(store.scalar(innerCopy->children[0])->int64Value == 7);
  return true;
}

// ---------------------------------------------------------------------
// RM-R2 live-store reclamation: the retirement authority erases dead
// production entries (recursively for exclusive aggregate trees), the
// store population tracks the LIVE working set instead of mint history,
// and monotonic ids are never reused.
// ---------------------------------------------------------------------

bool scalarRetirement() {
  RuntimeValueStore store;
  const auto a = store.mintScalar(int64Type, RuntimeScalarPayload::int64(42));
  expect(store.transitionOwnership(a, RuntimeValueOwnershipKind::Unpublished,
                                   RuntimeValueOwnershipKind::Slot));
  // Churn: 5000 mint/retire cycles keep the retained population bounded
  // by the live set while total minted grows with history.
  for (int i = 0; i < 5000; ++i) {
    const auto temp =
        store.mintScalar(int64Type, RuntimeScalarPayload::int64(i));
    expect(store.transitionOwnership(
        temp, RuntimeValueOwnershipKind::Unpublished,
        RuntimeValueOwnershipKind::Evaluator));
    expect(store.retireOwnedTree(temp, RuntimeValueOwnershipKind::Evaluator));
    expect(!store.contains(temp));
  }
  const auto population = store.populationSnapshot();
  expect(population.totalMintedIdentities == 5001);
  expect(population.retainedStoreEntries == 1); // only the slot value
  expect(population.highWaterRetainedStoreEntries == 2);
  expect(store.totalMintedIdentities() == 5001);
  expect(store.retireOwnedTree(a, RuntimeValueOwnershipKind::Slot));
  expect(store.populationSnapshot().retainedStoreEntries == 0);
  return true;
}

bool nestedAggregateRecursiveRetirement() {
  RuntimeValueStore store;
  const auto nominal = int64Type;
  const auto leaf = store.mintScalar(int64Type, RuntimeScalarPayload::int64(7));
  const auto inner = store.mintAggregate(nominal, {leaf});
  expect(inner.has_value());
  if (!inner)
    return false;
  const auto outer = store.mintAggregate(nominal, {*inner});
  expect(outer.has_value());
  if (!outer)
    return false;
  expect(store.transitionOwnership(*outer,
                                   RuntimeValueOwnershipKind::Unpublished,
                                   RuntimeValueOwnershipKind::Slot));
  // Retiring the parent recursively retires the exclusive child tree.
  expect(store.retireOwnedTree(*outer, RuntimeValueOwnershipKind::Slot));
  expect(!store.contains(*outer) && !store.contains(*inner) &&
         !store.contains(leaf));
  const auto population = store.populationSnapshot();
  expect(population.retainedStoreEntries == 0);
  expect(population.totalMintedIdentities == 3);
  expect(population.highWaterRetainedStoreEntries == 3);
  // A child can never outlive or be adopted past its parent edge:
  // the erased child id fails lookup and is never reused.
  expect(store.aggregate(*inner) == nullptr);
  const auto fresh = store.mintScalar(int64Type, RuntimeScalarPayload::int64(0));
  expect(fresh.value() == 4);
  return true;
}

// ---------------------------------------------------------------------
// ReferenceCleanupLedger: the semantic cleanup authority. Establish /
// transfer / retire with eager invariant enforcement; the impossible
// double-cleanup event is rejected as an engine-invariant violation.
// ---------------------------------------------------------------------

bool ledgerInvariants() {
  ReferenceCleanupLedger ledger;
  const RuntimeValueInstanceId value{1};
  expect(ledger.empty());
  expect(!ledger.establish(value, 3).has_value());
  expect(!ledger.empty() && ledger.activeCount() == 1);
  expect(ledger.find(value) != nullptr && ledger.find(value)->active);

  // Double establishment is impossible.
  expect(ledger.establish(value, 3).has_value());

  // Transfer requires the exact current carrier.
  expect(!ledger.transfer(value, 3, 4).has_value()); // correct carrier
  expect(ledger.transfer(value, 3, 5).has_value()); // stale carrier rejected
  expect(ledger.find(value)->carrierSlot == 4);
  expect(ledger.find(value)->transferCount == 1);

  // Retirement requires the exact current carrier.
  expect(ledger.retire(value, 3).has_value()); // wrong carrier
  expect(!ledger.retire(value, 4).has_value());
  expect(!ledger.find(value)->active);
  expect(ledger.activeCount() == 0);

  // The impossible double cleanup: a second retirement of the same
  // obligation must be rejected.
  expect(ledger.retire(value, 4).has_value());

  // Transfers after retirement are rejected too.
  expect(ledger.transfer(value, 4, 5).has_value());

  // Unknown obligations fail closed.
  expect(ledger.retire(RuntimeValueInstanceId{77}, 0).has_value());
  expect(ledger.transfer(RuntimeValueInstanceId{77}, 0, 1).has_value());
  return true;
}

bool ledgerMultiValue() {
  ReferenceCleanupLedger ledger;
  expect(!ledger.establish(RuntimeValueInstanceId{1}, 0).has_value());
  expect(!ledger.establish(RuntimeValueInstanceId{2}, 1).has_value());
  expect(ledger.activeCount() == 2);
  expect(!ledger.retire(RuntimeValueInstanceId{1}, 0).has_value());
  expect(ledger.activeCount() == 1);
  expect(ledger.find(RuntimeValueInstanceId{1}) != nullptr &&
         !ledger.find(RuntimeValueInstanceId{1})->active);
  expect(ledger.find(RuntimeValueInstanceId{2})->active);
  return true;
}

} // namespace

int main() {
  bool ok = true;
  ok &= scalarStore();
  ok &= aggregateCopyFreshness();
  ok &= nestedAggregateCopy();
  ok &= scalarRetirement();
  ok &= nestedAggregateRecursiveRetirement();
  ok &= ledgerInvariants();
  ok &= ledgerMultiValue();
  if (ok && failureCount == 0)
    std::cout << "REFERENCE_RUNTIME_VALUE_PASS assertions=" << assertionCount
              << "\n";
  else
    std::cout << "REFERENCE_RUNTIME_VALUE_FAIL assertions=" << assertionCount
              << " failures=" << failureCount << "\n";
  return ok && failureCount == 0 ? 0 : 1;
}
