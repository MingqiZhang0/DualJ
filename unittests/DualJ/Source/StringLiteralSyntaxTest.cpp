#include "DualJ/Source/SourceSyntax.h"

#include <cstdint>
#include <iostream>
#include <source_location>
#include <string>
#include <string_view>

// DualJ String v0 lexer/parser certificates (S1-S9 + quoted-region
// protection). All payload/diagnostic facts are checked at the source
// layer: quote recognition, escape decoding, UTF-8 validation, and
// malformed-literal rejection happen HERE, never in the executor.

using namespace dualj::source;

namespace {

std::size_t assertionCount = 0;

[[nodiscard]] bool expect(
    bool condition,
    std::source_location location = std::source_location::current()) {
  ++assertionCount;
  if (!condition)
    std::cerr << "failed string-literal-syntax assertion at "
              << location.line() << "\n";
  return condition;
}

[[nodiscard]] std::string literalOf(std::string_view source) {
  const auto lexed = lexDualJSource(source);
  for (const auto &token : lexed.tokens)
    if (token.kind == SourceTokenKind::StringLiteral)
      return token.text;
  return {};
}

[[nodiscard]] bool hasSyntaxDiagnostic(std::string_view source,
                                       SourceSyntaxDiagnosticKind kind) {
  const auto lexed = lexDualJSource(source);
  for (const auto &diagnostic : lexed.diagnostics)
    if (diagnostic.kind == kind)
      return true;
  return false;
}

} // namespace

int main() {
  bool ok = true;

  // S1: empty literal.
  ok &= expect(literalOf("\"\"") == "");

  // S2: ASCII literal, exact bytes.
  ok &= expect(literalOf("\"Hello\"") == "Hello");

  // S3: UTF-8 literal preserved byte-exactly (no normalization).
  ok &= expect(literalOf("\"\xE4\xBD\xA0\xE5\xA5\xBD\"") ==
               "\xE4\xBD\xA0\xE5\xA5\xBD"); // 你好

  // S4-S7: the exact v0 escape set decodes to the exact bytes.
  ok &= expect(literalOf("\"a\\nb\"") == "a\nb");
  ok &= expect(literalOf("\"a\\tb\"") == "a\tb");
  ok &= expect(literalOf("\"\\\"DualJ\\\"\"") == "\"DualJ\"");
  ok &= expect(literalOf("\"\\\\\"") == "\\");

  // S8: unknown escape rejection (lexer-level, with a span).
  ok &= expect(hasSyntaxDiagnostic("\"bad\\qescape\"",
                                   SourceSyntaxDiagnosticKind::
                                       UnknownStringEscape));

  // S9: unterminated literal rejection + raw physical newline.
  ok &= expect(hasSyntaxDiagnostic("\"unterminated",
                                   SourceSyntaxDiagnosticKind::
                                       UnterminatedStringLiteral));
  ok &= expect(hasSyntaxDiagnostic("\"a\nb\"",
                                   SourceSyntaxDiagnosticKind::
                                       RawNewlineInStringLiteral));

  // Invalid UTF-8 payload rejection.
  ok &= expect(hasSyntaxDiagnostic(std::string("\"bad") +
                                           static_cast<char>(0xFF) +
                                           "\"",
                                   SourceSyntaxDiagnosticKind::
                                       InvalidStringLiteralUtf8));

  // Dangling trailing backslash (source ends inside the literal, right
  // after the backslash) rejects deterministically.
  ok &= expect(hasSyntaxDiagnostic("\"abc\\",
                                   SourceSyntaxDiagnosticKind::
                                       UnknownStringEscape));

  // Quoted-region protection: operators, keywords, and comment markers
  // inside a literal are payload bytes, never re-lexed.
  {
    const std::string source =
        "println(\"while i = 0; i < 10 # not a comment\")";
    const auto lexed = lexDualJSource(source);
    std::size_t stringTokens = 0;
    for (const auto &token : lexed.tokens)
      if (token.kind == SourceTokenKind::StringLiteral) {
        ++stringTokens;
        ok &= expect(token.text ==
                    "while i = 0; i < 10 # not a comment");
      }
    ok &= expect(stringTokens == 1);
  }

  // Parse-level: a string literal becomes a StringLiteral node with the
  // decoded payload as node.text.
  {
    const auto parsed = parseDualJSource("\"a\\nb\"");
    ok &= expect(!parsed.roots.empty());
    if (!parsed.roots.empty())
      ok &= expect(parsed.roots.front()->kind ==
                   SourceSyntaxKind::StringLiteral &&
                   parsed.roots.front()->text == "a\nb");
  }

  if (!ok)
    return 1;
  std::cout << "STRING_LITERAL_SYNTAX_PASS assertions="
            << assertionCount << "\n";
  return 0;
}
