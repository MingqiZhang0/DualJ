// DualJ Struct v0 Closure S4 — nominal parameters + call-argument
// integration tests.
//
//   S4-TYPE-NOMINAL-01          parameter/result/variable nominal spelling
//                               resolution through the shared type context
//   S4-TYPE-IDENTITY-01         same field shape, distinct nominals reject
//   S4-PARAM-RETAINED-01        caller-retained nominal parameter works
//   S4-PARAM-COPY-01            Copy-semantic retained nominal caller
//                               remains current
//   S4-PARAM-CONSUME-01         explicit OwnershipTransferred nominal
//                               argument consumes the caller
//   S4-PARAM-CONSUME-CLEANUP-01 cleanup follows requiresCleanup, never
//                               Move-ness
//   S4-PARAM-CONSUME-SPELLING-01 no implicit Consume inference from
//                               source/type/body
//   S4-PARAM-WITNESS-01         callee nominal parameter has a complete
//                               representative graph with parameter
//                               provenance, not LocalRoot/result provenance
//   S4-PARAM-NO-CALLER-ID-01    callee representative IDs are not caller
//                               argument IDs
//   S4-ARG-FIELD-COPY-01        Copy terminal field composes through the
//                               normal argument path
//   S4-ARG-FIELD-MOVE-REJECT-01 Borrowed terminal Move field cannot satisfy
//                               the Consume boundary
//   S4-ARG-TYPE-MISMATCH-01     builtin/nominal and nominal/nominal
//                               mismatches reject
//   S4-ARG-MOVED-01             moved/uninitialized nominal argument rejects
//   S4-ARG-MALFORMED-GRAPH-01   graph birth fails all-or-none; the caller
//                               world stays coherent (the firewall lives at
//                               the value/world authorities, not Step-236)
//   S4-ARG-ORDER-01             left-to-right argument evaluation unchanged
//   S4-CALL-ATOMIC-01           Step-236 invalid later argument leaves
//                               earlier parameter-consumption uncommitted
//   S4-RETURN-ANNOTATION-01     explicit -> Position matches inferred
//                               nominal result semantics
//   S4-RELATION-SAMEVALUE-01    nominal SameValue parameter relation maps to
//                               the caller exact parent V
//   S4-RELATION-VIEWOF-01       ViewOf root is never promoted to exact
//                               result V
//   S4-S3-COMPOSITION-01        nominal argument + independent nominal
//                               result composes with frozen S3
//   S4-FLOW-JOIN-01             nominal parameter/binding does not fail
//                               solely because intrinsic TypeSemantics
//                               lookup is unavailable
//
// The Consume lanes run through the production formation pipeline with
// explicit declared canonical contracts (the frozen contract authority —
// S4 invents no Consume source syntax and infers nothing).
// The retained lanes run through the plain production pipeline.

#include "DualJ/Source/SourceCallableContractFormation.h"
#include "DualJ/Source/SourceFieldRead.h"
#include "DualJ/Source/SourceNominalConstruction.h"
#include "DualJ/Source/SourceResultInstantiation.h"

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
    std::cerr << "failed struct-v0-s4 assertion at " << location.line()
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

struct HasState
  State s
end

struct HasPos
  Position p
end
)duj";

[[nodiscard]] FunctionResultValueType f64() {
  return FunctionResultValueType::mvm(MvmTypeKind::Float64);
}
[[nodiscard]] FunctionResultValueType vec() {
  return FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64);
}
[[nodiscard]] FunctionResultValueType nominal(SemanticType type) {
  return FunctionResultValueType::mvm(type);
}

[[nodiscard]] ParameterContract readParameter(std::uint32_t position) {
  return ParameterContract{ContractParameterIndex{position},
                           BoundaryOwnership::CallerRetains,
                           AccessPermission::Read, ShapePermission::ShapeStable,
                           StoragePermission::StorageStable};
}

[[nodiscard]] ParameterContract consumeParameter(std::uint32_t position) {
  return ParameterContract{ContractParameterIndex{position},
                           BoundaryOwnership::OwnershipTransferred,
                           std::nullopt, ShapePermission::ShapeStable,
                           StoragePermission::StorageStable};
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
  // eat is a canonical Consume external: the legacy adapter can never
  // declare OwnershipTransferred, so the ordering certificate uses the
  // canonical contract authority (the frozen Consume category).
  static const std::vector<SourceCanonicalCallableDeclaration>
      canonicalExternals{{ExternalCallableId{40}, "eat",
                          CanonicalCallableContract{
                              {vec()}, f64(), {consumeParameter(0)},
                              ResultContract{
                                  ResultOwnership::Owned,
                                  ResultRelation::semanticallyIndependent()},
                              {}, {}, {}, strictObservable(),
                              CallableCompletion::NormalOnly,
                              FunctionResultTransferMode::Copy}}};
  static const ConservativeSourceDiscardabilityAuthority discardability;
  static const ConservativeSourceIterationAuthority iteration;
  return SourceSemanticAuthorities{callables, discardability, iteration,
                                   canonicalExternals};
}

[[nodiscard]] SourceProgramContractAnalysis
runProgram(std::string_view source) {
  // The production entry forms its OWN type context from the source, so
  // the nominal declarations must be part of the analyzed program.
  return analyzeDualJSourceProgram(
      std::string(kHeader) + "\n" + std::string(source), makeAuthorities());
}

// Manual production-lineage pipeline with a TEST-OWNED program type
// context: the only seam that lets a host-injected declared contract
// (and canonical external declarations) carry THIS analysis' nominal
// identities. Same stage order as analyzeDualJSourceProgram.
[[nodiscard]] SourceProgramContractAnalysis
runDeclared(std::string_view source,
            const std::vector<std::pair<CallableSymbolId,
                                        CanonicalCallableContract>> &declared,
            const SourceProgramTypeContext *contextForExternals) {
  SourceProgramContractAnalysis result;
  auto context = std::make_shared<SourceProgramTypeContext>();
  result.typeContext = context;
  auto parsed = parseDualJSource(std::string(kHeader) + "\n" +
                                 std::string(source));
  context->formNominalTypes(parsed);
  auto lexical = resolveSourceSyntaxLexically(parsed);
  const auto constructions =
      resolveSourceNominalConstructions(parsed, lexical, *context);

  const auto positionType = SemanticType::nominal(
      result.typeContext->findNominalType("Position")->instance);
  const auto positionArgs = std::vector<FunctionResultValueType>{
      nominal(positionType)};
  // Canonical externals for the relation tests: nominal SameValue/ViewOf
  // borrowed results over the caller-retained parameter.
  const std::vector<SourceCanonicalCallableDeclaration> canonicalExternals{
      {ExternalCallableId{41}, "same_pos",
       CanonicalCallableContract{
           positionArgs, nominal(positionType), {readParameter(0)},
           ResultContract{ResultOwnership::Borrowed,
                          ResultRelation::sameValueInstanceAs(
                              ContractParameterIndex{0})},
           {LifetimeDependency{ContractEntityRef::result(),
                               ContractEntityRef::parameter(
                                   ContractParameterIndex{0})}},
           {}, {}, strictObservable(), CallableCompletion::NormalOnly,
           std::nullopt}},
      {ExternalCallableId{42}, "view_pos",
       CanonicalCallableContract{
           positionArgs, nominal(positionType), {readParameter(0)},
           ResultContract{ResultOwnership::Borrowed,
                          ResultRelation::viewOf(ContractParameterIndex{0})},
           {LifetimeDependency{ContractEntityRef::result(),
                               ContractEntityRef::parameter(
                                   ContractParameterIndex{0})}},
           {}, {}, strictObservable(), CallableCompletion::NormalOnly,
           std::nullopt}}};
  const auto baseAuthorities = makeAuthorities();
  const SourceSemanticAuthorities authorities{
      baseAuthorities.callables, baseAuthorities.discardability,
      baseAuthorities.iteration, canonicalExternals};
  result.formation =
      formSourceCallableContracts(parsed, lexical, authorities, declared,
                                  &constructions, *result.typeContext);
  const SourceSemanticAuthorities effective{
      authorities.callables, authorities.discardability, authorities.iteration,
      authorities.canonicalCallables, result.formation.completeContractsSpan()};
  result.program = analyzeDualJSourceResults(
      parsed, std::move(lexical), effective, &constructions,
      *result.typeContext);
  return result;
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
diagnosticCount(const SourceProgramResultAnalysis &results,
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

[[nodiscard]] const SourceCallableContractFormationRecord *
formationRecord(const SourceCallableContractFormationResult &formation,
                std::string_view name) {
  for (const auto &record : formation.records)
    if (record.name == name)
      return &record;
  return nullptr;
}

[[nodiscard]] std::optional<CallableSymbolId>
functionSymbol(const SourceLexicalResolutionResult &lexical,
               std::string_view name) {
  for (const auto &declaration : lexical.declarations)
    if (declaration.kind == SourceLexicalDeclarationKind::FunctionSymbol &&
        declaration.name == name && declaration.symbol.has_value())
      return declaration.symbol;
  return std::nullopt;
}

[[nodiscard]] const SourceControlFlowFunctionResult *
flowFor(const SourceProgramResultAnalysis &results, SourceSpan span) {
  for (const auto &fn : results.controlFlow.functions)
    if (fn.span == span)
      return &fn;
  return nullptr;
}

[[nodiscard]] std::optional<SemanticType>
nominalType(const SourceProgramContractAnalysis &analysis,
            std::string_view name) {
  const auto *descriptor = analysis.typeContext->findNominalType(name);
  if (descriptor == nullptr)
    return std::nullopt;
  return SemanticType::nominal(descriptor->instance);
}

// ---------------------------------------------------------------------
// S4-TYPE-NOMINAL-01: parameter/result/variable nominal spellings resolve
// through the ONE shared type context; unknown / invalid nominals fail
// closed with a single diagnostic ownership path.
// ---------------------------------------------------------------------
bool typeNominalResolution() {
  bool ok = true;
  {
    const auto analysis = runProgram(
        "function norm_like(Position p) -> Float64\n"
        "  p.x\n"
        "end\n"
        "function typed_local() -> Float64\n"
        "  Position p\n"
        "  p = Position(x = 1.0, y = 2.0)\n"
        "  p.x\n"
        "end\n");
    const auto *normRecord = formationRecord(analysis.formation, "norm_like");
    if (!expect(normRecord != nullptr &&
                normRecord->state == SourceContractFormationState::Complete))
      return false;
    const auto position = nominalType(analysis, "Position");
    ok &= expect(position.has_value());
    ok &= expect(normRecord->contract.has_value());
    if (normRecord->contract.has_value()) {
      ok &= expect(normRecord->contract->parameterTypes().size() == 1);
      ok &= expect(normRecord->contract->parameterTypes()[0] ==
                   FunctionResultValueType::mvm(*position));
      ok &= expect(normRecord->contract->resultType() == f64());
      const auto view = normRecord->contract->publicView();
      ok &= expect(view.parameters[0].boundaryOwnership ==
                   BoundaryOwnership::CallerRetains);
      ok &= expect(*view.parameters[0].retainedAccess ==
                   AccessPermission::Read);
    }
    const auto *fn = function(analysis.program, "norm_like");
    ok &= expect(fn != nullptr && fn->diagnostics.empty());
    const auto *typed = function(analysis.program, "typed_local");
    ok &= expect(typed != nullptr && typed->diagnostics.empty());
    const auto *p = binding(analysis.program, "typed_local", "p");
    ok &= expect(p != nullptr && p->init == InitState::Initialized);
  }
  {
    // Unknown spelling: exactly the signature diagnostic (no duplicated
    // nominal diagnostics from formation/flow/evaluator streams).
    const auto analysis = runProgram(
        "function bad(Nope p) -> Float64\n"
        "  1.0\n"
        "end\n");
    ok &= expect(diagnosticCount(analysis.program,
                                 SourceDiagnosticKind::UnresolvedSourceType) >=
                 1);
    const auto *badRecord = formationRecord(analysis.formation, "bad");
    ok &= expect(badRecord != nullptr &&
                 badRecord->state == SourceContractFormationState::Incomplete);
  }
  {
    // A nominal whose formation failed (recursive by-value cycle) never
    // becomes a callable-boundary type: resolver rejects the invalid
    // descriptor and the signature fails closed.
    const auto analysis = runProgram(
        "struct Loopy\n"
        "  Loopy next\n"
        "end\n"
        "function bad2(Loopy p) -> Float64\n"
        "  1.0\n"
        "end\n");
    ok &= expect(diagnosticCount(analysis.program,
                                 SourceDiagnosticKind::UnresolvedSourceType) >=
                 1);
    const auto *bad2Record = formationRecord(analysis.formation, "bad2");
    ok &= expect(bad2Record != nullptr &&
                 bad2Record->state == SourceContractFormationState::Incomplete);
  }
  return ok;
}

// ---------------------------------------------------------------------
// S4-TYPE-IDENTITY-01: two nominals with the same field shape are
// different types; the callable boundary rejects the mismatch by exact
// domain-scoped identity.
// ---------------------------------------------------------------------
bool typeIdentityRejects() {
  bool ok = true;
  const auto analysis = runProgram(
      "struct A\n"
      "  Float64 x\n"
      "end\n"
      "struct B\n"
      "  Float64 x\n"
      "end\n"
      "function wants_a(A a) -> Float64\n"
      "  a.x\n"
      "end\n"
      "function bad() -> Float64\n"
      "  b = B(x = 1.0)\n"
      "  wants_a(b)\n"
      "end\n");
  // The mismatch rejects at the canonical callable RESOLUTION authority
  // (exact nominal identity equality), surfacing as expression-effect
  // unavailability; the formation record fails closed (never Complete,
  // never a widened nominal identity).
  ok &= expect(diagnosticCount(analysis.program,
                               SourceDiagnosticKind::ExpressionEffectUnavailable) >=
               1);
  const auto *badRecord = formationRecord(analysis.formation, "bad");
  ok &= expect(badRecord != nullptr &&
               badRecord->state != SourceContractFormationState::Complete);
  // The well-formed A lane still works and stays complete.
  const auto *wantsRecord = formationRecord(analysis.formation, "wants_a");
  ok &= expect(wantsRecord != nullptr &&
               wantsRecord->state == SourceContractFormationState::Complete);
  return ok;
}

// ---------------------------------------------------------------------
// S4-PARAM-RETAINED-01 + S4-PARAM-COPY-01: caller-retained nominal
// parameter; caller stays current, caller graph unchanged, no cleanup
// transfer, no MoveOut, no concrete callee V at the call site.
// ---------------------------------------------------------------------
bool retainedNominalParameter() {
  bool ok = true;
  const auto analysis = runProgram(
      "function inspect(Position p) -> Float64\n"
      "  p.x\n"
      "end\n"
      "function build() -> Float64\n"
      "  a = Position(x = 1.0, y = 2.0)\n"
      "  x = inspect(a)\n"
      "  x\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *a = binding(analysis.program, "build", "a");
  const auto *x = binding(analysis.program, "build", "x");
  if (!expect(a != nullptr) || !expect(x != nullptr))
    return false;
  // COPY-01: caller a remains current/Initialized and keeps its cleanup
  // authority (none for a cleanup-free Copy aggregate — zero obligations).
  ok &= expect(a->init == InitState::Initialized);
  ok &= expect(!a->lastMovedValue.has_value());
  ok &= expect(x->init == InitState::Initialized);
  // Caller graph unchanged by the call: the frozen Copy assignment law
  // already produced a's construction temp graph + the assignment Copy
  // destination graph (two records); the retained call mints NOTHING (the
  // callee witness lives only in the callee's analysis).
  const auto position = nominalType(analysis, "Position");
  ok &= expect(position.has_value());
  ok &= expect(graphRecordCount(analysis.program, "build", *position) == 2);
  ok &= expect(graphRecordFor(analysis.program, "build", *a->value) != nullptr);
  // Zero external obligations for the retained lane.
  ok &= expect(obligationCount(analysis.program, "build", *a->value) == 0);
  ok &= expect(obligationCount(analysis.program, "build", *x->value) == 0);
  // The callee's analysis world carries exactly its own witness graph.
  const auto *callee = function(analysis.program, "inspect");
  if (!expect(callee != nullptr && callee->diagnostics.empty()))
    return false;
  ok &= expect(graphRecordCount(analysis.program, "inspect", *position) == 1);
  return ok;
}

// ---------------------------------------------------------------------
// S4-PARAM-WITNESS-01: the callee's nominal parameter witness is a
// complete recursive aggregate graph with parameterRoot provenance only
// (never LocalRoot, never result provenance) and — for a retained
// parameter — NEVER gains external cleanup authority, even for a
// cleanup-requiring Move nominal.
// ---------------------------------------------------------------------
bool parameterWitnessLaw() {
  bool ok = true;
  {
    const auto analysis = runProgram(
        "function inspect(Position p) -> Float64\n"
        "  p.x\n"
        "end\n");
    const auto position = nominalType(analysis, "Position");
    const auto *callee = function(analysis.program, "inspect");
    if (!expect(callee != nullptr && position.has_value()))
      return false;
    ok &= expect(graphRecordCount(analysis.program, "inspect", *position) == 1);
    const auto *p = binding(analysis.program, "inspect", "p");
    if (!expect(p != nullptr && p->value.has_value()))
      return false;
    const auto *record =
        graphRecordFor(analysis.program, "inspect", *p->value);
    if (!expect(record != nullptr))
      return false;
    // Complete recursive topology: two distinct Float64 children.
    ok &= expect(record->children.size() == 2);
    ok &= expect(record->children[0].value != record->children[1].value);
    for (const auto &child : record->children)
      ok &= expect(child.type == SemanticType::builtin(BuiltinTypeKind::Float64));
    // Provenance: exactly one ParameterRoot for the witness parent; never
    // LocalRoot for any witness identity.
    std::size_t parameterRoots = 0;
    std::size_t localRootsOnWitness = 0;
    for (const auto &entry : callee->provenance) {
      if (entry.kind == ValueLifetimeProvenanceKind::ParameterRoot) {
        ++parameterRoots;
        ok &= expect(entry.value == *p->value);
        ok &= expect(entry.parameter.has_value() && entry.parameter->value() == 0);
      }
      if (entry.kind == ValueLifetimeProvenanceKind::LocalRoot &&
          entry.value == *p->value)
        ++localRootsOnWitness;
    }
    ok &= expect(parameterRoots == 1);
    ok &= expect(localRootsOnWitness == 0);
    // Retained witness: zero external cleanup authority.
    ok &= expect(obligationCount(analysis.program, "inspect", *p->value) == 0);
  }
  {
    // A cleanup-requiring Move nominal retained parameter: internal
    // parent-anchored child metadata may exist for graph well-formedness,
    // but NO external obligation is fabricated over a caller-retained
    // value.
    const auto analysis = runProgram(
        "function peek(State s) -> Float64\n"
        "  read_v(s.psi)\n"
        "end\n");
    const auto state = nominalType(analysis, "State");
    const auto *callee = function(analysis.program, "peek");
    if (!expect(callee != nullptr && callee->diagnostics.empty() &&
                state.has_value()))
      return false;
    ok &= expect(graphRecordCount(analysis.program, "peek", *state) == 1);
    const auto *s = binding(analysis.program, "peek", "s");
    if (!expect(s != nullptr && s->value.has_value()))
      return false;
    const auto *record = graphRecordFor(analysis.program, "peek", *s->value);
    if (!expect(record != nullptr))
      return false;
    ok &= expect(record->children.size() == 1);
    ok &= expect(obligationCount(analysis.program, "peek", *s->value) == 0);
    ok &= expect(!s->ownsActiveCleanup);
  }
  return ok;
}

// ---------------------------------------------------------------------
// S4-PARAM-CONSUME-01 + S4-PARAM-NO-CALLER-ID-01 + S4-PARAM-CONSUME-
// CLEANUP-01: an EXPLICIT OwnershipTransferred contract consumes the
// nominal argument; q becomes moved-from; the external carrier transfers
// exactly once; historical aggregate records stay registry-live; the
// callee witness ids are never caller ids; cleanup follows
// requiresCleanup, not Move-ness.
// ---------------------------------------------------------------------
bool consumeNominalParameter() {
  bool ok = true;
  const auto position = [&](const SourceProgramTypeContext &context) {
    return SemanticType::nominal(context.findNominalType("Position")->instance);
  };
  const auto stateOf = [&](const SourceProgramTypeContext &context) {
    return SemanticType::nominal(context.findNominalType("State")->instance);
  };

  // Manual pipeline to carry the declared Consume contracts with this
  // analysis' nominal identities.
  SourceProgramContractAnalysis analysis;
  {
    auto context = std::make_shared<SourceProgramTypeContext>();
    analysis.typeContext = context;
    auto parsed = parseDualJSource(
        std::string(kHeader) +
        "\nfunction consume(State s) -> Float64\n"
        "  1.0\n"
        "end\n"
        "function consume_pos(Position p) -> Float64\n"
        "  p.x\n"
        "end\n"
        "function build() -> Float64\n"
        "  q = State(psi = make_vector())\n"
        "  r = consume(consuming q)\n"
        "  r\n"
        "end\n"
        "function build_pos() -> Float64\n"
        "  a = Position(x = 1.0, y = 2.0)\n"
        "  s = consume_pos(consuming a)\n"
        "  s\n"
        "end\n");
    context->formNominalTypes(parsed);
    auto lexical = resolveSourceSyntaxLexically(parsed);
    const auto constructions =
        resolveSourceNominalConstructions(parsed, lexical, *context);
    std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
        declared;
    const auto consumeSymbol = functionSymbol(lexical, "consume");
    const auto consumePosSymbol = functionSymbol(lexical, "consume_pos");
    if (!expect(consumeSymbol.has_value() && consumePosSymbol.has_value()))
      return false;
    declared.emplace_back(
        *consumeSymbol,
        CanonicalCallableContract{
            {FunctionResultValueType::mvm(stateOf(*context))}, f64(),
            {consumeParameter(0)},
            ResultContract{ResultOwnership::Owned,
                           ResultRelation::semanticallyIndependent()},
            {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
            FunctionResultTransferMode::Copy});
    declared.emplace_back(
        *consumePosSymbol,
        CanonicalCallableContract{
            {FunctionResultValueType::mvm(position(*context))}, f64(),
            {consumeParameter(0)},
            ResultContract{ResultOwnership::Owned,
                           ResultRelation::semanticallyIndependent()},
            {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
            FunctionResultTransferMode::Copy});
    const auto baseAuthorities = makeAuthorities();
    const SourceSemanticAuthorities authorities{
        baseAuthorities.callables, baseAuthorities.discardability,
        baseAuthorities.iteration};
    analysis.formation = formSourceCallableContracts(
        parsed, lexical, authorities, declared, &constructions,
        *analysis.typeContext);
    const SourceSemanticAuthorities effective{
        authorities.callables, authorities.discardability,
        authorities.iteration, {},
        analysis.formation.completeContractsSpan()};
    analysis.program = analyzeDualJSourceResults(
        parsed, std::move(lexical), effective, &constructions,
        *analysis.typeContext);
  }

  const auto state = stateOf(*analysis.typeContext);
  // CONSUME-01: q consumed per the frozen Step-236 law.
  const auto *fn = function(analysis.program, "build");
  if (!expect(fn != nullptr && fn->diagnostics.empty()))
    return false;
  const auto *q = binding(analysis.program, "build", "q");
  const auto *r = binding(analysis.program, "build", "r");
  if (!expect(q != nullptr) || !expect(r != nullptr))
    return false;
  ok &= expect(q->init == InitState::Uninitialized);
  ok &= expect(q->lastMovedValue.has_value());
  ok &= expect(q->uninitializedCause == UninitializedCause::MovedFrom);
  ok &= expect(!q->ownsActiveCleanup);
  ok &= expect(r->init == InitState::Initialized);
  // CLEANUP-01: exactly one external obligation existed; it is now
  // INACTIVE (responsibility left the caller carrier exactly once).
  ok &= expect(obligationCount(analysis.program, "build",
                               *q->lastMovedValue) == 1);
  const auto *qObligation =
      obligationFor(analysis.program, "build", *q->lastMovedValue);
  ok &= expect(qObligation != nullptr && !qObligation->active);
  // Historical aggregate records are not destroyed by moved-from state.
  ok &= expect(graphRecordCount(analysis.program, "build", state) == 1);
  ok &= expect(graphRecordFor(analysis.program, "build",
                              *q->lastMovedValue) != nullptr);
  // NO-CALLER-ID-01: the callee witness parent is a FRESH analysis-world
  // identity, never the caller's q value.
  const auto *consumeFn = function(analysis.program, "consume");
  if (!expect(consumeFn != nullptr))
    return false;
  const auto *witness = binding(analysis.program, "consume", "s");
  if (!expect(witness != nullptr && witness->value.has_value()))
    return false;
  ok &= expect(*witness->value != *q->lastMovedValue);
  ok &= expect(graphRecordCount(analysis.program, "consume", state) == 1);
  // CLEANUP-01 (callee side): the Consume witness carries exactly one
  // body-owned external obligation under the parameter carrier.
  ok &= expect(obligationCount(analysis.program, "consume",
                               *witness->value) == 1);
  const auto *witnessObligation =
      obligationFor(analysis.program, "consume", *witness->value);
  ok &= expect(witnessObligation != nullptr && witnessObligation->active);
  ok &= expect(std::holds_alternative<BindingId>(witnessObligation->carrier));
  ok &= expect(std::get<BindingId>(witnessObligation->carrier) ==
               witness->binding);
  ok &= expect(witness->ownsActiveCleanup);
  // Witness provenance: parameterRoot only.
  bool parameterRootFound = false;
  for (const auto &entry : consumeFn->provenance)
    if (entry.kind == ValueLifetimeProvenanceKind::ParameterRoot &&
        entry.value == *witness->value)
      parameterRootFound = true;
  ok &= expect(parameterRootFound);

  // CLEANUP-01: Consume of a cleanup-FREE nominal (Position) fabricates
  // no external obligation — cleanup follows requiresCleanup, never
  // "Move type => cleanup".
  const auto *posFn = function(analysis.program, "consume_pos");
  if (!expect(posFn != nullptr && posFn->diagnostics.empty()))
    return false;
  const auto *pWitness = binding(analysis.program, "consume_pos", "p");
  if (!expect(pWitness != nullptr && pWitness->value.has_value()))
    return false;
  ok &= expect(obligationCount(analysis.program, "consume_pos",
                               *pWitness->value) == 0);
  ok &= expect(!pWitness->ownsActiveCleanup);
  const auto *buildPos = function(analysis.program, "build_pos");
  ok &= expect(buildPos != nullptr && buildPos->diagnostics.empty());
  const auto *a = binding(analysis.program, "build_pos", "a");
  ok &= expect(a != nullptr && a->init == InitState::Uninitialized);
  ok &= expect(a != nullptr && a->lastMovedValue.has_value());
  return ok;
}

// ---------------------------------------------------------------------
// S4-PARAM-CONSUME-SPELLING-01: a source-only Move-semantic nominal
// parameter stays the frozen declaration default (Borrow/CallerRetains).
// A body that tries to move it out fails closed — never a silent Consume
// upgrade.
// ---------------------------------------------------------------------
bool noConsumeInference() {
  bool ok = true;
  {
    const auto analysis = runProgram(
        "function f(State s) -> Float64\n"
        "  read_v(s.psi)\n"
        "end\n");
    const auto *record = formationRecord(analysis.formation, "f");
    if (!expect(record != nullptr &&
                record->state == SourceContractFormationState::Complete))
      return false;
    ok &= expect(record->contract.has_value());
    if (record->contract.has_value()) {
      const auto view = record->contract->publicView();
      ok &= expect(view.parameters[0].boundaryOwnership ==
                   BoundaryOwnership::CallerRetains);
      ok &= expect(*view.parameters[0].retainedAccess ==
                   AccessPermission::Read);
    }
  }
  {
    // Body moves the caller-retained Move nominal: fails closed, and the
    // record never becomes an OwnershipTransferred contract.
    const auto analysis = runProgram(
        "function bad(State s) -> Float64\n"
        "  State q\n"
        "  q = s\n"
        "  read_v(q.psi)\n"
        "end\n");
    const auto *record = formationRecord(analysis.formation, "bad");
    ok &= expect(record != nullptr &&
                 record->state != SourceContractFormationState::Complete);
    if (record != nullptr && record->contract.has_value()) {
      const auto view = record->contract->publicView();
      ok &= expect(view.parameters[0].boundaryOwnership ==
                   BoundaryOwnership::CallerRetains);
    }
    ok &= expect(diagnosticCount(analysis.program,
                                 SourceDiagnosticKind::
                                     AssignmentTransferUnavailable) >= 1);
  }
  return ok;
}

// ---------------------------------------------------------------------
// S4-ARG-FIELD-COPY-01: a Copy-terminal nominal field read composes
// through the ordinary TypedValue argument path — no field-specific
// invocation logic; caller graph unchanged.
// ---------------------------------------------------------------------
bool fieldCopyArgument() {
  bool ok = true;
  const auto analysis = runProgram(
      "function read_inner(Inner i) -> Float64\n"
      "  i.x\n"
      "end\n"
      "function build() -> Float64\n"
      "  o = Outer(inner = Inner(x = 1.0), x = 2.0)\n"
      "  y = read_inner(o.inner)\n"
      "  y\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (!expect(fn != nullptr && fn->diagnostics.empty()))
    return false;
  const auto *o = binding(analysis.program, "build", "o");
  const auto *y = binding(analysis.program, "build", "y");
  if (!expect(o != nullptr) || !expect(y != nullptr))
    return false;
  ok &= expect(o->init == InitState::Initialized);
  ok &= expect(y->init == InitState::Initialized);
  const auto outer = nominalType(analysis, "Outer");
  const auto inner = nominalType(analysis, "Inner");
  ok &= expect(outer.has_value() && inner.has_value());
  // Caller world, per the frozen S1 nested-construction + Copy laws:
  // two Outer records (construction temp + assignment Copy destination)
  // and four Inner records (nested construction publication + field
  // Copy child + assignment Copy child + the fresh Copy extraction that
  // became the argument). The retained call itself mints nothing.
  ok &= expect(graphRecordCount(analysis.program, "build", *outer) == 2);
  ok &= expect(graphRecordCount(analysis.program, "build", *inner) == 4);
  return ok;
}

// ---------------------------------------------------------------------
// S4-ARG-FIELD-MOVE-REJECT-01: a Borrowed Move-terminal field read
// (S2: SameValue, no MoveOut) cannot satisfy an OwnershipTransferred
// boundary. Zero activation, zero mutation.
// ---------------------------------------------------------------------
bool fieldMoveArgumentRejects() {
  bool ok = true;
  SourceProgramContractAnalysis analysis;
  {
    auto context = std::make_shared<SourceProgramTypeContext>();
    analysis.typeContext = context;
    auto parsed = parseDualJSource(
        std::string(kHeader) +
        "\nfunction make_state() -> State\n"
        "  State(psi = make_vector())\n"
        "end\n"
        "function consume_state(State s) -> Float64\n"
        "  1.0\n"
        "end\n"
        "function build() -> Float64\n"
        "  h = HasState(s = make_state())\n"
        "  r = consume_state(h.s)\n"
        "  r\n"
        "end\n");
    context->formNominalTypes(parsed);
    auto lexical = resolveSourceSyntaxLexically(parsed);
    const auto constructions =
        resolveSourceNominalConstructions(parsed, lexical, *context);
    const auto state = SemanticType::nominal(
        context->findNominalType("State")->instance);
    std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
        declared;
    const auto symbol = functionSymbol(lexical, "consume_state");
    if (!expect(symbol.has_value()))
      return false;
    declared.emplace_back(
        *symbol, CanonicalCallableContract{
                     {FunctionResultValueType::mvm(state)}, f64(),
                     {consumeParameter(0)},
                     ResultContract{ResultOwnership::Owned,
                                    ResultRelation::semanticallyIndependent()},
                     {}, {}, {}, strictObservable(),
                     CallableCompletion::NormalOnly,
                     FunctionResultTransferMode::Copy});
    const auto baseAuthorities = makeAuthorities();
    const SourceSemanticAuthorities authorities{
        baseAuthorities.callables, baseAuthorities.discardability,
        baseAuthorities.iteration};
    analysis.formation = formSourceCallableContracts(
        parsed, lexical, authorities, declared, &constructions,
        *analysis.typeContext);
    const SourceSemanticAuthorities effective{
        authorities.callables, authorities.discardability,
        authorities.iteration, {},
        analysis.formation.completeContractsSpan()};
    analysis.program = analyzeDualJSourceResults(
        parsed, std::move(lexical), effective, &constructions,
        *analysis.typeContext);
  }
  // The borrowed child cannot satisfy the Consume boundary.
  ok &= expect(diagnosticCount(analysis.program,
                               SourceDiagnosticKind::
                                   OwnershipTransferUnavailable) >= 1);
  const auto *fn = function(analysis.program, "build");
  if (!expect(fn != nullptr))
    return false;
  // Zero mutation: h stays current and keeps its cleanup authority; the
  // caller world keeps its complete HasState + State graphs.
  const auto *h = binding(analysis.program, "build", "h");
  ok &= expect(h != nullptr && h->init == InitState::Initialized);
  ok &= expect(h != nullptr && h->ownsActiveCleanup);
  const auto hasState = nominalType(analysis, "HasState");
  const auto state = nominalType(analysis, "State");
  ok &= expect(hasState.has_value() && state.has_value());
  ok &= expect(graphRecordCount(analysis.program, "build", *hasState) == 1);
  ok &= expect(graphRecordCount(analysis.program, "build", *state) == 1);
  return ok;
}

// ---------------------------------------------------------------------
// S4-ARG-TYPE-MISMATCH-01: builtin/nominal mismatch rejects at the
// canonical callable authority.
// ---------------------------------------------------------------------
bool argumentTypeMismatch() {
  bool ok = true;
  const auto analysis = runProgram(
      "function wants(Position p) -> Float64\n"
      "  p.x\n"
      "end\n"
      "function bad() -> Float64\n"
      "  v = make_vector()\n"
      "  wants(v)\n"
      "end\n");
  // Builtin-vs-nominal mismatch rejects at the canonical callable
  // resolution authority (exact type identity equality); the formation
  // record fails closed.
  ok &= expect(diagnosticCount(analysis.program,
                               SourceDiagnosticKind::ExpressionEffectUnavailable) >=
               1);
  const auto *badRecord = formationRecord(analysis.formation, "bad");
  ok &= expect(badRecord != nullptr &&
               badRecord->state != SourceContractFormationState::Complete);
  return ok;
}

// ---------------------------------------------------------------------
// S4-ARG-MOVED-01: moved-from and uninitialized nominal arguments reject
// through the frozen generic authorities.
// ---------------------------------------------------------------------
bool movedArgumentRejects() {
  bool ok = true;
  SourceProgramContractAnalysis analysis;
  {
    auto context = std::make_shared<SourceProgramTypeContext>();
    analysis.typeContext = context;
    auto parsed = parseDualJSource(
        std::string(kHeader) +
        "\nfunction consume(State s) -> Float64\n"
        "  1.0\n"
        "end\n"
        "function twice() -> Float64\n"
        "  q = State(psi = make_vector())\n"
        "  consume(consuming q)\n"
        "  consume(consuming q)\n"
        "end\n"
        "function uninit() -> Float64\n"
        "  State q\n"
        "  consume(q)\n"
        "end\n");
    context->formNominalTypes(parsed);
    auto lexical = resolveSourceSyntaxLexically(parsed);
    const auto constructions =
        resolveSourceNominalConstructions(parsed, lexical, *context);
    const auto state = SemanticType::nominal(
        context->findNominalType("State")->instance);
    std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
        declared;
    const auto symbol = functionSymbol(lexical, "consume");
    if (!expect(symbol.has_value()))
      return false;
    declared.emplace_back(
        *symbol, CanonicalCallableContract{
                     {FunctionResultValueType::mvm(state)}, f64(),
                     {consumeParameter(0)},
                     ResultContract{ResultOwnership::Owned,
                                    ResultRelation::semanticallyIndependent()},
                     {}, {}, {}, strictObservable(),
                     CallableCompletion::NormalOnly,
                     FunctionResultTransferMode::Copy});
    const auto baseAuthorities = makeAuthorities();
    const SourceSemanticAuthorities authorities{
        baseAuthorities.callables, baseAuthorities.discardability,
        baseAuthorities.iteration};
    analysis.formation = formSourceCallableContracts(
        parsed, lexical, authorities, declared, &constructions,
        *analysis.typeContext);
    const SourceSemanticAuthorities effective{
        authorities.callables, authorities.discardability,
        authorities.iteration, {},
        analysis.formation.completeContractsSpan()};
    analysis.program = analyzeDualJSourceResults(
        parsed, std::move(lexical), effective, &constructions,
        *analysis.typeContext);
  }
  ok &= expect(diagnosticCount(analysis.program,
                               SourceDiagnosticKind::UseAfterMove) >= 1);
  ok &= expect(diagnosticCount(analysis.program,
                               SourceDiagnosticKind::
                                   UseOfUninitializedBinding) >= 1);
  const auto *fn = function(analysis.program, "twice");
  if (expect(fn != nullptr)) {
    const auto *q = binding(analysis.program, "twice", "q");
    ok &= expect(q != nullptr && q->init == InitState::Uninitialized);
  }
  return ok;
}

// ---------------------------------------------------------------------
// S4-ARG-MALFORMED-GRAPH-01: the nominal graph firewall lives at the
// value/world birth authorities — the generic graph-birth primitive
// fails all-or-none on hostile state, and no partially born graph can
// reach the Step-236 argument lane.
// ---------------------------------------------------------------------
bool malformedGraphFirewall() {
  bool ok = true;
  auto context = std::make_unique<SourceProgramTypeContext>();
  context->formNominalTypes(parseDualJSource(std::string(kHeader)));
  const auto position =
      SemanticType::nominal(context->findNominalType("Position")->instance);
  std::vector<ValueRecord> values;
  std::vector<AggregateValueRecord> graph;
  std::vector<AggregateChildCleanupObligation> childObligations;
  // Colliding mint: every mint returns the same id — the kernel must
  // reject and publish nothing.
  const auto colliding = instantiateAggregateResultValue(
      *context, values, graph, childObligations, position,
      []() { return ValueInstanceId{7}; });
  ok &= expect(!colliding.has_value());
  // Successful birth is complete and coherent: one parent record with a
  // full recursive child set, no naked parent, no fake external cleanup.
  std::uint64_t next = 100;
  const auto delta = instantiateAggregateResultValue(
      *context, values, graph, childObligations, position,
      [&]() { return ValueInstanceId{next++}; });
  if (!expect(delta.has_value()))
    return ok;
  ok &= expect(delta->createdRecords.size() == 1);
  ok &= expect(delta->createdRecords[0].value == delta->resultValue);
  ok &= expect(delta->createdRecords[0].children.size() == 2);
  ok &= expect(delta->createdChildObligations.empty()); // cleanup-free
  // The delta carries NO external obligation and NO provenance — the
  // birth primitive owns no existence/ownership semantics.
  return ok;
}

// ---------------------------------------------------------------------
// S4-ARG-ORDER-01: argument expressions still evaluate left-to-right and
// their effects commit during evaluation (distinction A) — the outer
// boundary does not roll earlier expression effects back.
// S4-CALL-ATOMIC-01: the Step-236 boundary validates the whole canonical
// call application BEFORE committing parameter consumption (distinction
// B) — an invalid later argument leaves earlier Consume effects
// uncommitted.
// ---------------------------------------------------------------------
bool argumentOrderAndAtomicity() {
  bool ok = true;
  {
    // ORDER-01: eat(q) inside argument 2 commits its consumption during
    // ARGUMENT EVALUATION (before the outer call applies).
    const auto analysis = runProgram(
        "function pair(Float64 a, Float64 b) -> Float64\n"
        "  b\n"
        "end\n"
        "function build() -> Float64\n"
        "  q = make_vector()\n"
        "  r = pair(1.0, eat(consuming q))\n"
        "  r\n"
        "end\n");
    const auto *fn = function(analysis.program, "build");
    if (!expect(fn != nullptr && fn->diagnostics.empty()))
      return false;
    const auto *q = binding(analysis.program, "build", "q");
    const auto *r = binding(analysis.program, "build", "r");
    ok &= expect(q != nullptr && q->init == InitState::Uninitialized);
    ok &= expect(q != nullptr && q->lastMovedValue.has_value());
    ok &= expect(r != nullptr && r->init == InitState::Initialized);
  }
  {
    // ATOMIC-01 (alias conflict): both(s1, s2) is Consume+Consume; the
    // SAME q fills both slots. Step-236 rejects the transfer set BEFORE
    // Phase B — q is NOT consumed.
    SourceProgramContractAnalysis analysis;
    {
      auto context = std::make_shared<SourceProgramTypeContext>();
      analysis.typeContext = context;
      auto parsed = parseDualJSource(
          std::string(kHeader) +
          "\nfunction both(State s1, State s2) -> Float64\n"
          "  1.0\n"
          "end\n"
          "function build() -> Float64\n"
          "  q = State(psi = make_vector())\n"
          "  r = both(consuming q, consuming q)\n"
          "  r\n"
          "end\n");
      context->formNominalTypes(parsed);
      auto lexical = resolveSourceSyntaxLexically(parsed);
      const auto constructions =
          resolveSourceNominalConstructions(parsed, lexical, *context);
      const auto state = SemanticType::nominal(
          context->findNominalType("State")->instance);
      std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
          declared;
      const auto symbol = functionSymbol(lexical, "both");
      if (!expect(symbol.has_value()))
        return false;
      declared.emplace_back(
          *symbol,
          CanonicalCallableContract{
              {FunctionResultValueType::mvm(state),
               FunctionResultValueType::mvm(state)},
              f64(), {consumeParameter(0), consumeParameter(1)},
              ResultContract{ResultOwnership::Owned,
                             ResultRelation::semanticallyIndependent()},
              {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
              FunctionResultTransferMode::Copy});
      const auto baseAuthorities = makeAuthorities();
      const SourceSemanticAuthorities authorities{
          baseAuthorities.callables, baseAuthorities.discardability,
          baseAuthorities.iteration};
      analysis.formation = formSourceCallableContracts(
          parsed, lexical, authorities, declared, &constructions,
          *analysis.typeContext);
      const SourceSemanticAuthorities effective{
          authorities.callables, authorities.discardability,
          authorities.iteration, {},
          analysis.formation.completeContractsSpan()};
      analysis.program = analyzeDualJSourceResults(
          parsed, std::move(lexical), effective, &constructions,
          *analysis.typeContext);
    }
    ok &= expect(diagnosticCount(analysis.program,
                                 SourceDiagnosticKind::AliasConsumeConflict) >=
                 1);
    const auto *fn = function(analysis.program, "build");
    if (expect(fn != nullptr)) {
      const auto *q = binding(analysis.program, "build", "q");
      // NOT consumed: q keeps its identity, its cleanup authority and
      // its graph.
      ok &= expect(q != nullptr && q->init == InitState::Initialized);
      ok &= expect(q != nullptr && !q->lastMovedValue.has_value());
      ok &= expect(q != nullptr && q->ownsActiveCleanup);
    }
  }
  {
    // ATOMIC-01 (type mismatch): argument 2 is the wrong type; argument 1
    // is Consume — Step-236 rejects before ANY consumption commits.
    SourceProgramContractAnalysis analysis;
    {
      auto context = std::make_shared<SourceProgramTypeContext>();
      analysis.typeContext = context;
      auto parsed = parseDualJSource(
          std::string(kHeader) +
          "\nfunction both(State s1, State s2) -> Float64\n"
          "  1.0\n"
          "end\n"
          "function build() -> Float64\n"
          "  q = State(psi = make_vector())\n"
          "  r = both(consuming q, make_vector())\n"
          "  r\n"
          "end\n");
      context->formNominalTypes(parsed);
      auto lexical = resolveSourceSyntaxLexically(parsed);
      const auto constructions =
          resolveSourceNominalConstructions(parsed, lexical, *context);
      const auto state = SemanticType::nominal(
          context->findNominalType("State")->instance);
      std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
          declared;
      const auto symbol = functionSymbol(lexical, "both");
      if (!expect(symbol.has_value()))
        return false;
      declared.emplace_back(
          *symbol,
          CanonicalCallableContract{
              {FunctionResultValueType::mvm(state),
               FunctionResultValueType::mvm(state)},
              f64(), {consumeParameter(0), consumeParameter(1)},
              ResultContract{ResultOwnership::Owned,
                             ResultRelation::semanticallyIndependent()},
              {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
              FunctionResultTransferMode::Copy});
      const auto baseAuthorities = makeAuthorities();
      const SourceSemanticAuthorities authorities{
          baseAuthorities.callables, baseAuthorities.discardability,
          baseAuthorities.iteration};
      analysis.formation = formSourceCallableContracts(
          parsed, lexical, authorities, declared, &constructions,
          *analysis.typeContext);
      const SourceSemanticAuthorities effective{
          authorities.callables, authorities.discardability,
          authorities.iteration, {},
          analysis.formation.completeContractsSpan()};
      analysis.program = analyzeDualJSourceResults(
          parsed, std::move(lexical), effective, &constructions,
          *analysis.typeContext);
    }
    // The resolution-level type mismatch rejects the WHOLE application
    // before any consumption commits (argument 1 is a Consume parameter
    // yet q stays current with its cleanup authority).
    ok &= expect(diagnosticCount(analysis.program,
                                 SourceDiagnosticKind::ExpressionEffectUnavailable) >=
                 1);
    const auto *fn = function(analysis.program, "build");
    if (expect(fn != nullptr)) {
      const auto *q = binding(analysis.program, "build", "q");
      ok &= expect(q != nullptr && q->init == InitState::Initialized);
      ok &= expect(q != nullptr && q->ownsActiveCleanup);
    }
  }
  return ok;
}

// ---------------------------------------------------------------------
// S4-RETURN-ANNOTATION-01: two explicit -> Position declarations form the
// same result semantics.
// ---------------------------------------------------------------------
bool nominalReturnAnnotation() {
  bool ok = true;
  const auto analysis = runProgram(
      "function make_ann(Float64 x, Float64 y) -> Position\n"
      "  Position(x = x, y = y)\n"
      "end\n"
      "function make_peer(Float64 x, Float64 y) -> Position\n"
      "  Position(x = x, y = y)\n"
      "end\n"
      "function build() -> Float64\n"
      "  a = make_ann(1.0, 2.0)\n"
      "  a.x\n"
      "end\n");
  const auto position = nominalType(analysis, "Position");
  ok &= expect(position.has_value());
  const auto *ann = formationRecord(analysis.formation, "make_ann");
  const auto *peer = formationRecord(analysis.formation, "make_peer");
  if (!expect(ann != nullptr &&
              ann->state == SourceContractFormationState::Complete &&
              peer != nullptr &&
              peer->state == SourceContractFormationState::Complete))
    return false;
  ok &= expect(ann->contract.has_value() && peer->contract.has_value());
  if (ann->contract.has_value() && peer->contract.has_value()) {
    ok &= expect(ann->contract->resultType() ==
                 peer->contract->resultType());
    ok &= expect(ann->contract->resultType() ==
                 FunctionResultValueType::mvm(*position));
    ok &= expect(ann->contract->result() == peer->contract->result());
    ok &= expect(ann->contract->resultTransfer() ==
                 peer->contract->resultTransfer());
  }
  const auto *fn = function(analysis.program, "build");
  ok &= expect(fn != nullptr && fn->diagnostics.empty());
  return ok;
}

// ---------------------------------------------------------------------
// S4-RELATION-SAMEVALUE-01: a nominal SameValueInstanceAs(parameter)
// borrowed result maps to the caller's EXACT aggregate parent V — no
// instantiation, no new V — and the caller's exact graph is reused by
// the S1 adapter (exact identity available for the Copy lane).
// ---------------------------------------------------------------------
bool sameValueNominalRelation() {
  bool ok = true;
  // The borrowed SameValue result feeds the construction field RHS
  // directly (borrowed results are never assignment sources; the frozen
  // S1 generic RHS lane resolves their exact identity from the relation).
  const auto analysis = runDeclared(
      "function build() -> Float64\n"
      "  a = Position(x = 1.0, y = 2.0)\n"
      "  h = HasPos(p = same_pos(a))\n"
      "  h.p.x\n"
      "end\n",
      {}, nullptr);
  const auto *fn = function(analysis.program, "build");
  if (!expect(fn != nullptr && fn->diagnostics.empty()))
    return false;
  const auto *a = binding(analysis.program, "build", "a");
  const auto *h = binding(analysis.program, "build", "h");
  if (!expect(a != nullptr) || !expect(h != nullptr))
    return false;
  ok &= expect(a->init == InitState::Initialized);
  ok &= expect(h->init == InitState::Initialized);
  // Substitution: the same_pos call effect records the caller's exact
  // parent V as the actual root.
  bool samePosEffectFound = false;
  for (const auto &effect : fn->callEffects)
    for (const auto &parameter : effect.parameters)
      if (parameter.actualRoot.has_value() && *parameter.actualRoot == *a->value)
        samePosEffectFound = true;
  ok &= expect(samePosEffectFound);
  // No instantiation and no new V for the borrowed result itself: the
  // caller's Position graphs are exactly the frozen Copy-lane products —
  // a's construction temp + assignment Copy destination, plus the
  // construction field Copy of a and its assignment Copy destination
  // (HasPos is a Copy nominal) — four records, none minted by the
  // relation itself. HasPos: construction temp + Copy destination.
  const auto position = nominalType(analysis, "Position");
  const auto hasPos = nominalType(analysis, "HasPos");
  ok &= expect(position.has_value() && hasPos.has_value());
  ok &= expect(graphRecordCount(analysis.program, "build", *position) == 4);
  ok &= expect(graphRecordCount(analysis.program, "build", *hasPos) == 2);
  return ok;
}

// ---------------------------------------------------------------------
// S4-RELATION-VIEWOF-01: a nominal ViewOf(parameter) result's root is
// NEVER promoted to the exact result identity (S1-R1 firewall) — the
// construction field lane fails closed with zero activation and zero
// mutation.
// ---------------------------------------------------------------------
bool viewOfNominalRelation() {
  bool ok = true;
  const auto analysis = runDeclared(
      "function build() -> Float64\n"
      "  a = Position(x = 1.0, y = 2.0)\n"
      "  h = HasPos(p = view_pos(a))\n"
      "  h.p.x\n"
      "end\n",
      {}, nullptr);
  const auto *fn = function(analysis.program, "build");
  if (!expect(fn != nullptr))
    return false;
  // The ViewOf lane fails closed: no exact identity, no field activation,
  // no publication.
  ok &= expect(!fn->diagnostics.empty());
  const auto *h = binding(analysis.program, "build", "h");
  ok &= expect(h == nullptr || h->init != InitState::Initialized);
  // Zero mutation of the caller's value and graph: a keeps its identity
  // and the caller world still holds exactly a's two Position graphs
  // (construction temp + assignment Copy destination) — the view field
  // never activated, no HasPos record, no Vview, no Owned fabrication.
  const auto *a = binding(analysis.program, "build", "a");
  ok &= expect(a != nullptr && a->init == InitState::Initialized);
  const auto position = nominalType(analysis, "Position");
  const auto hasPos = nominalType(analysis, "HasPos");
  ok &= expect(position.has_value() && hasPos.has_value());
  ok &= expect(graphRecordCount(analysis.program, "build", *position) == 2);
  ok &= expect(graphRecordCount(analysis.program, "build", *hasPos) == 0);
  return ok;
}

// ---------------------------------------------------------------------
// S4-S3-COMPOSITION-01: nominal argument handling and the frozen S3
// SemanticallyIndependent result instantiation stay separate boundaries.
// ---------------------------------------------------------------------
bool s3Composition() {
  bool ok = true;
  const auto analysis = runProgram(
      "function make_from(Position p) -> Position\n"
      "  Position(x = p.x, y = p.y)\n"
      "end\n"
      "function build() -> Float64\n"
      "  a = Position(x = 1.0, y = 2.0)\n"
      "  b = make_from(a)\n"
      "  b.x\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (!expect(fn != nullptr && fn->diagnostics.empty()))
    return false;
  const auto *a = binding(analysis.program, "build", "a");
  const auto *b = binding(analysis.program, "build", "b");
  if (!expect(a != nullptr) || !expect(b != nullptr))
    return false;
  // Argument lane: a untouched.
  ok &= expect(a->init == InitState::Initialized);
  ok &= expect(!a->lastMovedValue.has_value());
  // S3 lane: the call result was instantiated fresh; the assignment Copy
  // destination is fresh again — four complete Position graphs in the
  // caller world (a's construction temp + Copy destination, the call
  // instantiation, the assignment Copy destination), zero aliasing.
  ok &= expect(b->init == InitState::Initialized);
  ok &= expect(a->value != b->value);
  const auto position = nominalType(analysis, "Position");
  ok &= expect(position.has_value());
  ok &= expect(graphRecordCount(analysis.program, "build", *position) == 4);
  return ok;
}

// ---------------------------------------------------------------------
// S4-FLOW-JOIN-01: a nominal parameter/binding flowing through a
// structured-control join does not fail solely because intrinsic builtin
// TypeSemantics lookup is unavailable — the shared program type context
// supplies the authoritative semantics.
// ---------------------------------------------------------------------
bool flowJoinWithNominal() {
  bool ok = true;
  const auto analysis = runProgram(
      "function param_join(Bool flag, Position p) -> Float64\n"
      "  if flag\n"
      "    x = p.x\n"
      "    x\n"
      "  else\n"
      "    0.0\n"
      "  end\n"
      "end\n");
  const auto *record = formationRecord(analysis.formation, "param_join");
  ok &= expect(record != nullptr &&
               record->state == SourceContractFormationState::Complete);
  const auto *fn = function(analysis.program, "param_join");
  ok &= expect(fn != nullptr && fn->diagnostics.empty());
  // The flow lattice joined the nominal-carrying environments: the join
  // point after the if-merge is reachable and the function completes.
  if (fn != nullptr) {
    const auto *flow = flowFor(analysis.program, fn->span);
    ok &= expect(flow != nullptr && flow->normal.reachable());
  }
  if (record != nullptr && record->contract.has_value()) {
    const auto view = record->contract->publicView();
    ok &= expect(view.parameters[1].boundaryOwnership ==
                 BoundaryOwnership::CallerRetains);
    ok &= expect(*view.parameters[1].retainedAccess == AccessPermission::Read);
  }
  return ok;
}

} // namespace

int main() {
  bool ok = true;
  ok &= typeNominalResolution();
  ok &= typeIdentityRejects();
  ok &= retainedNominalParameter();
  ok &= parameterWitnessLaw();
  ok &= consumeNominalParameter();
  ok &= noConsumeInference();
  ok &= fieldCopyArgument();
  ok &= fieldMoveArgumentRejects();
  ok &= argumentTypeMismatch();
  ok &= movedArgumentRejects();
  ok &= malformedGraphFirewall();
  ok &= argumentOrderAndAtomicity();
  ok &= nominalReturnAnnotation();
  ok &= sameValueNominalRelation();
  ok &= viewOfNominalRelation();
  ok &= s3Composition();
  ok &= flowJoinWithNominal();
  if (ok && failureCount == 0)
    std::cout << "STRUCT_V0_S4_PASS assertions=" << assertionCount << "\n";
  else
    std::cout << "STRUCT_V0_S4_FAIL assertions=" << assertionCount
              << " failures=" << failureCount << "\n";
  return ok && failureCount == 0 ? 0 : 1;
}
