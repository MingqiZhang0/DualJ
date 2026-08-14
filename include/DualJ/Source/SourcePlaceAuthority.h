#ifndef DUALJ_SOURCE_SOURCEPLACEAUTHORITY_H
#define DUALJ_SOURCE_SOURCEPLACEAUTHORITY_H

#include "DualJ/Semantics/Place.h"
#include "DualJ/Semantics/PlaceAuthority.h"
#include "DualJ/Semantics/PublicContract.h"
#include "DualJ/Source/SourceControlFlowAnalysis.h"
#include "DualJ/Source/SourceProgramTypeContext.h"

#include <optional>
#include <type_traits>
#include <variant>

namespace dualj::source {

// ---------------------------------------------------------------------
// Positive root provenance evidence.
//
// Provenance is positively discriminated: a root authority request must
// carry EXACTLY ONE of the two evidence forms below, explicitly
// constructed. The absence of provenance evidence is representable ONLY
// as the variant's default std::monostate state (Unresolved), which
// derives NO authority -- it can never silently mean "local".
//
//   SourceLocalRootProvenance
//       positive evidence that the root binding's current value is
//       locally owned (local declaration value, or a parameter whose
//       carrier has been provably rebound to a local-owned value).
//
//   SourceCallerRetainedProvenance
//       positive evidence that the root binding is a caller-retained
//       parameter; its AccessPermission is a REQUIRED constructor
//       argument -- caller-retained evidence cannot be constructed
//       without explicit access evidence (it is not default
//       constructible).
//
// No contradictory state is representable (there is no aggregate with
// both a local flag and an optional access field), and there is no
// detached RootRole enum duplicating these authorities.
struct SourceLocalRootProvenance {};

struct SourceCallerRetainedProvenance {
  explicit constexpr SourceCallerRetainedProvenance(
      semantics::AccessPermission access) noexcept
      : access_(access) {}

  [[nodiscard]] constexpr semantics::AccessPermission access() const {
    return access_;
  }

  friend constexpr bool operator==(SourceCallerRetainedProvenance,
                                   SourceCallerRetainedProvenance) = default;

private:
  semantics::AccessPermission access_;
};

// Alternative #0 is std::monostate: SourceRootProvenance{} is the
// UNRESOLVED state (missing evidence), not Local. Missing provenance
// therefore fails closed to nullopt instead of silently granting the
// local role.
using SourceRootProvenance =
    std::variant<std::monostate, SourceLocalRootProvenance,
                 SourceCallerRetainedProvenance>;

// Root authority ceiling (L2) derived from ONE authoritative binding-flow
// fact (which canonically couples BindingId, SemanticType, and the
// ownership attachment) plus positively discriminated provenance.
// Fail-closed (nullopt) when provenance is unresolved (monostate) or no
// known role matches; never a permissive default.
//
//   - Unresolved (std::monostate):
//       nullopt -- missing evidence grants nothing.
//   - CallerRetained(access):
//       Read = true, Mutate = (access == Mutate),
//       Replace = true (callee-local rebinding of the parameter Binding;
//         it never mutates the caller-retained V),
//       MoveOut = false (caller retains ownership).
//   - Local + ownership Owned or NotApplicable:
//       Read = Mutate = Replace = MoveOut = true.
//       (NotApplicable only says the cleanup dimension does not apply to
//       the value's type; it does not restrict the access role. Local
//       mutation authority needs no callable Mutate grant.)
//   - Local + ownership Borrowed:
//       Read = true, Mutate = false (no authority over someone else's
//       value), Replace = true (local rebinding), MoveOut = false.
//   - Local + ownership MaybeOwned:
//       ownership responsibility is conditional: prior legal Read is
//       preserved; Mutate/Replace fail closed; MoveOut stays false until
//       uniform ownership authority is proven.
//
// Ownership attachment is NOT a permission lattice: it is consulted only
// inside the positively established Local branch, never to invent or
// erase provenance.
[[nodiscard]] inline std::optional<semantics::PlaceAuthority>
deriveRootPlaceAuthority(const SourceBindingFlowFact& bindingFact,
                         const SourceRootProvenance& provenance) {
  using semantics::AccessPermission;
  using semantics::PlaceAuthority;

  return std::visit(
      [&bindingFact](const auto& evidence)
          -> std::optional<PlaceAuthority> {
        using Evidence = std::decay_t<decltype(evidence)>;

        if constexpr (std::is_same_v<Evidence, std::monostate>) {
          return std::nullopt; // unresolved provenance: no authority
        } else if constexpr (std::is_same_v<
                                 Evidence,
                                 SourceCallerRetainedProvenance>) {
          const bool mutate =
              evidence.access() == AccessPermission::Mutate;
          return PlaceAuthority{true, mutate, true, false};
        } else {
          // Positive Local evidence: ownership attachment refines the
          // local role; it never substitutes for provenance.
          switch (bindingFact.ownership) {
          case SourceOwnershipFlowState::Owned:
          case SourceOwnershipFlowState::NotApplicable:
            return PlaceAuthority{true, true, true, true};
          case SourceOwnershipFlowState::Borrowed:
            return PlaceAuthority{true, false, true, false};
          case SourceOwnershipFlowState::MaybeOwned:
            return PlaceAuthority{true, false, false, false};
          }
          return std::nullopt; // unknown ownership attachment: no authority
        }
      },
      provenance);
}

// Full place authority ceiling (L2). The root evidence is ONE
// authoritative SourceBindingFlowFact: the BindingId, the root
// SemanticType, and the ownership attachment all come from the same
// canonical fact lineage. There is NO detached caller-supplied rootType:
// the FieldPath is validated against bindingFact.core.type, so an
// unrelated nominal type/path pair can never be attached to this
// binding.
//
//   - facts/evidence for Binding B + Place root Binding A -> nullopt
//   - empty path: root authority unchanged (identity projection; it does
//     not certify context membership of the root type -- root validity
//     is established by the authoritative root evidence itself)
//   - non-empty path: validated through the frozen Phase 3A
//     SourceProgramTypeContext::projectType against the authoritative
//     binding type, then projectFieldAuthority folded once per segment
//   - invalid path (wrong owner / bogus ordinal / builtin continuation /
//     foreign nominal) -> nullopt
[[nodiscard]] inline std::optional<semantics::PlaceAuthority>
derivePlaceAuthority(const semantics::Place& place,
                     const SourceBindingFlowFact& bindingFact,
                     const SourceRootProvenance& provenance,
                     const SourceProgramTypeContext& typeContext) {
  using semantics::PlaceRootKind;

  if (place.root().kind() != PlaceRootKind::Binding)
    return std::nullopt; // v0: only Binding roots are supported
  if (bindingFact.core.binding != place.root().asBinding())
    return std::nullopt; // evidence for a different binding grants nothing

  auto authority = deriveRootPlaceAuthority(bindingFact, provenance);
  if (!authority.has_value())
    return std::nullopt;

  if (place.path().empty())
    return authority;

  // Canonical Phase 3A validation of the full projection route, using
  // the authoritative type carried by the binding evidence.
  if (!typeContext.projectType(bindingFact.core.type, place.path())
           .has_value())
    return std::nullopt;

  // Fold the frozen transform once per validated segment.
  for (std::size_t segment = 0; segment < place.path().size(); ++segment)
    authority = semantics::projectFieldAuthority(*authority);
  return authority;
}

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCEPLACEAUTHORITY_H
