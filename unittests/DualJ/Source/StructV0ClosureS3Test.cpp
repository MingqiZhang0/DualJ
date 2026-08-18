// DualJ Struct v0 Closure S3 — generic SemanticallyIndependent
// call-result instantiation tests.
//
//   S3-CALL-BUILTIN-PARITY-01   builtin call results unchanged
//   S3-CALL-COPY-01 / IDENTITY-01 / MOVE-01 / MOVE-IDENTITY-01 /
//   MOVE-NOCOPY-01
//   S3-CALL-GRAPH-01 / GRAPH-DISJOINT-01 / NESTED-01 / ZERO-01
//   S3-CALL-CLEANUP-01 / FIREWALL-01 / ATOMIC-01 / FIELD-01 /
//   RELATION-01 / PROVENANCE-01
//
// Internal user-function calls run through the production formation
// pipeline (analyzeDualJSourceProgram), so call resolution uses the
// formed canonical contracts exactly like production.

#include "DualJ/Source/SourceCallableContractFormation.h"
#include "DualJ/Source/SourceFieldRead.h"
#include "DualJ/Source/SourceResultInstantiation.h"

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
    std::cerr << "failed struct-v0-s3 assertion at " << location.line()
              << "\n";
  }
  return condition;
}

[[nodiscard]] SourceSemanticAuthorities makeAuthorities() {
  static const std::vector<FunctionResultValueType> noArgs{};
  static const std::vector<FunctionResultValueType> floatArgs{
      FunctionResultValueType::mvm(MvmTypeKind::Float64)};
  static const std::vector<FunctionResultValueType> vectorArgs{
      FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64)};
  static const std::vector<SourceKnownCallable> callables{
      {"make_x", noArgs,
       SourceExternalResultSemantic::normal(
           FunctionResultValueType::mvm(MvmTypeKind::Float64),
           FunctionResultOwnership::Owned,
           SourceExternalRelationKind::SemanticallyIndependent, std::nullopt,
           SourceExternalOwnedTransferKind::Copy)},
      {"make_vector", noArgs,
       SourceExternalResultSemantic::normal(
           FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64),
           FunctionResultOwnership::Owned,
           SourceExternalRelationKind::SemanticallyIndependent, std::nullopt,
           SourceExternalOwnedTransferKind::Move)},
      {"borrow_f", floatArgs,
       SourceExternalResultSemantic::normal(
           FunctionResultValueType::mvm(MvmTypeKind::Float64),
           FunctionResultOwnership::Borrowed,
           SourceExternalRelationKind::ViewOfArgument, 0, std::nullopt)},
      {"same_f", floatArgs,
       SourceExternalResultSemantic::normal(
           FunctionResultValueType::mvm(MvmTypeKind::Float64),
           FunctionResultOwnership::Borrowed,
           SourceExternalRelationKind::SameValueAsArgument, 0,
           std::nullopt)}};
  static const ConservativeSourceDiscardabilityAuthority discardability;
  static const ConservativeSourceIterationAuthority iteration;
  return SourceSemanticAuthorities{callables, discardability, iteration};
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
)duj";

struct Fixture {
  std::unique_ptr<SourceProgramTypeContext> context =
      std::make_unique<SourceProgramTypeContext>();

  Fixture() { context->formNominalTypes(parseDualJSource(kHeader)); }
};

[[nodiscard]] SourceProgramContractAnalysis
runProgram(std::string_view source) {
  // The production entry forms its OWN type context from the source, so
  // the nominal declarations must be part of the analyzed program.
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
childObligationCount(const SourceProgramResultAnalysis &results,
                     std::string_view fnName, ValueInstanceId child) {
  const auto *fn = function(results, fnName);
  if (fn == nullptr)
    return 0;
  std::size_t count = 0;
  for (const auto &obligation : fn->finalAggregateChildCleanup)
    if (obligation.child == child)
      ++count;
  return count;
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
// S3-CALL-BUILTIN-PARITY-01: existing builtin Copy/Move call results
// are byte-identical (fresh caller mint per call site; Move assignment
// keeps the SAME call-expression V; diagnostics unchanged).
bool builtinCallResultParity() {
  bool ok = true;
  const auto analysis = runProgram(
      "function build() -> Float64\n"
      "  x1 = make_x()\n"
      "  v1 = make_vector()\n"
      "  v2 = make_vector()\n"
      "  v3 = v1\n"
      "  x1\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *x1 = binding(analysis.program, "build", "x1");
  const auto *v1 = binding(analysis.program, "build", "v1");
  const auto *v2 = binding(analysis.program, "build", "v2");
  const auto *v3 = binding(analysis.program, "build", "v3");
  if (!expect(x1 != nullptr) || !expect(v1 != nullptr) ||
      !expect(v2 != nullptr) || !expect(v3 != nullptr))
    return false;
  ok &= expect(x1->init == InitState::Initialized);
  // Distinct call sites mint distinct values; Move assignment keeps the
  // SAME call-expression V.
  ok &= expect(v1->value != v2->value || !v1->value.has_value());
  ok &= expect(v1->lastMovedValue.has_value());
  ok &= expect(v3->value == v1->lastMovedValue); // SAME call-expression V
  ok &= expect(v1->init == InitState::Uninitialized); // moved
  ok &= expect(v3->ownsActiveCleanup);
  ok &= expect(obligationCount(analysis.program, "build", *v3->value) == 1);
  return ok;
}

// S3-CALL-COPY-01 + COPY-IDENTITY-01: a nominal Copy aggregate call
// result is INSTANTIATED fresh at the call site; the assignment Copy
// destination is a further fresh aggregate.
bool nominalCopyCallResult() {
  bool ok = true;
  const auto analysis = runProgram(
      "function make(Float64 a, Float64 b) -> Position\n"
      "  Position(x = a, y = b)\n"
      "end\n"
      "\n"
      "function build() -> Float64\n"
      "  p = make(1.0, 2.0)\n"
      "  x = p.x\n"
      "  x\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *p = binding(analysis.program, "build", "p");
  const auto *x = binding(analysis.program, "build", "x");
  if (!expect(p != nullptr) || !expect(x != nullptr))
    return false;
  ok &= expect(p->init == InitState::Initialized);
  ok &= expect(x->init == InitState::Initialized);
  const auto positionType = SemanticType::nominal(
      analysis.typeContext->findNominalType("Position")->instance);
  // The caller world holds the instantiated call graph AND the
  // assignment Copy destination graph — two complete fresh Position
  // aggregates, distinct parents and distinct children.
  ok &= expect(graphRecordCount(analysis.program, "build",
                                positionType) == 2);
  const auto *pRecord = graphRecordFor(analysis.program, "build",
                                       *p->value);
  if (!expect(pRecord != nullptr))
    return false;
  ok &= expect(pRecord->children.size() == 2);
  // COPY-IDENTITY: every Position record is a complete fresh graph; the
  // field read uses the ordinary S2 path (S3-CALL-FIELD-01).
  for (const auto &record : [&]() -> std::vector<AggregateValueRecord> {
         std::vector<AggregateValueRecord> records;
         for (const auto &r : fn->finalAggregateGraph)
           if (r.type == positionType)
             records.push_back(r);
         return records;
       }()) {
    ok &= expect(record.children.size() == 2);
    ok &= expect(record.children[0].value != record.children[1].value);
  }
  // Cleanup-free: zero obligations for every involved value.
  ok &= expect(obligationCount(analysis.program, "build", *p->value) == 0);
  ok &= expect(obligationCount(analysis.program, "build", *x->value) == 0);
  return ok;
}

// S3-CALL-MOVE-01 + MOVE-IDENTITY-01 + MOVE-NOCOPY-01: a nominal Move
// aggregate call result is INSTANTIATED fresh at the call site; the
// ordinary assignment Move keeps the SAME call-expression V with the
// graph untouched, and NO Copy occurs anywhere.
bool nominalMoveCallResult() {
  bool ok = true;
  const auto analysis = runProgram(
      "function make_state() -> State\n"
      "  State(psi = make_vector())\n"
      "end\n"
      "\n"
      "function build() -> Float64\n"
      "  s = make_state()\n"
      "  Float64 r\n"
      "  r = 1.0\n"
      "  r\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *s = binding(analysis.program, "build", "s");
  if (!expect(s != nullptr))
    return false;
  ok &= expect(s->init == InitState::Initialized);
  const auto stateType = SemanticType::nominal(
      analysis.typeContext->findNominalType("State")->instance);
  // MOVE-NOCOPY: exactly ONE State aggregate exists in the caller world
  // (the instantiated call V — no Copy of a Move aggregate ever ran).
  ok &= expect(graphRecordCount(analysis.program, "build", stateType) == 1);
  const auto *sRecord = graphRecordFor(analysis.program, "build",
                                       *s->value);
  if (!expect(sRecord != nullptr))
    return false;
  ok &= expect(sRecord->children.size() == 1);
  // MOVE-IDENTITY: the assignment destination owns the SAME call V (the
  // instantiated aggregate); the child obligation is parent-anchored to
  // it and active.
  ok &= expect(childObligationCount(analysis.program, "build",
                                    sRecord->children[0].value) == 1);
  for (const auto &obligation : fn->finalAggregateChildCleanup)
    if (obligation.child == sRecord->children[0].value) {
      ok &= expect(obligation.active);
      ok &= expect(obligation.parent == *s->value);
    }
  // CLEANUP-01: exactly one external obligation, carried by s.
  ok &= expect(obligationCount(analysis.program, "build", *s->value) == 1);
  const auto *obligation =
      obligationFor(analysis.program, "build", *s->value);
  if (!expect(obligation != nullptr))
    return false;
  ok &= expect(obligation->active);
  ok &= expect(std::holds_alternative<BindingId>(obligation->carrier));
  ok &= expect(std::get<BindingId>(obligation->carrier) == s->binding);
  ok &= expect(s->ownsActiveCleanup);
  // PROVENANCE-01: instantiated identities carry LocalRoot provenance
  // only — never Derived / CopyOf / MoveOf a callee representative.
  for (const auto &entry : fn->provenance)
    if (entry.value == *s->value ||
        entry.value == sRecord->children[0].value)
      ok &= expect(entry.kind == ValueLifetimeProvenanceKind::LocalRoot);
  return ok;
}

// S3-CALL-GRAPH-DISJOINT-01: two call sites produce disjoint complete
// graphs.
bool disjointCallGraphs() {
  bool ok = true;
  const auto analysis = runProgram(
      "function make(Float64 a, Float64 b) -> Position\n"
      "  Position(x = a, y = b)\n"
      "end\n"
      "\n"
      "function build() -> Float64\n"
      "  p = make(1.0, 2.0)\n"
      "  q = make(3.0, 4.0)\n"
      "  p.x\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *p = binding(analysis.program, "build", "p");
  const auto *q = binding(analysis.program, "build", "q");
  if (!expect(p != nullptr) || !expect(q != nullptr))
    return false;
  ok &= expect(p->value != q->value);
  const auto *pRecord = graphRecordFor(analysis.program, "build",
                                       *p->value);
  const auto *qRecord = graphRecordFor(analysis.program, "build",
                                       *q->value);
  if (!expect(pRecord != nullptr) || !expect(qRecord != nullptr))
    return false;
  ok &= expect(pRecord->children[0].value != qRecord->children[0].value);
  ok &= expect(pRecord->children[1].value != qRecord->children[1].value);
  ok &= expect(pRecord->children[0].value != qRecord->children[1].value);
  return ok;
}

// S3-CALL-NESTED-01: recursive nested aggregate instantiation.
bool nestedInstantiation() {
  bool ok = true;
  const auto analysis = runProgram(
      "function make_outer() -> Outer\n"
      "  Outer(inner = Inner(x = 1.0), x = 2.0)\n"
      "end\n"
      "\n"
      "function build() -> Float64\n"
      "  o = make_outer()\n"
      "  o.x\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *o = binding(analysis.program, "build", "o");
  if (!expect(o != nullptr))
    return false;
  const auto outerType = SemanticType::nominal(
      analysis.typeContext->findNominalType("Outer")->instance);
  const auto innerType = SemanticType::nominal(
      analysis.typeContext->findNominalType("Inner")->instance);
  ok &= expect(graphRecordCount(analysis.program, "build", outerType) == 2);
  const auto *oRecord = graphRecordFor(analysis.program, "build",
                                       *o->value);
  if (!expect(oRecord != nullptr))
    return false;
  ok &= expect(oRecord->children.size() == 2);
  const auto innerChild = oRecord->children[0].value;
  const auto *innerRecord =
      graphRecordFor(analysis.program, "build", innerChild);
  if (!expect(innerRecord != nullptr))
    return false;
  ok &= expect(innerRecord->type == innerType);
  ok &= expect(innerRecord->children.size() == 1);
  ok &= expect(graphRecordCount(analysis.program, "build", innerType) >= 2);
  return ok;
}

// S3-CALL-ZERO-01: zero-field nominal result instantiates an exact
// empty graph.
bool zeroFieldInstantiation() {
  bool ok = true;
  const auto analysis = runProgram(
      "function make_empty() -> Empty\n"
      "  Empty()\n"
      "end\n"
      "\n"
      "function build() -> Float64\n"
      "  e = make_empty()\n"
      "  Float64 r\n"
      "  r = 1.0\n"
      "  r\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *e = binding(analysis.program, "build", "e");
  if (!expect(e != nullptr))
    return false;
  const auto emptyType = SemanticType::nominal(
      analysis.typeContext->findNominalType("Empty")->instance);
  ok &= expect(graphRecordCount(analysis.program, "build", emptyType) == 2);
  const auto *eRecord = graphRecordFor(analysis.program, "build",
                                       *e->value);
  if (!expect(eRecord != nullptr))
    return false;
  ok &= expect(eRecord->children.empty());
  ok &= expect(obligationCount(analysis.program, "build", *e->value) == 0);
  return ok;
}

// S3-CALL-FIREWALL-01: every nominal binding in the caller world has a
// complete aggregate record — no naked nominal ValueRecord survives.
bool nakedParentFirewall() {
  bool ok = true;
  const auto analysis = runProgram(
      "function make(Float64 a, Float64 b) -> Position\n"
      "  Position(x = a, y = b)\n"
      "end\n"
      "\n"
      "function make_state() -> State\n"
      "  State(psi = make_vector())\n"
      "end\n"
      "\n"
      "function build() -> Float64\n"
      "  p = make(1.0, 2.0)\n"
      "  s = make_state()\n"
      "  p.x\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  // FIREWALL: every nominal-typed binding value has a graph record.
  for (const auto &b : fn->finalBindings) {
    if (!b.value.has_value())
      continue;
    const auto *record =
        graphRecordFor(analysis.program, "build", *b.value);
    if (b.type.isNominal())
      ok &= expect(record != nullptr);
    else
      ok &= expect(record == nullptr); // builtins have no graph
  }
  return ok;
}

// S3-CALL-RELATION-01: SameValue / ViewOf borrowed builtin results are
// unchanged (no fresh Owned instantiation is invented for them).
bool relationFirewall() {
  bool ok = true;
  const auto analysis = runProgram(
      "function build(Float64 pf) -> Float64\n"
      "  a = Position(x = same_f(pf), y = pf)\n"
      "  a.x\n"
      "end\n"
      "\n"
      "function build_view(Float64 pf) -> Float64\n"
      "  Position(x = borrow_f(pf), y = pf)\n"
      "  Float64 r\n"
      "  r = 1.0\n"
      "  r\n"
      "end\n");
  const auto *same = function(analysis.program, "build");
  if (!expect(same != nullptr))
    return false;
  ok &= expect(same->diagnostics.empty());
  const auto *view = function(analysis.program, "build_view");
  if (!expect(view != nullptr))
    return false;
  // ViewOf field consumption still fails closed through the S1-R1
  // identity firewall (no exact result identity).
  ok &= expect(countResultDiagnostics(
             analysis.program,
             SourceDiagnosticKind::FieldProjectionUnavailable) == 0);
  ok &= expect(!view->diagnostics.empty()); // incomplete analysis
  return ok;
}

// S3-CALL-ATOMIC-01: an injected mint collision makes instantiation
// fail with ZERO published delta (pure kernel, all-or-none).
bool instantiationAtomicity() {
  bool ok = true;
  Fixture f;
  ok &= expect(f.context->nominalFormationSucceeded());
  const auto pointType = SemanticType::nominal(
      f.context->findNominalType("Position")->instance);
  const auto stateType = SemanticType::nominal(
      f.context->findNominalType("State")->instance);

  std::vector<ValueRecord> values;
  std::vector<AggregateValueRecord> graph;
  std::vector<AggregateChildCleanupObligation> childObligations;

  // Non-nominal type: instantiation authority rejects.
  ok &= expect(!instantiateAggregateResultValue(
      *f.context, values, graph, childObligations,
      SemanticType::builtin(MvmTypeKind::Float64),
      []() { return ValueInstanceId{100}; })
                    .has_value());

  // Mint collision with an existing registry value: rejected, zero
  // delta.
  values.push_back(ValueRecord{
      ValueInstanceId{5}, SemanticType::builtin(MvmTypeKind::Float64),
      std::nullopt});
  ok &= expect(!instantiateAggregateResultValue(
      *f.context, values, graph, childObligations, pointType,
      []() { return ValueInstanceId{5}; })
                    .has_value());

  // Mint that duplicates within one instantiation: rejected, zero delta.
  std::vector<ValueRecord> emptyValues;
  unsigned counter = 0;
  const auto duplicateMint = [&counter]() {
    ++counter;
    if (counter == 2)
      return ValueInstanceId{1001}; // duplicate of the FIRST mint
    return ValueInstanceId{1000 + counter};
  };
  ok &= expect(!instantiateAggregateResultValue(
      *f.context, emptyValues, graph, childObligations, pointType,
      duplicateMint)
                    .has_value());

  // A clean instantiation succeeds and produces a complete delta.
  unsigned next = 100;
  const auto delta = instantiateAggregateResultValue(
      *f.context, emptyValues, graph, childObligations, stateType,
      [&next]() { return ValueInstanceId{next++}; });
  if (!expect(delta.has_value()))
    return false;
  ok &= expect(!delta->createdValues.empty());
  ok &= expect(delta->createdRecords.size() == 1);
  ok &= expect(delta->createdRecords[0].children.size() == 1);
  ok &= expect(delta->createdChildObligations.size() == 1); // psi
  // Merged world is coherent.
  std::vector<ValueRecord> mergedValues;
  mergedValues.insert(mergedValues.end(), delta->createdValues.begin(),
                      delta->createdValues.end());
  std::vector<AggregateValueRecord> mergedGraph = delta->createdRecords;
  ok &= expect(isValueRegistryWellFormed(mergedValues));
  ok &= expect(isAggregateValueRegistryCoherent(mergedValues, mergedGraph));
  return ok;
}

} // namespace

int main() {
  bool ok = true;
  ok &= builtinCallResultParity();
  ok &= nominalCopyCallResult();
  ok &= nominalMoveCallResult();
  ok &= disjointCallGraphs();
  ok &= nestedInstantiation();
  ok &= zeroFieldInstantiation();
  ok &= nakedParentFirewall();
  ok &= relationFirewall();
  ok &= instantiationAtomicity();

  if (!ok || failureCount != 0) {
    std::cerr << "STRUCT_V0_S3_FAIL assertions=" << assertionCount
              << " failures=" << failureCount << "\n";
    return 1;
  }
  std::cout << "STRUCT_V0_S3_PASS assertions=" << assertionCount << "\n";
  return 0;
}
