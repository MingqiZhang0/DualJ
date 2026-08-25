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
  KwElseIf,
  KwReturn,
  KwDiscard,
  KwHandle,
  KwCase,
  KwTry,
  KwFor,
  KwIn,
  KwWhile,
  KwBreak,
  KwContinue,
  KwTrue,
  KwFalse,
  KwStruct,
  // String v0: one decoded string-literal token. `text` carries the
  // ALREADY-decoded, UTF-8-validated payload bytes (escapes resolved by
  // the lexer; the raw source spelling is never re-parsed downstream).
  StringLiteral,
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
  // TYPE-FIRST 0.0.1 mutation-sugar token family. Longest-match lexed:
  // `+=` never splits into `+` `=`; `x + = 1` never merges into `+=`.
  PlusEqual,
  MinusEqual,
  StarEqual,
  SlashEqual,
  PlusPlus,
  MinusMinus,
  Less,
  LessEqual,
  Greater,
  GreaterEqual,
  EqualEqual,
  BangEqual,
  Question,
  Bang,
  Dot,
  // N2 Gate C: interpolated String `$"..."`. Structured tokenization, no
  // textual rewriting: Start marks the opening `$"` (empty text);
  // Middle carries the decoded literal segment BEFORE one hole; End
  // carries the decoded literal segment after the last hole and closes
  // the string. Hole expressions appear as ordinary tokens between
  // Middle/End tokens (the hole braces are consumed by the scanner and
  // never emitted). Escape decoding inside literal segments is the SAME
  // decoder as ordinary String literals, plus `{{`/`}}` for literal
  // braces.
  InterpolatedStringStart,
  InterpolatedStringMiddle,
  InterpolatedStringEnd,
  Unknown,
};

struct SourceToken {
  SourceTokenKind kind;
  std::string text;
  SourceSpan span;
};

enum class SourceSyntaxDiagnosticKind : std::uint8_t {
  UnknownCharacter,
  MalformedNumericLiteral,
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
  ExpectedFieldInitializer,
  MissingEnd,
  UnmatchedElse,
  NestedStructDeclarationUnsupported,
  // TYPE-FIRST 0.0.1: the colon-typed declaration spelling
  // `name : Type` (statement, parameter, or struct field position) is
  // removed source. Never accepted, never warned-into-compatibility.
  ColonDeclarationSyntaxRemoved,
  // String v0 literal diagnostics (source-level, never deferred to
  // the Reference Executor).
  UnterminatedStringLiteral,
  RawNewlineInStringLiteral,
  UnknownStringEscape,
  InvalidStringLiteralUtf8,
  // N2 Gate C interpolated String diagnostics (structural source
  // errors, same disposition family as the String literal ones).
  UnterminatedInterpolatedString,
  LoneClosingBraceInInterpolation,
  EmptyInterpolationHole,
  // Gate D: the dedicated exact-classification declaration
  // `Rational ? Irrational x` (either spelling order) declares ONE
  // persistent binding whose declared domain is exactly
  // {Rational, Irrational}. Any other `Type ? Type name` shape -
  // duplicated classes or non-classification types - is rejected here;
  // `?` never becomes a general union/expression grammar.
  InvalidExactClassDomain,
  // Gate G: receiver-looking type()/istype() are dedicated stable-binding
  // intrinsics. These diagnostics never authorize a general method or generic
  // TypeExpr grammar.
  InvalidTypeObservationReceiver,
  InvalidTypeObservationArity,
  InvalidTypeObservationPattern,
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

enum class SourceTypePatternKind : std::uint8_t {
  Concrete,
  UnclarifiedFamily,
  UnclarifiedExactDomain,
};

// Gate G contextual istype() pattern syntax. This is deliberately separate
// from SourceTypeReferenceSyntax/TypeExpr: angle brackets are accepted only
// while parsing the Unclarified observation family inside istype().
struct SourceTypePatternSyntax {
  SourceTypePatternKind kind = SourceTypePatternKind::Concrete;
  SourceSpan span;
  std::optional<SourceTypeReferenceSyntax> concrete;
  std::vector<SourceTypeReferenceSyntax> domainMembers;
};

enum class SourceResultAlternativeRole : std::uint8_t {
  Normal,
  Error,
};

// Dedicated function-completion syntax.  This is deliberately not a
// SourceTypeReferenceSyntax extension: `?` and `!` never enter TypeExpr.
// sourceOrder is retained for diagnostics/documentation only.
struct SourceResultAlternativeSyntax {
  SourceTypeReferenceSyntax payloadType;
  SourceResultAlternativeRole role = SourceResultAlternativeRole::Normal;
  SourceSpan span;
  std::optional<SourceSpan> roleSpan;
  std::size_t sourceOrder = 0;
};

struct SourceParameterSyntax {
  std::string name;
  std::optional<QuantityName> quantityName;
  std::optional<SourceTypeReferenceSyntax> type;
  SourceSpan span;
  // PARAM-BOUNDARY-SURFACE: contextual `consuming` modifier evidence.
  // Syntax-only declaration fact; the formation pipeline is the sole
  // authority that projects it into BoundaryOwnership. Never inferred
  // from type/name/body/policy/backend.
  bool consumingModifier = false;
  SourceSpan consumingSpan;
};

struct SourceSyntaxNode;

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

// TYPE-FIRST 0.0.1: one declarator of a typed declaration statement
// (`Type name`, `Type name = expr`, `Type a = 0, b = 1`). Each declarator
// is an INDEPENDENT declaration event with its own name span and its own
// optional initializer expression; declaration + initialization run
// left-to-right, later declarators see earlier ones.
struct SourceDeclaratorSyntax {
  std::string name;
  SourceSpan nameSpan;
  std::optional<SourceQuantityOccurrenceSyntax> quantityOccurrence;
  // Owned initializer expression; null when the declarator has no `=`.
  std::unique_ptr<SourceSyntaxNode> initializer;
};

enum class SourceSyntaxKind : std::uint8_t {
  Error,
  Sequence,
  Function,
  StructDeclaration,
  If,
  Return,
  Discard,
  ResultHandler,
  ResultCase,
  Assignment,
  VariableDeclaration,
  // Gate D: dedicated persistent exact-classification declaration
  // `Rational ? Irrational x` (reverse spelling accepted, ONE canonical
  // declared domain {Rational, Irrational}). This is a contextual
  // declaration form ONLY: `resultType` carries the first class
  // spelling, `domainType` the second, `declarators` the declarator
  // list, and `text` the canonical "Rational ? Irrational" presentation.
  // It is NOT a general union TypeExpr and never enters expression
  // position.
  ExactClassDeclaration,
  // Gate G dedicated stable-binding intrinsics. children[0] is the binding
  // root syntax; TypePredicate additionally carries typePattern. Neither is a
  // FieldAccess or Call and neither enables general receiver dispatch.
  TypeObservation,
  TypePredicate,
  // TYPE-FIRST 0.0.1 mutation sugar. Statement-only forms whose outward
  // result is Unit: one existing initialized assignable binding target,
  // one underlying frozen operator, one assignment-back.
  CompoundAssignment,
  IncrementStatement,
  For,
  While,
  Break,
  Continue,
  IntegerLiteral,
  FloatLiteral,
  BoolLiteral,
  // String v0: node.text is the DECODED, UTF-8-validated payload; the
  // span covers the full quoted region for diagnostics.
  StringLiteral,
  // N2 Gate C: interpolated String `$"..."`. children are the hole
  // expressions in source order; stringSegments are the decoded literal
  // segments (exactly children.size() + 1 entries). The node's semantic
  // type is an ordinary String: interpolation CONSTRUCTS a value, it is
  // not an output form.
  InterpolatedString,
  UnitLiteral,
  Identifier,
  MathematicalVariable,
  MathematicalElementReference,
  MathematicalIterationReference,
  Call,
  Try,
  // Named-field nominal construction (Phase 5B.1, frozen Syntax Gate
  // spelling): S(a = expr, b = expr). The head is an explicit nominal
  // type name; each initializer clause pairs a field designator with
  // an ordinary RHS expression.
  NominalConstruction,
  // True prefix syntax. children[0] is the operand in source order; text is
  // the operator spelling. It is never rewritten as a binary expression.
  Unary,
  Binary,
  // Struct v0 Closure S2: logical field projection ONLY. base.field
  // and base.a.b (nested FieldAccess nodes). The field name is carried
  // in text/nameSpan; the base expression is children[0]. No methods,
  // no property dispatch, no receiver protocol.
  FieldAccess,
};

// This is the sole structural source representation for the Step 232 slice.
// Fields are syntax-only: no result type, ownership, tail, or discardability
// decision is stored here.
//
// StructDeclaration nodes carry their field lines in `fields` (declaration
// order, name + type spelling only). Nominal identity, schema resolution,
// and derived semantics live downstream in the program type context, never
// in this syntax node.
// One named initializer clause of a NominalConstruction node. The
// designator is a SOURCE field name (spelling + span); its FieldId
// identity is established later, by the construction semantic layer
// against the authoritative nominal descriptor — never here.
struct SourceFieldInitializerSyntax {
  std::string name;
  SourceSpan nameSpan;

