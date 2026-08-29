#include "DualJ/Source/SourceLexicalResolution.h"

#include "DualJ/Tool/PerfDetail.h"

#include <algorithm>
#include <cstdlib>
#include <numeric>
#include <optional>
#include <type_traits>
#include <unordered_map>
#include <utility>

namespace dualj::source {

namespace {

[[nodiscard]] int compareSpanOrder(const SourceSpan& lhs,
                                   const SourceSpan& rhs) {
  if (lhs.begin.offset != rhs.begin.offset)
    return lhs.begin.offset < rhs.begin.offset ? -1 : 1;
  if (lhs.begin.line != rhs.begin.line)
    return lhs.begin.line < rhs.begin.line ? -1 : 1;
  if (lhs.begin.column != rhs.begin.column)
    return lhs.begin.column < rhs.begin.column ? -1 : 1;
  if (lhs.end.offset != rhs.end.offset)
    return lhs.end.offset < rhs.end.offset ? -1 : 1;
  if (lhs.end.line != rhs.end.line)
    return lhs.end.line < rhs.end.line ? -1 : 1;
  if (lhs.end.column != rhs.end.column)
    return lhs.end.column < rhs.end.column ? -1 : 1;
  return 0;
}

[[nodiscard]] bool resolutionLookupKeyLess(
    const SourceLexicalResolutionRecord& lhs,
    const SourceLexicalResolutionRecord& rhs) {
  const auto spanOrder = compareSpanOrder(lhs.span, rhs.span);
  if (spanOrder != 0) return spanOrder < 0;
  return static_cast<std::uint8_t>(lhs.useKind) <
         static_cast<std::uint8_t>(rhs.useKind);
}

[[nodiscard]] bool resolutionLookupKeyLess(
    const SourceLexicalResolutionRecord& lhs,
    SourceSpan rhsSpan,
    SourceLexicalUseKind rhsKind) {
  const auto spanOrder = compareSpanOrder(lhs.span, rhsSpan);
  if (spanOrder != 0) return spanOrder < 0;
  return static_cast<std::uint8_t>(lhs.useKind) <
         static_cast<std::uint8_t>(rhsKind);
}

} // namespace

SourceLexicalResolutionResult::SourceLexicalResolutionResult(
    std::vector<SourceLexicalResolutionRecord> resolutions)
    : resolutions_(std::move(resolutions)) {
  finalizeResolutionLookup();
}

void SourceLexicalResolutionResult::appendResolution(
    SourceLexicalResolutionRecord resolution) {
  resolutions_.push_back(std::move(resolution));
}

SourceLexicalResolutionRecord&
SourceLexicalResolutionResult::lastResolution() {
  return resolutions_.back();
}

void SourceLexicalResolutionResult::finalizeResolutionLookup() {
  resolutionLookupOrder_.resize(resolutions_.size());
  std::iota(resolutionLookupOrder_.begin(), resolutionLookupOrder_.end(), 0);
  std::sort(resolutionLookupOrder_.begin(), resolutionLookupOrder_.end(),
            [this](std::size_t lhs, std::size_t rhs) {
              const auto& lhsRecord = resolutions_[lhs];
              const auto& rhsRecord = resolutions_[rhs];
              if (resolutionLookupKeyLess(lhsRecord, rhsRecord)) return true;
              if (resolutionLookupKeyLess(rhsRecord, lhsRecord)) return false;
              return lhs < rhs;
            });
}

const SourceLexicalScopeRecord*
SourceLexicalResolutionResult::findScope(LexicalScopeId id) const {
  const bool detail = tool::PerfDetail::enabled();
  tool::PerfDetail::Timer timer(tool::PerfDetail::lexicalFindScopeNs);
  std::uint64_t examined = 0;
  if (detail)
    ++tool::PerfDetail::lexicalFindScopeCalls;
  for (const auto& scope : scopes) {
    if (detail) {
      ++tool::PerfDetail::lexicalFindScopeExamined;
      tool::PerfDetail::lexicalFindScopeMaxExamined = std::max(
          tool::PerfDetail::lexicalFindScopeMaxExamined, ++examined);
    }
    if (scope.id == id) return &scope;
  }
  return nullptr;
}

const SourceLexicalDeclarationRecord*
SourceLexicalResolutionResult::findDeclaration(LexicalDeclarationId id) const {
  const bool detail = tool::PerfDetail::enabled();
  tool::PerfDetail::Timer timer(tool::PerfDetail::lexicalFindDeclarationNs);
  std::uint64_t examined = 0;
  if (detail)
    ++tool::PerfDetail::lexicalFindDeclarationCalls;
  for (const auto& declaration : declarations) {
    if (detail) {
      ++tool::PerfDetail::lexicalFindDeclarationExamined;
      tool::PerfDetail::lexicalFindDeclarationMaxExamined = std::max(
          tool::PerfDetail::lexicalFindDeclarationMaxExamined, ++examined);
    }
    if (declaration.id == id) return &declaration;
  }
  return nullptr;
}

const SourceLexicalDeclarationRecord*
SourceLexicalResolutionResult::findDeclarationForBinding(
    semantics::BindingId id) const {
  const bool detail = tool::PerfDetail::enabled();
  tool::PerfDetail::Timer timer(tool::PerfDetail::lexicalFindBindingNs);
  std::uint64_t examined = 0;
  if (detail)
    ++tool::PerfDetail::lexicalFindBindingCalls;
  for (const auto& declaration : declarations) {
    if (detail) {
      ++tool::PerfDetail::lexicalFindBindingExamined;
      tool::PerfDetail::lexicalFindBindingMaxExamined = std::max(
          tool::PerfDetail::lexicalFindBindingMaxExamined, ++examined);
    }
    if (declaration.binding == id) return &declaration;
  }
  return nullptr;
}

const SourceLexicalResolutionRecord*
SourceLexicalResolutionResult::findResolution(SourceSpan span,
                                              SourceLexicalUseKind kind) const {
  const auto found = std::lower_bound(
      resolutionLookupOrder_.begin(), resolutionLookupOrder_.end(), span,
      [this, kind](std::size_t resolutionIndex, SourceSpan requestedSpan) {
        return resolutionLookupKeyLess(resolutions_[resolutionIndex],
                                       requestedSpan, kind);
      });
  if (found == resolutionLookupOrder_.end()) return nullptr;
  const auto& resolution = resolutions_[*found];
  if (resolution.span != span || resolution.useKind != kind) return nullptr;
  return &resolution;
}

const SourceLexicalCallableRecord*
SourceLexicalResolutionResult::findCallable(SourceSpan functionSpan) const {
  const bool detail = tool::PerfDetail::enabled();
  tool::PerfDetail::Timer timer(tool::PerfDetail::lexicalFindCallableNs);
  std::uint64_t examined = 0;
  if (detail)
    ++tool::PerfDetail::lexicalFindCallableCalls;
  for (const auto& callable : callables) {
    if (detail) {
      ++tool::PerfDetail::lexicalFindCallableExamined;
      tool::PerfDetail::lexicalFindCallableMaxExamined = std::max(
          tool::PerfDetail::lexicalFindCallableMaxExamined, ++examined);
    }
    if (callable.span == functionSpan) return &callable;
  }
  return nullptr;
}

const MathematicalPresentationDescriptor*
SourceLexicalResolutionResult::findMathematicalOccurrence(
    SourceSpan span) const {
  const bool detail = tool::PerfDetail::enabled();
  tool::PerfDetail::Timer timer(tool::PerfDetail::lexicalFindMathematicalNs);
  std::uint64_t examined = 0;
  if (detail)
    ++tool::PerfDetail::lexicalFindMathematicalCalls;
  for (const auto& occurrence : mathematicalOccurrences) {
    if (detail) {
      ++tool::PerfDetail::lexicalFindMathematicalExamined;
      tool::PerfDetail::lexicalFindMathematicalMaxExamined = std::max(
          tool::PerfDetail::lexicalFindMathematicalMaxExamined, ++examined);
    }
    if (occurrence.span == span) return &occurrence;
  }
  return nullptr;
}

static_assert(!std::is_same_v<LexicalScopeId, semantics::BindingId>);
static_assert(!std::is_same_v<LexicalScopeId, semantics::CleanupScopeId>);
static_assert(!std::is_same_v<semantics::BindingId,
                              semantics::ValueInstanceId>);
static_assert(!std::is_same_v<MathematicalOccurrenceId,
                              semantics::BindingId>);

namespace detail {

struct ScopeState {
  SourceLexicalScopeRecord record;
  std::unordered_map<LexicalNameKey, LexicalDeclarationId, LexicalNameKeyHash>
      names;
};

struct LookupResult {
  const SourceLexicalDeclarationRecord* declaration = nullptr;
  bool callableBoundaryCrossed = false;
};

class SourceLexicalResolutionBuilder {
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
    result_.finalizeResolutionLookup();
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
    result_.appendResolution(std::move(record));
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
    result_.appendResolution(std::move(record));
  }

