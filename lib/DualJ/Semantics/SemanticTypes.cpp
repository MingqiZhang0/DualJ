#include "DualJ/Semantics/SemanticTypes.h"
#include "DualJ/Semantics/TypeUniverse.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <type_traits>

namespace dualj::semantics {
namespace {

// The single process-local uniqueness root for semantic identity
// domains. Its ONLY job is freshness: it never inspects source, policy,
// target, device, layout, or any semantic content, and its issued
// values never feed diagnostics, serialization, or any source-visible
// behavior. Zero is never published; exhaustion (2^64-1 universes in
// one process) is a compiler-internal infrastructure failure: abort,
// never wrap, never reuse.
//
// Translation-unit private by design: ordinary compiler code cannot
// mint a raw domain value, and only the TypeUniverse constructor (the
// sole TypeUniverseId friend) turns one into an identity.
[[nodiscard]] std::uint64_t freshTypeUniverseDomainValue() {
  static std::atomic<std::uint64_t> next{1};
  const auto claimed =
      identity_detail::tryClaimTypeUniverseDomainValue(next);
  if (!claimed.has_value())
    std::abort();
  return *claimed;
}

} // namespace

TypeUniverse::TypeUniverse()
    : identity_(TypeUniverseId{freshTypeUniverseDomainValue()}) {}

static_assert(!std::is_same_v<BindingId, ValueInstanceId>);
static_assert(!std::is_same_v<ValueInstanceId, StorageObjectId>);
static_assert(!std::is_same_v<StorageObjectId, CleanupScopeId>);
static_assert(!std::is_same_v<CleanupScopeId, StagingId>);

// Nominal type identities are distinct strong-ID families. They share no
// tag with any value/binding/storage identity or with the identity-domain
// family, so they can never compare or convert across families even when
// numeric payloads coincide.
static_assert(!std::is_same_v<TypeDeclarationId, NominalTypeInstanceId>);
static_assert(!std::is_same_v<TypeDeclarationId, BindingId>);
static_assert(!std::is_same_v<TypeDeclarationId, ValueInstanceId>);
static_assert(!std::is_same_v<TypeDeclarationId, StorageObjectId>);
static_assert(!std::is_same_v<TypeDeclarationId, CleanupScopeId>);
static_assert(!std::is_same_v<TypeDeclarationId, StagingId>);
static_assert(!std::is_same_v<NominalTypeInstanceId, BindingId>);
static_assert(!std::is_same_v<NominalTypeInstanceId, ValueInstanceId>);
static_assert(!std::is_same_v<NominalTypeInstanceId, StorageObjectId>);
static_assert(!std::is_same_v<NominalTypeInstanceId, CleanupScopeId>);
static_assert(!std::is_same_v<NominalTypeInstanceId, StagingId>);

// The identity domain is its own family, disjoint from every value,
// binding, storage, and nominal identity family.
static_assert(!std::is_same_v<TypeUniverseId, BindingId>);
static_assert(!std::is_same_v<TypeUniverseId, ValueInstanceId>);
static_assert(!std::is_same_v<TypeUniverseId, StorageObjectId>);
static_assert(!std::is_same_v<TypeUniverseId, TypeDeclarationId>);
static_assert(!std::is_same_v<TypeUniverseId, NominalTypeInstanceId>);

// No implicit construction from raw integers or across ID families.
static_assert(!std::is_convertible_v<std::uint64_t, TypeUniverseId>);
static_assert(!std::is_constructible_v<TypeUniverseId, std::uint64_t>);
static_assert(!std::is_default_constructible_v<TypeUniverseId>);
static_assert(!std::is_convertible_v<std::uint64_t, TypeDeclarationId>);
static_assert(!std::is_convertible_v<std::uint64_t, NominalTypeInstanceId>);
static_assert(!std::is_constructible_v<TypeDeclarationId, std::uint64_t>);
static_assert(
    !std::is_constructible_v<NominalTypeInstanceId, std::uint64_t>);
static_assert(!std::is_constructible_v<TypeDeclarationId, TypeUniverseId>);
static_assert(
    !std::is_constructible_v<NominalTypeInstanceId, TypeUniverseId>);
// Local nominal identities are not forgeable from an observed
// (domain, local) pair: the two-argument constructor is closed to
// ordinary code (TypeUniverse is the sole production mint).
static_assert(!std::is_constructible_v<TypeDeclarationId, TypeUniverseId,
                                       std::uint64_t>);
static_assert(!std::is_constructible_v<NominalTypeInstanceId,
                                       TypeUniverseId, std::uint64_t>);
static_assert(!std::is_convertible_v<BindingId, TypeDeclarationId>);
static_assert(!std::is_convertible_v<ValueInstanceId, TypeDeclarationId>);
static_assert(!std::is_convertible_v<StorageObjectId, TypeDeclarationId>);
static_assert(!std::is_convertible_v<TypeDeclarationId, NominalTypeInstanceId>);
static_assert(!std::is_convertible_v<NominalTypeInstanceId, TypeDeclarationId>);

// SemanticType widens implicitly from BuiltinTypeKind (total, safe), but
// never degrades back implicitly: builtin projection is explicit and
// failable via SemanticType::asBuiltin().
static_assert(std::is_convertible_v<BuiltinTypeKind, SemanticType>);
static_assert(!std::is_convertible_v<SemanticType, BuiltinTypeKind>);
static_assert(!std::is_convertible_v<NominalTypeInstanceId, SemanticType>);
static_assert(!std::is_convertible_v<TypeDeclarationId, SemanticType>);

// FieldId is its own identity family, disjoint from every nominal/value
// identity family. Its construction requires the owning TypeDeclarationId
// and a FieldOrdinal; a raw integer can never silently become a field
// identity (FieldOrdinal construction is explicit).
static_assert(!std::is_same_v<FieldId, TypeDeclarationId>);
static_assert(!std::is_same_v<FieldId, NominalTypeInstanceId>);
static_assert(!std::is_same_v<FieldId, BindingId>);
static_assert(!std::is_same_v<FieldId, ValueInstanceId>);
static_assert(!std::is_constructible_v<FieldId, TypeDeclarationId>);
static_assert(!std::is_constructible_v<FieldId, std::uint32_t>);
static_assert(!std::is_convertible_v<TypeDeclarationId, FieldId>);

// FieldOrdinal is its own value family over the schema index domain:
// distinct from std::size_t as a C++ type, never implicitly constructed
// from a raw index (construction is explicit), and explicitly
// constructible from every std::size_t schema index (lossless domain).
static_assert(!std::is_same_v<FieldOrdinal, std::size_t>);
static_assert(!std::is_convertible_v<std::size_t, FieldOrdinal>);
static_assert(std::is_constructible_v<FieldOrdinal, std::size_t>);

} // namespace dualj::semantics
