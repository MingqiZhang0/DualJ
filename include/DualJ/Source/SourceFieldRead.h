#ifndef DUALJ_SOURCE_SOURCEFIELDREAD_H
#define DUALJ_SOURCE_SOURCEFIELDREAD_H

#include "DualJ/Semantics/FieldReadSemantics.h"
#include "DualJ/Semantics/Place.h"
#include "DualJ/Semantics/PlaceAuthority.h"
#include "DualJ/Semantics/SemanticTypes.h"
#include "DualJ/Source/SourceControlFlowAnalysis.h"
#include "DualJ/Source/SourcePlaceAuthority.h"
#include "DualJ/Source/SourceProgramTypeContext.h"

#include <optional>

namespace dualj::source {

// The full source-level classification of reading one field place:
// the derived L2 authority ceiling, the resolved terminal field type,
// and the pure field-read semantics. All three are derived from the
// same canonical inputs (place + authoritative binding-flow fact +
// provenance + program type context); there is no detached type,
// offset, or layout input.
struct SourceFieldReadSemantics {
  semantics::PlaceAuthority authority;
  semantics::SemanticType fieldType;
  semantics::FieldReadSemantics read;

  friend bool operator==(const SourceFieldReadSemantics&,
                         const SourceFieldReadSemantics&) = default;
};

// Derive the field-read semantics of a field place. Fail-closed
// (std::nullopt) on every defect:
//
//   - empty FieldPath (a root read is NOT a field read; whole-binding
//     reads belong to the existing binding kernels)
//   - any authority failure (unresolved provenance, mismatched
//     binding, non-Binding root, unknown ownership attachment)
//   - any path invalidity (wrong owner, bogus ordinal, builtin
//     continuation, foreign nominal) via the frozen Phase 3A validator
//   - unresolvable terminal field type semantics (unknown/foreign/
//     unfinalized nominal; never a guessed Copy)
//   - read authority absent or an impossible moveOut field authority
//     (pure classification gate)
//
// This function mints no ValueInstanceId, mutates no registry, and
// performs no L3 availability/moved-from/borrow check: those remain
// with the existing whole-binding kernels at operation time.
[[nodiscard]] inline std::optional<SourceFieldReadSemantics>
deriveFieldReadSemantics(const semantics::Place& place,
                         const SourceBindingFlowFact& bindingFact,
                         const SourceRootProvenance& provenance,
                         const SourceProgramTypeContext& typeContext) {
  if (place.path().empty())
    return std::nullopt; // a root read is not a field read

  const auto authority =
      derivePlaceAuthority(place, bindingFact, provenance, typeContext);
  if (!authority.has_value())
    return std::nullopt;

  // The path is already validated by derivePlaceAuthority; resolve the
  // terminal field type against the SAME authoritative binding type.
  const auto fieldType =
      typeContext.projectType(bindingFact.core.type, place.path());
  if (!fieldType.has_value())
    return std::nullopt;

  // Unified fail-closed type semantics: builtin intrinsically, nominal
  // through the finalized universe. Never a guessed Copy.
  const auto fieldTypeSemantics = typeContext.typeSemantics(*fieldType);
  if (!fieldTypeSemantics.has_value())
    return std::nullopt;

  auto read =
      semantics::classifyFieldRead(*authority, *fieldTypeSemantics);
  if (!read.has_value())
    return std::nullopt;

  return SourceFieldReadSemantics{*authority, *fieldType, *read};
}

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCEFIELDREAD_H
