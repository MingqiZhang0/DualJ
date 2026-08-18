// DualJ Struct Phase 5B.2-R — whole-value publication / real
// construction expression result tests.
//
// Covers the frozen 5B.2-R constitution:
//   P5B2-PUB-01..06  finalization barrier + CompleteUnpublished + atomic
//                    publication + collision/prospective failure atomicity
//   P5B2-TEMP-01..05 destinationless owned TypedValue + synthetic carrier
//                    firewall + conditional cleanup obligations
//   P5B2-ASGN-01..05 ordinary assignment end-to-end, Move/Copy identity
//   P5B2-ZERO-01..02 zero-field publication + assignment consumption
//   P5B2-FAIL-01..02 finalization/publication failure publishes nothing;
//                    moved-source non-resurrection
//   P5B2-CLEAN-01..02 unused temporary cleanup exactly once / no fake cleanup
//   P5B2-TAIL-01..02 Step-230 result staging identity/cleanup transfer
//   P5B2-FIREWALL-01..02 no caller destination/parent/plan authority;
//                    synthetic BindingId never enters lexical lookup
//
// Two layers: (a) the production boundary kernels
// (dualj::source::proposeAggregateFinalization /
// publishAggregateConstruction) over hand-built registries for the
// adversarial rejection certificates; (b) the full production pipeline
// (parse -> lexical -> type formation -> construction resolution ->
// flow -> result producer) over real .duj source.

#include "DualJ/Semantics/AggregatePublicationSemantics.h"
#include "DualJ/Semantics/AggregateValueSemantics.h"
#include "DualJ/Source/SourceAggregatePublication.h"
#include "DualJ/Source/SourceCallableContractFormation.h"
#include "DualJ/Source/SourceNominalConstruction.h"
#include "DualJ/Source/SourceProgramTypeContext.h"
#include "DualJ/Source/SourceResultProducer.h"
#include "DualJ/Source/SourceStructConstructionIntegration.h"

#include <iostream>
#include <memory>
#include <optional>
#include <source_location>
#include <string_view>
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
    std::cerr << "failed phase5b2-publication assertion at "
              << location.line() << "\n";
  }
  return condition;
}

// ---------------------------------------------------------------------
// P5B2-FIREWALL-01 (compile-time): no caller destination / parent /
// plan publication authority. The production publication API accepts
// ONLY (context, registries, proposal, evaluator-owned carrier +
// scope). A destination BindingId, a caller parent ValueInstanceId, or
// a plan-shaped input makes the call ill-formed.
// ---------------------------------------------------------------------
template <typename C>
concept AcceptsDestinationPublication = requires(
    C &context, const std::vector<ValueRecord> &values,
    const std::vector<CleanupObligation> &cleanup,
    const std::vector<AggregateChildCleanupObligation> &child,
    const std::vector<AggregateValueRecord> &graph,
    const dualj::semantics::detail::AggregateFinalizationProposal &proposal,
    BindingId carrier, CleanupScopeId scope, BindingId destination) {
  dualj::source::publishAggregateConstruction(context, values, cleanup, child,
                                              graph, proposal, carrier, scope,
                                              destination);
};
static_assert(!AcceptsDestinationPublication<SourceProgramTypeContext>);

template <typename C>
concept AcceptsCallerParentIdentity = requires(
    C &context, const std::vector<ValueRecord> &values,
    const std::vector<CleanupObligation> &cleanup,
    const std::vector<AggregateChildCleanupObligation> &child,
    const std::vector<AggregateValueRecord> &graph,
    const dualj::semantics::detail::AggregateFinalizationProposal &proposal,
    BindingId carrier, ValueInstanceId callerParent) {
  dualj::source::publishAggregateConstruction(context, values, cleanup, child,
                                              graph, proposal, carrier,
                                              callerParent);
};
static_assert(!AcceptsCallerParentIdentity<SourceProgramTypeContext>);

template <typename C>
concept AcceptsPlanPublication = requires(
    C &context, const std::vector<ValueRecord> &values,
    const std::vector<CleanupObligation> &cleanup,
    const std::vector<AggregateChildCleanupObligation> &child,
    const std::vector<AggregateValueRecord> &graph,
    const dualj::semantics::detail::AggregateFinalizationProposal &proposal,
    BindingId carrier, CleanupScopeId scope,
    dualj::source::detail::SourceStructConstructionIntent &intent) {
  dualj::source::publishAggregateConstruction(context, values, cleanup, child,
                                              graph, proposal, carrier, scope,
                                              intent);
};
static_assert(!AcceptsPlanPublication<SourceProgramTypeContext>);

// No production proposal API accepts a caller staging either.
template <typename C>
concept AcceptsCallerStagingProposal = requires(
    C &context, const std::vector<ValueRecord> &values,
    const std::vector<CleanupObligation> &cleanup,
    const std::vector<AggregateChildCleanupObligation> &child,
    const std::vector<AggregateValueRecord> &graph,
    const AggregateConstructionState &state, ValueInstanceId candidate,
    StagingId callerStaging) {
  dualj::source::proposeAggregateFinalization(context, values, cleanup, child,
                                              graph, state, candidate,
                                              callerStaging);
};
static_assert(!AcceptsCallerStagingProposal<SourceProgramTypeContext>);

constexpr std::string_view kStructSource = R"duj(struct Position
  Float64 x
  Float64 y
end

struct VV
  VectorFloat64 v1
  VectorFloat64 v2
end

struct M
  VectorFloat64 v
end

struct Empty
end
)duj";

struct Fixture {
  std::unique_ptr<SourceProgramTypeContext> context =
      std::make_unique<SourceProgramTypeContext>();

  Fixture() { context->formNominalTypes(parseDualJSource(kStructSource)); }

  [[nodiscard]] const SourceNominalTypeDescriptor *
  desc(std::string_view name) const {
    return context->findNominalType(name);
  }

  [[nodiscard]] FunctionResultValueType
  nominalType(std::string_view name) const {
    return FunctionResultValueType::mvm(
        SemanticType::nominal(desc(name)->instance));
  }
};

[[nodiscard]] SourceSemanticAuthorities makeAuthorities() {
  static const std::vector<FunctionResultValueType> noArgs{};
  static const std::vector<SourceKnownCallable> callables{
      {"make_vector", noArgs,
       SourceExternalResultSemantic::normal(
           FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64),
           FunctionResultOwnership::Owned,
           SourceExternalRelationKind::SemanticallyIndependent, std::nullopt,
           SourceExternalOwnedTransferKind::Move)}};
  static const ConservativeSourceDiscardabilityAuthority discardability;
  static const ConservativeSourceIterationAuthority iteration;
  return SourceSemanticAuthorities{callables, discardability, iteration};
}

struct Pipeline {
  SourceParseResult parsed;
  SourceLexicalResolutionResult lexical;
  SourceNominalConstructionResolution constructions;
  SourceProgramResultAnalysis results;
};

[[nodiscard]] Pipeline
run(std::string_view source, const Fixture &f) {
  Pipeline p;
  p.parsed = parseDualJSource(source);
  p.lexical = resolveSourceSyntaxLexically(p.parsed);
  p.constructions =
      resolveSourceNominalConstructions(p.parsed, p.lexical, *f.context);
  SourceLexicalResolutionResult lexicalCopy = p.lexical;
  p.results = analyzeDualJSourceResults(
      p.parsed, std::move(lexicalCopy), makeAuthorities(),
      &p.constructions, *f.context);
  return p;
}

[[nodiscard]] const SourceFunctionResultAnalysis *
function(const SourceProgramResultAnalysis &results, std::string_view name) {
  for (const auto &fn : results.functions)
    if (fn.name == name)
      return &fn;
  return nullptr;
}

[[nodiscard]] const SourceNominalConstructionExecution *
firstExecution(const SourceProgramResultAnalysis &results,
               std::string_view name) {
  const auto *fn = function(results, name);
  if (fn == nullptr)
    return nullptr;
  for (const auto &execution : fn->constructions)
    return &execution;
  return nullptr;
}

[[nodiscard]] const SourceBindingStateSnapshot *
binding(const SourceProgramResultAnalysis &results, std::string_view fnName,
        std::string_view name) {
  const auto *fn = function(results, fnName);
  if (fn == nullptr)
    return nullptr;
  for (const auto &b : fn->finalBindings)
    if (b.name == name)
      return &b;
  return nullptr;
}

[[nodiscard]] std::size_t
obligationCount(const SourceProgramResultAnalysis &results,
                std::string_view fnName, ValueInstanceId value) {
  const auto *fn = function(results, fnName);
  if (fn == nullptr)
    return 0;
  std::size_t count = 0;
  for (const auto &obligation : fn->finalCleanupObligations)
    if (obligation.value == value)
      ++count;
  return count;
}

[[nodiscard]] const CleanupObligation *
obligationFor(const SourceProgramResultAnalysis &results,
              std::string_view fnName, ValueInstanceId value) {
  const auto *fn = function(results, fnName);
  if (fn == nullptr)
    return nullptr;
  for (const auto &obligation : fn->finalCleanupObligations)
    if (obligation.value == value)
      return &obligation;
  return nullptr;
}

[[nodiscard]] std::size_t
graphRecordCount(const SourceProgramResultAnalysis &results,
                 std::string_view fnName,
                 const SourceNominalTypeDescriptor &type) {
  const auto *fn = function(results, fnName);
  if (fn == nullptr)
    return 0;
  std::size_t count = 0;
  for (const auto &record : fn->finalAggregateGraph)
    if (record.type == SemanticType::nominal(type.instance))
      ++count;
  return count;
}

[[nodiscard]] const AggregateValueRecord *
graphRecordFor(const SourceProgramResultAnalysis &results,
               std::string_view fnName, ValueInstanceId parent) {
  const auto *fn = function(results, fnName);
  if (fn == nullptr)
    return nullptr;
  for (const auto &record : fn->finalAggregateGraph)
    if (record.value == parent)
      return &record;
  return nullptr;
}

[[nodiscard]] bool
hasLocalRootProvenance(const SourceProgramResultAnalysis &results,
                       std::string_view fnName, ValueInstanceId value) {
  const auto *fn = function(results, fnName);
  if (fn == nullptr)
    return false;
  for (const auto &item : fn->provenance)
    if (item.value == value &&
        item.kind == ValueLifetimeProvenanceKind::LocalRoot)
      return true;
  return false;
}

[[nodiscard]] std::size_t
countResultDiagnostics(const SourceProgramResultAnalysis &results,
                       SourceDiagnosticKind kind) {
  std::size_t count = 0;
  for (const auto &fn : results.functions)
    for (const auto &d : fn.diagnostics)
      if (d.kind == kind)
        ++count;
  for (const auto &d : results.programDiagnostics)
    if (d.kind == kind)
      ++count;
  return count;
}

// ---------------------------------------------------------------------
// Kernel layer (production boundary): hand-built registries exercise
// the adversarial rejection paths the monotonic evaluator mint cannot
// naturally reach.
// ---------------------------------------------------------------------

struct KernelFixture {
  std::unique_ptr<SourceProgramTypeContext> context =
      std::make_unique<SourceProgramTypeContext>();

  KernelFixture() {
    context->formNominalTypes(parseDualJSource(kStructSource));
  }
};

[[nodiscard]] AggregateConstructionState
positionState(const KernelFixture &f, ValueInstanceId x, ValueInstanceId y,
              StagingId staging = StagingId{7}) {
  AggregateConstructionState state{
      AggregateConstructionPhase::Constructing,
      SemanticType::nominal(f.context->findNominalType("Position")->instance),
      staging,
      std::nullopt,
      {}};
  const auto *desc = f.context->findNominalType("Position");
  state.activations = {
      AggregateFieldActivation{desc->fields[0].id, x, false},
      AggregateFieldActivation{desc->fields[1].id, y, false},
  };
  return state;
}

[[nodiscard]] AggregateConstructionState
moveState(const KernelFixture &f, ValueInstanceId child,
          StagingId staging = StagingId{7}) {
  AggregateConstructionState state{
      AggregateConstructionPhase::Constructing,
      SemanticType::nominal(f.context->findNominalType("M")->instance),
      staging,
      std::nullopt,
      {}};
  const auto *desc = f.context->findNominalType("M");
  state.activations = {
      AggregateFieldActivation{desc->fields[0].id, child, true},
  };
  return state;
}

// P5B2-PUB-05: candidate collision (with an already-published child V
// and with an existing aggregate parent) rejects BEFORE publication —
// a rejected candidate never becomes a ValueInstance and no delta of
// any kind exists.
bool candidateCollisionRejects() {
  KernelFixture f;
  bool ok = true;
  const ValueInstanceId x{101}, y{102};
  std::vector<ValueRecord> values{{x, SemanticType::builtin(MvmTypeKind::Float64),
                                   std::nullopt},
                                  {y, SemanticType::builtin(MvmTypeKind::Float64),
                                   std::nullopt}};
  std::vector<CleanupObligation> cleanup;
  std::vector<AggregateChildCleanupObligation> childObligations;
  std::vector<AggregateValueRecord> graph;

  const auto state = positionState(f, x, y);
  // Collision with an already-published child V.
  ok &= expect(!dualj::source::proposeAggregateFinalization(
      *f.context, values, cleanup, childObligations, graph, state, x)
                    .has_value());
  // Collision with an existing aggregate parent.
  const ValueInstanceId parent{200}, cx{201}, cy{202};
  std::vector<ValueRecord> graphValues{
      {parent, SemanticType::nominal(
                   f.context->findNominalType("Position")->instance),
       std::nullopt},
      {cx, SemanticType::builtin(MvmTypeKind::Float64), std::nullopt},
      {cy, SemanticType::builtin(MvmTypeKind::Float64), std::nullopt}};
  const auto *posDesc = f.context->findNominalType("Position");
  std::vector<AggregateValueRecord> populatedGraph{
      AggregateValueRecord{parent,
                           SemanticType::nominal(posDesc->instance),
                           {AggregateChildValue{
                                posDesc->fields[0].id, cx,
                                SemanticType::builtin(MvmTypeKind::Float64),
                                TypeSemantics{AssignmentMode::Copy, false}},
                            AggregateChildValue{
                                posDesc->fields[1].id, cy,
                                SemanticType::builtin(MvmTypeKind::Float64),
                                TypeSemantics{AssignmentMode::Copy, false}}}}};
  ok &= expect(!dualj::source::proposeAggregateFinalization(
      *f.context, graphValues, cleanup, childObligations, populatedGraph,
      state, parent)
                    .has_value());
  ok &= expect(!dualj::source::proposeAggregateFinalization(
      *f.context, graphValues, cleanup, childObligations, populatedGraph,
      state, cx)
                    .has_value());
  // A fresh candidate succeeds and reaches CompleteUnpublished.
  const auto proposal = dualj::source::proposeAggregateFinalization(
      *f.context, values, cleanup, childObligations, graph, state,
      ValueInstanceId{300});
  if (!expect(proposal.has_value()))
    return false;
  ok &= expect(proposal->state.phase ==
               AggregateConstructionPhase::CompleteUnpublished);
  ok &= expect(proposal->parentCandidate == ValueInstanceId{300});
  ok &= expect(proposal->prospectiveGraph.record.children.size() == 2);
  return ok;
}

// P5B2-PUB-06 + P5B2-FAIL-01: prospective graph/coherence failure
// applies zero parent delta (missing child record, duplicate children,
// and the not-all-fields-active barrier).
bool prospectiveFailurePublishesNothing() {
  KernelFixture f;
  bool ok = true;
  const ValueInstanceId x{101}, y{102};
  std::vector<ValueRecord> values;
  std::vector<CleanupObligation> cleanup;
  std::vector<AggregateChildCleanupObligation> childObligations;
  std::vector<AggregateValueRecord> graph;

  // Missing child ValueRecord -> prospective value coherence rejects.
  const auto state = positionState(f, x, y);
  ok &= expect(!dualj::source::proposeAggregateFinalization(
      *f.context, values, cleanup, childObligations, graph, state,
      ValueInstanceId{300})
                    .has_value());

  // Duplicate children -> frozen graph formation rejects.
  std::vector<ValueRecord> fullValues{
      {x, SemanticType::builtin(MvmTypeKind::Float64), std::nullopt},
      {y, SemanticType::builtin(MvmTypeKind::Float64), std::nullopt}};
  AggregateConstructionState duplicate = positionState(f, x, x);
  ok &= expect(!dualj::source::proposeAggregateFinalization(
      *f.context, fullValues, cleanup, childObligations, graph, duplicate,
      ValueInstanceId{300})
                    .has_value());

  // FINALIZATION BARRIER: not all schema fields active rejects.
  AggregateConstructionState partial = positionState(f, x, y);
  partial.activations.pop_back();
  ok &= expect(!dualj::source::proposeAggregateFinalization(
      *f.context, fullValues, cleanup, childObligations, graph, partial,
      ValueInstanceId{300})
                    .has_value());

  // A proposal state that is not Constructing rejects (Published can
  // never be re-proposed).
  const auto good = dualj::source::proposeAggregateFinalization(
      *f.context, fullValues, cleanup, childObligations, graph, state,
      ValueInstanceId{300});
  if (!expect(good.has_value()))
    return false;
  auto publishedPhase = good->state;
  publishedPhase.phase = AggregateConstructionPhase::Published;
  dualj::semantics::detail::AggregateFinalizationProposal forged{
      publishedPhase, ValueInstanceId{300}, good->prospectiveGraph};
  ok &= expect(!dualj::source::publishAggregateConstruction(
      *f.context, fullValues, cleanup, childObligations, graph, forged,
      BindingId{900}, CleanupScopeId{1})
                    .has_value());
  return ok;
}

// P5B2-TEMP-03/04 + P5B2-PUB-04 (kernel layer): the publication delta
// shape — exactly one graph record, conditional parent obligation,
// child obligation re-anchoring with exactly-once retirement of the
// staging-carried external obligations.
bool publicationDeltaShape() {
  KernelFixture f;
  bool ok = true;

  // Cleanup-free (Copy) nominal: ZERO parent CleanupObligation; no
  // no-op cleanup responsibility is invented.
  {
    const ValueInstanceId x{101}, y{102};
    std::vector<ValueRecord> values{
        {x, SemanticType::builtin(MvmTypeKind::Float64), std::nullopt},
        {y, SemanticType::builtin(MvmTypeKind::Float64), std::nullopt}};
    std::vector<CleanupObligation> cleanup;
    std::vector<AggregateChildCleanupObligation> childObligations;
    std::vector<AggregateValueRecord> graph;
    const auto state = positionState(f, x, y);
    const auto proposal = dualj::source::proposeAggregateFinalization(
        *f.context, values, cleanup, childObligations, graph, state,
        ValueInstanceId{300});
    if (!expect(proposal.has_value()))
      return false;
    const auto delta = dualj::source::publishAggregateConstruction(
        *f.context, values, cleanup, childObligations, graph, *proposal,
        BindingId{900}, CleanupScopeId{1});
    if (!expect(delta.has_value()))
      return false;
    ok &= expect(delta->state.phase == AggregateConstructionPhase::Published);
    ok &= expect(delta->parentRecord.value == ValueInstanceId{300});
    ok &= expect(delta->graphRecord.value == ValueInstanceId{300});
    ok &= expect(delta->graphRecord.children.size() == 2);
    ok &= expect(delta->childObligations.empty());
    ok &= expect(delta->retiredStagingObligations.empty());
    ok &= expect(!delta->parentExternalCleanup.has_value());
  }

  // Cleanup-requiring (Move) nominal: exactly ONE active external
  // parent obligation carried by the evaluator-owned carrier (never
  // the construction StagingId); the child's staging-carried external
  // obligation is retired exactly once and re-anchored to the parent.
  {
    const ValueInstanceId child{401};
    std::vector<ValueRecord> values{
        {child, SemanticType::builtin(MvmTypeKind::VectorFloat64),
         std::nullopt}};
    std::vector<CleanupObligation> cleanup{
        CleanupObligation{child, CleanupScopeId{1}, StagingId{7}, true}};
    std::vector<AggregateChildCleanupObligation> childObligations;
    std::vector<AggregateValueRecord> graph;
    const auto state = moveState(f, child);
    const auto proposal = dualj::source::proposeAggregateFinalization(
        *f.context, values, cleanup, childObligations, graph, state,
        ValueInstanceId{500});
    if (!expect(proposal.has_value()))
      return false;
    const auto delta = dualj::source::publishAggregateConstruction(
        *f.context, values, cleanup, childObligations, graph, *proposal,
        BindingId{901}, CleanupScopeId{1});
    if (!expect(delta.has_value()))
      return false;
    ok &= expect(delta->state.phase == AggregateConstructionPhase::Published);
    ok &= expect(delta->parentRecord.value == ValueInstanceId{500});
    ok &= expect(delta->childObligations.size() == 1);
    ok &= expect(delta->childObligations[0].child == child);
    ok &= expect(delta->childObligations[0].parent == ValueInstanceId{500});
    ok &= expect(delta->childObligations[0].active);
    ok &= expect(delta->retiredStagingObligations.size() == 1);
    ok &= expect(delta->retiredStagingObligations[0].value == child);
    ok &= expect(!delta->retiredStagingObligations[0].active);
    ok &= expect(
        std::holds_alternative<StagingId>(
            delta->retiredStagingObligations[0].carrier) &&
        std::get<StagingId>(delta->retiredStagingObligations[0].carrier) ==
            StagingId{7});
    ok &= expect(delta->parentExternalCleanup.has_value());
    ok &= expect(delta->parentExternalCleanup->value == ValueInstanceId{500});
    ok &= expect(delta->parentExternalCleanup->active);
    ok &= expect(
        std::holds_alternative<BindingId>(
            delta->parentExternalCleanup->carrier) &&
        std::get<BindingId>(delta->parentExternalCleanup->carrier) ==
            BindingId{901});
  }
  return ok;
}

// P5B2-FAIL-02 (kernel layer): publication failure applies zero parent
// delta. After a valid proposal, a mutated registry makes the
// candidate no longer fresh -> publication rejects; and re-publication
// against an already-applied delta rejects (published exactly once).
bool publicationFailureIsAtomic() {
  KernelFixture f;
  bool ok = true;
  const ValueInstanceId x{101}, y{102};
  std::vector<ValueRecord> values{
      {x, SemanticType::builtin(MvmTypeKind::Float64), std::nullopt},
      {y, SemanticType::builtin(MvmTypeKind::Float64), std::nullopt}};
  std::vector<CleanupObligation> cleanup;
  std::vector<AggregateChildCleanupObligation> childObligations;
  std::vector<AggregateValueRecord> graph;
  const auto state = positionState(f, x, y);
  const auto proposal = dualj::source::proposeAggregateFinalization(
      *f.context, values, cleanup, childObligations, graph, state,
      ValueInstanceId{300});
  if (!expect(proposal.has_value()))
    return false;

  // Freshness re-validation inside the barrier: a colliding value
  // record appearing after the proposal rejects publication.
  auto mutatedValues = values;
  mutatedValues.push_back(ValueRecord{
      ValueInstanceId{300},
      SemanticType::nominal(f.context->findNominalType("Position")->instance),
      std::nullopt});
  ok &= expect(!dualj::source::publishAggregateConstruction(
      *f.context, mutatedValues, cleanup, childObligations, graph,
      *proposal, BindingId{900}, CleanupScopeId{1})
                    .has_value());

  // Exactly-once publication: apply the delta, then re-publish the
  // SAME proposal against the updated world -> rejects.
  const auto delta = dualj::source::publishAggregateConstruction(
      *f.context, values, cleanup, childObligations, graph, *proposal,
      BindingId{900}, CleanupScopeId{1});
  if (!expect(delta.has_value()))
    return false;
  auto appliedValues = values;
  appliedValues.push_back(delta->parentRecord);
  auto appliedGraph = graph;
  appliedGraph.push_back(delta->graphRecord);
  ok &= expect(!dualj::source::publishAggregateConstruction(
      *f.context, appliedValues, cleanup, childObligations, appliedGraph,
      *proposal, BindingId{900}, CleanupScopeId{1})
                    .has_value());
  return ok;
}

// Malformed cleanup handoff (§21-D): a cleanupCarried activation whose
// obligation is missing/inactive/wrong-carrier rejects at the barrier.
bool malformedCleanupHandoffRejects() {
  KernelFixture f;
  bool ok = true;
  const ValueInstanceId child{401};
  std::vector<ValueRecord> values{
      {child, SemanticType::builtin(MvmTypeKind::VectorFloat64),
       std::nullopt}};
  std::vector<AggregateChildCleanupObligation> childObligations;
  std::vector<AggregateValueRecord> graph;
  const auto state = moveState(f, child);

  // Missing obligation.
  std::vector<CleanupObligation> missing;
  ok &= expect(!dualj::source::proposeAggregateFinalization(
      *f.context, values, missing, childObligations, graph, state,
      ValueInstanceId{500})
                    .has_value());
  // Inactive obligation.
  std::vector<CleanupObligation> inactive{
      CleanupObligation{child, CleanupScopeId{1}, StagingId{7}, false}};
  ok &= expect(!dualj::source::proposeAggregateFinalization(
      *f.context, values, inactive, childObligations, graph, state,
      ValueInstanceId{500})
                    .has_value());
  // Wrong carrier (a BindingId, not the construction StagingId).
  std::vector<CleanupObligation> wrongCarrier{
      CleanupObligation{child, CleanupScopeId{1}, BindingId{33}, true}};
  ok &= expect(!dualj::source::proposeAggregateFinalization(
      *f.context, values, wrongCarrier, childObligations, graph, state,
      ValueInstanceId{500})
                    .has_value());
  // Foreign staging carrier.
  std::vector<CleanupObligation> foreignStaging{
      CleanupObligation{child, CleanupScopeId{1}, StagingId{99}, true}};
  ok &= expect(!dualj::source::proposeAggregateFinalization(
      *f.context, values, foreignStaging, childObligations, graph, state,
      ValueInstanceId{500})
                    .has_value());
  // The legal handoff succeeds.
  std::vector<CleanupObligation> legal{
      CleanupObligation{child, CleanupScopeId{1}, StagingId{7}, true}};
  ok &= expect(dualj::source::proposeAggregateFinalization(
                   *f.context, values, legal, childObligations, graph, state,
                   ValueInstanceId{500})
                   .has_value());
  return ok;
}


// ---------------------------------------------------------------------
// Phase 5B.2-R1 (B): finalization-failure cleanup certificates.
//
// The evaluator's failure convergence (evaluateConstruction's
// runFailureCleanup) composes the frozen kernels in this exact order:
// enterAggregateConstructionFailure(Constructing) ->
// cleanupFailedAggregateConstruction -> apply the retired obligations.
// The helper below mirrors that composition so every adversarial
// finalization rejection (candidate collision, graph-formation
// rejection, publication-validation rejection) is exercised through
// the SAME frozen cleanup route. No caller-controlled candidate/graph
// authority was added to production for test injection.
// ---------------------------------------------------------------------

struct FinalizationFailureOutcome {
  bool proposalRejected = false;
  bool publicationRejected = false;
  std::optional<AggregateConstructionState> cleaned;
  std::vector<CleanupObligation> retiredExternal;
  std::vector<AggregateChildCleanupObligation> retiredChild;
};

[[nodiscard]] FinalizationFailureOutcome
runFrozenFinalizationFailureCleanup(
    const SourceProgramTypeContext &context,
    const AggregateConstructionState &state,
    std::vector<ValueRecord> &values,
    std::vector<CleanupObligation> &cleanup,
    std::vector<AggregateChildCleanupObligation> &childObligations,
    std::vector<AggregateValueRecord> &graph) {
  FinalizationFailureOutcome outcome;
  const auto failing = dualj::semantics::detail::
      enterAggregateConstructionFailure(
          state,
          AggregateConstructionFailureKind::InvalidConstructionState);
  if (!failing.has_value())
    return outcome;
  const auto cleaned = dualj::semantics::detail::
      cleanupFailedAggregateConstruction(values, cleanup, childObligations,
                                         graph, *failing);
  if (!cleaned.has_value())
    return outcome;
  for (const auto &retired : cleaned->retiredExternalCleanup)
    for (auto &obligation : cleanup)
      if (obligation.value == retired.value)
        obligation.active = false;
  for (const auto &retired : cleaned->retiredChildObligations)
    for (auto &obligation : childObligations)
      if (obligation.child == retired.child)
        obligation.active = false;
  outcome.cleaned = cleaned->state;
  outcome.retiredExternal = cleaned->retiredExternalCleanup;
  outcome.retiredChild = cleaned->retiredChildObligations;
  return outcome;
}

[[nodiscard]] std::size_t
externalObligationEntries(const std::vector<CleanupObligation> &cleanup,
                         ValueInstanceId value) {
  std::size_t count = 0;
  for (const auto &obligation : cleanup)
    if (obligation.value == value)
      ++count;
  return count;
}

// P5B2-FINALFAIL-01/04/05: candidate collision AFTER all fields are
// active -> the frozen failure route retires every activated child
// obligation exactly once (reverse order), reaches CleanedFailed,
// publishes zero parent artifacts, never resurrects the moved source,
// and a second cleanup attempt fails closed.
bool candidateCollisionFinalizationCleanup() {
  KernelFixture f;
  bool ok = true;
  const auto *vv = f.context->findNominalType("VV");
  const ValueInstanceId childA{601}, childB{602};
  std::vector<ValueRecord> values{
      {childA, SemanticType::builtin(MvmTypeKind::VectorFloat64),
       std::nullopt},
      {childB, SemanticType::builtin(MvmTypeKind::VectorFloat64),
       std::nullopt}};
  std::vector<CleanupObligation> cleanup{
      CleanupObligation{childA, CleanupScopeId{1}, StagingId{7}, true},
      CleanupObligation{childB, CleanupScopeId{1}, StagingId{7}, true}};
  std::vector<AggregateChildCleanupObligation> childObligations;
  std::vector<AggregateValueRecord> graph;
  AggregateConstructionState vvState{
      AggregateConstructionPhase::Constructing,
      SemanticType::nominal(vv->instance), StagingId{7}, std::nullopt,
      {AggregateFieldActivation{vv->fields[0].id, childA, true},
       AggregateFieldActivation{vv->fields[1].id, childB, true}}};

  // FINALFAIL-01: the candidate collides with an already-published
  // child V; the proposal rejects BEFORE publication.
  ok &= expect(!dualj::source::proposeAggregateFinalization(
      *f.context, values, cleanup, childObligations, graph, vvState, childA)
                    .has_value());
  const auto outcome = runFrozenFinalizationFailureCleanup(
      *f.context, vvState, values, cleanup, childObligations, graph);
  if (!expect(outcome.cleaned.has_value()))
    return false;
  ok &= expect(outcome.cleaned->phase ==
               AggregateConstructionPhase::CleanedFailed);
  ok &= expect(outcome.cleaned->activations.size() == 2);
  ok &= expect(outcome.cleaned->staging == StagingId{7});
  // Reverse exactly-once retirement of BOTH activated children.
  ok &= expect(outcome.retiredExternal.size() == 2);
  if (expect(outcome.retiredExternal.size() == 2)) {
    ok &= expect(outcome.retiredExternal[0].value == childB);
    ok &= expect(outcome.retiredExternal[1].value == childA);
  }
  for (const auto &retired : outcome.retiredExternal) {
    ok &= expect(!retired.active);
    ok &= expect(std::holds_alternative<StagingId>(retired.carrier));
    ok &= expect(std::get<StagingId>(retired.carrier) == StagingId{7});
  }
  // Zero parent publication: no nominal parent ValueRecord, no parent
  // aggregate record, no parent CleanupObligation.
  for (const auto &record : values)
    if (record.value == childA || record.value == childB)
      ok &= expect(record.type != SemanticType::nominal(vv->instance));
  for (const auto &record : graph)
    ok &= expect(record.value != childA && record.value != childB);
  for (const auto &obligation : cleanup)
    ok &= expect(obligation.value != childA || !obligation.active);
  // FINALFAIL-04: the construction domain carries no live child
  // responsibility; the moved sources are never resurrected (carrier
  // stays the construction StagingId, never re-bound; nothing is
  // re-activated).
  for (const auto &obligation : cleanup)
    ok &= expect(!obligation.active);
  for (const auto &obligation : cleanup)
    ok &= expect(std::holds_alternative<StagingId>(obligation.carrier));
  ok &= expect(externalObligationEntries(cleanup, childA) == 1);
  ok &= expect(externalObligationEntries(cleanup, childB) == 1);
  // FINALFAIL-05: double cleanup fails closed. A CleanedFailed state
  // cannot re-enter failure; a second cleanup over the already-retired
  // registry rejects instead of retiring twice.
  ok &= expect(!dualj::semantics::detail::enterAggregateConstructionFailure(
      *outcome.cleaned,
      AggregateConstructionFailureKind::InvalidConstructionState)
                    .has_value());
  const auto failing = dualj::semantics::detail::
      enterAggregateConstructionFailure(
          vvState,
          AggregateConstructionFailureKind::InvalidConstructionState);
  ok &= expect(failing.has_value());
  ok &= expect(!dualj::semantics::detail::cleanupFailedAggregateConstruction(
      values, cleanup, childObligations, graph, *failing)
                    .has_value());
  ok &= expect(externalObligationEntries(cleanup, childA) == 1);
  ok &= expect(externalObligationEntries(cleanup, childB) == 1);
  return ok;
}

// P5B2-FINALFAIL-02: prospective graph / aggregate formation rejection
// AFTER all fields are active -> the same frozen cleanup, exactly
// once, zero parent publication. Test-only adversarial fixture: a
// forged non-dense field schema through the detail kernel (production
// derives dense schemas from the authoritative context; no
// caller-controlled schema authority exists in production).
bool formationRejectionFinalizationCleanup() {
  KernelFixture f;
  bool ok = true;
  const auto *m = f.context->findNominalType("M");
  const ValueInstanceId child{701};
  std::vector<ValueRecord> values{
      {child, SemanticType::builtin(MvmTypeKind::VectorFloat64),
       std::nullopt}};
  std::vector<CleanupObligation> cleanup{
      CleanupObligation{child, CleanupScopeId{1}, StagingId{7}, true}};
  std::vector<AggregateChildCleanupObligation> childObligations;
  std::vector<AggregateValueRecord> graph;
  AggregateConstructionState mState{
      AggregateConstructionPhase::Constructing,
      SemanticType::nominal(m->instance), StagingId{7}, std::nullopt,
      {AggregateFieldActivation{m->fields[0].id, child, true}}};
  // Forged non-dense schema: FieldOrdinal{1} with schema size 1 -> the
  // frozen formAggregateValue density gate rejects.
  std::vector<AggregateFieldSchema> forgedSchema{
      AggregateFieldSchema{FieldId{m->declaration, FieldOrdinal{1}},
                           SemanticType::builtin(
                               MvmTypeKind::VectorFloat64),
                           TypeSemantics{AssignmentMode::Move, true}}};
  ok &= expect(!dualj::semantics::detail::proposeAggregateFinalization(
      mState, forgedSchema, values, cleanup, childObligations, graph,
      ValueInstanceId{702})
                    .has_value());
  const auto outcome = runFrozenFinalizationFailureCleanup(
      *f.context, mState, values, cleanup, childObligations, graph);
  if (!expect(outcome.cleaned.has_value()))
    return false;
  ok &= expect(outcome.cleaned->phase ==
               AggregateConstructionPhase::CleanedFailed);
  ok &= expect(outcome.retiredExternal.size() == 1);
  ok &= expect(outcome.retiredExternal[0].value == child);
  ok &= expect(!outcome.retiredExternal[0].active);
  // Zero parent publication: the rejected candidate never became a
  // value, a graph parent, or a cleanup owner.
  for (const auto &record : values)
    ok &= expect(record.value != ValueInstanceId{702});
  for (const auto &record : graph)
    ok &= expect(record.value != ValueInstanceId{702});
  for (const auto &obligation : cleanup)
    ok &= expect(obligation.value != ValueInstanceId{702});
  return ok;
}

