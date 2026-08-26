#ifndef DUALJ_SOURCE_SOURCERESULTINSTANTIATION_H
#define DUALJ_SOURCE_SOURCERESULTINSTANTIATION_H

#include "DualJ/Source/SourceAggregateSemantics.h"
#include "DualJ/Tool/PerfDetail.h"

#include <cstddef>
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
  // F7-3I2 second-level prepare attribution (opt-in; disabled = one
  // branch per region). Timers/counters only; the gates below keep their
  // exact short-circuit semantics.
  std::optional<std::vector<semantics::AggregateFieldSchema>> schema;
  {
    tool::PerfDetail::Timer schemaTimer(
        tool::PerfDetail::aggregateSchemaDeriveNs);
    schema = deriveAuthoritativeAggregateSchema(context, type);
  }
  if (!schema.has_value())
    return std::nullopt; // topology authority unavailable

  const auto parent = mintFreshValue();
  bool parentFresh = tool::PerfDetail::timeBool(
      tool::PerfDetail::aggregateFreshnessValueNs, [&] {
        tool::PerfDetail::count(
            tool::PerfDetail::aggregateFreshnessValueCalls, 1);
        tool::PerfDetail::count(
            tool::PerfDetail::aggregateFreshnessValueRecordsExamined,
            valueRegistry.size());
        return semantics::isFreshValueInstanceId(valueRegistry, parent);
      });
  if (parentFresh)
    parentFresh = tool::PerfDetail::timeBool(
        tool::PerfDetail::aggregateFreshnessGraphNs, [&] {
          tool::PerfDetail::count(
              tool::PerfDetail::aggregateFreshnessGraphCalls, 1);
          tool::PerfDetail::count(
              tool::PerfDetail::aggregateFreshnessGraphRecordsExamined,
              aggregateRegistry.size());
          return semantics::detail::isFreshInAggregateGraph(
              aggregateRegistry, parent);
        });
  if (!parentFresh)
    return std::nullopt;
  tool::PerfDetail::count(tool::PerfDetail::aggregateMintedDedupExamined,
                          minted.size());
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
      bool childFresh = tool::PerfDetail::timeBool(
          tool::PerfDetail::aggregateFreshnessValueNs, [&] {
            tool::PerfDetail::count(
                tool::PerfDetail::aggregateFreshnessValueCalls, 1);
            tool::PerfDetail::count(
                tool::PerfDetail::aggregateFreshnessValueRecordsExamined,
                valueRegistry.size());
            return semantics::isFreshValueInstanceId(valueRegistry, child);
          });
      if (childFresh)
        childFresh = tool::PerfDetail::timeBool(
            tool::PerfDetail::aggregateFreshnessGraphNs, [&] {
              tool::PerfDetail::count(
                  tool::PerfDetail::aggregateFreshnessGraphCalls, 1);
              tool::PerfDetail::count(
                  tool::PerfDetail::aggregateFreshnessGraphRecordsExamined,
                  aggregateRegistry.size());
              return semantics::detail::isFreshInAggregateGraph(
                  aggregateRegistry, child);
            });
      if (!childFresh)
        return std::nullopt;
      tool::PerfDetail::count(
          tool::PerfDetail::aggregateMintedDedupExamined, minted.size());
      for (const auto existing : minted)
        if (existing == child)
          return std::nullopt;
      minted.push_back(child);
      children.push_back(child);
    }
  }

  std::optional<semantics::detail::FormedAggregateValue> formed;
  {
    tool::PerfDetail::Timer formationTimer(
        tool::PerfDetail::aggregateFormationNs);
    formed = formAggregateValue(context, type, parent, children);
  }
  if (!formed.has_value())
    return std::nullopt;

  // Record the fresh identities exactly once GLOBALLY (a nested
  // intermediate appears both as a parent of its own record and as a
  // child of its owner record).
  const auto emitValueRecord =
      [&createdValues, &emitted](semantics::ValueInstanceId value,
                                 semantics::SemanticType valueType) {
        // Counter note: scan-length upper bound -- a duplicate nested
        // identity exits this loop early on the success path.
        tool::PerfDetail::count(
            tool::PerfDetail::aggregateEmittedDedupExamined,
            emitted.size());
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

  // F7-3I2 attribution instrumentation (opt-in via DUALJ_PERF_DETAIL).
  // Disabled: one predictable branch per region, no clock reads, no
  // output, behavior identical to F7-3I1. Enabled: region timers and
  // source-level work counters aggregate process-wide. The validator
  // chain below keeps its exact short-circuit semantics: each validator
  // is evaluated only when every earlier validator accepted, so a
  // validator that production would skip is never timed (nor executed).
  tool::PerfDetail::Timer totalTimer(
      tool::PerfDetail::aggregateInstantiationTotalNs);
  // F7-4R0: the same totals routed by the current analysis pass
  // (contract formation vs result production; the double analysis).
  tool::PerfDetail::PassTimer passTotalTimer(
      tool::PerfDetail::aggregateContractInstantiationNs,
      tool::PerfDetail::aggregateProductionInstantiationNs,
      tool::PerfDetail::aggregateOtherInstantiationNs);
  tool::PerfDetail::count(tool::PerfDetail::aggregateInstantiationCalls, 1);
  tool::PerfDetail::countPass(
      tool::PerfDetail::aggregateContractInstantiationCalls,
      tool::PerfDetail::aggregateProductionInstantiationCalls,
      tool::PerfDetail::aggregateOtherInstantiationCalls, 1);

  std::vector<semantics::ValueRecord> createdValues;
  std::vector<semantics::AggregateValueRecord> createdRecords;
  std::vector<semantics::AggregateChildCleanupObligation>
      createdChildObligations;
  std::vector<semantics::ValueInstanceId> minted;
  std::vector<semantics::ValueInstanceId> emitted;
  std::optional<semantics::detail::FormedAggregateValue> formed;
  {
    // Prepare phase: recursive delta construction including the mint
    // freshness gates (QV3-07), minted/emitted dedup (QV3-08), and the
    // per-level formation/schema gates (QV3-09).
    tool::PerfDetail::Timer prepareTimer(tool::PerfDetail::aggregatePrepareNs);
    formed = detail::instantiateAggregate(
        context, type, mintFreshValue, valueRegistry, aggregateRegistry,
        createdValues, createdRecords, createdChildObligations, minted,
        emitted);
  }
  if (!formed.has_value())
    return std::nullopt;
  tool::PerfDetail::count(tool::PerfDetail::aggregateMintedIdentities,
                          minted.size());

  // Prospective complete world: validate the merged registries before
  // any observer may see the delta. The three deep copies (QV3-10) are
  // timed separately from the validators.
  std::vector<semantics::ValueRecord> valuesView;
  std::vector<semantics::AggregateValueRecord> graphView;
  std::vector<semantics::AggregateChildCleanupObligation> childView;
  {
    tool::PerfDetail::Timer copyTimer(
        tool::PerfDetail::aggregateProspectiveCopyNs);
    valuesView.assign(valueRegistry.begin(), valueRegistry.end());
    valuesView.insert(valuesView.end(), createdValues.begin(),
                      createdValues.end());
    graphView.assign(aggregateRegistry.begin(), aggregateRegistry.end());
    graphView.insert(graphView.end(), createdRecords.begin(),
                     createdRecords.end());
    childView.assign(childObligations.begin(), childObligations.end());
    childView.insert(childView.end(), createdChildObligations.begin(),
                     createdChildObligations.end());
  }
  // F7-3I3: build the shared ephemeral validation scratch ONCE for this
  // prospective world (derived ordering/lookup data only -- no validity
  // facts), then run the scratch-aware QV3-01..QV3-04 over it. QV3-05
  // (noise floor) and QV3-06 (out of I3 scope) keep their ordinary
  // standalone calls. The scratch dies with this scope; the prospective
  // views it points into are never mutated after construction.
  std::size_t childEdgeCount = 0;
  semantics::detail::AggregateValidationScratch scratch;
  {
    tool::PerfDetail::Timer scratchTimer(
        tool::PerfDetail::aggregateScratchBuildNs);
    scratch = semantics::detail::buildAggregateValidationScratch(
        valuesView, graphView);
  }
  if (tool::PerfDetail::enabled()) {
    for (const auto &record : graphView)
      childEdgeCount += record.children.size();
    tool::PerfDetail::aggregateValueRecordsCopied += valuesView.size();
    tool::PerfDetail::aggregateGraphRecordsCopied += graphView.size();
    tool::PerfDetail::aggregateChildEdgesCopied += childEdgeCount;
    tool::PerfDetail::aggregateCleanupObligationsCopied += childView.size();
    tool::PerfDetail::aggregateScratchValueEntries +=
        scratch.valueIndex.size();
    tool::PerfDetail::aggregateScratchParentEntries +=
        scratch.parentIndex.size();
    tool::PerfDetail::aggregateScratchChildOwnerEntries +=
        scratch.childOwnerIndex.size();
  }

  // Short-circuit conjunction, one timed evaluation per validator.
  bool valid = tool::PerfDetail::timeBool(
      tool::PerfDetail::aggregateQv01Ns,
      [&] { return semantics::detail::isValueRegistryWellFormed(scratch); });
  if (valid)
    valid = tool::PerfDetail::timeBool(
        tool::PerfDetail::aggregateQv02Ns, [&] {
          return semantics::detail::isAggregateRegistryWellFormed(graphView,
                                                                  scratch);
        });
  if (valid)
    valid = tool::PerfDetail::timeBool(
        tool::PerfDetail::aggregateQv03Ns, [&] {
          tool::PerfDetail::count(tool::PerfDetail::aggregateQv03Lookups,
                                  childEdgeCount);
          return semantics::detail::isAggregateRegistryTypeCoherent(
              graphView, scratch);
        });
  if (valid)
    valid = tool::PerfDetail::timeBool(
        tool::PerfDetail::aggregateQv04Ns, [&] {
          tool::PerfDetail::count(tool::PerfDetail::aggregateQv04Lookups,
                                  graphView.size() + childEdgeCount);
          return semantics::detail::isAggregateValueRegistryCoherent(
              graphView, scratch);
        });
  if (valid)
    valid = tool::PerfDetail::timeBool(
        tool::PerfDetail::aggregateQv05Ns, [&] {
          tool::PerfDetail::count(tool::PerfDetail::aggregateQv05IdsSorted,
                                  childView.size());
          return semantics::isAggregateChildCleanupRegistryWellFormed(
              childView);
        });
  if (valid)
    valid = tool::PerfDetail::timeBool(
        tool::PerfDetail::aggregateQv06Ns, [&] {
          tool::PerfDetail::count(
              tool::PerfDetail::aggregateQv06RecordsExamined,
              graphView.size());
          // Approximation: on success QV3-06 compares every child edge
          // against the authoritative schema positionally.
          tool::PerfDetail::count(tool::PerfDetail::aggregateQv06FieldsCompared,
                                  childEdgeCount);
          return isAggregateRegistryAuthoritativelyConsistent(context,
                                                              graphView);
        });
  if (!valid)
    return std::nullopt;

  return SourceResultInstantiationDelta{formed->record.value,
                                        std::move(createdValues),
                                        std::move(createdRecords),
                                        std::move(createdChildObligations)};
}

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCERESULTINSTANTIATION_H
