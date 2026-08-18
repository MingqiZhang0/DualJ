#ifndef DUALJ_SOURCE_SOURCERESULTINSTANTIATION_H
#define DUALJ_SOURCE_SOURCERESULTINSTANTIATION_H

#include "DualJ/Source/SourceAggregateSemantics.h"

#include <optional>
#include <span>
#include <vector>

namespace dualj::source {

// ---------------------------------------------------------------------
// Struct v0 Closure S3 — generic SemanticallyIndependent call-result
// instantiation.
//
// Frozen S3-R1 law: Instantiate is a DISTINCT operation from Copy and
// Move. For a validated call result (Owned + SemanticallyIndependent +
// valid result SemanticType), the caller creates a FRESH caller-side
// semantic value; no callee concrete ValueInstance crosses the
// callable-summary boundary. The callee's analysis witnesses
// (concreteValue / finalAggregateGraph) are never reused — they are
// not Copy sources, Move sources, or caller identities.
//
// Authority split:
//   A. existence/instantiation authority = the validated callable
//      application (the CALLER of this kernel checks Owned +
//      SemanticallyIndependent before invoking it);
//   B. topology authority = the authoritative SourceProgramTypeContext
//      (nominal descriptor, FieldIds, child SemanticTypes,
//      TypeSemantics). The type schema defines the topology of an
//      already-authorized fresh abstract value — the schema alone is
//      never permission to fabricate a value.
//
// The kernel builds the complete recursive aggregate topology atomically
// with freshly minted identities and returns a pure delta:
//   - fresh parent + recursively fresh children;
//   - ValueRecords for every fresh identity (exactly once each);
//   - AggregateValueRecords via the frozen formAggregateValue primitive;
//   - parent-anchored child cleanup obligations (from the same frozen
//     primitive — children never carry external OwnerCarriers);
//   - NO external parent cleanup obligation here: the caller creates it
//     with its own synthetic carrier iff the authoritative
//     TypeSemantics requires cleanup.
// On any failure the returned optional is empty and NOTHING was
// published (all-or-none). The caller commits the delta as one block.
// ---------------------------------------------------------------------

struct SourceResultInstantiationDelta {
  semantics::ValueInstanceId resultValue;
  std::vector<semantics::ValueRecord> createdValues;
  std::vector<semantics::AggregateValueRecord> createdRecords;
  std::vector<semantics::AggregateChildCleanupObligation>
      createdChildObligations;
};

namespace detail {

// Recursive instantiation of one aggregate-typed value. MintFreshValue
// supplies a fresh ValueInstanceId per identity; every minted identity
// is validated fresh against the current registries AND the already
// minted set.
template <typename MintFreshValue>
[[nodiscard]] std::optional<semantics::detail::FormedAggregateValue>
instantiateAggregate(
    const SourceProgramTypeContext &context,
    semantics::SemanticType type, MintFreshValue &&mintFreshValue,
    std::span<const semantics::ValueRecord> valueRegistry,
    std::span<const semantics::AggregateValueRecord> aggregateRegistry,
    std::vector<semantics::ValueRecord> &createdValues,
    std::vector<semantics::AggregateValueRecord> &createdRecords,
    std::vector<semantics::AggregateChildCleanupObligation>
        &createdChildObligations,
    std::vector<semantics::ValueInstanceId> &minted,
    std::vector<semantics::ValueInstanceId> &emitted) {
  const auto schema = deriveAuthoritativeAggregateSchema(context, type);
  if (!schema.has_value())
    return std::nullopt; // topology authority unavailable

  const auto parent = mintFreshValue();
  if (!semantics::isFreshValueInstanceId(valueRegistry, parent) ||
      !semantics::detail::isFreshInAggregateGraph(aggregateRegistry, parent))
    return std::nullopt;
  for (const auto existing : minted)
    if (existing == parent)
      return std::nullopt;
  minted.push_back(parent);

  std::vector<semantics::ValueInstanceId> children;
  children.reserve(schema->size());
  for (const auto &field : *schema) {
    if (field.type.asNominal().has_value()) {
      const auto nested = instantiateAggregate(
          context, field.type, mintFreshValue, valueRegistry,
          aggregateRegistry, createdValues, createdRecords,
          createdChildObligations, minted, emitted);
      if (!nested.has_value())
        return std::nullopt;
      children.push_back(nested->record.value);
    } else {
      const auto child = mintFreshValue();
      if (!semantics::isFreshValueInstanceId(valueRegistry, child) ||
          !semantics::detail::isFreshInAggregateGraph(aggregateRegistry,
                                                      child))
        return std::nullopt;
      for (const auto existing : minted)
        if (existing == child)
          return std::nullopt;
      minted.push_back(child);
      children.push_back(child);
    }
  }

  const auto formed =
      formAggregateValue(context, type, parent, children);
  if (!formed.has_value())
    return std::nullopt;

  // Record the fresh identities exactly once GLOBALLY (a nested
  // intermediate appears both as a parent of its own record and as a
  // child of its owner record).
  const auto emitValueRecord =
      [&createdValues, &emitted](semantics::ValueInstanceId value,
                                 semantics::SemanticType valueType) {
        for (const auto existing : emitted)
          if (existing == value)
            return;
        emitted.push_back(value);
        createdValues.push_back(
            semantics::ValueRecord{value, valueType, std::nullopt});
      };
  emitValueRecord(formed->record.value, formed->record.type);
  for (const auto &child : formed->record.children)
    emitValueRecord(child.value, child.type);

  createdRecords.push_back(formed->record);
  for (const auto &obligation : formed->childObligations)
    createdChildObligations.push_back(obligation);
  return formed;
}

} // namespace detail

// Production entry: instantiate ONE fresh aggregate-typed semantic value
// of the given nominal type. The caller has ALREADY validated the
// callable result application (Owned + SemanticallyIndependent). The
// returned delta is all-or-none; merged-world coherence (well-formedness,
// type coherence, ValueRecord coherence, authoritative consistency,
// child-cleanup uniqueness) is validated inside before anything is
// returned.
template <typename MintFreshValue>
[[nodiscard]] std::optional<SourceResultInstantiationDelta>
instantiateAggregateResultValue(
    const SourceProgramTypeContext &context,
    std::span<const semantics::ValueRecord> valueRegistry,
    std::span<const semantics::AggregateValueRecord> aggregateRegistry,
    std::span<const semantics::AggregateChildCleanupObligation>
        childObligations,
    semantics::SemanticType type, MintFreshValue &&mintFreshValue) {
  if (!type.asNominal().has_value())
    return std::nullopt;

  std::vector<semantics::ValueRecord> createdValues;
  std::vector<semantics::AggregateValueRecord> createdRecords;
  std::vector<semantics::AggregateChildCleanupObligation>
      createdChildObligations;
  std::vector<semantics::ValueInstanceId> minted;
  std::vector<semantics::ValueInstanceId> emitted;
  const auto formed = detail::instantiateAggregate(
      context, type, mintFreshValue, valueRegistry, aggregateRegistry,
      createdValues, createdRecords, createdChildObligations, minted,
      emitted);
  if (!formed.has_value())
    return std::nullopt;

  // Prospective complete world: validate the merged registries before
  // any observer may see the delta.
  std::vector<semantics::ValueRecord> valuesView(valueRegistry.begin(),
                                                 valueRegistry.end());
  valuesView.insert(valuesView.end(), createdValues.begin(),
                    createdValues.end());
  std::vector<semantics::AggregateValueRecord> graphView(
      aggregateRegistry.begin(), aggregateRegistry.end());
  graphView.insert(graphView.end(), createdRecords.begin(),
                   createdRecords.end());
  std::vector<semantics::AggregateChildCleanupObligation> childView(
      childObligations.begin(), childObligations.end());
  childView.insert(childView.end(), createdChildObligations.begin(),
                   createdChildObligations.end());
  if (!semantics::isValueRegistryWellFormed(valuesView) ||
      !semantics::isAggregateRegistryWellFormed(graphView) ||
      !semantics::isAggregateRegistryTypeCoherent(graphView) ||
      !semantics::isAggregateValueRegistryCoherent(valuesView, graphView) ||
      !semantics::isAggregateChildCleanupRegistryWellFormed(childView) ||
      !isAggregateRegistryAuthoritativelyConsistent(context, graphView))
    return std::nullopt;

  return SourceResultInstantiationDelta{formed->record.value,
                                        std::move(createdValues),
                                        std::move(createdRecords),
                                        std::move(createdChildObligations)};
}

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCERESULTINSTANTIATION_H
