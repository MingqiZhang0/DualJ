#include "DualJ/Source/SourceSyntax.h"

#include <cstdint>
#include <iostream>
#include <source_location>
#include <string>
#include <string_view>

// N2 Gate C interpolated-String `$"..."` lexer/parser certificates.
// Structured tokenization only: Start is a marker, Middle/End carry the
// DECODED literal segments, and holes appear as ordinary token streams
// between them. The escape decoder is the SAME one ordinary String
// literals use; `{{`/`}}` are the literal-brace forms. Malformed shapes
// are source-level diagnostics with spans, never silent acceptance.

using namespace dualj::source;

namespace {

std::size_t assertionCount = 0;
std::size_t failureCount = 0;

[[nodiscard]] bool expect(
    bool condition,
    std::source_location location = std::source_location::current()) {
  ++assertionCount;
  if (!condition) {
    ++failureCount;
    std::cerr << "failed interpolated-string-syntax assertion at "
              << location.line() << "\n";
  }
  return condition;
}

[[nodiscard]] bool hasDiagnostic(
    const SourceLexResult &lexed, SourceSyntaxDiagnosticKind kind) {
  for (const auto &diagnostic : lexed.diagnostics)
    if (diagnostic.kind == kind)
      return true;
  return false;
}

[[nodiscard]] std::size_t countTokens(const SourceLexResult &lexed,
                                      SourceTokenKind kind) {
  std::size_t count = 0;
  for (const auto &token : lexed.tokens)
    if (token.kind == kind)
      ++count;
  return count;
}

[[nodiscard]] bool literalPayloadIs(const SourceLexResult &lexed,
                                    std::string_view expected) {
  for (const auto &token : lexed.tokens)
    if (token.kind == SourceTokenKind::StringLiteral)
      return token.text == expected;
  return false;
}

[[nodiscard]] const SourceSyntaxNode *findInterpolationNode(
    const SourceSyntaxNode &node) {
  if (node.kind == SourceSyntaxKind::InterpolatedString)
    return &node;
  for (const auto &child : node.children)
    if (const auto *found = findInterpolationNode(*child))
      return found;
  for (const auto &declarator : node.declarators)
    if (declarator.initializer)
      if (const auto *found = findInterpolationNode(*declarator.initializer))
        return found;
  return nullptr;
}

[[nodiscard]] const SourceSyntaxNode *findInterpolation(
    const SourceParseResult &parsed) {
  for (const auto &root : parsed.roots)
    if (const auto *found = findInterpolationNode(*root))
      return found;
  return nullptr;
}

} // namespace

