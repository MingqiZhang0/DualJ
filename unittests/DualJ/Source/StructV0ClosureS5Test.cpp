// DualJ Struct v0 Closure S5 — final whole-chain authority certificates
// and the fail-closed closure matrix, exercised through the production
// formation pipeline (parseDualJSource -> analyzeDualJSourceProgram ->
// analyzeDualJSourceResults).
//
//   S5-CHAIN-A-01   construction -> publication -> S3 result
//                   instantiation -> assignment -> S2 field read in ONE
//                   production chain
//   S5-CHAIN-B-01   nominal parameter witness + consuming source
//                   surface + AFRESH + Step-236 + caller invalidation
//   S5-CHAIN-C-01   EvaluationOwned ephemeral argument needs no marker
//   S5-CHAIN-D-01   Owned SAME-V pass-through: SAME V, NEW authority,
//                   non-resurrection
//   S5-DISCARD-01   missing-acknowledgement discards the already-valid
//                   Step-236 candidate; the world is byte-unchanged
//   S5-MATRIX-*     fail-closed closure matrix: every row rejects
//                   through the current authoritative layer
//   S5-WELLFORMED-* registry well-formedness after nested failure
//
// No new language capability is exercised here: every certificate uses
// only the frozen Struct v0 surface (S1-S4 + STEP236-AFRESH +
// PARAM-BOUNDARY-SURFACE).

#include "DualJ/Semantics/AggregateValueSemantics.h"
#include "DualJ/Source/SourceAggregateSemantics.h"
#include "DualJ/Source/SourceCallableContractFormation.h"
#include "DualJ/Source/SourceNominalConstruction.h"

#include <iostream>
#include <memory>
#include <optional>
#include <source_location>
#include <string_view>
#include <utility>
#include <vector>

using namespace dualj::semantics;
using namespace dualj::source;

namespace {

int assertionCount = 0;
int failureCount = 0;

[[nodiscard]] bool
expect(bool condition,
       std::source_location location = std::source_location::current()) {
  ++assertionCount;
  if (!condition) {
    ++failureCount;
    std::cerr << "failed struct-v0-s5 assertion at " << location.line()
              << "\n";
  }
  return condition;
}

constexpr std::string_view kHeader = R"duj(struct Position
  Float64 x
  Float64 y
end

struct State
  VectorFloat64 psi
end

struct Inner
  Float64 x
end

struct Outer
  Inner inner
  Float64 x
end

struct Empty
end

struct Box
  Int64 value
end
)duj";

[[nodiscard]] FunctionResultValueType f64() {
  return FunctionResultValueType::mvm(MvmTypeKind::Float64);
}
[[nodiscard]] FunctionResultValueType vec() {
  return FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64);
}

[[nodiscard]] ObservableSemantics strictObservable() {
  return ObservableSemantics{IoPermission::NoIO, PanicPermission::NoPanic,
                             NumericContract::Strict};
}

[[nodiscard]] SourceSemanticAuthorities makeAuthorities() {
  static const std::vector<FunctionResultValueType> noArgs{};
  static const std::vector<FunctionResultValueType> vectorArgs{vec()};
  static const std::vector<SourceKnownCallable> callables{
      {"make_vector", noArgs,
       SourceExternalResultSemantic::normal(
           vec(), FunctionResultOwnership::Owned,
           SourceExternalRelationKind::SemanticallyIndependent, std::nullopt,
           SourceExternalOwnedTransferKind::Move)},
      {"read_v", vectorArgs,
       SourceExternalResultSemantic::normal(
           f64(), FunctionResultOwnership::Owned,
           SourceExternalRelationKind::SemanticallyIndependent, std::nullopt,
           SourceExternalOwnedTransferKind::Copy)}};
  static const std::vector<SourceCanonicalCallableDeclaration>
      canonicalExternals{
          {ExternalCallableId{150}, "diverge",
           CanonicalCallableContract{
               noArgs, std::nullopt, {},
               ResultContract{ResultOwnership::Owned,
                              ResultRelation::semanticallyIndependent()},
               {}, {}, {}, strictObservable(),
               CallableCompletion::AlwaysDiverges, std::nullopt}}};
  static const ConservativeSourceDiscardabilityAuthority discardability;
  static const ConservativeSourceIterationAuthority iteration;
  return SourceSemanticAuthorities{callables, discardability, iteration,
                                    canonicalExternals};
}

[[nodiscard]] SourceProgramContractAnalysis
runProgram(std::string_view source) {
  return analyzeDualJSourceProgram(
      std::string(kHeader) + "\n" + std::string(source), makeAuthorities());
}

[[nodiscard]] const SourceFunctionResultAnalysis *
function(const SourceProgramResultAnalysis &results, std::string_view name) {
  for (const auto &fn : results.functions)
    if (fn.name == name)
      return &fn;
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

[[nodiscard]] std::size_t
graphRecordCount(const SourceProgramResultAnalysis &results,
                 std::string_view fnName, SemanticType type) {
  const auto *fn = function(results, fnName);
  if (fn == nullptr)
    return 0;
  std::size_t count = 0;
  for (const auto &record : fn->finalAggregateGraph)
    if (record.type == type)
      ++count;
  return count;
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

[[nodiscard]] std::size_t
countFlowDiagnostics(const SourceProgramResultAnalysis &results,
                     SourceControlFlowDiagnosticKind kind) {
  std::size_t count = 0;
  for (const auto &fn : results.controlFlow.functions)
    for (const auto &d : fn.diagnostics)
      if (d.kind == kind)
        ++count;
  return count;
}

[[nodiscard]] const SourceCallableContractFormationRecord *
formationRecord(const SourceProgramContractAnalysis &analysis,
                std::string_view name) {
  for (const auto &record : analysis.formation.records)
    if (record.name == name)
      return &record;
  return nullptr;
}

[[nodiscard]] const SourceNominalConstructionExecution *
firstExecution(const SourceProgramResultAnalysis &results,
               std::string_view functionName) {
  for (const auto &fn : results.functions)
    if (fn.name == functionName)
      for (const auto &execution : fn.constructions)
        return &execution;
  return nullptr;
}

// The final analysis-world aggregate registries must remain identity/
// topology well-formed, type coherent, authoritatively consistent, and
// child-cleanup unique — the frozen malformed-graph firewall evidence.
[[nodiscard]] bool worldWellFormed(const SourceProgramResultAnalysis &results,
                                   std::string_view fnName,
                                   const SourceProgramTypeContext &context) {
  const auto *fn = function(results, fnName);
  if (fn == nullptr)
    return false;
  const std::span<const AggregateValueRecord> graph =
      fn->finalAggregateGraph;
  const std::span<const AggregateChildCleanupObligation> childCleanup =
      fn->finalAggregateChildCleanup;
  return isAggregateRegistryWellFormed(graph) &&
         isAggregateRegistryTypeCoherent(graph) &&
         isAggregateChildCleanupRegistryWellFormed(childCleanup) &&
         isAggregateRegistryAuthoritativelyConsistent(context, graph);
}

// ---------------------------------------------------------------------
// S5-CHAIN-A-01: one production chain proves construction, atomic
// publication, S3 caller-side result instantiation, ordinary assignment
// Copy, and S2 field read. make() carries the explicit -> Position
// return annotation (S4 spelling authority) and the tail construction.
// ---------------------------------------------------------------------
bool chainA() {
  bool ok = true;
  const auto analysis = runProgram(
      "function make(Float64 x, Float64 y) -> Position\n"
      "  Position(x = x, y = y)\n"
      "end\n"
      "function build() -> Float64\n"
      "  p = make(1.0, 2.0)\n"
      "  z = p.x\n"
      "  z\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  ok &= expect(countResultDiagnostics(analysis.program,
                                      SourceDiagnosticKind::AnalysisIncomplete) ==
               0);

  // Callee side: exactly one construction, activated, published.
  const auto *makeFn = function(analysis.program, "make");
  const auto *execution = firstExecution(analysis.program, "make");
  if (!expect(makeFn != nullptr) || !expect(execution != nullptr))
    return false;
  ok &= expect(makeFn->diagnostics.empty());
  ok &= expect(execution->supported);
  ok &= expect(execution->stagedComplete);
  ok &= expect(execution->state.has_value());
  ok &= expect(execution->state->phase == AggregateConstructionPhase::Published);
  ok &= expect(execution->state->activations.size() == 2);
  ok &= expect(execution->finalization.completeUnpublished);
  ok &= expect(execution->publication.published);
  ok &= expect(execution->publication.parentValue.has_value());

  // Caller side: the result was INSTANTIATED fresh (S3) and the
  // assignment Copy destination is a further fresh aggregate: exactly
  // two complete Position graphs in the caller world.
  const auto *p = binding(analysis.program, "build", "p");
  const auto *z = binding(analysis.program, "build", "z");
  if (!expect(p != nullptr) || !expect(z != nullptr))
    return false;
  ok &= expect(p->init == InitState::Initialized);
  ok &= expect(z->init == InitState::Initialized);
  const auto positionType = SemanticType::nominal(
      analysis.typeContext->findNominalType("Position")->instance);
  ok &= expect(graphRecordCount(analysis.program, "build", positionType) == 2);
  const auto *pRecord = graphRecordFor(analysis.program, "build", *p->value);
  if (!expect(pRecord != nullptr))
    return false;
  ok &= expect(pRecord->children.size() == 2);
  ok &= expect(pRecord->children[0].field ==
               analysis.typeContext->findNominalType("Position")->fields[0].id);
  // Identity law: the caller parent is NOT the callee-published V.
  ok &= expect(*p->value != *execution->publication.parentValue);
  // Field read extraction: z is a fresh independent scalar — never a
  // child of p's graph.
  for (const auto &child : pRecord->children)
    ok &= expect(child.value != *z->value);
  // Cleanup orthogonality: Copy-semantic cleanup-free values fabricate
  // zero obligations anywhere in the chain.
  ok &= expect(obligationCount(analysis.program, "build", *p->value) == 0);
  ok &= expect(obligationCount(analysis.program, "build", *z->value) == 0);
  ok &= expect(obligationCount(analysis.program, "make",
                               *execution->publication.parentValue) == 0);
  // Provenance: caller identities are LocalRoot — never CopyOf/MoveOf
  // the callee representative.
  for (const auto &entry : fn->provenance)
    if (entry.value == *p->value || entry.value == *z->value)
      ok &= expect(entry.kind == ValueLifetimeProvenanceKind::LocalRoot);
  // The frozen malformed-graph firewall holds on both worlds.
  ok &= expect(worldWellFormed(analysis.program, "build",
                               *analysis.typeContext));
  ok &= expect(worldWellFormed(analysis.program, "make",
                               *analysis.typeContext));
  return ok;
}

// ---------------------------------------------------------------------
// S5-CHAIN-B-01: the consuming nominal parameter witness, the
// contextual call surface, AFRESH, Step-236, and the caller
// invalidation — one chain. Position is Copy-semantic and cleanup-free:
// Consume must transfer ZERO obligations on BOTH sides.
// ---------------------------------------------------------------------
bool chainB() {
  bool ok = true;
  const auto analysis = runProgram(
      "function make(Float64 x, Float64 y) -> Position\n"
      "  Position(x = x, y = y)\n"
      "end\n"
      "function take(consuming Position p) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function build() -> Float64\n"
      "  p = make(1.0, 2.0)\n"
      "  take(consuming p)\n"
      "  3.0\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  ok &= expect(countResultDiagnostics(
                   analysis.program,
                   SourceDiagnosticKind::
                       MissingOwnershipTransferAcknowledgement) == 0);
  ok &= expect(countFlowDiagnostics(
                   analysis.program,
                   SourceControlFlowDiagnosticKind::
                       MissingOwnershipTransferAcknowledgement) == 0);

  // Caller invalidation: the named owner is consumed at the boundary.
  const auto *p = binding(analysis.program, "build", "p");
  if (!expect(p != nullptr))
    return false;
  ok &= expect(p->init == InitState::Uninitialized);
  ok &= expect(p->lastMovedValue.has_value());
  ok &= expect(p->uninitializedCause == UninitializedCause::MovedFrom);
  // Cleanup orthogonality: consuming a cleanup-free Copy nominal
  // transfers and fabricates NOTHING on the caller side.
  ok &= expect(obligationCount(analysis.program, "build",
                               *p->lastMovedValue) == 0);
  // The historical caller aggregate graph stays registry-live (no
  // destruction, no fabrication): still the frozen instantiation +
  // assignment-Copy pair.
  const auto positionType = SemanticType::nominal(
      analysis.typeContext->findNominalType("Position")->instance);
  ok &= expect(graphRecordCount(analysis.program, "build", positionType) == 2);

  // Callee side: the parameter witness exists ONLY in the callee
  // analysis (Model B), with a complete fresh representative graph.
  const auto *takeFn = function(analysis.program, "take");
  const auto *witness = binding(analysis.program, "take", "p");
  if (!expect(takeFn != nullptr) || !expect(witness != nullptr))
    return false;
  ok &= expect(takeFn->diagnostics.empty());
  ok &= expect(witness->init == InitState::Initialized);
  ok &= expect(witness->value.has_value());
  // NO-CALLER-ID: the witness V is never the caller argument V.
  ok &= expect(*witness->value != *p->lastMovedValue);
  ok &= expect(graphRecordCount(analysis.program, "take", positionType) == 1);
  const auto *witnessRecord =
      graphRecordFor(analysis.program, "take", *witness->value);
  if (!expect(witnessRecord != nullptr))
    return false;
  ok &= expect(witnessRecord->children.size() == 2);
  // Witness provenance: parameterRoot ONLY — never LocalRoot, never
  // result provenance, never a caller concrete identity.
  std::size_t parameterRoots = 0;
  bool foreignProvenance = false;
  for (const auto &entry : takeFn->provenance) {
    if (entry.value == *witness->value) {
      if (entry.kind == ValueLifetimeProvenanceKind::ParameterRoot)
        ++parameterRoots;
      else
        foreignProvenance = true;
    }
  }
  ok &= expect(parameterRoots == 1);
  ok &= expect(!foreignProvenance);
  // A caller-retained-consistent Consume witness of a cleanup-free type
  // gains ZERO external obligations.
  ok &= expect(obligationCount(analysis.program, "take", *witness->value) == 0);
  ok &= expect(worldWellFormed(analysis.program, "take",
                               *analysis.typeContext));
  ok &= expect(worldWellFormed(analysis.program, "build",
                               *analysis.typeContext));

  // Formation: the source 'consuming' spelling is the contract's
  // boundary ownership (declaration evidence, not an inference).
  const auto *record = formationRecord(analysis, "take");
  if (!expect(record != nullptr && record->contract.has_value()))
    return false;
  ok &= expect(record->contract->parameters()[0].boundaryOwnership ==
               BoundaryOwnership::OwnershipTransferred);
  ok &= expect(record->contract->parameterTypes()[0] ==
               FunctionResultValueType::mvm(positionType));
  return ok;
}

// ---------------------------------------------------------------------
// S5-CHAIN-C-01: an EvaluationOwned ephemeral argument transfers into a
// consuming slot with NO marker; the v0 grammar offers no marker form
// over a non-name argument.
// ---------------------------------------------------------------------
bool chainC() {
  bool ok = true;
  const auto analysis = runProgram(
      "function make(Float64 x, Float64 y) -> Position\n"
      "  Position(x = x, y = y)\n"
      "end\n"
      "function take(consuming Position p) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function build() -> Float64\n"
      "  take(make(1.0, 2.0))\n"
      "  3.0\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  ok &= expect(countResultDiagnostics(
                   analysis.program,
                   SourceDiagnosticKind::
                       MissingOwnershipTransferAcknowledgement) == 0);
  ok &= expect(countFlowDiagnostics(
                   analysis.program,
                   SourceControlFlowDiagnosticKind::
                       MissingOwnershipTransferAcknowledgement) == 0);
  // The ephemeral instantiation graph remains registry-live after the
  // boundary; no Copy ran, no assignment destination exists.
  const auto positionType = SemanticType::nominal(
      analysis.typeContext->findNominalType("Position")->instance);
  ok &= expect(graphRecordCount(analysis.program, "build", positionType) == 1);
  // Cleanup orthogonality: nothing was fabricated anywhere.
  ok &= expect(fn->finalCleanupObligations.size() == 0);
  ok &= expect(worldWellFormed(analysis.program, "build",
                               *analysis.typeContext));
  // The marker has no grammar form over a non-name argument.
  const auto parsed = parseDualJSource(
      std::string(kHeader) +
      "\nfunction build() -> Float64\n"
      "  take(consuming make(1.0, 2.0))\n"
      "end\n");
  ok &= expect(!parsed.complete());
  return ok;
}

