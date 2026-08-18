#ifndef DUALJ_SEMANTICS_AGGREGATECONSTRUCTIONSEMANTICS_H
#define DUALJ_SEMANTICS_AGGREGATECONSTRUCTIONSEMANTICS_H

#include "DualJ/Semantics/AggregateValueSemantics.h"
#include "DualJ/Semantics/SemanticState.h"
#include "DualJ/Semantics/SemanticTypes.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace dualj::semantics {

// ---------------------------------------------------------------------
// Struct v0 aggregate construction — Phase 5A: construction state, field
// activation, cleanup-carrier transfer into the construction StagingId,
// and reverse failure cleanup.
//
// Frozen research input:
//   docs/DUALJ_STRUCT_CONSTRUCTION_FAILURE_RESEARCH.md (PASS /
//   ARCHITECTURE CLOSED, CF-R1 Deferred Parent Identity CLOSED).
//
// The frozen model embodied here:
//   - During Constructing there is NO parent ValueInstanceId, NO parent
//     candidate, NO parent ValueRecord, NO AggregateValueRecord for the
//     new aggregate, and NO destination Binding. Parent identity belongs
//     exclusively to the deferred Phase 5B finalization/publication.
//   - Construction-private state is minimal: phase, target nominal
//     SemanticType, construction StagingId, ordered activation list.
//     No reservation record, no registry cache, no schema cache, no
//     detached TypeSemantics, no layout data.
//   - Phase 5A does NOT evaluate field RHS expressions. It ADOPTS an
//     already-produced, already-published child ValueInstance whose
//     authoritative ValueRecord exists (the CF-R1 child publication
//     precondition). Copy/Move/Consume selection for initial
//     installation is the producing evaluator's responsibility, not
//     this layer's.
//   - Activation is the single auditable ownership point: a
//     cleanup-requiring child's unique active external CleanupObligation
//     is re-carried to the construction StagingId; only after that
//     transfer succeeds is the activation record appended.
//   - Failure cleanup discharges exactly what the domain currently owns,
//     in strictly reverse activation order, exactly once. It never
//     restores moved-from sources, never revives aliases, never rewrites
//     Move/Consume history.
//
// TRUST BOUNDARY: as with AggregateValueSemantics.h, the kernels live in
// namespace detail and operate on ALREADY-VERIFIED evidence (the
// authoritative field schema is a trusted input here, and the child id
// is PREVALIDATED ownership evidence, not authority). The production
// authority boundary is dualj::source::SourceAggregateConstruction.h,
// which (Phase 5A.1) exposes NO raw-ValueInstanceId activation path:
// production callers use the fused prepare-and-activate operations,
// which derive the next field from the authoritative
// SourceProgramTypeContext, perform/verify the Copy or Move preparation
// required by the authoritative field TypeSemantics, and only then run
// this prevalidated kernel.
// ---------------------------------------------------------------------

// Construction phase. Phase 5A implements only Constructing, Failing,
// and CleanedFailed plus the transitions Constructing -> Failing and
// Failing -> CleanedFailed. CompleteUnpublished and Published are part
// of the frozen state machine but belong to Phase 5B finalization /
// publication; no Phase 5A transition reaches them.
enum class AggregateConstructionPhase : std::uint8_t {
  Constructing,
  Failing,
  CleanedFailed,
  CompleteUnpublished, // Phase 5B only; unreachable in Phase 5A
  Published,           // Phase 5B only; unreachable in Phase 5A
};

// Bounded failure evidence for the Constructing -> Failing transition.
// Deliberately small: enough diagnostic fact for reporting, not a
// diagnostic framework.
enum class AggregateConstructionFailureKind : std::uint8_t {
  InvalidConstructionState,
  NoRemainingField,
  MissingChildValueRecord,
  ChildTypeMismatch,
  ChildAggregateIncoherent,
  DuplicateChildIdentity,
  CleanupOwnershipUnavailable,
  CleanupStateMalformed,
};

// One activated field: the authoritative FieldId, the adopted child
// ValueInstance, and whether this domain carries the child's external
// cleanup obligation (true exactly when the authoritative field
// TypeSemantics required cleanup at activation time).
struct AggregateFieldActivation {
  FieldId field;
  ValueInstanceId child;
  bool cleanupCarried;

  friend constexpr bool operator==(const AggregateFieldActivation&,
                                   const AggregateFieldActivation&) =
      default;
};

