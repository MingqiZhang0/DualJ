#ifndef DUALJ_SOURCE_SOURCESYNTAX_H
#define DUALJ_SOURCE_SOURCESYNTAX_H

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "DualJ/Semantics/SemanticTypes.h"
#include "DualJ/Source/QuantitySymbol.h"

namespace dualj::source {

struct SourcePosition {
  std::size_t offset = 0;
  std::uint32_t line = 1;
  std::uint32_t column = 1;

  friend constexpr bool operator==(SourcePosition, SourcePosition) = default;
};

struct SourceSpan {
  SourcePosition begin;
  SourcePosition end;

  friend constexpr bool operator==(SourceSpan, SourceSpan) = default;
};

enum class SourceTokenKind : std::uint8_t {
  EndOfFile,
  Newline,
  Identifier,
  QuantitySymbolCandidate,
  MalformedBackslashRun,
  Integer,
  Float,
  KwFunction,
  KwEnd,
  KwIf,
  KwElse,
  KwReturn,
  KwDiscard,
  KwFor,
  KwIn,
  KwWhile,
  KwBreak,
  KwContinue,
  KwTrue,
  KwFalse,
  KwStruct,
  LeftParen,
  RightParen,
  LeftBrace,
  RightBrace,
  LeftBracket,
  RightBracket,
  Underscore,
  Comma,
  Colon,
  Semicolon,
  Arrow,
  Equal,
  Plus,
  Minus,
  Star,
  Slash,
  LeftDivide,
  Less,
  LessEqual,
  EqualEqual,
  BangEqual,
  Unknown,
};

struct SourceToken {
  SourceTokenKind kind;
  std::string text;
  SourceSpan span;
};

enum class SourceSyntaxDiagnosticKind : std::uint8_t {
  UnknownCharacter,
  MalformedBackslashRun,
  MissingQuantityCommand,
  InvalidQuantitySymbol,
  MalformedQuantityIdentitySuffix,
  MalformedQuantityElementSuffix,
  MalformedQuantityIterationSuffix,
  LeadingZeroDecimalLabel,
  IllegalWhitespaceInQuantityOccurrence,
  UnsupportedSymbolicQuantityLabel,
  QuantityFunctionDeclarationUnsupported,
  UnexpectedToken,
  ExpectedExpression,
  ExpectedIdentifier,
  ExpectedTypeReference,
  MissingEnd,
  UnmatchedElse,
  NestedStructDeclarationUnsupported,
};

struct SourceSyntaxDiagnostic {
  SourceSyntaxDiagnosticKind kind;
  SourceSpan span;
  std::string message;
};

struct SourceLexResult {
  std::vector<SourceToken> tokens;
  std::vector<SourceSyntaxDiagnostic> diagnostics;
};

struct SourceTypeReferenceSyntax {
  std::string spelling;
  SourceSpan span;
};

struct SourceParameterSyntax {
  std::string name;
  std::optional<QuantityName> quantityName;
  std::optional<SourceTypeReferenceSyntax> type;
  SourceSpan span;
};

// One field line of a nominal struct declaration: a name and its type
// spelling. Declaration order is preserved by the enclosing node's field
// vector; this is source ordering metadata, never a physical layout.
struct SourceFieldDeclarationSyntax {
  std::string name;
  SourceSpan nameSpan;
  std::optional<SourceTypeReferenceSyntax> type;
};

struct SourceQuantityOccurrenceSyntax {
  QuantitySymbolId symbol;
  std::optional<DecimalQuantityLabel> label;
  MathematicalSymbolUseKind useKind;
};

enum class SourceSyntaxKind : std::uint8_t {
  Error,
  Sequence,
  Function,
  StructDeclaration,
  If,
  Return,
  Discard,
  Assignment,
  VariableDeclaration,
  For,
  While,
  Break,
  Continue,
  IntegerLiteral,
  FloatLiteral,
  BoolLiteral,
  UnitLiteral,
  Identifier,
  MathematicalVariable,
  MathematicalElementReference,
  MathematicalIterationReference,
  Call,
  Binary,
};

// This is the sole structural source representation for the Step 232 slice.
// Fields are syntax-only: no result type, ownership, tail, or discardability
// decision is stored here.
//
// StructDeclaration nodes carry their field lines in `fields` (declaration
// order, name + type spelling only). Nominal identity, schema resolution,
// and derived semantics live downstream in the program type context, never
// in this syntax node.
struct SourceSyntaxNode {
  SourceSyntaxKind kind;
  SourceSpan span;
  std::string text;
  std::optional<SourceSpan> nameSpan;
  std::optional<SourceQuantityOccurrenceSyntax> quantityOccurrence;
  std::vector<SourceParameterSyntax> parameters;
  std::optional<SourceTypeReferenceSyntax> resultType;
  std::vector<SourceFieldDeclarationSyntax> fields;
  std::vector<std::unique_ptr<SourceSyntaxNode>> children;
  bool blockForm = false;
};

struct SourceParseResult {
  std::vector<std::unique_ptr<SourceSyntaxNode>> roots;
  std::vector<SourceSyntaxDiagnostic> diagnostics;

  [[nodiscard]] bool complete() const { return diagnostics.empty(); }
};

[[nodiscard]] SourceLexResult lexDualJSource(std::string_view source);

[[nodiscard]] SourceParseResult parseDualJSource(std::string_view source);

// The builtin type spellings of the source language. This is the single
// spelling table: nominal type spellings are NOT resolved here; they
// resolve against the program type namespace owned by the program type
// context.
[[nodiscard]] std::optional<semantics::BuiltinTypeKind>
resolveBuiltinTypeSpelling(std::string_view spelling);

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCESYNTAX_H
