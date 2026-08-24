// DualJ Struct v0 Closure S2 — source field read / logical place
// projection / Copy extraction tests.
//
//   STRUCT-V0-READ-SYNTAX-01..03   field-access syntax + float safety
//   STRUCT-V0-READ-COPY-01..03     scalar / nominal Copy extraction
//   STRUCT-V0-READ-MOVE-01..03     Borrowed SameValue field read
//   STRUCT-V0-READ-NESTED-01..03   chain flattening, no intermediate copy
//   STRUCT-V0-READ-AUTH-01..02     borrowed root + no authority amplification
//   STRUCT-V0-READ-CURRENT-01      reassignment currentness
//   STRUCT-V0-READ-WHOLECOPY-01    copied parents, distinct child graphs
//   STRUCT-V0-READ-WHOLEMOVE-01    moved root rejects; new root reads graph
//   STRUCT-V0-READ-S1-01           field read feeds the generic RHS lane
//   STRUCT-V0-READ-TAIL-01 / RETURN-01 / ESCAPE-01
//   STRUCT-V0-READ-EMPTY-01 / FIREWALL-01..02 / FAIL-01..04

#include "DualJ/Semantics/DataflowTransfer.h"
#include "DualJ/Source/SourceFieldRead.h"
#include "DualJ/Source/SourceNominalConstruction.h"
#include "DualJ/Source/SourceProgramTypeContext.h"
#include "DualJ/Source/SourceResultProducer.h"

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
    std::cerr << "failed struct-v0-s2 assertion at " << location.line()
              << "\n";
  }
  return condition;
}

// STRUCT-V0-READ-FIREWALL-02 (compile-time): no production field-read
// authority accepts layout/offset/storage inputs.
template <typename C, typename P, typename F>
concept AcceptsOffsetAuthority = requires(C &c, P &p, F &f, std::size_t n) {
  deriveFieldReadSemantics(p, f, f, c, n);
};
static_assert(!AcceptsOffsetAuthority<SourceProgramTypeContext, Place,
                                      SourceBindingFlowFact>);

constexpr std::string_view kStructSource = R"duj(struct Point
  Float64 x
  Float64 y
end

struct Inner
  Float64 x
end

struct Leaf
  Float64 x
end

struct Mid
  Leaf leaf
end

struct Outer
  Mid mid
end

struct M
  VectorFloat64 v
end

struct Mixed
  VectorFloat64 v
  Float64 x
end

struct A
  Float64 x
end

struct B
  Float64 y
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
};

[[nodiscard]] SourceSemanticAuthorities makeAuthorities() {
  static const std::vector<FunctionResultValueType> noArgs{};
  static const std::vector<SourceKnownCallable> callables{
      {"make_vector", noArgs,
       SourceExternalResultSemantic::normal(
           FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64),
           FunctionResultOwnership::Owned,
           SourceExternalRelationKind::SemanticallyIndependent, std::nullopt,
           SourceExternalOwnedTransferKind::Move)},
      {"make_x", noArgs,
       SourceExternalResultSemantic::normal(
           FunctionResultValueType::mvm(MvmTypeKind::Float64),
           FunctionResultOwnership::Owned,
           SourceExternalRelationKind::SemanticallyIndependent, std::nullopt,
           SourceExternalOwnedTransferKind::Copy)}};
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
// STRUCT-V0-READ-SYNTAX-01/02: p.x and p.inner.x parse as FieldAccess
// chains with the base expression as the single child.
bool fieldAccessSyntax() {
  bool ok = true;
  const auto p = parseDualJSource("function f() -> Float64\n  p.x\nend\n");
  ok &= expect(p.complete());
  const auto *body = p.roots[0]->children.front().get();
  ok &= expect(body->children[0]->kind == SourceSyntaxKind::FieldAccess);
  const auto &access = *body->children[0];
  ok &= expect(access.text == "x");
  ok &= expect(access.children.size() == 1);
  ok &= expect(access.children[0]->kind == SourceSyntaxKind::Identifier);
  ok &= expect(access.children[0]->text == "p");

  const auto q = parseDualJSource("function g() -> Float64\n  p.inner.x\nend\n");
  ok &= expect(q.complete());
  const auto *qbody = q.roots[0]->children.front().get();
  ok &= expect(qbody->children[0]->kind == SourceSyntaxKind::FieldAccess);
  const auto &outer = *qbody->children[0];
  ok &= expect(outer.text == "x");
  ok &= expect(outer.children.size() == 1);
  ok &= expect(outer.children[0]->kind == SourceSyntaxKind::FieldAccess);
  ok &= expect(outer.children[0]->text == "inner");
  ok &= expect(outer.children[0]->children[0]->text == "p");
  return ok;
}

// STRUCT-V0-READ-SYNTAX-03 + negative forms: float literals are
// untouched by the dot token; malformed chains fail closed.
bool fieldAccessLexicalSafety() {
  bool ok = true;
  const auto floats = parseDualJSource(
      "function f() -> Unit\n  Float64 x\n  x = 1.0\n  x = 1.25 + 2.5\nend\n");
  ok &= expect(floats.complete());
  ok &= expect(floats.diagnostics.empty());
  const auto *fbody = floats.roots[0]->children.front().get();
  ok &= expect(fbody->children[1]->children[0]->kind ==
               SourceSyntaxKind::FloatLiteral);
  ok &= expect(fbody->children[2]->children[0]->kind ==
               SourceSyntaxKind::Binary);

  const auto trailingDot = parseDualJSource("function f() -> Unit\n  p.\nend\n");
  ok &= expect(!trailingDot.diagnostics.empty());
  const auto doubleDot = parseDualJSource("function f() -> Unit\n  p..x\nend\n");
  ok &= expect(!doubleDot.diagnostics.empty());
  const auto leadingDot = parseDualJSource("function f() -> Unit\n  .x\nend\n");
  ok &= expect(!leadingDot.diagnostics.empty());
  return ok;
}

