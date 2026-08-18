// DualJ Struct Phase 5B.1 — nominal-construction source front-end
// tests (the frozen Syntax Gate constitution, implemented).
//
// These tests pin: the surface grammar S(a = expr, b = expr) and S();
// nominal-head resolution against the program type context (no
// external targetType); field-name -> FieldId resolution (no external
// FieldId); completeness validation (every field exactly once,
// declaration order, before ANY evaluation); the zero-clause S()
// disambiguation (callable-only / nominal-only / both / neither); and
// the API-shape firewalls (no plan/target/field authority inputs).
// The resolver is a PURE function of (parse, lexical, type context) —
// there is no evaluator, no mint, no activation here, so front-end
// invalidity is structurally pre-evaluation.

#include "DualJ/Source/SourceNominalConstruction.h"
#include "DualJ/Source/SourceProgramTypeContext.h"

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
    std::cerr << "failed phase5b1 assertion at " << location.line() << "\n";
  }
  return condition;
}

// ---------------------------------------------------------------------
// P5B1-AUTH-01..03 (compile-time): the construction resolver accepts
// NO external authority coordinates — no targetType, no FieldId, no
// statement-position plan. All three shapes fail overload resolution.
// ---------------------------------------------------------------------
struct FirewallTypes;

template <typename P, typename L, typename C>
concept HasExternalTargetTypeInput = requires(P p, L l, C c) {
  resolveSourceNominalConstructions(
      p, l, c, SemanticType::builtin(BuiltinTypeKind::Float64));
};
static_assert(!HasExternalTargetTypeInput<
              SourceParseResult, SourceLexicalResolutionResult,
              SourceProgramTypeContext>);

template <typename P, typename L, typename C>
concept HasExternalFieldIdInput = requires(P p, L l, C c, FieldId fid) {
  resolveSourceNominalConstructions(p, l, c, fid);
};
static_assert(!HasExternalFieldIdInput<
              SourceParseResult, SourceLexicalResolutionResult,
              SourceProgramTypeContext>);

template <typename P, typename L, typename C>
concept HasPositionPlanInput = requires(P p, L l, C c) {
  resolveSourceNominalConstructions(p, l, c, std::vector<std::size_t>{0});
};
static_assert(!HasPositionPlanInput<
              SourceParseResult, SourceLexicalResolutionResult,
              SourceProgramTypeContext>);

constexpr std::string_view kStructSource = R"duj(struct S
  Float64 a
  Int64 b
end

struct E
end

struct T
  Float64 c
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

struct ResolvedProgram {
  SourceParseResult parsed;
  SourceLexicalResolutionResult lexical;
  SourceNominalConstructionResolution constructions;
};

[[nodiscard]] ResolvedProgram
resolve(std::string_view source, const Fixture &f) {
  ResolvedProgram result;
  result.parsed = parseDualJSource(source);
  result.lexical = resolveSourceSyntaxLexically(result.parsed);
  result.constructions = resolveSourceNominalConstructions(
      result.parsed, result.lexical, *f.context);
  return result;
}

// Walks the parse tree in pre-order for the first node of a kind.
void collectKind(const SourceSyntaxNode &node, SourceSyntaxKind kind,
                 std::vector<const SourceSyntaxNode *> &out) {
  if (node.kind == kind)
    out.push_back(&node);
  for (const auto &child : node.children)
    collectKind(*child, kind, out);
}