// ---------------------------------------------------------------------
// S5-CHAIN-D-01: the Owned SAME-V pass-through. SAME V, NEW authority,
// exactly-one cleanup rehome for a cleanup-requiring type, and
// non-resurrection of the old observation.
// ---------------------------------------------------------------------
bool chainD() {
  bool ok = true;
  const auto analysis = runProgram(
      "function passthrough(consuming State p) -> State\n"
      "  p\n"
      "end\n"
      "function want_pair(State a, State b) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function build_pass() -> Float64\n"
      "  q = State(psi = make_vector())\n"
      "  q = passthrough(consuming q)\n"
      "  read_v(q.psi)\n"
      "end\n"
      "function build_resurrect() -> Float64\n"
      "  q = State(psi = make_vector())\n"
      "  want_pair(q, passthrough(consuming q))\n"
      "  1.0\n"
      "end\n");
  const auto *fn = function(analysis.program, "build_pass");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *q = binding(analysis.program, "build_pass", "q");
  if (!expect(q != nullptr))
    return false;
  // NEW authority: q is current again under the pass-through result.
  ok &= expect(q->init == InitState::Initialized);
  ok &= expect(q->value.has_value());
  // NO GRAPH DUPLICATION + SAME V: exactly one State aggregate ever
  // existed in this caller world — the construction-published parent —
  // and it is still the identity q holds after the pass-through (no
  // Copy, no fresh parent anywhere).
  const auto stateType = SemanticType::nominal(
      analysis.typeContext->findNominalType("State")->instance);
  ok &= expect(graphRecordCount(analysis.program, "build_pass", stateType) ==
               1);
  const auto *qRecord =
      graphRecordFor(analysis.program, "build_pass", *q->value);
  if (!expect(qRecord != nullptr))
    return false;
  ok &= expect(qRecord->children.size() == 1);
  // The applied-call boundary evidence: the consumed argument's exact
  // root IS the caller V — the SAME-V chain crossing the boundary.
  bool sawSameVRoot = false;
  for (const auto &effect : fn->callEffects)
    for (const auto &parameter : effect.parameters)
      if (parameter.actualRoot.has_value() &&
          *parameter.actualRoot == *q->value)
        sawSameVRoot = true;
  ok &= expect(sawSameVRoot);
  // Exactly-one cleanup responsibility, rehomed to the new owner.
  ok &= expect(q->ownsActiveCleanup);
  ok &= expect(obligationCount(analysis.program, "build_pass", *q->value) ==
               1);
  const auto *obligation =
      obligationFor(analysis.program, "build_pass", *q->value);
  if (!expect(obligation != nullptr))
    return false;
  ok &= expect(obligation->active);
  ok &= expect(std::holds_alternative<BindingId>(obligation->carrier));
  ok &= expect(std::get<BindingId>(obligation->carrier) == q->binding);
  ok &= expect(worldWellFormed(analysis.program, "build_pass",
                               *analysis.typeContext));

  // Formation: the pass-through result is Owned SameValueInstanceAs the
  // consumed parameter — the frozen ConsumedParameterSource lane.
  const auto *record = formationRecord(analysis, "passthrough");
  if (!expect(record != nullptr && record->contract.has_value()))
    return false;
  ok &= expect(record->contract->parameters()[0].boundaryOwnership ==
               BoundaryOwnership::OwnershipTransferred);
  ok &= expect(record->contract->result().ownership == ResultOwnership::Owned);
  ok &= expect(record->contract->result().relation.kind() ==
               ResultRelation::Kind::SameValueInstanceAsParameter);

  // NON-RESURRECTION: the OLD q observation stays stale even though the
  // SAME V lives under the pass-through result authority.
  ok &= expect(countResultDiagnostics(
                   analysis.program,
                   SourceDiagnosticKind::ArgumentAuthorityExpired) >= 1);
  const auto *resurrect = function(analysis.program, "build_resurrect");
  if (expect(resurrect != nullptr)) {
    const auto *oldQ = binding(analysis.program, "build_resurrect", "q");
    ok &= expect(oldQ != nullptr && oldQ->init == InitState::Uninitialized);
  }
  ok &= expect(worldWellFormed(analysis.program, "build_resurrect",
                               *analysis.typeContext));
  return ok;
}

// ---------------------------------------------------------------------
// S5-DISCARD-01: the missing-acknowledgement law discards the already
// VALID Step-236 candidate; the caller-visible world is byte-unchanged
// (no consumption, no obligation transfer, no result instantiation).
// ---------------------------------------------------------------------
bool missingMarkerDiscards() {
  bool ok = true;
  const auto analysis = runProgram(
      "function make(Float64 x, Float64 y) -> Position\n"
      "  Position(x = x, y = y)\n"
      "end\n"
      "function take(consuming Position p) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function build() -> Float64\n"
      "  p = make(1.0, 2.0)\n"
      "  take(p)\n"
      "  3.0\n"
      "end\n");
  ok &= expect(countResultDiagnostics(
                   analysis.program,
                   SourceDiagnosticKind::
                       MissingOwnershipTransferAcknowledgement) >= 1);
  ok &= expect(countFlowDiagnostics(
                   analysis.program,
                   SourceControlFlowDiagnosticKind::
                       MissingOwnershipTransferAcknowledgement) >= 1);
  // The real authority blocker never fired: the call was fully legal
  // except for the missing caller acknowledgement.
  ok &= expect(countResultDiagnostics(
                   analysis.program,
                   SourceDiagnosticKind::OwnershipTransferUnavailable) == 0);
  const auto *p = binding(analysis.program, "build", "p");
  if (!expect(p != nullptr))
    return false;
  ok &= expect(p->init == InitState::Initialized);
  ok &= expect(!p->lastMovedValue.has_value());
  ok &= expect(!p->ownsActiveCleanup);
  // The discarded candidate changed zero world state: same two fresh
  // graphs, zero obligations.
  const auto positionType = SemanticType::nominal(
      analysis.typeContext->findNominalType("Position")->instance);
  ok &= expect(graphRecordCount(analysis.program, "build", positionType) == 2);
  ok &= expect(obligationCount(analysis.program, "build", *p->value) == 0);
  ok &= expect(worldWellFormed(analysis.program, "build",
                               *analysis.typeContext));
  return ok;
}

// ---------------------------------------------------------------------
// S5-MATRIX-*: the final fail-closed matrix. Every row rejects through
// the current authoritative layer with its own diagnostic — no stale
// legacy path, no silent acceptance.
// ---------------------------------------------------------------------

// Structural rows (missing/duplicate/unknown field, wrong order) are
// owned by the frozen construction RESOLUTION (SourceNominalConstruction):
// invalid expr, precise failure kind, and the evaluator never publishes
// a parent.
struct StructuralFixture {
  std::unique_ptr<SourceProgramTypeContext> context =
      std::make_unique<SourceProgramTypeContext>();

  StructuralFixture() { context->formNominalTypes(parseDualJSource(kHeader)); }
};

struct StructuralPipeline {
  SourceParseResult parsed;
  SourceLexicalResolutionResult lexical;
  SourceNominalConstructionResolution constructions;
  SourceProgramResultAnalysis results;
};

[[nodiscard]] StructuralPipeline
runStructural(std::string_view source, const StructuralFixture &f) {
  StructuralPipeline p;
  p.parsed = parseDualJSource(std::string(kHeader) + "\n" +
                              std::string(source));
  p.lexical = resolveSourceSyntaxLexically(p.parsed);
  p.constructions =
      resolveSourceNominalConstructions(p.parsed, p.lexical, *f.context);
  SourceLexicalResolutionResult lexicalCopy = p.lexical;
  p.results = analyzeDualJSourceResults(
      p.parsed, std::move(lexicalCopy), makeAuthorities(),
      &p.constructions, *f.context);
  return p;
}

bool matrixStructural() {
  bool ok = true;
  StructuralFixture f;
  ok &= expect(f.context->nominalFormationSucceeded());

  const auto check = [&](std::string_view body,
                         SourceConstructionFailureKind kind) {
    const auto p = runStructural(body, f);
    bool local = true;
    local &= expect(p.parsed.complete());
    local &= expect(p.constructions.constructions.size() == 1);
    local &= expect(!p.constructions.constructions[0].valid);
    bool sawKind = false;
    for (const auto &d : p.constructions.constructions[0].diagnostics)
      if (d.kind == kind)
        sawKind = true;
    local &= expect(sawKind);
    // The evaluator records the unsupported execution and never
    // publishes a parent.
    const auto *execution = firstExecution(p.results, "build");
    local &= expect(execution != nullptr);
    if (execution != nullptr) {
      local &= expect(!execution->supported);
      local &= expect(!execution->publication.published);
      local &= expect(!execution->finalization.reached);
    }
    const auto positionType = SemanticType::nominal(
        f.context->findNominalType("Position")->instance);
    local &= expect(graphRecordCount(p.results, "build", positionType) == 0);
    return local;
  };

  ok &= check("function build() -> Float64\n"
              "  Position(x = 1.0)\n"
              "  3.0\n"
              "end\n",
              SourceConstructionFailureKind::MissingField);
  ok &= check("function build() -> Float64\n"
              "  Position(x = 1.0, x = 2.0)\n"
              "  3.0\n"
              "end\n",
              SourceConstructionFailureKind::DuplicateField);
  ok &= check("function build() -> Float64\n"
              "  Position(z = 1.0, y = 2.0)\n"
              "  3.0\n"
              "end\n",
              SourceConstructionFailureKind::UnknownField);
  ok &= check("function build() -> Float64\n"
              "  Position(y = 1.0, x = 2.0)\n"
              "  3.0\n"
              "end\n",
              SourceConstructionFailureKind::OutOfOrderField);
  return ok;
}

// Semantic rows through the full production formation pipeline.
bool matrixSemantic() {
  bool ok = true;

  // MATRIX-INVALID-RHS: wrong exact field type rejects through the
  // field type/semantics compatibility authority; no parent publishes.
  {
    const auto analysis = runProgram(
        "function build() -> Float64\n"
        "  s = State(psi = make_vector())\n"
        "  Position(x = s, y = 2.0)\n"
        "  3.0\n"
        "end\n");
    ok &= expect(countFlowDiagnostics(
                     analysis.program,
                     SourceControlFlowDiagnosticKind::AssignmentTypeMismatch) >=
                 1);
    ok &= expect(countResultDiagnostics(
                     analysis.program,
                     SourceDiagnosticKind::AssignmentTypeMismatch) >= 1);
    const auto positionType = SemanticType::nominal(
        analysis.typeContext->findNominalType("Position")->instance);
    ok &= expect(graphRecordCount(analysis.program, "build", positionType) ==
                 0);
    ok &= expect(worldWellFormed(analysis.program, "build",
                                 *analysis.typeContext));
  }

  // MATRIX-USE-AFTER-CONSUME: reading through a consumed root rejects
  // through the frozen moved-from authority (the consumed binding is
  // MovedFrom; ordinary expression reads report UseAfterMove — the
  // call-boundary Consume lane reports UseAfterConsume).
  {
    const auto analysis = runProgram(
        "function eat(consuming State s) -> Float64\n"
        "  1.0\n"
        "end\n"
        "function build() -> Float64\n"
        "  q = State(psi = make_vector())\n"
        "  eat(consuming q)\n"
        "  read_v(q.psi)\n"
        "end\n");
    ok &= expect(countResultDiagnostics(
                     analysis.program, SourceDiagnosticKind::UseAfterMove) >=
                 1);
    ok &= expect(countFlowDiagnostics(
                     analysis.program,
                     SourceControlFlowDiagnosticKind::UseAfterMove) >= 1);
    const auto *q = binding(analysis.program, "build", "q");
    ok &= expect(q != nullptr && q->init == InitState::Uninitialized);
  }

  // MATRIX-STALE-ROOT: a whole-value Move retires the old root; the
  // historical aggregate stays registry-live but grants no authority.
  {
    const auto analysis = runProgram(
        "function build() -> Float64\n"
        "  s = State(psi = make_vector())\n"
        "  t = s\n"
        "  read_v(s.psi)\n"
        "end\n");
    ok &= expect(countResultDiagnostics(
                     analysis.program, SourceDiagnosticKind::UseAfterMove) >=
                 1);
    ok &= expect(countFlowDiagnostics(
                     analysis.program,
                     SourceControlFlowDiagnosticKind::UseAfterMove) >= 1);
    const auto *t = binding(analysis.program, "build", "t");
    ok &= expect(t != nullptr && t->init == InitState::Initialized);
    ok &= expect(t != nullptr && t->ownsActiveCleanup);
    const auto stateType = SemanticType::nominal(
        analysis.typeContext->findNominalType("State")->instance);
    ok &= expect(graphRecordCount(analysis.program, "build", stateType) == 1);
  }

  // MATRIX-BORROWED-FIELD-CONSUME: a Move-terminal field read is a
  // Borrowed SAME-V observation with NO MoveOut; the Consume boundary
  // rejects it and the missing-marker hint never fires (frozen §14
  // priority).
  {
    const auto analysis = runProgram(
        "function eat_v(consuming VectorFloat64 v) -> Float64\n"
        "  1.0\n"
        "end\n"
        "function build() -> Float64\n"
        "  q = State(psi = make_vector())\n"
        "  eat_v(q.psi)\n"
        "  3.0\n"
        "end\n");
    ok &= expect(countResultDiagnostics(
                     analysis.program,
                     SourceDiagnosticKind::OwnershipTransferUnavailable) >= 1);
    ok &= expect(countResultDiagnostics(
                     analysis.program,
                     SourceDiagnosticKind::
                         MissingOwnershipTransferAcknowledgement) == 0);
    const auto *q = binding(analysis.program, "build", "q");
    ok &= expect(q != nullptr && q->init == InitState::Initialized);
    ok &= expect(q != nullptr && q->ownsActiveCleanup);
  }

  // MATRIX-UNEXPECTED-ACK: the marker on a CallerRetains slot rejects
  // with zero caller-state change.
  {
    const auto analysis = runProgram(
        "function make(Float64 x, Float64 y) -> Position\n"
        "  Position(x = x, y = y)\n"
        "end\n"
        "function inspect(Position p) -> Float64\n"
        "  1.0\n"
        "end\n"
        "function build() -> Float64\n"
        "  p = make(1.0, 2.0)\n"
        "  inspect(consuming p)\n"
        "  3.0\n"
        "end\n");
    ok &= expect(countResultDiagnostics(
                     analysis.program,
                     SourceDiagnosticKind::
                         UnexpectedOwnershipTransferAcknowledgement) >= 1);
    ok &= expect(countFlowDiagnostics(
                     analysis.program,
                     SourceControlFlowDiagnosticKind::
                         UnexpectedOwnershipTransferAcknowledgement) >= 1);
    const auto *p = binding(analysis.program, "build", "p");
    ok &= expect(p != nullptr && p->init == InitState::Initialized);
    ok &= expect(p != nullptr && !p->lastMovedValue.has_value());
  }

  // MATRIX-STALE-AFRESH: the inner consumption retires the authority
  // the outer argument was evaluated against; exactly one consumption.
  {
    const auto analysis = runProgram(
        "function passthrough(consuming State p) -> State\n"
        "  p\n"
        "end\n"
        "function want_pair(State a, State b) -> Float64\n"
        "  1.0\n"
        "end\n"
        "function build() -> Float64\n"
        "  q = State(psi = make_vector())\n"
        "  want_pair(q, passthrough(consuming q))\n"
        "  3.0\n"
        "end\n");
    ok &= expect(countResultDiagnostics(
                     analysis.program,
                     SourceDiagnosticKind::ArgumentAuthorityExpired) >= 1);
    const auto *q = binding(analysis.program, "build", "q");
    ok &= expect(q != nullptr && q->init == InitState::Uninitialized);
    ok &= expect(q != nullptr && !q->ownsActiveCleanup);
  }

  // MATRIX-DOUBLE-CONSUME: same-V double Consume rejects atomically
  // with the frozen alias diagnostic; zero outer transfer.
  {
    const auto analysis = runProgram(
        "function cc(consuming State a, consuming State b) -> Float64\n"
        "  1.0\n"
        "end\n"
        "function build() -> Float64\n"
        "  q = State(psi = make_vector())\n"
        "  cc(consuming q, consuming q)\n"
        "  3.0\n"
        "end\n");
    ok &= expect(countResultDiagnostics(
                     analysis.program,
                     SourceDiagnosticKind::AliasConsumeConflict) >= 1);
    ok &= expect(countResultDiagnostics(
                     analysis.program,
                     SourceDiagnosticKind::UseAfterConsume) == 0);
    const auto *q = binding(analysis.program, "build", "q");
    ok &= expect(q != nullptr && q->init == InitState::Initialized);
    ok &= expect(q != nullptr && q->ownsActiveCleanup);
  }

  // MATRIX-MALFORMED-GRAPH-FIREWALL: an outer failure after a nested
  // inner construction retired the inner subtree exactly once; NO Outer
  // record was born and the final world stays well-formed (the frozen
  // malformed-graph firewall holds at every value/world authority).
  {
    const auto analysis = runProgram(
        "function build() -> Float64\n"
        "  Inner(x = 1.0)\n"
        "  Outer(inner = Inner(x = 1.0), x = diverge())\n"
        "  3.0\n"
        "end\n");
    const auto innerType = SemanticType::nominal(
        analysis.typeContext->findNominalType("Inner")->instance);
    const auto outerType = SemanticType::nominal(
        analysis.typeContext->findNominalType("Outer")->instance);
    ok &= expect(graphRecordCount(analysis.program, "build", outerType) == 0);
    // The standalone Inner publication + the nested construction Inner +
    // the field Copy of it: three Inner graphs, all complete; the outer
    // parent was never born.
    ok &= expect(graphRecordCount(analysis.program, "build", innerType) == 3);
    ok &= expect(worldWellFormed(analysis.program, "build",
                                 *analysis.typeContext));
    // The OUTER construction (not the standalone Inner) records the
    // aborted execution: no publication, no finalization.
    const SourceNominalConstructionExecution *outerExecution = nullptr;
    for (const auto &fn : analysis.program.functions)
      if (fn.name == "build")
        for (const auto &execution : fn.constructions)
          if (execution.target ==
              analysis.typeContext->findNominalType("Outer"))
            outerExecution = &execution;
    ok &= expect(outerExecution != nullptr);
    if (outerExecution != nullptr) {
      ok &= expect(!outerExecution->publication.published);
      ok &= expect(!outerExecution->finalization.reached);
    }
  }
  return ok;
}