// STRUCT-V0-READ-COPY-01/02: scalar Copy field read yields a fresh Owned
// value; the source child and the parent graph stay unchanged.
bool copyScalarFieldRead() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build() -> Float64\n"
                     "  p = Point(x = 1.0, y = 2.0)\n"
                     "  a = p.x\n"
                     "  b = p.y\n"
                     "  a\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *pBinding = binding(p.results, "build", "p");
  const auto *aBinding = binding(p.results, "build", "a");
  const auto *bBinding = binding(p.results, "build", "b");
  if (!expect(pBinding != nullptr) || !expect(aBinding != nullptr) ||
      !expect(bBinding != nullptr))
    return false;
  ok &= expect(aBinding->init == InitState::Initialized);
  ok &= expect(bBinding->init == InitState::Initialized);
  const auto *pRecord = graphRecordFor(p.results, "build", *pBinding->value);
  if (!expect(pRecord != nullptr))
    return false;
  ok &= expect(pRecord->children.size() == 2);
  // COPY-01: fresh owned Copy — never the stored child identity.
  ok &= expect(aBinding->value != pRecord->children[0].value);
  ok &= expect(bBinding->value != pRecord->children[1].value);
  ok &= expect(aBinding->value != bBinding->value);
  // COPY-02: the source children remain the stored ones (unchanged).
  ok &= expect(graphRecordFor(p.results, "build", *pBinding->value)
                   ->children[0]
                   .value == pRecord->children[0].value);
  ok &= expect(graphRecordFor(p.results, "build", *pBinding->value)
                   ->children[1]
                   .value == pRecord->children[1].value);
  return ok;
}

// STRUCT-V0-READ-COPY-03: nominal Copy terminal extraction copies the
// terminal aggregate recursively (fresh parent + fresh subtree).
bool copyNominalFieldRead() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build() -> Mid\n"
                     "  o = Outer(mid = Mid(leaf = Leaf(x = 1.0)))\n"
                     "  a = o.mid\n"
                     "  a\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *oBinding = binding(p.results, "build", "o");
  const auto *aBinding = binding(p.results, "build", "a");
  if (!expect(oBinding != nullptr) || !expect(aBinding != nullptr))
    return false;
  const auto *oRecord = graphRecordFor(p.results, "build", *oBinding->value);
  if (!expect(oRecord != nullptr))
    return false;
  const auto storedMid = oRecord->children[0].value;
  ok &= expect(aBinding->value != storedMid); // fresh Mid parent
  const auto *freshMid = graphRecordFor(p.results, "build", *aBinding->value);
  if (!expect(freshMid != nullptr))
    return false;
  ok &= expect(freshMid->children.size() == 1);
  const auto *storedMidRecord =
      graphRecordFor(p.results, "build", storedMid);
  if (!expect(storedMidRecord != nullptr))
    return false;
  ok &= expect(freshMid->children[0].value !=
               storedMidRecord->children[0].value); // fresh Leaf too
  // The stored chain is untouched.
  ok &= expect(graphRecordFor(p.results, "build", *oBinding->value)
                   ->children[0]
                   .value == storedMid);
  return ok;
}
// STRUCT-V0-READ-MOVE-01/02/03: a Move-semantic field read is a
// Borrowed SameValue observation — proven behaviorally: an Owned read
// would have satisfied a Move construction field, so the rejection
// proves Borrowedness; no MoveOut and no cleanup transfer occur.
bool moveFieldReadIsBorrowed() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build() -> Float64\n"
                     "  p = M(v = make_vector())\n"
                     "  q = M(v = p.v)\n"
                     "  Float64 r\n"
                     "  r = 1.0\n"
                     "  r\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build");
  if (!expect(fn != nullptr))
    return false;
  // MOVE-01: the read result is Borrowed — the Move construction field
  // rejected it (an Owned result would have succeeded).
  bool sawMoveKernelRejection = false;
  for (const auto &fn2 : p.results.functions) {
    if (fn2.name != "build")
      continue;
    if (fn2.constructions.size() == 2)
      for (const auto &field : fn2.constructions[1].fields)
        if (!field.activated &&
            field.failure.find("Move kernel") != std::string::npos)
          sawMoveKernelRejection = true;
  }
  ok &= expect(sawMoveKernelRejection);
  // MOVE-02: no MoveOut, no cleanup transfer — p still owns its whole
  // aggregate with the child obligation intact.
  const auto *pBinding = binding(p.results, "build", "p");
  if (!expect(pBinding != nullptr))
    return false;
  ok &= expect(pBinding->init == InitState::Initialized);
  ok &= expect(pBinding->ownsActiveCleanup);
  const auto *pRecord = graphRecordFor(p.results, "build", *pBinding->value);
  if (!expect(pRecord != nullptr))
    return false;
  ok &= expect(pRecord->children.size() == 1);
  for (const auto &obligation : fn->finalAggregateChildCleanup)
    if (obligation.child == pRecord->children[0].value &&
        obligation.parent == *pBinding->value)
      ok &= expect(obligation.active);
  // MOVE-03: ordinary assignment cannot move the field out.
  const auto assign = run("function build2() -> Float64\n"
                          "  p = M(v = make_vector())\n"
                          "  q = p.v\n"
                          "  Float64 r\n"
                          "  r = 1.0\n"
                          "  r\n"
                          "end\n",
                          f);
  ok &= expect(assign.parsed.complete());
  ok &= expect(countResultDiagnostics(
             assign.results,
             SourceDiagnosticKind::AssignmentTransferUnavailable) == 1);
  const auto *assignP = binding(assign.results, "build2", "p");
  if (expect(assignP != nullptr))
    ok &= expect(assignP->ownsActiveCleanup);
  return ok;
}

