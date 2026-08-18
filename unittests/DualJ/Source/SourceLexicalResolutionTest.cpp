#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "DualJ/Source/SourceLexicalResolution.h"

using namespace dualj::source;

#ifndef DUALJ_SOURCE_FIXTURE_DIR
#error "DUALJ_SOURCE_FIXTURE_DIR must name the source fixture directory"
#endif

namespace {

static_assert(!std::is_same_v<LexicalScopeId,
                              dualj::semantics::CleanupScopeId>);
static_assert(!std::is_same_v<LexicalScopeId, dualj::semantics::BindingId>);
static_assert(!std::is_same_v<dualj::semantics::BindingId,
                              dualj::semantics::ValueInstanceId>);

std::size_t assertionCount = 0;
constexpr std::size_t fixtureCount = 3;
constexpr std::size_t formalLawCertificateCount = 64;

[[nodiscard]] bool expect(bool condition) {
  ++assertionCount;
  return condition;
}

[[nodiscard]] std::string fixture(std::string_view name) {
  std::ifstream input(std::string{DUALJ_SOURCE_FIXTURE_DIR} + "/" +
                      std::string{name});
  std::ostringstream contents;
  contents << input.rdbuf();
  return contents.str();
}

[[nodiscard]] const SourceLexicalCallableRecord*
callable(const SourceLexicalResolutionResult& result, std::string_view name) {
  for (const auto& candidate : result.callables)
    if (candidate.name == name) return &candidate;
  return nullptr;
}

[[nodiscard]] std::vector<const SourceLexicalDeclarationRecord*>
declarations(const SourceLexicalResolutionResult& result,
             LexicalCallableId owner,
             std::string_view name,
             SourceLexicalDeclarationKind kind) {
  std::vector<const SourceLexicalDeclarationRecord*> found;
  for (const auto& declaration : result.declarations) {
    if (declaration.callableOwner == owner && declaration.name == name &&
        declaration.kind == kind)
      found.push_back(&declaration);
  }
  return found;
}

[[nodiscard]] std::vector<const SourceLexicalResolutionRecord*>
resolutions(const SourceLexicalResolutionResult& result,
            LexicalCallableId owner,
            std::string_view name,
            SourceLexicalUseKind kind) {
  std::vector<const SourceLexicalResolutionRecord*> found;
  for (const auto& resolution : result.resolutions) {
    if (resolution.callableOwner == owner && resolution.name == name &&
        resolution.useKind == kind)
      found.push_back(&resolution);
  }
  return found;
}

[[nodiscard]] bool hasDiagnostic(const SourceLexicalResolutionResult& result,
                                 LexicalCallableId owner,
                                 SourceLexicalDiagnosticKind kind) {
  for (const auto& diagnostic : result.diagnostics)
    if (diagnostic.callableOwner == owner && diagnostic.kind == kind)
      return true;
  return false;
}

[[nodiscard]] bool bindingFixtureTestsHold() {
  const auto analysis =
      analyzeDualJSourceLexically(fixture("lexical_bindings.duj"));
  const auto& result = analysis.lexical;
  if (!expect(analysis.syntaxDiagnostics.empty())) return false;

  const auto* first = callable(result, "first_binding");
  const auto* reassignment = callable(result, "reassignment");
  const auto* branches = callable(result, "branch_bindings");
  const auto* shadow = callable(result, "explicit_shadow");
  const auto* loop = callable(result, "loop_shadow");
  const auto* discard = callable(result, "discard_scope");
  if (!expect(first && reassignment && branches && shadow && loop && discard))
    return false;

  const auto firstDeclarations = declarations(
      result, first->id, "x", SourceLexicalDeclarationKind::ImplicitVariable);
  const auto firstAssignments = resolutions(
      result, first->id, "x", SourceLexicalUseKind::AssignmentTarget);
  const auto firstUses =
      resolutions(result, first->id, "x", SourceLexicalUseKind::Identifier);
  if (!expect(firstDeclarations.size() == 1 && firstAssignments.size() == 1 &&
              firstUses.size() == 1) ||
      !expect(firstAssignments[0]->introducedImplicitBinding) ||
      !expect(firstAssignments[0]->binding == firstDeclarations[0]->binding &&
              firstUses[0]->binding == firstDeclarations[0]->binding))
    return false;

  const auto reassignmentDeclarations =
      declarations(result, reassignment->id, "x",
                   SourceLexicalDeclarationKind::ImplicitVariable);
  const auto reassignmentTargets = resolutions(
      result, reassignment->id, "x", SourceLexicalUseKind::AssignmentTarget);
  if (!expect(reassignmentDeclarations.size() == 1 &&
              reassignmentTargets.size() == 2) ||
      !expect(reassignmentTargets[0]->binding ==
                  reassignmentTargets[1]->binding &&
              reassignmentTargets[0]->introducedImplicitBinding &&
              !reassignmentTargets[1]->introducedImplicitBinding))
    return false;

  const auto branchDeclarations =
      declarations(result, branches->id, "x",
                   SourceLexicalDeclarationKind::ImplicitVariable);
  const auto branchTargets = resolutions(
      result, branches->id, "x", SourceLexicalUseKind::AssignmentTarget);
  const auto branchUses =
      resolutions(result, branches->id, "x", SourceLexicalUseKind::Identifier);
  if (!expect(branchDeclarations.size() == 2 && branchTargets.size() == 2 &&
              branchUses.size() == 1) ||
      !expect(branchDeclarations[0]->scope != branchDeclarations[1]->scope &&
              branchDeclarations[0]->binding !=
                  branchDeclarations[1]->binding) ||
      !expect(branchUses[0]->kind == SourceLexicalResolutionKind::Unresolved))
    return false;

  const auto outer = declarations(
      result, shadow->id, "x", SourceLexicalDeclarationKind::ImplicitVariable);
  const auto inner = declarations(
      result, shadow->id, "x", SourceLexicalDeclarationKind::ExplicitVariable);
  const auto shadowTargets = resolutions(
      result, shadow->id, "x", SourceLexicalUseKind::AssignmentTarget);
  const auto shadowUses =
      resolutions(result, shadow->id, "x", SourceLexicalUseKind::Identifier);
  if (!expect(outer.size() == 1 && inner.size() == 1 &&
              shadowTargets.size() == 2 && shadowUses.size() == 2) ||
      !expect(inner[0]->binding != outer[0]->binding &&
              inner[0]->shadowedDeclaration == outer[0]->id) ||
      !expect(shadowTargets[1]->binding == outer[0]->binding) ||
      !expect(shadowUses[0]->binding == inner[0]->binding &&
              shadowUses[1]->binding == outer[0]->binding))
    return false;

  const auto outerLoopX = declarations(
      result, loop->id, "x", SourceLexicalDeclarationKind::ImplicitVariable);
  const auto binder = declarations(result, loop->id, "x",
                                   SourceLexicalDeclarationKind::LoopBinder);
  const auto loopY = declarations(
      result, loop->id, "y", SourceLexicalDeclarationKind::ImplicitVariable);
  const auto loopXUses =
      resolutions(result, loop->id, "x", SourceLexicalUseKind::Identifier);
  const auto loopXTargets = resolutions(result, loop->id, "x",
                                        SourceLexicalUseKind::AssignmentTarget);
  const auto loopYUses =
      resolutions(result, loop->id, "y", SourceLexicalUseKind::Identifier);
  if (!expect(outerLoopX.size() == 1 && binder.size() == 1 &&
              loopY.size() == 1 && loopXUses.size() == 3 &&
              loopXTargets.size() == 2 && loopYUses.size() == 2) ||
      !expect(binder[0]->binding != outerLoopX[0]->binding &&
              binder[0]->shadowedDeclaration == outerLoopX[0]->id) ||
      !expect(loopXUses[0]->binding == outerLoopX[0]->binding &&
              loopXUses[1]->binding == binder[0]->binding &&
              loopXUses[2]->binding == outerLoopX[0]->binding) ||
      !expect(loopXTargets[1]->binding == binder[0]->binding) ||
      !expect(loopYUses.back()->kind ==
              SourceLexicalResolutionKind::Unresolved))
    return false;

  const auto discardX = declarations(
      result, discard->id, "x", SourceLexicalDeclarationKind::ImplicitVariable);
  const auto discardUses =
      resolutions(result, discard->id, "x", SourceLexicalUseKind::Identifier);
  return expect(discardX.size() == 1 && discardUses.size() == 1) &&
         expect(result.findScope(discardX[0]->scope)->kind ==
                SourceLexicalScopeKind::DiscardBlock) &&
         expect(discardUses[0]->kind ==
                SourceLexicalResolutionKind::Unresolved);
}

[[nodiscard]] bool functionFixtureTestsHold() {
  const auto analysis =
      analyzeDualJSourceLexically(fixture("lexical_functions.duj"));
  const auto& result = analysis.lexical;
  if (!expect(analysis.syntaxDiagnostics.empty())) return false;
  const auto* recursion = callable(result, "direct_recursion");
  const auto* prehoist = callable(result, "no_prehoist");
  const auto* read = callable(result, "inner_read");
  const auto* assignment = callable(result, "inner_assignment");
  const auto* collision = callable(result, "function_collision");
  const auto* invalid = callable(result, "invalid_symbol_assignment");
  const auto* innerParameter = callable(result, "inner_parameter");
  if (!expect(recursion && prehoist && read && assignment && collision &&
              invalid && innerParameter))
    return false;

  const auto recursionCalls =
      resolutions(result, recursion->id, "direct_recursion",
                  SourceLexicalUseKind::CallCallee);
  if (!expect(recursionCalls.size() == 1) ||
      !expect(recursionCalls[0]->kind ==
                  SourceLexicalResolutionKind::LexicalSymbol &&
              recursionCalls[0]->symbol.has_value() &&
              recursionCalls[0]->callableBoundaryCrossed))
    return false;

  const auto before = resolutions(result, prehoist->id, "later",
                                  SourceLexicalUseKind::CallCallee);
  if (!expect(before.size() == 1 &&
              before[0]->kind == SourceLexicalResolutionKind::Unresolved))
    return false;

  const auto captures =
      resolutions(result, read->id, "x", SourceLexicalUseKind::Identifier);
  const auto captureTargets = resolutions(
      result, assignment->id, "x", SourceLexicalUseKind::AssignmentTarget);
  if (!expect(captures.size() == 1 && captureTargets.size() == 1) ||
      !expect(captures[0]->kind ==
                  SourceLexicalResolutionKind::CaptureCandidate &&
              captures[0]->binding.has_value()) ||
      !expect(captureTargets[0]->kind ==
                  SourceLexicalResolutionKind::CaptureCandidate &&
              captureTargets[0]->binding.has_value()) ||
      !expect(hasDiagnostic(
          result, read->id,
          SourceLexicalDiagnosticKind::CaptureSemanticsUnavailable)) ||
      !expect(hasDiagnostic(
          result, assignment->id,
          SourceLexicalDiagnosticKind::CaptureSemanticsUnavailable)))
    return false;

  const auto collisionFunctions = declarations(
      result, collision->id, "x", SourceLexicalDeclarationKind::FunctionSymbol);
  const auto helperTargets = resolutions(
      result, invalid->id, "helper", SourceLexicalUseKind::AssignmentTarget);
  const auto innerParameters = declarations(
      result, innerParameter->id, "x", SourceLexicalDeclarationKind::Parameter);
  const auto innerParameterUses = resolutions(
      result, innerParameter->id, "x", SourceLexicalUseKind::Identifier);
  return expect(collisionFunctions.size() == 1 &&
                !collisionFunctions[0]->valid &&
                !collisionFunctions[0]->symbol.has_value()) &&
         expect(hasDiagnostic(
             result, collision->id,
             SourceLexicalDiagnosticKind::DuplicateBindingInScope)) &&
         expect(helperTargets.size() == 1 &&
                helperTargets[0]->kind ==
                    SourceLexicalResolutionKind::InvalidAssignmentTarget) &&
         expect(hasDiagnostic(
             result, invalid->id,
             SourceLexicalDiagnosticKind::AssignmentTargetResolutionError)) &&
         expect(innerParameters.size() == 1 &&
                innerParameterUses.size() == 1 &&
                innerParameterUses[0]->binding == innerParameters[0]->binding &&
                innerParameterUses[0]->kind ==
                    SourceLexicalResolutionKind::LocalBinding);
}

[[nodiscard]] bool declarationFixtureTestsHold() {
  const auto analysis =
      analyzeDualJSourceLexically(fixture("lexical_unreachable.duj"));
  const auto& result = analysis.lexical;
  if (!expect(analysis.syntaxDiagnostics.empty())) return false;
  const auto* unreachable = callable(result, "unreachable_duplicate");
  const auto* parameter = callable(result, "parameter_rules");
  const auto* duplicate = callable(result, "parameter_duplicate");
  const auto* initializer = callable(result, "initializer_before_declaration");
  if (!expect(unreachable && parameter && duplicate && initializer))
    return false;

  const auto unreachableX =
      declarations(result, unreachable->id, "x",
                   SourceLexicalDeclarationKind::ExplicitVariable);
  if (!expect(unreachableX.size() == 2 && unreachableX[0]->valid &&
              !unreachableX[1]->valid) ||
      !expect(unreachableX[0]->binding.has_value() &&
              !unreachableX[1]->binding.has_value()) ||
      !expect(
          hasDiagnostic(result, unreachable->id,
                        SourceLexicalDiagnosticKind::DuplicateBindingInScope)))
    return false;

  const auto parameterX = declarations(result, parameter->id, "x",
                                       SourceLexicalDeclarationKind::Parameter);
  const auto parameterTargets = resolutions(
      result, parameter->id, "x", SourceLexicalUseKind::AssignmentTarget);
  const auto parameterUses =
      resolutions(result, parameter->id, "x", SourceLexicalUseKind::Identifier);
  if (!expect(parameterX.size() == 1 && parameterTargets.size() == 1 &&
              parameterUses.size() == 1) ||
      !expect(parameterTargets[0]->binding == parameterX[0]->binding &&
              parameterUses[0]->binding == parameterX[0]->binding))
    return false;

  if (!expect(
          hasDiagnostic(result, duplicate->id,
                        SourceLexicalDiagnosticKind::DuplicateBindingInScope)))
    return false;

  const auto outer =
      declarations(result, initializer->id, "x",
                   SourceLexicalDeclarationKind::ImplicitVariable);
  const auto inner =
      declarations(result, initializer->id, "x",
                   SourceLexicalDeclarationKind::ExplicitVariable);
  const auto uses = resolutions(result, initializer->id, "x",
                                SourceLexicalUseKind::Identifier);
  return expect(outer.size() == 1 && inner.size() == 1 && uses.size() == 3) &&
         expect(uses[0]->binding == outer[0]->binding &&
                uses[1]->binding == inner[0]->binding &&
                uses[2]->binding == outer[0]->binding) &&
         expect(inner[0]->shadowedDeclaration == outer[0]->id);
}

[[nodiscard]] bool focusedLawTestsHold() {
  constexpr std::string_view source = R"duj(function laws(Bool flag) -> Int64
  before
  before = 1
  Int64 u
  u
  Int64 shared
  if flag
    shared = 1
  else
    shared = 2
  end
  while flag
    local = shared
  end
  local
end

function shadow_chain(Bool flag) -> Int64
  x = 1
  if flag
    Int64 x = x
    while flag
      Int64 x = x
      x
    end
    x
  end
  x
end
function external_mask() -> Int64
  touch = 1
  touch()
end
)duj";
  const auto analysis = analyzeDualJSourceLexically(source);
  const auto& result = analysis.lexical;
  const auto* laws = callable(result, "laws");
  const auto* chain = callable(result, "shadow_chain");
  const auto* mask = callable(result, "external_mask");
  if (!expect(analysis.syntaxDiagnostics.empty() && laws && chain && mask))
    return false;

