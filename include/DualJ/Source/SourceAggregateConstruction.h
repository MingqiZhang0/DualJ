#ifndef DUALJ_SOURCE_SOURCEAGGREGATECONSTRUCTION_H
#define DUALJ_SOURCE_SOURCEAGGREGATECONSTRUCTION_H

#include "DualJ/Semantics/AggregateConstructionSemantics.h"
#include "DualJ/Semantics/AggregateValueSemantics.h"
#include "DualJ/Semantics/SemanticState.h"
#include "DualJ/Semantics/SemanticTypes.h"
#include "DualJ/Source/SourceAggregateSemantics.h"
#include "DualJ/Source/SourcePlaceAuthority.h"
#include "DualJ/Source/SourceProgramTypeContext.h"
#include "DualJ/Source/SourceSyntax.h"

#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace dualj::source {

// ---------------------------------------------------------------------
// Struct v0 aggregate construction (Phase 5A: state, activation,
// failure cleanup; 5A.1: prepared-child evidence; 5A.2: cleanup domain;
// 5A.3-D: FINAL SURFACE ADJUDICATION — Phase 5A is a preconditioned
// semantic-kernel layer for construction, NOT a source-evaluator
// integration authority).
//
// PHASE 5A AUTHORITY BOUNDARY (5A.3-D freeze contract):
//
// Phase 5A does NOT own source-evaluator invocation authority. It
// cannot, from inside its own API, prove that a supplied syntax node is
// the actually-executing node, that a supplied flow result is the
// canonical flow of THIS analysis lineage, or that a supplied BindingId
// is the lexical binding denoted by THIS invocation's source/RHS
// expression. Those proofs require the integration layer that actually
// owns the evaluator frame, the current syntax node, the
// lexical-resolution record, and the concrete current value identity —
// the source-evaluator integration phase per the existing 5A record
// (NOT AUTHORIZED here).
//
// Therefore the source-input construction lanes are ONLY exposed as
// dualj::source::detail kernels with explicit preconditions:
//
//   - the fact-taking kernels (…NextAggregateFieldKernel): the caller
//     must supply an ALREADY-AUTHORITATIVE CURRENT source fact;
//   - the coordinate wrappers (detail::copy…/move…NextAggregateField):
//     the caller must supply the ACTUAL current flow result, the
//     ACTUAL current node, and the ACTUAL lexical source BindingId.
//
// Passing a stale/foreign/fabricated fact, flow, node, or BindingId is
// a PRECONDITION VIOLATION (an unsupported call), never a rejected
// production call. Under the precondition the kernels are correct,
// atomic, fail-closed, and authority-safe; the kernels do NOT claim,
// and must not be advertised as, a fail-closed production
// current-source authority boundary. No public mutating 5A function
// accepts caller-selected source-authority coordinates
// (fact/flow/node/BindingId).
//
// The public mutating surface of this header is exactly: begin a
// construction domain, enter failure, run reverse failure cleanup —
// none of which takes source evidence.
//
// The frozen authority coupling of SourceAggregateSemantics.h extends
// to construction: on this path a caller can NEVER separately assert a
// field identity, a field SemanticType, a TypeSemantics, an
// AssignmentMode, or a cleanup requirement. The next field is DERIVED
// here from the authoritative finalized SourceNominalTypeDescriptor
// owned by the SourceProgramTypeContext, at ordinal =
// activations.size() — source declaration order is structural, not
// caller-supplied. A bare ValueInstanceId is NEVER sufficient evidence
// for initial field installation (Phase 5A.1).
//
//   detail::copyPrepareAndActivateNextAggregateFieldKernel:
//     authoritative field mode must be Copy; the supplied fact +
//     positively discriminated SourceRootProvenance reduce through the
//     frozen deriveRootPlaceAuthority — Copy requires read == true and
//     NEVER requires moveOut (Copy is observation, not transfer:
//     borrowed and caller-retained readable sources are legal Copy
//     sources). The exact source ValueInstanceId is DERIVED from the
//     authoritative binding core. The actual frozen copy producer runs
//     (source::copyAggregateValue for a nominal child, or the builtin
//     fresh-value step mirroring copyAssignIntoUninitialized's
//     createdValue law); the fresh child identity comes from the mint
//     proposal validated by the producer kernel, never from the caller;
//     the installed child is therefore provably != the source and
//     provably fresh.
//
//   detail::movePrepareAndActivateNextAggregateFieldKernel:
//     authoritative field mode must be Move; the supplied fact plus
//     positively discriminated SourceRootProvenance reduce through the
//     frozen deriveRootPlaceAuthority: read == true AND moveOut == true
//     are REQUIRED (local-owned roots only; borrowed, MaybeOwned, and
//     caller-retained Read/Mutate roots can never MoveOut). Only then
//     is the child id DERIVED from the source's exact identity and
//     ownership PROVEN: the source binding must be Initialized(exact V)
//     AND (for cleanup-requiring fields) the unique active obligation
//     for V must currently be carried by that very binding. One atomic
//     result carries the whole transition: source after = MovedFrom,
//     cleanup carrier = construction StagingId, activation appended.
//     Consume at the expression boundary is this same lane.
//
// Both kernels return pure deltas; on any failure nothing changes. The
// detail-layer activation kernel
// (dualj::semantics::detail::activateNextAggregateField) remains the
// prevalidated internal engine.
//
// Deferred (source-evaluator integration phase, per the existing 5A
// record — NOT AUTHORIZED here): the staged temporary lane — adopting
// an owned temporary evidenced by an OwnedResultStagingState — and the
// actual coupling of (evaluator frame, current node, lexical binding,
// flow point, concrete identity) to these kernels.
//
// No parent candidate, no formAggregateValue for the current
// construction, no parent ValueRecord, no destination Binding.
// ---------------------------------------------------------------------

// Begin a construction domain for an authoritative finalized nominal
// type of THIS program. Builtin types, foreign-universe nominals,
// unfinalized/invalid declarations, and unknown instances all fail
// closed. Zero-field nominals are valid (empty activation list).
[[nodiscard]] inline std::optional<semantics::AggregateConstructionState>
beginAggregateConstruction(
    const SourceProgramTypeContext& context,
    semantics::SemanticType targetType,
    semantics::StagingId staging) {
  if (findAuthoritativeNominalDescriptor(context, targetType) == nullptr)
    return std::nullopt;
  return semantics::detail::beginAggregateConstruction(targetType,
                                                       staging);
}

namespace detail {

// Shared prologue for both prepare-and-activate lanes: derive the
// authoritative schema and next field from the construction state.
// Fails closed unless the state is Constructing with a remaining field.
struct AuthoritativeNextField {
  std::vector<semantics::AggregateFieldSchema> schema;
  semantics::AggregateFieldSchema expected;
};

[[nodiscard]] inline std::optional<AuthoritativeNextField>
authoritativeNextField(
    const SourceProgramTypeContext& context,
    const semantics::AggregateConstructionState& state) {
  if (state.phase != semantics::AggregateConstructionPhase::Constructing ||
      state.failure.has_value())
    return std::nullopt;
  const auto schema =
      deriveAuthoritativeAggregateSchema(context, state.targetType);
  if (!schema.has_value())
    return std::nullopt;
  const std::size_t ordinal = state.activations.size();
  if (ordinal >= schema->size())
    return std::nullopt;
  return AuthoritativeNextField{*schema, (*schema)[ordinal]};
}

// Phase 5A.3-C: canonical current program-point fact derivation. This
// is the frozen evaluator acquisition discipline
// (SourceControlFlowFunctionResult::findFlowPoint +
// SourceResultProducer::flowFactBefore) lifted verbatim into the
// authority boundary: the fact of THIS binding at THIS node's exact
// (span, syntaxKind) point, taken from the point's before-environment.
// Returns nullopt (fail closed) when the point is missing, the
// before-flow is unreachable, or the binding is not visible at that
// point. The caller of the production wrappers cannot substitute an
// earlier point's fact: no fact value ever crosses the production
// boundary.
[[nodiscard]] inline std::optional<SourceBindingFlowFact>
currentPointFact(const SourceControlFlowFunctionResult& flow,
                 const SourceSyntaxNode& current,
                 semantics::BindingId binding) {
  const auto* point = flow.findFlowPoint(current.span, current.kind);
  if (point == nullptr || !point->beforeReachable())
    return std::nullopt;
  return flow.findBefore(*point, binding);
}

} // namespace detail

// Result of a Copy-lane field installation. All members are deltas for
// the caller to apply as one logical transition:
//   - createdValues / createdRecords / createdChildObligations: the
//     fresh copy's publication deltas, produced by the actual frozen
//     copy kernel (append to the respective registries);
//   - createdExternalCleanup: Phase 5A.2 — ALWAYS nullopt. A
//     cleanup-requiring Copy field is SAFELY DEFERRED: there is no
//     authoritative construction-domain cleanup-scope fact yet, and the
//     production boundary must not mint a guessed/bare CleanupScopeId.
//     (In current v0 formation every cleanup-requiring field type is
//     Move-mode, so this branch is additionally unreachable; it remains
//     fail-closed defensively.) The member stays in the result type so
//     future authoritative integration has a fixed publication slot.
//   - state: the construction state with the activation appended.
// The source value and its records are untouched (Copy law).
struct AggregateFieldCopyActivationResult {
  semantics::AggregateConstructionState state;
  semantics::ValueInstanceId child;
  std::vector<semantics::ValueRecord> createdValues;
  std::vector<semantics::AggregateValueRecord> createdRecords;
  std::vector<semantics::AggregateChildCleanupObligation>
      createdChildObligations;
  std::optional<semantics::CleanupObligation> createdExternalCleanup;
};