// STRUCT-V0-READ-NESTED-01/02/03: the full chain flattens into ONE
// FieldPath; only the terminal value is extracted; intermediates are
// never evaluated or copied.
bool nestedChainFlattens() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build() -> Float64\n"
                     "  o = Outer(mid = Mid(leaf = Leaf(x = 1.0)))\n"
                     "  y = o.mid.leaf.x\n"
                     "  a = o.mid.leaf\n"
                     "  y\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *oBinding = binding(p.results, "build", "o");
  const auto *yBinding = binding(p.results, "build", "y");
  const auto *aBinding = binding(p.results, "build", "a");
  if (!expect(oBinding != nullptr) || !expect(yBinding != nullptr) ||
      !expect(aBinding != nullptr))
    return false;
  ok &= expect(yBinding->init == InitState::Initialized);
  // NESTED-01: y is a fresh Copy of the terminal Float64 x child.
  const auto *oRecord = graphRecordFor(p.results, "build", *oBinding->value);
  if (!expect(oRecord != nullptr))
    return false;
  const auto *midRecord =
      graphRecordFor(p.results, "build", oRecord->children[0].value);
  if (!expect(midRecord != nullptr))
    return false;
  const auto *leafRecord =
      graphRecordFor(p.results, "build", midRecord->children[0].value);
  if (!expect(leafRecord != nullptr))
    return false;
  ok &= expect(yBinding->value != leafRecord->children[0].value);
  // NESTED-02: NO intermediate Copy. Record census for the fixture:
  //   construction: LeafTemp + Mid-field-copy Leaf + Outer-field-copy
  //     Leaf = 3 Leaf; MidTemp + Outer-field-copy Mid = 2 Mid;
  //   o = assignment Copy: +1 Outer, +1 Mid, +1 Leaf;
  //   y = o.mid.leaf.x: ONLY a fresh Float64 — zero new Mid/Leaf
  //     records (the chain was flattened into one FieldPath and only
  //     the terminal was extracted);
  //   a = o.mid.leaf: the terminal NOMINAL read + its assignment Copy
  //     add exactly 2 Leaf records (the terminal subtree only).
  // Final census: Outer == 2, Mid == 3, Leaf == 6.
  ok &= expect(graphRecordCount(p.results, "build", *f.desc("Outer")) == 2);
  ok &= expect(graphRecordCount(p.results, "build", *f.desc("Mid")) == 3);
  ok &= expect(graphRecordCount(p.results, "build", *f.desc("Leaf")) == 6);
  // NESTED-03: the terminal nominal read copied ONLY the Leaf subtree
  // (the fresh Leaf record; Mid/Outer counts include no read records).
  ok &= expect(aBinding->value != leafRecord->value);
  const auto *freshLeaf =
      graphRecordFor(p.results, "build", *aBinding->value);
  if (!expect(freshLeaf != nullptr))
    return false;
  ok &= expect(freshLeaf->children[0].value !=
               leafRecord->children[0].value);
  ok &= expect(graphRecordFor(p.results, "build", *oBinding->value)
                   ->children[0]
                   .value == oRecord->children[0].value);
  return ok;
}
// STRUCT-V0-READ-AUTH-01/02: a readable Borrowed root permits field
// Read; projection never amplifies authority and never grants MoveOut.
bool fieldReadAuthorityLaw() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto *point = f.desc("Point");
  const auto *mDesc = f.desc("M");

  SourceBindingFlowFact borrowedFact{
      DataflowBindingFact{BindingId{1},
                          SemanticType::nominal(point->instance),
                          InitState::Initialized,
                          IdentityState::exact(ValueInstanceId{10})},
      {}, SourceSpan{}, SourceOwnershipFlowState::Borrowed,
      IdentityState::unknown(), CallCapabilityValidity::Valid};
  const SourceRootProvenance borrowed{
      SourceCallerRetainedProvenance{AccessPermission::Read}};
  const Place xPlace =
      Place::bindingRoot(BindingId{1}).extended(point->fields[0].id);
  const auto copyRead = deriveFieldReadSemantics(
      xPlace, borrowedFact, borrowed, *f.context);
  if (!expect(copyRead.has_value()))
    return false;
  // AUTH-01: borrowed root + Read -> legal OwnedCopyExtraction for the
  // Copy terminal; authority stays read-only, moveOut == false.
  ok &= expect(copyRead->authority.read);
  ok &= expect(!copyRead->authority.moveOut);
  ok &= expect(copyRead->read.realization ==
               FieldReadRealization::OwnedCopyExtraction);

  // AUTH-02: projection never amplifies — a local Owned root has full
  // root authority, yet the FIELD place always derives moveOut=false.
  SourceBindingFlowFact ownedFact{
      DataflowBindingFact{BindingId{1},
                          SemanticType::nominal(point->instance),
                          InitState::Initialized,
                          IdentityState::exact(ValueInstanceId{11})},
      {}, SourceSpan{}, SourceOwnershipFlowState::Owned,
      IdentityState::unknown(), CallCapabilityValidity::Valid};
  const SourceRootProvenance owned{SourceLocalRootProvenance{}};
  const auto rootAuthority =
      deriveRootPlaceAuthority(ownedFact, owned);
  if (!expect(rootAuthority.has_value()))
    return false;
  ok &= expect(rootAuthority->moveOut); // the ROOT is fully owned
  const auto fieldRead = deriveFieldReadSemantics(
      xPlace, ownedFact, owned, *f.context);
  if (!expect(fieldRead.has_value()))
    return false;
  ok &= expect(fieldRead->authority.read);
  ok &= expect(!fieldRead->authority.moveOut); // projection removed MoveOut

  // Move terminal: BorrowedObservation, never Owned.
  SourceBindingFlowFact moveFact{
      DataflowBindingFact{BindingId{3},
                          SemanticType::nominal(mDesc->instance),
                          InitState::Initialized,
                          IdentityState::exact(ValueInstanceId{12})},
      {}, SourceSpan{}, SourceOwnershipFlowState::Owned,
      IdentityState::unknown(), CallCapabilityValidity::Valid};
  const Place vPlace =
      Place::bindingRoot(BindingId{3}).extended(mDesc->fields[0].id);
  const auto moveRead = deriveFieldReadSemantics(
      vPlace, moveFact, owned, *f.context);
  if (!expect(moveRead.has_value()))
    return false;
  ok &= expect(moveRead->read.realization ==
               FieldReadRealization::BorrowedObservation);
  ok &= expect(!moveRead->read.ownedExtractionAvailable());
  return ok;
}

// STRUCT-V0-READ-CURRENT-01: a reassigned root reads its CURRENT parent
// aggregate (the second parent's graph), never a historical record.
bool reassignmentCurrentness() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build() -> Float64\n"
                     "  p = Mixed(v = make_vector(), x = 1.0)\n"
                     "  p = Mixed(v = make_vector(), x = 2.0)\n"
                     "  a = p.x\n"
                     "  a\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *pBinding = binding(p.results, "build", "p");
  const auto *aBinding = binding(p.results, "build", "a");
  if (!expect(pBinding != nullptr) || !expect(aBinding != nullptr))
    return false;
  const auto *currentRecord =
      graphRecordFor(p.results, "build", *pBinding->value);
  if (!expect(currentRecord != nullptr))
    return false;
  ok &= expect(currentRecord->children.size() == 2);
  // The read extracted from the CURRENT parent's x child: fresh Copy,
  // distinct from both stored children.
  ok &= expect(aBinding->value != currentRecord->children[0].value);
  ok &= expect(aBinding->value != currentRecord->children[1].value);
  // The current parent's record is the one the binding references; the
  // read did not disturb it.
  ok &= expect(graphRecordFor(p.results, "build", *pBinding->value)
                   ->children[1]
                   .value == currentRecord->children[1].value);
  return ok;
}

// STRUCT-V0-READ-WHOLECOPY-01: Copy parents have distinct aggregate
// graphs; p.x and q.x read their respective children.
bool wholeCopyFieldRead() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build() -> Float64\n"
                     "  p = Point(x = 1.0, y = 2.0)\n"
                     "  q = p\n"
                     "  a = p.x\n"
                     "  b = q.x\n"
                     "  a\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *pBinding = binding(p.results, "build", "p");
  const auto *qBinding = binding(p.results, "build", "q");
  const auto *aBinding = binding(p.results, "build", "a");
  const auto *bBinding = binding(p.results, "build", "b");
  if (!expect(pBinding != nullptr) || !expect(qBinding != nullptr) ||
      !expect(aBinding != nullptr) || !expect(bBinding != nullptr))
    return false;
  ok &= expect(pBinding->value != qBinding->value); // distinct graphs
  const auto *pRecord = graphRecordFor(p.results, "build", *pBinding->value);
  const auto *qRecord = graphRecordFor(p.results, "build", *qBinding->value);
  if (!expect(pRecord != nullptr) || !expect(qRecord != nullptr))
    return false;
  ok &= expect(pRecord->children[0].value !=
               qRecord->children[0].value); // distinct stored children
  ok &= expect(aBinding->value != pRecord->children[0].value);
  ok &= expect(bBinding->value != qRecord->children[0].value);
  ok &= expect(aBinding->value != bBinding->value);
  return ok;
}

// STRUCT-V0-READ-WHOLEMOVE-01: after a whole-value Move the OLD binding
// rejects (its historical V is still registry-live — registry search
// must never substitute for current state), and the NEW binding reads
// through the SAME aggregate graph.
bool wholeMoveFieldRead() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build() -> Float64\n"
                     "  p = M(v = make_vector())\n"
                     "  q = p\n"
                     "  z = M(v = q.v)\n"
                     "  Float64 r\n"
                     "  r = 1.0\n"
                     "  r\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  // q.v resolves through the SAME graph: the child was found and the
  // Move construction rejected only because the read is Borrowed.
  bool sawMoveKernelRejection = false;
  for (const auto &fn : p.results.functions) {
    if (fn.name != "build")
      continue;
    if (fn.constructions.size() == 2)
      for (const auto &field : fn.constructions[1].fields)
        if (!field.activated &&
            field.failure.find("Move kernel") != std::string::npos)
          sawMoveKernelRejection = true;
  }
  ok &= expect(sawMoveKernelRejection);
  const auto *qBinding = binding(p.results, "build", "q");
  if (!expect(qBinding != nullptr))
    return false;
  ok &= expect(qBinding->ownsActiveCleanup);

  const auto stale = run("function build2() -> Float64\n"
                         "  p = M(v = make_vector())\n"
                         "  q = p\n"
                         "  p.v\n"
                         "  Float64 r\n"
                         "  r = 1.0\n"
                         "  r\n"
                         "end\n",
                         f);
  ok &= expect(stale.parsed.complete());
  // The moved root rejects through the existing source authority even
  // though its historical aggregate remains registry-live.
  ok &= expect(countFlowDiagnostics(
             stale.results, SourceControlFlowDiagnosticKind::UseAfterMove) ==
              1);
  ok &= expect(countResultDiagnostics(stale.results,
                                      SourceDiagnosticKind::UseAfterMove) ==
              1);
  return ok;
}
// STRUCT-V0-READ-S1-01: a field read feeds the S1 generic construction
// RHS lane as an ordinary TypedValue.
bool fieldReadFeedsConstruction() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build() -> Float64\n"
                     "  a = A(x = 1.0)\n"
                     "  b = B(y = a.x)\n"
                     "  a.x\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  if (!expect(fn->constructions.size() == 2))
    return false;
  const SourceNominalConstructionExecution *bExec = nullptr;
  for (const auto &e : fn->constructions)
    if (e.target != nullptr && e.target->name == "B")
      bExec = &e;
  if (!expect(bExec != nullptr))
    return false;
  ok &= expect(bExec->stagedComplete);
  ok &= expect(bExec->publication.published);
  if (!expect(bExec->fields.size() == 1))
    return false;
  ok &= expect(bExec->fields[0].activated);
  ok &= expect(bExec->fields[0].mode == AssignmentMode::Copy);
  const auto *aBinding = binding(p.results, "build", "a");
  if (!expect(aBinding != nullptr))
    return false;
  ok &= expect(bExec->fields[0].sourceValue !=
               graphRecordFor(p.results, "build", *aBinding->value)
                   ->children[0]
                   .value);
  return ok;
}

