#include <chrono>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "DualJ/Source/SourceResultProducer.h"

using namespace dualj::semantics;
using namespace dualj::source;

#ifndef DUALJ_SOURCE_FIXTURE_DIR
#error "DUALJ_SOURCE_FIXTURE_DIR must name the source fixture directory"
#endif

namespace {

std::size_t assertionCount = 0;
std::size_t catalogGeneratedCases = 0;
std::size_t invalidCommandCases = 0;
std::size_t malformedRunCases = 0;
std::size_t suffixMalformedCases = 0;
std::size_t generatedLexicalCertificates = 0;
constexpr std::size_t fixtureCount = 4;
constexpr std::size_t largeSourceOccurrences = 1000;

[[nodiscard]] bool expectAt(bool condition, int line) {
  ++assertionCount;
  if (!condition)
    std::cerr << "quantity assertion failed at line " << line << '\n';
  return condition;
}

#define expect(condition) expectAt((condition), __LINE__)

[[nodiscard]] std::string fixture(std::string_view name) {
  std::ifstream input(std::string{DUALJ_SOURCE_FIXTURE_DIR} + "/" +
                      std::string{name});
  std::ostringstream contents;
  contents << input.rdbuf();
  return contents.str();
}

[[nodiscard]] bool hasSyntaxDiagnostic(const SourceParseResult &parsed,
                                       SourceSyntaxDiagnosticKind kind) {
  for (const auto &diagnostic : parsed.diagnostics)
    if (diagnostic.kind == kind)
      return true;
  return false;
}

[[nodiscard]] bool
hasLexicalDiagnostic(const SourceLexicalResolutionResult &result,
                     SourceLexicalDiagnosticKind kind) {
  for (const auto &diagnostic : result.diagnostics)
    if (diagnostic.kind == kind)
      return true;
  return false;
}

[[nodiscard]] std::string slice(std::string_view source, SourceSpan span) {
  return std::string{
      source.substr(span.begin.offset, span.end.offset - span.begin.offset)};
}

[[nodiscard]] std::string
lexicalSignature(const SourceLexicalResolutionResult &result) {
  std::ostringstream output;
  for (const auto &declaration : result.declarations) {
    output << 'D' << declaration.id.value() << ':'
           << static_cast<unsigned>(declaration.nameKey.kind) << ':';
    if (declaration.nameKey.quantity.has_value()) {
      output << static_cast<unsigned>(declaration.nameKey.quantity->symbol)
             << ':';
      if (declaration.nameKey.quantity->identityLabel.has_value())
        output << declaration.nameKey.quantity->identityLabel->digits;
    } else {
      output << declaration.nameKey.ordinarySpelling;
    }
    output << ':' << (declaration.binding ? declaration.binding->value() : 0)
           << ';';
  }
  for (const auto &occurrence : result.mathematicalOccurrences) {
    output << 'M' << occurrence.occurrence.value() << ':'
           << static_cast<unsigned>(occurrence.symbol) << ':'
           << static_cast<unsigned>(occurrence.useKind) << ':';
    if (occurrence.presentationLabel.has_value())
      output << occurrence.presentationLabel->digits;
    output << ':' << occurrence.span.begin.offset << ':'
           << (occurrence.binding ? occurrence.binding->value() : 0) << ':'
           << (occurrence.baseBinding ? occurrence.baseBinding->value() : 0)
           << ';';
  }
  return output.str();
}

[[nodiscard]] const SourceLexicalCallableRecord *
callable(const SourceLexicalResolutionResult &result, std::string_view name) {
  for (const auto &candidate : result.callables)
    if (candidate.name == name)
      return &candidate;
  return nullptr;
}

[[nodiscard]] bool catalogCertificatesHold() {
  const auto catalog = quantitySymbolCatalog();
  if (!expect(catalog.size() == 41))
    return false;
  std::unordered_set<std::string_view> names;
  std::unordered_set<unsigned> ids;
  for (const auto &entry : catalog) {
    if (!expect(!entry.sourceCommand.empty() &&
                !entry.presentationCommand.empty()) ||
        !expect(names.insert(entry.sourceCommand).second) ||
        !expect(ids.insert(static_cast<unsigned>(entry.id)).second) ||
        !expect(findQuantitySymbol(entry.sourceCommand) == &entry) ||
        !expect(findQuantitySymbol(entry.id) == &entry))
      return false;
  }
  constexpr std::string_view forbidden[] = {
      "cdot",  "times", "sum", "int",  "partial",
      "nabla", "sin",   "cos", "sqrt", "frac",
  };
  for (const auto name : forbidden)
    if (!expect(findQuantitySymbol(name) == nullptr))
      return false;
  return expect(findQuantitySymbol("psi") != nullptr) &&
         expect(findQuantitySymbol("Psi") != nullptr) &&
         expect(findQuantitySymbol("Sigma") != nullptr) &&
         expect(findQuantitySymbol("pi") != nullptr) &&
         expect(findQuantitySymbol("hbar") != nullptr) &&
         expect(findQuantitySymbol("psi")->presentationCommand == "\\psi") &&
         expect(findQuantitySymbol("Gamma")->presentationCommand ==
                "\\Gamma") &&
         expect(findQuantitySymbol("pi")->presentationCommand == "\\pi") &&
         expect(findQuantitySymbol("hbar")->presentationCommand == "\\hbar") &&
         expect(findQuantitySymbol("psi")->id != findQuantitySymbol("Psi")->id);
}

[[nodiscard]] bool lexicalRecognitionMatrixHolds() {
  for (std::size_t run = 1; run <= 8; ++run) {
    for (const std::string_view tail : {"psi", "sum", "", " ", "#x"}) {
      const std::string source(run, '\\');
      const auto lexed = lexDualJSource(source + std::string{tail});
      ++malformedRunCases;
      if (run == 1) {
        if (!expect(lexed.tokens.front().kind == SourceTokenKind::LeftDivide))
          return false;
      } else if (run == 2) {
        if (!expect(lexed.tokens.front().kind ==
                    SourceTokenKind::QuantitySymbolCandidate))
          return false;
      } else if (!expect(lexed.tokens.front().kind ==
                         SourceTokenKind::MalformedBackslashRun) ||
                 !expect(
                     lexed.diagnostics.size() == 1 &&
                     lexed.diagnostics.front().kind ==
                         SourceSyntaxDiagnosticKind::MalformedBackslashRun)) {
        return false;
      }
    }
  }

  const auto mixed = lexDualJSource("A \\ \\\\psi");
  return expect(mixed.tokens.size() == 4) &&
         expect(mixed.tokens[0].kind == SourceTokenKind::Identifier) &&
         expect(mixed.tokens[1].kind == SourceTokenKind::LeftDivide) &&
         expect(mixed.tokens[2].kind ==
                SourceTokenKind::QuantitySymbolCandidate) &&
         expect(mixed.tokens[2].text == "\\\\psi");
}

[[nodiscard]] bool syntaxBoundaryAndRecoveryHold() {
  constexpr std::string_view operators =
      R"duj(function operators(Int64 A, Int64 b, Int64 \\psi) -> Int64
  A \ b
  A \ \\psi
end
)duj";
  const auto parsedOperators = parseDualJSource(operators);
  if (!expect(parsedOperators.complete()) ||
      !expect(parsedOperators.roots.size() == 1))
    return false;
  const auto &body = *parsedOperators.roots.front()->children.front();
  if (!expect(body.children.size() == 2) ||
      !expect(body.children[0]->kind == SourceSyntaxKind::Binary &&
              body.children[0]->text == "\\") ||
      !expect(body.children[1]->kind == SourceSyntaxKind::Binary &&
              body.children[1]->text == "\\") ||
      !expect(body.children[1]->children[1]->kind ==
              SourceSyntaxKind::MathematicalVariable))
    return false;

  constexpr std::string_view comments = R"duj(function comments() -> Int64
  # \\psi
  x = 1 # \\sum
  x
end
)duj";
  const auto commentAnalysis = analyzeDualJSourceLexically(comments);
  if (!expect(commentAnalysis.syntaxDiagnostics.empty()) ||
      !expect(commentAnalysis.lexical.mathematicalOccurrences.empty()))
    return false;

  constexpr std::string_view recovery = R"duj(function recovery() -> Int64
  x = 1
  \\sum
  y = 2
  y
end
)duj";
  const auto recovered = analyzeDualJSourceLexically(recovery);
  bool yResolved = false;
  for (const auto &resolution : recovered.lexical.resolutionRecords())
    if (resolution.name == "y" &&
        resolution.useKind == SourceLexicalUseKind::Identifier &&
        resolution.kind == SourceLexicalResolutionKind::LocalBinding)
      yResolved = true;
  if (!expect(yResolved) ||
      !expect(recovered.lexical.mathematicalOccurrences.empty()))
    return false;

  const auto unsupportedFunction =
      parseDualJSource("function \\\\psi() -> Int64\n  1\nend\n");
  if (!expect(hasSyntaxDiagnostic(
          unsupportedFunction,
          SourceSyntaxDiagnosticKind::QuantityFunctionDeclarationUnsupported)))
    return false;

  constexpr std::string_view unicode[] = {"ψ", "π", "ℏ", "\\\\ψ", "\\\\pι"};
  for (const auto source : unicode) {
    const auto analysis = analyzeDualJSourceLexically(source);
    if (!expect(!analysis.syntaxDiagnostics.empty()) ||
        !expect(analysis.lexical.mathematicalOccurrences.empty()))
      return false;
  }

  const auto crlf = analyzeDualJSourceLexically(
      "function crlf() -> Int64\r\n  \\\\psi = 1\r\n  \\\\psi\r\nend\r\n");
  return expect(crlf.syntaxDiagnostics.empty()) &&
         expect(crlf.lexical.mathematicalOccurrences.size() == 2);
}

[[nodiscard]] bool catalogWideCorpusHolds() {
  std::string source = "function catalog_wide() -> Int64\n";
  for (const auto &entry : quantitySymbolCatalog()) {
    const std::string base = "\\\\" + std::string{entry.sourceCommand};
    source += "  " + base + " = 1\n";
    source += "  " + base + "_{0} = 1\n";
    source += "  " + base + "_{1} = 1\n";
    source += "  " + base + "_[0]\n";
    source += "  " + base + "_(0)\n";
    catalogGeneratedCases += 5;
  }
  source += "end\n";
  const auto first = analyzeDualJSourceLexically(source);
  const auto second = analyzeDualJSourceLexically(source);
  if (!expect(first.syntaxDiagnostics.empty()) ||
      !expect(first.lexical.diagnostics.empty()) ||
      !expect(first.lexical.mathematicalOccurrences.size() ==
              quantitySymbolCatalog().size() * 5) ||
      !expect(lexicalSignature(first.lexical) ==
              lexicalSignature(second.lexical)))
    return false;

  for (const auto &occurrence : first.lexical.mathematicalOccurrences) {
    if (!expect(slice(source, occurrence.span) == occurrence.sourceSpelling) ||
        !expect(findQuantitySymbol(occurrence.symbol) != nullptr) ||
        !expect(occurrence.useKind == MathematicalSymbolUseKind::Variable ||
                occurrence.baseBinding.has_value()) ||
        !expect(occurrence.useKind != MathematicalSymbolUseKind::Variable ||
                occurrence.binding.has_value()))
      return false;
  }
  return true;
}

[[nodiscard]] bool invalidAndMalformedCorpusHolds() {
  constexpr std::string_view invalid[] = {
      "cdot", "times", "sum", "int",  "partial", "nabla", "sin",   "cos",
      "tan",  "log",   "exp", "sqrt", "frac",    "left",  "right", "hat",
      "bar",  "vec",   "foo", "ps",   "psii",    "Sum",
  };
  constexpr std::string_view suffixes[] = {"", "_{0}", "_[0]", "_(0)"};
  for (const auto name : invalid) {
    for (const auto suffix : suffixes) {
      const std::string source = "function invalid() -> Int64\n  \\\\" +
                                 std::string{name} + std::string{suffix} +
                                 "\nend\n";
      const auto analysis = analyzeDualJSourceLexically(source);
      ++invalidCommandCases;
      if (!expect(hasSyntaxDiagnostic(
              parseDualJSource(source),
              SourceSyntaxDiagnosticKind::InvalidQuantitySymbol)) ||
          !expect(analysis.lexical.mathematicalOccurrences.empty()))
        return false;
      for (const auto &declaration : analysis.lexical.declarations)
        if (!expect(declaration.nameKey.kind != LexicalNameKey::Kind::Quantity))
          return false;
    }
  }

  constexpr std::string_view malformed[] = {
      "_",      "_{",    "_{}",   "_{0",  "_{00}", "_{01}", "_{-1}", "_{+1}",
      "_{1.0}", "_{i}",  "_[",    "_[]",  "_[00]", "_[-1]", "_[i]",  "_(",
      "_()",    "_(00)", "_(-1)", "_(n)", " _{0}", "_ {0}", "_ [0]", "_ (0)",
  };
  for (const auto suffix : malformed) {
    const std::string source =
        "function malformed() -> Int64\n  \\\\psi" + std::string{suffix} + "\nend\n";
    const auto parsed = parseDualJSource(source);
    ++suffixMalformedCases;
    if (!expect(!parsed.diagnostics.empty()))
      return false;
    const auto lexical = resolveSourceSyntaxLexically(parsed);
    if (!expect(lexical.mathematicalOccurrences.empty()))
      return false;
  }

  const std::string hugeCommand(4096, 'a');
  const auto hugeInvalid = analyzeDualJSourceLexically(
      "function huge() -> Int64\n  \\\\" + hugeCommand + "\nend\n");
  if (!expect(hugeInvalid.lexical.mathematicalOccurrences.empty()))
    return false;
  for (const auto suffix : {"_{999999999999999999999999999999}",
                            "_[999999999999999999999999999999]",
                            "_(999999999999999999999999999999)"}) {
    const auto parsed = parseDualJSource("function huge_label() -> Int64\n  \\\\psi" +
                                         std::string{suffix} + "\nend\n");
    if (!expect(parsed.complete()))
      return false;
  }
  return true;
}

