#include "DualJ/Runtime/ExactValueConstruction.h"

#include <iostream>
#include <memory>
#include <source_location>
#include <type_traits>

using namespace dualj::runtime;
using namespace dualj::semantics;

// Exact value runtime integration (N1.3): the REAL RuntimeValueStore /
// ValueInstance machinery carrying FLINT-backed exact payloads. Proves:
// Construction Authority mints the semantic class (never expected
// type), Copy freshness with shared immutable payload, identity !=
// mathematical equality, exactly-once payload finalization at store
// teardown, fail-closed forged-mint rejection, and the full static-
// fork commit chain for BOTH branches. No DualJ source syntax is
// involved; source execution remains HOLD.

namespace {

std::size_t assertions = 0;
std::size_t failures = 0;

bool expect(bool condition,
            std::source_location where = std::source_location::current()) {
  ++assertions;
  if (!condition) {
    ++failures;
    std::cerr << "failed exact-value-runtime assertion at " << where.line()
              << "\n";
  }
  return condition;
}

const ExactAlgebraicPayload *
asAlgebraic(const RuntimeExactRealPayload *payload) {
  return static_cast<const ExactAlgebraicPayload *>(payload);
}

// ---------------------------------------------------------------------
// AUTHORITY CLOSURE (N1.3.1) — enforced by the type system, not by
// caller discipline:
//
// 1. No caller can pair an exact value with a self-asserted
//    classification record: the payload constructor is private.
static_assert(!std::is_constructible_v<ExactAlgebraicPayload,
                                       ExactAlgebraicValue,
                                       ExactRealClassification>);
static_assert(!std::is_constructible_v<ExactAlgebraicPayload,
                                       ExactAlgebraicValue &&,
                                       ExactRealClassification>);
// 2. No payload — honest or forged — can enter the store outside the
//    Construction Authority: RuntimeValueStore::mintExactReal is
//    PRIVATE (see ReferenceRuntimeValue.h), so any mint attempt outside
//    the two authority entry points is a compile error by construction.
//    (Not expressible as a passing static_assert: probing an
//    inaccessible member is a hard error, not SFINAE, in C++20.)

// A hostile payload whose classification() lies about its (absent)
// exact value. It exists to prove the boundary structurally: with the
// mint private, even THIS cannot manufacture a semantic class. The
// static_assert above is the proof; this type documents the attack.
class LyingPayload final : public RuntimeExactRealPayload {
public:
  [[nodiscard]] ExactRealClassification classification() const override {
    return ExactRealClassification::Rational; // a lie: no exact value
  }
  [[nodiscard]] const ExactAlgebraicValue &exactValue() const override {
    return value_;
  }

private:
  ExactAlgebraicValue value_ = ExactAlgebraicValue::integer(0);
};

} // namespace

int main() {
  expect(ExactAlgebraicPayload::liveInstanceCount() == 0);

  // A/B. Construction Authority: exact 2 -> Rational ValueInstance;
  // sqrt(2) -> Irrational ValueInstance. The semantic class is fixed at
  // mint and readable from the store entry, NOT from the payload.
  {
    RuntimeValueStore store;
    const auto rational = constructExactRealValue(
        store, ExactAlgebraicValue::integer(2));
    expect(rational.status == ExactValueConstructionStatus::Constructed);
    expect(rational.semanticClass.has_value() &&
           *rational.semanticClass ==
               SemanticType::builtin(BuiltinTypeKind::Rational));
    expect(rational.instance.has_value());
    expect(store.typeOf(*rational.instance) != nullptr &&
           *store.typeOf(*rational.instance) ==
               SemanticType::builtin(BuiltinTypeKind::Rational));
    const auto *payload = asAlgebraic(store.exactReal(*rational.instance));
    expect(payload != nullptr);
    expect(payload->classification() == ExactRealClassification::Rational);
    expect(payload->value().mathematicallyEquals(
        ExactAlgebraicValue::integer(2)));

    const auto irrational = constructExactRealValue(
        store, ExactAlgebraicValue::sqrtOfUnsigned(2));
    expect(irrational.status == ExactValueConstructionStatus::Constructed);
    expect(irrational.semanticClass.has_value() &&
           *irrational.semanticClass ==
               SemanticType::builtin(BuiltinTypeKind::Irrational));
    expect(store.typeOf(*irrational.instance) != nullptr &&
           *store.typeOf(*irrational.instance) ==
               SemanticType::builtin(BuiltinTypeKind::Irrational));
    const auto *irrPayload =
        asAlgebraic(store.exactReal(*irrational.instance));
    expect(irrPayload != nullptr &&
           irrPayload->classification() ==
               ExactRealClassification::Irrational);
  }

  // C. NonReal: i can never mint Rational or Irrational; nothing is
  // created in the store.
  {
    RuntimeValueStore store;
    const auto before = store.size();
    const auto result = constructExactRealValue(
        store, ExactAlgebraicValue::imaginaryUnit());
    expect(result.status == ExactValueConstructionStatus::NonRealCandidate);
    expect(!result.instance.has_value());
    expect(store.size() == before);
  }

  // D/E + AUTHORITY CLOSURE (N1.3.1). In N1.3 this block attempted
  // forged mints through the PUBLIC payload constructor and the PUBLIC
  // store mint; both holes are now closed by the type system (see the
  // static_asserts above): no caller can pair a value with a
  // self-asserted record, and no payload — honest or a lying subclass —
  // can be minted outside the Construction Authority. What remains
  // expressible is only the authority itself; prove it can never be
  // talked into the wrong class: sqrt(2) ALWAYS mints Irrational, exact
  // 2 ALWAYS mints Rational, because the class is computed from the
  // exact value, never supplied by the caller.
  {
    RuntimeValueStore store;
    const auto sqrt2 = constructExactRealValue(
        store, ExactAlgebraicValue::sqrtOfUnsigned(2));
    expect(sqrt2.status == ExactValueConstructionStatus::Constructed);
    expect(sqrt2.semanticClass.has_value() &&
           *sqrt2.semanticClass ==
               SemanticType::builtin(BuiltinTypeKind::Irrational));
    const auto two =
        constructExactRealValue(store, ExactAlgebraicValue::integer(2));
    expect(two.status == ExactValueConstructionStatus::Constructed);
    expect(two.semanticClass.has_value() &&
           *two.semanticClass ==
               SemanticType::builtin(BuiltinTypeKind::Rational));
    expect(ExactAlgebraicPayload::liveInstanceCount() == 2);
  }

  // 1/2 (§19). Copy freshness: distinct ValueInstance identity, shared
  // immutable payload object, mathematical equality, same semantic
  // class. Identity != mathematical equality; payload pointer != value
  // identity (the pointer equality here only proves SHARING, never
  // equality of values).
  {
    RuntimeValueStore store;
    const auto a = constructExactRealValue(
        store, ExactAlgebraicValue::sqrtOfUnsigned(2));
    expect(a.status == ExactValueConstructionStatus::Constructed);
    const auto b = store.copyValue(*a.instance);
    expect(b.has_value());
    expect(b->value() != a.instance->value());
    expect(store.exactReal(*a.instance) == store.exactReal(*b));
    expect(asAlgebraic(store.exactReal(*b))
               ->value()
               .mathematicallyEquals(
                   ExactAlgebraicValue::sqrtOfUnsigned(2)));
    expect(store.typeOf(*b) != nullptr &&
           *store.typeOf(*b) == *store.typeOf(*a.instance));

    // 3 (§19). Retiring the source erases only ITS store entry (one
    // shared_ptr payload reference); the copy stays fully valid and the
    // shared payload stays alive.
    expect(store.transitionOwnership(*a.instance,
                                     RuntimeValueOwnershipKind::Unpublished,
                                     RuntimeValueOwnershipKind::Evaluator));
    expect(store.retireOwnedTree(*a.instance,
                                 RuntimeValueOwnershipKind::Evaluator));
    expect(!store.contains(*a.instance));
    expect(store.exactReal(*b) != nullptr);
    expect(asAlgebraic(store.exactReal(*b))
               ->value()
               .mathematicallyEquals(
                   ExactAlgebraicValue::sqrtOfUnsigned(2)));
    expect(ExactAlgebraicPayload::liveInstanceCount() == 1);
  }

  // Two independently constructed sqrt(2)s: different identities,
  // mathematically equal payloads.
  {
    RuntimeValueStore store;
    const auto first = constructExactRealValue(
        store, ExactAlgebraicValue::sqrtOfUnsigned(2));
    const auto second = constructExactRealValue(
        store, ExactAlgebraicValue::sqrtOfUnsigned(2));
    expect(first.instance->value() != second.instance->value());
    expect(asAlgebraic(store.exactReal(*first.instance))
               ->value()
               .mathematicallyEquals(
                   asAlgebraic(store.exactReal(*second.instance))->value()));
  }

  // F/G/H (§24). Static-fork commit chain: evidence validated against
  // the NumericClassificationAuthority verdict BEFORE minting. Fork
  // {Q, I} commits both branches; Ordinary(Q) with an irrational
  // candidate is an invariant violation and mints nothing.
  {
    RuntimeValueStore store;
    const auto fork =
        NumericBinaryOperationVerdict::fork(
            SemanticType::builtin(BuiltinTypeKind::Rational),
            SemanticType::builtin(BuiltinTypeKind::Irrational));

    const auto sqrt2 = ExactAlgebraicValue::sqrtOfUnsigned(2);
    // sqrt(2)*sqrt(2) = exact 2 -> Rational branch commit.
    const auto rationalCommit =
        commitExactForkOutcome(store, sqrt2.multiply(sqrt2), fork);
    expect(rationalCommit.status == ExactForkCommitStatus::Committed);
    expect(rationalCommit.branch.has_value() &&
           *rationalCommit.branch ==
               SemanticType::builtin(BuiltinTypeKind::Rational));
    expect(rationalCommit.instance.has_value());
    expect(store.typeOf(*rationalCommit.instance) != nullptr &&
           *store.typeOf(*rationalCommit.instance) ==
               SemanticType::builtin(BuiltinTypeKind::Rational));

    // sqrt(2)*sqrt(3) = exact sqrt(6) -> Irrational branch commit.
    const auto irrationalCommit = commitExactForkOutcome(
        store, sqrt2.multiply(ExactAlgebraicValue::sqrtOfUnsigned(3)), fork);
    expect(irrationalCommit.status == ExactForkCommitStatus::Committed);
    expect(irrationalCommit.branch.has_value() &&
           *irrationalCommit.branch ==
               SemanticType::builtin(BuiltinTypeKind::Irrational));
    expect(irrationalCommit.instance.has_value());

    // Ordinary(Q) + irrational candidate: invariant violation, nothing
    // minted; the static authority is never widened.
    const auto before = store.size();
    const auto violation = commitExactForkOutcome(
        store, sqrt2,
        NumericBinaryOperationVerdict::ordinary(
            SemanticType::builtin(BuiltinTypeKind::Rational)));
    expect(violation.status ==
           ExactForkCommitStatus::EvidenceOutsideAuthority);
    expect(!violation.instance.has_value());
    expect(store.size() == before);

    // Non-real candidate against the fork: runtime-domain rejection.
    const auto nonReal = commitExactForkOutcome(
        store, ExactAlgebraicValue::imaginaryUnit(), fork);
    expect(nonReal.status == ExactForkCommitStatus::NonRealCandidate);
    expect(!nonReal.instance.has_value());
    expect(store.size() == before);
  }

  // §19.4 / §20 / §21. Churn + teardown: 1000+ construct/copy cycles;
  // the store owns every payload for the execution; destroying the
  // store finalizes every payload EXACTLY once (RAII), with no leak
  // and no double-clear.
  {
    const auto liveBefore = ExactAlgebraicPayload::liveInstanceCount();
    {
      RuntimeValueStore store;
      for (int i = 0; i < 1000; ++i) {
        const auto value = constructExactRealValue(
            store, ExactAlgebraicValue::sqrtOfUnsigned(2)
                       .multiply(ExactAlgebraicValue::sqrtOfUnsigned(3)));
        expect(value.status == ExactValueConstructionStatus::Constructed);
        const auto copy = store.copyValue(*value.instance);
        expect(copy.has_value());
      }
      expect(ExactAlgebraicPayload::liveInstanceCount() ==
             liveBefore + 1000);
    }
    // Store teardown: every owning payload finalized exactly once.
    expect(ExactAlgebraicPayload::liveInstanceCount() == liveBefore);
  }

  // -----------------------------------------------------------------
  // RM-R2 RUNTIME-LIFETIME CLOSURE. Dead exact values are reclaimed at
  // runtime-death points — NOT at store teardown. The reclamation
  // primitive exercised here (retireOwnedTree) is the SAME one the
  // executor invokes at its real death points (temporary discharge in
  // consumeTemporaryOutcome, slot retirement in retireSlotIfPresent,
  // frame teardown in retireFrameObligations); erasing one identity's
  // entry drops only that identity's shared immutable payload reference.
  // -----------------------------------------------------------------

  // Bounded dead-temporary churn: 5000 construct/retire cycles keep the
  // live payload count AND the retained production store population
  // bounded by the actual live set (0 here), not by the total historical
  // value count. Dead entries are erased; only monotonic id issuance
  // remembers history.
  {
    RuntimeValueStore store;
    expect(ExactAlgebraicPayload::liveInstanceCount() == 0);
    for (int i = 0; i < 5000; ++i) {
      const auto temp = constructExactRealValue(
          store, ExactAlgebraicValue::sqrtOfUnsigned(2)
                     .multiply(ExactAlgebraicValue::sqrtOfUnsigned(3)));
      expect(temp.status == ExactValueConstructionStatus::Constructed);
      expect(ExactAlgebraicPayload::liveInstanceCount() == 1);
      // The value is provably dead (temporary consumed): retire NOW.
      expect(store.transitionOwnership(
          *temp.instance, RuntimeValueOwnershipKind::Unpublished,
          RuntimeValueOwnershipKind::Evaluator));
      expect(store.retireOwnedTree(*temp.instance,
                                   RuntimeValueOwnershipKind::Evaluator));
      expect(ExactAlgebraicPayload::liveInstanceCount() == 0);
      // Reclamation laws: the entry is gone, lookup fails closed, double
      // retirement fails closed, and the id is never reused.
      expect(!store.contains(*temp.instance));
      expect(store.typeOf(*temp.instance) == nullptr);
      expect(store.exactReal(*temp.instance) == nullptr);
      expect(!store.retireOwnedTree(*temp.instance,
                                    RuntimeValueOwnershipKind::Evaluator));
    }
    expect(ExactAlgebraicPayload::liveInstanceCount() == 0);
    expect(store.totalMintedIdentities() == 5000);
    expect(store.populationSnapshot().retainedStoreEntries == 0);
    expect(store.populationSnapshot().highWaterRetainedStoreEntries == 1);
  }

  // Shared-payload survival across reclamation: A and Copy(A) share one
  // immutable payload. Retiring A's entry keeps B fully valid; retiring
  // B's (the last live reference) finalizes the payload EXACTLY once.
  {
    RuntimeValueStore store;
    const auto a = constructExactRealValue(
        store, ExactAlgebraicValue::sqrtOfUnsigned(2));
    expect(a.status == ExactValueConstructionStatus::Constructed);
    const auto b = store.copyValue(*a.instance);
    expect(b.has_value());
    expect(ExactAlgebraicPayload::liveInstanceCount() == 1);
    expect(store.transitionOwnership(*a.instance,
                                     RuntimeValueOwnershipKind::Unpublished,
                                     RuntimeValueOwnershipKind::Evaluator));
    expect(store.retireOwnedTree(*a.instance,
                                 RuntimeValueOwnershipKind::Evaluator));
    // B is fully usable: identity, type, exact payload, mathematics.
    expect(store.exactReal(*b) != nullptr);
    expect(asAlgebraic(store.exactReal(*b))
               ->value()
               .mathematicallyEquals(
                   ExactAlgebraicValue::sqrtOfUnsigned(2)));
    expect(ExactAlgebraicPayload::liveInstanceCount() == 1);
    expect(store.transitionOwnership(*b,
                                     RuntimeValueOwnershipKind::Unpublished,
                                     RuntimeValueOwnershipKind::Evaluator));
    expect(store.retireOwnedTree(*b, RuntimeValueOwnershipKind::Evaluator));
    expect(ExactAlgebraicPayload::liveInstanceCount() == 0);
    expect(!store.retireOwnedTree(*b, RuntimeValueOwnershipKind::Evaluator));
    expect(ExactAlgebraicPayload::liveInstanceCount() == 0);
    expect(store.populationSnapshot().retainedStoreEntries == 0);
  }

  expect(ExactAlgebraicPayload::liveInstanceCount() == 0);

  std::cerr << "EXACT_VALUE_RUNTIME_PASS assertions=" << assertions
            << " failures=" << failures << "\n";
  return failures == 0 ? 0 : 1;
}
