#ifndef DUALJ_SOURCE_SOURCELEXICALRESOLUTION_H
#define DUALJ_SOURCE_SOURCELEXICALRESOLUTION_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "DualJ/Semantics/SemanticTypes.h"
#include "DualJ/Source/SourceSyntax.h"

namespace dualj::source {

namespace detail {
class SourceLexicalResolutionBuilder;
}

struct LexicalScopeIdTag;
struct LexicalDeclarationIdTag;
struct LexicalCallableIdTag;
struct CallableSymbolIdTag;
struct MathematicalOccurrenceIdTag;

using LexicalScopeId = semantics::StrongId<LexicalScopeIdTag>;
using LexicalDeclarationId = semantics::StrongId<LexicalDeclarationIdTag>;
using LexicalCallableId = semantics::StrongId<LexicalCallableIdTag>;
using CallableSymbolId = semantics::StrongId<CallableSymbolIdTag>;
using MathematicalOccurrenceId =
    semantics::StrongId<MathematicalOccurrenceIdTag>;

enum class SourceLexicalScopeKind : std::uint8_t {
  ProgramRoot,
  CallableRoot,
  IfThen,
  IfElse,
  ForBody,
  WhileBody,
  // Header scope of the two-clause while (`while i = 0; i < 10`):
  // holds the initializer's bindings and the condition; the body is a
  // child scope, so header bindings obey normal loop-scope lifetime and
  // die at loop exit exactly like body bindings.
  WhileHeader,
  DiscardBlock,
  ResultCase,
};

enum class SourceLexicalDeclarationKind : std::uint8_t {
  Parameter,
  ImplicitVariable,
  ExplicitVariable,
  LoopBinder,
  ResultCaseBinder,
  FunctionSymbol,
};

enum class SourceLexicalUseKind : std::uint8_t {
  Identifier,
  CallCallee,
  AssignmentTarget,
  ElementReference,
  ElementAssignmentTarget,
  IterationReference,
  IterationAssignmentTarget,
};

enum class SourceLexicalResolutionKind : std::uint8_t {
  LocalBinding,
  LexicalSymbol,
  CaptureCandidate,
  Unresolved,
  InvalidAssignmentTarget,
};

enum class SourceLexicalDiagnosticKind : std::uint8_t {
  DuplicateBindingInScope,
  AssignmentTargetResolutionError,
  CaptureSemanticsUnavailable,
  UnknownQuantityBaseBinding,
};

struct SourceLexicalScopeRecord {
  LexicalScopeId id;
  SourceLexicalScopeKind kind;
  SourceSpan span;
  std::optional<LexicalScopeId> parent;
  std::optional<LexicalCallableId> callableOwner;
  bool parentCrossesCallableBoundary = false;
  std::vector<LexicalDeclarationId> declarations;
};

struct SourceLexicalDeclarationRecord {
  LexicalDeclarationId id;
  LexicalNameKey nameKey;
  std::string name;
  SourceLexicalDeclarationKind kind;
  SourceSpan span;
  LexicalScopeId scope;
  std::optional<LexicalCallableId> callableOwner;
  std::uint64_t introductionOrdinal = 0;
  std::optional<semantics::BindingId> binding;
  std::optional<CallableSymbolId> symbol;
  std::optional<LexicalDeclarationId> shadowedDeclaration;
  bool assignable = false;
  bool valid = true;
};

struct SourceLexicalResolutionRecord {
  SourceLexicalUseKind useKind;
  SourceLexicalResolutionKind kind;
  LexicalNameKey nameKey;
  std::string name;
  SourceSpan span;
  LexicalScopeId useScope;
  std::optional<LexicalCallableId> callableOwner;
  std::optional<LexicalDeclarationId> declaration;
  std::optional<semantics::BindingId> binding;
  std::optional<CallableSymbolId> symbol;
  bool callableBoundaryCrossed = false;
  bool introducedImplicitBinding = false;
};

// Renderer-neutral, one-way frontend facts. The symbol and decimal label form
// the mathematical payload; useKind preserves semantic distinction even when
// different source structures have the same payload.
struct MathematicalPresentationDescriptor {
  MathematicalOccurrenceId occurrence;
  QuantitySymbolId symbol;
  std::optional<DecimalQuantityLabel> presentationLabel;
  MathematicalSymbolUseKind useKind;
  SourceSpan span;
  std::string sourceSpelling;
  std::optional<semantics::BindingId> binding;
  std::optional<semantics::BindingId> baseBinding;
};

struct SourceLexicalDiagnostic {
  SourceLexicalDiagnosticKind kind;
  SourceSpan span;
  std::string message;
  std::optional<LexicalCallableId> callableOwner;
  std::optional<LexicalDeclarationId> relatedDeclaration;
};

struct SourceLexicalCallableRecord {
  LexicalCallableId id;
  std::string name;
  SourceSpan span;
  LexicalScopeId rootScope;
  std::optional<LexicalDeclarationId> declaration;
};

struct SourceLexicalResolutionResult {
  SourceLexicalResolutionResult() = default;
  explicit SourceLexicalResolutionResult(
      std::vector<SourceLexicalResolutionRecord> resolutions);
  SourceLexicalResolutionResult(const SourceLexicalResolutionResult&) =
      default;
  SourceLexicalResolutionResult(SourceLexicalResolutionResult&&) = default;
  SourceLexicalResolutionResult&
  operator=(const SourceLexicalResolutionResult&) = default;
  SourceLexicalResolutionResult&
  operator=(SourceLexicalResolutionResult&&) = default;

  std::vector<SourceLexicalScopeRecord> scopes;
  std::vector<SourceLexicalDeclarationRecord> declarations;
  std::vector<SourceLexicalDiagnostic> diagnostics;
  std::vector<SourceLexicalCallableRecord> callables;
  std::vector<MathematicalPresentationDescriptor> mathematicalOccurrences;

  [[nodiscard]] const std::vector<SourceLexicalResolutionRecord>&
  resolutionRecords() const {
    return resolutions_;
  }

  [[nodiscard]] const SourceLexicalScopeRecord*
  findScope(LexicalScopeId id) const;
  [[nodiscard]] const SourceLexicalDeclarationRecord*
  findDeclaration(LexicalDeclarationId id) const;
  [[nodiscard]] const SourceLexicalDeclarationRecord*
  findDeclarationForBinding(semantics::BindingId id) const;
  [[nodiscard]] const SourceLexicalResolutionRecord*
  findResolution(SourceSpan span, SourceLexicalUseKind kind) const;
  [[nodiscard]] const SourceLexicalCallableRecord*
  findCallable(SourceSpan functionSpan) const;
  [[nodiscard]] const MathematicalPresentationDescriptor*
  findMathematicalOccurrence(SourceSpan span) const;

private:
  friend class detail::SourceLexicalResolutionBuilder;

  void appendResolution(SourceLexicalResolutionRecord resolution);
  [[nodiscard]] SourceLexicalResolutionRecord& lastResolution();
  void finalizeResolutionLookup();

  // Canonical semantic storage remains in lexical visitation order. The
  // sidecar stores canonical positions only and is non-semantic.
  std::vector<SourceLexicalResolutionRecord> resolutions_;
  std::vector<std::size_t> resolutionLookupOrder_;
};

struct SourceLexicalAnalysis {
  std::vector<SourceSyntaxDiagnostic> syntaxDiagnostics;
  SourceLexicalResolutionResult lexical;
};

[[nodiscard]] SourceLexicalResolutionResult
resolveSourceSyntaxLexically(const SourceParseResult& parsed);

[[nodiscard]] SourceLexicalAnalysis
analyzeDualJSourceLexically(std::string_view source);

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCELEXICALRESOLUTION_H
