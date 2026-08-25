#include <set>
#include <iostream>
#include <string_view>

#include "DualJ/Source/SourceSyntax.h"

using namespace dualj::source;

namespace {

[[nodiscard]] bool validStructureTestsHold() {
  constexpr std::string_view source = R"duj(function branch(Bool flag) -> Int64
    if flag
        1
    else
        return 2
    end
end

function loop_unit() -> Unit
    for i in 1
        discard i
        continue
    end
end
)duj";

  auto parsed = parseDualJSource(source);
  if (!parsed.complete() || parsed.roots.size() != 2) return false;

  const auto& branch = *parsed.roots[0];
  if (branch.kind != SourceSyntaxKind::Function || branch.text != "branch" ||
      branch.parameters.size() != 1 || !branch.parameters[0].type.has_value() ||
      branch.parameters[0].type->spelling != "Bool" ||
      !branch.resultType.has_value() ||
      branch.resultType->spelling != "Int64" || branch.children.size() != 1)
    return false;
  const auto& branchBody = *branch.children[0];
  if (branchBody.kind != SourceSyntaxKind::Sequence ||
      branchBody.children.size() != 1 ||
      branchBody.children[0]->kind != SourceSyntaxKind::If ||
      branchBody.children[0]->children.size() != 3)
    return false;

  const auto& loop = *parsed.roots[1];
  if (loop.kind != SourceSyntaxKind::Function || loop.text != "loop_unit" ||
      !loop.resultType.has_value() || loop.resultType->spelling != "Unit" ||
      loop.children[0]->children[0]->kind != SourceSyntaxKind::For)
    return false;
  const auto& forNode = *loop.children[0]->children[0];
  return forNode.text == "i" && forNode.children.size() == 2 &&
         forNode.children[1]->children.size() == 2 &&
         forNode.children[1]->children[0]->kind == SourceSyntaxKind::Discard &&
         forNode.children[1]->children[1]->kind == SourceSyntaxKind::Continue &&
         branch.span.begin.line == 1 && loop.span.begin.line == 9;
}

[[nodiscard]] bool malformedTestsHold() {
  struct Case {
    std::string_view source;
    SourceSyntaxDiagnosticKind expected;
  };
  constexpr Case cases[] = {
      {"function f() -> Int64\n  1\n", SourceSyntaxDiagnosticKind::MissingEnd},
      {"function f() -> Int64\n  return +\nend\n",
       SourceSyntaxDiagnosticKind::ExpectedExpression},
      {"function f() -> Int64\n  discard\n    1\n",
       SourceSyntaxDiagnosticKind::MissingEnd},
      {"function f() -> Int64\n  discard +\nend\n",
       SourceSyntaxDiagnosticKind::ExpectedExpression},
      {"else\n", SourceSyntaxDiagnosticKind::UnmatchedElse},
      {"elseif true\n", SourceSyntaxDiagnosticKind::UnmatchedElse},
      {"function f() -> Int64\n  if true\n    1\n  elseif\n    2\n  end\nend\n",
       SourceSyntaxDiagnosticKind::ExpectedExpression},
      {"function outer() -> Int64\n function inner(\n end\nend\n",
       SourceSyntaxDiagnosticKind::ExpectedTypeReference},
      {"function f() ->\nend\n",
       SourceSyntaxDiagnosticKind::ExpectedTypeReference},
  };

  for (const auto& test : cases) {
    const auto parsed = parseDualJSource(test.source);
    bool found = false;
    for (const auto& diagnostic : parsed.diagnostics)
      found = found || diagnostic.kind == test.expected;
    if (!found) return false;
  }

  const auto unknownTypes =
      parseDualJSource("function f(Mystery x) -> UnknownResult\n  ()\nend\n");
  if (!unknownTypes.complete() || unknownTypes.roots.size() != 1) return false;
  const auto& function = *unknownTypes.roots.front();
  if (!function.parameters.front().type.has_value() ||
      function.parameters.front().type->spelling != "Mystery" ||
      !function.resultType.has_value() ||
      function.resultType->spelling != "UnknownResult")
    return false;
  return true;
}

[[nodiscard]] bool handleKeywordMigrationTestsHold() {
  const auto tokens = lexDualJSource("result handle\n");
  if (!tokens.diagnostics.empty() || tokens.tokens.size() < 3 ||
      tokens.tokens[0].kind != SourceTokenKind::Identifier ||
      tokens.tokens[0].text != "result" ||
      tokens.tokens[1].kind != SourceTokenKind::KwHandle)
    return false;

  const auto positive = parseDualJSource(R"duj(
struct Box
  Int64 result
end

function choose() -> Int64 ? String!
  42
end

function identity(Int64 result) -> Int64
  result
end

function main() -> Unit
  Int64 result = 41
  result = 42
  handle choose()
  case Int64 value
    discard identity(result)
  case String!
    ()
  end
end
)duj");
  if (!positive.complete())
    return false;
  const auto &box = *positive.roots[0];
  const auto &identity = *positive.roots[2];
  const auto &main = *positive.roots[3];
  if (box.fields.size() != 1 || box.fields[0].name != "result" ||
      identity.parameters.size() != 1 ||
      identity.parameters[0].name != "result" ||
      main.children[0]->children.back()->kind !=
          SourceSyntaxKind::ResultHandler)
    return false;

  const auto oldHandler = parseDualJSource(R"duj(
function choose() -> Int64 ? String!
  42
end
function main() -> Unit
  result choose()
  case Int64 value
    ()
  case String!
    ()
  end
end
)duj");
  const auto reservedHandle = parseDualJSource(
      "function identity(Int64 handle) -> Int64\n  handle\nend\n");
  return !oldHandler.complete() && !reservedHandle.complete();
}

[[nodiscard]] bool keywordCatalogTestsHold() {
  constexpr SourceTokenKind expected[] = {
      SourceTokenKind::KwFunction, SourceTokenKind::KwEnd,
      SourceTokenKind::KwIf,       SourceTokenKind::KwElse,
      SourceTokenKind::KwElseIf,   SourceTokenKind::KwReturn,
      SourceTokenKind::KwDiscard,
      SourceTokenKind::KwHandle,   SourceTokenKind::KwCase,
      SourceTokenKind::KwTry,      SourceTokenKind::KwFor,
      SourceTokenKind::KwIn,       SourceTokenKind::KwWhile,
      SourceTokenKind::KwBreak,    SourceTokenKind::KwContinue,
      SourceTokenKind::KwTrue,     SourceTokenKind::KwFalse,
      SourceTokenKind::KwStruct,
  };
  const auto tokens = lexDualJSource(
      "function end if else elseif return discard handle case try for in while "
      "break continue true false struct result consuming Unit");
  if (!tokens.diagnostics.empty() ||
      tokens.tokens.size() != std::size(expected) + 4)
    return false;
  for (std::size_t index = 0; index < std::size(expected); ++index)
    if (tokens.tokens[index].kind != expected[index])
      return false;
  for (std::size_t index = std::size(expected);
       index < std::size(expected) + 3; ++index)
    if (tokens.tokens[index].kind != SourceTokenKind::Identifier)
      return false;
  return tokens.tokens[std::size(expected)].text == "result" &&
         tokens.tokens[std::size(expected) + 1].text == "consuming" &&
         tokens.tokens[std::size(expected) + 2].text == "Unit" &&
         tokens.tokens.back().kind == SourceTokenKind::EndOfFile;
}

[[nodiscard]] bool elseifSyntaxTestsHold() {
  const auto parsed = parseDualJSource(R"duj(
function choose(Int64 value) -> Int64
    if value < 0
        -1
    elseif value == 0
        0
    elseif value > 10
        10
    else
        1
    end
end
)duj");
  if (!parsed.complete() || parsed.roots.size() != 1)
    return false;
  const auto &outer = *parsed.roots[0]->children[0]->children[0];
  if (outer.kind != SourceSyntaxKind::If || outer.children.size() != 3 ||
      outer.children[2]->kind != SourceSyntaxKind::Sequence ||
      outer.children[2]->children.size() != 1)
    return false;
  const auto &middle = *outer.children[2]->children[0];
  if (middle.kind != SourceSyntaxKind::If || middle.children.size() != 3 ||
      middle.children[0]->kind != SourceSyntaxKind::Binary ||
      middle.children[0]->text != "==" ||
      middle.children[2]->children.size() != 1)
    return false;
  const auto &inner = *middle.children[2]->children[0];
  if (inner.kind != SourceSyntaxKind::If || inner.children.size() != 3 ||
      inner.children[0]->kind != SourceSyntaxKind::Binary ||
      inner.children[0]->text != ">" ||
      inner.children[2]->children.size() != 1 ||
      inner.children[2]->children[0]->kind !=
          SourceSyntaxKind::IntegerLiteral)
    return false;
  return outer.span.end == middle.span.end &&
         middle.span.end == inner.span.end;
}

// PRE-FUNCTION-HEADER RECOVERY BASELINE: the `function` keyword and an
// explicit `-> ResultType` are both required. Parameters remain Type-first.
[[nodiscard]] bool frozenFunctionHeaderPositivesHold() {
  constexpr std::string_view source = R"duj(function identity(Int64 x) -> Int64
    x
end

function square(Float64 x) -> Float64
    x * x
end

function passthrough(consuming String s) -> String
    s
end

function noop() -> Unit
end

function identityParticle(Particle p) -> Particle
    p
end

function outer() -> Int64
    function helper(Int64 x) -> Int64
        x
    end
    helper(1)
end

function add(Int64 a, Int64 b) -> Int64
    a + b
end

function main() -> Unit
    println(add(20, 22))
end
)duj";

  auto parsed = parseDualJSource(source);
  if (!parsed.complete() || parsed.roots.size() != 8) return false;

  const auto& identity = *parsed.roots[0];
  if (identity.kind != SourceSyntaxKind::Function || identity.text != "identity" ||
      !identity.resultType.has_value() ||
      identity.resultType->spelling != "Int64" ||
      identity.parameters.size() != 1 ||
      identity.parameters[0].name != "x" ||
      !identity.parameters[0].type.has_value() ||
      identity.parameters[0].type->spelling != "Int64")
    return false;

  const auto& square = *parsed.roots[1];
  if (square.kind != SourceSyntaxKind::Function ||
      square.resultType->spelling != "Float64" || square.text != "square")
    return false;

  const auto& passthrough = *parsed.roots[2];
  if (passthrough.kind != SourceSyntaxKind::Function ||
      passthrough.resultType->spelling != "String" ||
      passthrough.parameters.size() != 1 ||
      !passthrough.parameters[0].consumingModifier ||
      passthrough.parameters[0].name != "s" ||
      passthrough.parameters[0].type->spelling != "String")
    return false;

  // Empty-body Unit function stays legal.
  const auto& noop = *parsed.roots[3];
  if (noop.kind != SourceSyntaxKind::Function || noop.text != "noop" ||
      noop.resultType->spelling != "Unit" ||
      noop.children[0]->children.size() != 0)
    return false;

  // Nominal result type: pure syntactic recognition, no symbol-table
  // feedback. 'Particle' is just an identifier spelling here.
  const auto& nominal = *parsed.roots[4];
  if (nominal.kind != SourceSyntaxKind::Function ||
      nominal.resultType->spelling != "Particle" ||
      nominal.parameters.size() != 1 ||
      nominal.parameters[0].type->spelling != "Particle")
    return false;

  // Nested function: same header shape, same body nesting.
  const auto& outer = *parsed.roots[5];
  if (outer.kind != SourceSyntaxKind::Function || outer.text != "outer" ||
      outer.resultType->spelling != "Int64")
    return false;
  const auto& outerBody = *outer.children[0];
  if (outerBody.children.size() != 2 ||
      outerBody.children[0]->kind != SourceSyntaxKind::Function ||
      outerBody.children[0]->text != "helper" ||
      outerBody.children[0]->resultType->spelling != "Int64" ||
      outerBody.children[1]->kind != SourceSyntaxKind::Call)
    return false;

  // Ordinary calls remain expressions: add(20, 22) inside main is a Call,
  // never a function declaration.
  const auto& main = *parsed.roots[7];
  const auto& mainBody = *main.children[0];
  if (mainBody.children.size() != 1) return false;
  const auto& statement = *mainBody.children[0];
  if (statement.kind != SourceSyntaxKind::Call ||
      statement.children.size() != 1 ||
      statement.children[0]->kind != SourceSyntaxKind::Call)
    return false;

  return true;
}

// Frozen negative surface: omitted results and result-first headers are
// invalid. Old colon parameters and grouped parameter shorthand stay invalid.
[[nodiscard]] bool frozenFunctionHeaderNegativesHold() {
  const auto omitted = parseDualJSource("function f()\n  1\nend\n");
  if (omitted.complete() || omitted.roots.empty() ||
      omitted.roots[0]->resultType.has_value())
    return false;

  const auto resultFirst = parseDualJSource("Int64 f()\n  1\nend\n");
  if (resultFirst.complete())
    return false;

  const auto oldParameter =
      parseDualJSource("function f(x : Int64) -> Int64\n  x\nend\n");
  bool colonFound = false;
  for (const auto& diagnostic : oldParameter.diagnostics)
    colonFound =
        colonFound ||
        diagnostic.kind == SourceSyntaxDiagnosticKind::ColonDeclarationSyntaxRemoved;
  if (!colonFound || oldParameter.complete()) return false;

  const auto groupedParameter =
      parseDualJSource("function f(Int64 a, b) -> Int64\n  a\nend\n");
  bool groupedFound = false;
  for (const auto& diagnostic : groupedParameter.diagnostics)
    groupedFound = groupedFound ||
                   diagnostic.kind == SourceSyntaxDiagnosticKind::ExpectedIdentifier;
  if (!groupedFound || groupedParameter.complete()) return false;

  // `Particle p(1, 2)` is not a valid declaration or function header.
  const auto directInitGuard =
      parseDualJSource("function main() -> Unit\n  Particle p(1, 2)\nend\n");
  if (directInitGuard.complete()) return false;

  const auto multiFunction =
      parseDualJSource("function f(), g() -> Int64\nend\n");
  if (multiFunction.complete()) return false;
  bool boundaryFound = false;
  for (const auto& diagnostic : multiFunction.diagnostics)
    boundaryFound = boundaryFound ||
                    diagnostic.kind == SourceSyntaxDiagnosticKind::UnexpectedToken;
  if (!boundaryFound) return false;

  // J: functions never join the multi-declarator family. 'Int64 a, f()'
  // is a declarator list whose trailing declarator is followed by a
  // parameter paren — explicitly rejected, never silently accepted as a
  // variable declaration plus a unit literal.
  const auto mixedDeclarator = parseDualJSource("Int64 a, f()\n");
  if (mixedDeclarator.complete()) return false;
  bool declaratorGuardFound = false;
  for (const auto& diagnostic : mixedDeclarator.diagnostics)
    declaratorGuardFound =
        declaratorGuardFound ||
        diagnostic.kind == SourceSyntaxDiagnosticKind::UnexpectedToken;
  if (!declaratorGuardFound) return false;
  if (mixedDeclarator.roots.empty() ||
      mixedDeclarator.roots[0]->kind != SourceSyntaxKind::VariableDeclaration ||
      mixedDeclarator.roots[0]->declarators.size() != 2)
    return false;

  return true;
}

// TYPE-FIRST 0.0.1: typed declarations are "TypeExpr declarator (, ...)".
// The node text is the SINGLE shared TypeExpr spelling; every
// declarator carries its own name/nameSpan/initializer evidence.
[[nodiscard]] bool typedDeclarationTestsHold() {
  const auto parsed = parseDualJSource(R"duj(function declarations() -> Unit
  Int64 x
  Float64 y = 2.0
end
)duj");
  if (!parsed.complete() || parsed.roots.size() != 1) return false;
  const auto& body = *parsed.roots[0]->children[0];
  if (body.children.size() != 2) return false;
  const auto& x = *body.children[0];
  const auto& y = *body.children[1];
  if (x.kind != SourceSyntaxKind::VariableDeclaration || x.text != "Int64" ||
      !x.resultType.has_value() || x.resultType->spelling != "Int64" ||
      x.declarators.size() != 1 || x.declarators[0].name != "x" ||
      x.declarators[0].initializer != nullptr)
    return false;
  if (y.kind != SourceSyntaxKind::VariableDeclaration ||
      y.text != "Float64" || !y.resultType.has_value() ||
      y.resultType->spelling != "Float64" || y.declarators.size() != 1 ||
      y.declarators[0].name != "y" || y.declarators[0].initializer == nullptr ||
      y.declarators[0].initializer->kind != SourceSyntaxKind::FloatLiteral)
    return false;

  // Multi-declarator: ONE TypeExpr, ordered declarator list, per-
  // declarator initializers.
  const auto multi = parseDualJSource(
      "function f() -> Unit\n  Int64 a = 1, b = a + 1, c\nend\n");
  if (!multi.complete() || multi.roots.size() != 1) return false;
  const auto& decl = *multi.roots[0]->children[0]->children[0];
  if (decl.kind != SourceSyntaxKind::VariableDeclaration ||
      decl.text != "Int64" || decl.declarators.size() != 3)
    return false;
  if (decl.declarators[0].name != "a" ||
      decl.declarators[0].initializer == nullptr ||
      decl.declarators[0].initializer->kind != SourceSyntaxKind::IntegerLiteral)
    return false;
  if (decl.declarators[1].name != "b" ||
      decl.declarators[1].initializer == nullptr ||
      decl.declarators[1].initializer->kind != SourceSyntaxKind::Binary)
    return false;
  if (decl.declarators[2].name != "c" ||
      decl.declarators[2].initializer != nullptr)
    return false;

  // Trailing / doubled commas are malformed declarator lists.
  struct Case {
    std::string_view source;
    SourceSyntaxDiagnosticKind expected;
  };
  constexpr Case cases[] = {
      {"function f() -> Unit\n  Int64 a,\nend\n",
       SourceSyntaxDiagnosticKind::ExpectedIdentifier},
      {"function f() -> Unit\n  Int64 a,, b\nend\n",
       SourceSyntaxDiagnosticKind::ExpectedIdentifier},
  };
  for (const auto& test : cases) {
    const auto malformed = parseDualJSource(test.source);
    bool found = false;
    for (const auto& diagnostic : malformed.diagnostics)
      found = found || diagnostic.kind == test.expected;
    if (!found) return false;
  }
  return true;
}

