#ifndef DUALJ_SEMANTICS_PLACE_H
#define DUALJ_SEMANTICS_PLACE_H

#include "DualJ/Semantics/SemanticTypes.h"

#include <cstddef>
#include <initializer_list>
#include <utility>
#include <vector>

namespace dualj::semantics {

// FieldPath is a resolved logical projection route: an immutable sequence
// of FieldIds from a logical root to a projected field.
//
// It carries no source spelling, no ownership, no lifetime, no
// dependency, no storage, and no physical address -- it only describes
// the route. It is a plain structural value: equality is segment-wise
// equality. It is not interned and has no global registry.
class FieldPath {
public:
  FieldPath() = default;

  explicit FieldPath(std::vector<FieldId> segments)
      : segments_(std::move(segments)) {}

  [[nodiscard]] static FieldPath of(std::initializer_list<FieldId> segments) {
    return FieldPath(std::vector<FieldId>(segments));
  }

  [[nodiscard]] bool empty() const { return segments_.empty(); }
  [[nodiscard]] std::size_t size() const { return segments_.size(); }

  [[nodiscard]] const FieldId& operator[](std::size_t index) const {
    return segments_[index];
  }

  [[nodiscard]] const std::vector<FieldId>& segments() const {
    return segments_;
  }

  [[nodiscard]] auto begin() const { return segments_.begin(); }
  [[nodiscard]] auto end() const { return segments_.end(); }

  // Logical path extension: appends one segment and returns the extended
  // path. A pure value operation; it does NOT claim the projection is
  // legal. Legality is decided by the semantic projection validator.
  [[nodiscard]] FieldPath extended(FieldId segment) const {
    FieldPath extendedPath = *this;
    extendedPath.segments_.push_back(segment);
    return extendedPath;
  }

  friend bool operator==(const FieldPath&, const FieldPath&) = default;

private:
  std::vector<FieldId> segments_;
};

// PlaceRootKind enumerates the logical root kinds a Place can be rooted
// at. v0 carries exactly one kind -- a source binding -- so that a Place
// can never collapse back into a BindingId. Future root kinds (temporary,
// parameter/result staging, ...) extend the kind set without changing
// FieldId, FieldPath, or the Place law.
enum class PlaceRootKind : std::uint8_t { Binding };

// PlaceRoot is the logical root of a Place. It is a distinct C++ type
// from BindingId: a Place is a locator, a BindingId is a binding identity.
// There is deliberately no implicit BindingId -> PlaceRoot conversion.
class PlaceRoot {
public:
  [[nodiscard]] static constexpr PlaceRoot binding(BindingId binding) {
    return PlaceRoot{PlaceRootKind::Binding, binding};
  }

  [[nodiscard]] constexpr PlaceRootKind kind() const { return kind_; }
  [[nodiscard]] constexpr BindingId asBinding() const { return binding_; }

  friend constexpr bool operator==(PlaceRoot, PlaceRoot) = default;

private:
  constexpr PlaceRoot(PlaceRootKind kind, BindingId binding)
      : kind_(kind), binding_(binding) {}

  PlaceRootKind kind_;
  BindingId binding_;
};

// Place is a logical locator: a PlaceRoot plus a FieldPath. It is
// ephemeral and reacquirable (the same (root, path) pair re-derives the
// same locator at any point); it is NOT a permanent object identity and
// is NOT globally interned.
//
// Place locator equality means: same PlaceRoot AND structurally equal
// FieldPath. It does NOT mean same ValueInstance, same storage, same
// lifetime origin, same child value, or same physical address.
//
// Place carries no projected-type cache, no source span, no capability,
// no ownership, no lifetime, no dependency, no storage, no address, no
// offset, and no cleanup. The projected semantic type is computed by the
// owning SourceProgramTypeContext projection validator, never stored here.
class Place {
public:
  Place(PlaceRoot root, FieldPath path)
      : root_(root), path_(std::move(path)) {}

  [[nodiscard]] static Place bindingRoot(BindingId binding) {
    return Place{PlaceRoot::binding(binding), FieldPath{}};
  }

  [[nodiscard]] const PlaceRoot& root() const { return root_; }
  [[nodiscard]] const FieldPath& path() const { return path_; }

  [[nodiscard]] bool isRoot() const { return path_.empty(); }

  // Logical path extension only; it does NOT assert projection legality.
  [[nodiscard]] Place extended(FieldId segment) const {
    return Place{root_, path_.extended(segment)};
  }

  friend bool operator==(const Place&, const Place&) = default;

private:
  PlaceRoot root_;
  FieldPath path_;
};

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_PLACE_H
