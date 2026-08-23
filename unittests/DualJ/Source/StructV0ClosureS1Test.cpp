// DualJ Struct v0 Closure S1 — generic ordinary-expression field RHS
// integration tests.
//
// One generic RHS-consumption architecture: every initializer clause is
// evaluated by the ORDINARY evaluator exactly once; the construction
// consumes the single authoritative TypedValue through the frozen
// Copy/Move field kernels. No syntax-category-specific Struct
// evaluator exists.
//
//   STRUCT-V0-RHS-BINDING-01   Binding RHS regression
//   STRUCT-V0-RHS-LITERAL-01/02 literal RHS (Copy, order)
//   STRUCT-V0-RHS-BINARY-01/02 computed RHS (evaluated once)
//   STRUCT-V0-RHS-CALL-01..03  call-result RHS (Copy / Move / borrowed)
//   STRUCT-V0-RHS-NESTED-01..04 nested construction (Copy/Move/failure)
//   STRUCT-V0-RHS-ORDER-01     declaration-order trace
//   STRUCT-V0-RHS-DIVERGE-01   divergence cleans the activated prefix
//   STRUCT-V0-RHS-TYPE-01      wrong-typed expression rejects
//   STRUCT-V0-RHS-TEMP-01/02   Copy/Move temporary lifecycle
//   STRUCT-V0-RHS-FIREWALL-01/02 synthetic-carrier + no-category
//                              firewall
//   STRUCT-V0-RHS-ASSIGN-01    RHS-first assignment preserved

#include "DualJ/Source/SourceCallableContractFormation.h"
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
    std::cerr << "failed struct-v0-s1 assertion at " << location.line()
              << "\n";
  }
  return condition;
}

// STRUCT-V0-RHS-FIREWALL-02 (compile-time): the field execution record
// carries NO syntax-category discriminator — every RHS category flows
// through the same evidence shape.
template <typename T>
concept HasCategoryDiscriminator = requires(T e) { e.rhsCategory; };
static_assert(!HasCategoryDiscriminator<SourceConstructionFieldExecution>);

template <typename T>
concept HasSyntaxKindDiscriminator = requires(T e) { e.syntaxKind; };
static_assert(!HasSyntaxKindDiscriminator<SourceConstructionFieldExecution>);

constexpr std::string_view kStructSource = R"duj(struct Position
  Float64 x
  Float64 y
end

struct Inner
  Float64 x
end

struct InnerM
  VectorFloat64 v
end

struct Outer
  Inner inner
end

struct OuterM
  InnerM inner
end

struct OuterFail
  InnerM inner
  Float64 x
end

struct OuterFail2
  Float64 x
  InnerM inner
end

struct M
  VectorFloat64 v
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
      {"make_y", noArgs,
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
      {"same_f", floatArgs,
       SourceExternalResultSemantic::normal(
           FunctionResultValueType::mvm(MvmTypeKind::Float64),
           FunctionResultOwnership::Borrowed,
           SourceExternalRelationKind::SameValueAsArgument, 0,
           std::nullopt)},
      {"same_vec", vectorArgs,
       SourceExternalResultSemantic::normal(
           FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64),
           FunctionResultOwnership::Borrowed,
           SourceExternalRelationKind::SameValueAsArgument, 0,
           std::nullopt)},
      {"borrow_f", floatArgs,
       SourceExternalResultSemantic::normal(
           FunctionResultValueType::mvm(MvmTypeKind::Float64),
           FunctionResultOwnership::Borrowed,
           SourceExternalRelationKind::ViewOfArgument, 0, std::nullopt)},
      {"borrow_vec", vectorArgs,
       SourceExternalResultSemantic::normal(
           FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64),
           FunctionResultOwnership::Borrowed,
           SourceExternalRelationKind::ViewOfArgument, 0, std::nullopt)},
      {"diverge", noArgs,
       SourceExternalResultSemantic::diverges()}};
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

[[nodiscard]] bool
hasDiagnostic(const SourceFunctionResultAnalysis &function,
              SourceDiagnosticKind kind) {
  for (const auto &diagnostic : function.diagnostics)
    if (diagnostic.kind == kind)
      return true;
  return false;
}

[[nodiscard]] std::optional<ValueInstanceId>
parameterRootValue(const SourceFunctionResultAnalysis &function,
                   std::uint32_t parameter) {
  for (const auto &entry : function.provenance)
    if (entry.kind == ValueLifetimeProvenanceKind::ParameterRoot &&
        entry.parameter.has_value() &&
        entry.parameter->value() == parameter)
      return entry.value;
  return std::nullopt;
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

[[nodiscard]] const AggregateChildCleanupObligation *
childObligationFor(const SourceProgramResultAnalysis &results,
                   std::string_view fnName, ValueInstanceId child) {
  const auto *fn = function(results, fnName);
  if (fn == nullptr)
    return nullptr;
  for (const auto &obligation : fn->finalAggregateChildCleanup)
    if (obligation.child == child)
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

// STRUCT-V0-RHS-BINDING-01: the named-Binding lane is unchanged — Copy
// of readable locals preserves sources and mints fresh children.
bool bindingRhsRegression() {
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
  const auto *fn = function(p.results, "build_pos");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *execution = firstExecution(p.results, "build_pos");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(execution->stagedComplete);
  ok &= expect(execution->fields.size() == 2);
  for (const auto &field : execution->fields) {
    ok &= expect(field.activated);
    ok &= expect(field.mode == AssignmentMode::Copy);
    ok &= expect(field.sourceValue.has_value());
    ok &= expect(field.child.has_value());
    ok &= expect(field.child != field.sourceValue); // Copy: fresh child
  }
  const auto *x1 = binding(p.results, "build_pos", "x1");
  if (expect(x1 != nullptr))
    ok &= expect(x1->init == InitState::Initialized);
  return ok;
}

// STRUCT-V0-RHS-LITERAL-01/02: literal RHS is evaluated by the ordinary
// evaluator; Copy fields mint fresh children; clause order preserved.
bool literalRhs() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build_lit() -> Position\n"
                     "  p = Position(x = 1.0, y = 2.0)\n"
                     "  p\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build_lit");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *execution = firstExecution(p.results, "build_lit");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(execution->stagedComplete);
  ok &= expect(execution->publication.published);
  if (!expect(execution->fields.size() == 2))
    return false;
  // LITERAL-02: declaration order — x first, y second; each Copy child
  // is fresh and distinct.
  ok &= expect(execution->fields[0].name == "x");
  ok &= expect(execution->fields[1].name == "y");
  for (const auto &field : execution->fields) {
    ok &= expect(field.activated);
    ok &= expect(field.mode == AssignmentMode::Copy);
    ok &= expect(field.sourceValue.has_value());
    ok &= expect(field.child.has_value());
    ok &= expect(field.child != field.sourceValue);
  }
  ok &= expect(execution->fields[0].child != execution->fields[1].child);
  ok &= expect(execution->fields[0].sourceValue !=
               execution->fields[1].sourceValue);
  // Cleanup-free: zero obligations for the published parent.
  ok &= expect(obligationCount(
             p.results, "build_lit", *execution->publication.parentValue) ==
              0);
  // The assignment consumed the published temporary via ordinary Copy.
  const auto *pBinding = binding(p.results, "build_lit", "p");
  if (!expect(pBinding != nullptr))
    return false;
  ok &= expect(pBinding->init == InitState::Initialized);
  ok &= expect(pBinding->value != execution->publication.parentValue);
  return ok;
}

// STRUCT-V0-RHS-BINARY-01/02: computed RHS evaluates through the
// ordinary binary machinery once; fresh Copy children; operands and
// sources untouched.
bool binaryRhs() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build_bin() -> Position\n"
                     "  Float64 a\n"
                     "  a = 1.0\n"
                     "  Float64 b\n"
                     "  b = 2.0\n"
                     "  Float64 c\n"
                     "  c = 3.0\n"
                     "  Float64 d\n"
                     "  d = 4.0\n"
                     "  q = Position(x = a + b, y = c * d)\n"
                     "  q\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build_bin");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *execution = firstExecution(p.results, "build_bin");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(execution->stagedComplete);
  ok &= expect(execution->publication.published);
  if (!expect(execution->fields.size() == 2))
    return false;
  for (const auto &field : execution->fields) {
    ok &= expect(field.activated);
    ok &= expect(field.mode == AssignmentMode::Copy);
    ok &= expect(field.sourceValue.has_value());
    ok &= expect(field.child.has_value());
    ok &= expect(field.child != field.sourceValue); // evaluated once,
                                                    // fresh child
  }
  ok &= expect(execution->fields[0].child != execution->fields[1].child);
  // Operands are ordinary Copy sources: unchanged.
  for (const auto *name : {"a", "b", "c", "d"}) {
    const auto *bnd = binding(p.results, "build_bin", name);
    if (expect(bnd != nullptr))
      ok &= expect(bnd->init == InitState::Initialized);
  }
  // No cleanup obligations for any involved value.
  ok &= expect(obligationCount(
             p.results, "build_bin", *execution->publication.parentValue) ==
              0);
  ok &= expect(obligationCount(p.results, "build_bin",
                               *execution->fields[0].sourceValue) == 0);
  ok &= expect(obligationCount(p.results, "build_bin",
                               *execution->fields[1].sourceValue) == 0);
  return ok;
}

// STRUCT-V0-RHS-CALL-01 + TEMP-01: cleanup-free call-result RHS; Copy
// temporaries stay independent and create zero obligations.
bool copyCallResultRhs() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build_call() -> Position\n"
                     "  q = Position(x = make_x(), y = make_y())\n"
                     "  q\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build_call");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const auto *execution = firstExecution(p.results, "build_call");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(execution->stagedComplete);
  ok &= expect(execution->publication.published);
  if (!expect(execution->fields.size() == 2))
    return false;
  for (const auto &field : execution->fields) {
    ok &= expect(field.activated);
    ok &= expect(field.mode == AssignmentMode::Copy);
    ok &= expect(field.sourceValue.has_value());
    ok &= expect(field.child.has_value());
    ok &= expect(field.child != field.sourceValue);
    // TEMP-01: the Copy temporary is cleanup-free — zero obligations.
    ok &= expect(obligationCount(p.results, "build_call",
                                 *field.sourceValue) == 0);
  }
  return ok;
}

