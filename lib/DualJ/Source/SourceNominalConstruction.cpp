#include "DualJ/Source/SourceNominalConstruction.h"

#include <algorithm>
#include <optional>

namespace dualj::source {
namespace {

[[nodiscard]] const SourceNominalTypeDescriptor *
finalizedNominal(const SourceProgramTypeContext &typeContext,
                 std::string_view name) {
  const auto *descriptor = typeContext.findNominalType(name);
  if (descriptor == nullptr ||
      descriptor->state != SourceNominalFormationState::Finalized)
    return nullptr;
  return descriptor;
}

// The frozen S() rule (Syntax Gate §16.3): the head resolves through
// the lexical/callable path AND through the program type context.
// Exactly one -> that interpretation; both -> deterministic ambiguity;
// neither -> not a construction (the ordinary call path owns it).
struct HeadResolution {
  bool callable = false;
  const SourceNominalTypeDescriptor *nominal = nullptr;
};

[[nodiscard]] HeadResolution
resolveHead(const SourceSyntaxNode &callLike,
            const SourceLexicalResolutionResult &lexical,
            const SourceProgramTypeContext &typeContext) {
  HeadResolution result;
  const auto span = callLike.nameSpan.value_or(callLike.span);
  const auto *resolution =
      lexical.findResolution(span, SourceLexicalUseKind::CallCallee);
  result.callable = resolution != nullptr &&
                    resolution->kind == SourceLexicalResolutionKind::LexicalSymbol;
  result.nominal = finalizedNominal(typeContext, callLike.text);
  return result;
}

// Collects, in pre-order source order, every NominalConstruction node
// and every zero-argument Call-shaped node that participates in the
// S() disambiguation (zero-argument calls with an identifier head).
void collectConstructionCandidates(
    const SourceSyntaxNode &node,
    std::vector<const SourceSyntaxNode *> &clauseForms,
    std::vector<const SourceSyntaxNode *> &zeroClauseForms) {
  if (node.kind == SourceSyntaxKind::NominalConstruction)
    clauseForms.push_back(&node);
  else if (node.kind == SourceSyntaxKind::Call && node.children.empty() &&
           node.nameSpan.has_value())
    zeroClauseForms.push_back(&node);
  // TYPE-FIRST 0.0.1: typed declarations carry their initializer
  // expressions in declarators (not children); a construction may live
  // inside any initializer, so the walk descends there too.
  for (const auto &declarator : node.declarators)
    if (declarator.initializer)
      collectConstructionCandidates(*declarator.initializer, clauseForms,
                                    zeroClauseForms);
  for (const auto &child : node.children)
    collectConstructionCandidates(*child, clauseForms, zeroClauseForms);
}

[[nodiscard]] std::optional<std::size_t>
declarationIndexOf(const SourceNominalTypeDescriptor &descriptor,
                    std::string_view name) {
  for (std::size_t i = 0; i < descriptor.fields.size(); ++i)
    if (descriptor.fields[i].name == name)
      return i;
  return std::nullopt;
}

} // namespace

const SourceNominalConstructionExpr *
SourceNominalConstructionResolution::findConstruction(
    const SourceSyntaxNode *syntax) const {
  for (const auto &construction : constructions)
    if (construction.syntax == syntax)
      return &construction;
  return nullptr;
}

SourceCallLikeClassification
SourceNominalConstructionResolution::classifyCallLike(
    const SourceSyntaxNode &node) const {
  for (const auto *ambiguous : ambiguousCalls)
    if (ambiguous == &node)
      return SourceCallLikeClassification::Ambiguous;
  if (findConstruction(&node) != nullptr)
    return SourceCallLikeClassification::ZeroFieldConstruction;
  return SourceCallLikeClassification::OrdinaryOrUnresolvedCall;
}

SourceNominalConstructionResolution resolveSourceNominalConstructions(
    const SourceParseResult &parsed,
    const SourceLexicalResolutionResult &lexical,
    const SourceProgramTypeContext &typeContext) {
  SourceNominalConstructionResolution result;
  std::vector<const SourceSyntaxNode *> clauseForms;
  std::vector<const SourceSyntaxNode *> zeroClauseForms;
  for (const auto &root : parsed.roots)
    collectConstructionCandidates(*root, clauseForms, zeroClauseForms);

  // Clause form: shape-forced construction (Syntax Gate §16.2). The
  // head must resolve to a finalized nominal of this program; a
  // coexisting callable does NOT make the clause form a call.
  for (const auto *syntax : clauseForms) {
    SourceNominalConstructionExpr expr;
    expr.syntax = syntax;
    const auto *target = finalizedNominal(typeContext, syntax->text);
    if (target == nullptr) {
      expr.diagnostics.push_back(SourceConstructionDiagnostic{
          SourceConstructionFailureKind::UnknownNominalHead,
          syntax->nameSpan.value_or(syntax->span),
          "construction head '" + syntax->text +
              "' is not a finalized nominal type of this program",
          {}});
      result.constructions.push_back(std::move(expr));
      continue;
    }
    expr.target = target;

    // The parser guarantees one RHS per designator for well-formed
    // clauses; on parser-level recovery the two lists can diverge, and
    // the parser diagnostics already own that failure.
    if (syntax->initializers.size() != syntax->children.size()) {
      expr.diagnostics.push_back(SourceConstructionDiagnostic{
          SourceConstructionFailureKind::MalformedClauses,
          syntax->span,
          "construction initializer shape is malformed",
          {}});
      result.constructions.push_back(std::move(expr));
      continue;
    }

    bool valid = true;
    std::vector<bool> used(target->fields.size(), false);
    for (std::size_t clauseIndex = 0;
         clauseIndex < syntax->initializers.size(); ++clauseIndex) {
      const auto &designator = syntax->initializers[clauseIndex];
      const auto declarationIndex =
          declarationIndexOf(*target, designator.name);
      if (!declarationIndex.has_value()) {
        valid = false;
        expr.diagnostics.push_back(SourceConstructionDiagnostic{
            SourceConstructionFailureKind::UnknownField, designator.nameSpan,
            "unknown field '" + designator.name + "' in nominal type '" +
                target->name + "'",
            designator.name});
        continue;
      }
      if (used[*declarationIndex]) {
        valid = false;
        expr.diagnostics.push_back(SourceConstructionDiagnostic{
            SourceConstructionFailureKind::DuplicateField, designator.nameSpan,
            "field '" + designator.name + "' appears more than once",
            designator.name});
        continue;
      }
      used[*declarationIndex] = true;
      if (*declarationIndex != clauseIndex) {
        valid = false;
        expr.diagnostics.push_back(SourceConstructionDiagnostic{
            SourceConstructionFailureKind::OutOfOrderField,
            designator.nameSpan,
            "field '" + designator.name +
                "' is out of declaration order (initializers must be "
                "written in declaration order)",
            designator.name});
      }
      expr.clauses.push_back(SourceNominalConstructionClause{
          target->fields[*declarationIndex].id, designator.name,
          designator.nameSpan, clauseIndex});
    }
    for (std::size_t i = 0; i < target->fields.size(); ++i) {
      if (used[i])
        continue;
      valid = false;
      expr.diagnostics.push_back(SourceConstructionDiagnostic{
          SourceConstructionFailureKind::MissingField,
          target->fields[i].nameSpan,
          "field '" + target->fields[i].name + "' has no initializer",
          target->fields[i].name});
    }
    expr.valid = valid;
    result.constructions.push_back(std::move(expr));
  }

  // Zero-clause form: S() — semantic disambiguation (Syntax Gate
  // §16.3). Deterministic; no silent precedence.
  for (const auto *syntax : zeroClauseForms) {
    const auto head = resolveHead(*syntax, lexical, typeContext);
    if (head.callable && head.nominal != nullptr) {
      result.diagnostics.push_back(SourceConstructionDiagnostic{
          SourceConstructionFailureKind::AmbiguousHead,
          syntax->nameSpan.value_or(syntax->span),
          "name '" + syntax->text +
              "' resolves to both a callable and a nominal type; the "
              "zero-argument form is ambiguous",
          {}});
      result.ambiguousCalls.push_back(syntax);
      continue;
    }
    if (head.nominal == nullptr)
      continue; // not a construction; the ordinary call path owns it
    SourceNominalConstructionExpr expr;
    expr.syntax = syntax;
    expr.target = head.nominal;
    expr.zeroFieldForm = true;
    bool valid = true;
    for (const auto &field : head.nominal->fields) {
      valid = false;
      expr.diagnostics.push_back(SourceConstructionDiagnostic{
          SourceConstructionFailureKind::MissingField, field.nameSpan,
          "field '" + field.name +
              "' has no initializer (zero-clause construction requires a "
              "zero-field nominal)",
          field.name});
    }
    expr.valid = valid;
    result.constructions.push_back(std::move(expr));
  }

  return result;
}

} // namespace dualj::source
