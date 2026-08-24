// DualJ Struct Phase 5A / 5A.1 / 5A.2 / 5A.3 / 5A.3-C / 5A.3-D —
// Construction authority boundary tests (L1).
//
// Phase 5A.3-D FINAL SURFACE ADJUDICATION: Phase 5A is a preconditioned
// semantic-kernel layer for construction. It does NOT own
// source-evaluator invocation authority, so every source-input lane
// (fact-based kernels AND coordinate wrappers) lives ONLY in
// dualj::source::detail with explicit preconditions. No public mutating
// 5A API accepts caller-selected source-authority coordinates
// (fact / flow / node / BindingId) — compile-time firewalls pin the
// absence of the entire public surface (P5A3-D-SURFACE-01..03).
//
//   - Phase 5A.1: no bare child ValueInstanceId input anywhere.
//   - detail::copyPrepareAndActivateNextAggregateFieldKernel
//     (authoritative Copy fields): given an already-authoritative
//     current source fact, runs the frozen copy producer; the
//     installed child is provably fresh and != the source.
//   - detail::movePrepareAndActivateNextAggregateFieldKernel
//     (authoritative Move fields, also the Consume lane): derives the
//     child from the source fact's exact identity, proves the source
//     carries the cleanup obligation, and returns one atomic
//     transition.
//   - detail::copy…/move…NextAggregateField (coordinate wrappers):
//     derive the fact from caller-supplied (flow, node, BindingId) —
//     preconditioned, never a production authority claim.
//
// Kernel-level behavior tests (authority gates, atomicity, producer
// correctness, real Uninitialized/MovedFrom encodings, poison mint)
// drive the kernels directly; the coordinate wrappers are exercised
// through the REAL analysis pipeline; and
// authorityCoordinateSubstitutionAudit() records the HONEST results of
// the three adversarial audits (same-flow wrong node, cross-analysis
// lineage, same-point wrong BindingId) — precondition violations, not
// fabricated rejections.
//
// No parent identity, no finalization/publication, no constructor
// syntax, no field replacement, no callable field work, no layout.
// Fixtures are fail-safe (P5A-T1): every optional/pointer use is
// guarded by control flow.

#include "DualJ/Semantics/AggregateConstructionSemantics.h"
#include "DualJ/Semantics/AggregateValueSemantics.h"
#include "DualJ/Semantics/SemanticState.h"
#include "DualJ/Semantics/TypeUniverse.h"
#include "DualJ/Source/SourceAggregateConstruction.h"
#include "DualJ/Source/SourceAggregateSemantics.h"
#include "DualJ/Source/SourceControlFlowAnalysis.h"
#include "DualJ/Source/SourceLexicalResolution.h"
#include "DualJ/Source/SourceProgramTypeContext.h"
#include "DualJ/Source/SourceSyntax.h"
#include "DualJ/Semantics/PublicContract.h"

#include <array>
#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>
#include <source_location>
#include <span>
#include <vector>

using namespace dualj::semantics;
using namespace dualj::source;

namespace {

int assertionCount = 0;
int failureCount = 0;

[[nodiscard]] bool
expect(bool condition,
       std::source_location location =
           std::source_location::current()) {
  ++assertionCount;
  if (!condition) {
    ++failureCount;
    std::cerr << "failed phase5a.1 authority assertion at "
              << location.line() << "\n";
  }
  return condition;
}

// ---------------------------------------------------------------------
// Structural firewall (5A-X01 / P5A1 raw-id sweep / STAGE-D01): no
// production callable accepts a bare child ValueInstanceId for
// activation. If a raw-id overload ever reappears on the production
// boundary, this static_assert fails to compile.
// ---------------------------------------------------------------------
template <typename C, typename S>
concept HasRawIdProductionActivation = requires(
    C& context, S& state, std::span<const ValueRecord> values,
    std::span<const CleanupObligation> cleanup,
    std::span<const AggregateValueRecord> graph) {
  activateNextAggregateField(context, values, cleanup, graph, state,
                             ValueInstanceId{1});
};
static_assert(
    !HasRawIdProductionActivation<SourceProgramTypeContext,
                                  AggregateConstructionState>);

// ---------------------------------------------------------------------
// Phase 5A.2 structural firewall (P5A2-BIND-06 / SCOPE-D03): the Move
// lane never accepts a detached caller-supplied BindingFact, and the
// Copy lane never accepts a bare CleanupScopeId authority.
//
// Phase 5A.3-D firewalls (P5A3-D-SURFACE-01): NO public mutating 5A
// function accepts caller-selected source-authority coordinates at
// all. The names copyPrepareAndActivateNextAggregateField /
// movePrepareAndActivateNextAggregateField exist ONLY inside
// dualj::source::detail as explicitly-preconditioned semantic kernels
// (fact-based kernels AND coordinate wrappers alike): the public
// mutating surface of SourceAggregateConstruction.h is exactly
// begin/enter-failure/run-failure-cleanup, none of which takes source
// evidence. Every shape below — bare id, detached BindingFact,
// caller-selected SourceBindingFlowFact, caller-selected
// (flow, node, BindingId) coordinates, or partial coordinate sets —
// fails unqualified name lookup at dualj::source scope, so each
// concept is false. If any of these shapes ever reappears as a PUBLIC
// function, the corresponding static_assert fails to compile.
// ---------------------------------------------------------------------
struct Mint;

template <typename C>
concept HasDetachedBindingFactMoveInput = requires(
    C& context, std::span<const ValueRecord> values,
    std::span<const CleanupObligation> cleanup,
    std::span<const AggregateValueRecord> graph,
    const AggregateConstructionState& state, const BindingFact& source) {
  movePrepareAndActivateNextAggregateField(context, values, cleanup,
                                           graph, state, source);
};
static_assert(!HasDetachedBindingFactMoveInput<SourceProgramTypeContext>);

template <typename C>
concept HasDetachedSourceFactMoveInput = requires(
    C& context, std::span<const ValueRecord> values,
    std::span<const CleanupObligation> cleanup,
    std::span<const AggregateValueRecord> graph,
    const AggregateConstructionState& state,
    const SourceBindingFlowFact& source) {
  movePrepareAndActivateNextAggregateField(context, values, cleanup, graph,
                                           state, source,
                                           SourceLocalRootProvenance{});
};
static_assert(!HasDetachedSourceFactMoveInput<SourceProgramTypeContext>);

// P5A3-D-SURFACE-02: the 5A.3-C coordinate-wrapper shape
// (flow + node + BindingId) is ALSO not public — the wrapper lives in
// detail with the same precondition.
template <typename C>
concept HasPublicMoveSourceEntry = requires(
    C& context, std::span<const ValueRecord> values,
    std::span<const CleanupObligation> cleanup,
    std::span<const AggregateValueRecord> graph,
    const AggregateConstructionState& state,
    const SourceControlFlowFunctionResult& flow,
    const SourceSyntaxNode& current, BindingId binding) {
  movePrepareAndActivateNextAggregateField(context, values, cleanup, graph,
                                           state, flow, current, binding,
                                           SourceLocalRootProvenance{});
};
static_assert(!HasPublicMoveSourceEntry<SourceProgramTypeContext>);

template <typename C, typename M>
concept HasBareCleanupScopeCopyInput = requires(
    C& context, std::span<const ValueRecord> values,
    std::span<const CleanupObligation> cleanup,
    std::span<const AggregateValueRecord> graph,
    const AggregateConstructionState& state, M& mint) {
  copyPrepareAndActivateNextAggregateField(context, values, cleanup,
                                           graph, state,
                                           ValueInstanceId{10},
                                           CleanupScopeId{3}, mint);
};
static_assert(
    !HasBareCleanupScopeCopyInput<SourceProgramTypeContext, Mint>);

template <typename C, typename M>
concept HasBareSourceValueCopyInput = requires(
    C& context, std::span<const ValueRecord> values,
    std::span<const CleanupObligation> cleanup,
    std::span<const AggregateValueRecord> graph,
    const AggregateConstructionState& state, M& mint) {
  copyPrepareAndActivateNextAggregateField(context, values, cleanup,
                                           graph, state,
                                           ValueInstanceId{10}, mint);
};
static_assert(!HasBareSourceValueCopyInput<SourceProgramTypeContext,
                                          Mint>);

template <typename C, typename M>
concept HasDetachedSourceFactCopyInput = requires(
    C& context, std::span<const ValueRecord> values,
    std::span<const CleanupObligation> cleanup,
    std::span<const AggregateValueRecord> graph,
    const AggregateConstructionState& state,
    const SourceBindingFlowFact& source, M& mint) {
  copyPrepareAndActivateNextAggregateField(context, values, cleanup, graph,
                                           state, source,
                                           SourceLocalRootProvenance{}, mint);
};
static_assert(!HasDetachedSourceFactCopyInput<SourceProgramTypeContext,
                                             Mint>);

template <typename C, typename M>
concept HasPointOmittingSourceCopyInput = requires(
    C& context, std::span<const ValueRecord> values,
    std::span<const CleanupObligation> cleanup,
    std::span<const AggregateValueRecord> graph,
    const AggregateConstructionState& state,
    const SourceControlFlowFunctionResult& flow, M& mint) {
  copyPrepareAndActivateNextAggregateField(context, values, cleanup, graph,
                                           state, flow,
                                           SourceLocalRootProvenance{}, mint);
};
static_assert(!HasPointOmittingSourceCopyInput<SourceProgramTypeContext,
                                              Mint>);

// P5A3-D-SURFACE-03: the full coordinate-wrapper Copy shape is also
// not public.
template <typename C, typename M>
concept HasPublicCopySourceEntry = requires(
    C& context, std::span<const ValueRecord> values,
    std::span<const CleanupObligation> cleanup,
    std::span<const AggregateValueRecord> graph,
    const AggregateConstructionState& state,
    const SourceControlFlowFunctionResult& flow,
    const SourceSyntaxNode& current, BindingId binding, M& mint) {
  copyPrepareAndActivateNextAggregateField(context, values, cleanup, graph,
                                           state, flow, current, binding,
                                           SourceLocalRootProvenance{}, mint);
};
static_assert(!HasPublicCopySourceEntry<SourceProgramTypeContext, Mint>);

constexpr std::string_view kSource = R"duj(struct E
end

struct B
  Float64 x
  Int64 y
end

struct M
  VectorFloat64 v
end

struct N
  M m
  Float64 z
end

struct P
  B s
end
)duj";

struct Fixture {
  std::unique_ptr<SourceProgramTypeContext> context =
      std::make_unique<SourceProgramTypeContext>();

  Fixture() { context->formNominalTypes(parseDualJSource(kSource)); }

  [[nodiscard]] const SourceNominalTypeDescriptor*
  desc(std::string_view name) const {
    return context->findNominalType(name);
  }

  // Fail-safe (P5A-T1): unknown names yield nullopt, never an
  // unchecked pointer dereference.
  [[nodiscard]] std::optional<SemanticType>
  typeOf(std::string_view name) const {
    const auto* descriptor = desc(name);
    if (descriptor == nullptr)
      return std::nullopt;
    return SemanticType::nominal(descriptor->instance);
  }
};

struct Mint {
  std::uint64_t next;
  ValueInstanceId operator()() { return ValueInstanceId{next++}; }
};

const StagingId kStaging{7};
const CleanupScopeId kScope{3};

[[nodiscard]] ValueRecord recordOf(ValueInstanceId value,
                                   SemanticType type) {
  return ValueRecord{value, type, std::nullopt};
}

[[nodiscard]] CleanupObligation obligationOf(ValueInstanceId value,
                                             BindingId carrier) {
  return CleanupObligation{value, kScope, carrier, true};
}

// Phase 5A.2 canonical source evidence: ONE authoritative flow fact
// coupling BindingId + SemanticType + ownership attachment, built from
// the same records these tests already maintain. The ownership default
// is Owned (the only ownership that derives moveOut authority under
// positive Local provenance).
[[nodiscard]] SourceBindingFlowFact
sourceFlowOf(BindingId binding, SemanticType type, ValueInstanceId value,
             SourceOwnershipFlowState ownership =
                 SourceOwnershipFlowState::Owned) {
  return SourceBindingFlowFact{
      DataflowBindingFact{binding, type, InitState::Initialized,
                          IdentityState::exact(value)},
      SourceAbsentCauseSummary{},
      SourceSpan{},
      ownership,
      IdentityState::unknown(),
      CallCapabilityValidity::Valid};
}

// Frozen absent-cause encodings (SourceControlFlowAnalysis.h; pinned by
// the frozen environment invariant isSourceFlowEnvironmentWellFormed: a
// non-Initialized binding fact is well-formed ONLY with a non-empty
// SourceAbsentCauseSummary). NeverInitialized is the ordinary
// uninitialized encoding; MovedFrom is the post-transfer encoding. Each
// carries its own bounded witness span.
[[nodiscard]] SourceAbsentCauseSummary
neverInitializedCause(SourceSpan witness) {
  SourceAbsentCauseSummary summary;
  summary.bits =
      static_cast<std::uint8_t>(SourceAbsentCause::NeverInitialized);
  summary.neverInitializedWitness = witness;
  return summary;
}

[[nodiscard]] SourceAbsentCauseSummary movedFromCause(SourceSpan witness) {
  SourceAbsentCauseSummary summary;
  summary.bits = static_cast<std::uint8_t>(SourceAbsentCause::MovedFrom);
  summary.movedFromWitness = witness;
  return summary;
}

// P5A3-COPY-AUTH-03: the REAL ordinary-uninitialized source fact
// (NeverInitialized witness), exactly as the flow producer emits it.
[[nodiscard]] SourceBindingFlowFact
uninitializedSourceFlowOf(BindingId binding, SemanticType type) {
  return SourceBindingFlowFact{
      DataflowBindingFact{binding, type, InitState::Uninitialized,
                          IdentityState::none()},
      neverInitializedCause(SourceSpan{}),
      SourceSpan{},
      SourceOwnershipFlowState::Owned,
      IdentityState::unknown(),
      CallCapabilityValidity::Valid};
}

// P5A3-COPY-AUTH-04: the REAL moved-from source fact (MovedFrom
// witness), exactly as the flow producer emits it after a Move
// transfer.
[[nodiscard]] SourceBindingFlowFact
movedFromSourceFlowOf(BindingId binding, SemanticType type) {
  return SourceBindingFlowFact{
      DataflowBindingFact{binding, type, InitState::Uninitialized,
                          IdentityState::none()},
      movedFromCause(SourceSpan{}),
      SourceSpan{},
      SourceOwnershipFlowState::Owned,
      IdentityState::unknown(),
      CallCapabilityValidity::Valid};
}

// Phase 5A.3 atomicity mint (poison + counting): every invocation is
// counted, and any invocation during an authority rejection is itself
// a test failure. Authority validation must complete BEFORE any
// mint/producer call.
struct CountingMint {
  std::uint64_t calls = 0;
  ValueInstanceId operator()() {
    ++calls;
    return ValueInstanceId{1000 + calls};
  }
};

// 5A-S01 / 5A-S05(L1): create construction state for a valid nominal
// target; zero-field nominal valid.
bool beginValidNominal() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeB = f.typeOf("B");
  const auto typeE = f.typeOf("E");
  if (!expect(typeB.has_value()) || !expect(typeE.has_value()))
    return false;

  const auto state =
      beginAggregateConstruction(*f.context, *typeB, kStaging);
  if (!expect(state.has_value()))
    return false;
  ok &= expect(state->phase == AggregateConstructionPhase::Constructing);
  ok &= expect(state->targetType == *typeB);
  ok &= expect(state->activations.empty());

  const auto empty =
      beginAggregateConstruction(*f.context, *typeE, kStaging);
  if (!expect(empty.has_value()))
    return false;
  ok &= expect(empty->activations.empty());
  return ok;
}

// 5A-S03: a builtin target is rejected — construction is Struct-only.
bool beginBuiltinRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  ok &= expect(!beginAggregateConstruction(
                    *f.context,
                    SemanticType::builtin(BuiltinTypeKind::Float64),
                    kStaging)
                    .has_value());
  return ok;
}

// 5A-S04: an unformed nominal (declared in a universe, never finalized,
// unknown to this context) is rejected.
bool beginUnformedNominalRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  TypeUniverse foreign;
  const auto decl = foreign.declareNominalType();
  const auto instance = foreign.canonicalInstance(decl);
  if (!expect(instance.has_value()))
    return false;
  ok &= expect(!beginAggregateConstruction(
                    *f.context, SemanticType::nominal(*instance),
                    kStaging)
                    .has_value());
  return ok;
}

// P5A1-COPY-01 / COPY-02 / COPY-09: a valid Copy preparation installs a
// FRESH child (never the source id), activates it, and leaves the
// source record untouched.
bool copyScalarFieldInstallsFreshChild() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeB = f.typeOf("B");
  if (!expect(typeB.has_value()))
    return false;
  const auto* b = f.desc("B");
  if (!expect(b != nullptr))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeB,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{10},
               SemanticType::builtin(BuiltinTypeKind::Float64))};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};

  Mint mint{100};
  const auto result = dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
      *f.context, values, cleanup, graph, *state,
      sourceFlowOf(BindingId{5},
                   SemanticType::builtin(BuiltinTypeKind::Float64),
                   ValueInstanceId{10}),
      SourceLocalRootProvenance{}, mint);
  if (!expect(result.has_value()))
    return false;

  // Fresh identity: the installed child is the minted value, not the
  // source. Aliasing the source is inexpressible through this API.
  ok &= expect(result->child == ValueInstanceId{100});
  ok &= expect(result->child != ValueInstanceId{10});
  ok &= expect(result->state.activations.size() == 1);
  ok &= expect(result->state.activations[0].field == b->fields[0].id);
  ok &= expect(result->state.activations[0].child == result->child);
  ok &= expect(!result->state.activations[0].cleanupCarried);
  ok &= expect(!result->createdExternalCleanup.has_value());
  ok &= expect(result->createdRecords.empty());

  // Publication delta: exactly one fresh ValueRecord of the field type.
  ok &= expect(result->createdValues.size() == 1);
  ok &= expect(result->createdValues[0] ==
               recordOf(ValueInstanceId{100},
                        SemanticType::builtin(BuiltinTypeKind::Float64)));

  // COPY-09: the caller's source registry is untouched (pure deltas).
  ok &= expect(values.size() == 1);
  ok &= expect(values[0].value == ValueInstanceId{10});
  return ok;
}

// 5A-A03 / P5A1-COPY-06: activation order is forced by the
// authoritative declaration order; the second field cannot be prepared
// first.
bool copyOrderForcedByAuthority() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeB = f.typeOf("B");
  if (!expect(typeB.has_value()))
    return false;
  const auto* b = f.desc("B");
  if (!expect(b != nullptr))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeB,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{10},
               SemanticType::builtin(BuiltinTypeKind::Float64)),
      recordOf(ValueInstanceId{11},
               SemanticType::builtin(BuiltinTypeKind::Int64))};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};

  // The Int64 source cannot prepare the FIRST field (Float64 x).
  Mint mintA{100};
  ok &= expect(!dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
                    *f.context, values, cleanup, graph, *state,
                    sourceFlowOf(BindingId{5},
                                 SemanticType::builtin(
                                     BuiltinTypeKind::Int64),
                                 ValueInstanceId{11}),
                    SourceLocalRootProvenance{}, mintA)
                    .has_value());
  ok &= expect(state->activations.empty());

  Mint mintB{100};
  const auto first = dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
      *f.context, values, cleanup, graph, *state,
      sourceFlowOf(BindingId{5},
                   SemanticType::builtin(BuiltinTypeKind::Float64),
                   ValueInstanceId{10}),
      SourceLocalRootProvenance{}, mintB);
  if (!expect(first.has_value()))
    return false;
  ok &= expect(first->state.activations[0].field == b->fields[0].id);

  std::vector<ValueRecord> valuesAfter = values;
  valuesAfter.insert(valuesAfter.end(), first->createdValues.begin(),
                     first->createdValues.end());
  Mint mintC{200};
  const auto second = dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
      *f.context, valuesAfter, cleanup, graph, first->state,
      sourceFlowOf(BindingId{6},
                   SemanticType::builtin(BuiltinTypeKind::Int64),
                   ValueInstanceId{11}),
      SourceLocalRootProvenance{}, mintC);
  if (!expect(second.has_value()))
    return false;
  ok &= expect(second->state.activations[1].field == b->fields[1].id);
  return ok;
}

// P5A1-COPY-03 / 5A-X02: a source whose type does not match the
// authoritative field type rejects (a forged caller type cannot
// override authority).
bool copySourceTypeMismatchRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeB = f.typeOf("B");
  if (!expect(typeB.has_value()))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeB,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{10},
               SemanticType::builtin(BuiltinTypeKind::Int64))};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};
  Mint mint{100};
  ok &= expect(!dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
                    *f.context, values, cleanup, graph, *state,
                    sourceFlowOf(BindingId{5},
                                 SemanticType::builtin(
                                     BuiltinTypeKind::Int64),
                                 ValueInstanceId{10}),
                    SourceLocalRootProvenance{}, mint)
                    .has_value());
  ok &= expect(state->activations.empty());
  return ok;
}

// P5A1-COPY-10: freshness is proved by the producer kernel, not by
// numeric comparison — a mint proposal colliding with an existing
// identity makes the whole operation fail closed.
bool copyMintCollisionRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeB = f.typeOf("B");
  if (!expect(typeB.has_value()))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeB,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{10},
               SemanticType::builtin(BuiltinTypeKind::Float64))};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};
  Mint colliding{10}; // proposes the already-existing source id
  ok = expect(!dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
                        *f.context, values, cleanup, graph, *state,
                        sourceFlowOf(BindingId{5},
                                     SemanticType::builtin(
                                         BuiltinTypeKind::Float64),
                                     ValueInstanceId{10}),
                        SourceLocalRootProvenance{}, colliding)
                        .has_value());
  ok &= expect(state->activations.empty());
  return ok;
}

// P5A1-COPY-08: aggregate Copy preparation preserves a fresh full
// graph — fresh parent AND fresh children, recursively, with the
// publication deltas emitted by the actual copy kernel.
bool copyAggregateFieldPreservesFreshGraph() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeB = f.typeOf("B");
  const auto typeP = f.typeOf("P");
  if (!expect(typeB.has_value()) || !expect(typeP.has_value()))
    return false;
  const auto* p = f.desc("P");
  if (!expect(p != nullptr))
    return false;

  // Publish a B aggregate (parent V60, children V61/V62) through the
  // frozen production formation primitive.
  const std::array children{ValueInstanceId{61}, ValueInstanceId{62}};
  const auto formed = formAggregateValue(*f.context, *typeB,
                                         ValueInstanceId{60}, children);
  if (!expect(formed.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{61},
               SemanticType::builtin(BuiltinTypeKind::Float64)),
      recordOf(ValueInstanceId{62},
               SemanticType::builtin(BuiltinTypeKind::Int64)),
      recordOf(ValueInstanceId{60}, *typeB)};
  const std::vector<AggregateValueRecord> graph{formed->record};
  const std::vector<CleanupObligation> cleanup{};

  const auto state = beginAggregateConstruction(*f.context, *typeP,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  Mint mint{100};
  const auto result = dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
      *f.context, values, cleanup, graph, *state,
      sourceFlowOf(BindingId{9}, *typeB, ValueInstanceId{60}),
      SourceLocalRootProvenance{}, mint);
  if (!expect(result.has_value()))
    return false;

  // Fresh parent and fresh children; nothing shared with the source.
  ok &= expect(result->child == ValueInstanceId{100});
  ok &= expect(result->child != ValueInstanceId{60});
  ok &= expect(result->createdValues.size() == 3);
  ok &= expect(result->createdRecords.size() == 1);
  ok &= expect(result->createdRecords[0].value == ValueInstanceId{100});
  ok &= expect(result->createdRecords[0].children.size() == 2);
  ok &= expect(result->createdRecords[0].children[0].value !=
               ValueInstanceId{61});
  ok &= expect(result->createdRecords[0].children[1].value !=
               ValueInstanceId{62});
  ok &= expect(result->state.activations.size() == 1);
  ok &= expect(result->state.activations[0].field == p->fields[0].id);

  // The source graph is untouched.
  ok &= expect(graph.size() == 1);
  ok &= expect(graph[0].value == ValueInstanceId{60});
  return ok;
}

// P5A2-COPY-SEQ (COPY-05 correction): sequential committed-registry
// freshness. Construction A's delta is APPLIED to the authoritative
// world snapshot before construction B prepares; a mint proposal
// colliding with A's committed child is rejected fail-closed (no retry
// loop), and only a NEW proposal produces a fresh, distinct child.
// The old claim that two constructions over the same stale snapshot
// with the same mint proposal yield DISTINCT children was false —
// freshness is enforced by the committed registry, never by the
// construction identity alone.
bool copySequentialFreshness() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeB = f.typeOf("B");
  if (!expect(typeB.has_value()))
    return false;

  const auto stateA = beginAggregateConstruction(*f.context, *typeB,
                                                 StagingId{1});
  const auto stateB = beginAggregateConstruction(*f.context, *typeB,
                                                 StagingId{2});
  if (!expect(stateA.has_value()) || !expect(stateB.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{10},
               SemanticType::builtin(BuiltinTypeKind::Float64))};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};

  // SEQ-01: construction A proposes V100 and succeeds.
  Mint mintA{100};
  const auto a = dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
      *f.context, values, cleanup, graph, *stateA,
      sourceFlowOf(BindingId{5},
                   SemanticType::builtin(BuiltinTypeKind::Float64),
                   ValueInstanceId{10}),
      SourceLocalRootProvenance{}, mintA);
  if (!expect(a.has_value()))
    return false;
  ok &= expect(a->child == ValueInstanceId{100});

  // Commit A's publication delta into the sequential world snapshot.
  std::vector<ValueRecord> valuesAfterA = values;
  valuesAfterA.insert(valuesAfterA.end(), a->createdValues.begin(),
                      a->createdValues.end());

  // SEQ-01 continued: B proposes V100 against the COMMITTED world — the
  // proposal collides with A's published child and is rejected
  // fail-closed. No retry loop: one collision ends the attempt.
  Mint mintBColliding{100};
  const auto bCollision = dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
      *f.context, valuesAfterA, cleanup, graph, *stateB,
      sourceFlowOf(BindingId{5},
                   SemanticType::builtin(BuiltinTypeKind::Float64),
                   ValueInstanceId{10}),
      SourceLocalRootProvenance{}, mintBColliding);
  ok &= expect(!bCollision.has_value());
  ok &= expect(stateB->activations.empty());

  // SEQ-02 / SEQ-03: a fresh proposal (V101) succeeds and is distinct
  // from A's child.
  Mint mintBFresh{101};
  const auto b = dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
      *f.context, valuesAfterA, cleanup, graph, *stateB,
      sourceFlowOf(BindingId{5},
                   SemanticType::builtin(BuiltinTypeKind::Float64),
                   ValueInstanceId{10}),
      SourceLocalRootProvenance{}, mintBFresh);
  if (!expect(b.has_value()))
    return false;
  ok &= expect(b->child == ValueInstanceId{101});
  ok &= expect(b->child != a->child);
  ok &= expect(a->state.staging == StagingId{1});
  ok &= expect(b->state.staging == StagingId{2});
  return ok;
}

// P5A1-COPY-04 / P5A1-MODE-03 / MODE-04 (structural): the Copy lane has
// no mode / cleanupRequired / "isCopy" parameter; the mode is derived
// from the authoritative field TypeSemantics. Behavioral: a source
// carrying an (irrelevant) obligation does not leak cleanup into a
// cleanup-free Copy field.
bool copyLaneHasNoModeOrCleanupAuthority() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeB = f.typeOf("B");
  if (!expect(typeB.has_value()))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeB,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{10},
               SemanticType::builtin(BuiltinTypeKind::Float64))};
  // Contradictory-but-present obligation on the SOURCE: Copy does not
  // transfer source ownership, so this stays the caller's problem and
  // must not become the field's obligation.
  const std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{10}, BindingId{5})};
  const std::vector<AggregateValueRecord> graph{};

  Mint mint{100};
  const auto result = dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
      *f.context, values, cleanup, graph, *state,
      sourceFlowOf(BindingId{5},
                   SemanticType::builtin(BuiltinTypeKind::Float64),
                   ValueInstanceId{10}),
      SourceLocalRootProvenance{}, mint);
  if (!expect(result.has_value()))
    return false;
  ok &= expect(!result->state.activations[0].cleanupCarried);
  ok &= expect(!result->createdExternalCleanup.has_value());
  return ok;
}

// P5A1-MODE-01: Copy preparation against an authoritative Move field
// rejects.
bool copyOnMoveFieldRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeM = f.typeOf("M");
  if (!expect(typeM.has_value()))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeM,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20},
               SemanticType::builtin(BuiltinTypeKind::VectorFloat64))};
  const std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{20}, BindingId{5})};
  const std::vector<AggregateValueRecord> graph{};
  Mint mint{100};
  ok = expect(!dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
                        *f.context, values, cleanup, graph, *state,
                        sourceFlowOf(BindingId{5},
                                     SemanticType::builtin(
                                         BuiltinTypeKind::VectorFloat64),
                                     ValueInstanceId{20}),
                        SourceLocalRootProvenance{}, mint)
                        .has_value());
  ok &= expect(state->activations.empty());
  return ok;
}

// P5A1-MODE-02: Move preparation against an authoritative Copy field
// rejects.
bool moveOnCopyFieldRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeB = f.typeOf("B");
  if (!expect(typeB.has_value()))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeB,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{10},
               SemanticType::builtin(BuiltinTypeKind::Float64))};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};
  const auto source = sourceFlowOf(
      BindingId{5}, SemanticType::builtin(BuiltinTypeKind::Float64),
      ValueInstanceId{10});
  ok = expect(!dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
                        *f.context, values, cleanup, graph, *state,
                        source, SourceLocalRootProvenance{})
                        .has_value());
  ok &= expect(state->activations.empty());
  return ok;
}

// P5A2-BIND-02..05 (+ BIND-01 control): Move requires positive moveOut
// authority derived from the canonical flow fact + provenance. Borrowed,
// MaybeOwned, caller-retained Read, and caller-retained Mutate roots all
// derive moveOut == false and reject — carrying the cleanup obligation
// is never by itself Move permission. The canonical local-owned Owned
// root (positive control, P5A2-BIND-01) succeeds; moveValidAtomicTransition
// below is that same full atomic success law.
bool moveRequiresCanonicalMoveOutAuthority() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeM = f.typeOf("M");
  if (!expect(typeM.has_value()))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeM,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20},
               SemanticType::builtin(BuiltinTypeKind::VectorFloat64))};
  const std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{20}, BindingId{5})};
  const std::vector<AggregateValueRecord> graph{};
  const auto vectorType =
      SemanticType::builtin(BuiltinTypeKind::VectorFloat64);

  // BIND-02: canonical Borrowed state — moveOut == false.
  ok &= expect(!dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
                    *f.context, values, cleanup, graph, *state,
                    sourceFlowOf(BindingId{5}, vectorType,
                                 ValueInstanceId{20},
                                 SourceOwnershipFlowState::Borrowed),
                    SourceLocalRootProvenance{})
                    .has_value());

  // BIND-03: canonical MaybeOwned state — moveOut == false.
  ok &= expect(!dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
                    *f.context, values, cleanup, graph, *state,
                    sourceFlowOf(BindingId{5}, vectorType,
                                 ValueInstanceId{20},
                                 SourceOwnershipFlowState::MaybeOwned),
                    SourceLocalRootProvenance{})
                    .has_value());

  // BIND-04: caller-retained Read — moveOut == false.
  ok &= expect(!dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
                    *f.context, values, cleanup, graph, *state,
                    sourceFlowOf(BindingId{5}, vectorType,
                                 ValueInstanceId{20},
                                 SourceOwnershipFlowState::Borrowed),
                    SourceCallerRetainedProvenance{AccessPermission::Read})
                    .has_value());

  // BIND-05: caller-retained Mutate — Mutate != MoveOut — rejects.
  ok &= expect(!dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
                    *f.context, values, cleanup, graph, *state,
                    sourceFlowOf(BindingId{5}, vectorType,
                                 ValueInstanceId{20},
                                 SourceOwnershipFlowState::Borrowed),
                    SourceCallerRetainedProvenance{AccessPermission::Mutate})
                    .has_value());

  // BIND-01 positive control: canonical local-owned Owned root moves.
  const auto result = dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
      *f.context, values, cleanup, graph, *state,
      sourceFlowOf(BindingId{5}, vectorType, ValueInstanceId{20}),
      SourceLocalRootProvenance{});
  if (!expect(result.has_value()))
    return false;
  ok &= expect(result->child == ValueInstanceId{20});
  // The caller's inputs are untouched (pure delta).
  ok &= expect(state->activations.empty());
  ok &= expect(cleanup[0].carrier == OwnerCarrier{BindingId{5}});
  return ok;
}

// P5A1-MOVE-01 / MOVE-02 / MOVE-12 / P5A2-BIND-11: the only way to
// install a Move field is the atomic transition — same V, source
// MovedFrom, carrier rehomed to the construction StagingId, activation
// appended. There is no state in which construction owns cleanup while
// the source remains usable.
bool moveValidAtomicTransition() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeM = f.typeOf("M");
  if (!expect(typeM.has_value()))
    return false;
  const auto* m = f.desc("M");
  if (!expect(m != nullptr))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeM,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20},
               SemanticType::builtin(BuiltinTypeKind::VectorFloat64))};
  const std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{20}, BindingId{5})};
  const std::vector<AggregateValueRecord> graph{};
  const auto source = sourceFlowOf(
      BindingId{5},
      SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
      ValueInstanceId{20});

  const auto result = dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
      *f.context, values, cleanup, graph, *state, source, SourceLocalRootProvenance{});
  if (!expect(result.has_value()))
    return false;

  // Same identity (Move law), source surrendered, carrier rehomed,
  // activation appended — one atomic result.
  ok &= expect(result->child == ValueInstanceId{20});
  ok &= expect(result->sourceAfter ==
               BindingFact{BindingId{5},
                           SemanticType::builtin(
                               BuiltinTypeKind::VectorFloat64),
                           InitState::Uninitialized,
                           IdentityState::none()});
  ok &= expect(result->sourceDiagnostic ==
               UninitializedDiagnosticFact{
                   BindingId{5}, UninitializedCause::MovedFrom});
  if (!expect(result->rehomedCleanup.has_value()))
    return false;
  ok &= expect(std::holds_alternative<StagingId>(
      result->rehomedCleanup->carrier));
  ok &= expect(result->state.activations.size() == 1);
  ok &= expect(result->state.activations[0].field == m->fields[0].id);
  ok &= expect(result->state.activations[0].cleanupCarried);

  // The caller's original facts are unchanged (pure delta).
  ok &= expect(source.core.init == InitState::Initialized);
  ok &= expect(cleanup[0].carrier == OwnerCarrier{BindingId{5}});
  ok &= expect(state->activations.empty());
  return ok;
}

// P5A1-MOVE-03 / STAGE-D01 (behavioral): a binding that is still
// Initialized while the obligation is carried by some StagingId is NOT
// an owner — the preparation rejects. "Bare child + arbitrary current
// StagingId carrier" is not a lane.
bool moveRejectsStagingCarriedWhileSourceInitialized() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeM = f.typeOf("M");
  if (!expect(typeM.has_value()))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeM,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20},
               SemanticType::builtin(BuiltinTypeKind::VectorFloat64))};
  const std::vector<CleanupObligation> cleanup{CleanupObligation{
      ValueInstanceId{20}, kScope, StagingId{99}, true}};
  const std::vector<AggregateValueRecord> graph{};
  const auto source = sourceFlowOf(
      BindingId{5},
      SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
      ValueInstanceId{20});

  ok = expect(!dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
                        *f.context, values, cleanup, graph, *state,
                        source, SourceLocalRootProvenance{})
                        .has_value());
  ok &= expect(state->activations.empty());
  return ok;
}

// P5A1-MOVE-04: ownership proof fails when the obligation is carried
// by a DIFFERENT binding, or is missing entirely.
bool moveRejectsWrongOrMissingCarrier() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeM = f.typeOf("M");
  if (!expect(typeM.has_value()))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeM,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20},
               SemanticType::builtin(BuiltinTypeKind::VectorFloat64))};
  const std::vector<AggregateValueRecord> graph{};
  const auto source = sourceFlowOf(
      BindingId{5},
      SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
      ValueInstanceId{20});

  const std::vector<CleanupObligation> wrongCarrier{
      obligationOf(ValueInstanceId{20}, BindingId{6})};
  ok = expect(!dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
                        *f.context, values, wrongCarrier, graph, *state,
                        source, SourceLocalRootProvenance{})
                        .has_value());

  const std::vector<CleanupObligation> missing{};
  ok &= expect(!dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
                    *f.context, values, missing, graph, *state, source, SourceLocalRootProvenance{})
                    .has_value());
  ok &= expect(state->activations.empty());
  return ok;
}

// P5A1-MOVE-05: a source binding initialized to a nonexistent value
// rejects (the derived child fails the ValueRecord precondition).
bool moveRejectsUnknownValue() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeM = f.typeOf("M");
  if (!expect(typeM.has_value()))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeM,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20},
               SemanticType::builtin(BuiltinTypeKind::VectorFloat64))};
  const std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{99}, BindingId{5})};
  const std::vector<AggregateValueRecord> graph{};
  const auto source = sourceFlowOf(
      BindingId{5},
      SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
      ValueInstanceId{99});

  ok = expect(!dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
                        *f.context, values, cleanup, graph, *state,
                        source, SourceLocalRootProvenance{})
                        .has_value());
  ok &= expect(state->activations.empty());
  return ok;
}

// P5A1-MOVE-06: a source binding of the wrong type rejects.
bool moveRejectsWrongBindingType() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeM = f.typeOf("M");
  if (!expect(typeM.has_value()))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeM,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20},
               SemanticType::builtin(BuiltinTypeKind::VectorFloat64))};
  const std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{20}, BindingId{5})};
  const std::vector<AggregateValueRecord> graph{};
  const auto source = sourceFlowOf(
      BindingId{5}, SemanticType::builtin(BuiltinTypeKind::Int64),
      ValueInstanceId{20});

  ok = expect(!dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
                        *f.context, values, cleanup, graph, *state,
                        source, SourceLocalRootProvenance{})
                        .has_value());
  ok &= expect(state->activations.empty());
  return ok;
}

// P5A1-MOVE-07: an already moved-from source cannot prepare a field.
bool moveRejectsMovedFromSource() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeM = f.typeOf("M");
  if (!expect(typeM.has_value()))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeM,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20},
               SemanticType::builtin(BuiltinTypeKind::VectorFloat64))};
  const std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{20}, BindingId{5})};
  const std::vector<AggregateValueRecord> graph{};
  const SourceBindingFlowFact movedFrom{
      DataflowBindingFact{
          BindingId{5},
          SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
          InitState::Uninitialized, IdentityState::none()},
      SourceAbsentCauseSummary{},
      SourceSpan{},
      SourceOwnershipFlowState::Owned,
      IdentityState::unknown(),
      CallCapabilityValidity::Valid};

  ok = expect(!dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
                        *f.context, values, cleanup, graph, *state,
                        movedFrom, SourceLocalRootProvenance{})
                        .has_value());
  ok &= expect(state->activations.empty());
  return ok;
}

// P5A1-MOVE-09: no remaining field rejects (ordinal is structural).
bool moveBeyondSchemaRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeM = f.typeOf("M");
  if (!expect(typeM.has_value()))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeM,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20},
               SemanticType::builtin(BuiltinTypeKind::VectorFloat64)),
      recordOf(ValueInstanceId{21},
               SemanticType::builtin(BuiltinTypeKind::VectorFloat64))};
  std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{20}, BindingId{5}),
      obligationOf(ValueInstanceId{21}, BindingId{6})};
  const std::vector<AggregateValueRecord> graph{};
  const auto source = sourceFlowOf(
      BindingId{5},
      SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
      ValueInstanceId{20});

  const auto first = dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
      *f.context, values, cleanup, graph, *state, source, SourceLocalRootProvenance{});
  if (!expect(first.has_value()))
    return false;

  const auto secondSource = sourceFlowOf(
      BindingId{6},
      SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
      ValueInstanceId{21});
  ok = expect(!dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
                        *f.context, values, cleanup, graph, first->state,
                        secondSource, SourceLocalRootProvenance{})
                        .has_value());
  return ok;
}

// P5A1-MOVE-10: replay with a stale source fact rejects — after the
// transition is applied, the obligation is staging-carried, so the old
// "Initialized + binding-carried" proof no longer holds.
bool moveReplayRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeM = f.typeOf("M");
  if (!expect(typeM.has_value()))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeM,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20},
               SemanticType::builtin(BuiltinTypeKind::VectorFloat64))};
  std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{20}, BindingId{5})};
  const std::vector<AggregateValueRecord> graph{};
  const auto source = sourceFlowOf(
      BindingId{5},
      SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
      ValueInstanceId{20});

  const auto first = dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
      *f.context, values, cleanup, graph, *state, source, SourceLocalRootProvenance{});
  if (!expect(first.has_value()) ||
      !expect(first->rehomedCleanup.has_value()))
    return false;

  // Apply the transition.
  for (auto& obligation : cleanup)
    if (obligation.value == ValueInstanceId{20})
      obligation = *first->rehomedCleanup;

  // Replay attempt with the ORIGINAL (stale) source fact: ownership
  // proof now fails because the binding no longer carries the
  // obligation. (It would also fail on the exhausted schema here.)
  ok = expect(!dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
                        *f.context, values, cleanup, graph, *state,
                        source, SourceLocalRootProvenance{})
                        .has_value());
  return ok;
}

// P5A1-MOVE-11 / MOVE-12 + Consume non-resurrection at the production
// boundary: after a successful Move activation, failure cleanup retires
// the child; the source stays MovedFrom.
bool moveFailureKeepsSourceMovedFrom() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeM = f.typeOf("M");
  if (!expect(typeM.has_value()))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeM,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20},
               SemanticType::builtin(BuiltinTypeKind::VectorFloat64))};
  std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{20}, BindingId{5})};
  const std::vector<AggregateValueRecord> graph{};
  const auto source = sourceFlowOf(
      BindingId{5},
      SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
      ValueInstanceId{20});

  const auto moved = dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
      *f.context, values, cleanup, graph, *state, source, SourceLocalRootProvenance{});
  if (!expect(moved.has_value()) ||
      !expect(moved->rehomedCleanup.has_value()))
    return false;
  for (auto& obligation : cleanup)
    if (obligation.value == ValueInstanceId{20})
      obligation = *moved->rehomedCleanup;
  const BindingFact sourceAfter = moved->sourceAfter;

  const auto failing = enterAggregateConstructionFailure(
      moved->state,
      AggregateConstructionFailureKind::CleanupOwnershipUnavailable);
  if (!expect(failing.has_value()))
    return false;

  const std::vector<AggregateChildCleanupObligation> childObligations{};
  const auto cleaned = cleanupFailedAggregateConstruction(
      *f.context, values, cleanup, childObligations, graph, *failing);
  if (!expect(cleaned.has_value()))
    return false;

  ok &= expect(cleaned->retiredExternalCleanup.size() == 1);
  ok &= expect(cleaned->retiredExternalCleanup[0].value ==
               ValueInstanceId{20});
  // The source binding remains moved-from; nothing restores it.
  ok &= expect(sourceAfter.init == InitState::Uninitialized);
  ok &= expect(sourceAfter.identity == IdentityState::none());
  return ok;
}

// L1 nested: a published M aggregate installed into N's Move field via
// the Move lane; later failure retires the whole subtree exactly once.
bool nestedMoveActivatesAndCleansUp() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeM = f.typeOf("M");
  const auto typeN = f.typeOf("N");
  if (!expect(typeM.has_value()) || !expect(typeN.has_value()))
    return false;
  const auto* n = f.desc("N");
  if (!expect(n != nullptr))
    return false;

  const std::array children{ValueInstanceId{61}};
  const auto formed = formAggregateValue(*f.context, *typeM,
                                         ValueInstanceId{60}, children);
  if (!expect(formed.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{61},
               SemanticType::builtin(BuiltinTypeKind::VectorFloat64)),
      recordOf(ValueInstanceId{60}, *typeM)};
  const std::vector<AggregateValueRecord> graph{formed->record};
  std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{60}, BindingId{9})};

  const auto state = beginAggregateConstruction(*f.context, *typeN,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const auto source = sourceFlowOf(BindingId{9}, *typeM,
                                         ValueInstanceId{60});
  const auto moved = dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
      *f.context, values, cleanup, graph, *state, source, SourceLocalRootProvenance{});
  if (!expect(moved.has_value()))
    return false;
  ok &= expect(moved->state.activations[0].field == n->fields[0].id);
  ok &= expect(moved->state.activations[0].cleanupCarried);
  if (!expect(moved->rehomedCleanup.has_value()))
    return false;
  for (auto& obligation : cleanup)
    if (obligation.value == ValueInstanceId{60})
      obligation = *moved->rehomedCleanup;

  const auto failing = enterAggregateConstructionFailure(
      moved->state, AggregateConstructionFailureKind::NoRemainingField);
  if (!expect(failing.has_value()))
    return false;

  const auto cleaned = cleanupFailedAggregateConstruction(
      *f.context, values, cleanup, formed->childObligations, graph,
      *failing);
  if (!expect(cleaned.has_value()))
    return false;
  ok &= expect(cleaned->retiredExternalCleanup.size() == 1);
  ok &= expect(cleaned->retiredChildObligations.size() == 1);
  ok &= expect(cleaned->retiredChildObligations[0] ==
               AggregateChildCleanupObligation{ValueInstanceId{61},
                                               ValueInstanceId{60},
                                               false});
  return ok;
}

// 5A-X05: a foreign-universe finalized nominal is rejected — it is not
// a nominal of THIS program.
bool foreignUniverseNominalRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  TypeUniverse foreign;
  const auto decl = foreign.declareNominalType();
  const auto instance = foreign.canonicalInstance(decl);
  if (!expect(instance.has_value()))
    return false;
  const auto finalized = foreign.finalizeNominalType(
      *instance,
      std::array{SemanticType::builtin(BuiltinTypeKind::Float64)});
  if (!expect(finalized.has_value()))
    return false;

  ok &= expect(!beginAggregateConstruction(
                    *f.context, SemanticType::nominal(*instance),
                    kStaging)
                    .has_value());
  return ok;
}

// 5A-X06 / P5A1-MODE-05: the same textual struct formed in another
// SourceProgramTypeContext belongs to a different nominal identity
// domain and is rejected by the production construction boundary.
bool foreignDomainSameNameRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  SourceProgramTypeContext other;
  other.formNominalTypes(parseDualJSource(kSource));
  ok &= expect(other.nominalFormationSucceeded());
  const auto* otherB = other.findNominalType("B");
  if (!expect(otherB != nullptr))
    return false;

  ok &= expect(!beginAggregateConstruction(
                    *f.context, SemanticType::nominal(otherB->instance),
                    kStaging)
                    .has_value());
  return ok;
}

// 5A-X07: storage/layout facts do not affect preparation or
// activation — a source record with a storage attachment behaves
// identically to one without.
bool storageIrrelevantToPreparation() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeB = f.typeOf("B");
  if (!expect(typeB.has_value()))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeB,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> withStorage{ValueRecord{
      ValueInstanceId{10},
      SemanticType::builtin(BuiltinTypeKind::Float64),
      StorageObjectId{77}}};
  const std::vector<ValueRecord> withoutStorage{
      recordOf(ValueInstanceId{10},
               SemanticType::builtin(BuiltinTypeKind::Float64))};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};

  Mint mintA{100};
  const auto a = dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
      *f.context, withStorage, cleanup, graph, *state,
      sourceFlowOf(BindingId{5},
                   SemanticType::builtin(BuiltinTypeKind::Float64),
                   ValueInstanceId{10}),
      SourceLocalRootProvenance{}, mintA);
  Mint mintB{100};
  const auto b = dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
      *f.context, withoutStorage, cleanup, graph, *state,
      sourceFlowOf(BindingId{5},
                   SemanticType::builtin(BuiltinTypeKind::Float64),
                   ValueInstanceId{10}),
      SourceLocalRootProvenance{}, mintB);
  if (!expect(a.has_value()) || !expect(b.has_value()))
    return false;
  ok &= expect(a->state == b->state);
  ok &= expect(a->child == b->child);
  ok &= expect(a->createdExternalCleanup == b->createdExternalCleanup);
  return ok;
}

} // namespace

// P5A3-COPY-READ-01..05 + P5A3-COPY-MOVE-01..03: canonical Copy source
// observation authority. Copy requires Read only — NEVER MoveOut,
// NEVER Owned. Borrowed and caller-retained readable sources are legal
// Copy sources, and the source stays unchanged after the Copy. This is
// the discriminator evidence that the Copy lane was not mechanically
// copied from the Move lane.
bool copySourceObservationAuthority() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeB = f.typeOf("B");
  const auto typeM = f.typeOf("M");
  if (!expect(typeB.has_value()) || !expect(typeM.has_value()))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeB,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{10},
               SemanticType::builtin(BuiltinTypeKind::Float64))};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};
  const auto floatType =
      SemanticType::builtin(BuiltinTypeKind::Float64);

  // READ-01: canonical local Owned root + Read -> Copy succeeds.
  Mint mintA{100};
  const auto local = dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
      *f.context, values, cleanup, graph, *state,
      sourceFlowOf(BindingId{1}, floatType, ValueInstanceId{10}),
      SourceLocalRootProvenance{}, mintA);
  if (!expect(local.has_value()))
    return false;
  ok &= expect(local->child == ValueInstanceId{100});

  // READ-02: caller-retained Read -> Copy succeeds.
  Mint mintB{200};
  const auto crRead = dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
      *f.context, values, cleanup, graph, *state,
      sourceFlowOf(BindingId{2}, floatType, ValueInstanceId{10},
                   SourceOwnershipFlowState::Borrowed),
      SourceCallerRetainedProvenance{AccessPermission::Read}, mintB);
  ok &= expect(crRead.has_value());

  // READ-03: caller-retained Mutate (Read authority included) -> Copy
  // succeeds.
  Mint mintC{300};
  const auto crMutate = dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
      *f.context, values, cleanup, graph, *state,
      sourceFlowOf(BindingId{3}, floatType, ValueInstanceId{10},
                   SourceOwnershipFlowState::Borrowed),
      SourceCallerRetainedProvenance{AccessPermission::Mutate}, mintC);
  ok &= expect(crMutate.has_value());

  // READ-04 (HARD positive control): a legal Borrowed source with Read
  // authority -> Copy succeeds. Copy was NOT tightened to Owned-only.
  Mint mintD{400};
  const auto borrowed = dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
      *f.context, values, cleanup, graph, *state,
      sourceFlowOf(BindingId{4}, floatType, ValueInstanceId{10},
                   SourceOwnershipFlowState::Borrowed),
      SourceLocalRootProvenance{}, mintD);
  if (!expect(borrowed.has_value()))
    return false;
  ok &= expect(borrowed->child == ValueInstanceId{400});

  // COPY-MOVE-01: the SAME borrowed readable source cannot Move —
  // moveOut == false for borrowed roots, while Copy succeeds.
  const auto stateM = beginAggregateConstruction(*f.context, *typeM,
                                                 kStaging);
  if (!expect(stateM.has_value()))
    return false;
  const std::vector<ValueRecord> moveValues{
      recordOf(ValueInstanceId{20},
               SemanticType::builtin(BuiltinTypeKind::VectorFloat64))};
  const auto borrowedMove = sourceFlowOf(
      BindingId{4},
      SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
      ValueInstanceId{20}, SourceOwnershipFlowState::Borrowed);
  ok &= expect(!dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel(
                    *f.context, moveValues, cleanup, graph, *stateM,
                    borrowedMove, SourceLocalRootProvenance{})
                    .has_value());

  // COPY-MOVE-02: caller-retained Read derives read=true, moveOut=false
  // — Copy is authorized by Read alone; MoveOut stays false.
  const auto crReadAuthority = deriveRootPlaceAuthority(
      sourceFlowOf(BindingId{2}, floatType, ValueInstanceId{10},
                   SourceOwnershipFlowState::Borrowed),
      SourceCallerRetainedProvenance{AccessPermission::Read});
  if (!expect(crReadAuthority.has_value()))
    return false;
  ok &= expect(crReadAuthority->read && !crReadAuthority->moveOut);

  // COPY-MOVE-03 / READ-05: an Owned source Copy produces NO source
  // transition — the caller's canonical snapshot stays initialized and
  // the source registry is untouched.
  const auto ownedSnapshot =
      sourceFlowOf(BindingId{1}, floatType, ValueInstanceId{10});
  Mint mintE{500};
  const auto ownedCopy = dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
      *f.context, values, cleanup, graph, *state, ownedSnapshot,
      SourceLocalRootProvenance{}, mintE);
  ok &= expect(ownedCopy.has_value());
  ok &= expect(ownedSnapshot.core.init == InitState::Initialized);
  ok &= expect(ownedSnapshot.core.identity ==
               IdentityState::exact(ValueInstanceId{10}));
  ok &= expect(values.size() == 1);
  ok &= expect(values[0].value == ValueInstanceId{10});
  return ok;
}

// P5A3-COPY-AUTH-02..10 (+ atomicity): observation-authority attacks.
// A registry-visible ValueInstance is not a Copy source; only the
// canonical readable source derives one, and every rejection leaves the
// caller world unchanged and NEVER touches the mint (poison counting
// mint: any invocation during a rejection is itself a failure).
//
// Unrepresentable cases (recorded, not faked):
//   - AUTH-01: bare source id — compile-time firewall above.
//   - AUTH-02 (read == false): every resolved provenance role derives
//     read == true in the frozen authority derivation, so the read gate
//     in the production lane is a defensive check; the rejectable
//     non-readable states (unknown ownership) return nullopt from the
//     derivation itself.
//   - AUTH-06 (foreign provenance): SourceRootProvenance is a closed
//     two-form variant (compile-time enforced above).
//   - AUTH-07 (foreign semantic domain): NOT a separate runtime case.
//     The frozen certificates foreignUniverseNominalRejected() and
//     foreignDomainSameNameRejected() below already prove that the same
//     logical spelling/schema formed in a different semantic
//     domain/universe (a different NominalTypeInstanceId) is rejected
//     by the identity/domain authority. The Copy lane's foreign-domain
//     rejection is THE SAME authority: a foreign nominal IS a different
//     SemanticType (nominal instance ids are domain-scoped by the
//     frozen TypeUniverse), so the lane's source.type != expected.type
//     gate is the nominal-identity/domain gate; there is no separate
//     domain check and none is needed. A builtin-vs-nominal
//     spelling-only case would add nothing and is deliberately not
//     duplicated.
//   - AUTH-08 (stale-but-registry-live current-binding attack): since
//     Phase 5A.3-D there is NO public mutating 5A source-authority
//     surface at all — the fact-based kernels AND the coordinate
//     wrappers live only in dualj::source::detail with explicit
//     preconditions (compile-time firewalls above). The stale fact is
//     an EARLIER SourceFlowPoint's snapshot of the same binding; at
//     the detail-kernel boundary a hand-forged stale aggregate is
//     structurally indistinguishable from the current fact (the frozen
//     fact carries no point token; probe-verified in the 5A.3 record),
//     so the kernel test deliberately asserts NO fake rejection for
//     it. The positive control below pins that the kernel authorizes
//     the CURRENT fact while both V7 and V10 are registry-live.
bool copyObservationAuthorityAttacks() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeB = f.typeOf("B");
  if (!expect(typeB.has_value()))
    return false;

  const auto state = beginAggregateConstruction(*f.context, *typeB,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{10},
               SemanticType::builtin(BuiltinTypeKind::Float64))};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};
  const auto floatType =
      SemanticType::builtin(BuiltinTypeKind::Float64);

  // AUTH-03: the REAL ordinary-uninitialized source fact (frozen
  // NeverInitialized encoding, non-empty cause bits) rejects. The
  // old AUTH-03/04 fixture carried an EMPTY SourceAbsentCauseSummary,
  // which the frozen environment invariant
  // isSourceFlowEnvironmentWellFormed marks malformed — it proved
  // nothing about the real uninitialized encoding.
  const auto uninitialized =
      uninitializedSourceFlowOf(BindingId{5}, floatType);
  ok &= expect(uninitialized.core.init == InitState::Uninitialized);
  ok &= expect(uninitialized.absentCauses.contains(
      SourceAbsentCause::NeverInitialized));
  ok &= expect(!uninitialized.absentCauses.contains(
      SourceAbsentCause::MovedFrom));
  CountingMint mintA{};
  ok &= expect(!dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
                    *f.context, values, cleanup, graph, *state,
                    uninitialized, SourceLocalRootProvenance{}, mintA)
                    .has_value());
  ok &= expect(mintA.calls == 0); // poison: rejection never minted

  // AUTH-04: the REAL moved-from source fact (frozen MovedFrom
  // encoding, movedFromWitness) rejects. Both non-initialized
  // encodings reject through the SAME gate (core.init !=
  // Initialized): the boundary deliberately does not consult the cause
  // witness — observation of a non-initialized source is rejected
  // regardless of why it is absent. The two cases remain distinct
  // because the two frozen input encodings are distinct.
  const auto movedFrom = movedFromSourceFlowOf(BindingId{5}, floatType);
  ok &= expect(movedFrom.core.init == InitState::Uninitialized);
  ok &= expect(movedFrom.absentCauses.contains(SourceAbsentCause::MovedFrom));
  ok &= expect(!movedFrom.absentCauses.contains(
      SourceAbsentCause::NeverInitialized));
  ok &= expect(movedFrom.absentCauses.movedFromWitness.has_value());
  CountingMint mintA2{};
  ok &= expect(!dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
                    *f.context, values, cleanup, graph, *state,
                    movedFrom, SourceLocalRootProvenance{}, mintA2)
                    .has_value());
  ok &= expect(mintA2.calls == 0); // poison: rejection never minted

  // AUTH-05 (detached non-world identity): a fact whose derived exact
  // identity (V8) is NOT a registry value rejects — registry
  // visibility is not observation permission and the producer's
  // world-fact precondition fails. This is a real rejection, but it is
  // NOT the stale-current-binding case: V8 exists in no world state.
  CountingMint mintB{};
  ok &= expect(!dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
                    *f.context, values, cleanup, graph, *state,
                    sourceFlowOf(BindingId{5}, floatType,
                                 ValueInstanceId{8}),
                    SourceLocalRootProvenance{}, mintB)
                    .has_value());
  ok &= expect(mintB.calls == 0); // poison: rejection never minted

  // AUTH-08 positive control: the EXACT stale-attack world — V7 and
  // V10 both registry-live — with the CURRENT fact (exact V10). The
  // lane authorizes the current fact and copies V10 into a fresh
  // minted child; the mint runs exactly once. (The stale aggregate
  // B->V7 is not a production input; see the unrepresentable record
  // above and P5A3-COPY-AUTH-CERT-01.)
  const std::vector<ValueRecord> bothValues{
      recordOf(ValueInstanceId{7}, floatType),
      recordOf(ValueInstanceId{10}, floatType)};
  CountingMint mintCurrent{};
  const auto currentCopy = dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
      *f.context, bothValues, cleanup, graph, *state,
      sourceFlowOf(BindingId{5}, floatType, ValueInstanceId{10}),
      SourceLocalRootProvenance{}, mintCurrent);
  if (!expect(currentCopy.has_value()))
    return false;
  ok &= expect(currentCopy->child != ValueInstanceId{10});
  ok &= expect(currentCopy->child == ValueInstanceId{1001});
  ok &= expect(mintCurrent.calls == 1);

  // AUTH-09: correct BindingId but mismatched authoritative type
  // (fact claims Int64 while the field is Float64) rejects.
  CountingMint mintC{};
  ok &= expect(!dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel(
                    *f.context, values, cleanup, graph, *state,
                    sourceFlowOf(BindingId{5},
                                 SemanticType::builtin(
                                     BuiltinTypeKind::Int64),
                                 ValueInstanceId{10}),
                    SourceLocalRootProvenance{}, mintC)
                    .has_value());
  ok &= expect(mintC.calls == 0); // poison: rejection never minted

  // AUTH-10 + atomicity: every rejection above left the caller world
  // unchanged — no activation, no child publication, no cleanup delta,
  // no source-state mutation — and every rejection-path mint count is
  // zero (asserted per case above). The only successful mint in this
  // test is the authorized current-fact Copy (calls == 1), so the
  // zero-count poison assertions are non-vacuous.
  ok &= expect(state->activations.empty());
  ok &= expect(values.size() == 1);
  ok &= expect(values[0].value == ValueInstanceId{10});
  ok &= expect(cleanup.empty());
  ok &= expect(graph.empty());
  return ok;
}

// P5A3-COPY-AUTH-CERT-01 — point-container evidence for the 5A.3-C
// coupling. A SourceBindingFlowFact is the dataflow state of a binding
// at ONE recorded SourceFlowPoint{syntaxKind, span, before, after}; the
// flow analysis (analyzeSourceControlFlow /
// analyzeSourceFunctionControlFlow) is its ONLY producer. This
// certificate drives the REAL pipeline (parse -> lexical resolution ->
// flow analysis) and proves:
//   - the earlier point's before-fact carries the frozen ordinary
//     uninitialized encoding (cross-authenticates AUTH-03);
//   - a Move transfer's after-fact carries the frozen MovedFrom
//     encoding with a real witness span (cross-authenticates AUTH-04);
//   - at a LATER point the exact current-point lookup returns the
//     CURRENT fact (Initialized), while the stale earlier state is
//     bound to the earlier point — reachable only by naming it;
//   - compile-time: no point-omitting fact lookup exists.
// The Phase 5A.3-C production wrappers inline exactly this lookup
// (dualj::source::detail::currentPointFact), so a production
// invocation's fact is the fact of the point it names: the
// stale-but-registry-live substitution is inexpressible by API shape
// (no fact parameter) and every fail-closed rejection happens before
// any mint/mutation (P5A3-C-COPY-02..07 / P5A3-C-MOVE-02..05 below).