// STRUCT-V0-RHS-CALL-02 + TEMP-02: an Owned Move-semantic call
// temporary becomes the child as the SAME V; its cleanup carrier
// rehomes exactly once; no duplicate obligation; the temporary is not
// separately retired after ownership transfer.
bool moveCallResultRhs() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build_m() -> Float64\n"
                     "  p = M(v = make_vector())\n"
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
  ok &= expect(execution->stagedComplete);
  ok &= expect(execution->publication.published);
  if (!expect(execution->fields.size() == 1))
    return false;
  const auto &field = execution->fields[0];
  ok &= expect(field.activated);
  ok &= expect(field.mode == AssignmentMode::Move);
  ok &= expect(field.sourceValue.has_value());
  ok &= expect(field.child.has_value());
  // CALL-02: the EXACT SAME call-result V becomes the child.
  ok &= expect(field.child == field.sourceValue);
  // Move-nominal assignment: p owns the SAME parent V.
  const auto parentV = *execution->publication.parentValue;
  const auto *pBinding = binding(p.results, "build_m", "p");
  if (!expect(pBinding != nullptr))
    return false;
  ok &= expect(pBinding->value == parentV);
  ok &= expect(pBinding->ownsActiveCleanup);
  // TEMP-02: the moved temporary's external obligation exists exactly
  // once, retired by the publication re-anchoring, carried by the
  // construction StagingId — never duplicated, never separately
  // discharged.
  const auto childV = *field.child;
  ok &= expect(obligationCount(p.results, "build_m", childV) == 1);
  const auto *childObligation = obligationFor(p.results, "build_m", childV);
  if (expect(childObligation != nullptr)) {
    ok &= expect(!childObligation->active);
    ok &= expect(std::holds_alternative<StagingId>(
        childObligation->carrier));
  }
  // The parent-anchored child obligation is active exactly once.
  ok &= expect(childObligationCount(p.results, "build_m", childV) == 1);
  const auto *anchored = childObligationFor(p.results, "build_m", childV);
  if (expect(anchored != nullptr)) {
    ok &= expect(anchored->active);
    ok &= expect(anchored->parent == parentV);
  }
  return ok;
}

// STRUCT-V0-RHS-BORROW-SAME-01: a borrowed SameValueInstanceAs result
// carries the EXACT semantic value identity (the frozen same-value law)
// and may initialize a Copy field through Read authority; ownership
// stays Borrowed; no MoveOut is granted; the root is unchanged.
// STRUCT-V0-RHS-BORROW-SAME-02: the same borrowed value can never
// initialize a Move field.
bool borrowedSameValueRhs() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto copy = run("function build_same_copy(Float64 pf) -> Position\n"
                        "  q = Position(x = same_f(pf), y = pf)\n"
                        "  q\n"
                        "end\n",
                        f);
  ok &= expect(copy.parsed.complete());
  const auto *copyFn = function(copy.results, "build_same_copy");
  if (!expect(copyFn != nullptr))
    return false;
  ok &= expect(copyFn->diagnostics.empty());
  const auto *copyExec = firstExecution(copy.results, "build_same_copy");
  if (!expect(copyExec != nullptr))
    return false;
  ok &= expect(copyExec->stagedComplete);
  if (!expect(copyExec->fields.size() == 2))
    return false;
  ok &= expect(copyExec->fields[0].activated);
  ok &= expect(copyExec->fields[0].mode == AssignmentMode::Copy);
  // SAME-01: the exact source identity IS the relation source (the
  // argument root's value); the field Copy mints a fresh child; the
  // root is unchanged.
  const auto *pf = binding(copy.results, "build_same_copy", "pf");
  if (!expect(pf != nullptr))
    return false;
  ok &= expect(copyExec->fields[0].sourceValue == pf->value);
  ok &= expect(copyExec->fields[0].child !=
               copyExec->fields[0].sourceValue);
  ok &= expect(pf->init == InitState::Initialized);
  ok &= expect(obligationCount(copy.results, "build_same_copy",
                               *copyExec->fields[0].sourceValue) == 0);

  // SAME-02: the same borrowed value into a Move field rejects with no
  // activation, no ownership transfer, no cleanup-carrier transfer.
  const auto move = run("function build_same_move(VectorFloat64 pv) -> Float64\n"
                        "  M(v = same_vec(pv))\n"
                        "  Float64 r\n"
                        "  r = 1.0\n"
                        "  r\n"
                        "end\n",
                        f);
  ok &= expect(move.parsed.complete());
  const auto *moveExec = firstExecution(move.results, "build_same_move");
  if (!expect(moveExec != nullptr))
    return false;
  ok &= expect(!moveExec->stagedComplete);
  ok &= expect(moveExec->fields.size() == 1);
  ok &= expect(!moveExec->fields[0].activated);
  ok &= expect(moveExec->fields[0].failure.find("Move kernel") !=
               std::string::npos);
  ok &= expect(countResultDiagnostics(
             move.results, SourceDiagnosticKind::OwnershipTransferUnavailable) ==
              1);
  const auto *pv = binding(move.results, "build_same_move", "pv");
  if (expect(pv != nullptr)) {
    ok &= expect(pv->init == InitState::Initialized);
    // Borrowed parameter: the caller retains cleanup — the callee owns
    // no obligation, and the rejection transferred nothing.
    ok &= expect(!pv->ownsActiveCleanup);
  }
  return ok;
}

