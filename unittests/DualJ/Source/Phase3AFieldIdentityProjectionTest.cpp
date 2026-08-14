// DualJ Struct Production Phase 3A — FieldId / FieldPath / Place skeleton
// and pure semantic projection validation tests.
//
// This slice establishes declaration-scoped field identity (FieldId), the
// logical projection route (FieldPath), the logical locator skeleton
// (PlaceRoot + Place), and fail-closed pure semantic projection. It
// deliberately exercises no capability algebra, no field read, no
// aggregate ownership, no construction, no replacement, and no callable
// field boundary.

#include "DualJ/Semantics/Place.h"
#include "DualJ/Source/SourceProgramTypeContext.h"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <source_location>
#include <string_view>
#include <type_traits>
#include <utility>

using namespace dualj::semantics;
using namespace dualj::source;

// ---------------------------------------------------------------------
// Compile-time family firewall (T06 / T28): FieldId and Place are their
// own families; no implicit collapse into nominal/value identity or into
// raw integers.
// ---------------------------------------------------------------------
static_assert(!std::is_same_v<FieldId, TypeDeclarationId>);
static_assert(!std::is_same_v<FieldId, NominalTypeInstanceId>);
static_assert(!std::is_same_v<FieldId, BindingId>);
static_assert(!std::is_same_v<FieldId, ValueInstanceId>);
static_assert(!std::is_same_v<FieldOrdinal, std::uint32_t>);
static_assert(!std::is_same_v<FieldOrdinal, std::size_t>);
static_assert(!std::is_convertible_v<std::uint32_t, FieldOrdinal>);
static_assert(!std::is_convertible_v<std::size_t, FieldOrdinal>);
static_assert(std::is_constructible_v<FieldOrdinal, std::size_t>);
static_assert(!std::is_constructible_v<FieldId, std::uint32_t>);
static_assert(!std::is_constructible_v<FieldId, TypeDeclarationId>);
static_assert(!std::is_constructible_v<FieldId, TypeDeclarationId,
                                       std::uint32_t>);
static_assert(std::is_constructible_v<FieldId, TypeDeclarationId,
                                      FieldOrdinal>);

// T-R1: FieldOrdinal::value() returns std::size_t -- the exact schema
// index domain, so no schema index can narrow on the way into an ordinal.
static_assert(
    std::is_same_v<decltype(std::declval<const FieldOrdinal&>().value()),
                   std::size_t>);

// T-R2: the maximum std::size_t schema index round-trips through
// FieldOrdinal losslessly (no narrowing representation). Deliberately no
// platform width assertion: the invariant is "same representational
// domain as schema indexing", whatever std::size_t is here.
constexpr FieldOrdinal kMaxOrdinal{std::numeric_limits<std::size_t>::max()};
static_assert(kMaxOrdinal.value() ==
              std::numeric_limits<std::size_t>::max());
static_assert(!std::is_same_v<PlaceRoot, BindingId>);
static_assert(!std::is_same_v<Place, BindingId>);
static_assert(!std::is_convertible_v<BindingId, PlaceRoot>);
static_assert(!std::is_convertible_v<BindingId, Place>);

namespace {

int assertionCount = 0;
int failureCount = 0;

[[nodiscard]] bool
expect(bool condition,
       std::source_location location =
           std::source_location::current()) {
  ++assertionCount;
  if (!condition) {
    ++failureCount;
    std::cerr << "failed phase3a assertion at " << location.line() << "\n";
  }
  return condition;
}

// The primary fixture: four declarations covering owner distinction,
// structurally identical schemas, nested projection, and a by-value
// nominal field.
[[nodiscard]] std::unique_ptr<SourceProgramTypeContext> formedContext() {
  const auto parsed = parseDualJSource(R"duj(struct A
  x: Float64
  y: Int64
end

struct A2
  x: Float64
  y: Int64
end

struct B
  x: Float64
end

struct Outer
  a: A
end
)duj");
  auto context = std::make_unique<SourceProgramTypeContext>();
  context->formNominalTypes(parsed);
  return context;
}

[[nodiscard]] const SourceNominalTypeDescriptor*
decl(const SourceProgramTypeContext& context, std::string_view name) {
  return context.findNominalType(name);
}

// T01/T03: same spelling/type/ordinal across different owners is distinct.
bool fieldOwnerDistinction() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());

  const auto* a = decl(*context, "A");
  const auto* b = decl(*context, "B");
  const auto* a2 = decl(*context, "A2");
  ok &= expect(a != nullptr && b != nullptr && a2 != nullptr);

  const FieldId ax = a->fields[0].id;   // A.x
  const FieldId bx = b->fields[0].id;   // B.x
  const FieldId a2x = a2->fields[0].id; // A2.x

  ok &= expect(ax.ordinal().value() == 0);
  ok &= expect(bx.ordinal().value() == 0);
  ok &= expect(a2x.ordinal().value() == 0);
  ok &= expect(ax.owner() == a->declaration);

  // Same spelling, same semantic type, same ordinal — but distinct owners.
  ok &= expect(ax != bx);
  ok &= expect(ax != a2x);
  // Structurally identical declarations (A vs A2) still distinct fields.
  ok &= expect(bx != a2x);
  return ok;
}

// T02: same owner, different fields are distinct.
bool sameOwnerDifferentFields() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);
  ok &= expect(a->fields.size() == 2);
  ok &= expect(a->fields[0].id != a->fields[1].id);
  ok &= expect(a->fields[0].id.owner() == a->fields[1].id.owner());
  return ok;
}

// T05: local ordinal corresponds to semantic declaration order.
bool ordinalIsSemanticDeclarationOrder() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);
  ok &= expect(a->fields.size() == 2);
  ok &= expect(a->fields[0].name == "x" &&
               a->fields[0].id.ordinal().value() == 0);
  ok &= expect(a->fields[1].name == "y" &&
               a->fields[1].id.ordinal().value() == 1);
  return ok;
}

// T04/T07: repeated lookup of the same formed field yields the same
// canonical FieldId, and findField resolves it to the right schema.
bool fieldLookupIsCanonicalAndCorrect() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);
  const FieldId first = a->fields[0].id;
  const FieldId second = a->fields[0].id;
  ok &= expect(first == second);

  const auto* schema = context->findField(first);
  ok &= expect(schema != nullptr);
  if (schema != nullptr) {
    ok &= expect(schema->name == "x");
    ok &= expect(schema->type ==
                 SemanticType::builtin(BuiltinTypeKind::Float64));
  }
  return ok;
}

// T08: a FieldId minted by a different program context (foreign owner) is
// rejected by findField.
bool foreignOwnerFieldRejected() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());

  const auto parsedForeign =
      parseDualJSource(R"duj(struct B
  x: Float64
end
)duj");
  SourceProgramTypeContext foreign;
  foreign.formNominalTypes(parsedForeign);
  const auto* foreignB = foreign.findNominalType("B");
  ok &= expect(foreignB != nullptr);
  const FieldId foreignX = foreignB->fields[0].id;

  ok &= expect(context->findField(foreignX) == nullptr);
  return ok;
}

// T09: valid owner + out-of-range ordinal is rejected (fail-closed, no UB).
bool invalidOrdinalRejected() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);

  const FieldId outOfRange{a->declaration, FieldOrdinal{999}};
  ok &= expect(context->findField(outOfRange) == nullptr);

  const SemanticType typeA = SemanticType::nominal(a->instance);
  ok &= expect(!context
                    ->projectType(typeA,
                                  FieldPath::of({outOfRange}))
                    .has_value());
  return ok;
}

// T10/T11: an invalid (duplicate-field) declaration grants no usable field
// projection; its partially formed schema is not a phantom entry.
bool invalidDeclarationGrantsNoField() {
  const auto parsed = parseDualJSource(R"duj(struct Bad
  x: Float64
  x: Int64
end
)duj");
  SourceProgramTypeContext context;
  context.formNominalTypes(parsed);

  bool ok = expect(!context.nominalFormationSucceeded());
  const auto* bad = context.findNominalType("Bad");
  ok &= expect(bad != nullptr);
  if (bad != nullptr) {
    ok &= expect(bad->state == SourceNominalFormationState::Invalid);
    // Even though a first field was parsed, the invalid declaration grants
    // no usable field identity.
    const FieldId badX{bad->declaration, FieldOrdinal{0}};
    ok &= expect(context.findField(badX) == nullptr);
  }
  return ok;
}

// T12/T13/T14/T15/T17: FieldPath structural equality semantics.
bool fieldPathStructuralEquality() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  const auto* b = decl(*context, "B");
  ok &= expect(a != nullptr && b != nullptr);

  const FieldId ax = a->fields[0].id;
  const FieldId bx = b->fields[0].id;

  FieldPath empty;
  FieldPath emptyCopy = empty;
  ok &= expect(empty == emptyCopy);
  ok &= expect(empty.empty() && empty.size() == 0);

  const FieldPath p1 = FieldPath::of({ax});
  const FieldPath p2 = FieldPath::of({ax});
  ok &= expect(p1 == p2); // same segment sequence equal
  ok &= expect(p1 != empty); // different length unequal

  const FieldPath q = FieldPath::of({bx});
  ok &= expect(p1 != q); // same ordinal, different owner => unequal

  return ok;
}

// T16: append produces the expected structural path (and preserves the
// original via value semantics).
bool fieldPathAppend() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);

  const FieldId ax = a->fields[0].id;
  const FieldPath empty;
  const FieldPath one = empty.extended(ax);
  ok &= expect(empty.empty());
  ok &= expect(one.size() == 1 && one[0] == ax);
  ok &= expect(one.extended(ax).size() == 2);
  return ok;
}

// T18/T19: empty path returns the root type for builtin and nominal.
bool emptyPathIsIdentityProjection() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);

  const SemanticType floatType =
      SemanticType::builtin(BuiltinTypeKind::Float64);
  const SemanticType typeA = SemanticType::nominal(a->instance);

  ok &= expect(context->projectType(floatType, FieldPath{}) == floatType);
  ok &= expect(context->projectType(typeA, FieldPath{}) == typeA);
  return ok;
}

// T20/T23/T24: nested projection type transitions through finalized schema.
bool nestedProjectionTransitionsType() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  const auto* outer = decl(*context, "Outer");
  ok &= expect(a != nullptr && outer != nullptr);

  const FieldId ax = a->fields[0].id;
  const FieldId outerA = outer->fields[0].id;

  const SemanticType typeA = SemanticType::nominal(a->instance);
  const SemanticType typeOuter = SemanticType::nominal(outer->instance);
  const SemanticType floatType =
      SemanticType::builtin(BuiltinTypeKind::Float64);

  ok &= expect(context->projectType(typeA, FieldPath::of({ax})) ==
               floatType); // A -> A.x -> Float64
  ok &= expect(context->projectType(typeOuter, FieldPath::of({outerA})) ==
               typeA); // Outer -> Outer.a -> A
  ok &= expect(
      context->projectType(typeOuter, FieldPath::of({outerA, ax})) ==
      floatType); // Outer -> Outer.a -> A -> A.x -> Float64
  return ok;
}

// T21/T22/T25/T26: wrong owner, builtin intermediate, and over-projection
// all fail closed.
bool projectionFailClosed() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  const auto* b = decl(*context, "B");
  const auto* outer = decl(*context, "Outer");
  ok &= expect(a != nullptr && b != nullptr && outer != nullptr);

  const FieldId ax = a->fields[0].id;
  const FieldId ay = a->fields[1].id;
  const FieldId bx = b->fields[0].id;
  const FieldId outerA = outer->fields[0].id;

  const SemanticType typeA = SemanticType::nominal(a->instance);
  const SemanticType typeOuter = SemanticType::nominal(outer->instance);
  const SemanticType floatType =
      SemanticType::builtin(BuiltinTypeKind::Float64);

  // T21: root A, apply B.x -> wrong owner, reject.
  ok &= expect(!context->projectType(typeA, FieldPath::of({bx})).has_value());
  // T22: builtin root with a non-empty path -> reject.
  ok &= expect(
      !context->projectType(floatType, FieldPath::of({ax})).has_value());
  // T25: Outer.a (A) then B.x -> reject at second segment.
  ok &= expect(
      !context->projectType(typeOuter, FieldPath::of({outerA, bx}))
           .has_value());
  // T26: project through the builtin leaf A.x then try another segment.
  ok &= expect(
      !context->projectType(typeOuter, FieldPath::of({outerA, ax, ay}))
           .has_value());
  return ok;
}

// T-R3: a huge (std::size_t-max) ordinal FieldId is distinct from the
// real field 0 of the same declaration, and fails lookup + projection
// closed (wide ordinal representation + bounds-checked rejection).
bool hugeOrdinalIsDistinctAndRejected() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);

  const FieldId firstField = a->fields[0].id;
  const FieldId huge{a->declaration,
                     FieldOrdinal{std::numeric_limits<std::size_t>::max()}};
  ok &= expect(huge != firstField);
  ok &= expect(context->findField(huge) == nullptr);

  const SemanticType typeA = SemanticType::nominal(a->instance);
  ok &= expect(!context
                    ->projectType(typeA, FieldPath::of({huge}))
                    .has_value());
  return ok;
}

// Empty path is identity projection: it returns the root type unchanged,
// even for a nominal type foreign to this context. This success does NOT
// certify SourceProgramTypeContext membership of the root type; a
// non-empty path on the same foreign root still fails closed.
bool emptyPathDoesNotCertifyMembership() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());

  const auto parsedForeign =
      parseDualJSource(R"duj(struct B
  x: Float64
end
)duj");
  SourceProgramTypeContext foreign;
  foreign.formNominalTypes(parsedForeign);
  const auto* foreignB = foreign.findNominalType("B");
  ok &= expect(foreignB != nullptr);
  const SemanticType foreignNominal =
      SemanticType::nominal(foreignB->instance);

  ok &= expect(context->projectType(foreignNominal, FieldPath{}) ==
               foreignNominal);

  // Non-empty path on the foreign root still fails closed.
  const auto* localB = decl(*context, "B");
  ok &= expect(localB != nullptr);
  const FieldId localBx = localB->fields[0].id;
  ok &= expect(!context
                    ->projectType(foreignNominal,
                                  FieldPath::of({localBx}))
                    .has_value());
  return ok;
}

// T27/T29/T30/T31/T32: Place skeleton — locator equality and extension.
bool placeSkeleton() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);
  const FieldId ax = a->fields[0].id;

  const BindingId bindingA{1};
  const BindingId bindingB{2};

  // T27: Binding root Place with empty path.
  const Place root = Place::bindingRoot(bindingA);
  ok &= expect(root.isRoot());
  ok &= expect(root.path().empty());
  ok &= expect(root.root().asBinding() == bindingA);

  // T29: same root + same path => locator-equal.
  const Place rootAgain = Place::bindingRoot(bindingA);
  ok &= expect(root == rootAgain);

  // T30: same root + different path => not equal.
  const Place projected = root.extended(ax);
  ok &= expect(root != projected);
  ok &= expect(!projected.isRoot());

  // T31: different root + same path => not equal.
  const Place otherRoot = Place::bindingRoot(bindingB).extended(ax);
  ok &= expect(projected != otherRoot);

  // T32: extension changes path only, preserves the logical root.
  ok &= expect(projected.root() == root.root());
  ok &= expect(projected.path() == FieldPath::of({ax}));
  return ok;
}

} // namespace

int main() {
  bool ok = true;
  ok &= fieldOwnerDistinction();
  ok &= sameOwnerDifferentFields();
  ok &= ordinalIsSemanticDeclarationOrder();
  ok &= fieldLookupIsCanonicalAndCorrect();
  ok &= foreignOwnerFieldRejected();
  ok &= invalidOrdinalRejected();
  ok &= invalidDeclarationGrantsNoField();
  ok &= fieldPathStructuralEquality();
  ok &= fieldPathAppend();
  ok &= emptyPathIsIdentityProjection();
  ok &= nestedProjectionTransitionsType();
  ok &= projectionFailClosed();
  ok &= hugeOrdinalIsDistinctAndRejected();
  ok &= emptyPathDoesNotCertifyMembership();
  ok &= placeSkeleton();

  if (!ok || failureCount != 0) {
    std::cerr << "PHASE3A_FIELD_IDENTITY_PROJECTION_FAIL assertions="
              << assertionCount << " failures=" << failureCount << "\n";
    return 1;
  }

  std::cout << "PHASE3A_FIELD_IDENTITY_PROJECTION_PASS assertions="
            << assertionCount << "\n";
  return 0;
}