// Gate D: the dedicated persistent exact-classification declaration
// `Rational ? Irrational x`. ONE canonical declared domain
// {Rational, Irrational} (either spelling order accepted), dedicated
// contextual declaration form only - never a general union grammar.
[[nodiscard]] bool exactClassDeclarationTestsHold() {
  // Positive: canonical spelling, node shape, spans, declarators.
  const auto parsed = parseDualJSource(
      "function f() -> Unit\n  Rational ? Irrational x\nend\n");
  if (!parsed.complete() || parsed.roots.size() != 1) return false;
  const auto& decl = *parsed.roots[0]->children[0]->children[0];
  if (decl.kind != SourceSyntaxKind::ExactClassDeclaration) return false;
  if (decl.text != "Rational ? Irrational") return false;
  if (!decl.resultType.has_value() || decl.resultType->spelling != "Rational")
    return false;
  if (!decl.domainType.has_value() || decl.domainType->spelling != "Irrational")
    return false;
  if (decl.declarators.size() != 1 || decl.declarators[0].name != "x" ||
      decl.declarators[0].initializer != nullptr)
    return false;
  // Span evidence: the node begins at the first class spelling; each
  // class spelling keeps its own source span.
  if (decl.span.begin != decl.resultType->span.begin) return false;
  if (decl.resultType->span.end == decl.domainType->span.begin) return false;

  // Reverse spelling: accepted, SAME canonical domain presentation,
  // source-order spelling evidence preserved.
  const auto reversed = parseDualJSource(
      "function f() -> Unit\n  Irrational ? Rational y\nend\n");
  if (!reversed.complete() || reversed.roots.size() != 1) return false;
  const auto& rev = *reversed.roots[0]->children[0]->children[0];
  if (rev.kind != SourceSyntaxKind::ExactClassDeclaration) return false;
  if (rev.text != "Rational ? Irrational") return false;
  if (!rev.resultType.has_value() || rev.resultType->spelling != "Irrational" ||
      !rev.domainType.has_value() || rev.domainType->spelling != "Rational")
    return false;
  if (rev.declarators.size() != 1 || rev.declarators[0].name != "y")
    return false;

  // Initializer and multi-declarator forms reuse the ordinary
  // declarator-list grammar.
  const auto initialized = parseDualJSource(
      "function f() -> Unit\n  Rational ? Irrational a = sqrt(4), b\nend\n");
  if (!initialized.complete()) return false;
  const auto& init = *initialized.roots[0]->children[0]->children[0];
  if (init.kind != SourceSyntaxKind::ExactClassDeclaration ||
      init.declarators.size() != 2 ||
      init.declarators[0].initializer == nullptr ||
      init.declarators[0].initializer->kind != SourceSyntaxKind::Call ||
      init.declarators[1].initializer != nullptr)
    return false;

  // Duplicate-class domains are rejected (both orders).
  for (const auto* source : {
           "function f() -> Unit\n  Rational ? Rational x\nend\n",
           "function f() -> Unit\n  Irrational ? Irrational x\nend\n"}) {
    const auto duplicate = parseDualJSource(source);
    if (duplicate.complete()) return false;
    bool found = false;
    for (const auto& diagnostic : duplicate.diagnostics)
      found = found ||
              diagnostic.kind == SourceSyntaxDiagnosticKind::InvalidExactClassDomain;
    if (!found) return false;
  }

  // Arbitrary TypeExpr ? TypeExpr domains are rejected: this is not a
  // general union form.
  const auto arbitrary =
      parseDualJSource("function f() -> Unit\n  Int64 ? Float64 x\nend\n");
  if (arbitrary.complete()) return false;
  bool arbitraryFound = false;
  for (const auto& diagnostic : arbitrary.diagnostics)
    arbitraryFound = arbitraryFound ||
                     diagnostic.kind ==
                         SourceSyntaxDiagnosticKind::InvalidExactClassDomain;
  if (!arbitraryFound) return false;

  // `A ? B` never becomes an expression: the statement-level form
  // requires a declarator name, and expression position stays illegal.
  const auto noName =
      parseDualJSource("function f() -> Unit\n  Rational ? Irrational\nend\n");
  if (noName.complete()) return false;
  bool noNameFound = false;
  for (const auto& diagnostic : noName.diagnostics)
    noNameFound = noNameFound ||
                  diagnostic.kind == SourceSyntaxDiagnosticKind::ExpectedIdentifier;
  if (!noNameFound) return false;
  const auto expression =
      parseDualJSource("function f() -> Unit\n  x = Rational ? Irrational\nend\n");
  if (expression.complete()) return false;

  // The result-contract `?` (Int64 ? String!) is untouched: it still
  // parses as a contract, not as an ExactClassDeclaration.
  const auto contract = parseDualJSource(
      "function f() -> Int64 ? String!\n  1\nend\n"
      "function main() -> Unit\n  println(f())\nend\n");
  if (!contract.complete()) return false;

  return true;
}

// Gate G1: dedicated stable-binding type observation syntax. The receiver
// look is intentionally not a method call and Unclarified<...> is contextual
// pattern syntax only.
[[nodiscard]] bool typeObservationSyntaxTestsHold() {
  auto fail = [](std::string_view point) {
    std::cerr << "TYPE_OBSERVATION_SYNTAX_FAIL point=" << point << '\n';
    return false;
  };
  const auto parsed = parseDualJSource(R"duj(function f() -> Unit
    Rational ? Irrational x
    println(x.type())
    x.istype(Rational)
    x.istype(Irrational)
    x.istype(Unclarified)
    x.istype(Unclarified<>)
    x.istype(Unclarified<Rational, Irrational>)
    x.istype(Unclarified<Irrational, Rational>)
end
)duj");
  if (!parsed.complete() || parsed.roots.size() != 1)
    return fail("positive-parse");
  const auto &body = *parsed.roots.front()->children.front();
  if (body.children.size() != 8 ||
      body.children[1]->kind != SourceSyntaxKind::Call ||
      body.children[1]->children.size() != 1 ||
      body.children[1]->children.front()->kind !=
          SourceSyntaxKind::TypeObservation)
    return fail("positive-shape");
  for (std::size_t index = 2; index < body.children.size(); ++index) {
    const auto &predicate = *body.children[index];
    if (predicate.kind != SourceSyntaxKind::TypePredicate ||
        predicate.children.size() != 1 ||
        predicate.children.front()->kind != SourceSyntaxKind::Identifier ||
        !predicate.typePattern.has_value())
      return fail("predicate-shape");
  }
  if (body.children[2]->typePattern->kind !=
          SourceTypePatternKind::Concrete ||
      body.children[4]->typePattern->kind !=
          SourceTypePatternKind::UnclarifiedFamily ||
      body.children[5]->typePattern->kind !=
          SourceTypePatternKind::UnclarifiedFamily ||
      body.children[6]->typePattern->kind !=
          SourceTypePatternKind::UnclarifiedExactDomain ||
      body.children[6]->typePattern->domainMembers.size() != 2 ||
      body.children[7]->typePattern->domainMembers.front().spelling !=
          "Irrational")
    return fail("pattern-shape");

  struct Negative {
    std::string_view source;
    SourceSyntaxDiagnosticKind diagnostic;
  };
  constexpr Negative negatives[] = {
      {"function f() -> Unit\n  foo().type()\nend\n",
       SourceSyntaxDiagnosticKind::InvalidTypeObservationReceiver},
      {"function f() -> Unit\n  Int64 x = 1\n  x.type(1)\nend\n",
       SourceSyntaxDiagnosticKind::InvalidTypeObservationArity},
      {"function f() -> Unit\n  Int64 x = 1\n  x.istype()\nend\n",
       SourceSyntaxDiagnosticKind::InvalidTypeObservationPattern},
      {"function f() -> Unit\n  Int64 x = 1\n  x.istype(Unclarified<Rational)\nend\n",
       SourceSyntaxDiagnosticKind::InvalidTypeObservationPattern},
  };
  for (const auto &test : negatives) {
    const auto negative = parseDualJSource(test.source);
    bool found = false;
    for (const auto &diagnostic : negative.diagnostics)
      found = found || diagnostic.kind == test.diagnostic;
    if (negative.complete() || !found)
      return fail("negative-diagnostic");
  }

  // No general method system and no generic TypeExpr/declaration syntax.
  for (const auto source : {
           "function f() -> Unit\n  Int64 x = 1\n  x.foo()\nend\n",
           "function f() -> Unit\n  Unclarified<Rational, Irrational> x\nend\n"})
    if (parseDualJSource(source).complete())
      return fail("surface-boundary");
  return true;
}

[[nodiscard]] bool structDeclarationTestsHold() {
  const auto parsed = parseDualJSource(R"duj(struct Position
  Float64 x, y, z
end

struct Empty
end
)duj");
  if (!parsed.complete() || parsed.roots.size() != 2) return false;

  const auto& position = *parsed.roots[0];
  if (position.kind != SourceSyntaxKind::StructDeclaration ||
      position.text != "Position" || !position.nameSpan.has_value() ||
      position.fields.size() != 3 || !position.children.empty())
    return false;
  // Field order must be preserved exactly: x, y, z (positional
  // construction and field ordering never change).
  if (position.fields[0].name != "x" || !position.fields[0].type.has_value() ||
      position.fields[0].type->spelling != "Float64")
    return false;
  if (position.fields[1].name != "y" || !position.fields[1].type.has_value() ||
      position.fields[1].type->spelling != "Float64")
    return false;
  if (position.fields[2].name != "z" || !position.fields[2].type.has_value() ||
      position.fields[2].type->spelling != "Float64")
    return false;

  const auto& empty = *parsed.roots[1];
  if (empty.kind != SourceSyntaxKind::StructDeclaration ||
      empty.text != "Empty" || !empty.fields.empty())
    return false;

  // Malformed struct declarations produce deterministic diagnostics.
  struct Case {
    std::string_view source;
    SourceSyntaxDiagnosticKind expected;
  };
  constexpr Case cases[] = {
      {"struct A\n  Float64 x\n",
       SourceSyntaxDiagnosticKind::MissingEnd},
      {"struct\n  Float64 x\nend\n",
       SourceSyntaxDiagnosticKind::ExpectedIdentifier},
      {"struct A\n  Float64\nend\n",
       SourceSyntaxDiagnosticKind::ExpectedIdentifier},
      {"struct A\n  x:\nend\n",
       SourceSyntaxDiagnosticKind::ColonDeclarationSyntaxRemoved},
      {"struct A\n  1\nend\n",
       SourceSyntaxDiagnosticKind::ExpectedIdentifier},
      {"struct A\n  Float64 x = 1.0\nend\n",
       SourceSyntaxDiagnosticKind::UnexpectedToken},
      {"function f() -> Unit\n  struct A\n  end\nend\n",
       SourceSyntaxDiagnosticKind::NestedStructDeclarationUnsupported},
  };
  for (const auto& test : cases) {
    const auto malformed = parseDualJSource(test.source);
    bool found = false;
    for (const auto& diagnostic : malformed.diagnostics)
      found = found || diagnostic.kind == test.expected;
    if (!found) return false;
  }

  // A nested struct still parses as a struct node (for recovery), and the
  // enclosing function keeps its own shape.
  const auto nested = parseDualJSource(
      "function f() -> Unit\n  struct A\n    Float64 x\n  end\nend\n");
  if (nested.complete() || nested.roots.size() != 1) return false;
  const auto& body = *nested.roots[0]->children[0];
  if (body.children.size() != 1 ||
      body.children[0]->kind != SourceSyntaxKind::StructDeclaration ||
      body.children[0]->text != "A" ||
      body.children[0]->fields.size() != 1)
    return false;
  return true;
}

// TYPE-FIRST 0.0.1 permanent negative surface: the pre-0.0.1 colon-typed
// declaration spelling is REMOVED source in every position. No
// compatibility alias, no warning-then-accept.
[[nodiscard]] bool colonDeclarationRemovalTestsHold() {
  struct Case {
    std::string_view source;
  };
  constexpr Case cases[] = {
      {"function f() -> Unit\n  x : Int64\nend\n"},
      {"function f() -> Unit\n  x : Int64 = 1\nend\n"},
      {"function f(x : Int64) -> Int64\n  x\nend\n"},
      {"function f(consuming s : String) -> Unit\n  ()\nend\n"},
      {"struct P\n  x : Float64\nend\n"},
  };
  for (const auto& test : cases) {
    const auto parsed = parseDualJSource(test.source);
    bool found = false;
    for (const auto& diagnostic : parsed.diagnostics)
      found = found ||
              diagnostic.kind ==
                  SourceSyntaxDiagnosticKind::ColonDeclarationSyntaxRemoved;
    if (!found) return false;
  }
  return true;
}