// P5B1-SYNTAX-01..04: the frozen surface grammar parses; RHS clauses
// are ordinary expressions.
bool constructionSyntaxParses() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto program = resolve(
      "function make_s(Float64 x, Int64 y) -> S\n"
      "  S(a = x, b = y)\n"
      "end\n",
      f);
  if (!expect(program.parsed.complete()))
    return false;
  std::vector<const SourceSyntaxNode *> constructions;
  for (const auto &root : program.parsed.roots)
    collectKind(*root, SourceSyntaxKind::NominalConstruction, constructions);
  if (!expect(constructions.size() == 1))
    return false;
  const auto *syntax = constructions[0];
  ok &= expect(syntax->text == "S");
  ok &= expect(syntax->initializers.size() == 2);
  ok &= expect(syntax->initializers[0].name == "a");
  ok &= expect(syntax->initializers[1].name == "b");
  ok &= expect(syntax->children.size() == 2);
  ok &= expect(syntax->children[0]->kind == SourceSyntaxKind::Identifier);
  ok &= expect(syntax->children[1]->kind == SourceSyntaxKind::Identifier);

  const auto literals = resolve(
      "function make_s2() -> S\n"
      "  S(a = 1.0, b = 2)\n"
      "end\n",
      f);
  ok &= expect(literals.parsed.complete());
  std::vector<const SourceSyntaxNode *> literalNodes;
  for (const auto &root : literals.parsed.roots)
    collectKind(*root, SourceSyntaxKind::NominalConstruction, literalNodes);
  if (!expect(literalNodes.size() == 1))
    return false;
  ok &= expect(literalNodes[0]->children[0]->kind ==
               SourceSyntaxKind::FloatLiteral);
  ok &= expect(literalNodes[0]->children[1]->kind ==
               SourceSyntaxKind::IntegerLiteral);

  const auto calls = resolve(
      "function make_s3() -> S\n"
      "  S(a = touch_f(), b = touch_i())\n"
      "end\n",
      f);
  ok &= expect(calls.parsed.complete());
  std::vector<const SourceSyntaxNode *> callNodes;
  for (const auto &root : calls.parsed.roots)
    collectKind(*root, SourceSyntaxKind::NominalConstruction, callNodes);
  if (!expect(callNodes.size() == 1))
    return false;
  ok &= expect(callNodes[0]->children[0]->kind == SourceSyntaxKind::Call);
  ok &= expect(callNodes[0]->children[1]->kind == SourceSyntaxKind::Call);

  const auto binary = resolve(
      "function make_s4(Float64 x, Int64 y) -> S\n"
      "  S(a = x + 1.0, b = y + 2)\n"
      "end\n",
      f);
  ok &= expect(binary.parsed.complete());
  std::vector<const SourceSyntaxNode *> binaryNodes;
  for (const auto &root : binary.parsed.roots)
    collectKind(*root, SourceSyntaxKind::NominalConstruction, binaryNodes);
  if (!expect(binaryNodes.size() == 1))
    return false;
  ok &= expect(binaryNodes[0]->children[0]->kind == SourceSyntaxKind::Binary);
  ok &= expect(binaryNodes[0]->children[1]->kind == SourceSyntaxKind::Binary);

  // Nested construction RHS is an ordinary expression too.
  const auto nested = resolve(
      "function make_nested() -> S\n"
      "  S(a = T(c = 1.0), b = 2)\n"
      "end\n",
      f);
  ok &= expect(nested.parsed.complete());
  std::vector<const SourceSyntaxNode *> nestedNodes;
  for (const auto &root : nested.parsed.roots)
    collectKind(*root, SourceSyntaxKind::NominalConstruction, nestedNodes);
  ok &= expect(nestedNodes.size() == 2); // S(...) and nested T(...)
  return ok;
}

