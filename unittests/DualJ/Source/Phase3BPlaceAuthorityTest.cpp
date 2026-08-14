// DualJ Struct Production Phase 3B — PlaceAuthority ceiling tests.
//
// These tests attack the L2 authority substrate only: the PlaceAuthority
// value, the pure field projection transform, the root authority
// derivation from ONE authoritative binding-flow fact plus positively
// discriminated provenance evidence, the fail-closed full derivation,
// and the frozen firewalls (field MoveOut, AssignmentMode, topology).
// No operation legality (L3), no field read, no mutation, no
// replacement, no aggregate ownership exists anywhere in this file.

#include "DualJ/Semantics/PlaceAuthority.h"
#include "DualJ/Source/SourcePlaceAuthority.h"
#include "DualJ/Source/SourceProgramTypeContext.h"

#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <source_location>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

using namespace dualj::semantics;
using namespace dualj::source;

// ---------------------------------------------------------------------
// T03 (compile-time): PlaceAuthority is an aggregate of exactly four
// independent bool axes; no implicit conversion from integers.
// ---------------------------------------------------------------------
static_assert(std::is_constructible_v<PlaceAuthority, bool, bool, bool,
                                      bool>);
static_assert(!std::is_constructible_v<PlaceAuthority, bool, bool, bool,
                                       bool, bool>);
static_assert(!std::is_convertible_v<int, PlaceAuthority>);
static_assert(!std::is_convertible_v<std::uint32_t, PlaceAuthority>);

// ---------------------------------------------------------------------
// Adversarial regression A (compile-time): provenance is positively
// discriminated. Exactly two positive evidence forms exist; the variant
// default is the unresolved monostate (never Local); caller-retained
// evidence CANNOT be constructed without an AccessPermission. There is
// no state where "evidence absent" can silently mean "local" or where
// "access absent" can silently mean a Read ceiling.
// ---------------------------------------------------------------------
static_assert(std::is_same_v<
              SourceRootProvenance,
              std::variant<std::monostate, SourceLocalRootProvenance,
                           SourceCallerRetainedProvenance>>);
static_assert(std::is_empty_v<SourceLocalRootProvenance>);
static_assert(std::is_default_constructible_v<SourceLocalRootProvenance>);
// Hole A closure: the default-constructed variant is the unresolved
// monostate alternative, NOT the Local alternative.
static_assert(std::is_default_constructible_v<SourceRootProvenance>);
// Hole B closure (3B-R2): caller-retained evidence is NOT default
// constructible; its AccessPermission is a required constructor
// argument, observable only through the accessor.
static_assert(!std::is_default_constructible_v<
              SourceCallerRetainedProvenance>);
static_assert(std::is_constructible_v<SourceCallerRetainedProvenance,
                                      AccessPermission>);
static_assert(!std::is_constructible_v<SourceCallerRetainedProvenance>);
static_assert(
    std::is_same_v<decltype(std::declval<SourceCallerRetainedProvenance>()
                                .access()),
                   AccessPermission>);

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
    std::cerr << "failed phase3b assertion at " << location.line() << "\n";
  }
  return condition;
}

// Minimal formed schema for projection validation.
[[nodiscard]] std::unique_ptr<SourceProgramTypeContext> formedContext() {
  const auto parsed = parseDualJSource(R"duj(struct A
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

// One authoritative binding-flow fact: BindingId, SemanticType, and the
// ownership attachment travel together in the same canonical fact.
[[nodiscard]] SourceBindingFlowFact
flowFact(BindingId binding, SemanticType type,
         SourceOwnershipFlowState ownership) {
  return SourceBindingFlowFact{
      DataflowBindingFact{binding, type, InitState::Initialized,
                          IdentityState::unknown()},
      SourceAbsentCauseSummary{},
      SourceSpan{},
      ownership,
      IdentityState::unknown(),
      CallCapabilityValidity::Valid};
}

// T01/T02: structural equality and independently observable axes.
bool authorityValueBasics() {
  const PlaceAuthority a{true, false, true, false};
  const PlaceAuthority same{true, false, true, false};
  const PlaceAuthority different{true, false, true, true};

  bool ok = expect(a == same);
  ok &= expect(a != different);
  ok &= expect(a.read && !a.mutate && a.replace && !a.moveOut);
  ok &= expect(different.moveOut);
  return ok;
}

// T05/T06/T07/T08/T09: pure transform truth table and nested fold.
bool projectionTransformTruthTable() {
  bool ok = true;

  // T05: full parent.
  ok &= expect(projectFieldAuthority(PlaceAuthority{true, true, true,
                                                    true}) ==
               PlaceAuthority{true, true, true, false});

  // T06: Read caller-retained parent (R=1 M=0 Rep=1 MO=0).
  ok &= expect(projectFieldAuthority(PlaceAuthority{true, false, true,
                                                    false}) ==
               PlaceAuthority{true, false, false, false});

  // T07: parent Replace-only/MoveOut-only shape (R=0 M=0 Rep=1 MO=1):
  // parent Replace cannot synthesize child Replace.
  ok &= expect(projectFieldAuthority(PlaceAuthority{false, false, true,
                                                    true}) ==
               PlaceAuthority{false, false, false, false});

  // T08: nested fold — once MoveOut is false it never returns.
  const auto once = projectFieldAuthority(PlaceAuthority{true, true, true,
                                                         true});
  ok &= expect(projectFieldAuthority(once) == once);
  ok &= expect(!once.moveOut);

  // T09: once mutate is false, deeper projection never regains
  // Mutate or Replace.
  const auto readOnlyChild =
      projectFieldAuthority(PlaceAuthority{true, false, true, false});
  ok &= expect(projectFieldAuthority(readOnlyChild) == readOnlyChild);
  ok &= expect(!readOnlyChild.mutate && !readOnlyChild.replace);
  return ok;
}

// Positive Local evidence + Owned/NotApplicable: full local L2 authority
// without any callable Mutate grant. Copy AssignmentMode does not
// mechanically force MoveOut=false at L2.
bool locallyOwnedRootAuthority() {
  const BindingId b{1};

  bool ok = true;
  ok &= expect(deriveRootPlaceAuthority(
                   flowFact(b, SemanticType::builtin(
                                  BuiltinTypeKind::Float64),
                            SourceOwnershipFlowState::Owned),
                   SourceLocalRootProvenance{}) ==
               PlaceAuthority{true, true, true, true});
  ok &= expect(deriveRootPlaceAuthority(
                   flowFact(b, SemanticType::builtin(
                                  BuiltinTypeKind::Float64),
                            SourceOwnershipFlowState::NotApplicable),
                   SourceLocalRootProvenance{}) ==
               PlaceAuthority{true, true, true, true});

  // L2 authority for a Copy-typed local scalar: MoveOut authority exists
  // (AssignmentMode never derives or forbids it; execution law is L3).
  const auto context = formedContext();
  ok &= expect(context->nominalFormationSucceeded());
  ok &= expect(
      derivePlaceAuthority(
          Place::bindingRoot(b),
          flowFact(b, SemanticType::builtin(BuiltinTypeKind::Float64),
                   SourceOwnershipFlowState::Owned),
          SourceLocalRootProvenance{}, *context) ==
      PlaceAuthority{true, true, true, true});
  return ok;
}

// Positive Local evidence + Borrowed: readable, locally rebindable, no
// mutation authority over someone else's value, no extraction.
bool locallyBorrowedRootAuthority() {
  const BindingId b{1};
  bool ok = expect(deriveRootPlaceAuthority(
                       flowFact(b, SemanticType::builtin(
                                      BuiltinTypeKind::Float64),
                                SourceOwnershipFlowState::Borrowed),
                       SourceLocalRootProvenance{}) ==
                   PlaceAuthority{true, false, true, false});
  return ok;
}

// REQUIRED non-amplification certificate: Read caller-retained root ->
// field gets R=1 M=0 Rep=0 MO=0. Root Replace never synthesizes field
// Replace.
bool callerRetainedReadCertificate() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);

  const BindingId b{1};
  const SemanticType typeA = SemanticType::nominal(a->instance);
  const SourceRootProvenance read{
      SourceCallerRetainedProvenance{AccessPermission::Read}};

  ok &= expect(deriveRootPlaceAuthority(
                   flowFact(b, typeA, SourceOwnershipFlowState::Borrowed),
                   read) == PlaceAuthority{true, false, true, false});

  const Place field = Place::bindingRoot(b).extended(a->fields[0].id);
  ok &= expect(
      derivePlaceAuthority(
          field, flowFact(b, typeA, SourceOwnershipFlowState::Borrowed),
          read, *context) == PlaceAuthority{true, false, false, false});
  return ok;
}

// Caller-retained Mutate root: R=1 M=1 Rep=1 MO=0; field keeps
// R=1 M=1 Rep=1 MO=0. No ownership transfer, no Exclusive, no NoAlias.
bool callerRetainedMutateCertificate() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);

  const BindingId b{1};
  const SemanticType typeA = SemanticType::nominal(a->instance);
  const SourceRootProvenance mutate{
      SourceCallerRetainedProvenance{AccessPermission::Mutate}};

  ok &= expect(deriveRootPlaceAuthority(
                   flowFact(b, typeA, SourceOwnershipFlowState::Borrowed),
                   mutate) == PlaceAuthority{true, true, true, false});

  const Place field = Place::bindingRoot(b).extended(a->fields[0].id);
  ok &= expect(
      derivePlaceAuthority(
          field, flowFact(b, typeA, SourceOwnershipFlowState::Borrowed),
          mutate, *context) == PlaceAuthority{true, true, true, false});
  return ok;
}

// AssignmentMode firewall: a caller-retained Move-semantic value still has
// MoveOut = NO (ownership retained by the caller); AssignmentMode never
// derives place authority.
bool callerRetainedMoveSemanticFirewall() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());

  const BindingId b{1};
  const SourceRootProvenance read{
      SourceCallerRetainedProvenance{AccessPermission::Read}};

  const auto authority = derivePlaceAuthority(
      Place::bindingRoot(b),
      flowFact(b, SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
               SourceOwnershipFlowState::Owned),
      read, *context);
  ok &= expect(authority.has_value());
  ok &= expect(authority == PlaceAuthority{true, false, true, false});
  ok &= expect(!authority->moveOut);
  return ok;
}

// MaybeOwned: prior legal Read is preserved (not invalidated); no
// MoveOut without uniform ownership authority; Mutate/Replace fail
// closed.
bool maybeOwnedPreservesReadOnly() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);

  const BindingId b{1};
  const SemanticType typeA = SemanticType::nominal(a->instance);

  ok &= expect(deriveRootPlaceAuthority(
                   flowFact(b, typeA,
                            SourceOwnershipFlowState::MaybeOwned),
                   SourceLocalRootProvenance{}) ==
               PlaceAuthority{true, false, false, false});

  // Not invalidated: full derivation on a valid empty-path place
  // succeeds and preserves Read.
  const auto root =
      derivePlaceAuthority(Place::bindingRoot(b),
                           flowFact(b, typeA,
                                    SourceOwnershipFlowState::MaybeOwned),
                           SourceLocalRootProvenance{}, *context);
  ok &= expect(root.has_value());
  ok &= expect(root == PlaceAuthority{true, false, false, false});

  // Field projection from the preserved Read only: still no Mutate/
  // Replace/MoveOut.
  const Place field = Place::bindingRoot(b).extended(a->fields[0].id);
  const auto fieldAuthority = derivePlaceAuthority(
      field,
      flowFact(b, typeA, SourceOwnershipFlowState::MaybeOwned),
      SourceLocalRootProvenance{}, *context);
  ok &= expect(fieldAuthority == PlaceAuthority{true, false, false,
                                                false});
  return ok;
}

// NotApplicable is not "invalid": it only says the cleanup dimension does
// not apply to the value's type. A local scalar keeps full local
// authority; a caller-retained scalar parameter keeps its ceiling rules.
bool notApplicableIsNotInvalid() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());

  const BindingId b{1};
  const auto scalar = SemanticType::builtin(BuiltinTypeKind::Float64);

  ok &= expect(deriveRootPlaceAuthority(
                   flowFact(b, scalar,
                            SourceOwnershipFlowState::NotApplicable),
                   SourceLocalRootProvenance{}) ==
               PlaceAuthority{true, true, true, true});

  const SourceRootProvenance read{
      SourceCallerRetainedProvenance{AccessPermission::Read}};
  ok &= expect(deriveRootPlaceAuthority(
                   flowFact(b, scalar,
                            SourceOwnershipFlowState::NotApplicable),
                   read) == PlaceAuthority{true, false, true, false});

  // Full derivation succeeds (not nullopt) for both roles.
  ok &= expect(derivePlaceAuthority(
                   Place::bindingRoot(b),
                   flowFact(b, scalar,
                            SourceOwnershipFlowState::NotApplicable),
                   SourceLocalRootProvenance{}, *context)
                   .has_value());
  ok &= expect(derivePlaceAuthority(
                   Place::bindingRoot(b),
                   flowFact(b, scalar,
                            SourceOwnershipFlowState::NotApplicable),
                   read, *context)
                   .has_value());
  return ok;
}

// Invalid roots fail closed: evidence for a different BindingId can never
// grant authority to this Place.
bool mismatchedBindingFailsClosed() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());

  const Place place = Place::bindingRoot(BindingId{1});
  ok &= expect(!derivePlaceAuthority(
                    place,
                    flowFact(BindingId{2},
                             SemanticType::builtin(
                                 BuiltinTypeKind::Float64),
                             SourceOwnershipFlowState::Owned),
                    SourceLocalRootProvenance{}, *context)
                    .has_value());
  return ok;
}

// Adversarial regression B: the authoritative binding type cannot be
// paired with an unrelated (but internally valid) nominal type/path.
// Binding b : B plus the valid-for-A path A.x must be rejected, even
// though A.x is a perfectly legal path for SemanticType A.
bool bindingTypeMismatchCannotGrantFieldAuthority() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  const auto* b = decl(*context, "B");
  ok &= expect(a != nullptr && b != nullptr);

  const BindingId binding{1};
  const SemanticType typeA = SemanticType::nominal(a->instance);
  const SemanticType typeB = SemanticType::nominal(b->instance);
  const Place placeOnA = Place::bindingRoot(binding).extended(a->fields[0].id);

  // Sanity: the path A.x is valid for type A (same binding id, same type).
  ok &= expect(derivePlaceAuthority(
                   placeOnA, flowFact(binding, typeA,
                                      SourceOwnershipFlowState::Owned),
                   SourceLocalRootProvenance{}, *context)
                   .has_value());

  // The attack: binding b has authoritative type B; the caller tries to
  // attach the valid-for-A path A.x. projectType(B, [A.x]) fails closed
  // (wrong owner at the first segment) => nullopt.
  ok &= expect(!derivePlaceAuthority(
                    placeOnA,
                    flowFact(binding, typeB,
                             SourceOwnershipFlowState::Owned),
                    SourceLocalRootProvenance{}, *context)
                    .has_value());
  return ok;
}

// Invalid field paths fail closed through the frozen Phase 3A validator:
// wrong owner, bogus ordinal, builtin continuation.
bool invalidPathsFailClosed() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  const auto* b = decl(*context, "B");
  ok &= expect(a != nullptr && b != nullptr);

  const BindingId binding{1};
  const SemanticType typeA = SemanticType::nominal(a->instance);
  const auto facts = [&](SourceOwnershipFlowState ownership) {
    return flowFact(binding, typeA, ownership);
  };

  // Wrong owner: B.x applied to root A.
  ok &= expect(!derivePlaceAuthority(
                    Place::bindingRoot(binding).extended(b->fields[0].id),
                    facts(SourceOwnershipFlowState::Owned),
                    SourceLocalRootProvenance{}, *context)
                    .has_value());

  // Bogus ordinal.
  const FieldId bogus{a->declaration, FieldOrdinal{999}};
  ok &= expect(!derivePlaceAuthority(
                    Place::bindingRoot(binding).extended(bogus),
                    facts(SourceOwnershipFlowState::Owned),
                    SourceLocalRootProvenance{}, *context)
                    .has_value());

  // Builtin continuation: A.x is Float64; a second segment fails.
  const FieldPath overProjected =
      FieldPath::of({a->fields[0].id, a->fields[1].id});
  ok &= expect(!derivePlaceAuthority(
                    Place{PlaceRoot::binding(binding), overProjected},
                    facts(SourceOwnershipFlowState::Owned),
                    SourceLocalRootProvenance{}, *context)
                    .has_value());
  return ok;
}

// Nested valid projection: local-owned root through Outer.a.x keeps
// R=1 M=1 Rep=1 and loses MoveOut (firewall holds at every segment).
bool nestedValidProjectionFirewall() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* outer = decl(*context, "Outer");
  const auto* a = decl(*context, "A");
  ok &= expect(outer != nullptr && a != nullptr);

  const BindingId binding{1};
  const Place nested =
      Place::bindingRoot(binding)
          .extended(outer->fields[0].id)
          .extended(a->fields[0].id);

  ok &= expect(
      derivePlaceAuthority(
          nested,
          flowFact(binding, SemanticType::nominal(outer->instance),
                   SourceOwnershipFlowState::Owned),
          SourceLocalRootProvenance{}, *context) ==
      PlaceAuthority{true, true, true, false});
  return ok;
}

// Parameter rebinding is not caller-V mutation, and the adapter has no
// sticky Read ceiling: AFTER the carrier has been provably rebound to a
// local-owned value, the caller supplies POSITIVE Local evidence (not an
// absence of access evidence) and gets full local authority. Assembling
// that positive evidence from the production flow is the Phase 3C/caller
// seam; the adapter semantics are fixed here.
bool parameterRebindingTransition() {
  const BindingId b{1};
  const auto scalar =
      SemanticType::builtin(BuiltinTypeKind::Float64);

  bool ok = true;
  // Before rebind: positive caller-retained Read evidence.
  const SourceRootProvenance read{
      SourceCallerRetainedProvenance{AccessPermission::Read}};
  ok &= expect(!deriveRootPlaceAuthority(
                    flowFact(b, scalar,
                             SourceOwnershipFlowState::Borrowed),
                    read)
                    ->mutate);
  // After rebind to a local-owned value: POSITIVE Local evidence gives
  // full local authority. Absence-as-proof is unrepresentable; only this
  // explicit form grants it.
  ok &= expect(deriveRootPlaceAuthority(
                   flowFact(b, scalar,
                            SourceOwnershipFlowState::Owned),
                   SourceLocalRootProvenance{}) ==
               PlaceAuthority{true, true, true, true});
  return ok;
}

// 3B-R1: missing provenance (default-constructed variant) must derive
// nullopt for otherwise valid binding facts — it must NOT silently
// become Local, at the root, on an empty path, or on a valid field
// path.
bool missingProvenanceFailsClosed() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);

  const BindingId b{1};
  const SemanticType typeA = SemanticType::nominal(a->instance);
  const SourceRootProvenance missing{}; // default = unresolved

  // The default state is the unresolved monostate, never Local.
  ok &= expect(std::holds_alternative<std::monostate>(missing));
  ok &= expect(!std::holds_alternative<SourceLocalRootProvenance>(missing));

  // Root derivation: no authority even with Owned ownership attachment.
  ok &= expect(!deriveRootPlaceAuthority(
                    flowFact(b, typeA, SourceOwnershipFlowState::Owned),
                    missing)
                    .has_value());

  // Full derivation on the empty-path root place: nullopt.
  ok &= expect(!derivePlaceAuthority(
                    Place::bindingRoot(b),
                    flowFact(b, typeA, SourceOwnershipFlowState::Owned),
                    missing, *context)
                    .has_value());

  // Full derivation on a valid field place: still nullopt — a valid
  // path cannot launder missing root evidence into Local authority.
  const Place field = Place::bindingRoot(b).extended(a->fields[0].id);
  ok &= expect(!derivePlaceAuthority(
                    field,
                    flowFact(b, typeA, SourceOwnershipFlowState::Owned),
                    missing, *context)
                    .has_value());
  return ok;
}

// 3B-R3/R4 positive-form complement: the explicit caller-retained
// evidence objects themselves retain their access evidence through the
// accessor (root authority results are covered by the caller-retained
// certificate tests above).
bool explicitCallerRetainedEvidenceCarriesAccess() {
  constexpr SourceCallerRetainedProvenance read{AccessPermission::Read};
  constexpr SourceCallerRetainedProvenance mutate{
      AccessPermission::Mutate};
  bool ok = expect(read.access() == AccessPermission::Read);
  ok &= expect(mutate.access() == AccessPermission::Mutate);
  ok &= expect(read != mutate);
  return ok;
}

// Empty path is identity projection: it returns the root authority even
// when the authoritative binding type is a nominal type foreign to the
// context — it does NOT certify context membership.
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

  const BindingId binding{1};
  const auto authority = derivePlaceAuthority(
      Place::bindingRoot(binding),
      flowFact(binding, SemanticType::nominal(foreignB->instance),
               SourceOwnershipFlowState::Owned),
      SourceLocalRootProvenance{}, *context);
  ok &= expect(authority.has_value());
  ok &= expect(authority == PlaceAuthority{true, true, true, true});
  return ok;
}

} // namespace

int main() {
  bool ok = true;
  ok &= authorityValueBasics();
  ok &= projectionTransformTruthTable();
  ok &= locallyOwnedRootAuthority();
  ok &= locallyBorrowedRootAuthority();
  ok &= callerRetainedReadCertificate();
  ok &= callerRetainedMutateCertificate();
  ok &= callerRetainedMoveSemanticFirewall();
  ok &= maybeOwnedPreservesReadOnly();
  ok &= notApplicableIsNotInvalid();
  ok &= mismatchedBindingFailsClosed();
  ok &= bindingTypeMismatchCannotGrantFieldAuthority();
  ok &= invalidPathsFailClosed();
  ok &= nestedValidProjectionFirewall();
  ok &= parameterRebindingTransition();
  ok &= missingProvenanceFailsClosed();
  ok &= explicitCallerRetainedEvidenceCarriesAccess();
  ok &= emptyPathDoesNotCertifyMembership();

  if (!ok || failureCount != 0) {
    std::cerr << "PHASE3B_PLACE_AUTHORITY_FAIL assertions="
              << assertionCount << " failures=" << failureCount << "\n";
    return 1;
  }

  std::cout << "PHASE3B_PLACE_AUTHORITY_PASS assertions=" << assertionCount
            << "\n";
  return 0;
}