  friend constexpr bool operator==(const SourceFieldInitializerSyntax&,
                                   const SourceFieldInitializerSyntax&) =
      default;
};

// PARAM-BOUNDARY-SURFACE: per-argument call-boundary intent. This is
// acknowledgement metadata on the argument SLOT of a Call node — never
// an expression, never a binding, never semantic ownership by itself.
// The canonical contract and Step-236/AFRESH remain the sole ownership
// authorities.
enum class SourceCallBoundaryIntentKind : std::uint8_t {
  None,
  ConsumeAcknowledged,
};

struct SourceCallArgumentIntentSyntax {
  SourceCallBoundaryIntentKind kind = SourceCallBoundaryIntentKind::None;
  SourceSpan span;
};

struct SourceSyntaxNode {
  SourceSyntaxKind kind;
  SourceSpan span;
  std::string text;
  std::optional<SourceSpan> nameSpan;
  std::optional<SourceQuantityOccurrenceSyntax> quantityOccurrence;
  std::vector<SourceParameterSyntax> parameters;
  std::optional<SourceTypeReferenceSyntax> resultType;
  // ExactClassDeclaration only: the SECOND exact-class spelling of the
  // dedicated `Rational ? Irrational` declaration (resultType carries
  // the first). Both spellings keep their own source evidence; the
  // canonical declared domain {Rational, Irrational} is established by
  // the semantic layer, never re-derived from spelling downstream.
  std::optional<SourceTypeReferenceSyntax> domainType;
  // TypePredicate only: contextual static pattern syntax. It is never an
  // expression child and therefore can never resolve to a runtime binding.
  std::optional<SourceTypePatternSyntax> typePattern;
  // Function: the complete dedicated result contract.  The legacy
  // resultType projection is populated only for a one-alternative NORMAL
  // contract so existing single-result consumers remain exact.
  // ResultCase: exactly one selector alternative.
  std::vector<SourceResultAlternativeSyntax> resultAlternatives;
  // VariableDeclaration only: the ordered declarator list of the typed
  // declaration. `text` is the single shared TypeExpr spelling;
  // `resultType` is its syntax evidence. The old node-level
  // name/nameSpan/quantityOccurrence fields are NOT used by typed
  // declarations anymore; every declarator carries its own evidence.
  std::vector<SourceDeclaratorSyntax> declarators;
  // CompoundAssignment / IncrementStatement only: the source spelling of
  // the mutation operator ("+=", "-=", "*=", "/=", "++", "--").
  // `text` carries the TARGET binding name (exactly like Assignment);
  // the operator spelling is a separate syntax fact, never re-derived
  // from spans.
  std::string mutationOperator;
  std::vector<SourceFieldDeclarationSyntax> fields;
  // NominalConstruction only: field designators, parallel to `children`
  // (children[i] is the RHS expression of initializers[i]).
  std::vector<SourceFieldInitializerSyntax> initializers;
  // Call only: per-argument boundary intents, parallel to `children`
  // (children[i] is the argument expression of argumentIntents[i]).
  // The parser guarantees exactly one entry per call argument; the
  // callee expression is never an intent slot.
  std::vector<SourceCallArgumentIntentSyntax> argumentIntents;
  // InterpolatedString only: the decoded literal segments, parallel to
  // the holes (children): exactly children.size() + 1 entries; segment i
  // precedes hole i. Carries DECODED text only — escapes and {{/}} were
  // resolved by the scanner; nothing downstream re-parses spelling.
  std::vector<std::string> stringSegments;
  std::vector<std::unique_ptr<SourceSyntaxNode>> children;
  bool blockForm = false;
  // While only: the one-time header initializer of the two-clause form
  // `while <initializer>; <condition>`. The initializer is an ordinary
  // statement node (Assignment for the first-binding form `while i = 0; c`,
  // VariableDeclaration for the typed form `while Int64 i = 0; c`, each
  // parsed with the same statement-level recognition as statement()); the
  // condition remains
  // children[0] and the body children[1] in BOTH while forms, so no stage
  // ever re-derives the form from source text. Empty for the ordinary
  // single-clause while.
  std::unique_ptr<SourceSyntaxNode> whileInitializer;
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