// TYPE-FIRST 0.0.1 mutation sugar parsing: compound assignment and
// postfix increment/decrement are statement-only forms over a binding
// name; text is the TARGET name and mutationOperator the spelling.
[[nodiscard]] bool mutationSugarTestsHold() {
  const auto parsed = parseDualJSource(
      "function f() -> Unit\n"
      "  Int64 i = 0\n"
      "  i++\n"
      "  i--\n"
      "  i += 1\n"
      "  i -= 1\n"
      "  i *= 2\n"
      "  i /= 2\n"
      "end\n");
  if (!parsed.complete() || parsed.roots.size() != 1) return false;
  const auto& body = *parsed.roots[0]->children[0];
  if (body.children.size() != 7) return false;
  const auto& inc = *body.children[1];
  if (inc.kind != SourceSyntaxKind::IncrementStatement || inc.text != "i" ||
      inc.mutationOperator != "++" || inc.nameSpan.has_value() == false ||
      !inc.children.empty())
    return false;
  const auto& dec = *body.children[2];
  if (dec.kind != SourceSyntaxKind::IncrementStatement || dec.text != "i" ||
      dec.mutationOperator != "--")
    return false;
  const auto& add = *body.children[3];
  if (add.kind != SourceSyntaxKind::CompoundAssignment || add.text != "i" ||
      add.mutationOperator != "+=" || add.children.size() != 1 ||
      add.children[0]->kind != SourceSyntaxKind::IntegerLiteral)
    return false;
  const auto& mul = *body.children[5];
  if (mul.kind != SourceSyntaxKind::CompoundAssignment ||
      mul.mutationOperator != "*=")
    return false;
  const auto& div = *body.children[6];
  if (div.kind != SourceSyntaxKind::CompoundAssignment ||
      div.mutationOperator != "/=")
    return false;

  // The compound operator family is ONE token: "x+=1" and "x += 1" are
  // the same form, "x + = 1" is NOT a compound assignment, and
  // chained/postfix-as-expression forms are not part of the surface.
  const auto tight = parseDualJSource(
      "function f() -> Unit\n  Int64 i = 0\n  i+=1\nend\n");
  if (!tight.complete()) return false;
  const auto& tightBody = *tight.roots[0]->children[0];
  if (tightBody.children.size() != 2 ||
      tightBody.children[1]->kind != SourceSyntaxKind::CompoundAssignment ||
      tightBody.children[1]->mutationOperator != "+=")
    return false;

  struct Case {
    std::string_view source;
  };
  constexpr Case badCases[] = {
      {"function f() -> Unit\n  Int64 i = 0\n  i + = 1\nend\n"},
      {"function f() -> Unit\n  Int64 i = 0\n  i++++\nend\n"},
      {"function f() -> Unit\n  Int64 i = 0\n  ++i\nend\n"},
      {"function f() -> Unit\n  Int64 i = 0\n  --i\nend\n"},
      {"function f() -> Unit\n  Int64 i = 0\n  ++i++\nend\n"},
      {"function f() -> Unit\n  Int64 i = 0\n  (i++)++\nend\n"},
      {"function f() -> Unit\n  Int64 i = 0\n  Int64 y = i++\nend\n"},
      {"function f() -> Unit\n  Int64 i = 0\n  Int64 y = (i += 1)\nend\n"},
  };
  for (const auto& test : badCases) {
    const auto malformed = parseDualJSource(test.source);
    if (malformed.complete()) return false;
  }
  return true;
}

// TYPE-FIRST 0.0.1 parameter grammar: every parameter repeats its own
// TypeExpr; grouped parameter shorthand is NOT a form.
[[nodiscard]] bool parameterGrammarTestsHold() {
  const auto ok = parseDualJSource(
      "function add(Int64 a, Int64 b) -> Int64\n  a + b\nend\n");
  if (!ok.complete() || ok.roots.size() != 1) return false;
  const auto& add = *ok.roots[0];
  if (add.parameters.size() != 2 || add.parameters[0].name != "a" ||
      !add.parameters[0].type.has_value() ||
      add.parameters[0].type->spelling != "Int64" ||
      add.parameters[1].name != "b" ||
      !add.parameters[1].type.has_value() ||
      add.parameters[1].type->spelling != "Int64")
    return false;

  const auto consuming = parseDualJSource(
      "function take(consuming String message) -> String\n  message\nend\n");
  if (!consuming.complete() || consuming.roots.size() != 1) return false;
  const auto& take = *consuming.roots[0];
  if (take.parameters.size() != 1 || !take.parameters[0].consumingModifier ||
      take.parameters[0].name != "message" ||
      !take.parameters[0].type.has_value() ||
      take.parameters[0].type->spelling != "String")
    return false;

  const auto grouped = parseDualJSource(
      "function f(Int64 a, b) -> Int64\n  a\nend\n");
  return !grouped.complete();
}

[[nodiscard]] bool multilineDelimitedLayoutTestsHold() {
  const auto parsed = parseDualJSource(R"duj(
struct Point
    Float64 x, y
end

function add(
    Float64 a,
    Float64 b,
) -> Float64
    a + b
end

function evaluate(Float64 a, Float64 b, Float64 c) -> Float64
    Point p = Point(
        x = add(
            a,
            b,
        ),

        # The comment and blank line remain physical source lines.
        y = c,
    )
    Float64 value = (
        p.x
        + p.y
        * c
    )
    add(
        value,
        add(
            a,
            b,
        ),
    )
end

function empty() -> Unit
    println(
    )
    (

    )
end
)duj");
  if (!parsed.complete() || parsed.roots.size() != 4)
    return false;

  const auto &add = *parsed.roots[1];
  if (add.parameters.size() != 2 || add.parameters[0].name != "a" ||
      add.parameters[1].name != "b")
    return false;

  const auto &evaluate = *parsed.roots[2];
  const auto &body = *evaluate.children[0];
  if (body.children.size() != 3)
    return false;
  const auto &construction = *body.children[0]->declarators[0].initializer;
  if (construction.kind != SourceSyntaxKind::NominalConstruction ||
      construction.initializers.size() != 2 ||
      construction.children.size() != 2 ||
      construction.initializers[0].name != "x" ||
      construction.initializers[1].name != "y" ||
      construction.children[0]->kind != SourceSyntaxKind::Call)
    return false;
  const auto &group = *body.children[1]->declarators[0].initializer;
  if (group.kind != SourceSyntaxKind::Binary || group.text != "+" ||
      group.children[1]->kind != SourceSyntaxKind::Binary ||
      group.children[1]->text != "*")
    return false;
  const auto &outerCall = *body.children[2];
  if (outerCall.kind != SourceSyntaxKind::Call ||
      outerCall.children.size() != 2 ||
      outerCall.argumentIntents.size() != 2 ||
      outerCall.children[1]->kind != SourceSyntaxKind::Call ||
      outerCall.children[1]->children.size() != 2)
    return false;

  const auto &emptyBody = *parsed.roots[3]->children[0];
  if (emptyBody.children.size() != 2 ||
      emptyBody.children[0]->kind != SourceSyntaxKind::Call ||
      !emptyBody.children[0]->children.empty() ||
      emptyBody.children[1]->kind != SourceSyntaxKind::UnitLiteral)
    return false;

  // The scanner contract is unchanged: physical LFs are still tokens.
  const auto lexed = lexDualJSource("f(\n  1,\n)\n");
  std::size_t newlines = 0;
  for (const auto &token : lexed.tokens)
    newlines += token.kind == SourceTokenKind::Newline;
  if (!lexed.diagnostics.empty() || newlines != 3)
    return false;

  const auto separated = parseDualJSource(
      "function f() -> Int64\n  f\n  (\n    1\n  )\nend\n");
  if (!separated.complete() || separated.roots.size() != 1 ||
      separated.roots[0]->children[0]->children.size() != 2 ||
      separated.roots[0]->children[0]->children[0]->kind !=
          SourceSyntaxKind::Identifier ||
      separated.roots[0]->children[0]->children[1]->kind !=
          SourceSyntaxKind::IntegerLiteral)
    return false;

  struct Negative {
    std::string_view source;
    SourceSyntaxDiagnosticKind expected;
  };
  constexpr Negative negatives[] = {
      {"function f(Int64 a, Int64 b) -> Int64\n  a + b\nend\n"
       "function g() -> Int64\n  f(\n    1\n    2\n  )\nend\n",
       SourceSyntaxDiagnosticKind::UnexpectedToken},
      {"function f() -> Int64\n  Int64 a = 1\n  , b = 2\n  a\nend\n",
       SourceSyntaxDiagnosticKind::ExpectedExpression},
      {"function f() -> Point\n  Point(\n    x = 1,\n    ,\n  )\nend\n",
       SourceSyntaxDiagnosticKind::ExpectedFieldInitializer},
      {R"duj(function f() -> Int64
    Int64 \\alpha = 1
    \\alpha_(
        1
    )
end
)duj",
       SourceSyntaxDiagnosticKind::MalformedQuantityIterationSuffix},
  };
  for (const auto &test : negatives) {
    const auto malformed = parseDualJSource(test.source);
    bool found = false;
    for (const auto &diagnostic : malformed.diagnostics)
      found = found || diagnostic.kind == test.expected;
    if (malformed.complete() || !found)
      return false;
  }

  const auto tightQuantity = parseDualJSource(R"duj(function f() -> Int64
    Int64 \\alpha = 1
    \\alpha_(1)
end
)duj");
  return tightQuantity.complete();
}

