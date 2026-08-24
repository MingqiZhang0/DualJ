#ifndef DUALJ_SOURCE_STRUCTUREDCONTROLASSIGNMENTSUMMARY_H
#define DUALJ_SOURCE_STRUCTUREDCONTROLASSIGNMENTSUMMARY_H

#include <cstddef>
#include <utility>
#include <vector>

#include "DualJ/Semantics/SemanticTypes.h"
#include "DualJ/Source/SourceLexicalResolution.h"
#include "DualJ/Source/SourceSyntax.h"

namespace dualj::source::detail {

// Immutable, per-function facts for the existing structured-control
// assignment predicate. The syntax tree and lexical result are frozen before
// construction; queries therefore need neither syntax traversal nor lexical
// lookup.
class StructuredControlAssignmentSummary {
public:
  StructuredControlAssignmentSummary() = default;

  [[nodiscard]] static StructuredControlAssignmentSummary
  build(const SourceSyntaxNode &function,
        const SourceLexicalResolutionResult &lexical);

  [[nodiscard]] bool
  bindingAssignedBefore(semantics::BindingId binding,
                        SourcePosition use) const;

  [[nodiscard]] bool containsStructuredControl() const {
    return containsStructuredControl_;
  }

  [[nodiscard]] std::size_t factCount() const { return entries_.size(); }

private:
  struct Entry {
    semantics::BindingId binding;
    std::size_t earliestBeginOffset;
  };

  StructuredControlAssignmentSummary(std::vector<Entry> entries,
                                     bool containsStructuredControl)
      : entries_(std::move(entries)),
        containsStructuredControl_(containsStructuredControl) {}

  std::vector<Entry> entries_;
  bool containsStructuredControl_ = false;
};

} // namespace dualj::source::detail

#endif // DUALJ_SOURCE_STRUCTUREDCONTROLASSIGNMENTSUMMARY_H