[[nodiscard]] bool diagnosticTaxonomyAndSpansHold() {
  struct Case {
    std::string_view occurrence;
    SourceSyntaxDiagnosticKind kind;
  };
  constexpr Case cases[] = {
      {"\\\\", SourceSyntaxDiagnosticKind::MissingQuantityCommand},
      {"\\\\sum", SourceSyntaxDiagnosticKind::InvalidQuantitySymbol},
      {"\\\\psi_{01}", SourceSyntaxDiagnosticKind::LeadingZeroDecimalLabel},
      {"\\\\psi_{i}",
       SourceSyntaxDiagnosticKind::UnsupportedSymbolicQuantityLabel},
      {"\\\\psi _{0}",
       SourceSyntaxDiagnosticKind::IllegalWhitespaceInQuantityOccurrence},
      {"\\\\psi_{",
       SourceSyntaxDiagnosticKind::MalformedQuantityIdentitySuffix},
      {"\\\\psi_[", SourceSyntaxDiagnosticKind::MalformedQuantityElementSuffix},
      {"\\\\psi_(",
       SourceSyntaxDiagnosticKind::MalformedQuantityIterationSuffix},
  };
  for (const auto &test : cases) {
    const std::string source =
        "function taxonomy() -> Int64\n  " + std::string{test.occurrence} + "\nend\n";
    const auto parsed = parseDualJSource(source);
    bool found = false;
    for (const auto &diagnostic : parsed.diagnostics) {
      if (diagnostic.kind != test.kind)
        continue;
      found = true;
      if (!expect(diagnostic.span.begin.line == 2) ||
          !expect(diagnostic.span.begin.offset >= source.find(test.occurrence)))
        return false;
    }
    if (!expect(found))
      return false;
  }
  const auto malformed = lexDualJSource("\\\\\\psi");
  return expect(malformed.diagnostics.size() == 1) &&
         expect(malformed.diagnostics.front().kind ==
                SourceSyntaxDiagnosticKind::MalformedBackslashRun) &&
         expect(malformed.diagnostics.front().span.begin.offset == 0 &&
                malformed.diagnostics.front().span.end.offset == 6);
}

[[nodiscard]] bool structuredLexicalLawsHold() {
  const auto ordinary = LexicalNameKey::ordinary("psi");
  const auto psi = findQuantitySymbol("psi")->id;
  const auto quantity = LexicalNameKey::quantityName({psi, std::nullopt});
  const auto q0 =
      LexicalNameKey::quantityName({psi, DecimalQuantityLabel{"0"}});
  const auto q1 =
      LexicalNameKey::quantityName({psi, DecimalQuantityLabel{"1"}});
  const LexicalNameKeyHash hash;
  if (!expect(ordinary != quantity) || !expect(q0 != q1) ||
      !expect(hash(q0) == hash(LexicalNameKey::quantityName(
                              {psi, DecimalQuantityLabel{"0"}}))))
    return false;

  const std::string source = R"duj(function laws(Int64 psi, Int64 \\psi) -> Int64
  \\psi_{0} = 1
  \\psi_{1} = 2
  \\psi_[0]
  \\psi_[1]
  \\psi_(0)
  \\psi_(1)
end
)duj";
  const auto analysis = analyzeDualJSourceLexically(source);
  if (!expect(analysis.syntaxDiagnostics.empty()) ||
      !expect(analysis.lexical.diagnostics.empty()) ||
      !expect(analysis.lexical.mathematicalOccurrences.size() == 7))
    return false;
  std::optional<BindingId> elementBase;
  std::optional<BindingId> iterationBase;
  for (const auto &occurrence : analysis.lexical.mathematicalOccurrences) {
    if (occurrence.useKind == MathematicalSymbolUseKind::Element) {
      if (!elementBase.has_value())
        elementBase = occurrence.baseBinding;
      if (!expect(occurrence.baseBinding == elementBase) ||
          !expect(!occurrence.binding.has_value()))
        return false;
    }
    if (occurrence.useKind == MathematicalSymbolUseKind::Iteration) {
      if (!iterationBase.has_value())
        iterationBase = occurrence.baseBinding;
      if (!expect(occurrence.baseBinding == iterationBase) ||
          !expect(!occurrence.binding.has_value()))
        return false;
    }
  }
  return expect(elementBase == iterationBase && elementBase.has_value());
}

[[nodiscard]] bool step233QuantityRulesHold() {
  constexpr std::string_view source = R"duj(function plain_child(Bool flag) -> Int64
  \\psi = 1
  if flag
    \\psi = 2
  end
  \\psi
end
function duplicate() -> Unit
  \\psi = 1
  Int64 \\psi = 2
end
function siblings(Bool flag) -> Int64
  if flag
    \\psi = 1
  else
    \\psi = 2
  end
  \\psi
end
function unreachable() -> Int64
  return 1
  Int64 \\psi = 2
  Int64 \\psi = 3
end
function pi_hbar() -> Unit
  pi = 1
  \\pi = 2
  hbar = 3
  \\hbar = 4
end
)duj";
  const auto analysis = analyzeDualJSourceLexically(source);
  if (!expect(analysis.syntaxDiagnostics.empty()))
    return false;
  const auto *plain = callable(analysis.lexical, "plain_child");
  const auto *duplicate = callable(analysis.lexical, "duplicate");
  const auto *siblings = callable(analysis.lexical, "siblings");
  const auto *unreachable = callable(analysis.lexical, "unreachable");
  const auto *constants = callable(analysis.lexical, "pi_hbar");
  if (!expect(plain && duplicate && siblings && unreachable && constants))
    return false;

  std::vector<const SourceLexicalDeclarationRecord *> plainDeclarations;
  std::vector<const SourceLexicalResolutionRecord *> plainTargets;
  for (const auto &declaration : analysis.lexical.declarations)
    if (declaration.callableOwner == plain->id &&
        declaration.nameKey.kind == LexicalNameKey::Kind::Quantity)
      plainDeclarations.push_back(&declaration);
  for (const auto &resolution : analysis.lexical.resolutionRecords())
    if (resolution.callableOwner == plain->id &&
        resolution.useKind == SourceLexicalUseKind::AssignmentTarget)
      plainTargets.push_back(&resolution);
  if (!expect(plainDeclarations.size() == 1 && plainTargets.size() == 2) ||
      !expect(plainTargets[0]->binding == plainTargets[1]->binding))
    return false;

  std::size_t duplicateAttempts = 0;
  std::size_t siblingBindings = 0;
  std::optional<BindingId> firstSibling;
  std::size_t unreachableAttempts = 0;
  std::size_t constantBindings = 0;
  for (const auto &declaration : analysis.lexical.declarations) {
    if (declaration.callableOwner == duplicate->id &&
        declaration.nameKey.kind == LexicalNameKey::Kind::Quantity)
      ++duplicateAttempts;
    if (declaration.callableOwner == siblings->id &&
        declaration.nameKey.kind == LexicalNameKey::Kind::Quantity &&
        declaration.valid) {
      ++siblingBindings;
      if (!firstSibling.has_value())
        firstSibling = declaration.binding;
      else if (!expect(firstSibling != declaration.binding))
        return false;
    }
    if (declaration.callableOwner == unreachable->id &&
        declaration.nameKey.kind == LexicalNameKey::Kind::Quantity)
      ++unreachableAttempts;
    if (declaration.callableOwner == constants->id && declaration.valid &&
        declaration.binding.has_value())
      ++constantBindings;
  }
  bool siblingUseUnresolved = false;
  for (const auto &resolution : analysis.lexical.resolutionRecords())
    if (resolution.callableOwner == siblings->id &&
        resolution.useKind == SourceLexicalUseKind::Identifier &&
        resolution.kind == SourceLexicalResolutionKind::Unresolved)
      siblingUseUnresolved = true;
  return expect(duplicateAttempts == 2) &&
         expect(siblingBindings == 2 && siblingUseUnresolved) &&
         expect(unreachableAttempts == 2) && expect(constantBindings == 4) &&
         expect(hasLexicalDiagnostic(
             analysis.lexical,
             SourceLexicalDiagnosticKind::DuplicateBindingInScope));
}

[[nodiscard]] bool triadAndSourceRecoveryHold() {
  constexpr std::string_view source = R"duj(function triad() -> Unit
  \\psi = 1
  \\psi_{0} = 2
  \\psi_[0]
  \\psi_(0)
  \\pi = 3.0
  \\hbar = 1.0
end
)duj";
  const auto analysis = analyzeDualJSourceLexically(source);
  if (!expect(analysis.syntaxDiagnostics.empty()) ||
      !expect(analysis.lexical.mathematicalOccurrences.size() == 6))
    return false;
  const MathematicalPresentationDescriptor *variable = nullptr;
  const MathematicalPresentationDescriptor *element = nullptr;
  const MathematicalPresentationDescriptor *iteration = nullptr;
  for (const auto &occurrence : analysis.lexical.mathematicalOccurrences) {
    if (!expect(slice(source, occurrence.span) == occurrence.sourceSpelling))
      return false;
    if (occurrence.presentationLabel.has_value() &&
        occurrence.presentationLabel->digits == "0") {
      if (occurrence.useKind == MathematicalSymbolUseKind::Variable)
        variable = &occurrence;
      if (occurrence.useKind == MathematicalSymbolUseKind::Element)
        element = &occurrence;
      if (occurrence.useKind == MathematicalSymbolUseKind::Iteration)
        iteration = &occurrence;
    }
  }
  return expect(variable && element && iteration) &&
         expect(variable->symbol == element->symbol &&
                element->symbol == iteration->symbol) &&
         expect(variable->presentationLabel == element->presentationLabel &&
                element->presentationLabel == iteration->presentationLabel) &&
         expect(variable->useKind != element->useKind &&
                element->useKind != iteration->useKind) &&
         expect(variable->binding.has_value() &&
                !element->binding.has_value() &&
                !iteration->binding.has_value());
}

[[nodiscard]] bool fixtureAndScopeCertificatesHold() {
  const auto variables =
      analyzeDualJSourceLexically(fixture("quantity_variables.duj"));
  const auto scopes =
      analyzeDualJSourceLexically(fixture("quantity_scopes.duj"));
  const auto references =
      analyzeDualJSourceLexically(fixture("quantity_references.duj"));
  for (const auto *analysis : {&variables, &scopes, &references}) {
    if (!expect(analysis->syntaxDiagnostics.empty()))
      return false;
  }
  const auto invalid =
      analyzeDualJSourceLexically(fixture("quantity_invalid.duj"));
  if (!expect(!invalid.syntaxDiagnostics.empty()))
    return false;

  const auto *variablesCallable =
      callable(variables.lexical, "quantity_variables");
  if (!expect(variablesCallable != nullptr))
    return false;
  std::vector<const SourceLexicalDeclarationRecord *> parameters;
  std::vector<const SourceLexicalDeclarationRecord *> labeledVariables;
  for (const auto &declaration : variables.lexical.declarations) {
    if (declaration.callableOwner != variablesCallable->id)
      continue;
    if (declaration.kind == SourceLexicalDeclarationKind::Parameter)
      parameters.push_back(&declaration);
    if (declaration.nameKey.kind == LexicalNameKey::Kind::Quantity &&
        declaration.nameKey.quantity->identityLabel.has_value())
      labeledVariables.push_back(&declaration);
  }
  if (!expect(parameters.size() == 2) ||
      !expect(parameters[0]->nameKey != parameters[1]->nameKey) ||
      !expect(parameters[0]->binding != parameters[1]->binding) ||
      !expect(labeledVariables.size() == 2 &&
              labeledVariables[0]->nameKey != labeledVariables[1]->nameKey &&
              labeledVariables[0]->binding != labeledVariables[1]->binding))
    return false;

  const auto *scopeCallable = callable(scopes.lexical, "quantity_scopes");
  const auto *loopCallable = callable(scopes.lexical, "quantity_loop");
  const auto *captureInner = callable(scopes.lexical, "quantity_capture_inner");
  if (!expect(scopeCallable && loopCallable && captureInner))
    return false;
  std::vector<const SourceLexicalDeclarationRecord *> scopePsi;
  for (const auto &declaration : scopes.lexical.declarations)
    if (declaration.callableOwner == scopeCallable->id &&
        declaration.nameKey.kind == LexicalNameKey::Kind::Quantity &&
        declaration.nameKey.quantity->symbol == findQuantitySymbol("psi")->id)
      scopePsi.push_back(&declaration);
  if (!expect(scopePsi.size() == 2) ||
      !expect(scopePsi[1]->shadowedDeclaration == scopePsi[0]->id) ||
      !expect(scopePsi[1]->binding != scopePsi[0]->binding))
    return false;

  const SourceLexicalDeclarationRecord *loopOuter = nullptr;
  const SourceLexicalDeclarationRecord *loopBinder = nullptr;
  for (const auto &declaration : scopes.lexical.declarations) {
    if (declaration.callableOwner != loopCallable->id ||
        declaration.nameKey.kind != LexicalNameKey::Kind::Quantity)
      continue;
    if (declaration.kind == SourceLexicalDeclarationKind::ImplicitVariable)
      loopOuter = &declaration;
    if (declaration.kind == SourceLexicalDeclarationKind::LoopBinder)
      loopBinder = &declaration;
  }
  if (!expect(loopOuter && loopBinder) ||
      !expect(loopBinder->shadowedDeclaration == loopOuter->id) ||
      !expect(loopBinder->binding != loopOuter->binding))
    return false;

  const SourceLexicalResolutionRecord *capture = nullptr;
  for (const auto &resolution : scopes.lexical.resolutionRecords())
    if (resolution.callableOwner == captureInner->id &&
        resolution.nameKey.kind == LexicalNameKey::Kind::Quantity)
      capture = &resolution;
  if (!expect(capture != nullptr) ||
      !expect(capture->kind == SourceLexicalResolutionKind::CaptureCandidate) ||
      !expect(capture->binding.has_value()))
    return false;

  constexpr std::string_view names[] = {"psi",   "Psi", "rho",
                                        "Sigma", "pi",  "hbar"};
  for (const auto command : names) {
    for (unsigned label = 0; label < 4; ++label) {
      for (unsigned mask = 0; mask < 16; ++mask) {
        const std::string base = "\\\\" + std::string{command};
        const std::string math = base + "_{" + std::to_string(label) + "}";
        std::string signature = "Bool flag";
        if (mask & 8U)
          signature += ", Int64 " + math;
        std::string source = "function certificate(" + signature + ") -> Int64\n";
        if (mask & 4U)
          source += "  " + std::string{command} + " = 0\n";
        source += "  " + math + " = 1\n  " + base + " = 2\n";
        source += "  if flag\n    ";
        source +=
            (mask & 1U) ? "Int64 " + math + " = " + math : math + " = " + math;
        source += "\n    while flag\n      ";
        source +=
            (mask & 2U) ? "Int64 " + math + " = " + math : math + " = " + math;
        source += "\n      " + math + "\n    end\n  end\n  " + math + "\nend\n";
        const auto first = analyzeDualJSourceLexically(source);
        const auto second = analyzeDualJSourceLexically(source);
        ++generatedLexicalCertificates;
        if (!expect(first.syntaxDiagnostics.empty()) ||
            !expect(lexicalSignature(first.lexical) ==
                    lexicalSignature(second.lexical)))
          return false;
        std::unordered_set<std::uint64_t> bindings;
        for (const auto &declaration : first.lexical.declarations)
          if (declaration.binding.has_value() && declaration.valid &&
              !expect(bindings.insert(declaration.binding->value()).second))
            return false;
      }
    }
  }
  return true;
}

