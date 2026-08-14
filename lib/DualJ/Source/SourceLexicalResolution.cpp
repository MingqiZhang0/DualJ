#include "DualJ/Source/SourceLexicalResolution.h"

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <type_traits>
#include <unordered_map>
#include <utility>

namespace dualj::source {

const SourceLexicalScopeRecord*
SourceLexicalResolutionResult::findScope(LexicalScopeId id) const {
  for (const auto& scope : scopes)
    if (scope.id == id) return &scope;
  return nullptr;
}

const SourceLexicalDeclarationRecord*
SourceLexicalResolutionResult::findDeclaration(LexicalDeclarationId id) const {
  for (const auto& declaration : declarations)
    if (declaration.id == id) return &declaration;
  return nullptr;
}

const SourceLexicalDeclarationRecord*
SourceLexicalResolutionResult::findDeclarationForBinding(
    semantics::BindingId id) const {
  for (const auto& declaration : declarations)
    if (declaration.binding == id) return &declaration;
  return nullptr;
}

const SourceLexicalResolutionRecord*
SourceLexicalResolutionResult::findResolution(SourceSpan span,
                                              SourceLexicalUseKind kind) const {
  for (const auto& resolution : resolutions)
    if (resolution.span == span && resolution.useKind == kind)
      return &resolution;
  return nullptr;
}

const SourceLexicalCallableRecord*
SourceLexicalResolutionResult::findCallable(SourceSpan functionSpan) const {
  for (const auto& callable : callables)
    if (callable.span == functionSpan) return &callable;
  return nullptr;
}

const MathematicalPresentationDescriptor*
SourceLexicalResolutionResult::findMathematicalOccurrence(
    SourceSpan span) const {
  for (const auto& occurrence : mathematicalOccurrences)
    if (occurrence.span == span) return &occurrence;
  return nullptr;
}

static_assert(!std::is_same_v<LexicalScopeId, semantics::BindingId>);
static_assert(!std::is_same_v<LexicalScopeId, semantics::CleanupScopeId>);
static_assert(!std::is_same_v<semantics::BindingId,
                              semantics::ValueInstanceId>);
static_assert(!std::is_same_v<MathematicalOccurrenceId,
                              semantics::BindingId>);

namespace {

struct ScopeState {
  SourceLexicalScopeRecord record;
  std::unordered_map<LexicalNameKey, LexicalDeclarationId, LexicalNameKeyHash>
      names;
};

struct LookupResult {
  const SourceLexicalDeclarationRecord* declaration = nullptr;
  bool callableBoundaryCrossed = false;
};

class Resolver {
public:
  [[nodiscard]] SourceLexicalResolutionResult
  run(const SourceParseResult& parsed) {
    const auto program =
        createScope(SourceLexicalScopeKind::ProgramRoot, programSpan(parsed),
                    std::nullopt, std::nullopt, false);
    for (const auto& root : parsed.roots)
      visitNode(*root, program);
    result_.scopes.reserve(scopes_.size());
    for (auto& scope : scopes_)
      result_.scopes.push_back(std::move(scope.record));
    std::sort(result_.mathematicalOccurrences.begin(),
              result_.mathematicalOccurrences.end(),
              [](const auto& lhs, const auto& rhs) {
                return lhs.span.begin.offset < rhs.span.begin.offset;
              });
    std::uint64_t occurrence = 1;
    for (auto& descriptor : result_.mathematicalOccurrences)
      descriptor.occurrence = MathematicalOccurrenceId{occurrence++};
    return std::move(result_);
  }

private:
  [[nodiscard]] static SourceSpan programSpan(const SourceParseResult& parsed) {
    if (parsed.roots.empty()) return SourceSpan{};
    return SourceSpan{parsed.roots.front()->span.begin,
                      parsed.roots.back()->span.end};
  }

  [[nodiscard]] LexicalScopeId
  createScope(SourceLexicalScopeKind kind,
              SourceSpan span,
              std::optional<LexicalScopeId> parent,
              std::optional<LexicalCallableId> callableOwner,
              bool parentCrossesCallableBoundary) {
    const auto id = LexicalScopeId{nextScope_++};
    scopes_.push_back(
        ScopeState{SourceLexicalScopeRecord{id,
                                            kind,
                                            span,
                                            parent,
                                            callableOwner,
                                            parentCrossesCallableBoundary,
                                            {}},
                   {}});
    return id;
  }

  [[nodiscard]] ScopeState& scopeState(LexicalScopeId id) {
    for (auto& scope : scopes_)
      if (scope.record.id == id) return scope;
    std::abort();
  }

  [[nodiscard]] const ScopeState& scopeState(LexicalScopeId id) const {
    for (const auto& scope : scopes_)
      if (scope.record.id == id) return scope;
    std::abort();
  }

  [[nodiscard]] const SourceLexicalDeclarationRecord*
  declaration(LexicalDeclarationId id) const {
    for (const auto& candidate : result_.declarations)
      if (candidate.id == id) return &candidate;
    return nullptr;
  }

  [[nodiscard]] LookupResult lookup(LexicalScopeId scope,
                                    const LexicalNameKey& name) const {
    auto cursor = std::optional<LexicalScopeId>{scope};
    bool crossed = false;
    while (cursor.has_value()) {
      const auto& state = scopeState(*cursor);
      const auto position = state.names.find(name);
      if (position != state.names.end())
        return LookupResult{declaration(position->second), crossed};
      if (state.record.parentCrossesCallableBoundary) crossed = true;
      cursor = state.record.parent;
    }
    return {};
  }

  [[nodiscard]] std::optional<LexicalDeclarationId>
  nearestOuterDeclaration(LexicalScopeId scope,
                          const LexicalNameKey& name) const {
    const auto& current = scopeState(scope).record;
    if (!current.parent.has_value()) return std::nullopt;
    const auto found = lookup(*current.parent, name);
    if (found.declaration == nullptr) return std::nullopt;
    return found.declaration->id;
  }

  [[nodiscard]] SourceLexicalDeclarationRecord&
  declareName(LexicalScopeId scope,
              LexicalNameKey nameKey,
              std::string name,
              SourceLexicalDeclarationKind kind,
              SourceSpan span,
              bool assignable) {
    auto& state = scopeState(scope);
    const auto id = LexicalDeclarationId{nextDeclaration_++};
    const auto duplicate = state.names.find(nameKey);
    SourceLexicalDeclarationRecord record{id,
                                          std::move(nameKey),
                                          std::move(name),
                                          kind,
                                          span,
                                          scope,
                                          state.record.callableOwner,
                                          nextOrdinal_++,
                                          std::nullopt,
                                          std::nullopt,
                                          std::nullopt,
                                          assignable,
                                          duplicate == state.names.end()};
    if (record.valid) {
      record.shadowedDeclaration =
          nearestOuterDeclaration(scope, record.nameKey);
      if (assignable) record.binding = semantics::BindingId{nextBinding_++};
      else record.symbol = CallableSymbolId{nextSymbol_++};
      state.names.emplace(record.nameKey, id);
    } else {
      result_.diagnostics.push_back(SourceLexicalDiagnostic{
          SourceLexicalDiagnosticKind::DuplicateBindingInScope, span,
          "name is already declared in this lexical scope",
          state.record.callableOwner, duplicate->second});
    }
    state.record.declarations.push_back(id);
    result_.declarations.push_back(std::move(record));
    return result_.declarations.back();
  }

  [[nodiscard]] static LexicalNameKey
  quantityVariableKey(const SourceQuantityOccurrenceSyntax& occurrence) {
    return LexicalNameKey::quantityName(
        QuantityName{occurrence.symbol, occurrence.label});
  }

  [[nodiscard]] static LexicalNameKey
  quantityBaseKey(const SourceQuantityOccurrenceSyntax& occurrence) {
    return LexicalNameKey::quantityName(
        QuantityName{occurrence.symbol, std::nullopt});
  }

  void recordPresentation(
      const SourceQuantityOccurrenceSyntax& occurrence,
      SourceSpan span,
      std::string_view spelling,
      std::optional<semantics::BindingId> binding,
      std::optional<semantics::BindingId> baseBinding) {
    result_.mathematicalOccurrences.push_back(
        MathematicalPresentationDescriptor{
            MathematicalOccurrenceId{0}, occurrence.symbol, occurrence.label,
            occurrence.useKind, span, std::string{spelling}, binding,
            baseBinding});
  }