// STRUCT-V0-RHS-BORROW-VIEW-01/02: a borrowed ViewOf(Vroot) result has
// NO independently authoritative exact result identity — the generic
// adapter must NOT promote the relation/lifetime root into exact
// identity. Field consumption fails closed: no child activation, no
// mutation, no cleanup transfer, and the root is never copied as a
// substitute result. (BORROW-VIEW-03: no ordinary ViewOf result
// currently carries an independent Vview — the ordinary borrowed
// call-result TypedValue always has sourceValue == nullopt — so the
// sourceValue-priority lane is documented UNREACHABLE/DEFERRED and no
// Vview machinery is invented.)
bool borrowedViewRhsFailsClosed() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto copy = run("function build_view_copy(Float64 pf) -> Float64\n"
                        "  Position(x = borrow_f(pf), y = pf)\n"
                        "  Float64 r\n"
                        "  r = 1.0\n"
                        "  r\n"
                        "end\n",
                        f);
  ok &= expect(copy.parsed.complete());
  const auto *copyExec = firstExecution(copy.results, "build_view_copy");
  if (!expect(copyExec != nullptr))
    return false;
  ok &= expect(!copyExec->stagedComplete);
  ok &= expect(copyExec->fields.size() == 1);
  ok &= expect(!copyExec->fields[0].activated);
  ok &= expect(copyExec->fields[0].failure.find("no exact result "
                                                "identity") !=
               std::string::npos);
  ok &= expect(copyExec->state.has_value());
  ok &= expect(copyExec->state->activations.empty()); // zero mutation
  ok &= expect(!copyExec->publication.published);
  const auto *pf = binding(copy.results, "build_view_copy", "pf");
  if (!expect(pf != nullptr))
    return false;
  ok &= expect(pf->init == InitState::Initialized);
  // VIEW-01: the root was NOT copied as a substitute result — no
  // fresh child identity was created for the failed field.
  ok &= expect(!copyExec->fields[0].child.has_value());
  ok &= expect(obligationCount(copy.results, "build_view_copy",
                               *pf->value) == 0);

  // The Move-shaped variant rejects through the SAME identity firewall
  // (never reaching the Move kernel's ownership gate with a fabricated
  // identity).
  const auto move = run("function build_view_move(VectorFloat64 pv) -> Float64\n"
                        "  M(v = borrow_vec(pv))\n"
                        "  Float64 r\n"
                        "  r = 1.0\n"
                        "  r\n"
                        "end\n",
                        f);
  ok &= expect(move.parsed.complete());
  const auto *moveExec = firstExecution(move.results, "build_view_move");
  if (!expect(moveExec != nullptr))
    return false;
  ok &= expect(!moveExec->stagedComplete);
  ok &= expect(moveExec->fields.size() == 1);
  ok &= expect(!moveExec->fields[0].activated);
  ok &= expect(moveExec->fields[0].failure.find("no exact result "
                                                "identity") !=
               std::string::npos);
  ok &= expect(moveExec->state->activations.empty());
  const auto *pv = binding(move.results, "build_view_move", "pv");
  if (!expect(pv != nullptr))
    return false;
  ok &= expect(pv->init == InitState::Initialized);
  // Caller retains cleanup; the identity firewall transferred nothing.
  ok &= expect(!pv->ownsActiveCleanup);
  return ok;
}

// STRUCT-V0-RHS-NESTED-01/02: Inner(...) publishes an ordinary value;
// Outer's Copy field consumes it through the SAME lane and the frozen
// whole-aggregate Copy builds a recursively fresh graph.
bool nestedCopyRhs() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build_outer() -> Outer\n"
                     "  o = Outer(inner = Inner(x = 1.0))\n"
                     "  o\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build_outer");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  if (!expect(fn->constructions.size() == 2))
    return false;
  // Execution records appear in EVALUATION order: the nested Inner
  // completes (and is recorded) before the enclosing Outer finishes.
  const SourceNominalConstructionExecution *outerExec = nullptr;
  const SourceNominalConstructionExecution *innerExec = nullptr;
  for (const auto &e : fn->constructions) {
    if (e.target != nullptr && e.target->name == "Outer")
      outerExec = &e;
    if (e.target != nullptr && e.target->name == "Inner")
      innerExec = &e;
  }
  if (!expect(outerExec != nullptr) || !expect(innerExec != nullptr))
    return false;
  ok &= expect(outerExec->stagedComplete);
  ok &= expect(innerExec->stagedComplete);
  ok &= expect(innerExec->publication.published);
  ok &= expect(outerExec->publication.published);
  // NESTED-01: no special nested pathway — the Inner publication is an
  // ordinary TypedValue consumed by Outer's Copy field.
  if (!expect(outerExec->fields.size() == 1))
    return false;
  const auto &field = outerExec->fields[0];
  ok &= expect(field.activated);
  ok &= expect(field.mode == AssignmentMode::Copy);
  ok &= expect(field.sourceValue == innerExec->publication.parentValue);
  ok &= expect(field.child != field.sourceValue); // fresh Inner child
  // NESTED-02: the recursive Copy graph — the Outer destination record
  // owns a fresh Inner whose own x child is fresh.
  const auto *oBinding = binding(p.results, "build_outer", "o");
  if (!expect(oBinding != nullptr))
    return false;
  ok &= expect(oBinding->init == InitState::Initialized);
  const auto *destRecord = graphRecordFor(p.results, "build_outer",
                                          *oBinding->value);
  if (!expect(destRecord != nullptr))
    return false;
  ok &= expect(destRecord->children.size() == 1);
  const auto freshInner = destRecord->children[0].value;
  const auto *innerRecord =
      graphRecordFor(p.results, "build_outer", freshInner);
  if (!expect(innerRecord != nullptr))
    return false;
  ok &= expect(innerRecord->children.size() == 1);
  const auto *sourceInnerRecord =
      graphRecordFor(p.results, "build_outer",
                     *innerExec->publication.parentValue);
  if (!expect(sourceInnerRecord != nullptr))
    return false;
  ok &= expect(freshInner != *innerExec->publication.parentValue);
  ok &= expect(innerRecord->children[0].value !=
               sourceInnerRecord->children[0].value);
  // §9: every copied fresh identity has exactly ONE provenance entry —
  // a nested intermediate is a child of one aggregate AND the parent of
  // another, yet receives no duplicate local-root provenance.
  {
    bool provenanceUnique = true;
    std::vector<ValueInstanceId> seen;
    for (const auto &entry : fn->provenance) {
      for (const auto existing : seen)
        if (existing == entry.value)
          provenanceUnique = false;
      seen.push_back(entry.value);
    }
    ok &= expect(provenanceUnique);
  }
  // The published Inner temporary stays a distinct ordinary value.
  ok &= expect(graphRecordCount(p.results, "build_outer", *f.desc("Inner")) ==
              4); // Inner temp + fresh-in-OuterTemp + fresh-in-OuterDest
                   // + fresh-in-tailCopyDest
  ok &= expect(graphRecordCount(p.results, "build_outer", *f.desc("Outer")) ==
              3); // Outer temp + assignment Copy destination + tail
                   // Copy destination
  return ok;
}

// STRUCT-V0-RHS-NESTED-03: a Move-semantic nested aggregate is adopted
// as the SAME V with correctly re-anchored cleanup at every level.
bool nestedMoveRhs() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build_outer_m() -> Float64\n"
                     "  o = OuterM(inner = InnerM(v = make_vector()))\n"
                     "  Float64 r\n"
                     "  r = 1.0\n"
                     "  r\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build_outer_m");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  if (!expect(fn->constructions.size() == 2))
    return false;
  const SourceNominalConstructionExecution *outerExec = nullptr;
  const SourceNominalConstructionExecution *innerExec = nullptr;
  for (const auto &e : fn->constructions) {
    if (e.target != nullptr && e.target->name == "OuterM")
      outerExec = &e;
    if (e.target != nullptr && e.target->name == "InnerM")
      innerExec = &e;
  }
  if (!expect(outerExec != nullptr) || !expect(innerExec != nullptr))
    return false;
  ok &= expect(outerExec->stagedComplete && innerExec->stagedComplete);
  if (!expect(outerExec->fields.size() == 1))
    return false;
  const auto &field = outerExec->fields[0];
  ok &= expect(field.activated);
  ok &= expect(field.mode == AssignmentMode::Move);
  // NESTED-03: the published Inner V becomes the Outer child AS ITSELF.
  ok &= expect(field.child == field.sourceValue);
  ok &= expect(field.sourceValue == innerExec->publication.parentValue);
  const auto innerV = *field.child;
  const auto outerV = *outerExec->publication.parentValue;
  // Move-nominal assignment: o owns the same Outer parent V.
  const auto *oBinding = binding(p.results, "build_outer_m", "o");
  if (!expect(oBinding != nullptr))
    return false;
  ok &= expect(oBinding->value == outerV);
  // Cleanup re-anchoring chain: vector temp -> InnerM parent -> OuterM
  // parent, each obligation exactly once.
  const auto vecV = *innerExec->fields[0].child;
  ok &= expect(obligationCount(p.results, "build_outer_m", outerV) == 1);
  const auto *outerObligation =
      obligationFor(p.results, "build_outer_m", outerV);
  if (expect(outerObligation != nullptr)) {
    ok &= expect(outerObligation->active);
    ok &= expect(std::holds_alternative<BindingId>(outerObligation->carrier));
    ok &= expect(std::get<BindingId>(outerObligation->carrier) ==
                 oBinding->binding);
  }
  ok &= expect(obligationCount(p.results, "build_outer_m", innerV) == 1);
  const auto *innerObligation =
      obligationFor(p.results, "build_outer_m", innerV);
  if (expect(innerObligation != nullptr)) {
    ok &= expect(!innerObligation->active);
    ok &= expect(std::holds_alternative<StagingId>(innerObligation->carrier));
  }
  ok &= expect(obligationCount(p.results, "build_outer_m", vecV) == 1);
  const auto *vecObligation =
      obligationFor(p.results, "build_outer_m", vecV);
  if (expect(vecObligation != nullptr)) {
    ok &= expect(!vecObligation->active);
    ok &= expect(std::holds_alternative<StagingId>(vecObligation->carrier));
  }
  // Parent-anchored child obligations: exactly one per level, active.
  ok &= expect(childObligationCount(p.results, "build_outer_m", innerV) == 1);
  const auto *innerAnchored =
      childObligationFor(p.results, "build_outer_m", innerV);
  if (expect(innerAnchored != nullptr)) {
    ok &= expect(innerAnchored->active);
    ok &= expect(innerAnchored->parent == outerV);
  }
  ok &= expect(childObligationCount(p.results, "build_outer_m", vecV) == 1);
  const auto *vecAnchored =
      childObligationFor(p.results, "build_outer_m", vecV);
  if (expect(vecAnchored != nullptr)) {
    ok &= expect(vecAnchored->active);
    ok &= expect(vecAnchored->parent == innerV);
  }
  return ok;
}

