#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "DualJ/Source/StructuredControlAssignmentSummary.h"

using namespace dualj::source;
using dualj::semantics::BindingId;
using dualj::source::detail::StructuredControlAssignmentSummary;

namespace {

std::size_t assertionCount = 0;

[[nodiscard]] bool expect(bool condition) {
  ++assertionCount;
  if (!condition)
    std::cerr << "assertion " << assertionCount << " failed\n";
  return condition;
}

[[nodiscard]] SourceSpan span(std::size_t offset,
                              std::uint32_t line = 1,
                              std::uint32_t column = 1) {
  return SourceSpan{SourcePosition{offset, line, column},
                    SourcePosition{offset + 1, line, column + 1}};
}

using Node = std::unique_ptr<SourceSyntaxNode>;

[[nodiscard]] Node node(SourceSyntaxKind kind, std::size_t offset,
                        std::vector<Node> children = {}) {
  auto result = std::make_unique<SourceSyntaxNode>();
  result->kind = kind;
  result->span = span(offset);
  result->children = std::move(children);
  return result;
}

[[nodiscard]] SourceLexicalResolutionRecord
assignmentTarget(const SourceSyntaxNode &assignment,
                 std::optional<BindingId> binding,
                 SourceLexicalResolutionKind kind =
                     SourceLexicalResolutionKind::LocalBinding) {
  const auto name = binding.has_value()
                        ? (assignment.text.empty()
                               ? "binding_" +
                                     std::to_string(binding->value())
                               : assignment.text)
                        : "unresolved";
  return SourceLexicalResolutionRecord{
      SourceLexicalUseKind::AssignmentTarget,
      kind,
      LexicalNameKey::ordinary(name),
      name,
      assignment.nameSpan.value_or(assignment.span),
      LexicalScopeId{1},
      LexicalCallableId{1},
      LexicalDeclarationId{1},
      binding,
      std::nullopt,
      false,
      false};
}

[[nodiscard]] bool oldOracle(const SourceSyntaxNode &node,
                             const SourceLexicalResolutionResult &lexical,
                             BindingId binding, SourcePosition use,
                             bool insideControl = false) {
  const bool childInside = insideControl || node.kind == SourceSyntaxKind::If ||
                           node.kind == SourceSyntaxKind::For ||
                           node.kind == SourceSyntaxKind::While ||
                           node.kind == SourceSyntaxKind::ResultHandler;
  if ((node.kind == SourceSyntaxKind::Assignment ||
       node.kind == SourceSyntaxKind::CompoundAssignment ||
       node.kind == SourceSyntaxKind::IncrementStatement) &&
      insideControl && node.span.begin.offset < use.offset) {
    const auto *target = lexical.findResolution(
        node.nameSpan.value_or(node.span),
        SourceLexicalUseKind::AssignmentTarget);
    if (target != nullptr && target->binding == binding)
      return true;
  }
  for (const auto &child : node.children)
    if (oldOracle(*child, lexical, binding, use, childInside))
      return true;
  return false;
}

[[nodiscard]] bool agrees(const StructuredControlAssignmentSummary &summary,
                          const SourceSyntaxNode &function,
                          const SourceLexicalResolutionResult &lexical,
                          BindingId binding, SourcePosition use,
                          bool expected) {
  const bool oldResult = oldOracle(function, lexical, binding, use);
  const bool newResult = summary.bindingAssignedBefore(binding, use);
  return expect(oldResult == expected) && expect(newResult == expected) &&
         expect(oldResult == newResult);
}

[[nodiscard]] bool focusedSyntheticCasesHold() {
  const BindingId outsideOnly{1};
  const BindingId ifBinding{2};
  const BindingId whileBinding{3};
  const BindingId forBinding{4};
  const BindingId handlerBinding{5};
  const BindingId compoundBinding{6};
  const BindingId incrementBinding{7};
  const BindingId declarationBinding{8};
  const BindingId outerShadowed{9};
  const BindingId innerShadowing{10};
  const BindingId unresolvedBinding{11};
  const BindingId initializerOnly{12};
  const BindingId innerUnassigned{13};
  const BindingId whileDirect{14};
  const BindingId resultCaseDirect{15};

  std::vector<SourceLexicalResolutionRecord> resolutions;
  auto resolvedAssignment = [&](SourceSyntaxKind kind, std::size_t offset,
                                BindingId binding,
                                std::string name = {}) {
    auto result = node(kind, offset);
    result->text = std::move(name);
    resolutions.push_back(assignmentTarget(*result, binding));
    return result;
  };

  std::vector<Node> body;
  body.push_back(resolvedAssignment(SourceSyntaxKind::Assignment, 10,
                                    outsideOnly, "x"));
  body.push_back(resolvedAssignment(SourceSyntaxKind::Assignment, 15,
                                    innerUnassigned, "y"));
  body.push_back(
      resolvedAssignment(SourceSyntaxKind::Assignment, 18, ifBinding));

  std::vector<Node> ifBody;
  ifBody.push_back(
      resolvedAssignment(SourceSyntaxKind::Assignment, 30, ifBinding));
  ifBody.push_back(
      resolvedAssignment(SourceSyntaxKind::Assignment, 40, outerShadowed,
                         "y"));
  ifBody.push_back(
      resolvedAssignment(SourceSyntaxKind::Assignment, 45, innerShadowing,
                         "x"));
  ifBody.push_back(resolvedAssignment(SourceSyntaxKind::CompoundAssignment,
                                      50, compoundBinding));
  ifBody.push_back(resolvedAssignment(SourceSyntaxKind::IncrementStatement,
                                      60, incrementBinding));
  auto declaration = node(SourceSyntaxKind::VariableDeclaration, 65);
  resolutions.push_back(assignmentTarget(*declaration, declarationBinding));
  ifBody.push_back(std::move(declaration));
  body.push_back(node(SourceSyntaxKind::If, 20, std::move(ifBody)));

  std::vector<Node> nestedIf;
  nestedIf.push_back(
      resolvedAssignment(SourceSyntaxKind::Assignment, 80, whileBinding));
  std::vector<Node> whileBody;
  whileBody.push_back(node(SourceSyntaxKind::If, 75, std::move(nestedIf)));
  whileBody.push_back(
      resolvedAssignment(SourceSyntaxKind::Assignment, 85, whileDirect));
  body.push_back(node(SourceSyntaxKind::While, 70, std::move(whileBody)));

  std::vector<Node> forBody;
  forBody.push_back(
      resolvedAssignment(SourceSyntaxKind::Assignment, 100, forBinding));
  body.push_back(node(SourceSyntaxKind::For, 90, std::move(forBody)));

  std::vector<Node> resultCaseBody;
  resultCaseBody.push_back(resolvedAssignment(
      SourceSyntaxKind::Assignment, 115, resultCaseDirect));
  std::vector<Node> handlerWhileBody;
  handlerWhileBody.push_back(resolvedAssignment(
      SourceSyntaxKind::Assignment, 130, handlerBinding));
  resultCaseBody.push_back(
      node(SourceSyntaxKind::While, 120, std::move(handlerWhileBody)));
  std::vector<Node> handlerBody;
  handlerBody.push_back(
      node(SourceSyntaxKind::ResultCase, 110, std::move(resultCaseBody)));
  body.push_back(
      node(SourceSyntaxKind::ResultHandler, 105, std::move(handlerBody)));

  auto unresolved = node(SourceSyntaxKind::Assignment, 140);
  std::vector<Node> unresolvedBody;
  unresolvedBody.push_back(std::move(unresolved));
  body.push_back(node(SourceSyntaxKind::If, 135, std::move(unresolvedBody)));

  auto invalid = node(SourceSyntaxKind::Assignment, 150);
  resolutions.push_back(assignmentTarget(
      *invalid, std::nullopt,
      SourceLexicalResolutionKind::InvalidAssignmentTarget));
  std::vector<Node> invalidBody;
  invalidBody.push_back(std::move(invalid));
  body.push_back(node(SourceSyntaxKind::If, 145, std::move(invalidBody)));

  auto headerAssignment = resolvedAssignment(
      SourceSyntaxKind::Assignment, 155, initializerOnly);
  auto whileWithInitializer = node(SourceSyntaxKind::While, 160);
  whileWithInitializer->whileInitializer = std::move(headerAssignment);
  body.push_back(std::move(whileWithInitializer));

  body.push_back(
      resolvedAssignment(SourceSyntaxKind::Assignment, 170, ifBinding));
  std::vector<Node> laterIfBody;
  laterIfBody.push_back(
      resolvedAssignment(SourceSyntaxKind::Assignment, 180, ifBinding));
  body.push_back(node(SourceSyntaxKind::If, 175, std::move(laterIfBody)));

  std::vector<Node> sequence;
  sequence.push_back(node(SourceSyntaxKind::Sequence, 5, std::move(body)));
  auto function = node(SourceSyntaxKind::Function, 0, std::move(sequence));
  function->span.end = SourcePosition{200, 20, 1};

  const SourceLexicalResolutionResult lexical{std::move(resolutions)};
  const auto summary =
      StructuredControlAssignmentSummary::build(*function, lexical);

  bool ok = true;
  ok &= expect(summary.containsStructuredControl());
  // Empty/no-control, top-level exclusion, strict position, before/after,
  // all eligible mutation kinds, nesting, handlers/cases, and shadowing.
  ok &= agrees(summary, *function, lexical, outsideOnly,
               SourcePosition{199, 99, 99}, false);
  ok &= agrees(summary, *function, lexical, ifBinding,
               SourcePosition{29, 99, 99}, false);
  ok &= agrees(summary, *function, lexical, ifBinding,
               SourcePosition{30, 500, 500}, false);
  ok &= agrees(summary, *function, lexical, ifBinding,
               SourcePosition{31, 1, 1}, true);
  ok &= agrees(summary, *function, lexical, whileBinding,
               SourcePosition{81, 1, 1}, true);
  ok &= agrees(summary, *function, lexical, whileDirect,
               SourcePosition{86, 1, 1}, true);
  ok &= agrees(summary, *function, lexical, forBinding,
               SourcePosition{101, 1, 1}, true);
  ok &= agrees(summary, *function, lexical, handlerBinding,
               SourcePosition{131, 1, 1}, true);
  ok &= agrees(summary, *function, lexical, resultCaseDirect,
               SourcePosition{116, 1, 1}, true);
  ok &= agrees(summary, *function, lexical, compoundBinding,
               SourcePosition{51, 1, 1}, true);
  ok &= agrees(summary, *function, lexical, incrementBinding,
               SourcePosition{61, 1, 1}, true);
  ok &= agrees(summary, *function, lexical, declarationBinding,
               SourcePosition{199, 1, 1}, false);
  ok &= agrees(summary, *function, lexical, outerShadowed,
               SourcePosition{41, 1, 1}, true);
  ok &= agrees(summary, *function, lexical, outerShadowed,
               SourcePosition{40, 700, 700}, false);
  ok &= agrees(summary, *function, lexical, innerShadowing,
               SourcePosition{44, 1, 1}, false);
  ok &= agrees(summary, *function, lexical, innerShadowing,
               SourcePosition{46, 1, 1}, true);
  ok &= agrees(summary, *function, lexical, outsideOnly,
               SourcePosition{46, 1, 1}, false);
  ok &= agrees(summary, *function, lexical, innerUnassigned,
               SourcePosition{41, 1, 1}, false);
  ok &= agrees(summary, *function, lexical, unresolvedBinding,
               SourcePosition{199, 1, 1}, false);
  ok &= agrees(summary, *function, lexical, initializerOnly,
               SourcePosition{199, 1, 1}, false);
  ok &= agrees(summary, *function, lexical, ifBinding,
               function->span.begin, false);
  ok &= expect(summary.factCount() == 10);

  const auto copied = summary;
  ok &= expect(copied.bindingAssignedBefore(ifBinding,
                                            SourcePosition{31, 1, 1}));
  auto assigned = StructuredControlAssignmentSummary{};
  assigned = copied;
  ok &= expect(assigned.bindingAssignedBefore(handlerBinding,
                                               SourcePosition{131, 1, 1}));
  auto moved = std::move(assigned);
  ok &= expect(moved.bindingAssignedBefore(compoundBinding,
                                            SourcePosition{51, 1, 1}));
  auto moveAssigned = StructuredControlAssignmentSummary{};
  moveAssigned = StructuredControlAssignmentSummary::build(*function, lexical);
  ok &= expect(moveAssigned.bindingAssignedBefore(incrementBinding,
                                                   SourcePosition{61, 1, 1}));

  const SourceLexicalResolutionResult emptyLexical;
  auto emptyFunction = node(SourceSyntaxKind::Function, 300);
  emptyFunction->span.end = SourcePosition{400, 1, 1};
  const auto emptySummary = StructuredControlAssignmentSummary::build(
      *emptyFunction, emptyLexical);
  ok &= expect(!emptySummary.containsStructuredControl());
  ok &= agrees(emptySummary, *emptyFunction, emptyLexical, BindingId{999},
               SourcePosition{399, 1, 1}, false);
  return ok;
}

[[nodiscard]] const SourceSyntaxNode *functionNamed(
    const SourceParseResult &parsed, std::string_view name) {
  for (const auto &root : parsed.roots)
    if (root->kind == SourceSyntaxKind::Function && root->text == name)
      return root.get();
  return nullptr;
}

[[nodiscard]] const SourceLexicalResolutionRecord *resolutionNamed(
    const SourceLexicalResolutionResult &lexical,
    std::string_view name, SourceLexicalUseKind useKind,
    SourceSpan within) {
  for (const auto &resolution : lexical.resolutionRecords())
    if (resolution.name == name && resolution.useKind == useKind &&
        resolution.span.begin.offset >= within.begin.offset &&
        resolution.span.end.offset <= within.end.offset)
      return &resolution;
  return nullptr;
}

[[nodiscard]] bool parsedProgramAndFunctionIsolationHold() {
  constexpr std::string_view source = R"duj(
function first() -> Int64
  Int64 x = 0
  if true
    x = 1
  end
  x
end

function second() -> Int64
  Int64 x = 2
  x
end

function recursive(Int64 n) -> Int64
  if n < 1
    return n
  end
  recursive(n - 1)
end
)duj";
  const auto parsed = parseDualJSource(source);
  if (!expect(parsed.complete()))
    return false;
  const auto lexical = resolveSourceSyntaxLexically(parsed);
  if (!expect(lexical.diagnostics.empty()))
    return false;