  const auto beforeUses =
      resolutions(result, laws->id, "before", SourceLexicalUseKind::Identifier);
  const auto beforeTargets = resolutions(
      result, laws->id, "before", SourceLexicalUseKind::AssignmentTarget);
  const auto uDeclarations = declarations(
      result, laws->id, "u", SourceLexicalDeclarationKind::ExplicitVariable);
  const auto uUses =
      resolutions(result, laws->id, "u", SourceLexicalUseKind::Identifier);
  const auto sharedTargets = resolutions(
      result, laws->id, "shared", SourceLexicalUseKind::AssignmentTarget);
  const auto localUses =
      resolutions(result, laws->id, "local", SourceLexicalUseKind::Identifier);
  if (!expect(beforeUses.size() == 1 && beforeTargets.size() == 1 &&
              beforeUses[0]->kind == SourceLexicalResolutionKind::Unresolved) ||
      !expect(beforeTargets[0]->introducedImplicitBinding) ||
      !expect(uDeclarations.size() == 1 && uUses.size() == 1 &&
              uUses[0]->binding == uDeclarations[0]->binding) ||
      !expect(sharedTargets.size() == 2 &&
              sharedTargets[0]->binding == sharedTargets[1]->binding) ||
      !expect(localUses.size() == 1 &&
              localUses[0]->kind == SourceLexicalResolutionKind::Unresolved))
    return false;