// STRUCT-V0-RHS-NESTED-04: a later Outer field failure retires the
// already-activated nested subtree exactly once; an Inner failure
// leaves only the earlier Outer prefix to clean.
bool nestedFailureCleanup() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto later = run("function build_outer_fail_later() -> Float64\n"
                         "  OuterFail(inner = InnerM(v = make_vector()), x = make_vector())\n"
                         "  Float64 r\n"
                         "  r = 1.0\n"
                         "  r\n"
                         "end\n",
                         f);
  ok &= expect(later.parsed.complete());
  const auto *laterFn = function(later.results, "build_outer_fail_later");
  if (!expect(laterFn != nullptr))
    return false;
  const SourceNominalConstructionExecution *laterExec = nullptr;
  for (const auto &e : laterFn->constructions)
    if (e.target != nullptr && e.target->name == "OuterFail")
      laterExec = &e;
  if (!expect(laterExec != nullptr))
    return false;
  ok &= expect(!laterExec->stagedComplete);
  ok &= expect(!laterExec->publication.published);
  ok &= expect(laterExec->state.has_value());
  ok &= expect(laterExec->state->phase ==
               AggregateConstructionPhase::CleanedFailed);
  if (!expect(laterExec->fields.size() == 2))
    return false;
  ok &= expect(laterExec->fields[0].activated);
  ok &= expect(laterExec->fields[0].mode == AssignmentMode::Move);
  ok &= expect(!laterExec->fields[1].activated);
  // The transferred Inner subtree retired exactly once: the Inner
  // parent's external obligation and its vector child obligation.
  const auto innerV = *laterExec->fields[0].child;
  ok &= expect(obligationCount(later.results, "build_outer_fail_later",
                               innerV) == 1);
  const auto *innerObligation =
      obligationFor(later.results, "build_outer_fail_later", innerV);
  if (expect(innerObligation != nullptr)) {
    ok &= expect(!innerObligation->active);
    ok &= expect(std::holds_alternative<StagingId>(innerObligation->carrier));
  }
  ok &= expect(childObligationCount(later.results,
                                    "build_outer_fail_later", innerV) == 0);
  // The vector child obligation (anchored to Inner) retired exactly once.
  if (expect(laterFn->constructions.size() == 2)) {
    const SourceNominalConstructionExecution *innerConstruction = nullptr;
    for (const auto &e : laterFn->constructions)
      if (e.target != nullptr && e.target->name == "InnerM")
        innerConstruction = &e;
    if (!expect(innerConstruction != nullptr))
      return false;
    const auto vecV = *innerConstruction->fields[0].child;
    ok &= expect(childObligationCount(later.results,
                                      "build_outer_fail_later", vecV) == 1);
    const auto *vecAnchored =
        childObligationFor(later.results, "build_outer_fail_later", vecV);
    if (expect(vecAnchored != nullptr))
      ok &= expect(!vecAnchored->active);
  }
  // Zero parent publication of the failed Outer.
  ok &= expect(graphRecordCount(later.results, "build_outer_fail_later",
                                *f.desc("OuterFail")) == 0);

  const auto innerFails = run("function build_inner_fails() -> Float64\n"
                              "  OuterFail2(x = 1.0, inner = InnerM(v = make_vector2()))\n"
                              "  Float64 r\n"
                              "  r = 1.0\n"
                              "  r\n"
                              "end\n",
                              f);
  // make_vector2 is unknown: the Inner construction fails; Outer never
  // activates the field; only the earlier Outer prefix is cleaned.
  ok &= expect(innerFails.parsed.complete());
  const SourceNominalConstructionExecution *innerFailsExec = nullptr;
  for (const auto &fn2 : innerFails.results.functions)
    for (const auto &e : fn2.constructions)
      if (e.target != nullptr && e.target->name == "OuterFail2")
        innerFailsExec = &e;
  if (!expect(innerFailsExec != nullptr))
    return false;
  ok &= expect(!innerFailsExec->stagedComplete);
  ok &= expect(innerFailsExec->state->phase ==
               AggregateConstructionPhase::CleanedFailed);
  if (!expect(innerFailsExec->fields.size() == 2))
    return false;
  ok &= expect(innerFailsExec->fields[0].activated);
  ok &= expect(!innerFailsExec->fields[1].activated);
  ok &= expect(!innerFailsExec->publication.published);
  return ok;
}

// STRUCT-V0-RHS-ORDER-01: declaration-order trace — RHS(field 0) ->
// activation 0 -> RHS(field 1) -> activation 1 (Move field first, then
// an ordinary literal field).
bool declarationOrderTrace() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build_order() -> Float64\n"
                     "  q = OuterFail(inner = InnerM(v = make_vector()), x = 1.0)\n"
                     "  Float64 r\n"
                     "  r = 1.0\n"
                     "  r\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build_order");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  const SourceNominalConstructionExecution *execution = nullptr;
  for (const auto &e : fn->constructions)
    if (e.target != nullptr && e.target->name == "OuterFail")
      execution = &e;
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(execution->stagedComplete);
  ok &= expect(execution->publication.published);
  if (!expect(execution->fields.size() == 2))
    return false;
  ok &= expect(execution->fields[0].name == "inner");
  ok &= expect(execution->fields[0].mode == AssignmentMode::Move);
  ok &= expect(execution->fields[0].activated);
  ok &= expect(execution->fields[1].name == "x");
  ok &= expect(execution->fields[1].mode == AssignmentMode::Copy);
  ok &= expect(execution->fields[1].activated);
  // The nested construction inside field 0 completed BEFORE field 1 ran.
  ok &= expect(fn->constructions.size() == 2);
  return ok;
}