  const auto *first = functionNamed(parsed, "first");
  const auto *second = functionNamed(parsed, "second");
  const auto *recursive = functionNamed(parsed, "recursive");
  if (!expect(first != nullptr && second != nullptr && recursive != nullptr))
    return false;

  const auto *firstAssignment = resolutionNamed(
      lexical, "x", SourceLexicalUseKind::AssignmentTarget, first->span);
  const auto *secondUse = resolutionNamed(
      lexical, "x", SourceLexicalUseKind::Identifier, second->span);
  const auto *recursiveUse = resolutionNamed(
      lexical, "n", SourceLexicalUseKind::Identifier, recursive->span);
  if (!expect(firstAssignment != nullptr && firstAssignment->binding.has_value() &&
              secondUse != nullptr && secondUse->binding.has_value() &&
              recursiveUse != nullptr && recursiveUse->binding.has_value()))
    return false;

  const auto firstSummary =
      StructuredControlAssignmentSummary::build(*first, lexical);
  const auto secondSummary =
      StructuredControlAssignmentSummary::build(*second, lexical);
  const auto recursiveSummary =
      StructuredControlAssignmentSummary::build(*recursive, lexical);

  bool ok = true;
  ok &= expect(firstSummary.containsStructuredControl());
  ok &= expect(!secondSummary.containsStructuredControl());
  ok &= expect(recursiveSummary.containsStructuredControl());
  ok &= agrees(firstSummary, *first, lexical, *firstAssignment->binding,
               first->span.end, true);
  ok &= agrees(secondSummary, *second, lexical, *secondUse->binding,
               second->span.end, false);
  ok &= agrees(recursiveSummary, *recursive, lexical,
               *recursiveUse->binding, recursive->span.end, false);
  ok &= expect(!firstSummary.bindingAssignedBefore(
      *secondUse->binding, first->span.end));
  ok &= expect(!secondSummary.bindingAssignedBefore(
      *firstAssignment->binding, second->span.end));
  return ok;
}

} // namespace

int main() {
  if (!focusedSyntheticCasesHold() ||
      !parsedProgramAndFunctionIsolationHold())
    return 1;
  std::cout << "STRUCTURED_CONTROL_ASSIGNMENT_SUMMARY_TESTS_PASS assertions="
            << assertionCount << "\n";
  return 0;
}