namespace detail {

// INTERNAL PRECONDITIONED SEMANTIC KERNEL (Phase 5A.3-C demotion) — NOT
// a production authority boundary. PRECONDITION: sourceFlow must be the
// fact of the CURRENT program point, obtained through the canonical
// current-point derivation (detail::currentPointFact / the frozen
// flowFactBefore discipline). The production wrapper
// (dualj::source::copyPrepareAndActivateNextAggregateField) derives the
// fact inside the authority boundary; production code must never supply
// a fact directly. This kernel mirrors the frozen
// dualj::semantics::detail::activateNextAggregateField convention.
//
// Copy-lane fused prepare + activate semantics (UNCHANGED by 5A.3-C):
// reduced through the frozen deriveRootPlaceAuthority — Copy requires
// read == true and NEVER requires moveOut (Copy is observation, not
// transfer, so borrowed and caller-retained readable roots are legal
// Copy sources, and the source stays unchanged after the Copy). The
// exact source ValueInstanceId is DERIVED from the authoritative
// binding core; a bare caller-supplied source id is not an input
// (registry visibility is not observation permission). The installed
// child is produced inside this operation by the frozen copy machinery;
// freshness is validated by the producer kernels
// (isFreshValueInstanceId / isFreshInAggregateGraph / this-copy minted
// set), not by the caller and not by numeric comparison. The registry
// check is the producer's world-fact precondition (the derived identity
// must be a real, exactly-typed registry value), NOT a currentness
// mechanism.
//
// Phase 5A.2: there is deliberately NO CleanupScopeId parameter. The
// cleanup domain of a fresh child is cleanup-domain authority, not a
// caller-supplied number, and no authoritative construction-domain
// cleanup-scope fact exists yet. A cleanup-requiring Copy field
// therefore fails closed (SAFELY DEFERRED) rather than minting a
// guessed, borrowed, or default scope; cleanup-free Copy fields are
// fully supported and create no obligation.
template <typename MintFreshValue>
[[nodiscard]] inline std::optional<AggregateFieldCopyActivationResult>
copyPrepareAndActivateNextAggregateFieldKernel(
    const SourceProgramTypeContext& context,
    std::span<const semantics::ValueRecord> valueRegistry,
    std::span<const semantics::CleanupObligation> cleanupRegistry,
    std::span<const semantics::AggregateValueRecord> aggregateRegistry,
    const semantics::AggregateConstructionState& state,
    const SourceBindingFlowFact& sourceFlow,
    const SourceRootProvenance& provenance,
    MintFreshValue&& mintFreshValue,
    const aggregate_world_validation_detail::AggregateWorldValidationPermit
        *validationPermit = nullptr,
    const void *currentOwner = nullptr,
    std::uint64_t currentGeneration = 0) {
  const auto next = detail::authoritativeNextField(context, state);
  if (!next.has_value())
    return std::nullopt;
  const auto& expected = next->expected;
  if (expected.semantics.assignmentMode !=
      semantics::AssignmentMode::Copy)
    return std::nullopt; // authoritative mode is not caller-selectable
  if (!isAggregateRegistryAuthoritativelyConsistent(context,
                                                    aggregateRegistry))
    return std::nullopt;

  // Canonical source observation authority: the frozen root
  // place-authority derivation decides whether this root may be
  // OBSERVED. Copy requires Read only — never MoveOut, never Owned.
  const auto rootAuthority =
      deriveRootPlaceAuthority(sourceFlow, provenance);
  if (!rootAuthority.has_value() || !rootAuthority->read)
    return std::nullopt; // not a canonically observable source root

  const auto& core = sourceFlow.core;
  const semantics::BindingFact source{
      core.binding, core.type, core.init, core.identity};
  if (!semantics::isStraightLineBindingFactWellFormed(source) ||
      source.init != semantics::InitState::Initialized)
    return std::nullopt; // uninitialized / moved-from source
  if (source.type != expected.type)
    return std::nullopt; // authoritative field type mismatch

  // The exact current source identity is DERIVED from the authoritative
  // binding core — never supplied by the caller.
  const auto sourceIdentity = source.identity.exactValue();
  if (!sourceIdentity.has_value())
    return std::nullopt;
  const semantics::ValueInstanceId sourceValue = *sourceIdentity;

  // World-fact check: the derived source must be a real, exactly-typed
  // registry value (the producer's precondition, not the authority).
  bool sourceFound = false;
  for (const auto& record : valueRegistry) {
    if (record.value != sourceValue)
      continue;
    if (record.type != expected.type)
      return std::nullopt;
    sourceFound = true;
    break;
  }
  if (!sourceFound)
    return std::nullopt;

  // Run the actual copy production.
  semantics::ValueInstanceId child{0};
  std::vector<semantics::ValueRecord> createdValues;
  std::vector<semantics::AggregateValueRecord> createdRecords;
  std::vector<semantics::AggregateChildCleanupObligation>
      createdChildObligations;
  if (expected.type.asNominal().has_value()) {
    const semantics::ValueInstanceId freshParent = mintFreshValue();
    const auto copy = validationPermit == nullptr
                          ? copyAggregateValue(
                                context, valueRegistry, aggregateRegistry,
                                sourceValue, freshParent, mintFreshValue)
                          : aggregate_world_validation_detail::
                                copyAggregateValueWithValidationPermit(
                                context, valueRegistry, aggregateRegistry,
                                sourceValue, freshParent, *validationPermit,
                                currentOwner, currentGeneration,
                                mintFreshValue);
    if (!copy.has_value())
      return std::nullopt;
    child = freshParent; // validated by the copy kernel itself
    createdValues = copy->createdValues;
    createdRecords = copy->records;
    createdChildObligations = copy->childObligations;
  } else {
    child = mintFreshValue();
    if (!semantics::isFreshValueInstanceId(valueRegistry, child) ||
        !semantics::detail::isFreshInAggregateGraph(aggregateRegistry, child))
      return std::nullopt;
    createdValues.push_back(
        semantics::ValueRecord{child, expected.type, std::nullopt});
  }

  // Publish-view for the prevalidated activation: the child's ordinary
  // records are applied first (child publication precondition), exactly
  // as an evaluator would apply the producer's deltas.
  std::vector<semantics::ValueRecord> valuesView(
      valueRegistry.begin(), valueRegistry.end());
  valuesView.insert(valuesView.end(), createdValues.begin(),
                    createdValues.end());
  std::vector<semantics::AggregateValueRecord> graphView(
      aggregateRegistry.begin(), aggregateRegistry.end());
  graphView.insert(graphView.end(), createdRecords.begin(),
                   createdRecords.end());

  // Phase 5A.2: a cleanup-requiring fresh child would need an
  // authoritative construction-domain cleanup scope, which does not
  // exist yet. SAFELY DEFERRED: fail closed rather than mint a guessed
  // or caller-supplied scope. (In current v0 formation this branch is
  // additionally unreachable — every cleanup-requiring field type is
  // Move-mode — but it stays defensively fail-closed.) A cleanup-free
  // child has no obligation and needs no scope.
  std::optional<semantics::CleanupObligation> createdExternalCleanup;
  if (expected.semantics.requiresCleanup)
    return std::nullopt;
  std::vector<semantics::CleanupObligation> cleanupView(
      cleanupRegistry.begin(), cleanupRegistry.end());

  const auto activated =
      semantics::detail::activateNextAggregateField(
          state, next->schema, valuesView, cleanupView, graphView,
          child);
  if (!activated.has_value())
    return std::nullopt;

  return AggregateFieldCopyActivationResult{
      activated->state,
      child,
      std::move(createdValues),
      std::move(createdRecords),
      std::move(createdChildObligations),
      createdExternalCleanup,
  };
}

} // namespace detail