// STRUCT-V0-READ-TAIL-01 / RETURN-01: Copy field tail and explicit
// return both use the ordinary Step-230 result authority.
bool fieldReadResultParity() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function make_tail() -> Float64\n"
                     "  p = Point(x = 1.0, y = 2.0)\n"
                     "  p.x\n"
                     "end\n"
                     "\n"
                     "function make_ret() -> Float64\n"
                     "  p = Point(x = 1.0, y = 2.0)\n"
                     "  return p.x\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *tail = function(p.results, "make_tail");
  const auto *ret = function(p.results, "make_ret");
  if (!expect(tail != nullptr) || !expect(ret != nullptr))
    return false;
  ok &= expect(tail->diagnostics.empty());
  ok &= expect(ret->diagnostics.empty());
  ok &= expect(tail->evidence.has_value());
  ok &= expect(ret->evidence.has_value());
  if (!expect(tail->observations.size() == 1) ||
      !expect(ret->observations.size() == 1))
    return false;
  const auto &tailObs = tail->observations[0];
  const auto &retObs = ret->observations[0];
  ok &= expect(tailObs.origin == SourceResultOrigin::NormalTail);
  ok &= expect(retObs.origin == SourceResultOrigin::ExplicitReturn);
  ok &= expect(tailObs.exitObservation.completion.valueType ==
               retObs.exitObservation.completion.valueType);
  ok &= expect(tailObs.exitObservation.ownership == FunctionResultOwnership::Owned);
  ok &= expect(retObs.exitObservation.ownership == FunctionResultOwnership::Owned);
  ok &= expect(tailObs.carrierTransfer ==
               SourceResultObservation::CarrierTransfer::Copy);
  ok &= expect(retObs.carrierTransfer ==
               SourceResultObservation::CarrierTransfer::Copy);
  ok &= expect(tailObs.concreteValue.has_value());
  ok &= expect(retObs.concreteValue.has_value());
  return ok;
}

// STRUCT-V0-READ-ESCAPE-01: a local Move-field borrow cannot be
// laundered into an Owned escaping result.
bool moveFieldBorrowCannotEscape() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build() -> VectorFloat64\n"
                     "  p = M(v = make_vector())\n"
                     "  p.v\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  ok &= expect(countResultDiagnostics(
             p.results, SourceDiagnosticKind::InvalidBorrowedResultEscape) ==
              1);
  const auto *fn = function(p.results, "build");
  if (expect(fn != nullptr)) {
    // No Owned observation laundered the borrow out.
    for (const auto &observation : fn->observations)
      ok &= expect(observation.exitObservation.ownership !=
                   FunctionResultOwnership::Owned);
  }
  return ok;
}

// STRUCT-V0-READ-EMPTY-01 + FAIL-01/02/03: unknown field, non-nominal
// root, and uninitialized root all fail closed through the flow's
// canonical diagnostics (never duplicate, never a parser error).
bool fieldReadFailures() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto unknown = run("function build() -> Float64\n"
                           "  p = Point(x = 1.0, y = 2.0)\n"
                           "  p.z\n"
                           "  Float64 r\n"
                           "  r = 1.0\n"
                           "  r\n"
                           "end\n",
                           f);
  ok &= expect(unknown.parsed.complete()); // not a parser error
  ok &= expect(countResultDiagnostics(
             unknown.results,
             SourceDiagnosticKind::FieldProjectionUnavailable) == 1);
  ok &= expect(countFlowDiagnostics(
             unknown.results,
             SourceControlFlowDiagnosticKind::FieldProjectionUnavailable) ==
              1);

  const auto nonNominal = run("function build2() -> Float64\n"
                              "  Float64 x1\n"
                              "  x1 = 1.0\n"
                              "  x1.y\n"
                              "  Float64 r\n"
                              "  r = 1.0\n"
                              "  r\n"
                              "end\n",
                              f);
  ok &= expect(nonNominal.parsed.complete());
  ok &= expect(countResultDiagnostics(
             nonNominal.results,
             SourceDiagnosticKind::FieldProjectionUnavailable) == 1);

  const auto uninit = run("function build3() -> Float64\n"
                          "  Float64 p\n"
                          "  p.x\n"
                          "  Float64 r\n"
                          "  r = 1.0\n"
                          "  r\n"
                          "end\n",
                          f);
  ok &= expect(uninit.parsed.complete());
  ok &= expect(countResultDiagnostics(
             uninit.results,
             SourceDiagnosticKind::UseOfUninitializedBinding) == 1);

  const auto empty = run("function build4() -> Float64\n"
                         "  e = Empty()\n"
                         "  e.x\n"
                         "  Float64 r\n"
                         "  r = 1.0\n"
                         "  r\n"
                         "end\n",
                         f);
  ok &= expect(empty.parsed.complete());
  ok &= expect(countResultDiagnostics(
             empty.results,
             SourceDiagnosticKind::FieldProjectionUnavailable) == 1);
  return ok;
}



// ---------------------------------------------------------------------
// Struct v0 Closure S2-R1: the ONE canonical abstract assignment
// transition. Production flow results must be structurally equal to the
// parameterized DataflowTransfer core applied to the same before-state
// with the authoritative TypeSemantics; the flow only attaches its own
// lattice concerns (ownership, moved-from causes, cleanup actions).
// ---------------------------------------------------------------------

[[nodiscard]] const SourceControlFlowFunctionResult *
pipelineFlowFunction(const Pipeline &p) {
  for (const auto &fn : p.results.controlFlow.functions)
    if (fn.span == p.parsed.roots[0]->span)
      return &fn;
  return nullptr;
}

[[nodiscard]] const SourceFlowPoint *
assignmentFlowPoint(const Pipeline &p, std::size_t statementIndex) {
  const auto *body = p.parsed.roots[0]->children.front().get();
  if (statementIndex >= body->children.size())
    return nullptr;
  const auto *assignment = body->children[statementIndex].get();
  if (assignment->kind != SourceSyntaxKind::Assignment)
    return nullptr;
  const auto *fn = pipelineFlowFunction(p);
  return fn == nullptr ? nullptr
                       : fn->findFlowPoint(assignment->span,
                                           SourceSyntaxKind::Assignment);
}

[[nodiscard]] std::optional<std::pair<BindingId, BindingId>>
assignmentBindings(const Pipeline &p, std::size_t statementIndex) {
  const auto *body = p.parsed.roots[0]->children.front().get();
  if (statementIndex >= body->children.size())
    return std::nullopt;
  const auto *assignment = body->children[statementIndex].get();
  const auto *destination = p.lexical.findResolution(
      assignment->nameSpan.value_or(assignment->span),
      SourceLexicalUseKind::AssignmentTarget);
  const auto *source = p.lexical.findResolution(
      assignment->children[0]->nameSpan.value_or(
          assignment->children[0]->span),
      SourceLexicalUseKind::Identifier);
  if (destination == nullptr || source == nullptr ||
      !destination->binding.has_value() || !source->binding.has_value())
    return std::nullopt;
  return std::pair{*source->binding, *destination->binding};
}