// Minimal canonical authority: make_vector() -> owned VectorFloat64
// (Move transfer); everything else unavailable. Mirrors the frozen
// SourceControlFlowAnalysisTest authority shape.
class CurrentnessFlowAuthority final : public SourceControlFlowAuthority {
public:
  [[nodiscard]] CallableResolution resolveInternal(
      CallableSymbolId, std::span<const FunctionResultValueType>,
      SourceSpan) const override {
    return {CallableResolutionStatus::EffectUnavailable, std::nullopt,
            "local contract unavailable"};
  }

  [[nodiscard]] CallableResolution resolveExternal(
      std::string_view name,
      std::span<const FunctionResultValueType> arguments,
      SourceSpan) const override {
    if ((name == "consume" || name == "touch" || name == "touch_v") &&
        arguments.size() == 1) {
      const bool consume = name == "consume";
      std::vector<ParameterContract> parameters;
      parameters.push_back(ParameterContract{
          ContractParameterIndex{0},
          consume ? BoundaryOwnership::OwnershipTransferred
                  : BoundaryOwnership::CallerRetains,
          consume ? std::optional<AccessPermission>{}
                  : std::optional<AccessPermission>{AccessPermission::Read},
          ShapePermission::ShapeStable, StoragePermission::StorageStable});
      CanonicalCallableContract contract{
          std::vector<FunctionResultValueType>{arguments.front()},
          FunctionResultValueType::unit(),
          std::move(parameters),
          ResultContract{ResultOwnership::Owned,
                         ResultRelation::semanticallyIndependent()},
          {}, {}, {},
          ObservableSemantics{IoPermission::NoIO, PanicPermission::NoPanic,
                              NumericContract::Strict},
          CallableCompletion::NormalOnly, std::nullopt};
      return {CallableResolutionStatus::Resolved,
              ResolvedCallable{ResolvedCallableIdentity::external(
                                   ExternalCallableId{2}),
                               std::move(contract)},
              {}};
    }
    if (name == "make_vector" && arguments.empty()) {
      const auto result =
          FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64);
      std::vector<ParameterContract> parameters;
      const auto transfer = std::optional<FunctionResultTransferMode>{
          FunctionResultTransferMode::Move};
      CanonicalCallableContract contract{
          std::vector<FunctionResultValueType>{},
          result,
          std::move(parameters),
          ResultContract{ResultOwnership::Owned,
                         ResultRelation::semanticallyIndependent()},
          {}, {}, {},
          ObservableSemantics{IoPermission::NoIO, PanicPermission::NoPanic,
                              NumericContract::Strict},
          CallableCompletion::NormalOnly, transfer};
      return {CallableResolutionStatus::Resolved,
              ResolvedCallable{ResolvedCallableIdentity::external(
                                   ExternalCallableId{1}),
                               std::move(contract)},
              {}};
    }
    return {CallableResolutionStatus::UnknownCallable, std::nullopt,
            "unknown callable"};
  }

  [[nodiscard]] SourceFlowIterationResolution
  resolveIteration(SourceFlowValueType, SourceSpan) const override {
    return {SourceFlowIterationResolutionKind::Unknown, std::nullopt};
  }
};

[[nodiscard]] const SourceControlFlowFunctionResult*
findFlowFunction(const SourceLexicalResolutionResult& lexical,
                 const SourceControlFlowAnalysisResult& flow,
                 std::string_view name) {
  for (const auto& callable : lexical.callables)
    if (callable.name == name)
      return flow.findFunction(callable.id);
  return nullptr;
}

void collectAssignments(const SourceSyntaxNode& node,
                        std::vector<const SourceSyntaxNode*>& out) {
  if (node.kind == SourceSyntaxKind::Assignment)
    out.push_back(&node);
  for (const auto& child : node.children)
    collectAssignments(*child, out);
}

[[nodiscard]] std::optional<SourceBindingFlowFact>
factOf(const SourceFlowEnvironment& environment, BindingId binding) {
  return environment.find(binding);
}

[[nodiscard]] std::optional<BindingId>
bindingOf(const SourceLexicalResolutionResult& lexical,
          std::string_view name) {
  for (const auto& declaration : lexical.declarations)
    if (declaration.name == name && declaration.binding.has_value())
      return *declaration.binding;
  return std::nullopt;
}

bool copySourceFactCurrentnessByProductionCertificate() {
  bool ok = true;

  // 1. Real producer: rebinding program. P1 = first assignment (before:
  //    ordinary uninitialized), P2 = second assignment (before:
  //    Initialized — the CURRENT fact at that point).
  const auto rebind = parseDualJSource("function rebind_flow() -> Unit\n"
                                       "  Float64 x\n"
                                       "  x = 1.0\n"
                                       "  x = 2.0\n"
                                       "end\n");
  if (!expect(rebind.complete()))
    return false;
  const auto rebindLexical = resolveSourceSyntaxLexically(rebind);
  CurrentnessFlowAuthority authority;
  const auto rebindFlow =
      analyzeSourceControlFlowIntrinsicOnly(rebind, rebindLexical, authority);
  const auto* rebindFunction =
      findFlowFunction(rebindLexical, rebindFlow, "rebind_flow");
  if (!expect(rebindFunction != nullptr))
    return false;
  const auto xBinding = bindingOf(rebindLexical, "x");
  if (!expect(xBinding.has_value()))
    return false;

  std::vector<const SourceSyntaxNode*> assignments;
  for (const auto& root : rebind.roots)
    collectAssignments(*root, assignments);
  if (!expect(assignments.size() == 2))
    return false;

  const auto* first = rebindFunction->findFlowPoint(
      assignments[0]->span, SourceSyntaxKind::Assignment);
  const auto* second = rebindFunction->findFlowPoint(
      assignments[1]->span, SourceSyntaxKind::Assignment);
  if (!expect(first != nullptr) || !expect(second != nullptr))
    return false;
  if (!expect(first->beforeReachable()) ||
      !expect(second->beforeReachable()))
    return false;
  const auto firstBefore = rebindFunction->beforeEnvironment(*first);
  const auto secondBefore = rebindFunction->beforeEnvironment(*second);
  if (!expect(firstBefore.has_value()) || !expect(secondBefore.has_value()))
    return false;
  const auto firstFact = factOf(*firstBefore, *xBinding);
  const auto secondFact = factOf(*secondBefore, *xBinding);
  if (!expect(firstFact.has_value()) || !expect(secondFact.has_value()))
    return false;

  // The earlier point's before-fact is the frozen ordinary
  // uninitialized encoding (AUTH-03 cross-authentication).
  ok &= expect(firstFact->core.init == InitState::Uninitialized);
  ok &= expect(firstFact->core.identity == IdentityState::none());
  ok &= expect(firstFact->absentCauses.contains(
      SourceAbsentCause::NeverInitialized));
  ok &= expect(firstFact->absentCauses.neverInitializedWitness.has_value());

  // The LATER point's before-fact is the CURRENT fact: Initialized.
  // The stale earlier state is reachable only by naming the earlier
  // point — the current-point lookup cannot return it.
  ok &= expect(secondFact->core.init == InitState::Initialized);

  // Both recorded environments satisfy the frozen well-formedness
  // invariant (a non-initialized fact has non-empty cause bits).
  ok &= expect(isSourceFlowEnvironmentWellFormedIntrinsicOnly(*firstBefore));
  ok &= expect(isSourceFlowEnvironmentWellFormedIntrinsicOnly(*secondBefore));

  // 2. Real producer: Move transfer program. After `y = x`, the
  //    source's after-fact is the frozen MovedFrom encoding with a real
  //    witness span (AUTH-04 cross-authentication).
  const auto moveProgram = parseDualJSource("function move_flow() -> Unit\n"
                                            "  VectorFloat64 x\n"
                                            "  x = make_vector()\n"
                                            "  VectorFloat64 y\n"
                                            "  y = x\n"
                                            "end\n");
  if (!expect(moveProgram.complete()))
    return false;
  const auto moveLexical = resolveSourceSyntaxLexically(moveProgram);
  const auto moveFlow =
      analyzeSourceControlFlowIntrinsicOnly(moveProgram, moveLexical, authority);
  const auto* moveFunction =
      findFlowFunction(moveLexical, moveFlow, "move_flow");
  if (!expect(moveFunction != nullptr))
    return false;
  const auto moveXBinding = bindingOf(moveLexical, "x");
  if (!expect(moveXBinding.has_value()))
    return false;

  std::vector<const SourceSyntaxNode*> moveAssignments;
  for (const auto& root : moveProgram.roots)
    collectAssignments(*root, moveAssignments);
  if (!expect(moveAssignments.size() == 2))
    return false;
  const auto* transfer = moveFunction->findFlowPoint(
      moveAssignments[1]->span, SourceSyntaxKind::Assignment);
  if (!expect(transfer != nullptr))
    return false;
  const auto afterTransfer = moveFunction->afterEnvironment(*transfer);
  if (!expect(afterTransfer.has_value()))
    return false;
  const auto movedSource = factOf(*afterTransfer, *moveXBinding);
  if (!expect(movedSource.has_value()))
    return false;
  ok &= expect(movedSource->core.init == InitState::Uninitialized);
  ok &= expect(movedSource->absentCauses.contains(SourceAbsentCause::MovedFrom));
  ok &= expect(movedSource->absentCauses.movedFromWitness.has_value());
  return ok;
}

// Compile-time firewall (P5A3-COPY-AUTH-CERT-01c): there is no
// point-omitting fact lookup — the exact current-point
// (span + syntaxKind) pair is the ONLY retrieval key in the frozen flow
// result, so a stale fact cannot be obtained without naming the stale
// point.
template <typename R>
concept HasPointOmittingFactLookup = requires(R result, SourceSpan span) {
  result.findFlowPoint(span);
};
static_assert(!HasPointOmittingFactLookup<SourceControlFlowFunctionResult>);

void collectCalls(const SourceSyntaxNode& node,
                  std::vector<const SourceSyntaxNode*>& out) {
  if (node.kind == SourceSyntaxKind::Call)
    out.push_back(&node);
  for (const auto& child : node.children)
    collectCalls(*child, out);
}

// P5A3-C-COPY-02..07 (Phase 5A.3-D reframing): DETAIL-LEVEL
// preconditioned-kernel behavior. The coordinate wrapper lives in
// dualj::source::detail; under its precondition (caller supplies the
// ACTUAL current flow/node/BindingId) it derives the named point's
// fact and the kernels reject fail-closed BEFORE any mint. These
// rejections are the kernels' honest responses to the coordinates
// they were handed — NOT production-authority rejections. All flows
// are produced by the REAL analysis pipeline; the same-flow
// wrong-node / cross-analysis / wrong-BindingId substitution audits
// are recorded separately in authorityCoordinateSubstitutionAudit().
bool copySourcePointCoupling() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeB = f.typeOf("B");
  if (!expect(typeB.has_value()))
    return false;
  const auto state = beginAggregateConstruction(*f.context, *typeB,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const auto floatType =
      SemanticType::builtin(BuiltinTypeKind::Float64);
  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{7}, floatType),
      recordOf(ValueInstanceId{10}, floatType)};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};
  CurrentnessFlowAuthority authority;

  // 1. Rebinding program: P1 (x uninitialized) and P2 (x Initialized).
  const auto rebind = parseDualJSource("function rebind_flow() -> Unit\n"
                                       "  Float64 x\n"
                                       "  x = 1.0\n"
                                       "  x = 2.0\n"
                                       "end\n");
  if (!expect(rebind.complete()))
    return false;
  const auto rebindLexical = resolveSourceSyntaxLexically(rebind);
  const auto rebindFlow =
      analyzeSourceControlFlowIntrinsicOnly(rebind, rebindLexical, authority);
  const auto* rebindFunction =
      findFlowFunction(rebindLexical, rebindFlow, "rebind_flow");
  if (!expect(rebindFunction != nullptr))
    return false;
  const auto xBinding = bindingOf(rebindLexical, "x");
  if (!expect(xBinding.has_value()))
    return false;
  std::vector<const SourceSyntaxNode*> assignments;
  for (const auto& root : rebind.roots)
    collectAssignments(*root, assignments);
  if (!expect(assignments.size() == 2))
    return false;

  // P5A3-C-COPY-02: at P1 the production wrapper consumes P1's own
  // fact (ordinary uninitialized) -> init gate rejects BEFORE mint.
  CountingMint mintP1{};
  ok &= expect(!dualj::source::detail::copyPrepareAndActivateNextAggregateField(
                    *f.context, values, cleanup, graph, *state,
                    *rebindFunction, *assignments[0], *xBinding,
                    SourceLocalRootProvenance{}, mintP1)
                    .has_value());
  ok &= expect(mintP1.calls == 0);

  // P5A3-C-COPY-03: at P2 the production wrapper consumes P2's own
  // fact (Initialized). The frozen abstract analysis carries no exact
  // identity for the fresh value, so the operation fails closed at the
  // derived-identity gate — still BEFORE any mint. The CURRENT fact is
  // the only fact this invocation can consume: presenting the stale P1
  // fact has no API expression at all.
  CountingMint mintP2{};
  ok &= expect(!dualj::source::detail::copyPrepareAndActivateNextAggregateField(
                    *f.context, values, cleanup, graph, *state,
                    *rebindFunction, *assignments[1], *xBinding,
                    SourceLocalRootProvenance{}, mintP2)
                    .has_value());
  ok &= expect(mintP2.calls == 0);

  // The derivation itself is exact: currentPointFact returns P1's fact
  // at P1 and P2's fact at P2 — the stale fact is bound to P1's point
  // and the current-point lookup at P2 cannot return it.
  const auto p1Fact = dualj::source::detail::currentPointFact(
      *rebindFunction, *assignments[0], *xBinding);
  const auto p2Fact = dualj::source::detail::currentPointFact(
      *rebindFunction, *assignments[1], *xBinding);
  if (!expect(p1Fact.has_value()) || !expect(p2Fact.has_value()))
    return false;
  ok &= expect(p1Fact->core.init == InitState::Uninitialized);
  ok &= expect(p2Fact->core.init == InitState::Initialized);

  // 2. Type-mismatch world: Int64 y Initialized at the touch point.
  const auto typed = parseDualJSource("function typed_flow() -> Unit\n"
                                      "  Int64 y\n"
                                      "  y = 2\n"
                                      "  touch(y)\n"
                                      "end\n");
  if (!expect(typed.complete()))
    return false;
  const auto typedLexical = resolveSourceSyntaxLexically(typed);
  const auto typedFlow =
      analyzeSourceControlFlowIntrinsicOnly(typed, typedLexical, authority);
  const auto* typedFunction =
      findFlowFunction(typedLexical, typedFlow, "typed_flow");
  if (!expect(typedFunction != nullptr))
    return false;
  const auto yBinding = bindingOf(typedLexical, "y");
  if (!expect(yBinding.has_value()))
    return false;
  std::vector<const SourceSyntaxNode*> typedCalls;
  for (const auto& root : typed.roots)
    collectCalls(*root, typedCalls);
  if (!expect(typedCalls.size() == 1))
    return false;

  // P5A3-C-COPY-04: a BindingId with no visible fact at the named
  // point fails closed at the structural lookup gate — BEFORE any
  // mint. (An id from another analysis run would not be production-
  // realistic: per-run binding id spaces collide across runs, so an
  // explicitly never-issued id is the honest absent-binding probe.)
  const auto absentBinding = BindingId{9999};
  CountingMint mintAbsent{};
  ok &= expect(!dualj::source::detail::copyPrepareAndActivateNextAggregateField(
                    *f.context, values, cleanup, graph, *state,
                    *rebindFunction, *assignments[1], absentBinding,
                    SourceLocalRootProvenance{}, mintAbsent)
                    .has_value());
  ok &= expect(mintAbsent.calls == 0);
  ok &= expect(!dualj::source::detail::currentPointFact(
                    *rebindFunction, *assignments[1], absentBinding)
                    .has_value());

  // P5A3-C-COPY-05: source type mismatch through the production
  // wrapper (Int64 fact vs authoritative Float64 field) -> type gate
  // rejects BEFORE any mint.
  CountingMint mintType{};
  ok &= expect(!dualj::source::detail::copyPrepareAndActivateNextAggregateField(
                    *f.context, values, cleanup, graph, *state,
                    *typedFunction, *typedCalls[0], *yBinding,
                    SourceLocalRootProvenance{}, mintType)
                    .has_value());
  ok &= expect(mintType.calls == 0);

  // 3. Real moved-from world: x (VectorFloat64) consumed by a call;
  //    the next point's before-fact is the frozen MovedFrom encoding.
  const auto consumeProgram = parseDualJSource(
      "function consume_flow() -> Unit\n"
      "  VectorFloat64 x\n"
      "  x = make_vector()\n"
      "  consume(consuming x)\n"
      "  touch_v(x)\n"
      "end\n");
  if (!expect(consumeProgram.complete()))
    return false;
  const auto consumeLexical = resolveSourceSyntaxLexically(consumeProgram);
  const auto consumeFlow =
      analyzeSourceControlFlowIntrinsicOnly(consumeProgram, consumeLexical, authority);
  const auto* consumeFunction =
      findFlowFunction(consumeLexical, consumeFlow, "consume_flow");
  if (!expect(consumeFunction != nullptr))
    return false;
  const auto consumeXBinding = bindingOf(consumeLexical, "x");
  if (!expect(consumeXBinding.has_value()))
    return false;
  // Calls: make_vector(), consume(x), touch_v(x) — the last one's
  // before-fact is the moved-from encoding.
  std::vector<const SourceSyntaxNode*> consumeCalls;
  for (const auto& root : consumeProgram.roots)
    collectCalls(*root, consumeCalls);
  if (!expect(consumeCalls.size() == 3))
    return false;
  const auto movedFact = dualj::source::detail::currentPointFact(
      *consumeFunction, *consumeCalls[2], *consumeXBinding);
  if (!expect(movedFact.has_value()))
    return false;
  ok &= expect(movedFact->core.init == InitState::Uninitialized);
  ok &= expect(movedFact->absentCauses.contains(SourceAbsentCause::MovedFrom));

  // P5A3-C-COPY-06: the real moved-from source rejects through the
  // production wrapper BEFORE any mint.
  CountingMint mintMoved{};
  ok &= expect(!dualj::source::detail::copyPrepareAndActivateNextAggregateField(
                    *f.context, values, cleanup, graph, *state,
                    *consumeFunction, *consumeCalls[2], *consumeXBinding,
                    SourceLocalRootProvenance{}, mintMoved)
                    .has_value());
  ok &= expect(mintMoved.calls == 0);

  // P5A3-C-COPY-07 + atomicity: the stale-attack world (V7 + V10
  // live) and the construction state are untouched by every rejection.
  ok &= expect(state->activations.empty());
  ok &= expect(values.size() == 2);
  ok &= expect(values[0].value == ValueInstanceId{7});
  ok &= expect(values[1].value == ValueInstanceId{10});
  ok &= expect(cleanup.empty());
  ok &= expect(graph.empty());
  return ok;
}

// P5A3-C-MOVE-02..05 (Phase 5A.3-D reframing): DETAIL-LEVEL
// preconditioned-kernel behavior for the Move coordinate wrapper.
// Phase 5A.2 Move SEMANTICS are unchanged; every fail-closed rejection
// leaves the construction state and every registry untouched. Same
// precondition framing as the Copy case above.
bool moveSourcePointCoupling() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeM = f.typeOf("M");
  if (!expect(typeM.has_value()))
    return false;
  const auto state = beginAggregateConstruction(*f.context, *typeM,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20},
               SemanticType::builtin(BuiltinTypeKind::VectorFloat64))};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};
  CurrentnessFlowAuthority authority;

  const auto moveProgram = parseDualJSource("function move_flow() -> Unit\n"
                                            "  VectorFloat64 x\n"
                                            "  x = make_vector()\n"
                                            "  VectorFloat64 y\n"
                                            "  y = x\n"
                                            "end\n");
  if (!expect(moveProgram.complete()))
    return false;
  const auto moveLexical = resolveSourceSyntaxLexically(moveProgram);
  const auto moveFlow =
      analyzeSourceControlFlowIntrinsicOnly(moveProgram, moveLexical, authority);
  const auto* moveFunction =
      findFlowFunction(moveLexical, moveFlow, "move_flow");
  if (!expect(moveFunction != nullptr))
    return false;
  const auto xBinding = bindingOf(moveLexical, "x");
  const auto yBinding = bindingOf(moveLexical, "y");
  if (!expect(xBinding.has_value()) || !expect(yBinding.has_value()))
    return false;
  std::vector<const SourceSyntaxNode*> assignments;
  for (const auto& root : moveProgram.roots)
    collectAssignments(*root, assignments);
  if (!expect(assignments.size() == 2))
    return false;

  // P5A3-C-MOVE-02: at P1 the production wrapper consumes P1's own
  // fact (ordinary uninitialized) -> init gate rejects; nothing
  // mutates.
  ok &= expect(!dualj::source::detail::movePrepareAndActivateNextAggregateField(
                    *f.context, values, cleanup, graph, *state,
                    *moveFunction, *assignments[0], *xBinding,
                    SourceLocalRootProvenance{})
                    .has_value());

  // P5A3-C-MOVE-03: at P2 the production wrapper consumes P2's own
  // fact (x Initialized); the frozen abstract analysis carries no
  // exact identity, so the operation fails closed at the
  // derived-identity gate; nothing mutates. The stale P1 fact has no
  // API expression (firewall HasDetachedSourceFactMoveInput).
  ok &= expect(!dualj::source::detail::movePrepareAndActivateNextAggregateField(
                    *f.context, values, cleanup, graph, *state,
                    *moveFunction, *assignments[1], *xBinding,
                    SourceLocalRootProvenance{})
                    .has_value());

  // P5A3-C-MOVE-04: the destination binding's own before-fact at P2
  // (y uninitialized) rejects at the init gate; nothing mutates.
  ok &= expect(!dualj::source::detail::movePrepareAndActivateNextAggregateField(
                    *f.context, values, cleanup, graph, *state,
                    *moveFunction, *assignments[1], *yBinding,
                    SourceLocalRootProvenance{})
                    .has_value());

  // The derivation is exact: P1's fact and P2's fact are distinct and
  // point-bound; the P2 lookup can never return the P1 fact.
  const auto p1Fact = dualj::source::detail::currentPointFact(
      *moveFunction, *assignments[0], *xBinding);
  const auto p2Fact = dualj::source::detail::currentPointFact(
      *moveFunction, *assignments[1], *xBinding);
  if (!expect(p1Fact.has_value()) || !expect(p2Fact.has_value()))
    return false;
  ok &= expect(p1Fact->core.init == InitState::Uninitialized);
  ok &= expect(p2Fact->core.init == InitState::Initialized);

  // P5A3-C-MOVE-05 + atomicity: state and registries untouched.
  ok &= expect(state->activations.empty());
  ok &= expect(values.size() == 1);
  ok &= expect(values[0].value == ValueInstanceId{20});
  ok &= expect(cleanup.empty());
  ok &= expect(graph.empty());
  return ok;
}

