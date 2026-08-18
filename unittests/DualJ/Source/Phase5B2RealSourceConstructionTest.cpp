// DualJ Struct Phase 5B.2 — real source-construction evaluator
// integration tests (the frozen construction semantics drive the
// evaluator; no external plan authority).
//
// The REAL production pipeline (parse -> lexical -> type formation ->
// construction resolution -> flow -> result producer) executes actual
// .duj construction expressionB sinding-source RHS under frozen
// Model A order, Copy/Move by authoritative field TypeSemantics,
// evaluator-owned staging, frozen failure cleanup, and the shared
// zero-clause classification.

#include "DualJ/Semantics/PublicContract.h"
#include "DualJ/Source/SourceCallableContractFormation.h"
#include "DualJ/Source/SourceNominalConstruction.h"
#include "DualJ/Source/SourceProgramTypeContext.h"
#include "DualJ/Source/SourceResultProducer.h"
#include "DualJ/Source/SourceStructConstructionIntegration.h"

#include <iostream>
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
    std::cerr << "failed phase5b2 assertion at " << location.line() << "\n";
  }
  return condition;
}

// P5B2-FIREWALL-01: no external construction-plan production API.
// The plan-driven prototype lives only in dualj::source::detail, and
// no public result/flow entry accepts a plan-shaped argument.
template <typename A, typename P, typename L, typename C>
concept HasPlanInputResultEntry = requires(
    A &a, P &p, L &l, C &c,
    dualj::source::detail::SourceStructConstructionIntent &intent) {
  analyzeDualJSourceResults(p, l, a, intent);
};
static_assert(!HasPlanInputResultEntry<
              SourceSemanticAuthorities, SourceParseResult,
              SourceLexicalResolutionResult, SourceProgramTypeContext>);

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

struct S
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
  static const std::vector<FunctionResultValueType> intArgs{
      FunctionResultValueType::mvm(MvmTypeKind::Float64)};
  static const std::vector<SourceKnownCallable> callables{
      {"make_vector", noArgs,
       SourceExternalResultSemantic::normal(
           FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64),
           FunctionResultOwnership::Owned,
           SourceExternalRelationKind::SemanticallyIndependent, std::nullopt,
           SourceExternalOwnedTransferKind::Move)},
      {"zero_f", noArgs,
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

[[nodiscard]] const SourceNominalConstructionExecution *
firstExecution(const SourceProgramResultAnalysis &results,
               std::string_view function) {
  for (const auto &fn : results.functions)
    if (fn.name == function)
      for (const auto &execution : fn.constructions)
        return &execution;
  return nullptr;
}

// P5B2-SRC-01/02/03 + COPY-01/03/04: real source construction reaches
// the evaluator; target/FieldIds come from the frozen resolution; Copy
// of a readable local preserves the source ValueInstance and mints a
// fresh child.
bool realCopyConstruction() {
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
  ok &= expect(p.constructions.constructions.size() == 1);
  ok &= expect(p.constructions.constructions[0].valid);
  const auto *execution = firstExecution(p.results, "build_pos");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(execution->supported);
  ok &= expect(execution->stagedComplete);
  ok &= expect(execution->target == f.desc("Position"));
  ok &= expect(execution->state.has_value());
  ok &= expect(execution->state->activations.size() == 2);
  if (!expect(execution->fields.size() == 2))
    return false;
  const auto &x = execution->fields[0];
  const auto &y = execution->fields[1];
  ok &= expect(x.mode == AssignmentMode::Copy);
  ok &= expect(y.mode == AssignmentMode::Copy);
  ok &= expect(x.activated && y.activated);
  ok &= expect(x.field == f.desc("Position")->fields[0].id);
  ok &= expect(y.field == f.desc("Position")->fields[1].id);
  if (!expect(x.sourceValue.has_value()) || !expect(y.sourceValue.has_value()))
    return false;
  // COPY-03: the sources are preserved (final bindings unchanged).
  const auto *x1 = [&]() -> const SourceBindingStateSnapshot * {
    for (const auto &fn : p.results.functions)
      if (fn.name == "build_pos")
        for (const auto &b : fn.finalBindings)
          if (b.name == "x1")
            return &b;
    return nullptr;
  }();
  if (!expect(x1 != nullptr))
    return false;
  ok &= expect(x1->init == InitState::Initialized);
  ok &= expect(x1->value == x.sourceValue);
  // COPY-04: fresh children, never the source.
  ok &= expect(x.child.has_value());
  ok &= expect(x.child != x.sourceValue);
  ok &= expect(y.child != y.sourceValue);
  ok &= expect(x.child != y.child);
  return ok;
}

// P5B2-COPY-02: a Borrowed readable source (retained parameter under
// the frozen default Read) is a legal Copy source.
bool borrowedReadableCopySucceeds() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function build_borrowed(Float64 p, Float64 q) -> Float64\n"
                     "  Position(x = p, y = q)\n"
                     "  p\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *execution = firstExecution(p.results, "build_borrowed");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(execution->supported);
  ok &= expect(execution->stagedComplete);
  ok &= expect(execution->fields.size() == 2);
  ok &= expect(execution->fields[0].mode == AssignmentMode::Copy);
  ok &= expect(execution->fields[0].activated);
  ok &= expect(execution->fields[1].activated);
  return ok;
}