// P5B2-FINALFAIL-03: publication validation rejection (the registry
// mutates between proposal and publication; freshness re-validation
// rejects inside the barrier) -> the same frozen cleanup, exactly
// once, zero parent publication.
bool publicationValidationRejectionFinalizationCleanup() {
  KernelFixture f;
  bool ok = true;
  const auto *m = f.context->findNominalType("M");
  const ValueInstanceId child{801};
  std::vector<ValueRecord> values{
      {child, SemanticType::builtin(MvmTypeKind::VectorFloat64),
       std::nullopt}};
  std::vector<CleanupObligation> cleanup{
      CleanupObligation{child, CleanupScopeId{1}, StagingId{7}, true}};
  std::vector<AggregateChildCleanupObligation> childObligations;
  std::vector<AggregateValueRecord> graph;
  AggregateConstructionState mState{
      AggregateConstructionPhase::Constructing,
      SemanticType::nominal(m->instance), StagingId{7}, std::nullopt,
      {AggregateFieldActivation{m->fields[0].id, child, true}}};
  const ValueInstanceId candidate{900};
  const auto proposal = dualj::source::proposeAggregateFinalization(
      *f.context, values, cleanup, childObligations, graph, mState,
      candidate);
  if (!expect(proposal.has_value()))
    return false;
  ok &= expect(proposal->state.phase ==
               AggregateConstructionPhase::CompleteUnpublished);
  // Adversarial interleave: a value record claims the candidate id
  // before publication. The publication kernel re-validates freshness
  // against the CURRENT registries and rejects.
  auto mutatedValues = values;
  mutatedValues.push_back(ValueRecord{
      candidate, SemanticType::builtin(MvmTypeKind::Float64),
      std::nullopt});
  ok &= expect(!dualj::source::publishAggregateConstruction(
      *f.context, mutatedValues, cleanup, childObligations, graph,
      *proposal, BindingId{910}, CleanupScopeId{1})
                    .has_value());
  const auto outcome = runFrozenFinalizationFailureCleanup(
      *f.context, mState, mutatedValues, cleanup, childObligations,
      graph);
  if (!expect(outcome.cleaned.has_value()))
    return false;
  ok &= expect(outcome.cleaned->phase ==
               AggregateConstructionPhase::CleanedFailed);
  ok &= expect(outcome.retiredExternal.size() == 1);
  ok &= expect(!outcome.retiredExternal[0].active);
  // Zero parent publication: no nominal parent ValueRecord for the
  // candidate, no aggregate record, no parent obligation (the
  // adversarial scalar record is clearly not a parent artifact — its
  // type is not the construction's nominal type).
  for (const auto &record : mutatedValues)
    if (record.value == candidate)
      ok &= expect(record.type != SemanticType::nominal(m->instance));
  for (const auto &record : graph)
    ok &= expect(record.value != candidate);
  for (const auto &obligation : cleanup)
    ok &= expect(obligation.value != candidate);
  return ok;
}

// ---------------------------------------------------------------------
// Evaluator layer: the full production pipeline over real .duj source.
// ---------------------------------------------------------------------

// P5B2-PUB-01/02/03/04 + P5B2-TEMP-02: a real source construction
// reaches CompleteUnpublished, fields execute with NO parent
// (Constructing), the parent V exists only after atomic publication,
// the graph record is published exactly once, and the synthetic
// carrier never enters lexical/named bindings.
bool realConstructionReachesCompleteUnpublished() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function build_pos() -> Float64\n"
                     "  Float64 x1\n"
                     "  x1 = 1.0\n"
                     "  Float64 x2\n"
                     "  x2 = 2.0\n"
                     "  Position(x = x1, y = x2)\n"
                     "  x1\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *execution = firstExecution(p.results, "build_pos");
  if (!expect(execution != nullptr))
    return false;
  // PUB-01: CompleteUnpublished was reached for real.
  ok &= expect(execution->finalization.reached);
  ok &= expect(execution->finalization.completeUnpublished);
  ok &= expect(execution->finalization.phase ==
               AggregateConstructionPhase::CompleteUnpublished);
  ok &= expect(execution->finalization.parentCandidate.has_value());
  ok &= expect(execution->finalization.prospectiveGraph.has_value());
  ok &= expect(execution->finalization.prospectiveGraph->value ==
               *execution->finalization.parentCandidate);
  ok &= expect(execution->finalization.prospectiveGraph->children.size() ==
               2);
  // PUB-02: during field evaluation/activation NO parent existed.
  ok &= expect(execution->fields.size() == 2);
  for (const auto &field : execution->fields) {
    ok &= expect(field.activated);
    ok &= expect(field.phase == AggregateConstructionPhase::Constructing);
  }
  // PUB-03: the parent V exists only after atomic publication.
  ok &= expect(execution->publication.published);
  ok &= expect(execution->publication.parentValue ==
               execution->finalization.parentCandidate);
  ok &= expect(execution->state.has_value());
  ok &= expect(execution->state->phase == AggregateConstructionPhase::Published);
  ok &= expect(hasLocalRootProvenance(p.results, "build_pos",
                                      *execution->publication.parentValue));
  // PUB-04: exactly one aggregate graph record for the parent.
  ok &= expect(graphRecordCount(p.results, "build_pos", *f.desc("Position")) ==
              1);
  const auto *record = graphRecordFor(
      p.results, "build_pos", *execution->publication.parentValue);
  ok &= expect(record != nullptr);
  // TEMP-02: the synthetic temporary carrier never enters lexical
  // declarations, named bindings, or lexical lookup.
  ok &= expect(execution->publication.temporaryCarrier.has_value());
  const auto carrier = *execution->publication.temporaryCarrier;
  ok &= expect(carrier.value() != execution->staging.value());
  ok &= expect(p.lexical.findDeclarationForBinding(carrier) == nullptr);
  const auto *fn = function(p.results, "build_pos");
  if (expect(fn != nullptr))
    for (const auto &b : fn->finalBindings)
      ok &= expect(b.binding != carrier);
  // Cleanup-free temporary: zero obligations for the parent.
  ok &= expect(obligationCount(p.results, "build_pos",
                               *execution->publication.parentValue) == 0);
  return ok;
}

// P5B2-TEMP-01 + P5B2-TAIL-01: the demanded tail construction enters
// the existing Step-230 result staging with the exact nominal type and
// the exact parent V as an Owned value.
bool copyTailResultStages() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function make_pos() -> Position\n"
                     "  Float64 x1\n"
                     "  x1 = 1.0\n"
                     "  Float64 x2\n"
                     "  x2 = 2.0\n"
                     "  Position(x = x1, y = x2)\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "make_pos");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  ok &= expect(fn->evidence.has_value());
  ok &= expect(fn->expectationCheck.has_value());
  ok &= expect(fn->expectationCheck->kind ==
               FunctionResultExpectationCheckKind::Satisfied);
  const auto *execution = firstExecution(p.results, "make_pos");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(execution->publication.published);
  const auto parentV = *execution->publication.parentValue;
  // TEMP-01 + TAIL-01: the Step-230 observation carries the nominal
  // type, Owned ownership, and the exact published parent V.
  ok &= expect(fn->observations.size() == 1);
  if (expect(fn->observations.size() == 1)) {
    const auto &observation = fn->observations[0];
    ok &= expect(observation.exitObservation.completion.valueType ==
                 f.nominalType("Position"));
    ok &= expect(observation.exitObservation.ownership ==
                 FunctionResultOwnership::Owned);
    // Copy nominal: the staged result is a FRESH whole-aggregate copy;
    // the published temporary source stays distinct.
    ok &= expect(observation.carrierTransfer ==
                 SourceResultObservation::CarrierTransfer::Copy);
    ok &= expect(observation.concreteValue.has_value());
    ok &= expect(observation.concreteValue != parentV);
    ok &= expect(hasLocalRootProvenance(p.results, "make_pos",
                                        *observation.concreteValue));
    // TEMP-03: the cleanup-free temporary creates ZERO obligations —
    // neither for the published source temporary nor for the staged
    // copy. No fake no-op cleanup responsibility exists.
    ok &= expect(obligationCount(p.results, "make_pos", parentV) == 0);
    ok &= expect(obligationCount(p.results, "make_pos",
                                 *observation.concreteValue) == 0);
  }
  // The published temporary V_source remains a distinct temporary
  // (its graph record persists until its legal lifetime ends; the Copy
  // was not optimized away).
  ok &= expect(graphRecordFor(p.results, "make_pos", parentV) != nullptr);
  ok &= expect(graphRecordCount(p.results, "make_pos", *f.desc("Position")) ==
              2);
  return ok;
}

