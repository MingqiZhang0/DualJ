#ifndef DUALJ_SEMANTICS_AGGREGATEPUBLICATIONSEMANTICS_H
#define DUALJ_SEMANTICS_AGGREGATEPUBLICATIONSEMANTICS_H

#include "DualJ/Semantics/AggregateConstructionSemantics.h"
#include "DualJ/Semantics/AggregateValueSemantics.h"
#include "DualJ/Semantics/SemanticState.h"
#include "DualJ/Semantics/SemanticTypes.h"

#include <optional>
#include <span>
#include <vector>

namespace dualj::semantics {
namespace detail {

// ---------------------------------------------------------------------
// Phase 5B — whole-value publication of a completed construction
// (finalization barrier + atomic publication). Prevalidated detail
// kernels; the production authority boundary is
// dualj::source::SourceAggregatePublication.h, which derives schema
// and target TypeSemantics from the authoritative
// SourceProgramTypeContext and supplies only evaluator-owned
// coordinates (candidate mint, cleanup carrier, cleanup scope).
//
// The frozen 5B.2-R state machine implemented here:
//
//   Constructing
//     -> (all schema fields active)
//   FINALIZATION BARRIER
//     proposeAggregateFinalization
//       - propose the parent candidate (finalization-local mint)
//       - validate freshness against the CURRENT authoritative
//         registries (ValueRegistry + aggregate graph + already
//         published children + any other live identity)
//       - form the prospective aggregate graph with the frozen
//         formAggregateValue kernel
//       - validate the prospective complete publication (merged-view
//         graph well-formedness / type coherence / value coherence,
//         child-cleanup uniqueness, cleanup handoff legality)
//     -> CompleteUnpublished (validated, UNAPPLIED, finalization-local)
//   ATOMIC PUBLICATION
//     publishAggregateConstruction emits ONE all-or-none delta:
//       A. parent ValueRecord
//       B. AggregateValueRecord (exactly one, after all fields active)
//       C. parent-anchored AggregateChildCleanupObligations
//       D. retirement of the activated children's external
//          StagingId-carried obligations (re-anchoring handoff)
//       E. parent external CleanupObligation IFF the authoritative
//          TypeSemantics requires cleanup (carrier: evaluator-owned
//          synthetic non-lexical BindingId, NEVER the construction
//          StagingId)
//       F. (the caller publishes ValueLifetimeProvenance::localRoot)
//       G. CompleteUnpublished -> Published
//   No observer may see a partial delta: every gate is re-validated
//   against the current registries before the delta is emitted, and
//   the delta is applied as one block by the caller.
//
// Deferred parent identity (CF-R1) is preserved: during field
// evaluation/activation no parent identity exists; the candidate is
// NOT a reservation, NOT a ValueInstance, NOT registry-visible, and
// grants no authority. Parent V is born only when atomic publication
// commits. CompleteUnpublished is never collapsed into Published.
// ---------------------------------------------------------------------

// The validated, UNAPPLIED prospective publication (the
// CompleteUnpublished state). The parent candidate stays
// finalization-local; no registry has been touched.
struct AggregateFinalizationProposal {
  AggregateConstructionState state;      // phase == CompleteUnpublished
  ValueInstanceId parentCandidate;       // finalization-local only
  FormedAggregateValue prospectiveGraph; // prospective record + children
};

// FINALIZATION BARRIER: propose the parent candidate and validate the
// would-be complete publication. Rejects (std::nullopt, zero mutation)
// unless:
//   - phase == Constructing, no failure recorded;
//   - ALL schema fields are active (activations.size() ==
//     schema.size() — this is the all-fields-active barrier);
//   - the registries are well-formed and runtime-valid;
//   - the candidate is fresh: no collision with the current
//     ValueRegistry, no collision with any already-published child V
//     or any aggregate parent/child in the graph (isFreshValueInstanceId
//     + isFreshInAggregateGraph), and therefore not another
//     authoritative live identity;
//   - formAggregateValue (the frozen graph-formation primitive)
//     accepts the candidate + ordered child identities;
//   - the prospective complete world (current registries + parent
//     record + prospective graph record + prospective child
//     obligations) is aggregate-well-formed, type-coherent, and
//     ValueRecord-coherent;
//   - the cleanup handoff is legal: every cleanupCarried activation
//     owns its child's unique active external obligation under the
//     construction StagingId (the re-anchoring source), every
//     cleanup-free activation has no external obligation, and the
//     prospective parent-anchored obligations match the carried set
//     exactly.
// On success the returned state phase is CompleteUnpublished; nothing
// else changed.
[[nodiscard]] inline
std::optional<AggregateFinalizationProposal>
proposeAggregateFinalization(
    const AggregateConstructionState &state,
    std::span<const AggregateFieldSchema> schema,
    std::span<const ValueRecord> valueRegistry,
    std::span<const CleanupObligation> cleanupRegistry,
    std::span<const AggregateChildCleanupObligation> childObligations,
    std::span<const AggregateValueRecord> aggregateRegistry,
    ValueInstanceId parentCandidate) {
  if (state.phase != AggregateConstructionPhase::Constructing ||
      state.failure.has_value())
    return std::nullopt;
  if (state.activations.size() != schema.size())
    return std::nullopt; // FINALIZATION BARRIER: not all fields active
  if (!isValueRegistryWellFormed(valueRegistry) ||
      !isCleanupRegistryWellFormed(cleanupRegistry) ||
      !isAggregateChildCleanupRegistryWellFormed(childObligations) ||
      !isAggregateRegistryWellFormed(aggregateRegistry) ||
      !isAggregateRegistryTypeCoherent(aggregateRegistry) ||
      !isAggregateValueRegistryCoherent(valueRegistry, aggregateRegistry))
    return std::nullopt;

  // Freshness: the candidate must not collide with the current value
  // registry (which contains every already-published child V), the
  // existing aggregate graph, or any existing aggregate parent/child.
  if (!isFreshValueInstanceId(valueRegistry, parentCandidate) ||
      !isFreshInAggregateGraph(aggregateRegistry, parentCandidate))
    return std::nullopt;

  // Cleanup handoff legality (validated BEFORE any formation output is
  // considered): the construction domain must still own exactly the
  // obligations its activations claim, under its own StagingId.
  for (const auto &activation : state.activations) {
    std::size_t obligationCount = 0;
    bool ownedByStaging = false;
    for (const auto &obligation : cleanupRegistry) {
      if (obligation.value != activation.child)
        continue;
      ++obligationCount;
      if (activation.cleanupCarried && obligation.active &&
          std::holds_alternative<StagingId>(obligation.carrier) &&
          std::get<StagingId>(obligation.carrier) == state.staging)
        ownedByStaging = true;
    }
    if (activation.cleanupCarried) {
      if (obligationCount != 1 || !ownedByStaging)
        return std::nullopt; // malformed cleanup handoff
    } else if (obligationCount != 0) {
      return std::nullopt; // contradictory obligation on a cleanup-free
                           // child
    }
  }

  // Frozen graph formation over the finalization-local candidate.
  std::vector<ValueInstanceId> children;
  children.reserve(state.activations.size());
  for (const auto &activation : state.activations)
    children.push_back(activation.child);
  const auto formed = formAggregateValue(schema, state.targetType,
                                         parentCandidate, children);
  if (!formed.has_value())
    return std::nullopt; // graph formation rejection

  // Prospective complete publication: apply the would-be deltas to
  // views and validate the whole world. No registry is mutated.
  std::vector<ValueRecord> valuesView(valueRegistry.begin(),
                                      valueRegistry.end());
  valuesView.push_back(ValueRecord{parentCandidate, state.targetType,
                                   std::nullopt});
  std::vector<AggregateValueRecord> graphView(aggregateRegistry.begin(),
                                              aggregateRegistry.end());
  graphView.push_back(formed->record);
  std::vector<AggregateChildCleanupObligation> childView(
      childObligations.begin(), childObligations.end());
  childView.insert(childView.end(), formed->childObligations.begin(),
                   formed->childObligations.end());
  if (!isValueRegistryWellFormed(valuesView) ||
      !isAggregateRegistryWellFormed(graphView) ||
      !isAggregateRegistryTypeCoherent(graphView) ||
      !isAggregateValueRegistryCoherent(valuesView, graphView) ||
      !isAggregateChildCleanupRegistryWellFormed(childView))
    return std::nullopt; // prospective registry coherence rejection

  // The prospective parent-anchored obligations must match the carried
  // activation set exactly (defensive: they are derived from the same
  // authoritative schema).
  std::size_t expectedCarried = 0;
  for (const auto &activation : state.activations)
    if (activation.cleanupCarried)
      ++expectedCarried;
  if (formed->childObligations.size() != expectedCarried)
    return std::nullopt;
  for (const auto &obligation : formed->childObligations) {
    bool matchesActivation = false;
    for (const auto &activation : state.activations)
      if (activation.cleanupCarried &&
          activation.child == obligation.child) {
        matchesActivation = true;
        break;
      }
    if (!matchesActivation || !obligation.active ||
        obligation.parent != parentCandidate)
      return std::nullopt;
  }

  AggregateConstructionState completeUnpublished = state;
  completeUnpublished.phase =
      AggregateConstructionPhase::CompleteUnpublished;
  return AggregateFinalizationProposal{completeUnpublished, parentCandidate,
                                       *formed};
}

// ATOMIC PUBLICATION: the single all-or-none delta of the complete
// publication. The caller applies every member as one block; on
// std::nullopt NOTHING may be applied. Gates:
//   - proposal state phase == CompleteUnpublished (never Constructing,
//     never a second publication after Published);
//   - registries still well-formed and runtime-valid;
//   - the candidate is STILL fresh against the current authoritative
//     registries (re-validated here, inside the barrier);
//   - the cleanup handoff is still legal (same checks as the
//     proposal: unique StagingId-carried obligation per carried child,
//     zero obligations for cleanup-free children);
//   - the prospective complete world is still coherent.
// Emitted:
//   - parentRecord: the parent's authoritative ValueRecord;
//   - graphRecord: the ONE aggregate graph record for the parent;
//   - childObligations: the parent-anchored obligations (replacing the
//     discharged external child obligations — re-anchoring, no
//     duplicated child cleanup authority);
//   - retiredStagingObligations: the activated children's external
//     obligations, retired exactly once (active = false, carrier
//     preserved as construction evidence);
//   - parentExternalCleanup: IFF targetSemantics.requiresCleanup —
//     exactly one active external obligation carried by
//     parentCleanupCarrier (the evaluator-owned synthetic carrier,
//     NEVER the construction StagingId); otherwise absent and no
//     obligation for the parent may exist.
// The returned state phase is Published.
struct AggregatePublicationDelta {
  AggregateConstructionState state; // phase == Published
  ValueRecord parentRecord;
  AggregateValueRecord graphRecord;
  std::vector<AggregateChildCleanupObligation> childObligations;
  std::vector<CleanupObligation> retiredStagingObligations;
  std::optional<CleanupObligation> parentExternalCleanup;
};

[[nodiscard]] inline
std::optional<AggregatePublicationDelta>
publishAggregateConstruction(
    std::span<const ValueRecord> valueRegistry,
    std::span<const CleanupObligation> cleanupRegistry,
    std::span<const AggregateChildCleanupObligation> childObligations,
    std::span<const AggregateValueRecord> aggregateRegistry,
    const AggregateFinalizationProposal &proposal,
    BindingId parentCleanupCarrier, CleanupScopeId parentScope,
    TypeSemantics targetSemantics) {
  if (proposal.state.phase != AggregateConstructionPhase::CompleteUnpublished)
    return std::nullopt;
  if (proposal.state.failure.has_value())
    return std::nullopt;
  if (!isValueRegistryWellFormed(valueRegistry) ||
      !isCleanupRegistryWellFormed(cleanupRegistry) ||
      !isAggregateChildCleanupRegistryWellFormed(childObligations) ||
      !isAggregateRegistryWellFormed(aggregateRegistry) ||
      !isAggregateRegistryTypeCoherent(aggregateRegistry) ||
      !isAggregateValueRegistryCoherent(valueRegistry, aggregateRegistry))
    return std::nullopt;

  // The finalization barrier is still holding: re-validate freshness
  // against the CURRENT authoritative registries.
  if (!isFreshValueInstanceId(valueRegistry,
                              proposal.parentCandidate) ||
      !isFreshInAggregateGraph(aggregateRegistry,
                               proposal.parentCandidate))
    return std::nullopt;

  // Re-validate the cleanup handoff against the CURRENT registry and
  // collect the exact retirement delta for the re-anchoring.
  std::vector<CleanupObligation> retired;
  for (const auto &activation : proposal.state.activations) {
    std::size_t obligationCount = 0;
    const CleanupObligation *carried = nullptr;
    for (const auto &obligation : cleanupRegistry) {
      if (obligation.value != activation.child)
        continue;
      ++obligationCount;
      if (activation.cleanupCarried && obligation.active &&
          std::holds_alternative<StagingId>(obligation.carrier) &&
          std::get<StagingId>(obligation.carrier) ==
              proposal.state.staging)
        carried = &obligation;
    }
    if (activation.cleanupCarried) {
      if (obligationCount != 1 || carried == nullptr)
        return std::nullopt; // malformed cleanup handoff
      retired.push_back(CleanupObligation{carried->value, carried->scope,
                                          carried->carrier, false});
    } else if (obligationCount != 0) {
      return std::nullopt;
    }
  }

  // Prospective complete world re-validation (the serialized evaluator
  // premise means the registries are unchanged since the proposal; the
  // check is re-run so a rejected delta provably publishes a coherent
  // world).
  std::vector<ValueRecord> valuesView(valueRegistry.begin(),
                                      valueRegistry.end());
  valuesView.push_back(ValueRecord{proposal.parentCandidate,
                                   proposal.state.targetType,
                                   std::nullopt});
  std::vector<AggregateValueRecord> graphView(aggregateRegistry.begin(),
                                              aggregateRegistry.end());
  graphView.push_back(proposal.prospectiveGraph.record);
  std::vector<AggregateChildCleanupObligation> childView(
      childObligations.begin(), childObligations.end());
  childView.insert(childView.end(),
                   proposal.prospectiveGraph.childObligations.begin(),
                   proposal.prospectiveGraph.childObligations.end());
  if (!isValueRegistryWellFormed(valuesView) ||
      !isAggregateRegistryWellFormed(graphView) ||
      !isAggregateRegistryTypeCoherent(graphView) ||
      !isAggregateValueRegistryCoherent(valuesView, graphView) ||
      !isAggregateChildCleanupRegistryWellFormed(childView))
    return std::nullopt;

  // Parent external cleanup: exactly one obligation IFF the
  // authoritative TypeSemantics requires cleanup. Never invented for
  // cleanup-free nominals; never carried by the construction StagingId.
  std::optional<CleanupObligation> parentExternal;
  if (targetSemantics.requiresCleanup) {
    parentExternal = CleanupObligation{proposal.parentCandidate,
                                       parentScope,
                                       parentCleanupCarrier, true};
  } else {
    for (const auto &obligation : cleanupRegistry)
      if (obligation.value == proposal.parentCandidate)
        return std::nullopt; // fake pre-existing obligation (unreachable
                             // for a fresh candidate; fail closed)
  }

  AggregateConstructionState published = proposal.state;
  published.phase = AggregateConstructionPhase::Published;
  return AggregatePublicationDelta{
      published,
      ValueRecord{proposal.parentCandidate, proposal.state.targetType,
                  std::nullopt},
      proposal.prospectiveGraph.record,
      proposal.prospectiveGraph.childObligations,
      std::move(retired),
      parentExternal,
  };
}

} // namespace detail
} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_AGGREGATEPUBLICATIONSEMANTICS_H