// ---------------------------------------------------------------------
// S5-RED-FIX-01 (abstract-lane consolidation): an Owned Move-nominal
// binding read inside a structured-control function keeps the frozen
// SAME-V result law — TransferKind derives from the authoritative
// TypeSemantics, never from a hardcoded builtin table. The whole chain
// (construction -> Move result -> S3 instantiation -> assignment ->
// field read) works when the function contains structured control.
// ---------------------------------------------------------------------
bool structuredControlMoveTail() {
  bool ok = true;
  const auto analysis = runProgram(
      "function build() -> State\n"
      "  q = State(psi = make_vector())\n"
      "  Bool cond\n"
      "  cond = true\n"
      "  if cond\n"
      "    q = State(psi = make_vector())\n"
      "  else\n"
      "    q = State(psi = make_vector())\n"
      "  end\n"
      "  q\n"
      "end\n"
      "function use() -> Float64\n"
      "  s = build()\n"
      "  read_v(s.psi)\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  ok &= expect(countResultDiagnostics(
                   analysis.program,
                   SourceDiagnosticKind::ResultTransferUnavailable) == 0);
  // The tail observation keeps the frozen Move carrier transfer (the
  // abstract lane must agree with the concrete lane's law).
  if (expect(!fn->observations.empty()))
    ok &= expect(fn->observations[0].carrierTransfer ==
                 SourceResultObservation::CarrierTransfer::Move);
  // The caller chain (S3 instantiation + ordinary assignment Move)
  // works end to end.
  const auto *use = function(analysis.program, "use");
  if (!expect(use != nullptr))
    return false;
  ok &= expect(use->diagnostics.empty());
  const auto *s = binding(analysis.program, "use", "s");
  ok &= expect(s != nullptr && s->init == InitState::Initialized);
  ok &= expect(s != nullptr && s->ownsActiveCleanup);
  ok &= expect(worldWellFormed(analysis.program, "use",
                               *analysis.typeContext));
  ok &= expect(worldWellFormed(analysis.program, "build",
                               *analysis.typeContext));
  return ok;
}

