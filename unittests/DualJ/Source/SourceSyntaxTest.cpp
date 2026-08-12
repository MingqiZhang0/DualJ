#include <iostream>
#include <string_view>

#include "DualJ/Source/SourceSyntax.h"

using namespace dualj::source;

namespace {

[[nodiscard]] bool validStructureTestsHold() {
  constexpr std::string_view source = R"duj(function branch(flag: Bool) -> Int64
    if flag
        1
    else
        return 2
    end
end

function loop_unit()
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
      {"function f()\n  1\n", SourceSyntaxDiagnosticKind::MissingEnd},
      {"function f()\n  return +\nend\n",
       SourceSyntaxDiagnosticKind::ExpectedExpression},
      {"function f()\n  discard\n    1\n",
       SourceSyntaxDiagnosticKind::MissingEnd},
      {"function f()\n  discard +\nend\n",
       SourceSyntaxDiagnosticKind::ExpectedExpression},
      {"else\n", SourceSyntaxDiagnosticKind::UnmatchedElse},
      {"function outer()\n function inner(\n end\nend\n",
       SourceSyntaxDiagnosticKind::ExpectedIdentifier},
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
      parseDualJSource("function f(x: Mystery) -> UnknownResult\n  ()\nend\n");
  if (!unknownTypes.complete() || unknownTypes.roots.size() != 1) return false;
  const auto& function = *unknownTypes.roots.front();
  if (!function.parameters.front().type.has_value() ||
      function.parameters.front().type->spelling != "Mystery" ||
      !function.resultType.has_value() ||
      function.resultType->spelling != "UnknownResult")
    return false;
  return true;
}

[[nodiscard]] bool typedDeclarationTestsHold() {
  const auto parsed = parseDualJSource(R"duj(function declarations()
  x: Int64
  y: Float64 = 2.0
end
)duj");
  if (!parsed.complete() || parsed.roots.size() != 1) return false;
  const auto& body = *parsed.roots[0]->children[0];
  if (body.children.size() != 2) return false;
  const auto& x = *body.children[0];
  const auto& y = *body.children[1];
  return x.kind == SourceSyntaxKind::VariableDeclaration && x.text == "x" &&
         x.nameSpan.has_value() && x.resultType.has_value() &&
         x.resultType->spelling == "Int64" && x.children.empty() &&
         y.kind == SourceSyntaxKind::VariableDeclaration && y.text == "y" &&
         y.nameSpan.has_value() && y.resultType.has_value() &&
         y.resultType->spelling == "Float64" && y.children.size() == 1 &&
         y.children[0]->kind == SourceSyntaxKind::FloatLiteral;
}

} // namespace

int main() {
  if (!validStructureTestsHold() || !malformedTestsHold() ||
      !typedDeclarationTestsHold())
    return 1;
  std::cout << "SOURCE_SYNTAX_TESTS_PASS cases=12\n";
  return 0;
}