[[nodiscard]] DataflowEnvironment
coreEnvironmentOf(const SourceFlowEnvironment &environment) {
  DataflowEnvironment core;
  for (const auto &fact : environment.bindings())
    core.bindings.push_back(fact.core);
  return core;
}

[[nodiscard]] bool sameCoreFacts(const DataflowEnvironment &lhs,
                                 const DataflowEnvironment &rhs) {
  if (lhs.bindings.size() != rhs.bindings.size())
    return false;
  for (const auto &fact : lhs.bindings) {
    const DataflowBindingFact *match = nullptr;
    for (const auto &candidate : rhs.bindings)
      if (candidate.binding == fact.binding) {
        match = &candidate;
        break;
      }
    if (match == nullptr || !(fact == *match))
      return false;
  }
  return true;
}

// S2-R1-NOMINAL-COPY-01: the production flow result of q = p (Copy
// nominal) is structurally equal to the canonical parameterized
// transfer with the authoritative TypeSemantics: source stays
// Initialized (no MovedFrom), destination Initialized with UNKNOWN
// identity (Copy freshness abstraction — never the source's exact id).
bool nominalCopyTransferParity() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build() -> Float64\n"
                     "  p = Point(x = 1.0, y = 2.0)\n"
                     "  q = p\n"
                     "  q.x\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *point = assignmentFlowPoint(p, 1);
  const auto *flow = pipelineFlowFunction(p);
  if (!expect(point != nullptr) || !expect(flow != nullptr))
    return false;
  const auto bindings = assignmentBindings(p, 1);
  if (!expect(bindings.has_value()))
    return false;
  const auto semantics = f.context->typeSemantics(
      SemanticType::nominal(f.desc("Point")->instance));
  if (!expect(semantics.has_value()))
    return false;
  const auto pointBefore = flow->beforeEnvironment(*point);
  const auto pointAfter = flow->afterEnvironment(*point);
  if (!expect(pointBefore.has_value()) || !expect(pointAfter.has_value()))
    return false;
  // The flow creates the destination fact on demand (RHS type,
  // Uninitialized, no identity); the canonical before-state mirrors it.
  auto before = coreEnvironmentOf(*pointBefore);
  before.bindings.push_back(DataflowBindingFact{
      bindings->second,
      SemanticType::nominal(f.desc("Point")->instance),
      InitState::Uninitialized, IdentityState::none()});
  const auto canonical = transferDataflowAssignment(
      before, bindings->first, bindings->second, *semantics);
  if (!expect(canonical.has_value()))
    return false;
  ok &= expect(sameCoreFacts(*canonical, coreEnvironmentOf(*pointAfter)));
  const auto *sourceAfter =
      findDataflowBindingFact(*canonical, bindings->first);
  const auto *destAfter =
      findDataflowBindingFact(*canonical, bindings->second);
  if (!expect(sourceAfter != nullptr) || !expect(destAfter != nullptr))
    return false;
  ok &= expect(sourceAfter->init == InitState::Initialized);
  ok &= expect(destAfter->init == InitState::Initialized);
  ok &= expect(destAfter->identity.kind() == IdentityState::Kind::Unknown);
  for (const auto &fact : pointAfter->bindings())
    if (fact.core.binding == bindings->first)
      ok &= expect(
          !fact.absentCauses.contains(SourceAbsentCause::MovedFrom));
  return ok;
}

// S2-R1-NOMINAL-MOVE-01: q = p (Move nominal) — canonical transition:
// source Uninitialized/none, destination Initialized with the source's
// abstract identity; flow attachments: MovedFrom cause + cleanup
// carrier transfer.
bool nominalMoveTransferParity() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build() -> Float64\n"
                     "  p = M(v = make_vector())\n"
                     "  q = p\n"
                     "  q.v\n"
                     "  Float64 r\n"
                     "  r = 1.0\n"
                     "  r\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *point = assignmentFlowPoint(p, 1);
  const auto *flow = pipelineFlowFunction(p);
  if (!expect(point != nullptr) || !expect(flow != nullptr))
    return false;
  const auto bindings = assignmentBindings(p, 1);
  if (!expect(bindings.has_value()))
    return false;
  const auto semantics = f.context->typeSemantics(
      SemanticType::nominal(f.desc("M")->instance));
  if (!expect(semantics.has_value()))
    return false;
  const auto pointBefore = flow->beforeEnvironment(*point);
  const auto pointAfter = flow->afterEnvironment(*point);
  if (!expect(pointBefore.has_value()) || !expect(pointAfter.has_value()))
    return false;
  auto before = coreEnvironmentOf(*pointBefore);
  before.bindings.push_back(DataflowBindingFact{
      bindings->second, SemanticType::nominal(f.desc("M")->instance),
      InitState::Uninitialized, IdentityState::none()});
  const auto canonical = transferDataflowAssignment(
      before, bindings->first, bindings->second, *semantics);
  if (!expect(canonical.has_value()))
    return false;
  ok &= expect(sameCoreFacts(*canonical, coreEnvironmentOf(*pointAfter)));
  const auto *sourceAfter =
      findDataflowBindingFact(*canonical, bindings->first);
  const auto *destAfter =
      findDataflowBindingFact(*canonical, bindings->second);
  if (!expect(sourceAfter != nullptr) || !expect(destAfter != nullptr))
    return false;
  ok &= expect(sourceAfter->init == InitState::Uninitialized);
  ok &= expect(sourceAfter->identity.kind() == IdentityState::Kind::None);
  ok &= expect(destAfter->init == InitState::Initialized);
  bool movedCause = false;
  for (const auto &fact : pointAfter->bindings())
    if (fact.core.binding == bindings->first &&
        fact.absentCauses.contains(SourceAbsentCause::MovedFrom))
      movedCause = true;
  ok &= expect(movedCause);
  return ok;
}

