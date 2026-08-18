// DualJ Struct Phase 5B.1-A — zero-clause downstream authority
// closure tests (the frozen classification is authoritative over ALL
// downstream call semantics).
//
// The REAL production pipeline (parse -> lexical -> nominal formation
// -> construction resolution -> control-flow analysis -> result
// production) is driven end-to-end: a Call-shaped S() classified as
// zero-field construction or ambiguous must fail closed as
// construction-unavailable/ambiguous and must NEVER enter ordinary
// call flow/results, must never mint, and must never emit a stale
// unresolved/unknown-call diagnostic. Callable-only and
// neither-resolves behavior stays exactly as before.

#include "DualJ/Semantics/PublicContract.h"
#include "DualJ/Source/SourceNominalConstruction.h"
#include "DualJ/Source/SourceProgramTypeContext.h"
#include "DualJ/Source/SourceResultProducer.h"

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
    std::cerr << "failed phase5b1a assertion at " << location.line() << "\n";
  }
  return condition;
}

constexpr std::string_view kStructSource = R"duj(struct S
end

struct T
  Float64 c
end

struct U
  Float64 x_1
end
)duj";

struct Fixture {
  std::unique_ptr<SourceProgramTypeContext> context =
      std::make_unique<SourceProgramTypeContext>();

  Fixture() { context->formNominalTypes(parseDualJSource(kStructSource)); }
};

[[nodiscard]] SourceSemanticAuthorities makeAuthorities(
    std::span<const std::pair<CallableSymbolId, CanonicalCallableContract>>
        internal = {}) {
  static const std::vector<SourceKnownCallable> callables{};
  static const ConservativeSourceDiscardabilityAuthority discardability;
  static const ConservativeSourceIterationAuthority iteration;
  return SourceSemanticAuthorities{callables, discardability, iteration, {},
                                   internal};
}

// A minimal internal contract: unit result, no parameters.
[[nodiscard]] CanonicalCallableContract makeUnitContract() {
  return CanonicalCallableContract{
      std::vector<FunctionResultValueType>{},
      FunctionResultValueType::unit(),
      std::vector<ParameterContract>{},
      ResultContract{ResultOwnership::Owned,
                     ResultRelation::semanticallyIndependent()},
      {}, {}, {},
      ObservableSemantics{IoPermission::NoIO, PanicPermission::NoPanic,
                          NumericContract::Strict},
      CallableCompletion::NormalOnly, std::nullopt};
}

struct Pipeline {
  SourceParseResult parsed;
  SourceLexicalResolutionResult lexical;
  SourceNominalConstructionResolution constructions;
  SourceProgramResultAnalysis results;
};

[[nodiscard]] Pipeline
run(std::string_view source, const Fixture &f,
    const SourceSemanticAuthorities &authorities) {
  Pipeline p;
  p.parsed = parseDualJSource(source);
  p.lexical = resolveSourceSyntaxLexically(p.parsed);
  p.constructions =
      resolveSourceNominalConstructions(p.parsed, p.lexical, *f.context);
  SourceLexicalResolutionResult lexicalCopy = p.lexical;
  p.results =
      analyzeDualJSourceResults(p.parsed, std::move(lexicalCopy), authorities,
                                &p.constructions, *f.context);
  return p;
}

[[nodiscard]] bool hasFlowDiagnostic(
    const SourceProgramResultAnalysis &results,
    SourceControlFlowDiagnosticKind kind) {
  for (const auto &function : results.controlFlow.functions)
    for (const auto &d : function.diagnostics)
      if (d.kind == kind)
        return true;
  return false;
}

[[nodiscard]] bool hasResultDiagnostic(const SourceProgramResultAnalysis &results,
                                       SourceDiagnosticKind kind) {
  for (const auto &function : results.functions)
    for (const auto &d : function.diagnostics)
      if (d.kind == kind)
        return true;
  for (const auto &d : results.programDiagnostics)
    if (d.kind == kind)
      return true;
  return false;
}