int main() {
  bool ok = true;

  // Literal-only interpolation: Start marker + one End carrying the
  // whole decoded literal. No hole machinery involved.
  {
    const auto lexed = lexDualJSource("$\"hello\"");
    ok &= expect(lexed.diagnostics.empty());
    ok &= expect(countTokens(lexed, SourceTokenKind::InterpolatedStringStart) ==
                 1);
    ok &= expect(countTokens(lexed, SourceTokenKind::InterpolatedStringEnd) ==
                 1);
    ok &= expect(countTokens(lexed, SourceTokenKind::InterpolatedStringMiddle) ==
                 0);
    for (const auto &token : lexed.tokens)
      if (token.kind == SourceTokenKind::InterpolatedStringEnd)
        ok &= expect(token.text == "hello");
  }

  // Empty interpolation.
  {
    const auto lexed = lexDualJSource("$\"\"");
    ok &= expect(lexed.diagnostics.empty());
    ok &= expect(countTokens(lexed, SourceTokenKind::InterpolatedStringEnd) ==
                 1);
  }

  // One hole: Start, Middle("x = "), Identifier(x), End("") — the hole
  // braces are consumed structurally and never appear as tokens.
  {
    const auto lexed = lexDualJSource("$\"x = {x}\"");
    ok &= expect(lexed.diagnostics.empty());
    ok &= expect(countTokens(lexed, SourceTokenKind::InterpolatedStringMiddle) ==
                 1);
    ok &= expect(countTokens(lexed, SourceTokenKind::InterpolatedStringEnd) ==
                 1);
    ok &= expect(countTokens(lexed, SourceTokenKind::Identifier) == 1);
    ok &= expect(countTokens(lexed, SourceTokenKind::LeftBrace) == 0);
    ok &= expect(countTokens(lexed, SourceTokenKind::RightBrace) == 0);
    for (const auto &token : lexed.tokens)
      if (token.kind == SourceTokenKind::InterpolatedStringMiddle)
        ok &= expect(token.text == "x = ");
  }

  // Two holes with an inter-hole segment.
  {
    const auto lexed = lexDualJSource("$\"{a} + {b}\"");
    ok &= expect(lexed.diagnostics.empty());
    ok &= expect(countTokens(lexed, SourceTokenKind::InterpolatedStringMiddle) ==
                 2);
    bool sawMiddleSegment = false;
    for (const auto &token : lexed.tokens)
      if (token.kind == SourceTokenKind::InterpolatedStringMiddle &&
          token.text == " + ")
        sawMiddleSegment = true;
    ok &= expect(sawMiddleSegment);
  }

  // Ordinary expression grammar inside holes: binary operator tokens are
  // real tokens between the segment markers.
  {
    const auto lexed = lexDualJSource("$\"{a + b}\"");
    ok &= expect(lexed.diagnostics.empty());
    ok &= expect(countTokens(lexed, SourceTokenKind::Plus) == 1);
    ok &= expect(countTokens(lexed, SourceTokenKind::Identifier) == 2);
  }

  // Brace escaping: {{ and }} decode to literal braces; ordinary string
  // escapes apply in segments (\n decodes to LF).
  {
    const auto lexed = lexDualJSource("$\"{{x}}\"");
    ok &= expect(lexed.diagnostics.empty());
    for (const auto &token : lexed.tokens)
      if (token.kind == SourceTokenKind::InterpolatedStringEnd)
        ok &= expect(token.text == "{x}");
  }
  {
    const auto lexed = lexDualJSource("$\"a\\n{x}\"");
    ok &= expect(lexed.diagnostics.empty());
    for (const auto &token : lexed.tokens)
      if (token.kind == SourceTokenKind::InterpolatedStringMiddle)
        ok &= expect(token.text == "a\n");
  }

  // Nested interpolated string inside a hole: the inner hole braces are
  // tracked independently of the outer ones.
  {
    const auto lexed = lexDualJSource("$\"outer {$\"inner {y}\"} end\"");
    ok &= expect(lexed.diagnostics.empty());
    ok &= expect(countTokens(lexed, SourceTokenKind::InterpolatedStringStart) ==
                 2);
    ok &= expect(countTokens(lexed, SourceTokenKind::InterpolatedStringEnd) ==
                 2);
  }

  // Ordinary strings are UNAFFECTED: "x = {x}" stays one literal token
  // with the braces as payload bytes.
  {
    const auto lexed = lexDualJSource("\"x = {x}\"");
    ok &= expect(lexed.diagnostics.empty());
    ok &= expect(countTokens(lexed, SourceTokenKind::StringLiteral) == 1);
    ok &= expect(countTokens(lexed, SourceTokenKind::InterpolatedStringStart) ==
                 0);
    ok &= expect(literalPayloadIs(lexed, "x = {x}"));
  }

  // A lone $ stays an ordinary unknown character.
  {
    const auto lexed = lexDualJSource("$x");
    ok &= expect(hasDiagnostic(
        lexed, SourceSyntaxDiagnosticKind::UnknownCharacter));
  }

  // Malformed: lone } in a literal segment.
  ok &= expect(hasDiagnostic(lexDualJSource("$\"a } b\""),
                             SourceSyntaxDiagnosticKind::
                                 LoneClosingBraceInInterpolation));
  // Malformed: unterminated literal.
  ok &= expect(hasDiagnostic(lexDualJSource("$\"abc"),
                             SourceSyntaxDiagnosticKind::
                                 UnterminatedInterpolatedString));
  // Malformed: unterminated hole (EOF while a hole is open).
  ok &= expect(hasDiagnostic(lexDualJSource("$\"x = {y"),
                             SourceSyntaxDiagnosticKind::
                                 UnterminatedInterpolatedString));
  // Malformed: raw newline inside an interpolated segment.
  ok &= expect(hasDiagnostic(lexDualJSource("$\"a\nb\""),
                             SourceSyntaxDiagnosticKind::
                                 RawNewlineInStringLiteral));

  // Parser level: hole structure lands in the syntax tree — one
  // InterpolatedString node, segments == holes + 1, holes are ordinary
  // expression children. Empty holes are diagnosed.
  {
    const auto parsed = parseDualJSource(
        "function main() -> Unit\n"
        "    Int64 x = 1\n"
        "    String s = $\"a{x}b{x}c\"\n"
        "end\n");
    ok &= expect(parsed.diagnostics.empty());
    const auto *declared = findInterpolation(parsed);
    ok &= expect(declared != nullptr);
    if (declared != nullptr) {
      ok &= expect(declared->children.size() == 2);
      ok &= expect(declared->stringSegments.size() == 3);
      ok &= expect(declared->stringSegments[0] == "a");
      ok &= expect(declared->stringSegments[1] == "b");
      ok &= expect(declared->stringSegments[2] == "c");
    }
  }
  {
    const auto parsed = parseDualJSource(
        "function main() -> Unit\n"
        "    print($\"{}\")\n"
        "end\n");
    bool sawEmptyHole = false;
    for (const auto &diagnostic : parsed.diagnostics)
      if (diagnostic.kind == SourceSyntaxDiagnosticKind::EmptyInterpolationHole)
        sawEmptyHole = true;
    ok &= expect(sawEmptyHole);
  }

  std::cerr << "INTERPOLATED_STRING_SYNTAX_PASS assertions="
            << assertionCount << " failures=" << failureCount << "\n";
  return failureCount == 0 ? 0 : 1;
}