// P5B2-MOVE-01/02/03: an Owned Move source succeeds; the EXACT same
// runtime ValueInstance becomes the child; the source binding becomes
// the real frozen MovedFrom encoding.
bool realMoveConstruction() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function build_m() -> Float64\n"
                     "  VectorFloat64 m1\n"
                     "  m1 = make_vector()\n"
                     "  M(v = m1)\n"
                     "  Float64 r\n"
                     "  r = 1.0\n"
                     "  r\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *execution = firstExecution(p.results, "build_m");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(execution->supported);
  ok &= expect(execution->stagedComplete);
  ok &= expect(execution->fields.size() == 1);
  const auto &v = execution->fields[0];
  ok &= expect(v.mode == AssignmentMode::Move);
  ok &= expect(v.activated);
  if (!expect(v.sourceValue.has_value()) || !expect(v.child.has_value()))
    return false;
  // MOVE-02: the exact same runtime ValueInstance becomes the child.
  ok &= expect(v.child == v.sourceValue);
  // MOVE-03: the real MovedFrom encoding on the runtime source.
  const auto *m1 = [&]() -> const SourceBindingStateSnapshot * {
    for (const auto &fn : p.results.functions)
      if (fn.name == "build_m")
        for (const auto &b : fn.finalBindings)
          if (b.name == "m1")
            return &b;
    return nullptr;
  }();
  if (!expect(m1 != nullptr))
    return false;
  ok &= expect(m1->init == InitState::Uninitialized);
  ok &= expect(m1->uninitializedCause == UninitializedCause::MovedFrom);
  ok &= expect(m1->lastMovedValue == v.child);
  return ok;
}

// P5B2-MOVE-04: a Borrowed Move source rejects (caller-retained Read
// derives moveOut == false); the flow's canonical diagnostic appears
// exactly once and the source stays unchanged.
bool borrowedMoveRejects() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function build_m_reject(VectorFloat64 p) -> Float64\n"
                     "  M(v = p)\n"
                     "  Float64 r\n"
                     "  r = 1.0\n"
                     "  r\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *execution = firstExecution(p.results, "build_m_reject");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(!execution->stagedComplete);
  ok &= expect(execution->fields.size() == 1);
  ok &= expect(!execution->fields[0].activated);
  ok &= expect(execution->fields[0].failure.find("Move kernel") !=
               std::string::npos);
  const auto *pBinding = [&]() -> const SourceBindingStateSnapshot * {
    for (const auto &fn : p.results.functions)
      if (fn.name == "build_m_reject")
        for (const auto &b : fn.finalBindings)
          if (b.name == "p")
            return &b;
    return nullptr;
  }();
  if (!expect(pBinding != nullptr))
    return false;
  ok &= expect(pBinding->init == InitState::Initialized); // unchanged
  ok &= expect(countResultDiagnostics(
             p.results, SourceDiagnosticKind::OwnershipTransferUnavailable) ==
             1);
  return ok;
}

// P5B2-CURRENT-01: an overwritten binding uses the CURRENT frame V,
// never the stale registry-live earlier V.
bool currentFrameValueWins() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function build_current() -> Float64\n"
                     "  Float64 c\n"
                     "  c = 1.0\n"
                     "  c = 2.0\n"
                     "  Position(x = c, y = c)\n"
                     "  c\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  const auto *execution = firstExecution(p.results, "build_current");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(execution->stagedComplete);
  if (!expect(execution->fields[0].sourceValue.has_value()))
    return false;
  const auto *c = [&]() -> const SourceBindingStateSnapshot * {
    for (const auto &fn : p.results.functions)
      if (fn.name == "build_current")
        for (const auto &b : fn.finalBindings)
          if (b.name == "c")
            return &b;
    return nullptr;
  }();
  if (!expect(c != nullptr))
    return false;
  ok &= expect(execution->fields[0].sourceValue == c->value); // current
  ok &= expect(execution->fields[1].sourceValue == c->value);
  ok &= expect(execution->fields[0].child != c->value);
  return ok;
}