// P5B1-TYPE-01/02 + P5B1-FIELD-01: head resolution and field identity.
bool targetAndFieldResolution() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto *s = f.desc("S");
  if (!expect(s != nullptr))
    return false;

  const auto program = resolve(
      "function make_s(Float64 x, Int64 y) -> S\n"
      "  S(a = x, b = y)\n"
      "end\n",
      f);
  ok &= expect(program.parsed.complete());
  if (!expect(program.constructions.constructions.size() == 1))
    return false;
  const auto &construction = program.constructions.constructions[0];
  ok &= expect(construction.valid);
  ok &= expect(construction.target == s);
  if (!expect(construction.clauses.size() == 2))
    return false;
  ok &= expect(construction.clauses[0].name == "a");
  ok &= expect(construction.clauses[0].field == s->fields[0].id);
  ok &= expect(construction.clauses[1].name == "b");
  ok &= expect(construction.clauses[1].field == s->fields[1].id);
  ok &= expect(construction.clauses[0].initializerIndex == 0);
  ok &= expect(construction.clauses[1].initializerIndex == 1);

  // TYPE-02: missing nominal head rejects.
  const auto missing = resolve(
      "function make_q(Float64 x) -> Q\n"
      "  Q(a = x)\n"
      "end\n",
      f);
  if (!expect(missing.constructions.constructions.size() == 1))
    return false;
  const auto &missingExpr = missing.constructions.constructions[0];
  ok &= expect(!missingExpr.valid);
  ok &= expect(missingExpr.target == nullptr);
  ok &= expect(!missingExpr.diagnostics.empty());
  ok &= expect(missingExpr.diagnostics[0].kind ==
               SourceConstructionFailureKind::UnknownNominalHead);
  return ok;
}

// P5B1-FIELD-02..04 + P5B1-ORDER-01/02: completeness and declaration-
// order validation, all decided without any evaluation.
bool completenessAndOrderValidation() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  const auto unknown = resolve(
      "function make_unknown(Float64 x, Int64 y) -> S\n"
      "  S(z = x, b = y)\n"
      "end\n",
      f);
  ok &= expect(!unknown.constructions.constructions[0].valid);
  bool sawUnknown = false;
  for (const auto &d : unknown.constructions.constructions[0].diagnostics)
    if (d.kind == SourceConstructionFailureKind::UnknownField)
      sawUnknown = true;
  ok &= expect(sawUnknown);

  const auto duplicate = resolve(
      "function make_dup(Float64 x, Float64 y) -> S\n"
      "  S(a = x, a = y)\n"
      "end\n",
      f);
  ok &= expect(!duplicate.constructions.constructions[0].valid);
  bool sawDuplicate = false;
  for (const auto &d : duplicate.constructions.constructions[0].diagnostics)
    if (d.kind == SourceConstructionFailureKind::DuplicateField)
      sawDuplicate = true;
  ok &= expect(sawDuplicate);

  const auto missingField = resolve(
      "function make_missing(Float64 x) -> S\n"
      "  S(a = x)\n"
      "end\n",
      f);
  ok &= expect(!missingField.constructions.constructions[0].valid);
  bool sawMissing = false;
  for (const auto &d :
       missingField.constructions.constructions[0].diagnostics)
    if (d.kind == SourceConstructionFailureKind::MissingField)
      sawMissing = true;
  ok &= expect(sawMissing);

  const auto reordered = resolve(
      "function make_reordered(Float64 x, Int64 y) -> S\n"
      "  S(b = y, a = x)\n"
      "end\n",
      f);
  ok &= expect(!reordered.constructions.constructions[0].valid);
  bool sawOutOfOrder = false;
  for (const auto &d : reordered.constructions.constructions[0].diagnostics)
    if (d.kind == SourceConstructionFailureKind::OutOfOrderField)
      sawOutOfOrder = true;
  ok &= expect(sawOutOfOrder);

  // ORDER-01: declaration order remains accepted (valid).
  const auto ordered = resolve(
      "function make_ordered(Float64 x, Int64 y) -> S\n"
      "  S(a = x, b = y)\n"
      "end\n",
      f);
  ok &= expect(ordered.constructions.constructions[0].valid);
  return ok;
}