[[nodiscard]] bool numericErgonomicsSyntaxTestsHold() {
  const auto lexed = lexDualJSource(
      "1e5 1E5 1e+5 1e-5 1.0e5 2.5e-4 1_000 0.000_001 "
      "1.0e-1_000 > >= _1000\n");
  if (!lexed.diagnostics.empty() || lexed.tokens.size() != 14)
    return false;
  for (std::size_t index = 0; index < 6; ++index)
    if (lexed.tokens[index].kind != SourceTokenKind::Float)
      return false;
  if (lexed.tokens[1].text != "1E5" ||
      lexed.tokens[6].kind != SourceTokenKind::Integer ||
      lexed.tokens[6].text != "1_000" ||
      lexed.tokens[7].text != "0.000_001" ||
      lexed.tokens[8].text != "1.0e-1_000" ||
      lexed.tokens[9].kind != SourceTokenKind::Greater ||
      lexed.tokens[10].kind != SourceTokenKind::GreaterEqual ||
      lexed.tokens[11].kind != SourceTokenKind::Identifier ||
      lexed.tokens[11].text != "_1000")
    return false;

  const auto parsed = parseDualJSource(R"duj(
function greater(Int64 lhs, Int64 rhs) -> Bool
    lhs > rhs
end
function greaterEqual(Float64 lhs, Float64 rhs) -> Bool
    lhs >= rhs
end
function negate(Int64 value) -> Int64
    value - -1
end
function minimum() -> Int64
    -9_223_372_036_854_775_808
end
function negativeZero() -> Float64
    -0.0
end
)duj");
  if (!parsed.complete() || parsed.roots.size() != 5)
    return false;
  const auto &greater = *parsed.roots[0]->children[0]->children[0];
  if (greater.kind != SourceSyntaxKind::Binary || greater.text != ">" ||
      greater.children[0]->text != "lhs" ||
      greater.children[1]->text != "rhs")
    return false;
  const auto &greaterEqual = *parsed.roots[1]->children[0]->children[0];
  if (greaterEqual.kind != SourceSyntaxKind::Binary ||
      greaterEqual.text != ">=" || greaterEqual.children[0]->text != "lhs" ||
      greaterEqual.children[1]->text != "rhs")
    return false;
  const auto &subtract = *parsed.roots[2]->children[0]->children[0];
  if (subtract.kind != SourceSyntaxKind::Binary || subtract.text != "-" ||
      subtract.children[1]->kind != SourceSyntaxKind::Unary ||
      subtract.children[1]->text != "-" ||
      subtract.children[1]->children[0]->text != "1")
    return false;
  const auto &minimum = *parsed.roots[3]->children[0]->children[0];
  if (minimum.kind != SourceSyntaxKind::Unary ||
      minimum.children[0]->kind != SourceSyntaxKind::IntegerLiteral ||
      minimum.children[0]->text != "9_223_372_036_854_775_808")
    return false;
  const auto &negativeZero = *parsed.roots[4]->children[0]->children[0];
  if (negativeZero.kind != SourceSyntaxKind::Unary ||
      negativeZero.children[0]->kind != SourceSyntaxKind::FloatLiteral)
    return false;

  constexpr std::string_view malformed[] = {
      "1000_", "1__000", "1._0", "1e_5", "1e", "1e+", "1.e5"};
  for (const auto spelling : malformed) {
    const auto rejected = lexDualJSource(spelling);
    bool found = false;
    for (const auto &diagnostic : rejected.diagnostics)
      found = found || diagnostic.kind ==
                           SourceSyntaxDiagnosticKind::MalformedNumericLiteral;
    if (!found)
      return false;
  }

  const auto decrement = parseDualJSource(
      "function f(Int64 i) -> Unit\n    i--\nend\n");
  const auto prefixDecrement = parseDualJSource(
      "function f(Int64 i) -> Int64\n    --i\nend\n");
  return decrement.complete() && !prefixDecrement.complete();
}

struct ContractMatrixReport {
  std::size_t uniqueCases = 0;
  std::size_t assertions = 0;
  std::size_t failures = 0;
};