// P5B2-ORDER-01 + P5B2-FAIL-01: Model A interleaving is observable —
// clause 1 Moves the source (MovedFrom), so clause 2 reading the same
// binding fails at its own point; the frozen failure path then cleans
// the first activated field (reverse exactly-once).
bool interleavedOrderAndFailureCleanup() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function build_order() -> Float64\n"
                     "  VectorFloat64 c\n"
                     "  c = make_vector()\n"
                     "  VV(v1 = c, v2 = c)\n"
                     "  Float64 r\n"
                     "  r = 1.0\n"
                     "  r\n"
                     "end\n",
                     f);
  ok &= expect(p.parsed.complete());
  // The flow saw clause 2 use the moved-from source (interleaved
  // order, not evaluate-all-first).
  bool sawUseAfterMove = false;
  for (const auto &fn : p.results.controlFlow.functions)
    for (const auto &d : fn.diagnostics)
      if (d.kind == SourceControlFlowDiagnosticKind::UseAfterMove)
        sawUseAfterMove = true;
  ok &= expect(sawUseAfterMove);
  const auto *execution = firstExecution(p.results, "build_order");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(!execution->stagedComplete);
  if (!expect(execution->fields.size() == 2))
    return false;
  ok &= expect(execution->fields[0].activated); // first field activated
  ok &= expect(execution->fields[0].mode == AssignmentMode::Move);
  ok &= expect(!execution->fields[1].activated); // second failed
  ok &= expect(execution->fields[1].failure.find("not Initialized") !=
               std::string::npos);
  // FAIL-01: the frozen failure path cleaned the first activation —
  // the construction state is CleanedFailed and the rehomed cleanup
  // obligation was retired exactly once.
  ok &= expect(execution->state.has_value());
  ok &= expect(execution->state->phase ==
               AggregateConstructionPhase::CleanedFailed);
  ok &= expect(execution->state->activations.size() == 1);
  return ok;
}

// P5B2-UNSUPPORTED-01/02 + DIAG-01, updated by the Struct v0 Closure
// Gate (S1 authorization): the construction RHS domain is now the
// ORDINARY expression domain — literal and call-result initializers
// evaluate through the SAME generic lane as Binding RHS, and a
// wrong-typed ordinary expression fails through type authority with
// zero mutation. No ConstructionEvaluationUnavailable remains for
// these categories.
bool categoryRhsEvaluatesThroughTheGenericLane() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto literal = run("function build_lit() -> Float64\n"
                           "  Float64 l1\n"
                           "  l1 = 1.0\n"
                           "  Position(x = 2.0, y = l1)\n"
                           "  l1\n"
                           "end\n",
                           f);
  ok &= expect(literal.parsed.complete());
  const auto *litExec = firstExecution(literal.results, "build_lit");
  if (!expect(litExec != nullptr))
    return false;
  ok &= expect(litExec->stagedComplete);
  ok &= expect(litExec->fields.size() == 2);
  ok &= expect(litExec->fields[0].supported);
  ok &= expect(litExec->fields[0].activated);
  ok &= expect(litExec->fields[0].mode == AssignmentMode::Copy);
  ok &= expect(litExec->fields[1].activated);
  ok &= expect(countResultDiagnostics(
             literal.results,
             SourceDiagnosticKind::ConstructionEvaluationUnavailable) == 0);

  const auto call = run("function build_call() -> Float64\n"
                        "  Float64 l1\n"
                        "  l1 = 1.0\n"
                        "  Position(x = zero_f(), y = l1)\n"
                        "  l1\n"
                        "end\n",
                        f);
  ok &= expect(call.parsed.complete());
  const auto *callExec = firstExecution(call.results, "build_call");
  if (!expect(callExec != nullptr))
    return false;
  ok &= expect(callExec->stagedComplete);
  ok &= expect(callExec->fields.size() == 2);
  ok &= expect(callExec->fields[0].activated);
  ok &= expect(callExec->fields[0].mode == AssignmentMode::Copy);
  ok &= expect(callExec->fields[1].activated);
  ok &= expect(countResultDiagnostics(
             call.results,
             SourceDiagnosticKind::ConstructionEvaluationUnavailable) == 0);

  // Wrong-typed ordinary expression: rejected through type authority
  // with zero activation mutation; the flow's canonical type-mismatch
  // diagnostic appears exactly once.
  const auto bad = run("function build_bad() -> Float64\n"
                       "  Float64 l1\n"
                       "  l1 = 1.0\n"
                       "  Position(x = make_vector(), y = l1)\n"
                       "  l1\n"
                       "end\n",
                       f);
  ok &= expect(bad.parsed.complete());
  const auto *badExec = firstExecution(bad.results, "build_bad");
  if (!expect(badExec != nullptr))
    return false;
  ok &= expect(!badExec->stagedComplete);
  ok &= expect(badExec->fields.size() == 1);
  ok &= expect(!badExec->fields[0].activated);
  ok &= expect(badExec->state.has_value());
  ok &= expect(badExec->state->activations.empty()); // zero mutation
  ok &= expect(countResultDiagnostics(
             bad.results, SourceDiagnosticKind::AssignmentTypeMismatch) == 1);
  return ok;
}

// P5B2-ZERO-01/02/03 + DIAG-02: the shared zero-clause classification
// drives the evaluator; the ambiguity diagnostic appears exactly once
// and never reaches the evaluator.
bool zeroClauseDrivesEvaluator() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  // ZERO-01: nominal-only S() -> real zero-field construction,
  // staged-complete.
  const auto nominal = run("function build_s() -> Float64\n"
                           "  S()\n"
                           "  Float64 r\n"
                           "  r = 1.0\n"
                           "  r\n"
                           "end\n",
                           f);
  ok &= expect(nominal.parsed.complete());
  const auto *zeroExec = firstExecution(nominal.results, "build_s");
  if (!expect(zeroExec != nullptr))
    return false;
  ok &= expect(zeroExec->zeroFieldForm);
  ok &= expect(zeroExec->supported);
  ok &= expect(zeroExec->stagedComplete);
  ok &= expect(zeroExec->fields.empty());

  // ZERO-02: callable-only S() -> ordinary call, no construction
  // execution record.
  const auto callable = run("function use_it() -> Unit\n"
                            "end\n"
                            "\n"
                            "function build_c() -> Float64\n"
                            "  use_it()\n"
                            "  Float64 r\n"
                            "  r = 1.0\n"
                            "  r\n"
                            "end\n",
                            f);
  ok &= expect(callable.parsed.complete());
  ok &= expect(firstExecution(callable.results, "build_c") == nullptr);

  // ZERO-03 + DIAG-02: ambiguous S() never reaches the evaluator; the
  // ambiguity diagnostic appears exactly once.
  const auto ambiguous = run("function S() -> Unit\n"
                             "end\n"
                             "\n"
                             "function build_a() -> Float64\n"
                             "  S()\n"
                             "  Float64 r\n"
                             "  r = 1.0\n"
                             "  r\n"
                             "end\n",
                             f);
  ok &= expect(ambiguous.parsed.complete());
  ok &= expect(firstExecution(ambiguous.results, "build_a") == nullptr);
  ok &= expect(countResultDiagnostics(
             ambiguous.results,
             SourceDiagnosticKind::AmbiguousCallConstructionHead) == 1);
  return ok;
}

// P5B2-FIREWALL-02: the PRODUCTION formation path (the pipeline that
// owns the type context) supplies the authoritative construction
// resolution — the resulting program analysis carries the real
// construction executions and no stale unknown-callable.
bool formationPipelineSuppliesResolution() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto formation = analyzeDualJSourceProgram(
      "struct Position\n"
      "  Float64 x\n"
      "  Float64 y\n"
      "end\n"
      "\n"
      "function build_pos(Float64 x1, Float64 x2) -> Float64\n"
      "  Position(x = x1, y = x2)\n"
      "  x1\n"
      "end\n",
      makeAuthorities());
  const auto *execution = firstExecution(formation.program, "build_pos");
  if (!expect(execution != nullptr))
    return false;
  ok &= expect(execution->stagedComplete);
  ok &= expect(execution->fields.size() == 2);
  ok &= expect(countResultDiagnostics(formation.program,
                                      SourceDiagnosticKind::UnknownCallable) ==
              0);
  return ok;
}

} // namespace

int main() {
  bool ok = true;
  ok &= realCopyConstruction();
  ok &= borrowedReadableCopySucceeds();
  ok &= realMoveConstruction();
  ok &= borrowedMoveRejects();
  ok &= currentFrameValueWins();
  ok &= interleavedOrderAndFailureCleanup();
  ok &= categoryRhsEvaluatesThroughTheGenericLane();
  ok &= zeroClauseDrivesEvaluator();
  ok &= formationPipelineSuppliesResolution();

  if (!ok || failureCount != 0) {
    std::cerr << "PHASE5B2_REAL_SOURCE_CONSTRUCTION_FAIL assertions="
              << assertionCount << " failures=" << failureCount << "\n";
    return 1;
  }
  std::cout << "PHASE5B2_REAL_SOURCE_CONSTRUCTION_PASS assertions="
            << assertionCount << "\n";
  return 0;
}