// P5B1-CALL-01..05 + P5B1-ZERO-01: the frozen S() disambiguation and
// the zero-field certificate.
bool zeroClauseDisambiguation() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());

  // CALL-01: callable-only S() -> ordinary Call, no construction
  // (the callable name is not a nominal of this program).
  const auto callOnly = resolve(
      "function use_it() -> Unit\n"
      "  touch_unit()\n"
      "end\n"
      "\n"
      "function use_s() -> Unit\n"
      "  use_it()\n"
      "end\n",
      f);
  ok &= expect(callOnly.parsed.complete());
  ok &= expect(callOnly.constructions.constructions.empty());
  ok &= expect(callOnly.constructions.diagnostics.empty());
  std::vector<const SourceSyntaxNode *> calls;
  for (const auto &root : callOnly.parsed.roots)
    collectKind(*root, SourceSyntaxKind::Call, calls);
  bool sawCall = false;
  for (const auto *call : calls)
    if (call->text == "use_it" && call->children.empty())
      sawCall = true;
  ok &= expect(sawCall);

  // CALL-02 + ZERO-01: nominal-only zero-field E() -> construction
  // with ZERO initializer clauses.
  const auto nominalOnly = resolve(
      "function make_e() -> E\n"
      "  E()\n"
      "end\n",
      f);
  ok &= expect(nominalOnly.parsed.complete());
  if (!expect(nominalOnly.constructions.constructions.size() == 1))
    return false;
  const auto &e = nominalOnly.constructions.constructions[0];
  ok &= expect(e.valid);
  ok &= expect(e.zeroFieldForm);
  ok &= expect(e.target == f.desc("E"));
  ok &= expect(e.clauses.empty());

  // CALL-03: callable + nominal S() -> deterministic ambiguity.
  const auto both = resolve(
      "function S() -> Unit\n"
      "  touch_unit()\n"
      "end\n"
      "\n"
      "function use_s() -> Unit\n"
      "  S()\n"
      "end\n",
      f);
  ok &= expect(both.constructions.constructions.empty());
  bool sawAmbiguity = false;
  for (const auto &d : both.constructions.diagnostics)
    if (d.kind == SourceConstructionFailureKind::AmbiguousHead)
      sawAmbiguity = true;
  ok &= expect(sawAmbiguity);

  // CALL-04: neither -> no construction entry; the call path owns the
  // unresolved head.
  const auto neither = resolve(
      "function use_q() -> Unit\n"
      "  Q()\n"
      "end\n",
      f);
  ok &= expect(neither.constructions.constructions.empty());
  std::vector<const SourceSyntaxNode *> qCalls;
  for (const auto &root : neither.parsed.roots)
    collectKind(*root, SourceSyntaxKind::Call, qCalls);
  if (!expect(qCalls.size() == 1))
    return false;
  const auto *q = neither.lexical.findResolution(
      qCalls[0]->nameSpan.value_or(qCalls[0]->span),
      SourceLexicalUseKind::CallCallee);
  if (!expect(q != nullptr))
    return false;
  ok &= expect(q->kind != SourceLexicalResolutionKind::LexicalSymbol);

  // CALL-05: callable + nominal + S(a = x) -> Construction (the
  // clause shape is construction syntax; the callable does not turn
  // it into a call).
  const auto clauseWins = resolve(
      "function S() -> Unit\n"
      "  touch_unit()\n"
      "end\n"
      "\n"
      "function make_s2(Float64 x, Int64 y) -> S\n"
      "  S(a = x, b = y)\n"
      "end\n",
      f);
  ok &= expect(clauseWins.parsed.complete());
  if (!expect(clauseWins.constructions.constructions.size() == 1))
    return false;
  ok &= expect(clauseWins.constructions.constructions[0].valid);
  ok &= expect(clauseWins.constructions.constructions[0].target ==
               f.desc("S"));
  ok &= expect(!clauseWins.constructions.constructions[0].zeroFieldForm);
  return ok;
}

} // namespace

int main() {
  bool ok = true;
  ok &= constructionSyntaxParses();
  ok &= targetAndFieldResolution();
  ok &= completenessAndOrderValidation();
  ok &= zeroClauseDisambiguation();

  if (!ok || failureCount != 0) {
    std::cerr << "PHASE5B1_NOMINAL_CONSTRUCTION_FRONTEND_FAIL assertions="
              << assertionCount << " failures=" << failureCount << "\n";
    return 1;
  }
  std::cout << "PHASE5B1_NOMINAL_CONSTRUCTION_FRONTEND_PASS assertions="
            << assertionCount << "\n";
  return 0;
}