  void recordQuantityReference(const SourceSyntaxNode& node,
                               LexicalScopeId scope,
                               bool assignmentTarget) {
    const auto& occurrence = *node.quantityOccurrence;
    const auto key = quantityBaseKey(occurrence);
    const auto found = lookup(scope, key);
    const auto element =
        occurrence.useKind == MathematicalSymbolUseKind::Element;
    const auto useKind =
        element ? (assignmentTarget
                       ? SourceLexicalUseKind::ElementAssignmentTarget
                       : SourceLexicalUseKind::ElementReference)
                : (assignmentTarget
                       ? SourceLexicalUseKind::IterationAssignmentTarget
                       : SourceLexicalUseKind::IterationReference);
    SourceLexicalResolutionRecord record{
        useKind,
        SourceLexicalResolutionKind::Unresolved,
        key,
        node.text,
        node.nameSpan.value_or(node.span),
        scope,
        scopeState(scope).record.callableOwner,
        std::nullopt,
        std::nullopt,
        std::nullopt,
        found.callableBoundaryCrossed,
        false};
    if (found.declaration == nullptr) {
      result_.diagnostics.push_back(SourceLexicalDiagnostic{
          SourceLexicalDiagnosticKind::UnknownQuantityBaseBinding,
          record.span,
          "quantity element or iteration reference has no visible base binding",
          record.callableOwner,
          std::nullopt});
    } else {
      record.declaration = found.declaration->id;
      record.binding = found.declaration->binding;
      record.symbol = found.declaration->symbol;
      if (found.declaration->binding.has_value() &&
          found.callableBoundaryCrossed) {
        record.kind = SourceLexicalResolutionKind::CaptureCandidate;
        result_.diagnostics.push_back(SourceLexicalDiagnostic{
            SourceLexicalDiagnosticKind::CaptureSemanticsUnavailable,
            record.span,
            "quantity base binding requires unavailable capture semantics",
            record.callableOwner,
            found.declaration->id});
      } else if (found.declaration->binding.has_value()) {
        record.kind = SourceLexicalResolutionKind::LocalBinding;
      } else {
        record.kind = SourceLexicalResolutionKind::InvalidAssignmentTarget;
      }
    }
    recordPresentation(occurrence, record.span, node.text, std::nullopt,
                       record.binding);
    result_.resolutions.push_back(std::move(record));
  }

  void recordUse(SourceLexicalUseKind useKind,
                 const LexicalNameKey& nameKey,
                 std::string_view name,
                 SourceSpan span,
                 LexicalScopeId scope) {
    const auto found = lookup(scope, nameKey);
    SourceLexicalResolutionRecord record{
        useKind,
        SourceLexicalResolutionKind::Unresolved,
        nameKey,
        std::string{name},
        span,
        scope,
        scopeState(scope).record.callableOwner,
        std::nullopt,
        std::nullopt,
        std::nullopt,
        found.callableBoundaryCrossed,
        false};
    if (found.declaration != nullptr) {
      record.declaration = found.declaration->id;
      record.binding = found.declaration->binding;
      record.symbol = found.declaration->symbol;
      if (found.declaration->binding.has_value() &&
          found.callableBoundaryCrossed) {
        record.kind = SourceLexicalResolutionKind::CaptureCandidate;
        result_.diagnostics.push_back(SourceLexicalDiagnostic{
            SourceLexicalDiagnosticKind::CaptureSemanticsUnavailable, span,
            "outer runtime binding requires unavailable capture semantics",
            record.callableOwner, found.declaration->id});
      } else if (found.declaration->binding.has_value()) {
        record.kind = SourceLexicalResolutionKind::LocalBinding;
      } else {
        record.kind = SourceLexicalResolutionKind::LexicalSymbol;
      }
    }
    result_.resolutions.push_back(std::move(record));
  }

  void recordAssignment(std::string_view name,
                        const LexicalNameKey& nameKey,
                        SourceSpan span,
                        LexicalScopeId scope) {
    const auto found = lookup(scope, nameKey);
    SourceLexicalResolutionRecord record{
        SourceLexicalUseKind::AssignmentTarget,
        SourceLexicalResolutionKind::Unresolved,
        nameKey,
        std::string{name},
        span,
        scope,
        scopeState(scope).record.callableOwner,
        std::nullopt,
        std::nullopt,
        std::nullopt,
        found.callableBoundaryCrossed,
        false};
    if (found.declaration == nullptr) {
      auto& introduced = declareName(
          scope, nameKey, std::string{name},
          SourceLexicalDeclarationKind::ImplicitVariable, span, true);
      record.kind = SourceLexicalResolutionKind::LocalBinding;
      record.declaration = introduced.id;
      record.binding = introduced.binding;
      record.introducedImplicitBinding = true;
    } else {
      record.declaration = found.declaration->id;
      record.binding = found.declaration->binding;
      record.symbol = found.declaration->symbol;
      if (found.declaration->binding.has_value() &&
          found.callableBoundaryCrossed) {
        record.kind = SourceLexicalResolutionKind::CaptureCandidate;
        result_.diagnostics.push_back(SourceLexicalDiagnostic{
            SourceLexicalDiagnosticKind::CaptureSemanticsUnavailable, span,
            "assignment to outer runtime binding requires unavailable capture "
            "semantics",
            record.callableOwner, found.declaration->id});
      } else if (found.declaration->assignable) {
        record.kind = SourceLexicalResolutionKind::LocalBinding;
      } else {
        record.kind = SourceLexicalResolutionKind::InvalidAssignmentTarget;
        result_.diagnostics.push_back(SourceLexicalDiagnostic{
            SourceLexicalDiagnosticKind::AssignmentTargetResolutionError, span,
            "nearest lexical declaration is not assignable",
            record.callableOwner, found.declaration->id});
      }
    }
    result_.resolutions.push_back(std::move(record));
  }

  void visitFunction(const SourceSyntaxNode& node, LexicalScopeId scope) {
    const auto nameSpan = node.nameSpan.value_or(node.span);
    std::optional<LexicalDeclarationId> symbolDeclaration;
    if (node.nameSpan.has_value()) {
      auto& symbol =
          declareName(scope, LexicalNameKey::ordinary(node.text), node.text,
                      SourceLexicalDeclarationKind::FunctionSymbol, nameSpan,
                      false);
      if (symbol.valid) symbolDeclaration = symbol.id;
    }
    const auto callable = LexicalCallableId{nextCallable_++};
    const auto root = createScope(SourceLexicalScopeKind::CallableRoot,
                                  node.span, scope, callable, true);
    result_.callables.push_back(SourceLexicalCallableRecord{
        callable, node.text, node.span, root, symbolDeclaration});
    for (const auto& parameter : node.parameters) {
      const auto key = parameter.quantityName.has_value()
                           ? LexicalNameKey::quantityName(*parameter.quantityName)
                           : LexicalNameKey::ordinary(parameter.name);
      auto& declaration =
          declareName(root, key, parameter.name,
                      SourceLexicalDeclarationKind::Parameter, parameter.span,
                      true);
      if (parameter.quantityName.has_value())
        recordPresentation(
            SourceQuantityOccurrenceSyntax{
                parameter.quantityName->symbol,
                parameter.quantityName->identityLabel,
                MathematicalSymbolUseKind::Variable},
            parameter.span, parameter.name, declaration.binding, std::nullopt);
    }
    if (!node.children.empty()) visitNode(*node.children.front(), root);
  }

  void visitNode(const SourceSyntaxNode& node, LexicalScopeId scope) {
    switch (node.kind) {
    case SourceSyntaxKind::Sequence:
      for (const auto& child : node.children)
        visitNode(*child, scope);
      return;
    case SourceSyntaxKind::Function: visitFunction(node, scope); return;
    case SourceSyntaxKind::If: {
      visitNode(*node.children[0], scope);
      const auto thenScope =
          createScope(SourceLexicalScopeKind::IfThen, node.children[1]->span,
                      scope, scopeState(scope).record.callableOwner, false);
      visitNode(*node.children[1], thenScope);
      if (node.children.size() == 3) {
        const auto elseScope =
            createScope(SourceLexicalScopeKind::IfElse, node.children[2]->span,
                        scope, scopeState(scope).record.callableOwner, false);
        visitNode(*node.children[2], elseScope);
      }
      return;
    }
    case SourceSyntaxKind::Return:
      if (!node.children.empty()) visitNode(*node.children.front(), scope);
      return;
    case SourceSyntaxKind::Discard:
      if (node.children.empty()) return;
      if (node.blockForm) {
        const auto childScope = createScope(
            SourceLexicalScopeKind::DiscardBlock, node.children.front()->span,
            scope, scopeState(scope).record.callableOwner, false);
        visitNode(*node.children.front(), childScope);
      } else {
        visitNode(*node.children.front(), scope);
      }
      return;
    case SourceSyntaxKind::Assignment:
      if (!node.children.empty()) visitNode(*node.children.front(), scope);
      if (node.quantityOccurrence.has_value()) {
        if (node.quantityOccurrence->useKind ==
            MathematicalSymbolUseKind::Variable) {
          recordAssignment(
              node.text, quantityVariableKey(*node.quantityOccurrence),
              node.nameSpan.value_or(node.span), scope);
          const auto& resolution = result_.resolutions.back();
          recordPresentation(*node.quantityOccurrence,
                             node.nameSpan.value_or(node.span), node.text,
                             resolution.binding, std::nullopt);
        } else {
          recordQuantityReference(node, scope, true);
        }
      } else {
        recordAssignment(node.text, LexicalNameKey::ordinary(node.text),
                         node.nameSpan.value_or(node.span), scope);
      }
      return;
    case SourceSyntaxKind::VariableDeclaration:
      if (!node.children.empty()) visitNode(*node.children.front(), scope);
      if (node.quantityOccurrence.has_value()) {
        auto& declaration = declareName(
            scope, quantityVariableKey(*node.quantityOccurrence), node.text,
            SourceLexicalDeclarationKind::ExplicitVariable,
            node.nameSpan.value_or(node.span), true);
        recordPresentation(*node.quantityOccurrence,
                           node.nameSpan.value_or(node.span), node.text,
                           declaration.binding, std::nullopt);
      } else {
        static_cast<void>(declareName(
            scope, LexicalNameKey::ordinary(node.text), node.text,
            SourceLexicalDeclarationKind::ExplicitVariable,
            node.nameSpan.value_or(node.span), true));
      }
      return;
    case SourceSyntaxKind::For: {
      visitNode(*node.children.front(), scope);
      const auto bodyScope =
          createScope(SourceLexicalScopeKind::ForBody, node.children[1]->span,
                      scope, scopeState(scope).record.callableOwner, false);
      if (node.quantityOccurrence.has_value()) {
        auto& declaration = declareName(
            bodyScope, quantityVariableKey(*node.quantityOccurrence), node.text,
            SourceLexicalDeclarationKind::LoopBinder,
            node.nameSpan.value_or(node.span), true);
        recordPresentation(*node.quantityOccurrence,
                           node.nameSpan.value_or(node.span), node.text,
                           declaration.binding, std::nullopt);
      } else {
        static_cast<void>(declareName(
            bodyScope, LexicalNameKey::ordinary(node.text), node.text,
            SourceLexicalDeclarationKind::LoopBinder,
            node.nameSpan.value_or(node.span), true));
      }
      visitNode(*node.children[1], bodyScope);
      return;
    }
    case SourceSyntaxKind::While: {
      visitNode(*node.children.front(), scope);
      const auto bodyScope =
          createScope(SourceLexicalScopeKind::WhileBody, node.children[1]->span,
                      scope, scopeState(scope).record.callableOwner, false);
      visitNode(*node.children[1], bodyScope);
      return;
    }
    case SourceSyntaxKind::Identifier:
      recordUse(SourceLexicalUseKind::Identifier,
                LexicalNameKey::ordinary(node.text), node.text, node.span,
                scope);
      return;
    case SourceSyntaxKind::MathematicalVariable:
      recordUse(SourceLexicalUseKind::Identifier,
                quantityVariableKey(*node.quantityOccurrence), node.text,
                node.span, scope);
      recordPresentation(*node.quantityOccurrence, node.span, node.text,
                         result_.resolutions.back().binding, std::nullopt);
      return;
    case SourceSyntaxKind::MathematicalElementReference:
    case SourceSyntaxKind::MathematicalIterationReference:
      recordQuantityReference(node, scope, false);
      return;
    case SourceSyntaxKind::Call:
      recordUse(SourceLexicalUseKind::CallCallee,
                LexicalNameKey::ordinary(node.text), node.text,
                node.nameSpan.value_or(node.span), scope);
      for (const auto& child : node.children)
        visitNode(*child, scope);
      return;
    case SourceSyntaxKind::Binary:
      for (const auto& child : node.children)
        visitNode(*child, scope);
      return;
    case SourceSyntaxKind::Break:
    case SourceSyntaxKind::Continue:
    case SourceSyntaxKind::IntegerLiteral:
    case SourceSyntaxKind::FloatLiteral:
    case SourceSyntaxKind::BoolLiteral:
    case SourceSyntaxKind::UnitLiteral:
    case SourceSyntaxKind::Error: return;
    // Nominal struct declarations introduce no value bindings: type names
    // live in the separate program type namespace owned by the program
    // type context, never in this value/callable lexical namespace. A
    // value binding and a nominal type may therefore share a spelling.
    case SourceSyntaxKind::StructDeclaration: return;
    }
  }

  SourceLexicalResolutionResult result_;
  std::vector<ScopeState> scopes_;
  std::uint64_t nextScope_ = 1;
  std::uint64_t nextDeclaration_ = 1;
  std::uint64_t nextCallable_ = 1;
  std::uint64_t nextSymbol_ = 1;
  std::uint64_t nextBinding_ = 1;
  std::uint64_t nextOrdinal_ = 1;
};

} // namespace

SourceLexicalResolutionResult
resolveSourceSyntaxLexically(const SourceParseResult& parsed) {
  return Resolver{}.run(parsed);
}

SourceLexicalAnalysis analyzeDualJSourceLexically(std::string_view source) {
  auto parsed = parseDualJSource(source);
  SourceLexicalAnalysis analysis;
  analysis.syntaxDiagnostics = parsed.diagnostics;
  analysis.lexical = resolveSourceSyntaxLexically(parsed);
  return analysis;
}

} // namespace dualj::source