namespace detail {

// INTERNAL PRECONDITIONED SEMANTIC KERNEL (Phase 5A.3-D demotion) — NOT
// a production authority boundary. The flow result, the current node,
// and the source BindingId are ALL caller-selected authority
// coordinates: this kernel derives the fact by the frozen exact
// current-point lookup (currentPointFact = findFlowPoint(current.span,
// current.kind) -> before.environment -> BindingId match), but NOTHING
// here can prove that the supplied node is the actually-executing
// source node, that the supplied flow is the canonical flow of THIS
// analysis lineage, or that the supplied BindingId is the lexical
// binding denoted by THIS invocation's source/RHS expression. Passing
// any other coordinate is a PRECONDITION VIOLATION (an unsupported
// call), not a rejected production call. Fail closed BEFORE any
// mint/producer call when the point is missing, the before-flow is
// unreachable, or the binding is not visible at the named point.
// Phase 5A exposes NO public mutating API that claims current-source
// authority from caller-selected coordinates; the actual
// evaluator/current-node/lexical-binding coupling belongs to the
// source-evaluator integration layer (the future integration phase
// per the existing 5A record — not authorized here).
template <typename MintFreshValue>
[[nodiscard]] inline std::optional<AggregateFieldCopyActivationResult>
copyPrepareAndActivateNextAggregateField(
    const SourceProgramTypeContext& context,
    std::span<const semantics::ValueRecord> valueRegistry,
    std::span<const semantics::CleanupObligation> cleanupRegistry,
    std::span<const semantics::AggregateValueRecord> aggregateRegistry,
    const semantics::AggregateConstructionState& state,
    const SourceControlFlowFunctionResult& flow,
    const SourceSyntaxNode& current,
    semantics::BindingId sourceBinding,
    const SourceRootProvenance& provenance,
    MintFreshValue&& mintFreshValue) {
  const auto sourceFlow = currentPointFact(flow, current, sourceBinding);
  if (!sourceFlow.has_value())
    return std::nullopt; // point/binding not visible at the named node
  return copyPrepareAndActivateNextAggregateFieldKernel(
      context, valueRegistry, cleanupRegistry, aggregateRegistry, state,
      *sourceFlow, provenance, std::forward<MintFreshValue>(mintFreshValue));
}

} // namespace detail

// Result of a Move/Consume-lane field installation — ONE atomic logical
// transition:
//   - sourceAfter: the source binding, Uninitialized with no identity;
//   - sourceDiagnostic: UninitializedCause::MovedFrom evidence;
//   - rehomedCleanup: present exactly when the authoritative field
//     semantics required cleanup — the same obligation, now carried by
//     the construction StagingId (replace in the cleanup registry);
//   - state: the construction state with the activation appended.
// On failure the whole optional is empty: source binding, cleanup
// registry, and construction state all remain unchanged.
struct AggregateFieldMoveActivationResult {
  semantics::AggregateConstructionState state;
  semantics::ValueInstanceId child;
  semantics::BindingFact sourceAfter;
  semantics::UninitializedDiagnosticFact sourceDiagnostic;
  std::optional<semantics::CleanupObligation> rehomedCleanup;
};

namespace detail {

// INTERNAL PRECONDITIONED SEMANTIC KERNEL (Phase 5A.3-C demotion) — NOT
// a production authority boundary. PRECONDITION: sourceFlow must be the
// fact of the CURRENT program point, obtained through the canonical
// current-point derivation (detail::currentPointFact / the frozen
// flowFactBefore discipline). The production wrapper
// (dualj::source::movePrepareAndActivateNextAggregateField) derives the
// fact inside the authority boundary; production code must never supply
// a fact directly.
//
// Move/Consume-lane fused prepare + activate semantics (UNCHANGED by
// 5A.3-C; Phase 5A.2 kernel remains valid): the fact reduces through
// the frozen deriveRootPlaceAuthority — read == true AND moveOut ==
// true are REQUIRED before anything may move. Borrowed, MaybeOwned, and
// caller-retained Read/Mutate roots derive moveOut == false and reject;
// carrying the cleanup obligation is never by itself Move permission.
// The child id is then DERIVED from the source binding's exact identity
// — the caller cannot present an unrelated value. Ownership is proven
// before anything moves: the source binding must be Initialized(exact
// V) with the authoritative field type, and for a cleanup-requiring
// field the unique active obligation for V must currently be carried by
// THAT binding. A binding that is Initialized while someone else (or
// some staging) carries the obligation is not an owner and rejects.
[[nodiscard]] inline std::optional<AggregateFieldMoveActivationResult>
movePrepareAndActivateNextAggregateFieldKernel(
    const SourceProgramTypeContext& context,
    std::span<const semantics::ValueRecord> valueRegistry,
    std::span<const semantics::CleanupObligation> cleanupRegistry,
    std::span<const semantics::AggregateValueRecord> aggregateRegistry,
    const semantics::AggregateConstructionState& state,
    const SourceBindingFlowFact& sourceFlow,
    const SourceRootProvenance& provenance) {
  const auto next = detail::authoritativeNextField(context, state);
  if (!next.has_value())
    return std::nullopt;
  const auto& expected = next->expected;
  if (expected.semantics.assignmentMode !=
      semantics::AssignmentMode::Move)
    return std::nullopt; // authoritative mode is not caller-selectable
  if (!isAggregateRegistryAuthoritativelyConsistent(context,
                                                    aggregateRegistry))
    return std::nullopt;

  // Canonical source authority: the frozen root place-authority
  // derivation decides whether this root may transfer. Cleanup carrier
  // coincidence is never a substitute.
  const auto rootAuthority =
      deriveRootPlaceAuthority(sourceFlow, provenance);
  if (!rootAuthority.has_value() || !rootAuthority->read ||
      !rootAuthority->moveOut)
    return std::nullopt; // not a canonical movable source root

  const auto& core = sourceFlow.core;
  const semantics::BindingFact source{
      core.binding, core.type, core.init, core.identity};
  if (!semantics::isStraightLineBindingFactWellFormed(source) ||
      source.init != semantics::InitState::Initialized)
    return std::nullopt;
  if (source.type != expected.type)
    return std::nullopt;
  const auto child = source.identity.exactValue();
  if (!child.has_value())
    return std::nullopt;

  // Ownership proof for cleanup-requiring fields: the source binding
  // itself must currently carry the child's unique active obligation.
  // Finding the carrier is not permission to take it; the carrier must
  // BE the surrendering source.
  if (expected.semantics.requiresCleanup) {
    if (!semantics::isCleanupRegistryWellFormed(cleanupRegistry))
      return std::nullopt;
    bool proven = false;
    for (const auto& obligation : cleanupRegistry) {
      if (obligation.value != *child)
        continue;
      if (obligation.active &&
          std::holds_alternative<semantics::BindingId>(
              obligation.carrier) &&
          std::get<semantics::BindingId>(obligation.carrier) ==
              source.binding)
        proven = true;
      break;
    }
    if (!proven)
      return std::nullopt;
  }

  const auto activated =
      semantics::detail::activateNextAggregateField(
          state, next->schema, valueRegistry, cleanupRegistry,
          aggregateRegistry, *child);
  if (!activated.has_value())
    return std::nullopt;

  return AggregateFieldMoveActivationResult{
      activated->state,
      *child,
      semantics::BindingFact{
          source.binding,
          source.type,
          semantics::InitState::Uninitialized,
          semantics::IdentityState::none(),
      },
      semantics::UninitializedDiagnosticFact{
          source.binding,
          semantics::UninitializedCause::MovedFrom,
      },
      activated->rehomedCleanup,
  };
}

} // namespace detail

