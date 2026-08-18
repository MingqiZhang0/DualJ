#ifndef DUALJ_SOURCE_SOURCEAGGREGATEPUBLICATION_H
#define DUALJ_SOURCE_SOURCEAGGREGATEPUBLICATION_H

#include "DualJ/Semantics/AggregatePublicationSemantics.h"
#include "DualJ/Source/SourceAggregateSemantics.h"

#include <optional>
#include <span>

namespace dualj::source {

// ---------------------------------------------------------------------
// Phase 5B — L1 production authority boundary for whole-value
// publication of a completed construction.
//
// The frozen coupling law holds here too: a caller can NEVER separately
// assert a field schema, a TypeSemantics, a target nominal, or a
// cleanup requirement. Everything semantic is DERIVED from the
// authoritative SourceProgramTypeContext; the only caller-supplied
// coordinates are evaluator-owned identity carriers (the finalization
// candidate mint, the synthetic temporary BindingId, the frame cleanup
// scope) — never a destination Binding, never a plan, never a caller
// flow point or staging.
//
// The two operations map 1:1 onto the frozen 5B.2-R state machine:
//
//   proposeAggregateFinalization  — FINALIZATION BARRIER ->
//                                   CompleteUnpublished
//   publishAggregateConstruction  — ATOMIC PUBLICATION -> Published
//
// CompleteUnpublished is NOT registry-visible: no authoritative parent
// ValueRecord, no public parent ValueInstance, no ordinary TypedValue
// exists until publishAggregateConstruction returns a delta AND the
// caller applies it as one block.
// ---------------------------------------------------------------------

// Production finalization proposal: derives the authoritative schema,
// verifies the existing graph against authority, then runs the
// prevalidated detail kernel. Returns std::nullopt (zero mutation) on
// any authority gap, freshness collision, graph-formation rejection,
// prospective-coherence rejection, or malformed cleanup handoff.
[[nodiscard]] inline
std::optional<
    semantics::detail::AggregateFinalizationProposal>
proposeAggregateFinalization(
    const SourceProgramTypeContext &context,
    std::span<const semantics::ValueRecord> valueRegistry,
    std::span<const semantics::CleanupObligation> cleanupRegistry,
    std::span<const semantics::AggregateChildCleanupObligation>
        childObligations,
    std::span<const semantics::AggregateValueRecord> aggregateRegistry,
    const semantics::AggregateConstructionState &state,
    semantics::ValueInstanceId parentCandidate) {
  const auto schema =
      deriveAuthoritativeAggregateSchema(context, state.targetType);
  if (!schema.has_value())
    return std::nullopt;
  if (!isAggregateRegistryAuthoritativelyConsistent(context,
                                                    aggregateRegistry))
    return std::nullopt;
  return semantics::detail::proposeAggregateFinalization(
      state, *schema, valueRegistry, cleanupRegistry, childObligations,
      aggregateRegistry, parentCandidate);
}

// Production atomic publication: derives the target TypeSemantics from
// authority, verifies the existing graph against authority AND the
// proposal's prospective record against the authoritative schema, then
// runs the prevalidated detail kernel. The parent external
// CleanupObligation exists IFF the authoritative TypeSemantics
// requires cleanup; parentCleanupCarrier is the evaluator-owned
// synthetic non-lexical BindingId, never the construction StagingId.
// No destination Binding, no parent ValueInstanceId, no staging, no
// plan exists on this path.
[[nodiscard]] inline
std::optional<semantics::detail::AggregatePublicationDelta>
publishAggregateConstruction(
    const SourceProgramTypeContext &context,
    std::span<const semantics::ValueRecord> valueRegistry,
    std::span<const semantics::CleanupObligation> cleanupRegistry,
    std::span<const semantics::AggregateChildCleanupObligation>
        childObligations,
    std::span<const semantics::AggregateValueRecord> aggregateRegistry,
    const semantics::detail::AggregateFinalizationProposal &proposal,
    semantics::BindingId parentCleanupCarrier,
    semantics::CleanupScopeId parentScope) {
  const auto targetSemantics =
      context.typeSemantics(proposal.state.targetType);
  if (!targetSemantics.has_value())
    return std::nullopt;
  if (!isAggregateRegistryAuthoritativelyConsistent(context,
                                                    aggregateRegistry))
    return std::nullopt;
  // The prospective graph record must agree with the authoritative
  // schema of its own type (same count, same FieldIds in order, same
  // field types/semantics).
  const auto schema =
      deriveAuthoritativeAggregateSchema(context,
                                         proposal.state.targetType);
  if (!schema.has_value() ||
      schema->size() !=
          proposal.prospectiveGraph.record.children.size())
    return std::nullopt;
  for (std::size_t i = 0; i < schema->size(); ++i) {
    const auto &expected = (*schema)[i];
    const auto &actual = proposal.prospectiveGraph.record.children[i];
    if (actual.field != expected.field ||
        actual.type != expected.type ||
        actual.semantics != expected.semantics)
      return std::nullopt;
  }
  if (proposal.prospectiveGraph.record.type != proposal.state.targetType ||
      proposal.prospectiveGraph.record.value !=
          proposal.parentCandidate)
    return std::nullopt;
  return semantics::detail::publishAggregateConstruction(
      valueRegistry, cleanupRegistry, childObligations, aggregateRegistry,
      proposal, parentCleanupCarrier, parentScope, *targetSemantics);
}

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCEAGGREGATEPUBLICATION_H
