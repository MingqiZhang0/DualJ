#include "DualJ/Source/StructuredControlAssignmentSummary.h"

#include <algorithm>
#include <utility>

namespace dualj::source::detail {
namespace {

struct Candidate {
  semantics::BindingId binding;
  std::size_t beginOffset;
};

[[nodiscard]] bool isStructuredControl(SourceSyntaxKind kind) {
  return kind == SourceSyntaxKind::If || kind == SourceSyntaxKind::For ||
         kind == SourceSyntaxKind::While ||
         kind == SourceSyntaxKind::ResultHandler;
}

[[nodiscard]] bool isEligibleAssignment(SourceSyntaxKind kind) {
  return kind == SourceSyntaxKind::Assignment ||
         kind == SourceSyntaxKind::CompoundAssignment ||
         kind == SourceSyntaxKind::IncrementStatement;
}

void collectCandidates(const SourceSyntaxNode &node, bool insideControl,
                       const SourceLexicalResolutionResult &lexical,
                       std::vector<Candidate> &candidates,
                       bool &containsStructuredControl) {
  // Match the old predicate exactly: the current node is classified using the
  // incoming state. A control node makes only its descendants be "inside".
  if (insideControl && isEligibleAssignment(node.kind)) {
    const auto *target = lexical.findResolution(
        node.nameSpan.value_or(node.span),
        SourceLexicalUseKind::AssignmentTarget);
    if (target != nullptr && target->binding.has_value())
      candidates.push_back(Candidate{*target->binding, node.span.begin.offset});
  }

  const bool currentIsControl = isStructuredControl(node.kind);
  containsStructuredControl = containsStructuredControl || currentIsControl;
  const bool childInside = insideControl || currentIsControl;
  for (const auto &child : node.children)
    collectCandidates(*child, childInside, lexical, candidates,
                      containsStructuredControl);
}

} // namespace

StructuredControlAssignmentSummary
StructuredControlAssignmentSummary::build(
    const SourceSyntaxNode &function,
    const SourceLexicalResolutionResult &lexical) {
  std::vector<Candidate> candidates;
  bool containsStructuredControl = false;
  collectCandidates(function, false, lexical, candidates,
                    containsStructuredControl);

  std::sort(candidates.begin(), candidates.end(),
            [](const Candidate &lhs, const Candidate &rhs) {
              if (lhs.binding != rhs.binding)
                return lhs.binding < rhs.binding;
              return lhs.beginOffset < rhs.beginOffset;
            });

  std::size_t uniqueBindings = 0;
  for (std::size_t index = 0; index < candidates.size(); ++index)
    if (index == 0 ||
        candidates[index - 1].binding != candidates[index].binding)
      ++uniqueBindings;

  std::vector<Entry> entries;
  entries.reserve(uniqueBindings);
  for (const auto &candidate : candidates)
    if (entries.empty() || entries.back().binding != candidate.binding)
      entries.push_back(Entry{candidate.binding, candidate.beginOffset});
  return StructuredControlAssignmentSummary{std::move(entries),
                                             containsStructuredControl};
}

bool StructuredControlAssignmentSummary::bindingAssignedBefore(
    semantics::BindingId binding, SourcePosition use) const {
  const auto found = std::lower_bound(
      entries_.begin(), entries_.end(), binding,
      [](const Entry &entry, semantics::BindingId key) {
        return entry.binding < key;
      });
  return found != entries_.end() && found->binding == binding &&
         found->earliestBeginOffset < use.offset;
}

} // namespace dualj::source::detail