// The complete construction-private state. There is deliberately NO
// parent ValueInstanceId member of any kind (CF-R1 deferred parent
// identity).
struct AggregateConstructionState {
  AggregateConstructionPhase phase;
  SemanticType targetType;
  StagingId staging;
  std::optional<AggregateConstructionFailureKind> failure;
  std::vector<AggregateFieldActivation> activations;

  friend bool operator==(const AggregateConstructionState&,
                         const AggregateConstructionState&) = default;
};

namespace detail {

// ---------------------------------------------------------------------
// Narrow cleanup-carrier primitives for construction.
//
// The existing frozen helpers do NOT express these transitions:
// transferActiveCleanupCarrierForMove and retireActiveCleanupForOverwrite
// (SemanticState.h) are BindingId -> BindingId / BindingId-carrier only,
// and moveAndRehomeCleanupResponsibility (CleanupDomainSemantics.h)
// requires lexical scope/binding-domain facts a construction StagingId
// does not possess. These two primitives are intentionally narrow: the
// required owner is always the one construction StagingId supplied by
// the caller, and the current owner is read from the cleanup registry
// itself — the caller never asserts "trust me, the source carrier is
// X". No broad arbitrary OwnerCarrier-to-OwnerCarrier transfer authority
// is introduced.
//
// AUTHORITY NOTE (Phase 5A.1): these are prevalidated detail
// primitives. They express carrier mechanics ONLY; they are not
// ownership authority. The legal-transfer proof (a genuine fresh Copy
// result, or a source binding that actually carried the obligation and
// becomes MovedFrom) is established by the production
// prepare-and-activate operations in
// dualj::source::SourceAggregateConstruction.h BEFORE this layer runs.
// ---------------------------------------------------------------------

// Ensure the unique active external cleanup obligation of `value` is
// owned by the construction staging carrier. Two legal situations:
//   - the obligation is currently carried by someone else (e.g. the
//     source binding of a Move, whose ownership the caller has ALREADY
//     verified): it is re-carried to the staging id;
//   - the obligation is already carried by THIS staging id (a value
//     freshly created into this construction's ownership, e.g. the
//     root of a fresh Copy produced for this field): it is returned
//     unchanged.
// Fails closed on: malformed registry, no obligation, or an inactive
// obligation. Only the carrier may change: same value, same scope,
// active = true; no second obligation is created and no zero-owner
// state is produced.
[[nodiscard]] constexpr std::optional<CleanupObligation>
ensureActiveCleanupOwnedByStaging(
    std::span<const CleanupObligation> cleanupRegistry,
    ValueInstanceId value, StagingId destinationStaging) {
  if (!isCleanupRegistryWellFormed(cleanupRegistry))
    return std::nullopt;

  for (const auto& obligation : cleanupRegistry) {
    if (obligation.value != value)
      continue;

    if (!obligation.active)
      return std::nullopt;

    if (std::holds_alternative<StagingId>(obligation.carrier) &&
        std::get<StagingId>(obligation.carrier) == destinationStaging)
      return obligation; // already owned by this construction domain

    return CleanupObligation{
        obligation.value,
        obligation.scope,
        destinationStaging,
        true,
    };
  }

  return std::nullopt;
}

// Retire the unique active external cleanup obligation of `value`,
// requiring its current carrier to be exactly this construction staging
// id. Anything else (missing, inactive, carried by a BindingId, carried
// by a DIFFERENT staging id) is an internal semantic inconsistency for
// failure cleanup and fails closed. Only `active` flips to false.
[[nodiscard]] constexpr std::optional<CleanupObligation>
retireActiveCleanupFromStaging(
    std::span<const CleanupObligation> cleanupRegistry,
    ValueInstanceId value, StagingId staging) {
  if (!isCleanupRegistryWellFormed(cleanupRegistry))
    return std::nullopt;

  for (const auto& obligation : cleanupRegistry) {
    if (obligation.value != value)
      continue;

    if (!obligation.active)
      return std::nullopt;

    if (!std::holds_alternative<StagingId>(obligation.carrier))
      return std::nullopt;

    if (std::get<StagingId>(obligation.carrier) != staging)
      return std::nullopt;

    return CleanupObligation{
        obligation.value,
        obligation.scope,
        obligation.carrier,
        false,
    };
  }

  return std::nullopt;
}

// Begin a construction domain for a nominal target type. L0 evidence
// rule: the type must be nominal; the L1 boundary additionally requires
// an authoritative finalized descriptor. No registry is touched and no
// value is created by begin.
[[nodiscard]] inline std::optional<AggregateConstructionState>
beginAggregateConstruction(SemanticType targetType, StagingId staging) {
  if (!targetType.asNominal().has_value())
    return std::nullopt;

  return AggregateConstructionState{
      AggregateConstructionPhase::Constructing,
      targetType,
      staging,
      std::nullopt,
      {},
  };
}

struct AggregateFieldActivationResult {
  AggregateConstructionState state;
  // The re-carried obligation, present exactly when the authoritative
  // field semantics required cleanup. The caller applies this delta to
  // its cleanup registry (replace the obligation for this value).
  std::optional<CleanupObligation> rehomedCleanup;

  friend bool operator==(const AggregateFieldActivationResult&,
                         const AggregateFieldActivationResult&) = default;
};

// Adopt an already-produced, already-published child ValueInstance as
// the NEXT field in authoritative declaration order (schema index =
// activations.size()).
//
// Gates (fail closed to std::nullopt; on any failure the returned
// optional is empty and the caller's state and registries stay
// unchanged — the step is logically atomic):
//   - phase == Constructing;
//   - a schema field remains at the next ordinal;
//   - registries well-formed and runtime-valid;
//   - child not already activated in this domain (duplicate firewall);
//   - the CF-R1 child publication precondition: an authoritative
//     ValueRecord for the child EXISTS and its type equals the
//     authoritative field SemanticType;
//   - a nominal-typed child is a fully published aggregate (its
//     AggregateValueRecord exists; graph coherence is covered by the
//     registry-wide runtime-validity checks);
//   - cleanup-required field: the child's unique active external
//     obligation is re-carried to the construction StagingId FIRST, and
//     only on success is the activation record appended;
//   - cleanup-free field: ANY obligation for the child contradicts its
//     authoritative semantics and rejects (no silent ignore).
[[nodiscard]] inline std::optional<AggregateFieldActivationResult>
activateNextAggregateField(
    const AggregateConstructionState& state,
    std::span<const AggregateFieldSchema> schema,
    std::span<const ValueRecord> valueRegistry,
    std::span<const CleanupObligation> cleanupRegistry,
    std::span<const AggregateValueRecord> aggregateRegistry,
    ValueInstanceId child) {
  if (state.phase != AggregateConstructionPhase::Constructing ||
      state.failure.has_value())
    return std::nullopt;

  if (!isValueRegistryWellFormed(valueRegistry) ||
      !isCleanupRegistryWellFormed(cleanupRegistry) ||
      !isAggregateRegistryWellFormed(aggregateRegistry) ||
      !isAggregateRegistryTypeCoherent(aggregateRegistry) ||
      !isAggregateValueRegistryCoherent(valueRegistry, aggregateRegistry))
    return std::nullopt;

  const std::size_t ordinal = state.activations.size();
  if (ordinal >= schema.size())
    return std::nullopt; // NoRemainingField

  const AggregateFieldSchema& expected = schema[ordinal];

  for (const auto& activation : state.activations)
    if (activation.child == child)
      return std::nullopt; // DuplicateChildIdentity

  const ValueRecord* childRecord = nullptr;
  for (const auto& record : valueRegistry) {
    if (record.value != child)
      continue;
    if (record.type != expected.type)
      return std::nullopt; // ChildTypeMismatch
    childRecord = &record;
    break;
  }
  if (childRecord == nullptr)
    return std::nullopt; // MissingChildValueRecord

  if (expected.type.asNominal().has_value() &&
      findAggregateRecord(aggregateRegistry, child) == nullptr)
    return std::nullopt; // ChildAggregateIncoherent: unpublished child

  std::optional<CleanupObligation> rehomed;
  if (expected.semantics.requiresCleanup) {
    rehomed = ensureActiveCleanupOwnedByStaging(cleanupRegistry, child,
                                                state.staging);
    if (!rehomed.has_value())
      return std::nullopt; // CleanupOwnershipUnavailable / malformed
  } else {
    for (const auto& obligation : cleanupRegistry)
      if (obligation.value == child)
        return std::nullopt; // contradictory cleanup state
  }

  AggregateConstructionState next = state;
  next.activations.push_back(AggregateFieldActivation{
      expected.field,
      child,
      expected.semantics.requiresCleanup,
  });

  return AggregateFieldActivationResult{next, rehomed};
}

// Bounded transition Constructing -> Failing. Pure state transition;
// the caller supplies the failure evidence kind. Rejects from any other
// phase.
[[nodiscard]] inline std::optional<AggregateConstructionState>
enterAggregateConstructionFailure(
    const AggregateConstructionState& state,
    AggregateConstructionFailureKind kind) {
  if (state.phase != AggregateConstructionPhase::Constructing)
    return std::nullopt;

  AggregateConstructionState next = state;
  next.phase = AggregateConstructionPhase::Failing;
  next.failure = kind;
  return next;
}

struct AggregateConstructionFailureCleanup {
  AggregateConstructionState state; // phase == CleanedFailed
  // Retired external obligations, in reverse activation order.
  std::vector<CleanupObligation> retiredExternalCleanup;
  // Retired parent-anchored obligations of adopted nested aggregates
  // (recursive, exactly once, via the frozen retireAggregateSubtree).
  std::vector<AggregateChildCleanupObligation> retiredChildObligations;
  // Non-authoritative order witness: every activation visited, in the
  // exact reverse order the cleanup walk used. Exists so tests and
  // future diagnostics can observe reverse order directly; it carries
  // no semantic authority.
  std::vector<ValueInstanceId> cleanupTrace;