// Registered recovery contract matrix. Every row is one independently parsed
// semantic shape. There is intentionally no repetition multiplier: the unique
// case count and the assertion count are different certificate dimensions.
[[nodiscard]] ContractMatrixReport registeredContractMatrixHolds() {
  struct Case {
    std::string_view name;
    std::string_view source;
    bool valid;
    std::string_view functionName;
    std::string_view resultType;
  };

  constexpr Case cases[] = {
      {"canonical-no-parameter", "function f() -> Int64\n  1\nend\n",
       true, "f", "Int64"},
      {"typed-parameter",
       "function identity(Int64 value) -> Int64\n  value\nend\n", true,
       "identity", "Int64"},
      {"multiple-parameters",
       "function add(Int64 left, Int64 right) -> Int64\n  left + right\nend\n",
       true, "add", "Int64"},
      {"consuming-parameter",
       "function take(consuming String value) -> String\n  value\nend\n", true,
       "take", "String"},
      {"unit-result", "function noop() -> Unit\n  ()\nend\n", true,
       "noop", "Unit"},
      {"int64-result", "function integer() -> Int64\n  42\nend\n", true,
       "integer", "Int64"},
      {"float64-result", "function real() -> Float64\n  2.5\nend\n", true,
       "real", "Float64"},
      {"bool-result", "function predicate() -> Bool\n  true\nend\n", true,
       "predicate", "Bool"},
      {"string-result", "function message() -> String\n  \"ready\"\nend\n",
       true, "message", "String"},
      {"struct-result",
       "struct Pair\n  Int64 left, right\nend\n"
       "function pair() -> Pair\n  Pair(left = 1, right = 2)\nend\n",
       true, "pair", "Pair"},
      {"branch-body",
       "function choose(Bool flag) -> Int64\n  if flag\n    1\n  else\n    2\n  end\nend\n",
       true, "choose", "Int64"},
      {"while-body",
       "function loop() -> Unit\n  while false\n    break\n  end\nend\n", true,
       "loop", "Unit"},
      {"for-body",
       "function iterate() -> Unit\n  for item in 1\n    discard item\n  end\nend\n",
       true, "iterate", "Unit"},
      {"explicit-return", "function answer() -> Int64\n  return 42\nend\n",
       true, "answer", "Int64"},
      {"discard-expression", "function drop() -> Unit\n  discard 1\nend\n",
       true, "drop", "Unit"},
      {"discard-block",
       "function drop_block() -> Unit\n  discard\n    1\n  end\nend\n", true,
       "drop_block", "Unit"},
      {"mutation-forms",
       "function mutate() -> Unit\n  Int64 value = 0\n  value += 2\n  value++\nend\n",
       true, "mutate", "Unit"},
      {"quantity-symbol-parameter",
       R"duj(function preserve(Int64 \\alpha) -> Int64
  \\alpha
end
)duj",
       true, "preserve", "Int64"},
      {"call-expression",
       "function callee(Int64 value) -> Int64\n  value\nend\n"
       "function caller() -> Int64\n  callee(7)\nend\n",
       true, "caller", "Int64"},
      {"construction-and-projection",
       "struct Box\n  Int64 value\nend\n"
       "function project() -> Int64\n  Box(value = 9).value\nend\n",
       true, "project", "Int64"},

      {"missing-result-annotation", "function f()\n  1\nend\n", false, {},
       {}},
      {"result-first-header", "Int64 f()\n  1\nend\n", false, {}, {}},
      {"old-colon-parameter",
       "function f(value : Int64) -> Int64\n  value\nend\n", false, {}, {}},
      {"malformed-result-annotation",
       "function f() Int64\n  1\nend\n", false, {}, {}},
      {"missing-result-type", "function f() ->\n  1\nend\n", false, {}, {}},
      {"nested-struct",
       "function f() -> Unit\n  struct Nested\n    Int64 value\n  end\nend\n",
       false, {}, {}},
      {"invalid-prefix-mutation",
       "function f() -> Unit\n  Int64 value = 0\n  ++value\nend\n", false,
       {}, {}},
      {"malformed-postfix-mutation",
       "function f() -> Unit\n  Int64 value = 0\n  value++++\nend\n", false,
       {}, {}},
      {"malformed-parameter", "function f(Int64) -> Unit\n  ()\nend\n",
       false, {}, {}},
      {"missing-function-terminator", "function f() -> Unit\n  ()\n", false,
       {}, {}},
      {"malformed-result-alternative",
       "function f() -> Int64 ? !\n  1\nend\n", false, {}, {}},
  };

  ContractMatrixReport report;
  std::set<std::string_view> names;
  auto expect = [&](bool condition, std::string_view caseName,
                    std::string_view assertion) {
    ++report.assertions;
    if (condition) return;
    ++report.failures;
    std::cerr << "SOURCE_SYNTAX_CONTRACT_FAIL case=" << caseName
              << " assertion=" << assertion << '\n';
  };

  for (const auto& test : cases) {
    ++report.uniqueCases;
    expect(names.insert(test.name).second, test.name, "unique-case-name");
    const auto parsed = parseDualJSource(test.source);
    expect(parsed.complete() == test.valid, test.name, "expected-validity");
    if (!test.valid) {
      expect(!parsed.diagnostics.empty(), test.name, "diagnostic-present");
      continue;
    }

    const SourceSyntaxNode* function = nullptr;
    for (const auto& root : parsed.roots)
      if (root->kind == SourceSyntaxKind::Function &&
          root->text == test.functionName)
        function = root.get();
    expect(function != nullptr, test.name, "expected-function-root");
    expect(function && function->resultType.has_value() &&
               function->resultType->spelling == test.resultType,
           test.name, "explicit-result-type");
  }
  return report;
}

} // namespace

int main() {
  if (!validStructureTestsHold() || !malformedTestsHold() ||
      !handleKeywordMigrationTestsHold() || !keywordCatalogTestsHold() ||
      !frozenFunctionHeaderPositivesHold() ||
      !frozenFunctionHeaderNegativesHold() ||
      !typedDeclarationTestsHold() || !structDeclarationTestsHold() ||
      !colonDeclarationRemovalTestsHold() || !mutationSugarTestsHold() ||
      !exactClassDeclarationTestsHold() ||
      !typeObservationSyntaxTestsHold() ||
      !parameterGrammarTestsHold() || !multilineDelimitedLayoutTestsHold() ||
      !numericErgonomicsSyntaxTestsHold() || !elseifSyntaxTestsHold())
    return 1;
  const auto contract = registeredContractMatrixHolds();
  if (contract.failures != 0) return 1;
  std::cout << "SOURCE_SYNTAX_TESTS_PASS legacy_groups=9"
            << " unique_contract_cases=" << contract.uniqueCases
            << " assertions=" << contract.assertions
            << " failures=" << contract.failures
            << " deterministic_repetitions=0\n";
  return 0;
}
