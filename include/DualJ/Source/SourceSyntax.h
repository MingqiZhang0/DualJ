#ifndef DUALJ_SOURCE_SOURCESYNTAX_H
#define DUALJ_SOURCE_SOURCESYNTAX_H

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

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
  LeftParen,
  RightParen,
  Comma,
  Colon,
  Semicolon,
  Arrow,
  Equal,
  Plus,
  Minus,
  Star,
  Slash,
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
  UnexpectedToken,
  ExpectedExpression,
  ExpectedIdentifier,
  ExpectedTypeReference,
  MissingEnd,
  UnmatchedElse,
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
  std::optional<SourceTypeReferenceSyntax> type;
  SourceSpan span;
};

enum class SourceSyntaxKind : std::uint8_t {
  Error,
  Sequence,
  Function,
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
  Call,
  Binary,
};

// This is the sole structural source representation for the Step 232 slice.
// Fields are syntax-only: no result type, ownership, tail, or discardability
// decision is stored here.
struct SourceSyntaxNode {
  SourceSyntaxKind kind;
  SourceSpan span;
  std::string text;
  std::optional<SourceSpan> nameSpan;
  std::vector<SourceParameterSyntax> parameters;
  std::optional<SourceTypeReferenceSyntax> resultType;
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

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCESYNTAX_H