// P5B2-TEMP-04/05 + P5B2-TAIL-02: the Move tail keeps the SAME parent
// V, rehomes the temporary's external obligation exactly once to a
// result StagingId (never the construction StagingId), and leaves
// exactly one active external obligation.
bool moveTailResultStages() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function make_m() -> M\n"
                     "  VectorFloat64 m1\n"
                     "  m1 = make_vector()\n"
                     "  M(v = m1)\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "make_m");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  ok &= expect(fn->evidence.has_value());
  ok &= expect(fn->expectationCheck->kind ==
               FunctionResultExpectationCheckKind::Satisfied);
  const auto *execution = firstExecution(p.results, "make_m");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(execution->publication.published);
  const auto parentV = *execution->publication.parentValue;
  // TAIL-02: Move result transfer preserves the exact parent V.
  ok &= expect(fn->observations.size() == 1);
  if (expect(fn->observations.size() == 1)) {
    const auto &observation = fn->observations[0];
    ok &= expect(observation.exitObservation.completion.valueType ==
                 f.nominalType("M"));
    ok &= expect(observation.exitObservation.ownership ==
                 FunctionResultOwnership::Owned);
    ok &= expect(observation.carrierTransfer ==
                 SourceResultObservation::CarrierTransfer::Move);
    ok &= expect(observation.concreteValue == parentV);
  }
  // TEMP-04: exactly ONE active external obligation for the published
  // parent, staged for the result.
  ok &= expect(obligationCount(p.results, "make_m", parentV) == 1);
  const auto *obligation = obligationFor(p.results, "make_m", parentV);
  if (expect(obligation != nullptr)) {
    ok &= expect(obligation->active);
    ok &= expect(std::holds_alternative<StagingId>(obligation->carrier));
    // TEMP-05: the carrier is the dedicated result staging — never the
    // construction StagingId, and never the temporary BindingId after
    // staging took over.
    ok &= expect(std::get<StagingId>(obligation->carrier) !=
                 execution->staging);
  }
  // The temporary adapter is no longer the active owner.
  ok &= expect(execution->publication.temporaryCarrier.has_value());
  for (const auto &candidate : fn->finalCleanupObligations)
    ok &= expect(!(std::holds_alternative<BindingId>(candidate.carrier) &&
                   std::get<BindingId>(candidate.carrier) ==
                       *execution->publication.temporaryCarrier &&
                   candidate.active));
  return ok;
}

// P5B2-ASGN-01/02/03: p = M(v = m1) — the construction RHS publishes
// the destinationless temporary before the destination is committed;
// publication knows no destination; the Move-mode assignment keeps the
// SAME parent V and rehomes the cleanup responsibility to p.
bool moveAssignmentEndToEnd() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function build_m() -> Float64\n"
                     "  VectorFloat64 m1\n"
                     "  m1 = make_vector()\n"
                     "  p = M(v = m1)\n"
                     "  Float64 r\n"
                     "  r = 1.0\n"
                     "  r\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build_m");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *execution = firstExecution(p.results, "build_m");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(execution->publication.published);
  const auto parentV = *execution->publication.parentValue;
  // ASGN-01: the RHS published the temporary; only then did ordinary
  // canonical assignment commit it into p.
  const auto *pBinding = binding(p.results, "build_m", "p");
  if (!expect(pBinding != nullptr))
    return false;
  ok &= expect(pBinding->init == InitState::Initialized);
  // ASGN-03: Move-mode assignment preserves the SAME V (no fresh
  // aggregate clone). The parent is the NEW aggregate; the field
  // child is the moved source V, which stays distinct from the parent.
  ok &= expect(pBinding->value == parentV);
  ok &= expect(execution->fields[0].child != parentV);
  const auto *m1 = binding(p.results, "build_m", "m1");
  if (expect(m1 != nullptr))
    ok &= expect(m1->lastMovedValue == execution->fields[0].child);
  // ASGN-02: publication had no destination authority — the
  // publication record carries no destination, and the destination
  // binding is not the temporary carrier.
  ok &= expect(execution->publication.temporaryCarrier.has_value());
  ok &= expect(pBinding->binding != *execution->publication.temporaryCarrier);
  // Cleanup responsibility rehomed: exactly one active obligation for
  // parentV, carried by p's BindingId; the temporary adapter is no
  // longer an active owner.
  ok &= expect(obligationCount(p.results, "build_m", parentV) == 1);
  const auto *obligation = obligationFor(p.results, "build_m", parentV);
  if (expect(obligation != nullptr)) {
    ok &= expect(obligation->active);
    ok &= expect(std::holds_alternative<BindingId>(obligation->carrier));
    ok &= expect(std::get<BindingId>(obligation->carrier) == pBinding->binding);
  }
  ok &= expect(pBinding->ownsActiveCleanup);
  return ok;
}

// P5B2-ASGN-04/05: p = Position(...) — the Copy-mode assignment mints
// a fresh aggregate V_dest through the frozen whole-aggregate Copy;
// the published temporary V_source stays a distinct temporary and,
// being cleanup-free, ends with zero obligations.
bool copyAssignmentEndToEnd() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function build_pos() -> Position\n"
                     "  Float64 x1\n"
                     "  x1 = 1.0\n"
                     "  Float64 x2\n"
                     "  x2 = 2.0\n"
                     "  p = Position(x = x1, y = x2)\n"
                     "  p\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build_pos");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *execution = firstExecution(p.results, "build_pos");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(execution->publication.published);
  const auto sourceV = *execution->publication.parentValue;
  const auto *pBinding = binding(p.results, "build_pos", "p");
  if (!expect(pBinding != nullptr))
    return false;
  ok &= expect(pBinding->init == InitState::Initialized);
  // ASGN-04: fresh V_dest, never the published temporary.
  ok &= expect(pBinding->value != sourceV);
  ok &= expect(pBinding->value.has_value());
  const auto destV = *pBinding->value;
  const auto *sourceRecord = graphRecordFor(p.results, "build_pos", sourceV);
  const auto *destRecord = graphRecordFor(p.results, "build_pos", destV);
  if (!expect(sourceRecord != nullptr) || !expect(destRecord != nullptr))
    return false;
  ok &= expect(sourceRecord->children.size() == 2);
  ok &= expect(destRecord->children.size() == 2);
  ok &= expect(destRecord->children[0].value !=
               sourceRecord->children[0].value);
  ok &= expect(destRecord->children[1].value !=
               sourceRecord->children[1].value);
  ok &= expect(destRecord->children[0].value !=
               destRecord->children[1].value);
  // ASGN-05: the copied source temporary ends correctly — cleanup-free
  // Copy nominal: zero obligations for V_source, zero for V_dest; the
  // Copy was not optimized away (both aggregates exist).
  ok &= expect(obligationCount(p.results, "build_pos", sourceV) == 0);
  ok &= expect(obligationCount(p.results, "build_pos", destV) == 0);
  // Three distinct Position aggregates: the published source
  // temporary, the assignment Copy destination, and the tail-staged
  // Copy result. The Copy was never optimized away.
  ok &= expect(graphRecordCount(p.results, "build_pos", *f.desc("Position")) ==
              3);
  // The source binding x1/x2 stay Initialized (Copy, not Move).
  const auto *x1 = binding(p.results, "build_pos", "x1");
  if (expect(x1 != nullptr))
    ok &= expect(x1->init == InitState::Initialized);
  // The tail p is a Copy nominal binding -> staged fresh result.
  ok &= expect(fn->observations.size() == 1);
  if (expect(fn->observations.size() == 1)) {
    const auto &observation = fn->observations[0];
    ok &= expect(observation.carrierTransfer ==
                 SourceResultObservation::CarrierTransfer::Copy);
    ok &= expect(observation.concreteValue.has_value());
    ok &= expect(observation.concreteValue != destV);
    ok &= expect(observation.concreteValue != sourceV);
  }
  return ok;
}

// P5B2-ZERO-01/02: Empty() publishes one exact empty aggregate V, and
// x = Empty() consumes it through ordinary assignment.
bool zeroFieldPublication() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function build_empty() -> Empty\n"
                     "  x = Empty()\n"
                     "  x\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build_empty");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *execution = firstExecution(p.results, "build_empty");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(execution->zeroFieldForm);
  ok &= expect(execution->supported);
  ok &= expect(execution->stagedComplete);
  ok &= expect(execution->fields.empty());
  ok &= expect(execution->finalization.completeUnpublished);
  ok &= expect(execution->publication.published);
  ok &= expect(execution->publication.parentValue.has_value());
  const auto parentV = *execution->publication.parentValue;
  // ZERO-01: the construction published one exact empty aggregate V
  // with an empty graph record.
  const auto *record = graphRecordFor(p.results, "build_empty", parentV);
  if (!expect(record != nullptr))
    return false;
  ok &= expect(record->children.empty());
  // ZERO-02: x = Empty() consumes through ordinary assignment — the
  // frozen Copy law gives x a FRESH aggregate copy of the published
  // temporary (never the temporary itself, never a fake field).
  const auto *xBinding = binding(p.results, "build_empty", "x");
  if (!expect(xBinding != nullptr))
    return false;
  ok &= expect(xBinding->init == InitState::Initialized);
  ok &= expect(xBinding->value != parentV);
  ok &= expect(xBinding->value.has_value());
  const auto *destRecord =
      graphRecordFor(p.results, "build_empty", *xBinding->value);
  if (expect(destRecord != nullptr))
    ok &= expect(destRecord->children.empty());
  ok &= expect(obligationCount(p.results, "build_empty", parentV) == 0);
  ok &= expect(obligationCount(p.results, "build_empty", *xBinding->value) ==
              0);
  // Source temporary + assignment copy + tail-staged copy: three
  // distinct empty aggregates.
  ok &= expect(graphRecordCount(p.results, "build_empty", *f.desc("Empty")) ==
              3);
  return ok;
}

// P5B2-CLEAN-01: an unused cleanup-requiring construction temporary
// cleans exactly once at the applicable statement boundary.
bool unusedMoveTemporaryCleansOnce() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function build_m_unused() -> Float64\n"
                     "  VectorFloat64 m1\n"
                     "  m1 = make_vector()\n"
                     "  M(v = m1)\n"
                     "  Float64 r\n"
                     "  r = 1.0\n"
                     "  r\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build_m_unused");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *execution = firstExecution(p.results, "build_m_unused");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(execution->publication.published);
  const auto parentV = *execution->publication.parentValue;
  ok &= expect(graphRecordCount(p.results, "build_m_unused", *f.desc("M")) ==
              1);
  // Exactly one obligation for the temporary, retired exactly once at
  // the statement boundary.
  ok &= expect(obligationCount(p.results, "build_m_unused", parentV) == 1);
  const auto *obligation =
      obligationFor(p.results, "build_m_unused", parentV);
  if (expect(obligation != nullptr))
    ok &= expect(!obligation->active);
  // The re-anchored child obligation is also retired exactly once.
  const auto child = execution->fields[0].child;
  ok &= expect(child.has_value());
  if (child.has_value()) {
    std::size_t childObligations = 0;
    for (const auto &item : fn->finalAggregateChildCleanup)
      if (item.child == *child)
        ++childObligations;
    ok &= expect(childObligations == 1);
    for (const auto &item : fn->finalAggregateChildCleanup)
      if (item.child == *child)
        ok &= expect(!item.active);
  }
  return ok;
}

// P5B2-CLEAN-02: an unused cleanup-free construction temporary creates
// NO fake cleanup of any kind.
bool unusedCopyTemporaryCreatesNoFakeCleanup() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function build_pos_unused() -> Float64\n"
                     "  Float64 x1\n"
                     "  x1 = 1.0\n"
                     "  Float64 x2\n"
                     "  x2 = 2.0\n"
                     "  Position(x = x1, y = x2)\n"
                     "  x1\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build_pos_unused");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *execution = firstExecution(p.results, "build_pos_unused");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(execution->publication.published);
  const auto parentV = *execution->publication.parentValue;
  ok &= expect(obligationCount(p.results, "build_pos_unused", parentV) == 0);
  for (const auto &field : execution->fields)
    if (field.child.has_value())
      ok &= expect(obligationCount(p.results, "build_pos_unused",
                                   *field.child) == 0);
  return ok;
}

// P5B2-FAIL-02 (evaluator layer): activation failure publishes
// nothing; moved sources are never resurrected.
bool evaluatorFailurePublishesNothing() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function build_vv_fail() -> Float64\n"
                     "  VectorFloat64 c\n"
                     "  c = make_vector()\n"
                     "  VV(v1 = c, v2 = c)\n"
                     "  Float64 r\n"
                     "  r = 1.0\n"
                     "  r\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build_vv_fail");
  if (!expect(fn != nullptr))
    return false;
  const auto *execution = firstExecution(p.results, "build_vv_fail");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(!execution->stagedComplete);
  ok &= expect(!execution->finalization.completeUnpublished);
  ok &= expect(!execution->publication.published);
  ok &= expect(!execution->publication.parentValue.has_value());
  ok &= expect(execution->state.has_value());
  ok &= expect(execution->state->phase ==
               AggregateConstructionPhase::CleanedFailed);
  // The failed VV target has NO aggregate graph record and NO parent
  // ValueRecord of any kind.
  ok &= expect(graphRecordCount(p.results, "build_vv_fail", *f.desc("VV")) ==
              0);
  // Non-resurrection: c stays MovedFrom with the same moved value.
  const auto *cBinding = binding(p.results, "build_vv_fail", "c");
  if (!expect(cBinding != nullptr))
    return false;
  ok &= expect(cBinding->init == InitState::Uninitialized);
  ok &= expect(cBinding->uninitializedCause == UninitializedCause::MovedFrom);
  ok &= expect(cBinding->lastMovedValue == execution->fields[0].child);
  ok &= expect(!cBinding->value.has_value());
  // The rehomed child obligation was retired exactly once.
  const auto child = execution->fields[0].child;
  if (expect(child.has_value())) {
    ok &= expect(obligationCount(p.results, "build_vv_fail", *child) == 1);
    const auto *obligation =
        obligationFor(p.results, "build_vv_fail", *child);
    if (expect(obligation != nullptr))
      ok &= expect(!obligation->active);
  }
  return ok;
}


// ---------------------------------------------------------------------
// Phase 5B.2-R1 (A3): PRODUCTION FORMATION CONTEXT CLOSURE. A true
// end-to-end callable-formation fixture through the actual production
// entry (analyzeDualJSourceProgram): parse -> nominal formation ->
// lexical -> construction resolution (once) -> callable contract
// formation -> flow -> result producer. The SAME resolution and type
// context lineage must reach formation AND result analysis.
// ---------------------------------------------------------------------
bool productionFormationConstructionTail() {
  bool ok = true;
  const auto analysis = analyzeDualJSourceProgram(
      "struct Position\n"
      "  Float64 x\n"
      "  Float64 y\n"
      "end\n"
      "\n"
      "function make(Float64 a, Float64 b) -> Position\n"
      "  Position(x = a, y = b)\n"
      "end\n",
      makeAuthorities());
  const auto nominalType = FunctionResultValueType::mvm(
      SemanticType::nominal(
          analysis.typeContext->findNominalType("Position")->instance));

  // The formed callable contract accepts the nominal result.
  const SourceCallableContractFormationRecord *record = nullptr;
  for (const auto &r : analysis.formation.records)
    if (r.name == "make")
      record = &r;
  if (!expect(record != nullptr))
    return false;
  ok &= expect(record->state == SourceContractFormationState::Complete);
  ok &= expect(record->diagnostics.empty());
  if (!expect(record->contract.has_value()))
    return false;
  ok &= expect(record->contract->resultType() == nominalType);

  // No stale UnknownCallable, no ConstructionEvaluationUnavailable, no
  // front-end construction invalidity on any channel.
  ok &= expect(countResultDiagnostics(
             analysis.program, SourceDiagnosticKind::UnknownCallable) == 0);
  ok &= expect(countResultDiagnostics(
             analysis.program,
             SourceDiagnosticKind::ConstructionEvaluationUnavailable) == 0);
  ok &= expect(countResultDiagnostics(analysis.program,
                                      SourceDiagnosticKind::InvalidConstruction) ==
              0);
  const auto *fn = function(analysis.program, "make");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  ok &= expect(fn->evidence.has_value());
  ok &= expect(fn->expectationCheck.has_value());
  ok &= expect(fn->expectationCheck->kind ==
               FunctionResultExpectationCheckKind::Satisfied);
  ok &= expect(analysis.program.successful());

  // The flow saw the nominal result type: Complete, zero diagnostics.
  const SourceControlFlowFunctionResult *flowFn = nullptr;
  for (const auto &flow : analysis.program.controlFlow.functions)
    if (flow.span == fn->span)
      flowFn = &flow;
  if (!expect(flowFn != nullptr))
    return false;
  ok &= expect(flowFn->completeness == SourceFlowCompleteness::Complete);
  ok &= expect(flowFn->diagnostics.empty());

  // Nominal construction resolved exactly once; the result producer
  // published the aggregate; the tail staged through Step 230.
  if (!expect(fn->constructions.size() == 1))
    return false;
  const auto &execution = fn->constructions[0];
  ok &= expect(execution.stagedComplete);
  ok &= expect(execution.finalization.completeUnpublished);
  ok &= expect(execution.publication.published);
  ok &= expect(execution.publication.parentValue.has_value());
  ok &= expect(graphRecordFor(analysis.program, "make",
                             *execution.publication.parentValue) != nullptr);
  // Published temporary + tail-staged Copy result: two Position
  // aggregates.
  ok &= expect(graphRecordCount(analysis.program, "make",
                                *analysis.typeContext->findNominalType(
                                    "Position")) == 2);
  if (!expect(fn->observations.size() == 1))
    return false;
  const auto &observation = fn->observations[0];
  ok &= expect(observation.exitObservation.completion.valueType == nominalType);
  ok &= expect(observation.exitObservation.ownership ==
               FunctionResultOwnership::Owned);
  return ok;
}

// P5B2-RESULT-01/02 (C2): NormalTail vs ExplicitReturn nominal result
// parity. Both channels enter the SAME source-result adapter: same
// result SemanticType, same Copy/Move disposition, same ValueInstance
// identity law, same cleanup staging law; only the source-origin
// channel differs.
bool tailAndExplicitReturnParity() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function make_tail(Float64 a, Float64 b) -> Position\n"
                     "  Position(x = a, y = b)\n"
                     "end\n"
                     "\n"
                     "function make_ret(Float64 a, Float64 b) -> Position\n"
                     "  return Position(x = a, y = b)\n"
                     "end\n"
                     "\n"
                     "function move_tail() -> M\n"
                     "  VectorFloat64 m1\n"
                     "  m1 = make_vector()\n"
                     "  M(v = m1)\n"
                     "end\n"
                     "\n"
                     "function move_ret() -> M\n"
                     "  VectorFloat64 m1\n"
                     "  m1 = make_vector()\n"
                     "  return M(v = m1)\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *tail = function(p.results, "make_tail");
  const auto *ret = function(p.results, "make_ret");
  const auto *mTail = function(p.results, "move_tail");
  const auto *mRet = function(p.results, "move_ret");
  if (!expect(tail != nullptr) || !expect(ret != nullptr) ||
      !expect(mTail != nullptr) || !expect(mRet != nullptr))
    return false;
  for (const auto *fn : {tail, ret, mTail, mRet}) {
    ok &= expect(fn->diagnostics.empty());
    ok &= expect(fn->evidence.has_value());
    ok &= expect(fn->expectationCheck.has_value());
    ok &= expect(fn->expectationCheck->kind ==
                 FunctionResultExpectationCheckKind::Satisfied);
  }

  // RESULT-01 (Copy nominal): tail -> NormalTail channel.
  if (!expect(tail->observations.size() == 1))
    return false;
  {
    const auto &observation = tail->observations[0];
    ok &= expect(observation.origin == SourceResultOrigin::NormalTail);
    ok &= expect(observation.exitObservation.completion.valueType ==
                 f.nominalType("Position"));
    ok &= expect(observation.exitObservation.ownership ==
                 FunctionResultOwnership::Owned);
    ok &= expect(observation.carrierTransfer ==
                 SourceResultObservation::CarrierTransfer::Copy);
    const auto *execution = firstExecution(p.results, "make_tail");
    if (expect(execution != nullptr)) {
      ok &= expect(execution->publication.published);
      ok &= expect(observation.concreteValue.has_value());
      ok &= expect(observation.concreteValue !=
                   *execution->publication.parentValue);
    }
  }

  // RESULT-02 (Copy nominal): explicit return -> ExplicitReturn
  // channel, same type / disposition / identity / staging law.
  if (!expect(ret->observations.size() == 1))
    return false;
  {
    const auto &observation = ret->observations[0];
    ok &= expect(observation.origin == SourceResultOrigin::ExplicitReturn);
    ok &= expect(observation.exitObservation.completion.valueType ==
                 f.nominalType("Position"));
    ok &= expect(observation.exitObservation.ownership ==
                 FunctionResultOwnership::Owned);
    ok &= expect(observation.carrierTransfer ==
                 SourceResultObservation::CarrierTransfer::Copy);
    const auto *execution = firstExecution(p.results, "make_ret");
    if (expect(execution != nullptr)) {
      ok &= expect(execution->publication.published);
      ok &= expect(observation.concreteValue.has_value());
      ok &= expect(observation.concreteValue !=
                   *execution->publication.parentValue);
    }
  }

  // Move-nominal parity: tail vs explicit return keep the SAME parent
  // V and the SAME cleanup staging law (one active StagingId-carried
  // obligation for the parent).
  for (const auto *fn : {mTail, mRet}) {
    if (!expect(fn->observations.size() == 1))
      continue;
    const auto &observation = fn->observations[0];
    ok &= expect(observation.exitObservation.completion.valueType ==
                 f.nominalType("M"));
    ok &= expect(observation.exitObservation.ownership ==
                 FunctionResultOwnership::Owned);
    ok &= expect(observation.carrierTransfer ==
                 SourceResultObservation::CarrierTransfer::Move);
    const auto *execution = firstExecution(p.results, fn->name);
    if (expect(execution != nullptr)) {
      ok &= expect(execution->publication.published);
      ok &= expect(observation.concreteValue ==
                   execution->publication.parentValue);
      const auto parentV = *execution->publication.parentValue;
      ok &= expect(obligationCount(p.results, fn->name, parentV) == 1);
      const auto *obligation =
          obligationFor(p.results, fn->name, parentV);
      if (expect(obligation != nullptr)) {
        ok &= expect(obligation->active);
        ok &= expect(std::holds_alternative<StagingId>(
            obligation->carrier));
        ok &= expect(std::get<StagingId>(obligation->carrier) !=
                     execution->staging);
      }
    }
  }
  ok &= expect(mTail->observations[0].origin ==
               SourceResultOrigin::NormalTail);
  ok &= expect(mRet->observations[0].origin ==
               SourceResultOrigin::ExplicitReturn);
  return ok;
}

// ASGN-02 (stronger): the SAME construction shape published for two
// different destinations yields structurally identical publication
// evidence — publication never knew either destination.
bool publicationIsDestinationIndependent() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function build_two() -> Float64\n"
                     "  VectorFloat64 m1\n"
                     "  m1 = make_vector()\n"
                     "  p1 = M(v = m1)\n"
                     "  VectorFloat64 m2\n"
                     "  m2 = make_vector()\n"
                     "  p2 = M(v = m2)\n"
                     "  Float64 r\n"
                     "  r = 1.0\n"
                     "  r\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build_two");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  if (!expect(fn->constructions.size() == 2))
    return false;
  const auto &first = fn->constructions[0];
  const auto &second = fn->constructions[1];
  ok &= expect(first.publication.published);
  ok &= expect(second.publication.published);
  ok &= expect(first.publication.parentValue != second.publication.parentValue);
  const auto *p1 = binding(p.results, "build_two", "p1");
  const auto *p2 = binding(p.results, "build_two", "p2");
  if (!expect(p1 != nullptr) || !expect(p2 != nullptr))
    return false;
  ok &= expect(p1->value == first.publication.parentValue);
  ok &= expect(p2->value == second.publication.parentValue);
  ok &= expect(graphRecordCount(p.results, "build_two", *f.desc("M")) == 2);
  return ok;
}

} // namespace

int main() {
  bool ok = true;
  // Kernel layer.
  ok &= candidateCollisionRejects();
  ok &= candidateCollisionFinalizationCleanup();
  ok &= formationRejectionFinalizationCleanup();
  ok &= publicationValidationRejectionFinalizationCleanup();
  ok &= prospectiveFailurePublishesNothing();
  ok &= publicationDeltaShape();
  ok &= publicationFailureIsAtomic();
  ok &= malformedCleanupHandoffRejects();
  // Evaluator layer.
  ok &= realConstructionReachesCompleteUnpublished();
  ok &= copyTailResultStages();
  ok &= moveTailResultStages();
  ok &= moveAssignmentEndToEnd();
  ok &= copyAssignmentEndToEnd();
  ok &= zeroFieldPublication();
  ok &= unusedMoveTemporaryCleansOnce();
  ok &= unusedCopyTemporaryCreatesNoFakeCleanup();
  ok &= evaluatorFailurePublishesNothing();
  ok &= publicationIsDestinationIndependent();
  ok &= productionFormationConstructionTail();
  ok &= tailAndExplicitReturnParity();

  if (!ok || failureCount != 0) {
    std::cerr << "PHASE5B2_PUBLICATION_FAIL assertions=" << assertionCount
              << " failures=" << failureCount << "\n";
    return 1;
  }
  std::cout << "PHASE5B2_PUBLICATION_PASS assertions=" << assertionCount
            << "\n";
  return 0;
}