// P5B1A-ZERO-01 (Phase 5B.2 behavior): nominal-only S() -> zero-field
// construction classified authoritatively; flow/result enter the REAL
// zero-field construction path (staged-complete, since 5B.2), NOT a
// call, with NO stale unresolved/unknown-call diagnostic anywhere.
bool nominalOnlyZeroFieldClosure() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function build_s(Float64 x) -> Float64\n"
                     "  x = 1.0\n"
                     "  S()\n"
                     "  x\n"
                     "end\n",
                     f, makeAuthorities());
  ok &= expect(p.parsed.complete());
  // Lexical layer: no stale unresolved-callee diagnostic exists at all.
  ok &= expect(p.lexical.diagnostics.empty());
  // One zero-field construction, classified authoritatively.
  if (!expect(p.constructions.constructions.size() == 1))
    return false;
  ok &= expect(p.constructions.constructions[0].valid);
  ok &= expect(p.constructions.constructions[0].zeroFieldForm);
  ok &= expect(p.constructions.classifyCallLike(
                   *p.constructions.constructions[0].syntax) ==
               SourceCallLikeClassification::ZeroFieldConstruction);
  // Flow: the real construction flow model — supported, NOT a call,
  // no longer globally unavailable.
  ok &= expect(!hasFlowDiagnostic(
      p.results,
      SourceControlFlowDiagnosticKind::ConstructionEvaluationUnavailable));
  ok &= expect(!hasFlowDiagnostic(p.results,
                                  SourceControlFlowDiagnosticKind::UnknownCallable));
  // Results: the real zero-field execution record, staged-complete;
  // NOT a call, NOT unknown-callable.
  bool sawStaged = false;
  for (const auto &fn : p.results.functions)
    for (const auto &execution : fn.constructions) {
      if (!execution.zeroFieldForm)
        continue;
      sawStaged = true;
      ok &= expect(execution.supported);
      ok &= expect(execution.stagedComplete);
      ok &= expect(execution.fields.empty());
      ok &= expect(execution.state.has_value());
      ok &= expect(execution.target == f.context->findNominalType("S"));
    }
  ok &= expect(sawStaged);
  ok &= expect(!hasResultDiagnostic(
      p.results, SourceDiagnosticKind::ConstructionEvaluationUnavailable));
  ok &= expect(
      !hasResultDiagnostic(p.results, SourceDiagnosticKind::UnknownCallable));
  return ok;
}

// P5B1A-ZERO-02: callable-only S() -> ordinary Call, behavior
// unchanged (with an internal contract the call analyzes cleanly).
bool callableOnlyBehaviorUnchanged() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  auto parsed = parseDualJSource("function use_it() -> Unit\n"
                                 "end\n"
                                 "\n"
                                 "function build_s() -> Unit\n"
                                 "  use_it()\n"
                                 "end\n");
  ok &= expect(parsed.complete());
  auto lexical = resolveSourceSyntaxLexically(parsed);
  // Internal contract for use_it so the ordinary call resolves.
  CallableSymbolId symbol{0};
  bool foundSymbol = false;
  for (const auto &callable : lexical.callables) {
    if (callable.name != "use_it" || !callable.declaration.has_value())
      continue;
    if (const auto *declaration = lexical.findDeclaration(*callable.declaration))
      if (declaration->symbol.has_value()) {
        symbol = *declaration->symbol;
        foundSymbol = true;
      }
  }
  ok &= expect(foundSymbol);
  const std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
      internal{{symbol, makeUnitContract()}};
  const auto authorities = makeAuthorities(internal);
  const auto constructions =
      resolveSourceNominalConstructions(parsed, lexical, *f.context);
  ok &= expect(constructions.constructions.empty());
  ok &= expect(constructions.diagnostics.empty());
  SourceLexicalResolutionResult lexicalCopy = lexical;
  const auto results = analyzeDualJSourceResults(
      parsed, std::move(lexicalCopy), authorities, &constructions,
      *f.context);
  // No construction/ambiguity diagnostics anywhere; the call is an
  // ordinary call.
  ok &= expect(!hasFlowDiagnostic(
      results,
      SourceControlFlowDiagnosticKind::ConstructionEvaluationUnavailable));
  ok &= expect(
      !hasResultDiagnostic(results, SourceDiagnosticKind::UnknownCallable));
  return ok;
}

// P5B1A-ZERO-03: callable + nominal S() -> ambiguity dominates: no
// ordinary call semantics, no call capability/result production, no
// construction evaluation.
bool ambiguityDominatesDownstream() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  auto parsed = parseDualJSource("function S() -> Unit\n"
                                 "end\n"
                                 "\n"
                                 "function build_s() -> Unit\n"
                                 "  S()\n"
                                 "end\n");
  ok &= expect(parsed.complete());
  auto lexical = resolveSourceSyntaxLexically(parsed);
  CallableSymbolId symbol{0};
  for (const auto &callable : lexical.callables) {
    if (callable.name != "S" || !callable.declaration.has_value())
      continue;
    if (const auto *declaration = lexical.findDeclaration(*callable.declaration))
      if (declaration->symbol.has_value())
        symbol = *declaration->symbol;
  }
  const std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
      internal{{symbol, makeUnitContract()}};
  const auto authorities = makeAuthorities(internal);
  const auto constructions =
      resolveSourceNominalConstructions(parsed, lexical, *f.context);
  ok &= expect(constructions.constructions.empty());
  ok &= expect(constructions.diagnostics.size() == 1);
  ok &= expect(constructions.diagnostics[0].kind ==
               SourceConstructionFailureKind::AmbiguousHead);
  ok &= expect(constructions.ambiguousCalls.size() == 1);
  SourceLexicalResolutionResult lexicalCopy = lexical;
  const auto results = analyzeDualJSourceResults(
      parsed, std::move(lexicalCopy), authorities, &constructions,
      *f.context);
  // Ambiguity dominates: the ambiguous diagnostic is authoritative,
  // and NO ordinary call semantics ran (no call resolution outcome, no
  // construction evaluation, no unknown-callable either).
  ok &= expect(hasFlowDiagnostic(
      results, SourceControlFlowDiagnosticKind::AmbiguousCallConstructionHead));
  ok &= expect(hasResultDiagnostic(
      results, SourceDiagnosticKind::AmbiguousCallConstructionHead));
  ok &= expect(
      !hasResultDiagnostic(results, SourceDiagnosticKind::UnknownCallable));
  ok &= expect(!hasResultDiagnostic(
      results, SourceDiagnosticKind::ConstructionEvaluationUnavailable));
  return ok;
}

// P5B1A-ZERO-04: neither resolves -> existing unresolved-call behavior
// unchanged.
bool neitherResolvesKeepsCallBehavior() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function build_q() -> Unit\n"
                     "  Q()\n"
                     "end\n",
                     f, makeAuthorities());
  ok &= expect(p.constructions.constructions.empty());
  ok &= expect(p.constructions.diagnostics.empty());
  ok &= expect(hasFlowDiagnostic(
      p.results, SourceControlFlowDiagnosticKind::UnknownCallable));
  ok &= expect(
      hasResultDiagnostic(p.results, SourceDiagnosticKind::UnknownCallable));
  ok &= expect(!hasResultDiagnostic(
      p.results, SourceDiagnosticKind::ConstructionEvaluationUnavailable));
  ok &= expect(!hasResultDiagnostic(
      p.results, SourceDiagnosticKind::AmbiguousCallConstructionHead));
  return ok;
}

// Nonzero-form regression: S(a = x) stays NominalConstruction and
// fails closed as construction-unavailable-flow; a coexisting callable
// never turns it into a call. Plus the scientific-style identifier
// certificate: field spelling x_1 (the frozen lexer's identifier
// category) resolves as a designator.
bool nonzeroFormRegressionAndIdentifierCertificate() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto p = run("function T() -> Unit\n"
                     "end\n"
                     "\n"
                     "function build_t(Float64 v) -> Float64\n"
                     "  T(c = v)\n"
                     "  v\n"
                     "end\n"
                     "\n"
                     "function build_u(Float64 v) -> Float64\n"
                     "  U(x_1 = v)\n"
                     "  v\n"
                     "end\n",
                     f, makeAuthorities());
  ok &= expect(p.parsed.complete());
  if (!expect(p.constructions.constructions.size() == 2))
    return false;
  const auto &t = p.constructions.constructions[0];
  const auto &u = p.constructions.constructions[1];
  ok &= expect(t.valid);
  ok &= expect(!t.zeroFieldForm);
  ok &= expect(t.target == f.context->findNominalType("T"));
  ok &= expect(t.clauses.size() == 1);
  ok &= expect(t.clauses[0].name == "c");
  ok &= expect(u.valid);
  ok &= expect(u.clauses[0].name == "x_1"); // scientific-style spelling
  ok &= expect(u.clauses[0].field ==
               f.context->findNominalType("U")->fields[0].id);
  // Phase 5B.2: the clause forms run the REAL construction flow model
  // (supported Binding-RHS; no call semantics), even with a callable T
  // present; the executions are staged-complete.
  ok &= expect(!hasFlowDiagnostic(
      p.results,
      SourceControlFlowDiagnosticKind::ConstructionEvaluationUnavailable));
  ok &= expect(!hasFlowDiagnostic(
      p.results, SourceControlFlowDiagnosticKind::UnknownCallable));
  std::size_t stagedCount = 0;
  for (const auto &fn : p.results.functions)
    for (const auto &execution : fn.constructions) {
      if (execution.zeroFieldForm)
        continue;
      ++stagedCount;
      ok &= expect(execution.supported);
      ok &= expect(execution.stagedComplete);
      ok &= expect(execution.fields.size() == 1);
      ok &= expect(execution.fields[0].activated);
    }
  ok &= expect(stagedCount == 2);
  ok &= expect(
      !hasResultDiagnostic(p.results, SourceDiagnosticKind::UnknownCallable));
  return ok;
}

} // namespace

int main() {
  bool ok = true;
  ok &= nominalOnlyZeroFieldClosure();
  ok &= callableOnlyBehaviorUnchanged();
  ok &= ambiguityDominatesDownstream();
  ok &= neitherResolvesKeepsCallBehavior();
  ok &= nonzeroFormRegressionAndIdentifierCertificate();

  if (!ok || failureCount != 0) {
    std::cerr << "PHASE5B1A_ZERO_CLAUSE_AUTHORITY_FAIL assertions="
              << assertionCount << " failures=" << failureCount << "\n";
    return 1;
  }
  std::cout << "PHASE5B1A_ZERO_CLAUSE_AUTHORITY_PASS assertions="
            << assertionCount << "\n";
  return 0;
}
