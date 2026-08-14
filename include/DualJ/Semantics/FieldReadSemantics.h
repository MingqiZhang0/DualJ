#ifndef DUALJ_SEMANTICS_FIELDREADSEMANTICS_H
#define DUALJ_SEMANTICS_FIELDREADSEMANTICS_H

#include "DualJ/Semantics/PlaceAuthority.h"
#include "DualJ/Semantics/SemanticTypes.h"

#include <cstdint>
#include <optional>

namespace dualj::semantics {

// How a legal field Read may be realized.
//
//   OwnedCopyExtraction
//       the read may be realized as an OWNED result: a fresh Copy
//       ValueInstance of the field value, leaving the source child
//       value unchanged. This is exactly the existing Copy kernel law
//       (copyAssignIntoUninitialized: source untouched, fresh
//       caller-minted identity) applied to a field terminal whose type
//       is Copy-semantic.
//
//   BorrowedObservation
//       the read may ONLY be realized as a non-owning observation of
//       the SAME logical child value: no fresh identity is minted, no
//       ownership is transferred, no cleanup obligation is created or
//       moved. This is the only realization available for a
//       Move-semantic field terminal: owned extraction would be a
//       field MoveOut, which the frozen v0 firewall forbids
//       (moveOut' = false for every non-empty FieldPath).
//
// There is deliberately NO MoveOut/consume realization: a field read
// can never extract ownership out of an aggregate.
enum class FieldReadRealization : std::uint8_t {
  OwnedCopyExtraction,
  BorrowedObservation,
};

// The semantic classification of reading one field place. It is a pure
// classification, not an execution: no ValueInstanceId is minted, no
// registry is mutated, no observation record is created, and no L3
// legality (availability, moved-from, borrow conflicts) is decided
// here -- root availability remains with the existing whole-binding
// kernels.
//
// The struct carries no MoveOut capability, no mutation or replacement
// authority, no offset/ABI/MLIR/LLVM/layout/storage/policy data. The
// child value is conceptual `Field(parentV, FieldId)`; resolving that
// identity is the aggregate ownership phase, not this one.
struct FieldReadSemantics {
  FieldReadRealization realization;
  TypeSemantics fieldType;

  // Owned extraction is available iff the realization is
  // OwnedCopyExtraction. There is no other owned form.
  [[nodiscard]] constexpr bool ownedExtractionAvailable() const {
    return realization == FieldReadRealization::OwnedCopyExtraction;
  }

  friend constexpr bool operator==(FieldReadSemantics,
                                   FieldReadSemantics) = default;
};

// The frozen v0 field read law:
//
//   - authority.read == false            -> nullopt (fail closed)
//   - authority.moveOut == true          -> nullopt (not a legal field
//     place authority; the frozen projection can never produce one)
//   - field type AssignmentMode == Copy  -> OwnedCopyExtraction
//   - field type AssignmentMode == Move  -> BorrowedObservation
//
// Mutate/Replace authority is irrelevant to a read and is not
// consulted. AssignmentMode is TYPE semantics; Place MoveOut is
// AUTHORITY semantics; the two are never merged.
[[nodiscard]] constexpr std::optional<FieldReadSemantics>
classifyFieldRead(PlaceAuthority authority, TypeSemantics fieldType) {
  if (!authority.read)
    return std::nullopt;
  if (authority.moveOut)
    return std::nullopt; // impossible for a validated field place
  if (fieldType.assignmentMode == AssignmentMode::Copy)
    return FieldReadSemantics{FieldReadRealization::OwnedCopyExtraction,
                              fieldType};
  return FieldReadSemantics{FieldReadRealization::BorrowedObservation,
                            fieldType};
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_FIELDREADSEMANTICS_H