// S2-R1 adversarial abstract-state parity: nominal and builtin
// categories share the SAME transition algebra — only the supplied
// TypeSemantics differs. Rejected states reject for BOTH; the legacy
// builtin overload is byte-identical to the parameterized core with
// intrinsic semantics.
bool canonicalTransferStateParity() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto builtinSemantics = f.context->typeSemantics(
      SemanticType::builtin(MvmTypeKind::VectorFloat64));
  const auto nominalMove = f.context->typeSemantics(
      SemanticType::nominal(f.desc("M")->instance));
  const auto nominalCopy = f.context->typeSemantics(
      SemanticType::nominal(f.desc("Point")->instance));
  if (!expect(builtinSemantics.has_value()) ||
      !expect(nominalMove.has_value()) || !expect(nominalCopy.has_value()))
    return false;

  DataflowEnvironment env;
  env.bindings = {
      DataflowBindingFact{BindingId{1},
                          SemanticType::nominal(f.desc("M")->instance),
                          InitState::Initialized,
                          IdentityState::exact(ValueInstanceId{10})},
      DataflowBindingFact{BindingId{2},
                          SemanticType::nominal(f.desc("M")->instance),
                          InitState::Uninitialized, IdentityState::none()}};

  const auto nominal = transferDataflowAssignment(env, BindingId{1},
                                                  BindingId{2},
                                                  *nominalMove);
  if (!expect(nominal.has_value()))
    return false;
  const auto *ns = findDataflowBindingFact(*nominal, BindingId{1});
  const auto *nd = findDataflowBindingFact(*nominal, BindingId{2});
  ok &= expect(ns->init == InitState::Uninitialized);
  ok &= expect(nd->init == InitState::Initialized);
  ok &= expect(nd->identity == IdentityState::exact(ValueInstanceId{10}));

  DataflowEnvironment builtinEnv;
  builtinEnv.bindings = {
      DataflowBindingFact{BindingId{1},
                          SemanticType::builtin(
                              MvmTypeKind::VectorFloat64),
                          InitState::Initialized,
                          IdentityState::exact(ValueInstanceId{11})},
      DataflowBindingFact{BindingId{2},
                          SemanticType::builtin(
                              MvmTypeKind::VectorFloat64),
                          InitState::Uninitialized, IdentityState::none()}};
  const auto builtin = transferDataflowAssignment(
      builtinEnv, BindingId{1}, BindingId{2}, *builtinSemantics);
  if (!expect(builtin.has_value()))
    return false;
  const auto *bs = findDataflowBindingFact(*builtin, BindingId{1});
  const auto *bd = findDataflowBindingFact(*builtin, BindingId{2});
  ok &= expect(bs->init == InitState::Uninitialized);
  ok &= expect(bd->init == InitState::Initialized);
  ok &= expect(bd->identity == IdentityState::exact(ValueInstanceId{11}));

  const auto legacy = transferDataflowAssignment(builtinEnv, BindingId{1},
                                                 BindingId{2});
  ok &= expect(legacy.has_value());
  if (legacy.has_value())
    ok &= expect(sameCoreFacts(*builtin, *legacy));

  DataflowEnvironment uninit = env;
  uninit.bindings[0].init = InitState::Uninitialized;
  uninit.bindings[0].identity = IdentityState::none();
  ok &= expect(!transferDataflowAssignment(uninit, BindingId{1},
                                           BindingId{2}, *nominalMove)
                    .has_value());
  DataflowEnvironment maybe = env;
  maybe.bindings[0].init = InitState::MaybeInitialized;
  maybe.bindings[0].identity = IdentityState::unknown();
  ok &= expect(!transferDataflowAssignment(maybe, BindingId{1},
                                           BindingId{2}, *nominalMove)
                    .has_value());
  DataflowEnvironment mismatch = env;
  mismatch.bindings[1].type =
      SemanticType::builtin(MvmTypeKind::Float64);
  ok &= expect(!transferDataflowAssignment(mismatch, BindingId{1},
                                           BindingId{2}, *nominalMove)
                    .has_value());
  ok &= expect(!transferDataflowAssignment(env, BindingId{99},
                                           BindingId{2}, *nominalMove)
                    .has_value());

  DataflowEnvironment copyEnv;
  copyEnv.bindings = {
      DataflowBindingFact{BindingId{1},
                          SemanticType::nominal(f.desc("Point")->instance),
                          InitState::Initialized,
                          IdentityState::exact(ValueInstanceId{12})},
      DataflowBindingFact{BindingId{2},
                          SemanticType::nominal(f.desc("Point")->instance),
                          InitState::Uninitialized, IdentityState::none()}};
  const auto copied = transferDataflowAssignment(copyEnv, BindingId{1},
                                                 BindingId{2},
                                                 *nominalCopy);
  if (!expect(copied.has_value()))
    return false;
  const auto *cs = findDataflowBindingFact(*copied, BindingId{1});
  const auto *cd = findDataflowBindingFact(*copied, BindingId{2});
  ok &= expect(cs->init == InitState::Initialized);
  ok &= expect(cd->init == InitState::Initialized);
  ok &= expect(cd->identity.kind() == IdentityState::Kind::Unknown);
  const auto selfCopy = transferDataflowAssignment(copyEnv, BindingId{1},
                                                   BindingId{1},
                                                   *nominalCopy);
  ok &= expect(selfCopy.has_value());
  if (selfCopy.has_value())
    ok &= expect(findDataflowBindingFact(*selfCopy, BindingId{1})
                     ->identity.kind() == IdentityState::Kind::Unknown);
  return ok;
}

// S2-R1-IMPLICIT-01/02: assignment-introduced bindings are local owned
// roots: an implicit Copy root feeds field reads; an implicit Move root
// is a legal Move construction source, and the source obeys the Move
// law afterwards.
bool implicitVariableProvenanceOwned() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto copy = run("function build() -> Float64\n"
                        "  p = Point(x = 1.0, y = 2.0)\n"
                        "  a = p.x\n"
                        "  a\n"
                        "end\n",
                        f);
  ok &= expect(copy.parsed.complete());
  const auto *copyFn = function(copy.results, "build");
  if (expect(copyFn != nullptr))
    ok &= expect(copyFn->diagnostics.empty());

  const auto move = run("function build2() -> Float64\n"
                        "  x = make_vector()\n"
                        "  y = M(v = x)\n"
                        "  Float64 r\n"
                        "  r = 1.0\n"
                        "  r\n"
                        "end\n",
                        f);
  ok &= expect(move.parsed.complete());
  const auto *moveFn = function(move.results, "build2");
  if (!expect(moveFn != nullptr))
    return false;
  ok &= expect(moveFn->diagnostics.empty());
  const SourceNominalConstructionExecution *mExec = nullptr;
  for (const auto &e : moveFn->constructions)
    if (e.target != nullptr && e.target->name == "M")
      mExec = &e;
  if (!expect(mExec != nullptr))
    return false;
  if (!expect(mExec->fields.size() == 1))
    return false;
  ok &= expect(mExec->fields[0].activated);
  ok &= expect(mExec->fields[0].mode == AssignmentMode::Move);
  const auto *xBinding = binding(move.results, "build2", "x");
  if (!expect(xBinding != nullptr))
    return false;
  ok &= expect(xBinding->init == InitState::Uninitialized);
  ok &= expect(xBinding->uninitializedCause ==
               UninitializedCause::MovedFrom);
  return ok;
}