class QuantityDiscardability final : public SourceDiscardabilityAuthority {
public:
  [[nodiscard]] SourceDiscardabilityDecision
  query(const SourceDiscardQuery &) const override {
    return SourceDiscardabilityDecision::Allowed;
  }
};

[[nodiscard]] bool sourceResultIntegrationHolds() {
  const QuantityDiscardability discardability;
  const ConservativeSourceIterationAuthority iteration;
  const auto vectorType =
      FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64);
  const std::vector<SourceKnownCallable> callables{
      {"make_vector",
       {},
       SourceExternalResultSemantic::normal(
           vectorType, FunctionResultOwnership::Owned,
           SourceExternalRelationKind::SemanticallyIndependent, std::nullopt,
           SourceExternalOwnedTransferKind::Move)},
  };
  const SourceSemanticAuthorities authorities{callables, discardability,
                                              iteration};
  const auto analysis = analyzeDualJSourceResultsIntrinsicOnly(R"duj(function variable() -> Int64
  \\psi = 1
  \\psi
end
function element_read() -> Int64
  \\psi = 1
  \\psi_[0]
end
function element_write() -> Unit
  \\psi = 1
  \\psi_[0] = 2
end
function iteration_read() -> Int64
  \\psi = 1
  \\psi_(0)
end
function iteration_write() -> Unit
  \\psi = 1
  \\psi_(0) = 2
end
function missing_base() -> Int64
  \\psi_[0]
end
function quantity_parameter(Int64 psi, Int64 \\psi) -> Int64
  \\psi
end
function quantity_discard(Int64 \\psi) -> Unit
  discard \\psi
end
function move_quantity() -> Unit
  \\psi = make_vector()
  \\phi = \\psi
end
)duj",
                                                  authorities);
  auto has = [&](std::string_view function, SourceDiagnosticKind kind) {
    for (const auto &candidate : analysis.functions)
      if (candidate.name == function)
        for (const auto &diagnostic : candidate.diagnostics)
          if (diagnostic.kind == kind)
            return true;
    return false;
  };
  const SourceFunctionResultAnalysis *variable = nullptr;
  const SourceFunctionResultAnalysis *parameter = nullptr;
  const SourceFunctionResultAnalysis *discarded = nullptr;
  const SourceFunctionResultAnalysis *moved = nullptr;
  for (const auto &function : analysis.functions) {
    if (function.name == "variable")
      variable = &function;
    if (function.name == "quantity_parameter")
      parameter = &function;
    if (function.name == "quantity_discard")
      discarded = &function;
    if (function.name == "move_quantity")
      moved = &function;
  }
  if (!expect(variable && parameter && discarded && moved))
    return false;
  const SourceBindingStateSnapshot *movedPsi = nullptr;
  const SourceBindingStateSnapshot *movedPhi = nullptr;
  for (const auto &binding : moved->finalBindings) {
    if (binding.name == "\\\\psi")
      movedPsi = &binding;
    if (binding.name == "\\\\phi")
      movedPhi = &binding;
  }
  std::optional<BindingId> lexicalVariableBinding;
  for (const auto &declaration : analysis.lexical.declarations)
    if (declaration.callableOwner ==
            callable(analysis.lexical, "variable")->id &&
        declaration.nameKey.kind == LexicalNameKey::Kind::Quantity)
      lexicalVariableBinding = declaration.binding;
  return expect(analysis.syntaxDiagnostics.empty()) &&
         expect(variable->diagnostics.empty()) &&
         expect(variable->finalBindings.size() == 1 &&
                variable->finalBindings.front().binding ==
                    lexicalVariableBinding) &&
         expect(parameter->diagnostics.empty()) &&
         expect(discarded->diagnostics.empty() &&
                discarded->discipline.usesExplicitDiscard) &&
         expect(movedPsi && movedPhi) &&
         expect(movedPsi->init == InitState::Uninitialized &&
                movedPsi->lastMovedValue.has_value()) &&
         expect(movedPhi->init == InitState::Initialized) &&
         expect(
             has("element_read",
                 SourceDiagnosticKind::ElementReferenceSemanticsUnavailable)) &&
         expect(has(
             "element_write",
             SourceDiagnosticKind::ElementAssignmentSemanticsUnavailable)) &&
         expect(has(
             "iteration_read",
             SourceDiagnosticKind::IterationReferenceSemanticsUnavailable)) &&
         expect(has(
             "iteration_write",
             SourceDiagnosticKind::IterationAssignmentSemanticsUnavailable)) &&
         expect(has("missing_base",
                    SourceDiagnosticKind::UnknownQuantityBaseBinding)) &&
         expect(!has("missing_base", SourceDiagnosticKind::UnknownIdentifier));
}

[[nodiscard]] bool largeSourceSanityHolds(double &elapsedMilliseconds) {
  std::string source = "function large_quantity_source() -> Int64\n  \\\\psi = 0\n";
  for (std::size_t i = 0; i < largeSourceOccurrences; ++i)
    source += "  \\\\psi_{" + std::to_string(i + 1) + "} = 1\n";
  source += "  \\\\psi\nend\n";
  const auto begin = std::chrono::steady_clock::now();
  const auto first = analyzeDualJSourceLexically(source);
  const auto second = analyzeDualJSourceLexically(source);
  elapsedMilliseconds = std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - begin)
                            .count();
  return expect(first.syntaxDiagnostics.empty()) &&
         expect(first.lexical.mathematicalOccurrences.size() ==
                largeSourceOccurrences + 2) &&
         expect(lexicalSignature(first.lexical) ==
                lexicalSignature(second.lexical));
}

} // namespace

int main() {
  double elapsedMilliseconds = 0.0;
  if (!catalogCertificatesHold() || !lexicalRecognitionMatrixHolds() ||
      !syntaxBoundaryAndRecoveryHold() || !catalogWideCorpusHolds() ||
      !invalidAndMalformedCorpusHolds() || !diagnosticTaxonomyAndSpansHold() ||
      !structuredLexicalLawsHold() || !step233QuantityRulesHold() ||
      !triadAndSourceRecoveryHold() || !fixtureAndScopeCertificatesHold() ||
      !sourceResultIntegrationHolds() ||
      !largeSourceSanityHolds(elapsedMilliseconds))
    return 1;
  std::cout << "QUANTITY_SYMBOL_TESTS_PASS assertions=" << assertionCount
            << " catalog_entries=" << quantitySymbolCatalog().size()
            << " fixtures=" << fixtureCount
            << " catalog_generated_cases=" << catalogGeneratedCases
            << " invalid_command_cases=" << invalidCommandCases
            << " malformed_run_cases=" << malformedRunCases
            << " suffix_malformed_cases=" << suffixMalformedCases
            << " generated_lexical_certificates="
            << generatedLexicalCertificates
            << " large_source_occurrences=" << largeSourceOccurrences
            << " large_source_two_pass_ms=" << elapsedMilliseconds << '\n';
  return 0;
}
