#ifndef DUALJ_SEMANTICS_PLACEAUTHORITY_H
#define DUALJ_SEMANTICS_PLACEAUTHORITY_H

namespace dualj::semantics {

// PlaceAuthority is the L2 structural authority ceiling of one logical
// Place: which of the four orthogonal place operations (Read / Mutate /
// Replace / MoveOut) the place's semantic authority could in principle
// support, derived from authoritative root facts and the frozen field
// projection law.
//
// It is NOT current operation legality (L3): initialization/availability,
// use-after-move, borrows, cleanup responsibility, and type-specific
// operation laws are validated separately at operation time. It is never
// stored inside a Place, and it carries no dynamic state.
//
// The four axes are independent semantic operations, not an ordered
// hierarchy, not a bitmask, and not a permission lattice: no ordering,
// subset, meet/join, or arithmetic operators are defined.
//
// Mutate means: authority to modify the caller-visible logical state of
// the SAME logical ValueInstance. It does NOT mean physical in-place,
// same address, same allocation, same StorageObject, ContentOnly,
// Exclusive, or NoAlias; shape/storage changes additionally require the
// separate ShapePermission / StoragePermission axes.
//
// A PlaceAuthority carries no layout, offset, ABI, MLIR/LLVM, policy,
// device, or topology data.
struct PlaceAuthority {
  bool read;
  bool mutate;
  bool replace;
  bool moveOut;

  friend constexpr bool operator==(PlaceAuthority,
                                   PlaceAuthority) = default;
};

// The frozen v0 field projection transform: the authority ceiling of a
// field place is derived from the authority ceiling of its parent place
// by exactly:
//
//   read'    = parent.read
//   mutate'  = parent.mutate
//   replace' = parent.mutate      // field replacement modifies the
//                                 // aggregate value, so it requires
//                                 // parent MUTATE -- never parent Replace
//   moveOut' = false              // v0 field MoveOut firewall
//
// Pure and total: it inspects no FieldId, no type, no AssignmentMode,
// no layout, no storage, and no policy. Field validity is the caller's
// precondition (the Source adapter validates the full path through the
// frozen projection validator before folding).
[[nodiscard]] constexpr PlaceAuthority
projectFieldAuthority(PlaceAuthority parent) {
  return PlaceAuthority{parent.read, parent.mutate, parent.mutate, false};
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_PLACEAUTHORITY_H
