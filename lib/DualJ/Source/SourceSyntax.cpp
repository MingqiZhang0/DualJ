#include "DualJ/Source/SourceSyntax.h"

#include <cctype>
#include <initializer_list>
#include <utility>

namespace dualj::source {
namespace {

[[nodiscard]] SourceSpan spanFrom(SourcePosition begin, SourcePosition end) {
  return SourceSpan{begin, end};
}

[[nodiscard]] constexpr bool isAsciiLetter(char value) {
  return (value >= 'A' && value <= 'Z') ||
         (value >= 'a' && value <= 'z');
}

class Lexer {
public:
  explicit Lexer(std::string_view source) : source_(source) {}

  [[nodiscard]] SourceLexResult run() {
    while (!atEnd())
      lexOne();
    tokens_.push_back(SourceToken{
        SourceTokenKind::EndOfFile, {}, spanFrom(position_, position_)});
    return SourceLexResult{std::move(tokens_), std::move(diagnostics_)};
  }

private:
  [[nodiscard]] bool atEnd() const {
    return position_.offset >= source_.size();
  }

  [[nodiscard]] char peek(std::size_t lookahead = 0) const {
    const auto offset = position_.offset + lookahead;
    return offset < source_.size() ? source_[offset] : '\0';
  }

  char advance() {
    const char value = source_[position_.offset++];
    if (value == '\n') {
      ++position_.line;
      position_.column = 1;
    } else {
      ++position_.column;
    }
    return value;
  }

  void add(SourceTokenKind kind, SourcePosition begin) {
    tokens_.push_back(SourceToken{
        kind,
        std::string{
            source_.substr(begin.offset, position_.offset - begin.offset)},
        spanFrom(begin, position_),
    });
  }

  void lexBackslashRun(SourcePosition begin) {
    std::size_t runLength = 0;
    while (peek() == '\\') {
      advance();
      ++runLength;
    }
    if (runLength == 1) {
      add(SourceTokenKind::LeftDivide, begin);
      return;
    }
    if (runLength == 2) {
      while (isAsciiLetter(peek())) advance();
      add(SourceTokenKind::QuantitySymbolCandidate, begin);
      if (position_.offset == begin.offset + 2)
        diagnostics_.push_back(SourceSyntaxDiagnostic{
            SourceSyntaxDiagnosticKind::MissingQuantityCommand,
            spanFrom(begin, position_),
            "double backslash must be followed by an ASCII quantity command",
        });
      return;
    }
    while (isAsciiLetter(peek())) advance();
    add(SourceTokenKind::MalformedBackslashRun, begin);
    diagnostics_.push_back(SourceSyntaxDiagnostic{
        SourceSyntaxDiagnosticKind::MalformedBackslashRun,
        spanFrom(begin, position_),
        "only one operator backslash or exactly two quantity backslashes are valid",
    });
  }

  void lexOne() {
    const auto begin = position_;
    const char current = peek();
    if (current == ' ' || current == '\t' || current == '\r') {
      advance();
      return;
    }
    if (current == '#') {
      while (!atEnd() && peek() != '\n')
        advance();
      return;
    }
    if (current == '\n') {
      advance();
      add(SourceTokenKind::Newline, begin);
      return;
    }
    if (current == '\\') {
      lexBackslashRun(begin);
      return;
    }
    if (current == '_' &&
        !(std::isalnum(static_cast<unsigned char>(peek(1))) ||
          peek(1) == '_')) {
      advance();
      add(SourceTokenKind::Underscore, begin);
      return;
    }
    if (std::isalpha(static_cast<unsigned char>(current)) || current == '_') {
      advance();
      while (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_')
        advance();
      const auto text =
          source_.substr(begin.offset, position_.offset - begin.offset);
      SourceTokenKind kind = SourceTokenKind::Identifier;
      if (text == "function") kind = SourceTokenKind::KwFunction;
      else if (text == "end") kind = SourceTokenKind::KwEnd;
      else if (text == "if") kind = SourceTokenKind::KwIf;
      else if (text == "else") kind = SourceTokenKind::KwElse;
      else if (text == "return") kind = SourceTokenKind::KwReturn;
      else if (text == "discard") kind = SourceTokenKind::KwDiscard;
      else if (text == "for") kind = SourceTokenKind::KwFor;
      else if (text == "in") kind = SourceTokenKind::KwIn;
      else if (text == "while") kind = SourceTokenKind::KwWhile;
      else if (text == "break") kind = SourceTokenKind::KwBreak;
      else if (text == "continue") kind = SourceTokenKind::KwContinue;
      else if (text == "true") kind = SourceTokenKind::KwTrue;
      else if (text == "false") kind = SourceTokenKind::KwFalse;
      else if (text == "struct") kind = SourceTokenKind::KwStruct;
      add(kind, begin);
      return;
    }
    if (std::isdigit(static_cast<unsigned char>(current))) {
      advance();
      while (std::isdigit(static_cast<unsigned char>(peek())))
        advance();
      auto kind = SourceTokenKind::Integer;
      if (peek() == '.' && std::isdigit(static_cast<unsigned char>(peek(1)))) {
        kind = SourceTokenKind::Float;
        advance();
        while (std::isdigit(static_cast<unsigned char>(peek())))
          advance();
      }
      add(kind, begin);
      return;
    }

    advance();
    switch (current) {
    case '(': add(SourceTokenKind::LeftParen, begin); return;
    case ')': add(SourceTokenKind::RightParen, begin); return;
    case '{': add(SourceTokenKind::LeftBrace, begin); return;
    case '}': add(SourceTokenKind::RightBrace, begin); return;
    case '[': add(SourceTokenKind::LeftBracket, begin); return;
    case ']': add(SourceTokenKind::RightBracket, begin); return;
    case ',': add(SourceTokenKind::Comma, begin); return;
    case ':': add(SourceTokenKind::Colon, begin); return;
    case ';': add(SourceTokenKind::Semicolon, begin); return;
    case '+': add(SourceTokenKind::Plus, begin); return;
    case '*': add(SourceTokenKind::Star, begin); return;
    case '/': add(SourceTokenKind::Slash, begin); return;
    case '-':
      if (peek() == '>') {
        advance();
        add(SourceTokenKind::Arrow, begin);
      } else add(SourceTokenKind::Minus, begin);
      return;
    case '=':
      if (peek() == '=') {
        advance();
        add(SourceTokenKind::EqualEqual, begin);
      } else add(SourceTokenKind::Equal, begin);
      return;
    case '<':
      if (peek() == '=') {
        advance();
        add(SourceTokenKind::LessEqual, begin);
      } else add(SourceTokenKind::Less, begin);
      return;
    case '!':
      if (peek() == '=') {
        advance();
        add(SourceTokenKind::BangEqual, begin);
        return;
      }
      break;
    default: break;
    }

    add(SourceTokenKind::Unknown, begin);
    diagnostics_.push_back(SourceSyntaxDiagnostic{
        SourceSyntaxDiagnosticKind::UnknownCharacter,
        spanFrom(begin, position_),
        "unknown character in DualJ source",
    });
  }

  std::string_view source_;
  SourcePosition position_{};
  std::vector<SourceToken> tokens_;
  std::vector<SourceSyntaxDiagnostic> diagnostics_;
};

[[nodiscard]] std::unique_ptr<SourceSyntaxNode>
makeNode(SourceSyntaxKind kind, SourceSpan span, std::string text = {}) {
  auto node = std::make_unique<SourceSyntaxNode>();
  node->kind = kind;
  node->span = span;
  node->text = std::move(text);
  return node;
}

class Parser {
public:
  explicit Parser(SourceLexResult lexed)
      : tokens_(std::move(lexed.tokens)),
        diagnostics_(std::move(lexed.diagnostics)) {}

  [[nodiscard]] SourceParseResult run() {
    skipSeparators();
    while (!check(SourceTokenKind::EndOfFile)) {
      if (check(SourceTokenKind::KwElse)) {
        diagnose(SourceSyntaxDiagnosticKind::UnmatchedElse, current().span,
                 "else has no matching if");
        advance();
      } else if (check(SourceTokenKind::KwEnd)) {
        diagnose(SourceSyntaxDiagnosticKind::UnexpectedToken, current().span,
                 "end has no matching construct");
        advance();
      } else {
        roots_.push_back(parseStatement());
      }
      skipSeparators();
    }
    return SourceParseResult{std::move(roots_), std::move(diagnostics_)};
  }

private:
  [[nodiscard]] const SourceToken& current() const { return tokens_[index_]; }
  [[nodiscard]] const SourceToken& previous() const {
    return tokens_[index_ - 1];
  }
  [[nodiscard]] bool check(SourceTokenKind kind) const {
    return current().kind == kind;
  }
  [[nodiscard]] bool atLineEnd() const {
    return check(SourceTokenKind::Newline) ||
           check(SourceTokenKind::Semicolon) ||
           check(SourceTokenKind::EndOfFile) || check(SourceTokenKind::KwEnd) ||
           check(SourceTokenKind::KwElse);
  }
  const SourceToken& advance() {
    if (!check(SourceTokenKind::EndOfFile)) ++index_;
    return previous();
  }
  bool match(SourceTokenKind kind) {
    if (!check(kind)) return false;
    advance();
    return true;
  }
  bool matchAny(std::initializer_list<SourceTokenKind> kinds) {
    for (const auto kind : kinds)
      if (match(kind)) return true;
    return false;
  }
  void skipSeparators() {
    while (matchAny({SourceTokenKind::Newline, SourceTokenKind::Semicolon})) {
    }
  }
  void diagnose(SourceSyntaxDiagnosticKind kind,
                SourceSpan span,
                std::string message) {
    diagnostics_.push_back(
        SourceSyntaxDiagnostic{kind, span, std::move(message)});
  }
  bool consume(SourceTokenKind kind,
               SourceSyntaxDiagnosticKind diagnostic,
               std::string message) {
    if (match(kind)) return true;
    diagnose(diagnostic, current().span, std::move(message));
    return false;
  }

  [[nodiscard]] static bool adjacent(SourceSpan left, SourceSpan right) {
    return left.end.offset == right.begin.offset;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  parseQuantityOccurrence() {
    const auto candidate = advance();
    const auto command = std::string_view{candidate.text}.substr(2);
    const auto* catalogEntry = findQuantitySymbol(command);
    auto occurrenceSpan = candidate.span;
    std::string raw = candidate.text;
    std::optional<DecimalQuantityLabel> label;
    MathematicalSymbolUseKind useKind = MathematicalSymbolUseKind::Variable;
    bool suffixValid = true;

    if (check(SourceTokenKind::Underscore)) {
      const auto underscore = advance();
      if (!adjacent(candidate.span, underscore.span)) {
        diagnose(SourceSyntaxDiagnosticKind::IllegalWhitespaceInQuantityOccurrence,
                 SourceSpan{candidate.span.begin, underscore.span.end},
                 "whitespace is not allowed inside a quantity occurrence");
        suffixValid = false;
      }
      raw += underscore.text;
      occurrenceSpan.end = underscore.span.end;

      SourceTokenKind closer = SourceTokenKind::Unknown;
      SourceSyntaxDiagnosticKind malformed =
          SourceSyntaxDiagnosticKind::MalformedQuantityIdentitySuffix;
      if (check(SourceTokenKind::LeftBrace)) {
        closer = SourceTokenKind::RightBrace;
        useKind = MathematicalSymbolUseKind::Variable;
      } else if (check(SourceTokenKind::LeftBracket)) {
        closer = SourceTokenKind::RightBracket;
        useKind = MathematicalSymbolUseKind::Element;
        malformed = SourceSyntaxDiagnosticKind::MalformedQuantityElementSuffix;
      } else if (check(SourceTokenKind::LeftParen)) {
        closer = SourceTokenKind::RightParen;
        useKind = MathematicalSymbolUseKind::Iteration;
        malformed =
            SourceSyntaxDiagnosticKind::MalformedQuantityIterationSuffix;
      } else {
        diagnose(malformed, underscore.span,
                 "quantity suffix requires a tight '{', '[', or '('");
        return makeNode(SourceSyntaxKind::Error, occurrenceSpan);
      }

      const auto opener = advance();
      if (!adjacent(underscore.span, opener.span)) {
        diagnose(SourceSyntaxDiagnosticKind::IllegalWhitespaceInQuantityOccurrence,
                 SourceSpan{underscore.span.begin, opener.span.end},
                 "whitespace is not allowed inside a quantity suffix");
        suffixValid = false;
      }
      raw += opener.text;
      occurrenceSpan.end = opener.span.end;

      if (check(SourceTokenKind::Integer)) {
        const auto digits = advance();
        if (!adjacent(opener.span, digits.span)) {
          diagnose(SourceSyntaxDiagnosticKind::IllegalWhitespaceInQuantityOccurrence,
                   SourceSpan{opener.span.begin, digits.span.end},
                   "whitespace is not allowed before a quantity label");
          suffixValid = false;
        }
        if (digits.text.size() > 1 && digits.text.front() == '0') {
          diagnose(SourceSyntaxDiagnosticKind::LeadingZeroDecimalLabel,
                   digits.span,
                   "quantity decimal labels cannot contain leading zeroes");
          suffixValid = false;
        }
        label = DecimalQuantityLabel{digits.text};
        raw += digits.text;
        occurrenceSpan.end = digits.span.end;
      } else if (check(SourceTokenKind::Identifier)) {
        const auto symbolic = advance();
        diagnose(SourceSyntaxDiagnosticKind::UnsupportedSymbolicQuantityLabel,
                 symbolic.span,
                 "symbolic quantity labels are unsupported in v0");
        raw += symbolic.text;
        occurrenceSpan.end = symbolic.span.end;
        suffixValid = false;
      } else {
        diagnose(malformed, current().span,
                 "quantity suffix requires one canonical decimal label");
        suffixValid = false;
      }

      if (check(closer)) {
        const auto close = advance();
        if (!adjacent(occurrenceSpan, close.span)) {
          diagnose(SourceSyntaxDiagnosticKind::IllegalWhitespaceInQuantityOccurrence,
                   SourceSpan{occurrenceSpan.end, close.span.end},
                   "whitespace is not allowed before a quantity suffix closer");
          suffixValid = false;
        }
        raw += close.text;
        occurrenceSpan.end = close.span.end;
      } else {
        diagnose(malformed, occurrenceSpan,
                 "quantity suffix is missing its matching closer");
        suffixValid = false;
      }
    }

    if (command.empty())
      return makeNode(SourceSyntaxKind::Error, occurrenceSpan);
    if (catalogEntry == nullptr) {
      diagnose(SourceSyntaxDiagnosticKind::InvalidQuantitySymbol,
               occurrenceSpan,
               "candidate is absent from the v0 QuantitySymbolCatalog");
      return makeNode(SourceSyntaxKind::Error, occurrenceSpan);
    }
    if (!suffixValid) return makeNode(SourceSyntaxKind::Error, occurrenceSpan);

    SourceSyntaxKind kind = SourceSyntaxKind::MathematicalVariable;
    if (useKind == MathematicalSymbolUseKind::Element)
      kind = SourceSyntaxKind::MathematicalElementReference;
    else if (useKind == MathematicalSymbolUseKind::Iteration)
      kind = SourceSyntaxKind::MathematicalIterationReference;
    auto node = makeNode(kind, occurrenceSpan, std::move(raw));
    node->nameSpan = occurrenceSpan;
    node->quantityOccurrence =
        SourceQuantityOccurrenceSyntax{catalogEntry->id, std::move(label),
                                       useKind};
    return node;
  }

  [[nodiscard]] std::optional<SourceTypeReferenceSyntax> parseTypeReference() {
    if (!check(SourceTokenKind::Identifier)) {
      diagnose(SourceSyntaxDiagnosticKind::ExpectedTypeReference,
               current().span, "expected a type-reference identifier");
      return std::nullopt;
    }
    const auto token = advance();
    return SourceTypeReferenceSyntax{token.text, token.span};
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode> parseStatement() {
    if (match(SourceTokenKind::KwFunction)) return parseFunction(previous());
    if (match(SourceTokenKind::KwStruct)) {
      auto declaration = parseStruct(previous());
      if (blockDepth_ != 0)
        diagnose(
            SourceSyntaxDiagnosticKind::NestedStructDeclarationUnsupported,
            declaration->span,
            "struct declarations are only supported at the root level");
      return declaration;
    }
    if (match(SourceTokenKind::KwIf)) return parseIf(previous());
    if (match(SourceTokenKind::KwReturn)) return parseReturn(previous());
    if (match(SourceTokenKind::KwDiscard)) return parseDiscard(previous());
    if (match(SourceTokenKind::KwFor)) return parseFor(previous());
    if (match(SourceTokenKind::KwWhile)) return parseWhile(previous());
    if (match(SourceTokenKind::KwBreak))
      return makeNode(SourceSyntaxKind::Break, previous().span);
    if (match(SourceTokenKind::KwContinue))
      return makeNode(SourceSyntaxKind::Continue, previous().span);

    auto expression = parseExpression();
    if ((expression->kind == SourceSyntaxKind::Identifier ||
         expression->kind == SourceSyntaxKind::MathematicalVariable) &&
        match(SourceTokenKind::Colon)) {
      const auto begin = expression->span.begin;
      auto declaration = makeNode(SourceSyntaxKind::VariableDeclaration,
                                  expression->span, expression->text);
      declaration->nameSpan = expression->span;
      declaration->quantityOccurrence = expression->quantityOccurrence;
      declaration->resultType = parseTypeReference();
      if (declaration->resultType.has_value())
        declaration->span.end = declaration->resultType->span.end;
      if (match(SourceTokenKind::Equal)) {
        declaration->children.push_back(parseExpression());
        declaration->span.end = declaration->children.back()->span.end;
      }
      declaration->span.begin = begin;
      return declaration;
    }
    if ((expression->kind == SourceSyntaxKind::Identifier ||
         expression->kind == SourceSyntaxKind::MathematicalVariable ||
         expression->kind == SourceSyntaxKind::MathematicalElementReference ||
         expression->kind ==
             SourceSyntaxKind::MathematicalIterationReference) &&
        match(SourceTokenKind::Equal)) {
      const auto begin = expression->span.begin;
      auto assignment = makeNode(SourceSyntaxKind::Assignment, expression->span,
                                 expression->text);
      assignment->nameSpan = expression->span;
      assignment->quantityOccurrence = expression->quantityOccurrence;
      assignment->children.push_back(parseExpression());
      assignment->span = spanFrom(begin, assignment->children.back()->span.end);
      return assignment;
    }
    return expression;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  parseSequenceUntil(std::initializer_list<SourceTokenKind> stops,
                     SourcePosition begin) {
    auto sequence =
        makeNode(SourceSyntaxKind::Sequence, spanFrom(begin, begin));
    ++blockDepth_;
    skipSeparators();
    while (!check(SourceTokenKind::EndOfFile)) {
      bool stop = false;
      for (const auto kind : stops)
        if (check(kind)) {
          stop = true;
          break;
        }
      if (stop) break;
      sequence->children.push_back(parseStatement());
      skipSeparators();
    }
    --blockDepth_;
    sequence->span.end = sequence->children.empty()
                             ? current().span.begin
                             : sequence->children.back()->span.end;
    return sequence;
  }

  // A root-level nominal struct declaration:
  //
  //   struct Name
  //     field: Type
  //     ...
  //   end
  //
  // The parser records spellings only. Nominal identity, field schema
  // resolution, recursion validation, and derived semantics are all
  // formed downstream by the program type context; nothing here decides
  // any semantic property.
  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  parseStruct(const SourceToken& start) {
    auto node = makeNode(SourceSyntaxKind::StructDeclaration, start.span);
    if (check(SourceTokenKind::Identifier)) {
      const auto name = advance();
      node->text = name.text;
      node->nameSpan = name.span;
    } else
      diagnose(SourceSyntaxDiagnosticKind::ExpectedIdentifier,
               current().span, "expected nominal struct name");
    if (!atLineEnd())
      diagnose(SourceSyntaxDiagnosticKind::UnexpectedToken, current().span,
               "expected a line boundary before struct body");
    skipSeparators();
    while (!check(SourceTokenKind::EndOfFile) &&
           !check(SourceTokenKind::KwEnd)) {
      if (check(SourceTokenKind::Identifier)) {
        const auto name = advance();
        SourceFieldDeclarationSyntax field;
        field.name = name.text;
        field.nameSpan = name.span;
        if (consume(SourceTokenKind::Colon,
                    SourceSyntaxDiagnosticKind::UnexpectedToken,
                    "expected ':' after field name"))
          field.type = parseTypeReference();
        if (!atLineEnd())
          diagnose(SourceSyntaxDiagnosticKind::UnexpectedToken,
                   current().span,
                   "expected a line boundary after field declaration");
        node->fields.push_back(std::move(field));
      } else {
        diagnose(SourceSyntaxDiagnosticKind::ExpectedIdentifier,
                 current().span, "expected a field name or end");
        // Recovery: always make progress; the enclosing line's remaining
        // tokens are skipped by the separator handling below.
        advance();
      }
      skipSeparators();
    }
    if (match(SourceTokenKind::KwEnd))
      node->span.end = previous().span.end;
    else {
      diagnose(SourceSyntaxDiagnosticKind::MissingEnd, current().span,
               "struct is missing end");
      node->span.end = current().span.end;
    }
    return node;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  parseFunction(const SourceToken& start) {
    auto node = makeNode(SourceSyntaxKind::Function, start.span);
    if (check(SourceTokenKind::Identifier)) {
      const auto name = advance();
      node->text = name.text;
      node->nameSpan = name.span;
    } else if (check(SourceTokenKind::QuantitySymbolCandidate)) {
      auto unsupported = parseQuantityOccurrence();
      node->text = unsupported->text;
      diagnose(SourceSyntaxDiagnosticKind::QuantityFunctionDeclarationUnsupported,
               unsupported->span,
               "quantity-symbol function declaration names are unsupported in v0");
    } else
      diagnose(SourceSyntaxDiagnosticKind::ExpectedIdentifier, current().span,
               "expected function name");
    consume(SourceTokenKind::LeftParen,
            SourceSyntaxDiagnosticKind::UnexpectedToken,
            "expected '(' after function name");
    if (!check(SourceTokenKind::RightParen)) {
      do {
        SourceParameterSyntax parameter;
        if (check(SourceTokenKind::Identifier)) {
          const auto name = advance();
          parameter.name = name.text;
          parameter.span = name.span;
        } else if (check(SourceTokenKind::QuantitySymbolCandidate)) {
          auto name = parseQuantityOccurrence();
          parameter.name = name->text;
          parameter.span = name->span;
          if (name->kind == SourceSyntaxKind::MathematicalVariable &&
              name->quantityOccurrence.has_value())
            parameter.quantityName = QuantityName{
                name->quantityOccurrence->symbol,
                name->quantityOccurrence->label};
          else
            diagnose(SourceSyntaxDiagnosticKind::ExpectedIdentifier,
                     name->span,
                     "parameter requires a declaration-capable quantity variable");
        } else {
          diagnose(SourceSyntaxDiagnosticKind::ExpectedIdentifier,
                   current().span, "expected parameter name");
          parameter.span = current().span;
        }
        if (match(SourceTokenKind::Colon))
          parameter.type = parseTypeReference();
        node->parameters.push_back(std::move(parameter));
      } while (match(SourceTokenKind::Comma));
    }
    consume(SourceTokenKind::RightParen,
            SourceSyntaxDiagnosticKind::UnexpectedToken,
            "expected ')' after parameters");
    if (match(SourceTokenKind::Arrow)) node->resultType = parseTypeReference();
    if (!atLineEnd())
      diagnose(SourceSyntaxDiagnosticKind::UnexpectedToken, current().span,
               "expected a line boundary before function body");
    skipSeparators();
    node->children.push_back(
        parseSequenceUntil({SourceTokenKind::KwEnd}, current().span.begin));
    if (match(SourceTokenKind::KwEnd)) node->span.end = previous().span.end;
    else {
      diagnose(SourceSyntaxDiagnosticKind::MissingEnd, current().span,
               "function is missing end");
      node->span.end = current().span.end;
    }
    return node;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  parseIf(const SourceToken& start) {
    auto node = makeNode(SourceSyntaxKind::If, start.span);
    node->children.push_back(parseExpression());
    skipSeparators();
    node->children.push_back(
        parseSequenceUntil({SourceTokenKind::KwElse, SourceTokenKind::KwEnd},
                           current().span.begin));
    if (match(SourceTokenKind::KwElse)) {
      skipSeparators();
      node->children.push_back(
          parseSequenceUntil({SourceTokenKind::KwEnd}, current().span.begin));
    }
    if (match(SourceTokenKind::KwEnd)) node->span.end = previous().span.end;
    else {
      diagnose(SourceSyntaxDiagnosticKind::MissingEnd, current().span,
               "if is missing end");
      node->span.end = current().span.end;
    }
    return node;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  parseReturn(const SourceToken& start) {
    auto node = makeNode(SourceSyntaxKind::Return, start.span);
    if (!atLineEnd()) {
      node->children.push_back(parseExpression());
      node->span.end = node->children.back()->span.end;
    }
    return node;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  parseDiscard(const SourceToken& start) {
    auto node = makeNode(SourceSyntaxKind::Discard, start.span);
    if (atLineEnd()) {
      node->blockForm = true;
      skipSeparators();
      node->children.push_back(
          parseSequenceUntil({SourceTokenKind::KwEnd}, current().span.begin));
      if (match(SourceTokenKind::KwEnd)) node->span.end = previous().span.end;
      else {
        diagnose(SourceSyntaxDiagnosticKind::MissingEnd, current().span,
                 "discard block is missing end");
        node->span.end = current().span.end;
      }
    } else {
      node->children.push_back(parseExpression());
      node->span.end = node->children.back()->span.end;
    }
    return node;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  parseFor(const SourceToken& start) {
    auto node = makeNode(SourceSyntaxKind::For, start.span);
    if (check(SourceTokenKind::Identifier)) {
      const auto name = advance();
      node->text = name.text;
      node->nameSpan = name.span;
    } else if (check(SourceTokenKind::QuantitySymbolCandidate)) {
      auto name = parseQuantityOccurrence();
      node->text = name->text;
      node->nameSpan = name->span;
      if (name->kind == SourceSyntaxKind::MathematicalVariable)
        node->quantityOccurrence = name->quantityOccurrence;
      else
        diagnose(SourceSyntaxDiagnosticKind::ExpectedIdentifier, name->span,
                 "loop binder requires a declaration-capable quantity variable");
    } else
      diagnose(SourceSyntaxDiagnosticKind::ExpectedIdentifier, current().span,
               "expected loop variable");
    consume(SourceTokenKind::KwIn, SourceSyntaxDiagnosticKind::UnexpectedToken,
            "expected in after loop variable");
    node->children.push_back(parseExpression());
    skipSeparators();
    node->children.push_back(
        parseSequenceUntil({SourceTokenKind::KwEnd}, current().span.begin));
    if (match(SourceTokenKind::KwEnd)) node->span.end = previous().span.end;
    else {
      diagnose(SourceSyntaxDiagnosticKind::MissingEnd, current().span,
               "for is missing end");
      node->span.end = current().span.end;
    }
    return node;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  parseWhile(const SourceToken& start) {
    auto node = makeNode(SourceSyntaxKind::While, start.span);
    node->children.push_back(parseExpression());
    skipSeparators();
    node->children.push_back(
        parseSequenceUntil({SourceTokenKind::KwEnd}, current().span.begin));
    if (match(SourceTokenKind::KwEnd)) node->span.end = previous().span.end;
    else {
      diagnose(SourceSyntaxDiagnosticKind::MissingEnd, current().span,
               "while is missing end");
      node->span.end = current().span.end;
    }
    return node;
  }

  [[nodiscard]] int precedence(SourceTokenKind kind) const {
    switch (kind) {
    case SourceTokenKind::EqualEqual:
    case SourceTokenKind::BangEqual: return 1;
    case SourceTokenKind::Less:
    case SourceTokenKind::LessEqual: return 2;
    case SourceTokenKind::Plus:
    case SourceTokenKind::Minus: return 3;
    case SourceTokenKind::Star:
    case SourceTokenKind::Slash:
    case SourceTokenKind::LeftDivide: return 4;
    default: return 0;
    }
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode>
  parseExpression(int minimum = 1) {
    auto lhs = parsePrimary();
    while (precedence(current().kind) >= minimum) {
      const auto operation = advance();
      auto rhs = parseExpression(precedence(operation.kind) + 1);
      auto binary =
          makeNode(SourceSyntaxKind::Binary,
                   spanFrom(lhs->span.begin, rhs->span.end), operation.text);
      binary->children.push_back(std::move(lhs));
      binary->children.push_back(std::move(rhs));
      lhs = std::move(binary);
    }
    return lhs;
  }

  [[nodiscard]] std::unique_ptr<SourceSyntaxNode> parsePrimary() {
    if (match(SourceTokenKind::Integer))
      return makeNode(SourceSyntaxKind::IntegerLiteral, previous().span,
                      previous().text);
    if (match(SourceTokenKind::Float))
      return makeNode(SourceSyntaxKind::FloatLiteral, previous().span,
                      previous().text);
    if (matchAny({SourceTokenKind::KwTrue, SourceTokenKind::KwFalse}))
      return makeNode(SourceSyntaxKind::BoolLiteral, previous().span,
                      previous().text);
    if (match(SourceTokenKind::Identifier)) {
      const auto name = previous();
      if (!match(SourceTokenKind::LeftParen))
        return makeNode(SourceSyntaxKind::Identifier, name.span, name.text);
      auto call = makeNode(SourceSyntaxKind::Call, name.span, name.text);
      call->nameSpan = name.span;
      if (!check(SourceTokenKind::RightParen)) {
        do {
          call->children.push_back(parseExpression());
        } while (match(SourceTokenKind::Comma));
      }
      if (consume(SourceTokenKind::RightParen,
                  SourceSyntaxDiagnosticKind::UnexpectedToken,
                  "expected ')' after call arguments"))
        call->span.end = previous().span.end;
      return call;
    }
    if (check(SourceTokenKind::QuantitySymbolCandidate))
      return parseQuantityOccurrence();
    if (match(SourceTokenKind::LeftParen)) {
      const auto start = previous();
      if (match(SourceTokenKind::RightParen))
        return makeNode(SourceSyntaxKind::UnitLiteral,
                        spanFrom(start.span.begin, previous().span.end), "()");
      auto value = parseExpression();
      if (consume(SourceTokenKind::RightParen,
                  SourceSyntaxDiagnosticKind::UnexpectedToken,
                  "expected ')' after expression"))
        value->span = spanFrom(start.span.begin, previous().span.end);
      return value;
    }

    const auto bad = current();
    diagnose(SourceSyntaxDiagnosticKind::ExpectedExpression, bad.span,
             "expected source expression");
    if (!atLineEnd()) advance();
    return makeNode(SourceSyntaxKind::Error, bad.span);
  }

  std::vector<SourceToken> tokens_;
  std::size_t index_ = 0;
  std::uint32_t blockDepth_ = 0;
  std::vector<std::unique_ptr<SourceSyntaxNode>> roots_;
  std::vector<SourceSyntaxDiagnostic> diagnostics_;
};

} // namespace

SourceLexResult lexDualJSource(std::string_view source) {
  return Lexer{source}.run();
}

SourceParseResult parseDualJSource(std::string_view source) {
  return Parser{lexDualJSource(source)}.run();
}

std::optional<semantics::BuiltinTypeKind>
resolveBuiltinTypeSpelling(std::string_view spelling) {
  using semantics::BuiltinTypeKind;
  if (spelling == "Int64") return BuiltinTypeKind::Int64;
  if (spelling == "Float64") return BuiltinTypeKind::Float64;
  if (spelling == "Bool") return BuiltinTypeKind::Bool;
  if (spelling == "VectorFloat64") return BuiltinTypeKind::VectorFloat64;
  return std::nullopt;
}

} // namespace dualj::source