  // TYPE-FIRST 0.0.1 mutation sugar target: the SAME assignment-target
  // resolution surface as ordinary assignment, but NEVER
  // implicit-first-binding. An unknown spelling stays Unresolved (the
  // result layer reports it as a source defect); a known non-assignable
  // or capture-crossing declaration is reported exactly like ordinary
  // assignment. One resolution record = one resolved target identity.
  void recordStrictMutationTarget(const SourceSyntaxNode& node,
                                  LexicalScopeId scope) {
    const auto key = node.quantityOccurrence.has_value()
                         ? quantityVariableKey(*node.quantityOccurrence)
                         : LexicalNameKey::ordinary(node.text);
    const auto found = lookup(scope, key);
    SourceLexicalResolutionRecord record{
        SourceLexicalUseKind::AssignmentTarget,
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
    if (found.declaration != nullptr) {
      record.declaration = found.declaration->id;
      record.binding = found.declaration->binding;
      record.symbol = found.declaration->symbol;
      if (found.declaration->binding.has_value() &&
          found.callableBoundaryCrossed) {
        record.kind = SourceLexicalResolutionKind::CaptureCandidate;
        result_.diagnostics.push_back(SourceLexicalDiagnostic{
            SourceLexicalDiagnosticKind::CaptureSemanticsUnavailable,
            record.span,
            "mutation of an outer runtime binding requires unavailable "
            "capture semantics",
            record.callableOwner, found.declaration->id});
      } else if (found.declaration->assignable) {
        record.kind = SourceLexicalResolutionKind::LocalBinding;
      } else {
        record.kind = SourceLexicalResolutionKind::InvalidAssignmentTarget;
        result_.diagnostics.push_back(SourceLexicalDiagnostic{
            SourceLexicalDiagnosticKind::AssignmentTargetResolutionError,
            record.span, "nearest lexical declaration is not assignable",
            record.callableOwner, found.declaration->id});
      }
    }
    result_.appendResolution(std::move(record));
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
    result_.appendResolution(std::move(record));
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
    case SourceSyntaxKind::ResultHandler:
      if (!node.children.empty())
        visitNode(*node.children.front(), scope);
      for (std::size_t index = 1; index < node.children.size(); ++index) {
        const auto &branch = *node.children[index];
        const auto branchScope = createScope(
            SourceLexicalScopeKind::ResultCase, branch.span, scope,
            scopeState(scope).record.callableOwner, false);
        if (branch.nameSpan.has_value())
          static_cast<void>(declareName(
              branchScope, LexicalNameKey::ordinary(branch.text), branch.text,
              SourceLexicalDeclarationKind::ResultCaseBinder,
              *branch.nameSpan, true));
        if (!branch.children.empty())
          visitNode(*branch.children.front(), branchScope);
      }
      return;
    case SourceSyntaxKind::ResultCase:
      // ResultCase nodes are entered only through ResultHandler so their
      // dedicated binder scope is established exactly once.
      return;
    case SourceSyntaxKind::Assignment:
      if (!node.children.empty()) visitNode(*node.children.front(), scope);
      if (node.quantityOccurrence.has_value()) {
        if (node.quantityOccurrence->useKind ==
            MathematicalSymbolUseKind::Variable) {
          recordAssignment(
              node.text, quantityVariableKey(*node.quantityOccurrence),
              node.nameSpan.value_or(node.span), scope);
          const auto& resolution = result_.lastResolution();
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
    case SourceSyntaxKind::ExactClassDeclaration:
      // TYPE-FIRST 0.0.1 multi-declarator: every declarator is an
      // INDEPENDENT declaration event. Left-to-right order is frozen:
      // a declarator's initializer resolves BEFORE the declarator's own
      // name is declared, so earlier declarators are visible to later
      // initializers and a same-statement duplicate is a duplicate
      // declaration (never a silent overwrite). Gate D
      // ExactClassDeclaration declarators follow the SAME law; the
      // declared-domain fact lives in the semantic layer, not here.
      for (const auto& declarator : node.declarators) {
        if (declarator.initializer)
          visitNode(*declarator.initializer, scope);
        if (declarator.quantityOccurrence.has_value()) {
          auto& declaration = declareName(
              scope, quantityVariableKey(*declarator.quantityOccurrence),
              declarator.name, SourceLexicalDeclarationKind::ExplicitVariable,
              declarator.nameSpan, true);
          recordPresentation(*declarator.quantityOccurrence,
                             declarator.nameSpan, declarator.name,
                             declaration.binding, std::nullopt);
        } else {
          static_cast<void>(declareName(
              scope, LexicalNameKey::ordinary(declarator.name),
              declarator.name, SourceLexicalDeclarationKind::ExplicitVariable,
              declarator.nameSpan, true));
        }
      }
      return;
    case SourceSyntaxKind::CompoundAssignment:
      // One resolved target identity; the RHS is an ordinary expression.
      // NEVER implicit-first-binding: an unknown target stays
      // Unresolved and the result layer reports it as a source defect.
      if (!node.children.empty()) visitNode(*node.children.front(), scope);
      recordStrictMutationTarget(node, scope);
      if (node.quantityOccurrence.has_value())
        recordPresentation(*node.quantityOccurrence,
                           node.nameSpan.value_or(node.span), node.text,
                           std::nullopt, std::nullopt);
      return;
    case SourceSyntaxKind::IncrementStatement:
      recordStrictMutationTarget(node, scope);
      if (node.quantityOccurrence.has_value())
        recordPresentation(*node.quantityOccurrence,
                           node.nameSpan.value_or(node.span), node.text,
                           std::nullopt, std::nullopt);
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
      // Two-clause form: the initializer is visited FIRST in a fresh
      // header scope, so a first-binding header assignment declares
      // before the condition resolves it, and the body resolves the
      // SAME authoritative BindingId through the parent chain. The
      // ordinary single-clause form keeps the frozen layout exactly
      // (condition in the enclosing scope, body in a child scope).
      LexicalScopeId headerScope = scope;
      if (node.whileInitializer) {
        headerScope = createScope(
            SourceLexicalScopeKind::WhileHeader, node.span, scope,
            scopeState(scope).record.callableOwner, false);
        visitNode(*node.whileInitializer, headerScope);
      }
      visitNode(*node.children.front(), headerScope);
      const auto bodyScope =
          createScope(SourceLexicalScopeKind::WhileBody, node.children[1]->span,
                      headerScope,
                      scopeState(headerScope).record.callableOwner, false);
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
                         result_.lastResolution().binding, std::nullopt);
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
    case SourceSyntaxKind::Try:
      if (!node.children.empty())
        visitNode(*node.children.front(), scope);
      return;
    case SourceSyntaxKind::Unary:
    case SourceSyntaxKind::Binary:
    case SourceSyntaxKind::FieldAccess:
    case SourceSyntaxKind::TypeObservation:
    case SourceSyntaxKind::TypePredicate:
      // FieldAccess: only the BASE expression is a source expression;
      // the field name is a field designator (never a lexical binding).
      for (const auto& child : node.children)
        visitNode(*child, scope);
      return;
    case SourceSyntaxKind::Break:
    case SourceSyntaxKind::Continue:
    case SourceSyntaxKind::IntegerLiteral:
    case SourceSyntaxKind::FloatLiteral:
    case SourceSyntaxKind::BoolLiteral:
    case SourceSyntaxKind::StringLiteral:
    case SourceSyntaxKind::UnitLiteral:
    case SourceSyntaxKind::Error: return;
    // N2 Gate C: interpolation holes are ordinary expressions in the
    // ENCLOSING scope — interpolation is an expression, not a scope
    // boundary. Segments carry no lexical content.
    case SourceSyntaxKind::InterpolatedString:
      for (const auto& child : node.children)
        visitNode(*child, scope);
      return;
    // Nominal construction: the head is an explicit TYPE name and is
    // resolved by the construction semantic layer against the program
    // type context (never recorded as a callable use); the initializer
    // RHS expressions are ordinary expressions, visited exactly like
    // call arguments.
    case SourceSyntaxKind::NominalConstruction:
      for (const auto& child : node.children)
        visitNode(*child, scope);
      return;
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

} // namespace detail

SourceLexicalResolutionResult
resolveSourceSyntaxLexically(const SourceParseResult& parsed) {
  return detail::SourceLexicalResolutionBuilder{}.run(parsed);
}

SourceLexicalAnalysis analyzeDualJSourceLexically(std::string_view source) {
  auto parsed = parseDualJSource(source);
  SourceLexicalAnalysis analysis;
  analysis.syntaxDiagnostics = parsed.diagnostics;
  analysis.lexical = resolveSourceSyntaxLexically(parsed);
  return analysis;
}

} // namespace dualj::source