// S2-R1-IMPLICIT-03/04/05: a failed implicit destination grants no
// Read authority from its lexical kind alone; caller-retained
// parameters never become Local by name similarity; a REBOUND
// parameter follows the CURRENT value authority (Owned -> local root,
// legal Move construction source).
bool implicitVariableProvenanceBoundary() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto failed = run("function build() -> Float64\n"
                          "  x = unknown_fn()\n"
                          "  x.y\n"
                          "  Float64 r\n"
                          "  r = 1.0\n"
                          "  r\n"
                          "end\n",
                          f);
  ok &= expect(failed.parsed.complete());
  ok &= expect(countResultDiagnostics(
             failed.results,
             SourceDiagnosticKind::UseOfUninitializedBinding) == 1);

  const auto retained = run("function build2(VectorFloat64 pv) -> Float64\n"
                            "  M(v = pv)\n"
                            "  Float64 r\n"
                            "  r = 1.0\n"
                            "  r\n"
                            "end\n",
                            f);
  ok &= expect(retained.parsed.complete());
  bool moveKernelRejected = false;
  for (const auto &fn : retained.results.functions)
    for (const auto &e : fn.constructions)
      for (const auto &field : e.fields)
        if (!field.activated &&
            field.failure.find("Move kernel") != std::string::npos)
          moveKernelRejected = true;
  ok &= expect(moveKernelRejected);

  // IMPLICIT-05: the FROZEN v0 rebind law. A Move-rebind of a
  // caller-retained parameter fails closed at the canonical overwrite
  // kernel (the retained binding carries no obligation to retire), so
  // no rebind succeeds and no sticky Local classification can arise:
  // the subsequent Move construction must NOT activate, and the
  // parameter keeps its original caller-retained state. The
  // current-ownership provenance rule (Owned -> LocalRoot) remains the
  // forward law for any rebind the frozen kernels do authorize (e.g.
  // Consume-parameter rebinds); today's boundary is fail-closed.
  const auto rebound = run("function build3(VectorFloat64 pv) -> Float64\n"
                           "  pv = make_vector()\n"
                           "  y = M(v = pv)\n"
                           "  Float64 r\n"
                           "  r = 1.0\n"
                           "  r\n"
                           "end\n",
                           f);
  ok &= expect(rebound.parsed.complete());
  ok &= expect(countResultDiagnostics(
             rebound.results,
             SourceDiagnosticKind::AssignmentTransferUnavailable) >= 1);
  const SourceNominalConstructionExecution *mExec = nullptr;
  for (const auto &fn : rebound.results.functions)
    for (const auto &e : fn.constructions)
      if (e.target != nullptr && e.target->name == "M")
        mExec = &e;
  if (expect(mExec != nullptr)) {
    ok &= expect(mExec->fields.size() == 1);
    ok &= expect(!mExec->fields[0].activated);
  }
  const auto *pv = binding(rebound.results, "build3", "pv");
  if (!expect(pv != nullptr))
    return false;
  ok &= expect(pv->init == InitState::Initialized);
  ok &= expect(!pv->ownsActiveCleanup); // still caller-retained
  return ok;
}

// STRUCT-V0-READ-FIREWALL-01: a FieldPlace never becomes a BindingId —
// field names never enter lexical declarations or named bindings.
bool fieldPlaceBindingFirewall() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build() -> Float64\n"
                     "  p = Point(x = 1.0, y = 2.0)\n"
                     "  a = p.x\n"
                     "  a\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  std::size_t declarations = 0;
  for (const auto &declaration : p.lexical.declarations) {
    // No declaration may carry a FIELD name as its binding identity.
    ok &= expect(declaration.name != "x");
    ok &= expect(declaration.name != "y");
    if (declaration.kind == SourceLexicalDeclarationKind::ExplicitVariable ||
        declaration.kind == SourceLexicalDeclarationKind::ImplicitVariable)
      ++declarations;
  }
  // Baseline: the function declares p and a only (as value bindings).
  ok &= expect(declarations == 2);
  const auto *fn = function(p.results, "build");
  if (expect(fn != nullptr)) {
    for (const auto &b : fn->finalBindings)
      ok &= expect(b.name != "x" && b.name != "y");
  }
  return ok;
}

} // namespace

int main() {
  bool ok = true;
  ok &= fieldAccessSyntax();
  ok &= fieldAccessLexicalSafety();
  ok &= copyScalarFieldRead();
  ok &= copyNominalFieldRead();
  ok &= moveFieldReadIsBorrowed();
  ok &= nestedChainFlattens();
  ok &= fieldReadAuthorityLaw();
  ok &= reassignmentCurrentness();
  ok &= wholeCopyFieldRead();
  ok &= wholeMoveFieldRead();
  ok &= fieldReadFeedsConstruction();
  ok &= fieldReadResultParity();
  ok &= moveFieldBorrowCannotEscape();
  ok &= fieldReadFailures();
  ok &= fieldPlaceBindingFirewall();
  ok &= nominalCopyTransferParity();
  ok &= nominalMoveTransferParity();
  ok &= canonicalTransferStateParity();
  ok &= implicitVariableProvenanceOwned();
  ok &= implicitVariableProvenanceBoundary();

  if (!ok || failureCount != 0) {
    std::cerr << "STRUCT_V0_S2_FAIL assertions=" << assertionCount
              << " failures=" << failureCount << "\n";
    return 1;
  }
  std::cout << "STRUCT_V0_S2_PASS assertions=" << assertionCount << "\n";
  return 0;
}