// STRUCT-V0-RHS-DIVERGE-01: a diverging later RHS cleans the already
// activated prefix through the frozen failure path; no publication; no
// resurrection.
bool divergenceCleansPrefix() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build_diverge() -> Float64\n"
                     "  Float64 x1\n"
                     "  x1 = 1.0\n"
                     "  Position(x = x1, y = diverge())\n"
                     "  x1\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build_diverge");
  if (!expect(fn != nullptr))
    return false;
  const auto *execution = firstExecution(p.results, "build_diverge");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(!execution->stagedComplete);
  ok &= expect(!execution->publication.published);
  ok &= expect(execution->state.has_value());
  ok &= expect(execution->state->phase ==
               AggregateConstructionPhase::CleanedFailed);
  if (!expect(execution->fields.size() == 2))
    return false;
  // RHS(field 0) was evaluated AND activated before RHS(field 1)
  // diverged — otherwise nothing could have been cleaned.
  ok &= expect(execution->fields[0].activated);
  ok &= expect(execution->fields[0].mode == AssignmentMode::Copy);
  ok &= expect(!execution->fields[1].activated);
  ok &= expect(execution->fields[1].failure.find("did not produce") !=
               std::string::npos);
  // The Copy source was never resurrected or consumed.
  const auto *x1 = binding(p.results, "build_diverge", "x1");
  if (expect(x1 != nullptr)) {
    ok &= expect(x1->init == InitState::Initialized);
    ok &= expect(x1->value == execution->fields[0].sourceValue);
  }
  // The divergence propagated to the function result.
  bool sawDivergence = false;
  for (const auto &observation : fn->observations)
    if (observation.origin == SourceResultOrigin::ProvenDivergence)
      sawDivergence = true;
  ok &= expect(sawDivergence);
  return ok;
}

// STRUCT-V0-RHS-TYPE-01: a supported ordinary expression with the wrong
// field type fails through type authority with zero mutation.
bool typeMismatchRejects() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build_bad() -> Float64\n"
                     "  Position(x = make_vector(), y = 1.0)\n"
                     "  Float64 r\n"
                     "  r = 1.0\n"
                     "  r\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *execution = firstExecution(p.results, "build_bad");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(!execution->stagedComplete);
  ok &= expect(!execution->publication.published);
  ok &= expect(execution->fields.size() == 1);
  ok &= expect(!execution->fields[0].activated);
  ok &= expect(execution->fields[0].failure.find("does not match") !=
               std::string::npos);
  ok &= expect(execution->state.has_value());
  ok &= expect(execution->state->activations.empty()); // zero mutation
  ok &= expect(countResultDiagnostics(
             p.results, SourceDiagnosticKind::AssignmentTypeMismatch) == 1);
  return ok;
}

// STRUCT-V0-RHS-FIREWALL-01: synthetic temporary BindingIds never enter
// lexical declarations, named frame bindings, or name resolution — for
// literal, call, and nested RHS alike.
bool syntheticCarrierFirewall() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build_firewall() -> Float64\n"
                     "  q = Outer(inner = Inner(x = make_x()))\n"
                     "  Float64 r\n"
                     "  r = 1.0\n"
                     "  r\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build_firewall");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  if (!expect(fn->constructions.size() == 2))
    return false;
  for (const auto &execution : fn->constructions) {
    ok &= expect(execution.publication.temporaryCarrier.has_value());
    const auto carrier = *execution.publication.temporaryCarrier;
    ok &= expect(p.lexical.findDeclarationForBinding(carrier) == nullptr);
    for (const auto &b : fn->finalBindings)
      ok &= expect(b.binding != carrier);
    ok &= expect(carrier.value() != execution.staging.value());
  }
  return ok;
}