  friend bool operator==(const AggregateConstructionFailureCleanup&,
                         const AggregateConstructionFailureCleanup&) =
      default;
};

// Transition Failing -> CleanedFailed: discharge exactly what the
// construction domain owns, in STRICTLY REVERSE activation order,
// exactly once each.
//
// Per activation (last to first):
//   - cleanup-free child: no-op (the walk still records the visit);
//   - cleanup-requiring child: its external obligation must still be
//     active and carried by THIS domain's StagingId — anything else is
//     an internal semantic inconsistency and fails closed; the external
//     obligation is retired (active = false, carrier preserved);
//   - if the child is itself a published aggregate, its whole subtree
//     is then retired recursively exactly once via the frozen
//     retireAggregateSubtree.
//
// This transition knows only what the domain currently owns. It cannot
// and does not restore moved-from source bindings, revive aliases, or
// rewrite Move/Consume history. It creates no parent artifact of any
// kind. Calling it from any phase other than Failing (including a
// second call after CleanedFailed) rejects.
[[nodiscard]] inline std::optional<AggregateConstructionFailureCleanup>
cleanupFailedAggregateConstruction(
    std::span<const ValueRecord> valueRegistry,
    std::span<const CleanupObligation> cleanupRegistry,
    std::span<const AggregateChildCleanupObligation> childObligations,
    std::span<const AggregateValueRecord> aggregateRegistry,
    const AggregateConstructionState& state) {
  if (state.phase != AggregateConstructionPhase::Failing)
    return std::nullopt;

  if (!isValueRegistryWellFormed(valueRegistry) ||
      !isCleanupRegistryWellFormed(cleanupRegistry) ||
      !isAggregateChildCleanupRegistryWellFormed(childObligations) ||
      !isAggregateRegistryWellFormed(aggregateRegistry) ||
      !isAggregateRegistryTypeCoherent(aggregateRegistry) ||
      !isAggregateValueRegistryCoherent(valueRegistry, aggregateRegistry))
    return std::nullopt;

  AggregateConstructionState finalState = state;
  finalState.phase = AggregateConstructionPhase::CleanedFailed;

  std::vector<CleanupObligation> retiredExternalCleanup;
  std::vector<AggregateChildCleanupObligation> retiredChildObligations;
  std::vector<ValueInstanceId> cleanupTrace;

  for (auto it = state.activations.rbegin();
       it != state.activations.rend(); ++it) {
    const AggregateFieldActivation& activation = *it;
    cleanupTrace.push_back(activation.child);

    if (!activation.cleanupCarried)
      continue;

    const auto retired = retireActiveCleanupFromStaging(
        cleanupRegistry, activation.child, state.staging);
    if (!retired.has_value())
      return std::nullopt; // not owned by this domain: inconsistency
    retiredExternalCleanup.push_back(*retired);

    // A nominal child is a published aggregate (enforced at
    // activation); retire its entire subtree exactly once.
    const ValueRecord* childRecord = nullptr;
    for (const auto& record : valueRegistry)
      if (record.value == activation.child)
        childRecord = &record;
    if (childRecord == nullptr)
      return std::nullopt; // activated child lost its record: malformed

    if (childRecord->type.asNominal().has_value()) {
      AggregateCleanupRetirement subtree{};
      if (!retireAggregateSubtree(aggregateRegistry, childObligations,
                                  activation.child, subtree))
        return std::nullopt;
      for (const auto& obligation : subtree.retiredChildObligations)
        retiredChildObligations.push_back(obligation);
    }
  }

  return AggregateConstructionFailureCleanup{
      finalState,
      std::move(retiredExternalCleanup),
      std::move(retiredChildObligations),
      std::move(cleanupTrace),
  };
}

} // namespace detail

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_AGGREGATECONSTRUCTIONSEMANTICS_H
