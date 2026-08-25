#include "DualJ/Source/SourceSyntax.h"

#include <initializer_list>
#include <utility>

namespace dualj::source {
namespace {

[[nodiscard]] constexpr SourceSpan joined(SourcePosition begin,
                                          SourcePosition end) {
  return SourceSpan{begin, end};
}

[[nodiscard]] constexpr bool asciiLetter(char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

[[nodiscard]] constexpr bool asciiDigit(char c) {
  return c >= '0' && c <= '9';
}

[[nodiscard]] constexpr bool identifierContinuation(char c) {
  return asciiLetter(c) || asciiDigit(c) || c == '_';
}

// String tokens expose decoded UTF-8 payloads to every later stage.  Keep
// validation local to the scanner so no consumer can accidentally reinterpret
// source spelling or accept a platform-specific encoding.
[[nodiscard]] bool validUtf8(std::string_view bytes) {
  std::size_t cursor = 0;
  while (cursor < bytes.size()) {
    const auto lead = static_cast<unsigned char>(bytes[cursor]);
    if (lead < 0x80) {
      ++cursor;
      continue;
    }

    std::size_t length = 0;
    std::uint32_t codePoint = 0;
    if ((lead & 0xe0) == 0xc0) {
      length = 2;
      codePoint = lead & 0x1f;
      if (codePoint < 2)
        return false;
    } else if ((lead & 0xf0) == 0xe0) {
      length = 3;
      codePoint = lead & 0x0f;
    } else if ((lead & 0xf8) == 0xf0) {
      length = 4;
      codePoint = lead & 0x07;
    } else {
      return false;
    }

    if (cursor + length > bytes.size())
      return false;
    for (std::size_t i = 1; i < length; ++i) {
      const auto continuation =
          static_cast<unsigned char>(bytes[cursor + i]);
      if ((continuation & 0xc0) != 0x80)
        return false;
      codePoint = (codePoint << 6) | (continuation & 0x3f);
    }

    if ((length == 3 && codePoint < 0x800) ||
        (length == 4 && codePoint < 0x10000) ||
        codePoint > 0x10ffff ||
        (codePoint >= 0xd800 && codePoint <= 0xdfff))
      return false;
    cursor += length;
  }
  return true;
}

class Scanner {
public:
  explicit Scanner(std::string_view source) : source_(source) {}

  [[nodiscard]] SourceLexResult scan() {
    while (!finished())
      scanToken();
    // EOF inside an interpolation hole: the hole's `}` never arrived.
    // Report each still-open hole at its own span.
    for (const auto &hole : interpolationHoles_)
      report(SourceSyntaxDiagnosticKind::UnterminatedInterpolatedString,
             hole.span, "interpolation hole is missing its closing '}'");
    interpolationHoles_.clear();
    tokens_.push_back(
        SourceToken{SourceTokenKind::EndOfFile, {}, joined(place_, place_)});
    return SourceLexResult{std::move(tokens_), std::move(diagnostics_)};
  }

private:
  [[nodiscard]] bool finished() const { return place_.offset >= source_.size(); }

  [[nodiscard]] char look(std::size_t distance = 0) const {
    const auto offset = place_.offset + distance;
    return offset < source_.size() ? source_[offset] : '\0';
  }

  char take() {
    const char c = source_[place_.offset++];
    if (c == '\n') {
      ++place_.line;
      place_.column = 1;
    } else {
      ++place_.column;
    }
    return c;
  }

  void emit(SourceTokenKind kind, SourcePosition begin) {
    emit(kind, begin,
         std::string{source_.substr(begin.offset,
                                    place_.offset - begin.offset)});
  }

  void emit(SourceTokenKind kind, SourcePosition begin, std::string text) {
    tokens_.push_back(
        SourceToken{kind, std::move(text), joined(begin, place_)});
  }

  void report(SourceSyntaxDiagnosticKind kind, SourceSpan span,
              std::string message) {
    diagnostics_.push_back(
        SourceSyntaxDiagnostic{kind, span, std::move(message)});
  }

  void scanBackslashes(SourcePosition begin) {
    std::size_t count = 0;
    while (look() == '\\') {
      take();
      ++count;
    }
    if (count == 1) {
      emit(SourceTokenKind::LeftDivide, begin);
      return;
    }
    while (asciiLetter(look()))
      take();
    if (count == 2) {
      emit(SourceTokenKind::QuantitySymbolCandidate, begin);
      if (place_.offset == begin.offset + 2)
        report(SourceSyntaxDiagnosticKind::MissingQuantityCommand,
               joined(begin, place_),
               "double backslash must be followed by an ASCII quantity command");
      return;
    }
    emit(SourceTokenKind::MalformedBackslashRun, begin);
    report(SourceSyntaxDiagnosticKind::MalformedBackslashRun,
           joined(begin, place_),
           "only one operator backslash or exactly two quantity backslashes are valid");
  }

  // The ONE String escape decoder, shared by ordinary string literals
  // and interpolated-string literal segments (N2 Gate C): \n \t \" \\
  // only. Never create a second, subtly different escape table.
  void scanStringEscape(std::string &decoded) {
    const auto escapeBegin = place_;
    take();
    if (finished()) {
      report(SourceSyntaxDiagnosticKind::UnknownStringEscape,
             joined(escapeBegin, place_),
             "dangling trailing backslash in string literal");
      return;
    }
    switch (take()) {
    case 'n': decoded.push_back('\n'); break;
    case 't': decoded.push_back('\t'); break;
    case '"': decoded.push_back('"'); break;
    case '\\': decoded.push_back('\\'); break;
    default:
      report(SourceSyntaxDiagnosticKind::UnknownStringEscape,
             joined(escapeBegin, place_),
             "unknown escape sequence in string literal");
      break;
    }
  }

  void scanString(SourcePosition begin) {
    take(); // opening quote
    std::string decoded;
    bool closed = false;
    while (!finished()) {
      if (look() == '\n' || look() == '\r') {
        report(SourceSyntaxDiagnosticKind::RawNewlineInStringLiteral,
               joined(begin, place_),
               "string literal cannot span a physical source line");
        break;
      }
      if (look() == '"') {
        take();
        closed = true;
        break;
      }
      if (look() != '\\') {
        decoded.push_back(take());
        continue;
      }
      scanStringEscape(decoded);
    }

    if (!closed)
      report(SourceSyntaxDiagnosticKind::UnterminatedStringLiteral,
             joined(begin, place_),
             "string literal is missing its closing quote");
    if (!validUtf8(decoded))
      report(SourceSyntaxDiagnosticKind::InvalidStringLiteralUtf8,
             joined(begin, place_),
             "string literal payload is not valid UTF-8");
    emit(SourceTokenKind::StringLiteral, begin, std::move(decoded));
  }

  // N2 Gate C: `$"..."` interpolated String. `$"` opens it; the Start
  // token is a pure marker, then each literal segment rides on a Middle
  // (before a hole) or End (after the last hole, closes the string)
  // token. A hole's `{`/`}` are consumed structurally and never emitted:
  // the hole's expression appears as ordinary tokens scanned by the
  // NORMAL scanner mode, so holes reuse the ordinary expression grammar.
  void scanInterpolatedString(SourcePosition begin) {
    take(); // $
    take(); // opening quote
    emit(SourceTokenKind::InterpolatedStringStart, begin, {});
    scanInterpolationSegment();
  }

  // Scans one literal segment of an interpolated string up to the next
  // hole open, the closing quote, or EOF/error. Emits Middle when a hole
  // opens (and records the hole frame so the matching `}` resumes
  // segment scanning) or End when the string closes.
  void scanInterpolationSegment() {
    const auto segmentBegin = place_;
    std::string decoded;
    bool closed = false;
    while (!finished()) {
      const char c = look();
      if (c == '\n' || c == '\r') {
        report(SourceSyntaxDiagnosticKind::RawNewlineInStringLiteral,
               joined(segmentBegin, place_),
               "string literal cannot span a physical source line");
        break;
      }
      if (c == '"') {
        take();
        closed = true;
        break;
      }
      if (c == '{') {
        if (look(1) == '{') {
          take();
          take();
          decoded.push_back('{');
          continue;
        }
        // Hole open: consumed structurally, never a token. Record the
        // brace depth so the MATCHING `}` (nested braces inside the hole
        // keep the depth above ours) resumes segment scanning.
        take();
        interpolationHoles_.push_back({joined(segmentBegin, place_),
                                       braceDepth_});
        if (!validUtf8(decoded))
          report(SourceSyntaxDiagnosticKind::InvalidStringLiteralUtf8,
                 joined(segmentBegin, place_),
                 "string literal payload is not valid UTF-8");
        emit(SourceTokenKind::InterpolatedStringMiddle, segmentBegin,
             std::move(decoded));
        return;
      }
      if (c == '}') {
        if (look(1) == '}') {
          take();
          take();
          decoded.push_back('}');
          continue;
        }
        report(SourceSyntaxDiagnosticKind::LoneClosingBraceInInterpolation,
               joined(place_, SourcePosition{place_.offset + 1,
                                             place_.line, place_.column + 1}),
               "lone '}' inside an interpolated string; write '}}' for a "
               "literal closing brace");
        take();
        continue;
      }
      if (c == '\\') {
        scanStringEscape(decoded);
        continue;
      }
      decoded.push_back(take());
    }

    if (!validUtf8(decoded))
      report(SourceSyntaxDiagnosticKind::InvalidStringLiteralUtf8,
             joined(segmentBegin, place_),
             "string literal payload is not valid UTF-8");
    if (!closed)
      report(SourceSyntaxDiagnosticKind::UnterminatedInterpolatedString,
             joined(segmentBegin, place_),
             "interpolated string is missing its closing quote");
    emit(SourceTokenKind::InterpolatedStringEnd, segmentBegin,
         std::move(decoded));
  }


  void scanIdentifier(SourcePosition begin) {
    take();
    while (identifierContinuation(look()))
      take();
    const auto spelling =
        source_.substr(begin.offset, place_.offset - begin.offset);
    SourceTokenKind kind = SourceTokenKind::Identifier;
    if (spelling == "function") kind = SourceTokenKind::KwFunction;
    else if (spelling == "end") kind = SourceTokenKind::KwEnd;
    else if (spelling == "if") kind = SourceTokenKind::KwIf;
    else if (spelling == "else") kind = SourceTokenKind::KwElse;
    else if (spelling == "elseif") kind = SourceTokenKind::KwElseIf;
    else if (spelling == "return") kind = SourceTokenKind::KwReturn;
    else if (spelling == "discard") kind = SourceTokenKind::KwDiscard;
    else if (spelling == "handle") kind = SourceTokenKind::KwHandle;
    else if (spelling == "case") kind = SourceTokenKind::KwCase;
    else if (spelling == "try") kind = SourceTokenKind::KwTry;
    else if (spelling == "for") kind = SourceTokenKind::KwFor;
    else if (spelling == "in") kind = SourceTokenKind::KwIn;
    else if (spelling == "while") kind = SourceTokenKind::KwWhile;
    else if (spelling == "break") kind = SourceTokenKind::KwBreak;
    else if (spelling == "continue") kind = SourceTokenKind::KwContinue;
    else if (spelling == "true") kind = SourceTokenKind::KwTrue;
    else if (spelling == "false") kind = SourceTokenKind::KwFalse;
    else if (spelling == "struct") kind = SourceTokenKind::KwStruct;
    emit(kind, begin);
  }

  void scanNumber(SourcePosition begin) {
    bool malformed = false;
    const auto digits = [&]() {
      bool any = false;
      bool previousWasDigit = false;
      while (asciiDigit(look()) || look() == '_') {
        if (look() == '_') {
          if (!previousWasDigit || !asciiDigit(look(1)))
            malformed = true;
          previousWasDigit = false;
        } else {
          any = true;
          previousWasDigit = true;
        }
        take();
      }
      return any;
    };

    static_cast<void>(digits());
    auto kind = SourceTokenKind::Integer;
    if (look() == '.' &&
        (asciiDigit(look(1)) || look(1) == '_' ||
         ((look(1) == 'e' || look(1) == 'E') &&
          (asciiDigit(look(2)) || look(2) == '+' || look(2) == '-' ||
           look(2) == '_')))) {
      kind = SourceTokenKind::Float;
      take();
      if (!digits())
        malformed = true;
    }
    if (look() == 'e' || look() == 'E') {
      kind = SourceTokenKind::Float;
      take();
      if (look() == '+' || look() == '-')
        take();
      if (!digits())
        malformed = true;
    }
    if (malformed)
      report(SourceSyntaxDiagnosticKind::MalformedNumericLiteral,
             joined(begin, place_),
             "numeric separators must appear only between digits, and an "
             "exponent requires digits");
    emit(kind, begin);
  }

  void scanToken() {
    const auto begin = place_;
    const char c = look();
    if (c == ' ' || c == '\t' || c == '\r') {
      take();
      return;
    }
    if (c == '#') {
      while (!finished() && look() != '\n')
        take();
      return;
    }
    if (c == '\n') {
      take();
      emit(SourceTokenKind::Newline, begin);
      return;
    }
    if (c == '"') {
      scanString(begin);
      return;
    }
    // N2 Gate C: `$"` opens an interpolated String. A lone `$` stays an
    // ordinary unknown character (no other meaning is reserved for it).
    if (c == '$' && look(1) == '"') {
      scanInterpolatedString(begin);
      return;
    }
    if (c == '\\') {
      scanBackslashes(begin);
      return;
    }
    if (c == '_' && !identifierContinuation(look(1))) {
      take();
      emit(SourceTokenKind::Underscore, begin);
      return;
    }
    if (asciiLetter(c) || c == '_') {
      scanIdentifier(begin);
      return;
    }
    if (asciiDigit(c)) {
      scanNumber(begin);
      return;
    }

    take();
    switch (c) {
    case '(': emit(SourceTokenKind::LeftParen, begin); return;
    case ')': emit(SourceTokenKind::RightParen, begin); return;
    case '{':
      ++braceDepth_;
      emit(SourceTokenKind::LeftBrace, begin);
      return;
    case '}':
      // N2 Gate C: a `}` at the brace depth of an open interpolation
      // hole CLOSES the hole structurally (it is not a token); scanning
      // resumes in the interpolated string's next literal segment.
      // Nested braces inside the hole keep braceDepth_ above the hole's
      // depth, so only the matching brace can close it.
      if (!interpolationHoles_.empty() &&
          braceDepth_ == interpolationHoles_.back().depth) {
        interpolationHoles_.pop_back();
        scanInterpolationSegment();
        return;
      }
      if (braceDepth_ > 0)
        --braceDepth_;
      emit(SourceTokenKind::RightBrace, begin);
      return;
    case '[': emit(SourceTokenKind::LeftBracket, begin); return;
    case ']': emit(SourceTokenKind::RightBracket, begin); return;
    case ',': emit(SourceTokenKind::Comma, begin); return;
    case ':': emit(SourceTokenKind::Colon, begin); return;
    case ';': emit(SourceTokenKind::Semicolon, begin); return;
    case '.': emit(SourceTokenKind::Dot, begin); return;
    case '+':
      if (look() == '=') {
        take();
        emit(SourceTokenKind::PlusEqual, begin);
      } else if (look() == '+') {
        take();
        emit(SourceTokenKind::PlusPlus, begin);
      } else {
        emit(SourceTokenKind::Plus, begin);
      }
      return;
    case '-':
      if (look() == '>') {
        take();
        emit(SourceTokenKind::Arrow, begin);
      } else if (look() == '=') {
        take();
        emit(SourceTokenKind::MinusEqual, begin);
      } else if (look() == '-') {
        take();
        emit(SourceTokenKind::MinusMinus, begin);
      } else {
        emit(SourceTokenKind::Minus, begin);
      }
      return;
    case '*':
      if (look() == '=') {
        take();
        emit(SourceTokenKind::StarEqual, begin);
      } else {
        emit(SourceTokenKind::Star, begin);
      }
      return;
    case '/':
      if (look() == '=') {
        take();
        emit(SourceTokenKind::SlashEqual, begin);
      } else {
        emit(SourceTokenKind::Slash, begin);
      }
      return;
    case '=':
      if (look() == '=') {
        take();
        emit(SourceTokenKind::EqualEqual, begin);
      } else {
        emit(SourceTokenKind::Equal, begin);
      }
      return;
    case '<':
      if (look() == '=') {
        take();
        emit(SourceTokenKind::LessEqual, begin);
      } else {
        emit(SourceTokenKind::Less, begin);
      }
      return;
    case '>':
      if (look() == '=') {
        take();
        emit(SourceTokenKind::GreaterEqual, begin);
      } else {
        emit(SourceTokenKind::Greater, begin);
      }
      return;
    case '!':
      if (look() == '=') {
        take();
        emit(SourceTokenKind::BangEqual, begin);
        return;
      }
      emit(SourceTokenKind::Bang, begin);
      return;
    case '?': emit(SourceTokenKind::Question, begin); return;
    default: break;
    }

    emit(SourceTokenKind::Unknown, begin);
    report(SourceSyntaxDiagnosticKind::UnknownCharacter,
           joined(begin, place_), "unknown character in DualJ source");
  }

  std::string_view source_;
  SourcePosition place_{};
  std::vector<SourceToken> tokens_;
  std::vector<SourceSyntaxDiagnostic> diagnostics_;
  // N2 Gate C: interpolation state. braceDepth_ tracks ordinary `{`
  // tokens (hole-opening braces are consumed by the segment scanner and
  // never counted); each open hole records the depth at which its `{`
  // appeared, so only the structurally matching `}` closes it.
  struct InterpolationHole {
    SourceSpan span;
    std::size_t depth;
  };
  std::size_t braceDepth_ = 0;
  std::vector<InterpolationHole> interpolationHoles_;
};

[[nodiscard]] std::unique_ptr<SourceSyntaxNode>
node(SourceSyntaxKind kind, SourceSpan span, std::string text = {}) {
  auto result = std::make_unique<SourceSyntaxNode>();
  result->kind = kind;
  result->span = span;
  result->text = std::move(text);
  return result;
}

class SyntaxParser {
public:
  explicit SyntaxParser(SourceLexResult input)
      : tokens_(std::move(input.tokens)),
        diagnostics_(std::move(input.diagnostics)) {}

  [[nodiscard]] SourceParseResult parse() {
    separators();
    while (!is(SourceTokenKind::EndOfFile)) {
      if (is(SourceTokenKind::KwElse) || is(SourceTokenKind::KwElseIf)) {
        error(SourceSyntaxDiagnosticKind::UnmatchedElse, here().span,
              "else/elseif has no matching if");
        take();
      } else if (is(SourceTokenKind::KwEnd)) {
        error(SourceSyntaxDiagnosticKind::UnexpectedToken, here().span,
              "end has no matching construct");
        take();
      } else {
        roots_.push_back(statement());
        requireStatementBoundary();
      }
      separators();
    }
    return SourceParseResult{std::move(roots_), std::move(diagnostics_)};
  }

private:
  [[nodiscard]] const SourceToken &here() const { return tokens_[cursor_]; }
  [[nodiscard]] const SourceToken &before() const { return tokens_[cursor_ - 1]; }
  [[nodiscard]] bool is(SourceTokenKind kind) const {
    return here().kind == kind;
  }
  [[nodiscard]] bool lineBoundary() const {
    return is(SourceTokenKind::Newline) || is(SourceTokenKind::Semicolon) ||
           is(SourceTokenKind::EndOfFile) || is(SourceTokenKind::KwEnd) ||
           is(SourceTokenKind::KwElse) || is(SourceTokenKind::KwElseIf);
  }

  const SourceToken &take() {
    if (!is(SourceTokenKind::EndOfFile))
      ++cursor_;
    return before();
  }

  bool accept(SourceTokenKind kind) {
    if (!is(kind))
      return false;
    take();
    return true;
  }

  bool acceptAny(std::initializer_list<SourceTokenKind> kinds) {
    for (const auto kind : kinds)
      if (accept(kind))
        return true;
    return false;
  }

  void separators() {
    while (acceptAny({SourceTokenKind::Newline, SourceTokenKind::Semicolon})) {
    }
  }

  // A physical LF remains a token everywhere. It is ignorable only after
  // the grammar has selected one of the ordinary parenthesized continuation
  // roles (parameter list, call, construction, or grouping). Quantity suffix
  // parentheses never enter this context and retain their tight-span rules.
  void softNewlines() {
    if (ordinaryParenthesisDepth_ == 0)
      return;
    while (accept(SourceTokenKind::Newline)) {
    }
  }

  [[nodiscard]] bool namedConstructionAhead() const {
    std::size_t lookahead = cursor_;
    while (lookahead < tokens_.size() &&
           tokens_[lookahead].kind == SourceTokenKind::Newline)
      ++lookahead;
    return lookahead + 1 < tokens_.size() &&
           tokens_[lookahead].kind == SourceTokenKind::Identifier &&
           tokens_[lookahead + 1].kind == SourceTokenKind::Equal;
  }

  void requireStatementBoundary() {
    if (lineBoundary())
      return;
    error(SourceSyntaxDiagnosticKind::UnexpectedToken, here().span,
          "expected a statement boundary");
    while (!lineBoundary())
      take();
  }

  void error(SourceSyntaxDiagnosticKind kind, SourceSpan span,
             std::string message) {
    diagnostics_.push_back(
        SourceSyntaxDiagnostic{kind, span, std::move(message)});
  }

  bool require(SourceTokenKind kind, SourceSyntaxDiagnosticKind diagnostic,
               std::string message) {
    if (accept(kind))
      return true;
    error(diagnostic, here().span, std::move(message));
    return false;
  }

  [[nodiscard]] bool nextIs(SourceTokenKind kind) const {
    return cursor_ + 1 < tokens_.size() && tokens_[cursor_ + 1].kind == kind;
  }

  [[nodiscard]] static bool touching(SourceSpan left, SourceSpan right) {
    return left.end.offset == right.begin.offset;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode> quantityOccurrence() {
    const auto candidate = take();
    const auto command = std::string_view{candidate.text}.substr(2);
    const auto *catalog = findQuantitySymbol(command);
    auto fullSpan = candidate.span;
    std::string spelling = candidate.text;
    std::optional<DecimalQuantityLabel> label;
    auto use = MathematicalSymbolUseKind::Variable;
    bool valid = true;

    if (is(SourceTokenKind::Underscore)) {
      const auto underscore = take();
      if (!touching(candidate.span, underscore.span)) {
        error(SourceSyntaxDiagnosticKind::IllegalWhitespaceInQuantityOccurrence,
              joined(candidate.span.begin, underscore.span.end),
              "whitespace is not allowed inside a quantity occurrence");
        valid = false;
      }
      spelling += underscore.text;
      fullSpan.end = underscore.span.end;

      SourceTokenKind closer = SourceTokenKind::Unknown;
      auto malformed =
          SourceSyntaxDiagnosticKind::MalformedQuantityIdentitySuffix;
      if (is(SourceTokenKind::LeftBrace)) {
        closer = SourceTokenKind::RightBrace;
      } else if (is(SourceTokenKind::LeftBracket)) {
        closer = SourceTokenKind::RightBracket;
        use = MathematicalSymbolUseKind::Element;
        malformed = SourceSyntaxDiagnosticKind::MalformedQuantityElementSuffix;
      } else if (is(SourceTokenKind::LeftParen)) {
        closer = SourceTokenKind::RightParen;
        use = MathematicalSymbolUseKind::Iteration;
        malformed =
            SourceSyntaxDiagnosticKind::MalformedQuantityIterationSuffix;
      } else {
        error(malformed, underscore.span,
              "quantity suffix requires a tight '{', '[', or '('");
        return node(SourceSyntaxKind::Error, fullSpan);
      }

      const auto opener = take();
      if (!touching(underscore.span, opener.span)) {
        error(SourceSyntaxDiagnosticKind::IllegalWhitespaceInQuantityOccurrence,
              joined(underscore.span.begin, opener.span.end),
              "whitespace is not allowed inside a quantity suffix");
        valid = false;
      }
      spelling += opener.text;
      fullSpan.end = opener.span.end;

      if (is(SourceTokenKind::Integer)) {
        const auto digits = take();
        if (!touching(opener.span, digits.span)) {
          error(
              SourceSyntaxDiagnosticKind::IllegalWhitespaceInQuantityOccurrence,
              joined(opener.span.begin, digits.span.end),
              "whitespace is not allowed before a quantity label");
          valid = false;
        }
        if (digits.text.size() > 1 && digits.text.front() == '0') {
          error(SourceSyntaxDiagnosticKind::LeadingZeroDecimalLabel,
                digits.span,
                "quantity decimal labels cannot contain leading zeroes");
          valid = false;
        }
        label = DecimalQuantityLabel{digits.text};
        spelling += digits.text;
        fullSpan.end = digits.span.end;
      } else if (is(SourceTokenKind::Identifier)) {
        const auto symbolic = take();
        error(SourceSyntaxDiagnosticKind::UnsupportedSymbolicQuantityLabel,
              symbolic.span,
              "symbolic quantity labels are unsupported in v0");
        spelling += symbolic.text;
        fullSpan.end = symbolic.span.end;
        valid = false;
      } else {
        error(malformed, here().span,
              "quantity suffix requires one canonical decimal label");
        valid = false;
      }

      if (is(closer)) {
        const auto close = take();
        if (!touching(fullSpan, close.span)) {
          error(
              SourceSyntaxDiagnosticKind::IllegalWhitespaceInQuantityOccurrence,
              joined(fullSpan.end, close.span.end),
              "whitespace is not allowed before a quantity suffix closer");
          valid = false;
        }
        spelling += close.text;
        fullSpan.end = close.span.end;
      } else {
        error(malformed, fullSpan,
              "quantity suffix is missing its matching closer");
        valid = false;
      }
    }

    if (command.empty())
      return node(SourceSyntaxKind::Error, fullSpan);
    if (catalog == nullptr) {
      error(SourceSyntaxDiagnosticKind::InvalidQuantitySymbol, fullSpan,
            "candidate is absent from the v0 QuantitySymbolCatalog");
      return node(SourceSyntaxKind::Error, fullSpan);
    }
    if (!valid)
      return node(SourceSyntaxKind::Error, fullSpan);

    SourceSyntaxKind kind = SourceSyntaxKind::MathematicalVariable;
    if (use == MathematicalSymbolUseKind::Element)
      kind = SourceSyntaxKind::MathematicalElementReference;
    else if (use == MathematicalSymbolUseKind::Iteration)
      kind = SourceSyntaxKind::MathematicalIterationReference;
    auto result = node(kind, fullSpan, std::move(spelling));
    result->nameSpan = fullSpan;
    result->quantityOccurrence =
        SourceQuantityOccurrenceSyntax{catalog->id, std::move(label), use};
    return result;
  }

  [[nodiscard]] std::optional<SourceTypeReferenceSyntax> typeReference() {
    if (!is(SourceTokenKind::Identifier)) {
      error(SourceSyntaxDiagnosticKind::ExpectedTypeReference, here().span,
            "expected a type-reference identifier");
      return std::nullopt;
    }
    const auto token = take();
    return SourceTypeReferenceSyntax{token.text, token.span};
  }

  [[nodiscard]] std::optional<SourceResultAlternativeSyntax>
  resultAlternative(std::size_t sourceOrder) {
    const auto type = typeReference();
    if (!type)
      return std::nullopt;
    SourceResultAlternativeSyntax alternative;
    alternative.payloadType = *type;
    alternative.span = type->span;
    alternative.sourceOrder = sourceOrder;
    if (accept(SourceTokenKind::Bang)) {
      alternative.role = SourceResultAlternativeRole::Error;
      alternative.roleSpan = before().span;
      alternative.span.end = before().span.end;
    }
    return alternative;
  }

  void resultContract(SourceSyntaxNode &function) {
    std::size_t order = 0;
    if (auto first = resultAlternative(order++))
      function.resultAlternatives.push_back(std::move(*first));
    while (accept(SourceTokenKind::Question)) {
      if (lineBoundary() || is(SourceTokenKind::Question) ||
          is(SourceTokenKind::Bang)) {
        error(SourceSyntaxDiagnosticKind::ExpectedTypeReference, here().span,
              "expected a result alternative after '?'");
        if (is(SourceTokenKind::Question) || is(SourceTokenKind::Bang))
          take();
        continue;
      }
      if (auto next = resultAlternative(order++))
        function.resultAlternatives.push_back(std::move(*next));
    }
    if (function.resultAlternatives.size() == 1 &&
        function.resultAlternatives.front().role ==
            SourceResultAlternativeRole::Normal)
      function.resultType = function.resultAlternatives.front().payloadType;
  }

  [[nodiscard]] bool typedDeclarationAhead() const {
    if (!is(SourceTokenKind::Identifier) || cursor_ + 1 >= tokens_.size())
      return false;
    return tokens_[cursor_ + 1].kind == SourceTokenKind::Identifier ||
           tokens_[cursor_ + 1].kind ==
               SourceTokenKind::QuantitySymbolCandidate;
  }

  // Gate D: the dedicated exact-classification declaration begins with
  // `Identifier ? Identifier` at statement position (e.g.
  // `Rational ? Irrational x`). This lookahead only ENTERS the
  // dedicated declaration routine; the routine itself validates that
  // the pair is exactly {Rational, Irrational}. `?` remains illegal in
  // every expression position - this is a contextual declaration form,
  // never a general TypeExpr ? TypeExpr grammar.
  [[nodiscard]] bool exactClassDeclarationAhead() const {
    if (!is(SourceTokenKind::Identifier) || cursor_ + 2 >= tokens_.size())
      return false;
    return tokens_[cursor_ + 1].kind == SourceTokenKind::Question &&
           tokens_[cursor_ + 2].kind == SourceTokenKind::Identifier;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode> statement() {
    if (accept(SourceTokenKind::KwFunction))
      return functionDeclaration(before());
    if (accept(SourceTokenKind::KwStruct)) {
      auto result = structDeclaration(before());
      if (blockDepth_ != 0)
        error(SourceSyntaxDiagnosticKind::NestedStructDeclarationUnsupported,
              result->span,
              "struct declarations are only supported at the root level");
      return result;
    }
    if (accept(SourceTokenKind::KwIf))
      return ifStatement(before());
    if (accept(SourceTokenKind::KwReturn))
      return returnStatement(before());
    if (accept(SourceTokenKind::KwDiscard))
      return discardStatement(before());
    if (accept(SourceTokenKind::KwHandle))
      return resultHandlingStatement(before());
    if (accept(SourceTokenKind::KwFor))
      return forStatement(before());
    if (accept(SourceTokenKind::KwWhile))
      return whileStatement(before());
    if (accept(SourceTokenKind::KwBreak))
      return node(SourceSyntaxKind::Break, before().span);
    if (accept(SourceTokenKind::KwContinue))
      return node(SourceSyntaxKind::Continue, before().span);
    if (accept(SourceTokenKind::KwCase)) {
      error(SourceSyntaxDiagnosticKind::UnexpectedToken, before().span,
            "case has no matching handle statement");
      return node(SourceSyntaxKind::Error, before().span);
    }
    if (exactClassDeclarationAhead())
      return exactClassDeclaration();
    if (typedDeclarationAhead())
      return variableDeclaration();

    auto expression = expressionValue();
    const auto begin = expression->span.begin;

    if (accept(SourceTokenKind::Colon)) {
      error(SourceSyntaxDiagnosticKind::ColonDeclarationSyntaxRemoved,
            before().span,
            "':' declaration syntax (name : Type) is removed; DualJ declares bindings as 'Type name'");
      static_cast<void>(typeReference());
      if (accept(SourceTokenKind::Equal))
        static_cast<void>(expressionValue());
      return node(SourceSyntaxKind::Error, joined(begin, before().span.end));
    }

    const bool bindingName =
        expression->kind == SourceSyntaxKind::Identifier ||
        expression->kind == SourceSyntaxKind::MathematicalVariable;
    if (bindingName &&
        acceptAny({SourceTokenKind::PlusEqual, SourceTokenKind::MinusEqual,
                   SourceTokenKind::StarEqual,
                   SourceTokenKind::SlashEqual})) {
      const auto operation = before();
      auto result = node(SourceSyntaxKind::CompoundAssignment,
                         expression->span, expression->text);
      result->nameSpan = expression->span;
      result->quantityOccurrence = expression->quantityOccurrence;
      result->mutationOperator = operation.text;
      result->children.push_back(expressionValue());
      result->span = joined(begin, result->children.front()->span.end);
      return result;
    }

    const bool assignmentTarget =
        bindingName ||
        expression->kind == SourceSyntaxKind::MathematicalElementReference ||
        expression->kind == SourceSyntaxKind::MathematicalIterationReference;
    if (assignmentTarget && accept(SourceTokenKind::Equal)) {
      auto result = node(SourceSyntaxKind::Assignment, expression->span,
                         expression->text);
      result->nameSpan = expression->span;
      result->quantityOccurrence = expression->quantityOccurrence;
      result->children.push_back(expressionValue());
      result->span = joined(begin, result->children.front()->span.end);
      return result;
    }

    if (bindingName &&
        acceptAny({SourceTokenKind::PlusPlus, SourceTokenKind::MinusMinus})) {
      const auto operation = before();
      auto result = node(SourceSyntaxKind::IncrementStatement,
                         joined(begin, operation.span.end), expression->text);
      result->nameSpan = expression->span;
      result->quantityOccurrence = expression->quantityOccurrence;
      result->mutationOperator = operation.text;
      return result;
    }
    return expression;
  }

  // Shared declarator-list tail of the typed declaration forms
  // (`Type a = 0, b` and Gate D `Rational ? Irrational x`): every
  // declarator is an INDEPENDENT declaration event with its own name
  // span and its own optional initializer expression.
  void declaratorList(SourceSyntaxNode &result) {
    do {
      SourceDeclaratorSyntax declarator;
      if (is(SourceTokenKind::Identifier)) {
        const auto name = take();
        declarator.name = name.text;
        declarator.nameSpan = name.span;
      } else if (is(SourceTokenKind::QuantitySymbolCandidate)) {
        auto occurrence = quantityOccurrence();
        declarator.name = occurrence->text;
        declarator.nameSpan = occurrence->span;
        declarator.quantityOccurrence = occurrence->quantityOccurrence;
        if (occurrence->kind != SourceSyntaxKind::MathematicalVariable)
          error(SourceSyntaxDiagnosticKind::ExpectedIdentifier,
                occurrence->span,
                "declarator requires a declaration-capable quantity variable");
      } else {
        error(SourceSyntaxDiagnosticKind::ExpectedIdentifier, here().span,
              "expected a binding name after the type");
        break;
      }

      if (accept(SourceTokenKind::Equal)) {
        declarator.initializer = expressionValue();
        result.span.end = declarator.initializer->span.end;
      } else {
        result.span.end = declarator.nameSpan.end;
      }
      result.declarators.push_back(std::move(declarator));
    } while (accept(SourceTokenKind::Comma));
  }

  // Gate D: dedicated persistent exact-classification declaration.
  // `<class> ? <class> declarator (, ...)` where the two class
  // spellings must be exactly Rational and Irrational (either source
  // order accepted). The canonical node text is
  // "Rational ? Irrational" regardless of source order; both spelling
  // evidences keep their own spans. This routine is the ONLY consumer
  // of statement-level `?`: it never enters TypeExpr or expression
  // position, so no general union grammar is created.
  [[nodiscard]] std::unique_ptr<SourceSyntaxNode> exactClassDeclaration() {
    auto result = node(SourceSyntaxKind::ExactClassDeclaration, here().span);
    result->resultType = typeReference();
    if (!result->resultType)
      return result;
    result->span = result->resultType->span;
    if (!accept(SourceTokenKind::Question)) {
      // Unreachable through exactClassDeclarationAhead; fail closed.
      error(SourceSyntaxDiagnosticKind::UnexpectedToken, here().span,
            "expected '?' in an exact-classification declaration");
      return result;
    }
    result->domainType = typeReference();
    if (!result->domainType)
      return result;
    const auto &first = result->resultType->spelling;
    const auto &second = result->domainType->spelling;
    const auto domainSpan =
        joined(result->resultType->span.begin, result->domainType->span.end);
    if (first == second) {
      error(SourceSyntaxDiagnosticKind::InvalidExactClassDomain, domainSpan,
            "exact-classification declaration duplicates class '" + first +
                "'; the declared domain is exactly Rational ? Irrational");
    } else if (!((first == "Rational" && second == "Irrational") ||
                 (first == "Irrational" && second == "Rational"))) {
      error(SourceSyntaxDiagnosticKind::InvalidExactClassDomain, domainSpan,
            "'" + first + " ? " + second +
                "' is not an exact-classification domain; the only "
                "declared domain is Rational ? Irrational");
    }
    // Canonical presentation order: Rational, Irrational - independent
    // of the accepted source spelling order.
    result->text = "Rational ? Irrational";
    declaratorList(*result);
    return result;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode> variableDeclaration() {
    auto result = node(SourceSyntaxKind::VariableDeclaration, here().span);
    result->resultType = typeReference();
    if (!result->resultType)
      return result;
    result->text = result->resultType->spelling;
    result->span = result->resultType->span;
    declaratorList(*result);
    return result;
  }

  [[nodiscard]] bool isStop(
      std::initializer_list<SourceTokenKind> stops) const {
    for (const auto stop : stops)
      if (is(stop))
        return true;
    return false;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  sequence(std::initializer_list<SourceTokenKind> stops,
           SourcePosition begin) {
    auto result = node(SourceSyntaxKind::Sequence, joined(begin, begin));
    ++blockDepth_;
    separators();
    while (!is(SourceTokenKind::EndOfFile) && !isStop(stops)) {
      // A boundary token that does not belong to this construct must be
      // consumed explicitly.  This both diagnoses the mismatch and makes
      // malformed nested input provably forward-progressing.
      if (is(SourceTokenKind::KwElse) || is(SourceTokenKind::KwElseIf)) {
        error(SourceSyntaxDiagnosticKind::UnmatchedElse, here().span,
              "else/elseif has no matching if");
        take();
      } else if (is(SourceTokenKind::KwEnd)) {
        error(SourceSyntaxDiagnosticKind::UnexpectedToken, here().span,
              "end has no matching construct");
        take();
      } else {
        const auto oldCursor = cursor_;
        result->children.push_back(statement());
        if (cursor_ == oldCursor) {
          error(SourceSyntaxDiagnosticKind::UnexpectedToken, here().span,
                "parser recovery could not consume the current token");
          take();
        }
        requireStatementBoundary();
      }
      separators();
    }
    --blockDepth_;
    result->span.end = result->children.empty()
                           ? here().span.begin
                           : result->children.back()->span.end;
    return result;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  structDeclaration(const SourceToken &start) {
    auto result = node(SourceSyntaxKind::StructDeclaration, start.span);
    if (is(SourceTokenKind::Identifier)) {
      const auto name = take();
      result->text = name.text;
      result->nameSpan = name.span;
    } else {
      error(SourceSyntaxDiagnosticKind::ExpectedIdentifier, here().span,
            "expected nominal struct name");
    }
    if (!lineBoundary())
      error(SourceSyntaxDiagnosticKind::UnexpectedToken, here().span,
            "expected a line boundary before struct body");
    separators();

    while (!is(SourceTokenKind::EndOfFile) &&
           !is(SourceTokenKind::KwEnd)) {
      if (!is(SourceTokenKind::Identifier)) {
        error(SourceSyntaxDiagnosticKind::ExpectedIdentifier, here().span,
              "expected a field type or end");
        take();
        separators();
        continue;
      }

      const auto type = typeReference();
      bool abandonLine = false;
      do {
        SourceFieldDeclarationSyntax field;
        field.type = type;
        if (is(SourceTokenKind::Identifier)) {
          const auto name = take();
          field.name = name.text;
          field.nameSpan = name.span;
        } else if (is(SourceTokenKind::Colon)) {
          error(SourceSyntaxDiagnosticKind::ColonDeclarationSyntaxRemoved,
                here().span,
                "':' declaration syntax (name : Type) is removed; DualJ declares struct fields as 'Type name'");
          take();
          static_cast<void>(typeReference());
          abandonLine = true;
        } else {
          error(SourceSyntaxDiagnosticKind::ExpectedIdentifier, here().span,
                "expected a field name after the field type");
          abandonLine = true;
        }

        if (!abandonLine) {
          if (accept(SourceTokenKind::Equal)) {
            error(SourceSyntaxDiagnosticKind::UnexpectedToken, before().span,
                  "struct fields do not support initializers in v0");
            static_cast<void>(expressionValue());
          }
          result->fields.push_back(std::move(field));
        }
      } while (!abandonLine && accept(SourceTokenKind::Comma));

      if (!lineBoundary()) {
        error(SourceSyntaxDiagnosticKind::UnexpectedToken, here().span,
              "expected a line boundary after field declaration");
        while (!lineBoundary())
          take();
      }
      separators();
    }

    if (accept(SourceTokenKind::KwEnd))
      result->span.end = before().span.end;
    else {
      error(SourceSyntaxDiagnosticKind::MissingEnd, here().span,
            "struct is missing end");
      result->span.end = here().span.end;
    }
    return result;
  }

  [[nodiscard]] bool consumingParameterAhead() const {
    if (!is(SourceTokenKind::Identifier) || here().text != "consuming" ||
        cursor_ + 1 >= tokens_.size())
      return false;
    return tokens_[cursor_ + 1].kind == SourceTokenKind::Identifier ||
           tokens_[cursor_ + 1].kind ==
               SourceTokenKind::QuantitySymbolCandidate;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  functionDeclaration(const SourceToken &start) {
    auto result = node(SourceSyntaxKind::Function, start.span);
    if (is(SourceTokenKind::Identifier)) {
      const auto name = take();
      result->text = name.text;
      result->nameSpan = name.span;
    } else if (is(SourceTokenKind::QuantitySymbolCandidate)) {
      auto name = quantityOccurrence();
      result->text = name->text;
      error(SourceSyntaxDiagnosticKind::QuantityFunctionDeclarationUnsupported,
            name->span,
            "quantity-symbol function declaration names are unsupported in v0");
    } else {
      error(SourceSyntaxDiagnosticKind::ExpectedIdentifier, here().span,
            "expected function name");
    }

    const bool opened = require(SourceTokenKind::LeftParen,
                                SourceSyntaxDiagnosticKind::UnexpectedToken,
                                "expected '(' after function name");
    if (opened)
      ++ordinaryParenthesisDepth_;
    softNewlines();
    if (!is(SourceTokenKind::RightParen)) {
      while (true) {
        SourceParameterSyntax parameter;
        if (consumingParameterAhead()) {
          const auto modifier = take();
          parameter.consumingModifier = true;
          parameter.consumingSpan = modifier.span;
        }

        if (is(SourceTokenKind::Colon)) {
          error(SourceSyntaxDiagnosticKind::ColonDeclarationSyntaxRemoved,
                here().span,
                "':' declaration syntax (name : Type) is removed; DualJ declares parameters as 'Type name'");
          take();
          static_cast<void>(typeReference());
          continue;
        }

        if (is(SourceTokenKind::Identifier)) {
          parameter.type = typeReference();
        } else {
          error(SourceSyntaxDiagnosticKind::ExpectedTypeReference, here().span,
                "expected a parameter type before the parameter name");
          parameter.span = here().span;
          result->parameters.push_back(std::move(parameter));
          if (accept(SourceTokenKind::Comma)) {
            softNewlines();
            if (is(SourceTokenKind::RightParen))
              break;
          } else if (is(SourceTokenKind::RightParen) || lineBoundary()) {
            break;
          } else {
            take();
          }
          continue;
        }

        if (is(SourceTokenKind::Identifier)) {
          const auto name = take();
          parameter.name = name.text;
          parameter.span = name.span;
        } else if (is(SourceTokenKind::QuantitySymbolCandidate)) {
          auto name = quantityOccurrence();
          parameter.name = name->text;
          parameter.span = name->span;
          if (name->kind == SourceSyntaxKind::MathematicalVariable &&
              name->quantityOccurrence)
            parameter.quantityName = QuantityName{
                name->quantityOccurrence->symbol,
                name->quantityOccurrence->label};
          else
            error(SourceSyntaxDiagnosticKind::ExpectedIdentifier, name->span,
                  "parameter requires a declaration-capable quantity variable");
        } else if (is(SourceTokenKind::Colon)) {
          error(SourceSyntaxDiagnosticKind::ColonDeclarationSyntaxRemoved,
                here().span,
                "':' declaration syntax (name : Type) is removed; DualJ declares parameters as 'Type name'");
          take();
          static_cast<void>(typeReference());
          continue;
        } else {
          error(SourceSyntaxDiagnosticKind::ExpectedIdentifier, here().span,
                "expected a parameter name after the parameter type");
          parameter.span = here().span;
        }
        result->parameters.push_back(std::move(parameter));
        softNewlines();
        if (!accept(SourceTokenKind::Comma))
          break;
        softNewlines();
        if (is(SourceTokenKind::RightParen))
          break;
      }
    }

    softNewlines();
    require(SourceTokenKind::RightParen,
            SourceSyntaxDiagnosticKind::UnexpectedToken,
            "expected ')' after parameters");
    if (opened)
      --ordinaryParenthesisDepth_;
    if (require(SourceTokenKind::Arrow,
                SourceSyntaxDiagnosticKind::UnexpectedToken,
                "expected '-> ResultType' after function parameters"))
      resultContract(*result);
    if (!lineBoundary())
      error(SourceSyntaxDiagnosticKind::UnexpectedToken, here().span,
            "expected a line boundary before function body");
    separators();
    result->children.push_back(
        sequence({SourceTokenKind::KwEnd}, here().span.begin));
    if (accept(SourceTokenKind::KwEnd))
      result->span.end = before().span.end;
    else {
      error(SourceSyntaxDiagnosticKind::MissingEnd, here().span,
            "function is missing end");
      result->span.end = here().span.end;
    }
    return result;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  ifStatement(const SourceToken &start, bool ownsTerminator = true) {
    auto result = node(SourceSyntaxKind::If, start.span);
    result->children.push_back(expressionValue());
    separators();
    result->children.push_back(
        sequence({SourceTokenKind::KwElseIf, SourceTokenKind::KwElse,
                  SourceTokenKind::KwEnd},
                 here().span.begin));
    if (accept(SourceTokenKind::KwElseIf)) {
      const auto alternativeStart = before();
      auto alternative = node(SourceSyntaxKind::Sequence,
                              alternativeStart.span);
      alternative->children.push_back(
          ifStatement(alternativeStart, false));
      alternative->span.end = alternative->children.front()->span.end;
      result->children.push_back(std::move(alternative));
    } else if (accept(SourceTokenKind::KwElse)) {
      separators();
      result->children.push_back(
          sequence({SourceTokenKind::KwEnd}, here().span.begin));
    }
    if (!ownsTerminator) {
      result->span.end = here().span.end;
      return result;
    }
    if (accept(SourceTokenKind::KwEnd))
      result->span.end = before().span.end;
    else {
      error(SourceSyntaxDiagnosticKind::MissingEnd, here().span,
            "if is missing end");
      result->span.end = here().span.end;
    }
    return result;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  returnStatement(const SourceToken &start) {
    auto result = node(SourceSyntaxKind::Return, start.span);
    if (!lineBoundary()) {
      result->children.push_back(expressionValue());
      result->span.end = result->children.front()->span.end;
    }
    return result;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  discardStatement(const SourceToken &start) {
    auto result = node(SourceSyntaxKind::Discard, start.span);
    if (lineBoundary()) {
      result->blockForm = true;
      separators();
      result->children.push_back(
          sequence({SourceTokenKind::KwEnd}, here().span.begin));
      if (accept(SourceTokenKind::KwEnd))
        result->span.end = before().span.end;
      else {
        error(SourceSyntaxDiagnosticKind::MissingEnd, here().span,
              "discard block is missing end");
        result->span.end = here().span.end;
      }
    } else {
      result->children.push_back(expressionValue());
      result->span.end = result->children.front()->span.end;
    }
    return result;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  resultHandlingStatement(const SourceToken &start) {
    auto result = node(SourceSyntaxKind::ResultHandler, start.span);
    auto invocation = expressionValue();
    // Gate D: the invocation may also be ONE persistent
    // exact-classification binding read (`handle x`): its persistent
    // {Rational, Irrational} classification is a statically declared
    // protocol the semantic layer validates like any other. Any other
    // non-call operand keeps the frozen semantic rejection (no
    // statically declared alternatives).
    if (invocation->kind != SourceSyntaxKind::Call &&
        invocation->kind != SourceSyntaxKind::Identifier)
      error(SourceSyntaxDiagnosticKind::UnexpectedToken, invocation->span,
            "handle requires one callable invocation");
    result->children.push_back(std::move(invocation));
    if (!lineBoundary())
      error(SourceSyntaxDiagnosticKind::UnexpectedToken, here().span,
            "expected a line boundary before handle cases");
    separators();

    while (accept(SourceTokenKind::KwCase)) {
      const auto caseStart = before();
      auto branch = node(SourceSyntaxKind::ResultCase, caseStart.span);
      if (auto selector = resultAlternative(0)) {
        branch->resultAlternatives.push_back(std::move(*selector));
        branch->span.end = branch->resultAlternatives.front().span.end;
      }
      if (is(SourceTokenKind::Identifier)) {
        const auto binder = take();
        branch->text = binder.text;
        branch->nameSpan = binder.span;
        branch->span.end = binder.span.end;
      }
      if (!lineBoundary())
        error(SourceSyntaxDiagnosticKind::UnexpectedToken, here().span,
              "expected a line boundary before handle case body");
      separators();
      branch->children.push_back(sequence(
          {SourceTokenKind::KwCase, SourceTokenKind::KwEnd}, here().span.begin));
      if (!branch->children.empty())
        branch->span.end = branch->children.front()->span.end;
      result->children.push_back(std::move(branch));
    }
    if (result->children.size() == 1)
      error(SourceSyntaxDiagnosticKind::UnexpectedToken, here().span,
            "handle statement requires at least one case");
    if (accept(SourceTokenKind::KwEnd))
      result->span.end = before().span.end;
    else {
      error(SourceSyntaxDiagnosticKind::MissingEnd, here().span,
            "handle statement is missing end");
      result->span.end = here().span.end;
    }
    return result;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  forStatement(const SourceToken &start) {
    auto result = node(SourceSyntaxKind::For, start.span);
    if (is(SourceTokenKind::Identifier)) {
      const auto name = take();
      result->text = name.text;
      result->nameSpan = name.span;
    } else if (is(SourceTokenKind::QuantitySymbolCandidate)) {
      auto name = quantityOccurrence();
      result->text = name->text;
      result->nameSpan = name->span;
      if (name->kind == SourceSyntaxKind::MathematicalVariable)
        result->quantityOccurrence = name->quantityOccurrence;
      else
        error(SourceSyntaxDiagnosticKind::ExpectedIdentifier, name->span,
              "loop binder requires a declaration-capable quantity variable");
    } else {
      error(SourceSyntaxDiagnosticKind::ExpectedIdentifier, here().span,
            "expected loop variable");
    }
    require(SourceTokenKind::KwIn, SourceSyntaxDiagnosticKind::UnexpectedToken,
            "expected in after loop variable");
    result->children.push_back(expressionValue());
    separators();
    result->children.push_back(
        sequence({SourceTokenKind::KwEnd}, here().span.begin));
    if (accept(SourceTokenKind::KwEnd))
      result->span.end = before().span.end;
    else {
      error(SourceSyntaxDiagnosticKind::MissingEnd, here().span,
            "for is missing end");
      result->span.end = here().span.end;
    }
    return result;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  whileStatement(const SourceToken &start) {
    auto result = node(SourceSyntaxKind::While, start.span);
    if (typedDeclarationAhead()) {
      // Typed header initializer: `while Type name = init; condition`.
      // Recognized with the same statement-level typed-declaration rule as
      // statement(); the resulting VariableDeclaration is visited in the
      // dedicated WhileHeader scope exactly like the Assignment form, so
      // the declared binding resolves in the condition and the body and
      // dies with the loop scope. The semicolon is mandatory: a typed
      // declaration is never a condition.
      auto initializer = variableDeclaration();
      require(SourceTokenKind::Semicolon,
              SourceSyntaxDiagnosticKind::UnexpectedToken,
              "expected ';' after the typed while initializer");
      result->whileInitializer = std::move(initializer);
      result->children.push_back(expressionValue());
    } else {
      auto header = expressionValue();
      if ((header->kind == SourceSyntaxKind::Identifier ||
           header->kind == SourceSyntaxKind::MathematicalVariable) &&
          accept(SourceTokenKind::Equal)) {
        auto initializer = node(SourceSyntaxKind::Assignment, header->span,
                                header->text);
        initializer->nameSpan = header->span;
        initializer->quantityOccurrence = header->quantityOccurrence;
        initializer->children.push_back(expressionValue());
        initializer->span =
            joined(header->span.begin, initializer->children.front()->span.end);
        if (accept(SourceTokenKind::Semicolon)) {
          result->whileInitializer = std::move(initializer);
          result->children.push_back(expressionValue());
        } else {
          result->children.push_back(std::move(initializer));
        }
      } else {
        result->children.push_back(std::move(header));
      }
    }

    separators();
    result->children.push_back(
        sequence({SourceTokenKind::KwEnd}, here().span.begin));
    if (accept(SourceTokenKind::KwEnd))
      result->span.end = before().span.end;
    else {
      error(SourceSyntaxDiagnosticKind::MissingEnd, here().span,
            "while is missing end");
      result->span.end = here().span.end;
    }
    return result;
  }

  [[nodiscard]] static int binaryPrecedence(SourceTokenKind kind) {
    switch (kind) {
    case SourceTokenKind::EqualEqual:
    case SourceTokenKind::BangEqual: return 1;
    case SourceTokenKind::Less:
    case SourceTokenKind::LessEqual:
    case SourceTokenKind::Greater:
    case SourceTokenKind::GreaterEqual: return 2;
    case SourceTokenKind::Plus:
    case SourceTokenKind::Minus: return 3;
    case SourceTokenKind::Star:
    case SourceTokenKind::Slash:
    case SourceTokenKind::LeftDivide: return 4;
    default: return 0;
    }
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  postfix(std::unique_ptr<SourceSyntaxNode> base) {
    while (accept(SourceTokenKind::Dot)) {
      if (!is(SourceTokenKind::Identifier)) {
        error(SourceSyntaxDiagnosticKind::ExpectedIdentifier, here().span,
              "expected a field name after '.'");
        if (!lineBoundary() && !is(SourceTokenKind::EndOfFile))
          take();
        continue;
      }
      const auto field = take();
      const bool observationName =
          field.text == "type" || field.text == "istype";
      if (observationName && accept(SourceTokenKind::LeftParen)) {
        const bool stableBinding =
            base->kind == SourceSyntaxKind::Identifier ||
            base->kind == SourceSyntaxKind::MathematicalVariable;
        if (!stableBinding)
          error(SourceSyntaxDiagnosticKind::InvalidTypeObservationReceiver,
                base->span,
                "type()/istype() require a stable lexical binding receiver");

        auto observation = node(
            field.text == "type" ? SourceSyntaxKind::TypeObservation
                                 : SourceSyntaxKind::TypePredicate,
            joined(base->span.begin, field.span.end), field.text);
        observation->nameSpan = field.span;
        observation->children.push_back(std::move(base));

        if (field.text == "type") {
          if (!is(SourceTokenKind::RightParen)) {
            error(SourceSyntaxDiagnosticKind::InvalidTypeObservationArity,
                  here().span, "type() accepts no arguments");
            while (!is(SourceTokenKind::RightParen) &&
                   !is(SourceTokenKind::EndOfFile) && !lineBoundary())
              take();
          }
        } else {
          SourceTypePatternSyntax pattern;
          pattern.span = here().span;
          if (!is(SourceTokenKind::Identifier)) {
            error(SourceSyntaxDiagnosticKind::InvalidTypeObservationPattern,
                  here().span,
                  "istype() requires one static type-observation pattern");
            while (!is(SourceTokenKind::RightParen) &&
                   !is(SourceTokenKind::EndOfFile) && !lineBoundary())
              take();
          } else {
            const auto head = take();
            pattern.span = head.span;
            if (head.text != "Unclarified") {
              pattern.kind = SourceTypePatternKind::Concrete;
              pattern.concrete =
                  SourceTypeReferenceSyntax{head.text, head.span};
            } else if (!accept(SourceTokenKind::Less)) {
              pattern.kind = SourceTypePatternKind::UnclarifiedFamily;
            } else if (accept(SourceTokenKind::Greater)) {
              pattern.kind = SourceTypePatternKind::UnclarifiedFamily;
              pattern.span.end = before().span.end;
            } else {
              pattern.kind = SourceTypePatternKind::UnclarifiedExactDomain;
              while (true) {
                if (!is(SourceTokenKind::Identifier)) {
                  error(SourceSyntaxDiagnosticKind::InvalidTypeObservationPattern,
                        here().span,
                        "expected a type name in Unclarified<...>");
                  break;
                }
                const auto member = take();
                pattern.domainMembers.push_back(
                    SourceTypeReferenceSyntax{member.text, member.span});
                pattern.span.end = member.span.end;
                if (!accept(SourceTokenKind::Comma))
                  break;
              }
              if (accept(SourceTokenKind::Greater))
                pattern.span.end = before().span.end;
              else
                error(SourceSyntaxDiagnosticKind::InvalidTypeObservationPattern,
                      here().span,
                      "Unclarified<...> is missing its closing '>'");
            }
            observation->typePattern = std::move(pattern);
            if (accept(SourceTokenKind::Comma)) {
              error(SourceSyntaxDiagnosticKind::InvalidTypeObservationArity,
                    before().span,
                    "istype() accepts exactly one static pattern");
              while (!is(SourceTokenKind::RightParen) &&
                     !is(SourceTokenKind::EndOfFile) && !lineBoundary())
                take();
            }
          }
        }

        if (accept(SourceTokenKind::RightParen))
          observation->span.end = before().span.end;
        else
          error(SourceSyntaxDiagnosticKind::InvalidTypeObservationArity,
                here().span, "expected ')' after type observation");
        base = stableBinding
                   ? std::move(observation)
                   : node(SourceSyntaxKind::Error, observation->span);
        continue;
      }
      auto access = node(SourceSyntaxKind::FieldAccess,
                         joined(base->span.begin, field.span.end), field.text);
      access->nameSpan = field.span;
      access->children.push_back(std::move(base));
      base = std::move(access);
    }
    return base;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  unary() {
    if (accept(SourceTokenKind::Minus)) {
      const auto operation = before();
      softNewlines();
      auto operand = unary();
      auto result = node(SourceSyntaxKind::Unary,
                         joined(operation.span.begin, operand->span.end),
                         operation.text);
      result->children.push_back(std::move(operand));
      return result;
    }
    return postfix(primary());
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  expressionValue(int minimumPrecedence = 1) {
    softNewlines();
    auto left = unary();
    softNewlines();
    while (binaryPrecedence(here().kind) >= minimumPrecedence) {
      const auto operation = take();
      auto right = expressionValue(binaryPrecedence(operation.kind) + 1);
      auto combined =
          node(SourceSyntaxKind::Binary,
               joined(left->span.begin, right->span.end), operation.text);
      combined->children.push_back(std::move(left));
      combined->children.push_back(std::move(right));
      left = std::move(combined);
      softNewlines();
    }
    return left;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  namedConstruction(const SourceToken &head) {
    auto result =
        node(SourceSyntaxKind::NominalConstruction, head.span, head.text);
    result->nameSpan = head.span;
    ++ordinaryParenthesisDepth_;
    softNewlines();
    while (!is(SourceTokenKind::RightParen)) {
      if (!is(SourceTokenKind::Identifier)) {
        error(SourceSyntaxDiagnosticKind::ExpectedFieldInitializer,
              here().span,
              "expected 'name = expression' construction initializer");
        while (!is(SourceTokenKind::Comma) &&
               !is(SourceTokenKind::RightParen) &&
               !is(SourceTokenKind::EndOfFile) && !lineBoundary())
          take();
        softNewlines();
        if (accept(SourceTokenKind::Comma)) {
          softNewlines();
          continue;
        }
        if (is(SourceTokenKind::RightParen) || lineBoundary())
          break;
        continue;
      }
      const auto field = take();
      if (!accept(SourceTokenKind::Equal)) {
        error(SourceSyntaxDiagnosticKind::ExpectedFieldInitializer, field.span,
              "expected '=' after field name in construction initializer");
        while (!is(SourceTokenKind::Comma) &&
               !is(SourceTokenKind::RightParen) &&
               !is(SourceTokenKind::EndOfFile) && !lineBoundary())
          take();
        softNewlines();
        if (accept(SourceTokenKind::Comma)) {
          softNewlines();
          continue;
        }
        if (is(SourceTokenKind::RightParen) || lineBoundary())
          break;
        continue;
      }
      result->initializers.push_back(
          SourceFieldInitializerSyntax{field.text, field.span});
      result->children.push_back(expressionValue());
      softNewlines();
      if (!accept(SourceTokenKind::Comma))
        break;
      softNewlines();
      if (is(SourceTokenKind::RightParen))
        break;
    }
    softNewlines();
    if (require(SourceTokenKind::RightParen,
                SourceSyntaxDiagnosticKind::UnexpectedToken,
                "expected ')' after construction initializers"))
      result->span.end = before().span.end;
    --ordinaryParenthesisDepth_;
    return result;
  }

  [[nodiscard]] bool consumingArgumentAhead() const {
    if (!is(SourceTokenKind::Identifier) || here().text != "consuming" ||
        cursor_ + 1 >= tokens_.size())
      return false;
    return tokens_[cursor_ + 1].kind == SourceTokenKind::Identifier ||
           tokens_[cursor_ + 1].kind ==
               SourceTokenKind::QuantitySymbolCandidate;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  call(const SourceToken &callee) {
    auto result = node(SourceSyntaxKind::Call, callee.span, callee.text);
    result->nameSpan = callee.span;
    ++ordinaryParenthesisDepth_;
    softNewlines();
    if (!is(SourceTokenKind::RightParen)) {
      while (true) {
        if (consumingArgumentAhead()) {
          const auto marker = take();
          if (is(SourceTokenKind::Identifier)) {
            const auto source = take();
            result->children.push_back(
                node(SourceSyntaxKind::Identifier, source.span, source.text));
          } else {
            result->children.push_back(quantityOccurrence());
          }
          result->argumentIntents.push_back(SourceCallArgumentIntentSyntax{
              SourceCallBoundaryIntentKind::ConsumeAcknowledged,
              marker.span});
        } else {
          result->children.push_back(expressionValue());
          result->argumentIntents.push_back(SourceCallArgumentIntentSyntax{});
        }
        softNewlines();
        if (!accept(SourceTokenKind::Comma))
          break;
        softNewlines();
        if (is(SourceTokenKind::RightParen))
          break;
      }
    }
    softNewlines();
    if (require(SourceTokenKind::RightParen,
                SourceSyntaxDiagnosticKind::UnexpectedToken,
                "expected ')' after call arguments"))
      result->span.end = before().span.end;
    --ordinaryParenthesisDepth_;
    return result;
  }

  // N2 Gate C: `$"..."` interpolated String. The Start token was
  // consumed by the caller; the token shape is Start Middle(seg)
  // hole-tokens Middle(seg) hole-tokens ... End(seg), where each
  // Middle carries the decoded literal segment BEFORE its hole and End
  // carries the final segment. Holes parse as ORDINARY expressions
  // (expressionValue) — no mini-language, no textual re-scanning.
  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  interpolatedString(const SourceToken &start) {
    auto result = node(SourceSyntaxKind::InterpolatedString, start.span);
    while (true) {
      if (is(SourceTokenKind::EndOfFile)) {
        error(SourceSyntaxDiagnosticKind::UnterminatedInterpolatedString,
              start.span,
              "interpolated string is missing its closing quote");
        return result;
      }
      if (accept(SourceTokenKind::InterpolatedStringEnd)) {
        result->stringSegments.push_back(before().text);
        result->span.end = before().span.end;
        return result;
      }
      if (!require(SourceTokenKind::InterpolatedStringMiddle,
                   SourceSyntaxDiagnosticKind::UnexpectedToken,
                   "expected an interpolated-string literal segment"))
        return result;
      result->stringSegments.push_back(before().text);
      if (is(SourceTokenKind::InterpolatedStringMiddle) ||
          is(SourceTokenKind::InterpolatedStringEnd)) {
        error(SourceSyntaxDiagnosticKind::EmptyInterpolationHole,
              here().span, "interpolation hole must contain an expression");
        continue;
      }
      result->children.push_back(expressionValue());
    }
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode> primary() {
    if (accept(SourceTokenKind::KwTry)) {
      const auto start = before();
      auto operand = postfix(primary());
      auto result = node(SourceSyntaxKind::Try,
                         joined(start.span.begin, operand->span.end));
      if (operand->kind != SourceSyntaxKind::Call)
        error(SourceSyntaxDiagnosticKind::UnexpectedToken, operand->span,
              "try requires one callable invocation");
      result->children.push_back(std::move(operand));
      return result;
    }
    if (accept(SourceTokenKind::StringLiteral))
      return node(SourceSyntaxKind::StringLiteral, before().span,
                  before().text);
    if (accept(SourceTokenKind::InterpolatedStringStart))
      return interpolatedString(before());
    if (accept(SourceTokenKind::Integer))
      return node(SourceSyntaxKind::IntegerLiteral, before().span,
                  before().text);
    if (accept(SourceTokenKind::Float))
      return node(SourceSyntaxKind::FloatLiteral, before().span,
                  before().text);
    if (acceptAny({SourceTokenKind::KwTrue, SourceTokenKind::KwFalse}))
      return node(SourceSyntaxKind::BoolLiteral, before().span, before().text);

    if (accept(SourceTokenKind::Identifier)) {
      const auto name = before();
      // Approximation Gate: approx.float32(x) / approx.float64(x) — a
      // compiler-owned qualified intrinsic spelling recognized
      // STRUCTURALLY at parse time. Exactly these two spellings: no
      // namespaces, no member dispatch, no general dotted syntax. The
      // resulting Call node's callee text is the dotted spelling, which
      // no user-declared function can carry (identifiers cannot contain
      // '.'), so the intrinsic can never shadow or be shadowed.
      if (name.text == "approx" && is(SourceTokenKind::Dot) &&
          cursor_ + 2 < tokens_.size() &&
          tokens_[cursor_ + 1].kind == SourceTokenKind::Identifier &&
          (tokens_[cursor_ + 1].text == "float32" ||
           tokens_[cursor_ + 1].text == "float64") &&
          tokens_[cursor_ + 2].kind == SourceTokenKind::LeftParen) {
        take(); // .
        const auto qualifier = take(); // float32 / float64
        take();                        // (
        SourceToken qualified = name;
        qualified.text += "." + qualifier.text;
        qualified.span = joined(name.span.begin, qualifier.span.end);
        return call(qualified);
      }
      if (!accept(SourceTokenKind::LeftParen))
        return node(SourceSyntaxKind::Identifier, name.span, name.text);
      if (namedConstructionAhead())
        return namedConstruction(name);
      return call(name);
    }

    if (is(SourceTokenKind::QuantitySymbolCandidate))
      return quantityOccurrence();

    if (accept(SourceTokenKind::LeftParen)) {
      const auto opening = before();
      ++ordinaryParenthesisDepth_;
      softNewlines();
      if (accept(SourceTokenKind::RightParen)) {
        --ordinaryParenthesisDepth_;
        return node(SourceSyntaxKind::UnitLiteral,
                    joined(opening.span.begin, before().span.end), "()");
      }
      auto result = expressionValue();
      softNewlines();
      if (require(SourceTokenKind::RightParen,
                  SourceSyntaxDiagnosticKind::UnexpectedToken,
                  "expected ')' after expression"))
        result->span = joined(opening.span.begin, before().span.end);
      --ordinaryParenthesisDepth_;
      return result;
    }

    const auto unexpected = here();
    error(SourceSyntaxDiagnosticKind::ExpectedExpression, unexpected.span,
          "expected source expression");
    if (!lineBoundary())
      take();
    return node(SourceSyntaxKind::Error, unexpected.span);
  }

  std::vector<SourceToken> tokens_;
  std::size_t cursor_ = 0;
  std::size_t ordinaryParenthesisDepth_ = 0;
  std::uint32_t blockDepth_ = 0;
  std::vector<std::unique_ptr<SourceSyntaxNode>> roots_;
  std::vector<SourceSyntaxDiagnostic> diagnostics_;
};

} // namespace

SourceLexResult lexDualJSource(std::string_view source) {
  return Scanner{source}.scan();
}

SourceParseResult parseDualJSource(std::string_view source) {
  return SyntaxParser{lexDualJSource(source)}.parse();
}

std::optional<semantics::BuiltinTypeKind>
resolveBuiltinTypeSpelling(std::string_view spelling) {
  using semantics::BuiltinTypeKind;
  if (spelling == "Int64")
    return BuiltinTypeKind::Int64;
  if (spelling == "Float64")
    return BuiltinTypeKind::Float64;
  // Approximation Gate (0.0.2): IEEE-754 binary32 type spelling. Values
  // arise only through approx.float32(exact); no literal syntax exists.
  if (spelling == "Float32")
    return BuiltinTypeKind::Float32;
  if (spelling == "Bool")
    return BuiltinTypeKind::Bool;
  if (spelling == "VectorFloat64")
    return BuiltinTypeKind::VectorFloat64;
  if (spelling == "String")
    return BuiltinTypeKind::String;
  if (spelling == "Rational")
    return BuiltinTypeKind::Rational;
  if (spelling == "Irrational")
    return BuiltinTypeKind::Irrational;
  return std::nullopt;
}

} // namespace dualj::source