// P5A3-D-AUDIT-01..03 — the three required adversarial audits of the
// caller-selected authority coordinates. These record the HONEST
// detail-kernel results (never fabricated rejections): the coordinate
// wrappers follow exactly the coordinates they are handed, because
// nothing in Phase 5A can prove the actual invocation point, the
// analysis lineage, or the lexical source/RHS binding. Every result
// below is therefore a PRECONDITION VIOLATION record — an unsupported
// call — and the public surface has no such entry at all (firewalls
// HasPublicCopySourceEntry / HasPublicMoveSourceEntry above).
bool authorityCoordinateSubstitutionAudit() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto typeB = f.typeOf("B");
  if (!expect(typeB.has_value()))
    return false;
  const auto state = beginAggregateConstruction(*f.context, *typeB,
                                                kStaging);
  if (!expect(state.has_value()))
    return false;

  const auto floatType =
      SemanticType::builtin(BuiltinTypeKind::Float64);
  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{7}, floatType),
      recordOf(ValueInstanceId{10}, floatType)};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};
  CurrentnessFlowAuthority authority;

  // -----------------------------------------------------------------
  // P5A3-D-AUDIT-01: same-flow wrong node.
  // Real rebind flow: P1 (x ordinary-uninitialized), P2 (x
  // Initialized). The caller declares "intended invocation = P2" but
  // supplies P1's node. Honest result: the wrapper derives P1's fact
  // (the coordinate it was handed) and the kernel rejects at the init
  // gate, mint == 0. NOTHING in the API knows the intended point was
  // P2 — the rejection is a coincidence of P1's fact state, not
  // current-point authority. PRECONDITION VIOLATION record.
  const auto rebind = parseDualJSource("function rebind_flow() -> Unit\n"
                                       "  Float64 x\n"
                                       "  x = 1.0\n"
                                       "  x = 2.0\n"
                                       "end\n");
  if (!expect(rebind.complete()))
    return false;
  const auto rebindLexical = resolveSourceSyntaxLexically(rebind);
  const auto rebindFlow =
      analyzeSourceControlFlowIntrinsicOnly(rebind, rebindLexical, authority);
  const auto* rebindFunction =
      findFlowFunction(rebindLexical, rebindFlow, "rebind_flow");
  if (!expect(rebindFunction != nullptr))
    return false;
  const auto xBinding = bindingOf(rebindLexical, "x");
  if (!expect(xBinding.has_value()))
    return false;
  std::vector<const SourceSyntaxNode*> assignments;
  for (const auto& root : rebind.roots)
    collectAssignments(*root, assignments);
  if (!expect(assignments.size() == 2))
    return false;

  const auto wrongNodeFact = dualj::source::detail::currentPointFact(
      *rebindFunction, *assignments[0], *xBinding);
  if (!expect(wrongNodeFact.has_value()))
    return false;
  ok &= expect(wrongNodeFact->core.init == InitState::Uninitialized);
  CountingMint mintWrongNode{};
  ok &= expect(!dualj::source::detail::copyPrepareAndActivateNextAggregateField(
                    *f.context, values, cleanup, graph, *state,
                    *rebindFunction, *assignments[0], *xBinding,
                    SourceLocalRootProvenance{}, mintWrongNode)
                    .has_value());
  ok &= expect(mintWrongNode.calls == 0);

  // -----------------------------------------------------------------
  // P5A3-D-AUDIT-02: cross-analysis lineage. Two independent canonical
  // analyses of the SAME text produce colliding coordinates
  // (identical spans, identical BindingIds — per-resolver id issuance
  // restarts). The flow result types are plain public aggregates with
  // NO lineage token: a caller can fabricate a complete flow result
  // carrying any facts, and the detail wrapper consumes it.
  const auto sameText = "function f_flow() -> Unit\n"
                        "  Float64 x\n"
                        "  x = 1.0\n"
                        "end\n";
  const auto parsedA = parseDualJSource(sameText);
  const auto parsedB = parseDualJSource(sameText);
  if (!expect(parsedA.complete()) || !expect(parsedB.complete()))
    return false;
  const auto lexicalA = resolveSourceSyntaxLexically(parsedA);
  const auto lexicalB = resolveSourceSyntaxLexically(parsedB);
  const auto bindingA = bindingOf(lexicalA, "x");
  const auto bindingB = bindingOf(lexicalB, "x");
  if (!expect(bindingA.has_value()) || !expect(bindingB.has_value()))
    return false;
  ok &= expect(*bindingA == *bindingB); // colliding across lineages
  std::vector<const SourceSyntaxNode*> nodesA;
  std::vector<const SourceSyntaxNode*> nodesB;
  for (const auto& root : parsedA.roots)
    collectAssignments(*root, nodesA);
  for (const auto& root : parsedB.roots)
    collectAssignments(*root, nodesB);
  if (!expect(nodesA.size() == 1) || !expect(nodesB.size() == 1))
    return false;
  ok &= expect(nodesA[0]->span == nodesB[0]->span); // same coordinates

  // Fabricated flow (aggregate-constructible; no analyzer provenance):
  // one point matching nodesA[0]'s (span, kind) whose before-env holds
  // x -> exact(V7) and y -> exact(V10), both Float64, Owned.
  SourceControlFlowFunctionResult forged;
  forged.callable = LexicalCallableId{1};
  forged.span = SourceSpan{};
  SourceFlowEnvironment forgedEnv{std::vector<SourceBindingFlowFact>{
      SourceBindingFlowFact{
          DataflowBindingFact{BindingId{1}, floatType,
                              InitState::Initialized,
                              IdentityState::exact(ValueInstanceId{7})},
          SourceAbsentCauseSummary{}, SourceSpan{},
          SourceOwnershipFlowState::Owned, IdentityState::unknown(),
          CallCapabilityValidity::Valid},
      SourceBindingFlowFact{
          DataflowBindingFact{BindingId{2}, floatType,
                              InitState::Initialized,
                              IdentityState::exact(ValueInstanceId{10})},
          SourceAbsentCauseSummary{}, SourceSpan{},
          SourceOwnershipFlowState::Owned, IdentityState::unknown(),
          CallCapabilityValidity::Valid}}};
  forged.appendFlowPoint(SourceSyntaxKind::Assignment, nodesA[0]->span,
                         SourceNormalFlow::reachable(forgedEnv),
                         SourceNormalFlow::reachable(forgedEnv));

  // Honest result: the forged flow fully authorizes THIS world's
  // mutation — Copy of V7 (fresh child, mint once). No lineage check,
  // no analyzer provenance exists. PRECONDITION VIOLATION record.
  CountingMint mintForgedX{};
  const auto forgedCopyX =
      dualj::source::detail::copyPrepareAndActivateNextAggregateField(
          *f.context, values, cleanup, graph, *state, forged, *nodesA[0],
          BindingId{1}, SourceLocalRootProvenance{}, mintForgedX);
  if (!expect(forgedCopyX.has_value()))
    return false;
  ok &= expect(forgedCopyX->child != ValueInstanceId{7});
  ok &= expect(mintForgedX.calls == 1);

  // -----------------------------------------------------------------
  // P5A3-D-AUDIT-03: same-point wrong BindingId. Same forged point:
  // the "RHS/source expression denotes x", but the call supplies
  // BindingId{2} (y). Honest result: the wrapper copies V10 — the
  // kernel follows the caller-selected BindingId and has NO knowledge
  // of the source/RHS expression. PRECONDITION VIOLATION record.
  CountingMint mintForgedY{};
  const auto forgedCopyY =
      dualj::source::detail::copyPrepareAndActivateNextAggregateField(
          *f.context, values, cleanup, graph, *state, forged, *nodesA[0],
          BindingId{2}, SourceLocalRootProvenance{}, mintForgedY);
  if (!expect(forgedCopyY.has_value()))
    return false;
  ok &= expect(forgedCopyY->child != ValueInstanceId{10});
  ok &= expect(mintForgedY.calls == 1);

  // The real-analysis lineage variants reach the same gates as the
  // forged one would with unknown identities — the API cannot tell a
  // foreign-lineage flow from this lineage's flow (both nullopt at the
  // derived-identity gate, mint == 0).
  const auto flowA =
      analyzeSourceControlFlowIntrinsicOnly(parsedA, lexicalA, authority);
  const auto flowB =
      analyzeSourceControlFlowIntrinsicOnly(parsedB, lexicalB, authority);
  const auto* functionA = findFlowFunction(lexicalA, flowA, "f_flow");
  const auto* functionB = findFlowFunction(lexicalB, flowB, "f_flow");
  if (!expect(functionA != nullptr) || !expect(functionB != nullptr))
    return false;
  CountingMint mintLineage{};
  ok &= expect(!dualj::source::detail::copyPrepareAndActivateNextAggregateField(
                    *f.context, values, cleanup, graph, *state,
                    *functionB, *nodesB[0], *bindingA,
                    SourceLocalRootProvenance{}, mintLineage)
                    .has_value());
  ok &= expect(mintLineage.calls == 0);

  return ok;
}

// P5A2-SCOPE-D02 (Route B — v0 unrepresentability certificate): the
// authoritative v0 semantic type universe cannot currently form an
// authoritative field with AssignmentMode::Copy AND
// requiresCleanup == true. The production Copy lane's cleanup-requiring
// branch is therefore unrepresentable today; its defensive fail-closed
// return stays as the future safety branch. This certificate is bounded
// to the CURRENT v0 universe only — future user-defined resource or
// destructor types may legitimately change the relationship.
//
// Certificate shape: for every authoritative TypeSemantics exercised
// here, Copy => !requiresCleanup (equivalently requiresCleanup => Move).
// Positive Move+cleanup controls keep the certificate non-vacuous.
bool copyCleanupRequirementIsUnrepresentableInV0() {
  bool ok = true;
  const auto assertCopyImpliesCleanupFree =
      [&ok](const TypeSemantics semantics) {
        if (semantics.assignmentMode == AssignmentMode::Copy)
          ok &= expect(!semantics.requiresCleanup);
      };

  // A. Every current builtin semantic kind, from the frozen table.
  assertCopyImpliesCleanupFree(
      builtinTypeSemantics(BuiltinTypeKind::Float64));
  assertCopyImpliesCleanupFree(
      builtinTypeSemantics(BuiltinTypeKind::Int64));
  assertCopyImpliesCleanupFree(builtinTypeSemantics(BuiltinTypeKind::Bool));
  assertCopyImpliesCleanupFree(
      builtinTypeSemantics(BuiltinTypeKind::VectorFloat64));

  // Controls 1..3: exact builtin facts; the Move+cleanup builtin exists
  // so the certificate is not vacuous.
  ok &= expect(builtinTypeSemantics(BuiltinTypeKind::Float64) ==
               TypeSemantics{AssignmentMode::Copy, false});
  ok &= expect(builtinTypeSemantics(BuiltinTypeKind::Bool) ==
               TypeSemantics{AssignmentMode::Copy, false});
  ok &= expect(builtinTypeSemantics(BuiltinTypeKind::VectorFloat64) ==
               TypeSemantics{AssignmentMode::Move, true});

  // B. Every successfully formed nominal in the fixture, through the
  // authoritative SourceProgramTypeContext::typeSemantics.
  Fixture f;
  ok &= expect(f.context->nominalFormationSucceeded());
  for (const auto* name : {"E", "B", "P", "M", "N"}) {
    const auto type = f.typeOf(name);
    if (!expect(type.has_value()))
      return false;
    const auto semantics = f.context->typeSemantics(*type);
    if (!expect(semantics.has_value()))
      return false;
    assertCopyImpliesCleanupFree(*semantics);
  }

  // Controls 4..7 (non-vacuous positive controls): the Move+cleanup
  // nominals M {VectorFloat64} and N {M, Float64} really exist in this
  // universe, and the Copy nominals are really cleanup-free.
  const auto typeE = f.typeOf("E");
  const auto typeB = f.typeOf("B");
  const auto typeP = f.typeOf("P");
  const auto typeM = f.typeOf("M");
  const auto typeN = f.typeOf("N");
  if (!expect(typeE.has_value()) || !expect(typeB.has_value()) ||
      !expect(typeP.has_value()) || !expect(typeM.has_value()) ||
      !expect(typeN.has_value()))
    return false;
  ok &= expect(f.context->typeSemantics(*typeE) ==
               TypeSemantics{AssignmentMode::Copy, false});
  ok &= expect(f.context->typeSemantics(*typeB) ==
               TypeSemantics{AssignmentMode::Copy, false});
  ok &= expect(f.context->typeSemantics(*typeP) ==
               TypeSemantics{AssignmentMode::Copy, false});
  ok &= expect(f.context->typeSemantics(*typeM) ==
               TypeSemantics{AssignmentMode::Move, true});
  ok &= expect(f.context->typeSemantics(*typeN) ==
               TypeSemantics{AssignmentMode::Move, true});
  return ok;
}

int main() {
  bool ok = true;
  ok &= beginValidNominal();
  ok &= beginBuiltinRejected();
  ok &= beginUnformedNominalRejected();
  ok &= copyScalarFieldInstallsFreshChild();
  ok &= copyOrderForcedByAuthority();
  ok &= copySourceTypeMismatchRejected();
  ok &= copyMintCollisionRejected();
  ok &= copyAggregateFieldPreservesFreshGraph();
  ok &= copySequentialFreshness();
  ok &= copyLaneHasNoModeOrCleanupAuthority();
  ok &= copyOnMoveFieldRejected();
  ok &= moveOnCopyFieldRejected();
  ok &= moveRequiresCanonicalMoveOutAuthority();
  ok &= moveValidAtomicTransition();
  ok &= moveRejectsStagingCarriedWhileSourceInitialized();
  ok &= moveRejectsWrongOrMissingCarrier();
  ok &= moveRejectsUnknownValue();
  ok &= moveRejectsWrongBindingType();
  ok &= moveRejectsMovedFromSource();
  ok &= moveBeyondSchemaRejected();
  ok &= moveReplayRejected();
  ok &= moveFailureKeepsSourceMovedFrom();
  ok &= nestedMoveActivatesAndCleansUp();
  ok &= foreignUniverseNominalRejected();
  ok &= foreignDomainSameNameRejected();
  ok &= storageIrrelevantToPreparation();
  ok &= copySourceObservationAuthority();
  ok &= copyObservationAuthorityAttacks();
  ok &= copySourceFactCurrentnessByProductionCertificate();
  ok &= copySourcePointCoupling();
  ok &= moveSourcePointCoupling();
  ok &= authorityCoordinateSubstitutionAudit();
  ok &= copyCleanupRequirementIsUnrepresentableInV0();

  if (!ok || failureCount != 0) {
    std::cerr << "PHASE5A_CONSTRUCTION_AUTHORITY_FAIL assertions="
              << assertionCount << " failures=" << failureCount << "\n";
    return 1;
  }

  std::cout << "PHASE5A_CONSTRUCTION_AUTHORITY_PASS assertions="
            << assertionCount << "\n";
  return 0;
}