// REPAIR-B REG-B1..B5/B7/B8 + Move/cleanup semantic certificate. A
// structured branch-local has canonical current-binding flow authority but no
// representative frame identity. Nominal construction consumes that ordinary
// TypedValue directly: no speculative V, no fake frame binding, and no second
// RHS evaluation. Exact parameter/callable-root paths remain concrete.
bool repairBFlowBackedConstruction() {
  bool ok = true;
  const auto analysis = runProgram(R"duj(
function produce(Bool chooseLocal) -> Box
  if chooseLocal
    Int64 localValue = 42
    Box(value=localValue)
  else
    Box(value=1)
  end
end

function literalControl(Bool chooseLocal) -> Box
  if chooseLocal
    Int64 localValue = 7
    Box(value=42)
  else
    Box(value=1)
  end
end

function parameterControl(Int64 input) -> Box
  Box(value=input)
end

function rootControl(Bool chooseLocal) -> Box
  Int64 shared = 42
  if chooseLocal
    Box(value=shared)
  else
    Box(value=shared)
  end
end

function makeBox(Int64 value) -> Box
  Box(value=value)
end

function helperControl(Bool chooseLocal) -> Box
  if chooseLocal
    Int64 localValue = 42
    makeBox(localValue)
  else
    makeBox(1)
  end
end

function nestedControl(Bool outer, Bool inner) -> Box
  if outer
    if inner
      Int64 localValue = 42
      Box(value=localValue)
    else
      Box(value=1)
    end
  else
    Box(value=2)
  end
end

function moveCleanupControl(Bool chooseLocal) -> State
  if chooseLocal
    VectorFloat64 localValue = make_vector()
    State(psi=localValue)
  else
    State(psi=make_vector())
  end
end
)duj");

  for (const auto *name : {"produce", "literalControl", "parameterControl",
                           "rootControl", "makeBox", "helperControl",
                           "nestedControl", "moveCleanupControl"}) {
    const auto *fn = function(analysis.program, name);
    if (!expect(fn != nullptr))
      return false;
    ok &= expect(fn->diagnostics.empty());
    ok &= expect(fn->coverage == FunctionExitCoverage::Complete);
  }
  ok &= expect(countResultDiagnostics(
                   analysis.program,
                   SourceDiagnosticKind::AnalysisIncomplete) == 0);

  const auto *produce = function(analysis.program, "produce");
  if (!expect(produce != nullptr))
    return false;
  const SourceNominalConstructionExecution *flowExecution = nullptr;
  const SourceNominalConstructionExecution *exactExecution = nullptr;
  for (const auto &execution : produce->constructions) {
    if (execution.flowBackedComplete)
      flowExecution = &execution;
    if (execution.publication.published)
      exactExecution = &execution;
  }
  if (!expect(flowExecution != nullptr && exactExecution != nullptr) ||
      !expect(flowExecution->fields.size() == 1))
    return false;
  const auto &flowField = flowExecution->fields.front();
  ok &= expect(flowExecution->supported &&
               !flowExecution->stagedComplete &&
               !flowExecution->publication.published);
  ok &= expect(flowField.supported && flowField.flowBacked &&
               flowField.mode == AssignmentMode::Copy &&
               flowField.sourceBinding.has_value() &&
               !flowField.sourceValue.has_value() &&
               !flowField.child.has_value() && !flowField.activated);
  // The branch-local authority remains lexical/flow-only: it is absent from
  // the concrete frame snapshots and the abstract solver allocated no V.
  for (const auto &snapshot : produce->finalBindings)
    ok &= expect(snapshot.binding != *flowField.sourceBinding);
  const SourceControlFlowFunctionResult *produceFlow = nullptr;
  for (const auto &flow : analysis.program.controlFlow.functions)
    if (flow.span == produce->span)
      produceFlow = &flow;
  ok &= expect(produceFlow != nullptr &&
               produceFlow->valueInstanceAllocations == 0);
  ok &= expect(exactExecution->stagedComplete &&
               exactExecution->publication.published &&
               exactExecution->fields.size() == 1 &&
               exactExecution->fields.front().activated &&
               exactExecution->fields.front().sourceValue.has_value());

  // Parameter and callable-root controls retain exact concrete fusion.
  for (const auto *name : {"parameterControl", "rootControl", "makeBox"}) {
    const auto *fn = function(analysis.program, name);
    bool sawExact = false;
    for (const auto &execution : fn->constructions)
      sawExact = sawExact ||
                 (execution.stagedComplete && execution.publication.published &&
                  !execution.flowBackedComplete);
    ok &= expect(sawExact);
  }

  // Move/cleanup is certified by the abstract flow transition, not by a fake
  // concrete child: one TransferCurrent for the branch-local source and an
  // abstract Move field with no identity/child.
  const auto *moveFn = function(analysis.program, "moveCleanupControl");
  if (!expect(moveFn != nullptr))
    return false;
  const SourceNominalConstructionExecution *moveExecution = nullptr;
  for (const auto &execution : moveFn->constructions)
    if (execution.flowBackedComplete)
      moveExecution = &execution;
  if (!expect(moveExecution != nullptr && moveExecution->fields.size() == 1))
    return false;
  const auto &moveField = moveExecution->fields.front();
  ok &= expect(moveField.flowBacked &&
               moveField.mode == AssignmentMode::Move &&
               moveField.sourceBinding.has_value() &&
               !moveField.sourceValue.has_value() &&
               !moveField.child.has_value());
  const SourceControlFlowFunctionResult *moveFlow = nullptr;
  for (const auto &flow : analysis.program.controlFlow.functions)
    if (flow.span == moveFn->span)
      moveFlow = &flow;
  std::size_t transfers = 0;
  if (moveFlow != nullptr)
    for (const auto &action : moveFlow->cleanup)
      if (action.action == SourceCleanupFlowActionKind::TransferCurrent &&
          action.binding == *moveField.sourceBinding)
        ++transfers;
  ok &= expect(moveFlow != nullptr &&
               moveFlow->valueInstanceAllocations == 0 && transfers == 1);
  return ok;
}

} // namespace

int main() {
  bool ok = true;
  ok &= chainA();
  ok &= chainB();
  ok &= chainC();
  ok &= chainD();
  ok &= missingMarkerDiscards();
  ok &= matrixStructural();
  ok &= matrixSemantic();
  ok &= structuredControlMoveTail();
  ok &= repairBFlowBackedConstruction();
  if (ok && failureCount == 0)
    std::cout << "STRUCT_V0_S5_PASS assertions=" << assertionCount << "\n";
  else
    std::cout << "STRUCT_V0_S5_FAIL assertions=" << assertionCount
              << " failures=" << failureCount << "\n";
  return ok && failureCount == 0 ? 0 : 1;
}