// D1: nominal self-assignment closes the same type-decided assignment law
// already used by builtins. Copy Struct self-assignment creates a fresh whole
// aggregate; owned Move Struct self-assignment preserves SAME-V and its cleanup
// carrier; a caller-retained Move Struct remains borrowed and cannot self-move.
bool nominalSelfAssignmentAuthority() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto copy = run(
      "function copy_self() -> Position\n"
      "  p = Position(x = 1.0, y = 2.0)\n"
      "  p = p\n"
      "  p\n"
      "end\n",
      f);
  ok &= expect(copy.parsed.complete());
  const auto *copyFn = function(copy.results, "copy_self");
  const auto *copyExec = firstExecution(copy.results, "copy_self");
  const auto *copyBinding = binding(copy.results, "copy_self", "p");
  if (!expect(copyFn != nullptr) || !expect(copyExec != nullptr) ||
      !expect(copyBinding != nullptr))
    return false;
  ok &= expect(copyFn->diagnostics.empty());
  ok &= expect(copyBinding->init == InitState::Initialized);
  ok &= expect(copyBinding->value.has_value());
  ok &= expect(copyBinding->value != copyExec->publication.parentValue);
  ok &= expect(graphRecordCount(copy.results, "copy_self",
                                *f.desc("Position")) == 4);
  ok &= expect(copyFn->observations.size() == 1);
  if (copyFn->observations.size() == 1) {
    const auto &tail = copyFn->observations.front();
    ok &= expect(tail.carrierTransfer ==
                 SourceResultObservation::CarrierTransfer::Copy);
    ok &= expect(tail.concreteValue.has_value());
    ok &= expect(tail.concreteValue != copyBinding->value);
  }

  const auto owned = run(
      "function owned_move_self(consuming M value) -> Unit\n"
      "  value = value\n"
      "  ()\n"
      "end\n",
      f);
  ok &= expect(owned.parsed.complete());
  const auto *ownedFn = function(owned.results, "owned_move_self");
  const auto *ownedBinding =
      binding(owned.results, "owned_move_self", "value");
  if (!expect(ownedFn != nullptr) || !expect(ownedBinding != nullptr))
    return false;
  const auto ownedParameterRoot = parameterRootValue(*ownedFn, 0);
  ok &= expect(ownedFn->diagnostics.empty());
  ok &= expect(ownedParameterRoot.has_value());
  ok &= expect(ownedBinding->init == InitState::Initialized);
  ok &= expect(ownedBinding->value == ownedParameterRoot);
  ok &= expect(ownedBinding->ownsActiveCleanup);
  ok &= expect(ownedFn->activeCleanupCount == 1);
  ok &= expect(ownedFn->retiredCleanupCount == 0);
  ok &= expect(graphRecordCount(owned.results, "owned_move_self",
                                *f.desc("M")) == 1);

  const auto borrowed = run(
      "function borrowed_move_self(M value) -> Unit\n"
      "  value = value\n"
      "  ()\n"
      "end\n",
      f);
  ok &= expect(borrowed.parsed.complete());
  const auto *borrowedFn = function(borrowed.results, "borrowed_move_self");
  const auto *borrowedBinding =
      binding(borrowed.results, "borrowed_move_self", "value");
  if (!expect(borrowedFn != nullptr) || !expect(borrowedBinding != nullptr))
    return false;
  const auto borrowedParameterRoot = parameterRootValue(*borrowedFn, 0);
  ok &= expect(hasDiagnostic(*borrowedFn,
                             SourceDiagnosticKind::AssignmentTransferUnavailable));
  ok &= expect(borrowedParameterRoot.has_value());
  ok &= expect(borrowedBinding->init == InitState::Initialized);
  ok &= expect(borrowedBinding->value == borrowedParameterRoot);
  ok &= expect(!borrowedBinding->ownsActiveCleanup);
  ok &= expect(!borrowedBinding->lastMovedValue.has_value());
  ok &= expect(borrowedFn->activeCleanupCount == 0);
  ok &= expect(borrowedFn->retiredCleanupCount == 0);
  ok &= expect(graphRecordCount(borrowed.results, "borrowed_move_self",
                                *f.desc("M")) == 1);

  return ok;
}

// STRUCT-V0-RHS-ASSIGN-01: the ENTIRE construction — every field
// expression and publication — completes before the destination is
// resolved or mutated.
bool rhsFirstAssignmentPreserved() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto p = run("function build_assign() -> Position\n"
                     "  Float64 x1\n"
                     "  x1 = 1.0\n"
                     "  p = Position(x = 1.0, y = x1 + 1.0)\n"
                     "  q = M(v = make_vector())\n"
                     "  p\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *fn = function(p.results, "build_assign");
  if (!expect(fn != nullptr))
    return false;
  ok &= expect(fn->diagnostics.empty());
  if (!expect(fn->constructions.size() == 2))
    return false;
  const auto &copyExec = fn->constructions[0];
  const auto &moveExec = fn->constructions[1];
  ok &= expect(copyExec.publication.published);
  ok &= expect(moveExec.publication.published);
  // Copy assignment: p received a fresh aggregate; the published
  // temporary stays distinct.
  const auto *pBinding = binding(p.results, "build_assign", "p");
  if (!expect(pBinding != nullptr))
    return false;
  ok &= expect(pBinding->init == InitState::Initialized);
  ok &= expect(pBinding->value != copyExec.publication.parentValue);
  // Move assignment: q owns the SAME parent V.
  const auto *qBinding = binding(p.results, "build_assign", "q");
  if (!expect(qBinding != nullptr))
    return false;
  ok &= expect(qBinding->value == moveExec.publication.parentValue);
  return ok;
}

} // namespace

int main() {
  bool ok = true;
  ok &= bindingRhsRegression();
  ok &= literalRhs();
  ok &= binaryRhs();
  ok &= copyCallResultRhs();
  ok &= moveCallResultRhs();
  ok &= borrowedSameValueRhs();
  ok &= borrowedViewRhsFailsClosed();
  ok &= nestedCopyRhs();
  ok &= nestedMoveRhs();
  ok &= nestedFailureCleanup();
  ok &= declarationOrderTrace();
  ok &= divergenceCleansPrefix();
  ok &= typeMismatchRejects();
  ok &= syntheticCarrierFirewall();
  ok &= nominalSelfAssignmentAuthority();
  ok &= rhsFirstAssignmentPreserved();

  if (!ok || failureCount != 0) {
    std::cerr << "STRUCT_V0_S1_FAIL assertions=" << assertionCount
              << " failures=" << failureCount << "\n";
    return 1;
  }
  std::cout << "STRUCT_V0_S1_PASS assertions=" << assertionCount << "\n";
  return 0;
}