  const auto chainX = declarations(
      result, chain->id, "x", SourceLexicalDeclarationKind::ImplicitVariable);
  const auto explicitX = declarations(
      result, chain->id, "x", SourceLexicalDeclarationKind::ExplicitVariable);
  const auto maskCalls = resolutions(
      result, mask->id, "touch", SourceLexicalUseKind::CallCallee);
  return expect(chainX.size() == 1 && explicitX.size() == 2) &&
         expect(explicitX[0]->shadowedDeclaration == chainX[0]->id &&
                explicitX[1]->shadowedDeclaration == explicitX[0]->id) &&
         expect(chainX[0]->binding != explicitX[0]->binding &&
                explicitX[0]->binding != explicitX[1]->binding) &&
         expect(maskCalls.size() == 1 &&
                maskCalls[0]->kind ==
                    SourceLexicalResolutionKind::LocalBinding);
}

[[nodiscard]] std::string
graphSignature(const SourceLexicalResolutionResult& result) {
  std::ostringstream signature;
  for (const auto& scope : result.scopes)
    signature << 'S' << scope.id.value() << ':' << static_cast<int>(scope.kind)
              << ':' << (scope.parent ? scope.parent->value() : 0) << ';';
  for (const auto& declaration : result.declarations)
    signature << 'D' << declaration.id.value() << ':' << declaration.name << ':'
              << static_cast<int>(declaration.kind) << ':'
              << declaration.scope.value() << ':'
              << (declaration.binding ? declaration.binding->value() : 0) << ':'
              << declaration.valid << ';';
  for (const auto& resolution : result.resolutions)
    signature << 'R' << resolution.name << ':'
              << static_cast<int>(resolution.useKind) << ':'
              << static_cast<int>(resolution.kind) << ':'
              << (resolution.binding ? resolution.binding->value() : 0) << ':'
              << resolution.span.begin.offset << ';';
  return signature.str();
}