namespace detail {

// INTERNAL PRECONDITIONED SEMANTIC KERNEL (Phase 5A.3-D demotion) — NOT
// a production authority boundary. The flow result, the current node,
// and the source BindingId are ALL caller-selected authority
// coordinates (same precondition as the Copy coordinate wrapper above);
// nothing here can prove the actual invocation point, the analysis
// lineage, or the lexical source/RHS binding. Any substitution is a
// PRECONDITION VIOLATION (an unsupported call). Move semantics (Read +
// MoveOut, exact-current source derivation, ownership proof, atomic
// transition, cleanup carrier rehoming) are UNCHANGED: the Phase 5A.2
// semantic kernel remains valid under its precondition.
[[nodiscard]] inline std::optional<AggregateFieldMoveActivationResult>
movePrepareAndActivateNextAggregateField(
    const SourceProgramTypeContext& context,
    std::span<const semantics::ValueRecord> valueRegistry,
    std::span<const semantics::CleanupObligation> cleanupRegistry,
    std::span<const semantics::AggregateValueRecord> aggregateRegistry,
    const semantics::AggregateConstructionState& state,
    const SourceControlFlowFunctionResult& flow,
    const SourceSyntaxNode& current,
    semantics::BindingId sourceBinding,
    const SourceRootProvenance& provenance) {
  const auto sourceFlow = currentPointFact(flow, current, sourceBinding);
  if (!sourceFlow.has_value())
    return std::nullopt; // point/binding not visible at the named node
  return movePrepareAndActivateNextAggregateFieldKernel(
      context, valueRegistry, cleanupRegistry, aggregateRegistry, state,
      *sourceFlow, provenance);
}

} // namespace detail

// Production failure entry: bounded Constructing -> Failing transition
// with caller-supplied failure evidence.
[[nodiscard]] inline std::optional<semantics::AggregateConstructionState>
enterAggregateConstructionFailure(
    const semantics::AggregateConstructionState& state,
    semantics::AggregateConstructionFailureKind kind) {
  return semantics::detail::enterAggregateConstructionFailure(state,
                                                              kind);
}

// Production failure cleanup: verifies registry authority, then runs
// the reverse exactly-once cleanup walk (Failing -> CleanedFailed).
[[nodiscard]] inline std::optional<
    semantics::detail::AggregateConstructionFailureCleanup>
cleanupFailedAggregateConstruction(
    const SourceProgramTypeContext& context,
    std::span<const semantics::ValueRecord> valueRegistry,
    std::span<const semantics::CleanupObligation> cleanupRegistry,
    std::span<const semantics::AggregateChildCleanupObligation>
        childObligations,
    std::span<const semantics::AggregateValueRecord> aggregateRegistry,
    const semantics::AggregateConstructionState& state) {
  if (!isAggregateRegistryAuthoritativelyConsistent(context,
                                                    aggregateRegistry))
    return std::nullopt;
  return semantics::detail::cleanupFailedAggregateConstruction(
      valueRegistry, cleanupRegistry, childObligations,
      aggregateRegistry, state);
}

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCEAGGREGATECONSTRUCTION_H
