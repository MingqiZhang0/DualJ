// TypeUniverse / nominal SemanticType identity adversarial tests.
//
// These tests attack the semantic type universe bridge itself, including
// the nominal identity scope: identities from different semantic identity
// domains must never compare equal, whatever their local numeric
// payloads. No Struct syntax, fields, layout, or representation exists
// anywhere in this file: nominal types are created through the
// semantics-only TypeUniverse fixture API.

#include "DualJ/Semantics/TypeUniverse.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <iostream>
#include <optional>
#include <source_location>
#include <thread>
#include <type_traits>
#include <vector>

using namespace dualj::semantics;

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
    std::cerr << "failed type-universe assertion at "
              << location.line() << "\n";
  }
  return condition;
}

// Adversarial 1: two distinct nominal declarations with zero fields and
// no layout/representation of any kind must still be distinct types.
// Storage size coincidence can never collapse type identity.
bool distinctEmptyDeclarationsAreDistinctTypes() {
  TypeUniverse universe;
  const auto emptyA = universe.declareNominalType();
  const auto emptyB = universe.declareNominalType();

  bool ok = expect(emptyA != emptyB);

  const auto instanceA = universe.canonicalInstance(emptyA);
  const auto instanceB = universe.canonicalInstance(emptyB);
  ok &= expect(instanceA.has_value() && instanceB.has_value());
  ok &= expect(*instanceA != *instanceB);

  const auto typeA = SemanticType::nominal(*instanceA);
  const auto typeB = SemanticType::nominal(*instanceB);
  ok &= expect(typeA != typeB);
  ok &= expect(typeA.isNominal() && typeB.isNominal());
  return ok;
}

// Adversarial 1b: an empty nominal type is also distinct from every
// builtin, including the zero-sized-ish Unit lane (Unit is not a
// SemanticType at all) and any scalar builtin.
bool emptyNominalIsDistinctFromBuiltins() {
  TypeUniverse universe;
  const auto declaration = universe.declareNominalType();
  const auto instance = universe.canonicalInstance(declaration);
  const auto type = SemanticType::nominal(*instance);

  bool ok = expect(type != SemanticType::builtin(BuiltinTypeKind::Float64));
  ok &= expect(type != SemanticType::builtin(BuiltinTypeKind::Int64));
  ok &= expect(type != SemanticType::builtin(BuiltinTypeKind::Bool));
  ok &= expect(
      type != SemanticType::builtin(BuiltinTypeKind::VectorFloat64));
  return ok;
}

// Adversarial 2/3 (Test G): nominal identities with numeric payloads
// colliding with BindingId / ValueInstanceId payloads cannot compare or
// convert across families. This is a compile-time firewall; the runtime
// half checks that the numeric payloads really do collide in this
// scenario. The identity-domain family is likewise disjoint.
bool collidingNumericPayloadsStayDistinct() {
  static_assert(!std::is_convertible_v<BindingId, TypeDeclarationId>);
  static_assert(!std::is_convertible_v<ValueInstanceId, TypeDeclarationId>);
  static_assert(
      !std::is_convertible_v<BindingId, NominalTypeInstanceId>);
  static_assert(
      !std::is_convertible_v<ValueInstanceId, NominalTypeInstanceId>);
  static_assert(!std::is_constructible_v<TypeDeclarationId, BindingId>);
  static_assert(
      !std::is_constructible_v<TypeDeclarationId, ValueInstanceId>);
  static_assert(!std::is_convertible_v<TypeUniverseId, BindingId>);
  static_assert(!std::is_convertible_v<BindingId, TypeUniverseId>);
  static_assert(!std::is_same_v<TypeUniverseId, StorageObjectId>);

  TypeUniverse universe;
  const auto declaration = universe.declareNominalType();
  const BindingId collidingBinding{declaration.local()};
  const ValueInstanceId collidingValue{declaration.local()};

  // Same numeric payload, unrelated identity families. There is no
  // operator== across families, so there is nothing to evaluate: the
  // static_asserts above are the firewall. This runtime check documents
  // that the payloads really do numerically collide.
  bool ok = expect(collidingBinding.value() == declaration.local());
  ok &= expect(collidingValue.value() == declaration.local());
  return ok;
}

// Adversarial 4 (Test F): a nominal type whose local payload numerically
// coincides with a builtin enumerator's underlying value is still not
// that builtin. Identity is nominal, never representational, and the
// variant tag can never be collapsed by a payload coincidence.
bool nominalWrapperIsNotBuiltinFloat64() {
  TypeUniverse universe;
  const auto declaration = universe.declareNominalType();
  const auto instance = universe.canonicalInstance(declaration);
  const auto wrapper = SemanticType::nominal(*instance);

  // The first instance in a domain has local payload 0, exactly the
  // underlying value of BuiltinTypeKind::Float64. Still distinct.
  bool ok = expect(instance->local() ==
                   static_cast<std::uint64_t>(
                       BuiltinTypeKind::Float64));
  ok &= expect(wrapper !=
               SemanticType::builtin(BuiltinTypeKind::Float64));
  ok &= expect(!wrapper.asBuiltin().has_value());
  ok &= expect(wrapper.asNominal() == instance);
  return ok;
}

// Test C: nominal instance interning is stable within one identity
// domain: the same declaration resolves to the same canonical instance,
// giving stable SemanticType equality. Hardening cross-domain identity
// must not break same-domain interning.
bool canonicalInstanceIsStablePerDeclaration() {
  TypeUniverse universe;
  const auto declaration = universe.declareNominalType();
  const auto first = universe.canonicalInstance(declaration);
  const auto second = universe.canonicalInstance(declaration);

  bool ok = expect(first.has_value() && second.has_value());
  ok &= expect(*first == *second);
  ok &= expect(SemanticType::nominal(*first) ==
               SemanticType::nominal(*second));
  ok &= expect(universe.declarationOf(*first) == declaration);
  ok &= expect(universe.isKnownInstance(*first));
  return ok;
}

// Declaration identity exists before any schema/semantics resolution:
// two-phase formation is structurally possible.
bool declarationExistsBeforeSemanticsResolution() {
  TypeUniverse universe;
  const auto declaration = universe.declareNominalType();

  bool ok = expect(universe.isDeclared(declaration));

  const auto instance = universe.canonicalInstance(declaration);
  ok &= expect(instance.has_value());

  // No schema has completed, so derived semantics are unavailable --
  // and unavailable is not a default Copy / default no-cleanup.
  const auto type = SemanticType::nominal(*instance);
  ok &= expect(!universe.typeSemantics(type).has_value());
  ok &= expect(!universe.nominalSemanticsOf(*instance).has_value());
  return ok;
}

// Adversarial 11 (final form): an instance ID that does not belong to
// the universe is detected as invalid, never dereferenced into undefined
// behavior. A same-domain bogus local payload is an architecturally
// impossible value -- ordinary code cannot construct it -- so the
// impossible-state fixture is replaced by the compile-time non-forgery
// proof plus a REAL foreign identity minted by another universe.
bool unknownInstanceIsDetectedNotUndefined() {
  // The impossible value cannot even be expressed by ordinary code.
  static_assert(!std::is_constructible_v<NominalTypeInstanceId,
                                         TypeUniverseId, std::uint64_t>);

  TypeUniverse universe;
  const auto declaration = universe.declareNominalType();
  const auto instance = universe.canonicalInstance(declaration);

  TypeUniverse otherUniverse;
  const auto foreign = otherUniverse.canonicalInstance(
      otherUniverse.declareNominalType());
  bool ok = expect(foreign.has_value());
  ok &= expect(!universe.isKnownInstance(*foreign));
  ok &= expect(!universe.declarationOf(*foreign).has_value());
  ok &= expect(!universe.nominalSemanticsOf(*foreign).has_value());
  ok &= expect(
      !universe.typeSemantics(SemanticType::nominal(*foreign))
           .has_value());
  ok &= expect(
      !universe.finalizeNominalType(*foreign, {}).has_value());
  ok &= expect(instance.has_value());
  return ok;
}

// Adversarial 11b (final form): a declaration foreign to the universe
// cannot be instantiated through it.
bool foreignDeclarationCannotInstantiate() {
  static_assert(!std::is_constructible_v<TypeDeclarationId,
                                         TypeUniverseId, std::uint64_t>);

  TypeUniverse universe;
  TypeUniverse otherUniverse;
  const auto foreign = otherUniverse.declareNominalType();
  bool ok = expect(!universe.isDeclared(foreign));
  ok &= expect(!universe.canonicalInstance(foreign).has_value());
  return ok;
}

// Adversarial 12: declaration allocation is unique by construction;
// sequential declarations never reuse an identity.
bool declarationAllocationIsUnique() {
  TypeUniverse universe;
  const auto first = universe.declareNominalType();
  const auto second = universe.declareNominalType();
  const auto third = universe.declareNominalType();

  bool ok = expect(first != second && second != third &&
                   first != third);
  ok &= expect(universe.isDeclared(first) &&
               universe.isDeclared(second) &&
               universe.isDeclared(third));
  return ok;
}

// Test A: two independent identity domains whose declaration counters
// both start at zero produce declarations with identical local payloads.
// The declarations must still be distinct: the local payload alone is not
// a nominal semantic identity.
bool crossDomainDeclarationCollisionIsNotEqual() {
  TypeUniverse universeA;
  TypeUniverse universeB;

  const auto declarationA = universeA.declareNominalType();
  const auto declarationB = universeB.declareNominalType();

  // The attack precondition really holds: local payloads collide.
  bool ok = expect(declarationA.local() == declarationB.local());
  ok &= expect(declarationA.universe() != declarationB.universe());

  // The identity-scope invariant: no silent equality.
  ok &= expect(declarationA != declarationB);
  return ok;
}

// Tests B + D: two independent identity domains whose instance counters
// both start at zero produce instances with identical local payloads. The
// resulting SemanticTypes must be distinct, including when compared as
// copied values with no universe in scope.
bool crossDomainInstanceCollisionIsNotEqual() {
  TypeUniverse universeA;
  TypeUniverse universeB;

  const auto instanceA =
      universeA.canonicalInstance(universeA.declareNominalType());
  const auto instanceB =
      universeB.canonicalInstance(universeB.declareNominalType());
  bool ok = expect(instanceA.has_value() && instanceB.has_value());

  // Attack precondition: local payloads collide; domains differ.
  ok &= expect(instanceA->local() == instanceB->local());
  ok &= expect(instanceA->universe() != instanceB->universe());
  ok &= expect(*instanceA != *instanceB);

  // SemanticType equality, evaluated far away from either universe, on
  // copies: context differs, local payload same => types differ.
  const SemanticType typeA = SemanticType::nominal(*instanceA);
  const SemanticType typeB = SemanticType::nominal(*instanceB);
  const SemanticType copyA = typeA;
  ok &= expect(typeA != typeB);
  ok &= expect(copyA != typeB);
  ok &= expect(copyA == typeA);
  ok &= expect(!(typeA < typeB) || !(typeB < typeA));
  return ok;
}

// Test H: an identity minted by domain A, presented to domain B whose own
// counters have produced the same local payloads, must never mis-hit.
// Every membership/semantics query in B rejects the foreign identity.
bool foreignDomainIdsAreRejectedEverywhere() {
  TypeUniverse universeA;
  TypeUniverse universeB;

  const auto declarationA = universeA.declareNominalType();
  const auto instanceA = universeA.canonicalInstance(declarationA);

  // B allocates its own declaration/instance with the SAME local
  // payloads, so a local-payload-only lookup would mis-hit.
  const auto declarationB = universeB.declareNominalType();
  const auto instanceB = universeB.canonicalInstance(declarationB);
  bool ok = expect(instanceA.has_value() && instanceB.has_value());
  ok &= expect(declarationA.local() == declarationB.local());
  ok &= expect(instanceA->local() == instanceB->local());

  // Foreign declaration in B: not declared, not instantiable.
  ok &= expect(!universeB.isDeclared(declarationA));
  ok &= expect(!universeB.canonicalInstance(declarationA).has_value());

  // Foreign instance in B: every query rejects; no mis-hit on B's own
  // colliding-local instance.
  ok &= expect(!universeB.isKnownInstance(*instanceA));
  ok &= expect(!universeB.declarationOf(*instanceA).has_value());
  ok &= expect(!universeB.nominalSemanticsOf(*instanceA).has_value());
  ok &= expect(!universeB
                    .typeSemantics(SemanticType::nominal(*instanceA))
                    .has_value());
  ok &= expect(
      !universeB.finalizeNominalType(*instanceA, {}).has_value());

  // And the mirror image: B's identities are foreign to A.
  ok &= expect(!universeA.isDeclared(declarationB));
  ok &= expect(!universeA.isKnownInstance(*instanceB));
  ok &= expect(!universeA.declarationOf(*instanceB).has_value());

  // B's own identities still resolve correctly in B.
  ok &= expect(universeB.isDeclared(declarationB));
  ok &= expect(universeB.declarationOf(*instanceB) == declarationB);
  return ok;
}

// Test E: builtin identity and semantics are domain-independent and
// completely unaffected by the nominal identity scope. The frozen builtin
// table resolves identically through any universe and through no
// universe.
bool builtinIdentityIsDomainIndependent() {
  TypeUniverse universeA;
  TypeUniverse universeB;

  bool ok = expect(
      SemanticType::builtin(BuiltinTypeKind::Float64) ==
      SemanticType::builtin(BuiltinTypeKind::Float64));
  ok &= expect(
      SemanticType::builtin(BuiltinTypeKind::Float64) !=
      SemanticType::builtin(BuiltinTypeKind::Int64));

  ok &= expect(
      universeA.typeSemantics(
          SemanticType::builtin(BuiltinTypeKind::Float64)) ==
      TypeSemantics{AssignmentMode::Copy, false});
  ok &= expect(
      universeA.typeSemantics(
          SemanticType::builtin(BuiltinTypeKind::Int64)) ==
      TypeSemantics{AssignmentMode::Copy, false});
  ok &= expect(
      universeA.typeSemantics(
          SemanticType::builtin(BuiltinTypeKind::Bool)) ==
      TypeSemantics{AssignmentMode::Copy, false});
  ok &= expect(
      universeA.typeSemantics(
          SemanticType::builtin(BuiltinTypeKind::VectorFloat64)) ==
      TypeSemantics{AssignmentMode::Move, true});

  // The same answers from a different domain, and with no domain at all.
  ok &= expect(universeB.typeSemantics(SemanticType::builtin(
                   BuiltinTypeKind::VectorFloat64)) ==
               universeA.typeSemantics(SemanticType::builtin(
                   BuiltinTypeKind::VectorFloat64)));
  ok &= expect(intrinsicTypeSemantics(
                   SemanticType::builtin(BuiltinTypeKind::Bool)) ==
               TypeSemantics{AssignmentMode::Copy, false});
  return ok;
}

// Domain minting (Phase 2B): every TypeUniverse draws a fresh domain
// from the single process-local ephemeral mint. The TypeUniverseId
// constructor is closed to ordinary code, so no caller can mint or
// re-mint a domain, and there is no independent issuer namespace root.
// (The Phase 1A/2A tests that constructed universes from literal or
// issuer-issued domains pinned domain forks; those forks are now
// structurally impossible.)
bool everyUniverseGetsUniqueProcessDomain() {
  static_assert(!std::is_constructible_v<TypeUniverseId, std::uint64_t>);
  static_assert(!std::is_convertible_v<std::uint64_t, TypeUniverseId>);
  static_assert(!std::is_default_constructible_v<TypeUniverseId>);
  // Authority non-reconstruction: no identity-accepting universe
  // constructor exists.
  static_assert(!std::is_constructible_v<TypeUniverse, TypeUniverseId>);

  const TypeUniverse first;
  const TypeUniverse second;
  const TypeUniverse third;

  bool ok = expect(first.identity() != second.identity() &&
                   second.identity() != third.identity() &&
                   first.identity() != third.identity());
  return ok;
}

// Many universes: the process mint never duplicates, without any
// external issuer object.
bool manyUniversesStayUnique() {
  constexpr std::size_t count = 64;
  std::vector<TypeUniverseId> identities;
  for (std::size_t i = 0; i < count; ++i) {
    const TypeUniverse universe;
    identities.push_back(universe.identity());
  }
  std::sort(identities.begin(), identities.end());
  return expect(std::adjacent_find(identities.begin(),
                                   identities.end()) ==
                identities.end());
}

// The claim primitive itself: exhaustion is an explicit failure, never
// a wraparound, never a reuse, and zero is never published. Driven with
// fixture counters so the exact production transition is exercised
// without looping to UINT64_MAX.
bool claimPrimitiveExhaustionIsExplicit() {
  using identity_detail::tryClaimTypeUniverseDomainValue;

  // Normal claim sequence starts at 1 and is strictly increasing.
  std::atomic<std::uint64_t> counter{1};
  bool ok = expect(tryClaimTypeUniverseDomainValue(counter) == 1);
  ok &= expect(tryClaimTypeUniverseDomainValue(counter) == 2);

  // The final claimable slot has exactly one winner; the counter then
  // settles on the exhaustion sentinel and every later claim fails.
  counter.store(UINT64_MAX - 1, std::memory_order_relaxed);
  ok &= expect(tryClaimTypeUniverseDomainValue(counter) ==
               UINT64_MAX - 1);
  ok &= expect(!tryClaimTypeUniverseDomainValue(counter).has_value());
  ok &= expect(counter.load(std::memory_order_relaxed) == UINT64_MAX);
  ok &= expect(!tryClaimTypeUniverseDomainValue(counter).has_value());

  // Zero is a reserved sentinel and is never published.
  counter.store(0, std::memory_order_relaxed);
  ok &= expect(!tryClaimTypeUniverseDomainValue(counter).has_value());
  ok &= expect(counter.load(std::memory_order_relaxed) == 0);
  return ok;
}

// Concurrent claiming cannot duplicate: competing threads partitioning
// a bounded range receive disjoint, complete coverage with no
// duplicates and no gaps.
bool concurrentClaimsNeverDuplicate() {
  using identity_detail::tryClaimTypeUniverseDomainValue;
  constexpr int kThreads = 8;
  constexpr int kClaimsPerThread = 500;
  std::atomic<std::uint64_t> counter{1};
  std::vector<std::vector<std::uint64_t>> results(kThreads);
  std::atomic<int> ready{0};
  std::atomic<bool> start{false};
  std::vector<std::thread> threads;
  threads.reserve(kThreads);
  for (int t = 0; t < kThreads; ++t)
    threads.emplace_back([&, t] {
      ready.fetch_add(1, std::memory_order_relaxed);
      while (!start.load(std::memory_order_relaxed)) {
      }
      for (int i = 0; i < kClaimsPerThread; ++i) {
        const auto claimed = tryClaimTypeUniverseDomainValue(counter);
        if (claimed.has_value())
          results[t].push_back(*claimed);
      }
    });
  while (ready.load(std::memory_order_relaxed) != kThreads) {
  }
  start.store(true, std::memory_order_relaxed);
  for (auto& thread : threads)
    thread.join();

  std::vector<std::uint64_t> all;
  for (const auto& perThread : results)
    all.insert(all.end(), perThread.begin(), perThread.end());
  bool ok = expect(all.size() ==
                   static_cast<std::size_t>(kThreads) *
                       kClaimsPerThread);
  std::sort(all.begin(), all.end());
  ok &= expect(std::adjacent_find(all.begin(), all.end()) == all.end());
  ok &= expect(all.front() == 1 &&
               all.back() == static_cast<std::uint64_t>(kThreads) *
                                 kClaimsPerThread);
  return ok;
}

// Adversarial 13 (Phase 2B form): local allocation is fully
// deterministic -- two fresh universes replay the same LOCAL identity
// sequence -- while the process-unique domain component keeps the
// resulting identities distinct. No pointer address or clock
// participates.
bool freshDomainsReplayLocalSequenceNotIdentity() {
  TypeUniverse first;
  TypeUniverse second;

  const auto declarationFirst = first.declareNominalType();
  const auto declarationSecond = second.declareNominalType();
  const auto instanceFirst =
      first.canonicalInstance(declarationFirst);
  const auto instanceSecond =
      second.canonicalInstance(declarationSecond);

  bool ok = expect(instanceFirst.has_value() &&
                   instanceSecond.has_value());
  // Deterministic local replay: identical local payloads.
  ok &= expect(declarationFirst.local() == declarationSecond.local());
  ok &= expect(instanceFirst->local() == instanceSecond->local());
  // Distinct domains: identities never coincide.
  ok &= expect(declarationFirst.universe() !=
               declarationSecond.universe());
  ok &= expect(declarationFirst != declarationSecond);
  ok &= expect(*instanceFirst != *instanceSecond);
  ok &= expect(SemanticType::nominal(*instanceFirst) !=
               SemanticType::nominal(*instanceSecond));
  return ok;
}

// Hash/order semantics: no std::hash specialization exists (nothing in
// the tree hashes identities). Ordering is the total lexicographic order
// over (domain, local payload). This test pins the ORDERING CONTRACT
// with real allocated identities -- irreflexivity, antisymmetry,
// transitivity, and totality for distinct values -- without depending on
// absolute minted values, which are process-mint scheduling details and
// never source-visible.
bool orderingIsDomainThenLocal() {
  TypeUniverse universeA;
  std::vector<NominalTypeInstanceId> instancesA;
  for (int i = 0; i < 6; ++i)
    instancesA.push_back(
        *universeA.canonicalInstance(universeA.declareNominalType()));
  TypeUniverse universeB;
  const auto b0 =
      *universeB.canonicalInstance(universeB.declareNominalType());

  const auto& a0 = instancesA.front();
  const auto& a5 = instancesA.back();

  // Irreflexivity and same-domain local ordering (allocation order).
  bool ok = expect(!(a0 < a0));
  ok &= expect(a0 < a5);
  ok &= expect(!(a5 < a0));

  // Totality for distinct identities across domains, and transitivity
  // through the (domain, local) lexicographic order.
  ok &= expect((a0 < b0) != (b0 < a0));
  ok &= expect((a5 < b0) != (b0 < a5));
  if (a0 < b0)
    ok &= expect(!(b0 < a0));
  if (a0 < a5 && a5 < b0)
    ok &= expect(a0 < b0);
  else if (b0 < a0 && a0 < a5)
    ok &= expect(b0 < a5);
  return ok;
}

// Finalized nominal semantics are properties OF the type, never
// identity: two nominal types with identical derived semantics stay
// distinct.
bool identicalSemanticsDoNotMergeIdentity() {
  TypeUniverse universe;
  const auto declA = universe.declareNominalType();
  const auto declB = universe.declareNominalType();
  const auto instA = universe.canonicalInstance(declA);
  const auto instB = universe.canonicalInstance(declB);

  const SemanticType copyField =
      SemanticType::builtin(BuiltinTypeKind::Float64);
  const std::array fields{copyField};
  const auto semanticsA = universe.finalizeNominalType(*instA, fields);
  const auto semanticsB = universe.finalizeNominalType(*instB, fields);
  bool ok = expect(semanticsA.has_value() && semanticsB.has_value());
  ok &= expect(*semanticsA ==
               TypeSemantics{AssignmentMode::Copy, false});
  ok &= expect(universe.nominalSemanticsOf(*instA) ==
               universe.nominalSemanticsOf(*instB));
  ok &= expect(SemanticType::nominal(*instA) !=
               SemanticType::nominal(*instB));

  // Finalization is one-shot: a second attempt can never rewrite the
  // committed semantics.
  const std::array moveFields{
      SemanticType::builtin(BuiltinTypeKind::VectorFloat64)};
  ok &= expect(
      !universe.finalizeNominalType(*instA, moveFields).has_value());
  ok &= expect(universe.nominalSemanticsOf(*instA) ==
               TypeSemantics{AssignmentMode::Copy, false});
  return ok;
}

// Derived semantics come from the resolved field schema only: an
// all-Copy schema derives Copy/no-cleanup, a Move/cleanup field derives
// Move/cleanup, and an empty schema derives Copy/no-cleanup.
bool finalizeDerivesFromFieldSchema() {
  TypeUniverse universe;

  const auto copyDecl = universe.declareNominalType();
  const auto copyInst = universe.canonicalInstance(copyDecl);
  const std::array copyFields{
      SemanticType::builtin(BuiltinTypeKind::Float64),
      SemanticType::builtin(BuiltinTypeKind::Int64),
      SemanticType::builtin(BuiltinTypeKind::Bool)};
  bool ok = expect(
      universe.finalizeNominalType(*copyInst, copyFields) ==
      TypeSemantics{AssignmentMode::Copy, false});

  const auto moveDecl = universe.declareNominalType();
  const auto moveInst = universe.canonicalInstance(moveDecl);
  const std::array moveFields{
      SemanticType::builtin(BuiltinTypeKind::Float64),
      SemanticType::builtin(BuiltinTypeKind::VectorFloat64)};
  ok &= expect(
      universe.finalizeNominalType(*moveInst, moveFields) ==
      TypeSemantics{AssignmentMode::Move, true});

  const auto emptyDecl = universe.declareNominalType();
  const auto emptyInst = universe.canonicalInstance(emptyDecl);
  ok &= expect(universe.finalizeNominalType(*emptyInst, {}) ==
               TypeSemantics{AssignmentMode::Copy, false});
  return ok;
}

// A nominal field whose own finalization has not completed makes the
// enclosing finalization unavailable -- dependency order is enforced,
// and a by-value recursive component can never be finalized.
bool finalizeRequiresFinalizedNominalFields() {
  TypeUniverse universe;
  const auto innerDecl = universe.declareNominalType();
  const auto innerInst = universe.canonicalInstance(innerDecl);
  const auto outerDecl = universe.declareNominalType();
  const auto outerInst = universe.canonicalInstance(outerDecl);

  // Inner is not finalized yet: outer cannot derive.
  const std::array outerFields{SemanticType::nominal(*innerInst)};
  bool ok = expect(
      !universe.finalizeNominalType(*outerInst, outerFields)
           .has_value());
  ok &= expect(!universe.typeSemantics(SemanticType::nominal(*outerInst))
                    .has_value());

  // Finalize inner first: outer now derives through it.
  ok &= expect(universe.finalizeNominalType(*innerInst, {}) ==
               TypeSemantics{AssignmentMode::Copy, false});
  ok &= expect(
      universe.finalizeNominalType(*outerInst, outerFields) ==
      TypeSemantics{AssignmentMode::Copy, false});

  // A direct by-value self-reference can never finalize: the instance's
  // own semantics are permanently unavailable to itself.
  const auto selfDecl = universe.declareNominalType();
  const auto selfInst = universe.canonicalInstance(selfDecl);
  const std::array selfFields{SemanticType::nominal(*selfInst)};
  ok &= expect(
      !universe.finalizeNominalType(*selfInst, selfFields).has_value());
  ok &= expect(!universe.typeSemantics(SemanticType::nominal(*selfInst))
                    .has_value());
  return ok;
}

// Builtin semantics through the universe agree with the frozen intrinsic
// table: the migration changed authority, not behavior.
bool builtinSemanticsThroughUniverseMatchFrozenTable() {
  TypeUniverse universe;
  bool ok = expect(
      universe.typeSemantics(
          SemanticType::builtin(BuiltinTypeKind::Float64)) ==
      TypeSemantics{AssignmentMode::Copy, false});
  ok &= expect(
      universe.typeSemantics(
          SemanticType::builtin(BuiltinTypeKind::Int64)) ==
      TypeSemantics{AssignmentMode::Copy, false});
  ok &= expect(
      universe.typeSemantics(
          SemanticType::builtin(BuiltinTypeKind::Bool)) ==
      TypeSemantics{AssignmentMode::Copy, false});
  ok &= expect(
      universe.typeSemantics(
          SemanticType::builtin(BuiltinTypeKind::VectorFloat64)) ==
      TypeSemantics{AssignmentMode::Move, true});
  return ok;
}

// Adversarial 8/9: assignment/cleanup queries over an unresolved or
// unknown type return unavailable, never a guessed Copy and never a
// guessed no-cleanup.
bool unknownTypeSemanticsAreUnavailableNotGuessed() {
  TypeUniverse universe;
  const auto declaration = universe.declareNominalType();
  const auto instance = universe.canonicalInstance(declaration);

  // Schema never completed: semantics unavailable.
  const auto unresolved =
      universe.typeSemantics(SemanticType::nominal(*instance));
  bool ok = expect(!unresolved.has_value());

  // No TypeUniverse at all: intrinsic query cannot invent semantics.
  ok &= expect(!intrinsicTypeSemantics(SemanticType::nominal(*instance))
                    .has_value());
  return ok;
}

// Adversarial 10: SemanticType equality is pure value equality over the
// identity payload. Two separately constructed SemanticType values with
// the same identity compare equal; pointer identity plays no role.
bool semanticTypeEqualityIsValueBased() {
  TypeUniverse universe;
  const auto declaration = universe.declareNominalType();
  const auto instance = universe.canonicalInstance(declaration);

  const auto lhs = SemanticType::nominal(*instance);
  const auto rhs = SemanticType::nominal(*instance);
  bool ok = expect(&lhs != &rhs);
  ok &= expect(lhs == rhs);
  ok &= expect(!(lhs < rhs) && !(rhs < lhs));

  const auto builtinLhs =
      SemanticType::builtin(BuiltinTypeKind::Float64);
  const auto builtinRhs =
      SemanticType::builtin(BuiltinTypeKind::Float64);
  ok &= expect(builtinLhs == builtinRhs);
  return ok;
}

// Adversarial 6 (semantic half): the universe API can only express
// builtin or registered-nominal semantic types. There is no API surface
// that turns an external representation (string, MLIR type, layout)
// into a SemanticType; the only string/keyed mapping in the tree is the
// MLIR adapter translator, which emits Builtin(...) exclusively and
// errors out otherwise. This test documents the API-level invariant.
bool universeExposesNoRepresentationKeyedConstruction() {
  static_assert(
      !std::is_constructible_v<SemanticType, const char*>);
  static_assert(
      !std::is_constructible_v<SemanticType, std::uint64_t>);
  static_assert(
      !std::is_constructible_v<SemanticType, TypeUniverseId>);
  static_assert(
      !std::is_constructible_v<SemanticType, TypeDeclarationId>);
  static_assert(
      !std::is_constructible_v<SemanticType, NominalTypeInstanceId>);
  return expect(true);
}

} // namespace

int main() {
  bool ok = true;
  ok &= distinctEmptyDeclarationsAreDistinctTypes();
  ok &= emptyNominalIsDistinctFromBuiltins();
  ok &= collidingNumericPayloadsStayDistinct();
  ok &= nominalWrapperIsNotBuiltinFloat64();
  ok &= canonicalInstanceIsStablePerDeclaration();
  ok &= declarationExistsBeforeSemanticsResolution();
  ok &= unknownInstanceIsDetectedNotUndefined();
  ok &= foreignDeclarationCannotInstantiate();
  ok &= declarationAllocationIsUnique();
  ok &= crossDomainDeclarationCollisionIsNotEqual();
  ok &= crossDomainInstanceCollisionIsNotEqual();
  ok &= foreignDomainIdsAreRejectedEverywhere();
  ok &= builtinIdentityIsDomainIndependent();
  ok &= everyUniverseGetsUniqueProcessDomain();
  ok &= manyUniversesStayUnique();
  ok &= claimPrimitiveExhaustionIsExplicit();
  ok &= concurrentClaimsNeverDuplicate();
  ok &= freshDomainsReplayLocalSequenceNotIdentity();
  ok &= orderingIsDomainThenLocal();
  ok &= identicalSemanticsDoNotMergeIdentity();
  ok &= finalizeDerivesFromFieldSchema();
  ok &= finalizeRequiresFinalizedNominalFields();
  ok &= builtinSemanticsThroughUniverseMatchFrozenTable();
  ok &= unknownTypeSemanticsAreUnavailableNotGuessed();
  ok &= semanticTypeEqualityIsValueBased();
  ok &= universeExposesNoRepresentationKeyedConstruction();

  if (!ok || failureCount != 0) {
    std::cerr << "TYPE_UNIVERSE_FAIL assertions=" << assertionCount
              << " failures=" << failureCount << "\n";
    return 1;
  }

  std::cout << "TYPE_UNIVERSE_PASS assertions=" << assertionCount
            << "\n";
  return 0;
}