[[nodiscard]] bool isAncestor(const SourceLexicalResolutionResult& result,
                              LexicalScopeId ancestor,
                              LexicalScopeId descendant) {
  auto cursor = std::optional<LexicalScopeId>{descendant};
  while (cursor.has_value()) {
    if (*cursor == ancestor) return true;
    const auto* scope = result.findScope(*cursor);
    if (scope == nullptr) return false;
    cursor = scope->parent;
  }
  return false;
}

[[nodiscard]] bool formalLawCertificatesHold() {
  for (std::size_t certificate = 0; certificate < formalLawCertificateCount;
       ++certificate) {
    const std::string name = "n" + std::to_string(certificate);
    const bool childShadow = (certificate & 1U) != 0;
    const bool grandchildShadow = (certificate & 2U) != 0;
    std::string source =
        "function certificate(Bool flag) -> Int64\n  " + name + " = 1\n  if flag\n    ";
    source += childShadow ? "Int64 " + name + " = " + name : name + " = " + name;
    source += "\n    while flag\n      ";
    source +=
        grandchildShadow ? "Int64 " + name + " = " + name : name + " = " + name;
    source += "\n      " + name + "\n    end\n    " + name + "\n  end\n  " +
              name + "\nend\n";
    const auto first = analyzeDualJSourceLexically(source);
    const auto second = analyzeDualJSourceLexically(source);
    if (!expect(first.syntaxDiagnostics.empty() &&
                second.syntaxDiagnostics.empty()) ||
        !expect(graphSignature(first.lexical) ==
                graphSignature(second.lexical)))
      return false;

    for (std::size_t i = 0; i < first.lexical.declarations.size(); ++i) {
      const auto& lhs = first.lexical.declarations[i];
      if (!lhs.valid) continue;
      for (std::size_t j = i + 1; j < first.lexical.declarations.size(); ++j) {
        const auto& rhs = first.lexical.declarations[j];
        if (!rhs.valid) continue;
        if (!expect(!(lhs.scope == rhs.scope && lhs.name == rhs.name)) ||
            !expect(!lhs.binding.has_value() || !rhs.binding.has_value() ||
                    lhs.binding != rhs.binding))
          return false;
      }
      if (lhs.shadowedDeclaration.has_value()) {
        const auto* shadowed =
            first.lexical.findDeclaration(*lhs.shadowedDeclaration);
        if (!expect(shadowed != nullptr && shadowed->name == lhs.name) ||
            !expect(isAncestor(first.lexical, shadowed->scope, lhs.scope)))
          return false;
      }
    }
  }
  return true;
}

} // namespace

int main() {
  if (!bindingFixtureTestsHold() || !functionFixtureTestsHold() ||
      !declarationFixtureTestsHold() || !focusedLawTestsHold() ||
      !formalLawCertificatesHold())
    return 1;
  std::cout << "SOURCE_LEXICAL_RESOLUTION_TESTS_PASS assertions="
            << assertionCount << " fixtures=" << fixtureCount
            << " formal_law_certificates=" << formalLawCertificateCount << "\n";
  return 0;
}
