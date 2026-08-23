#include "DualJ/Runtime/ExactAlgebraicValue.h"

#include <iostream>
#include <source_location>
#include <utility>

using namespace dualj::runtime;
using namespace dualj::semantics;

// Exact algebraic runtime substrate (N1.2, PATH B): API-level proof of
// the exact carrier, the real-only evidence law, evidence-vs-authority
// validation, RAII lifecycle, and Copy behavior. No DualJ source syntax
// constructs these values yet; source execution remains HOLD. Every
// classification here is decided by the canonical exact representation
// (unique reduced minimal polynomial + isolating interval) — there is
// no epsilon, no tolerance, and no floating-point anywhere on this path.

namespace {

std::size_t assertions = 0;
std::size_t failures = 0;

bool expect(bool condition,
            std::source_location where = std::source_location::current()) {
  ++assertions;
  if (!condition) {
    ++failures;
    std::cerr << "failed exact-algebraic-backend assertion at "
              << where.line() << "\n";
  }
  return condition;
}

constexpr SemanticType rational =
    SemanticType::builtin(BuiltinTypeKind::Rational);
constexpr SemanticType irrational =
    SemanticType::builtin(BuiltinTypeKind::Irrational);

} // namespace

int main() {
  // 1. RAII lifecycle: construction, move, copy-assignment, and
  // destruction run through the backend init/clear lifecycle exactly
  // once per object. Exercise churn so double-clear / use-after-clear
  // would surface immediately.
  {
    for (int i = 0; i < 1000; ++i) {
      ExactAlgebraicValue a = ExactAlgebraicValue::sqrtOfUnsigned(2);
      ExactAlgebraicValue b = std::move(a);
      ExactAlgebraicValue c = ExactAlgebraicValue::integer(0);
      c = b;
      ExactAlgebraicValue d = c;
      expect(d.mathematicallyEquals(ExactAlgebraicValue::sqrtOfUnsigned(2)));
    }
  }

  // 2. Exact Rational classification: 1/2 is real and rational.
  {
    const auto half = ExactAlgebraicValue::rational(1, 2);
    expect(half.isReal());
    expect(half.isRational());
    expect(half.algebraicDegree() == 1);
    expect(classifyExactAlgebraic(half) == ExactRealClassification::Rational);
    const auto extracted = half.toRationalInt64();
    expect(extracted.has_value() && extracted->first == 1 &&
           extracted->second == 2);
  }

  // 3. Exact real Irrational classification: sqrt(2) is real and NOT
  // rational. Degree is explanatory evidence (2), never the test itself.
  {
    const auto sqrt2 = ExactAlgebraicValue::sqrtOfUnsigned(2);
    expect(sqrt2.isReal());
    expect(!sqrt2.isRational());
    expect(sqrt2.algebraicDegree() == 2);
    expect(classifyExactAlgebraic(sqrt2) ==
           ExactRealClassification::Irrational);
    expect(!sqrt2.toRationalInt64().has_value());
  }

  // 4. sqrt(2) * sqrt(2) is EXACTLY 2: real, rational, and equal to the
  // integer 2. No tolerance; the exact classifier proves it.
  {
    const auto sqrt2 = ExactAlgebraicValue::sqrtOfUnsigned(2);
    const auto product = sqrt2.multiply(sqrt2);
    expect(product.isReal());
    expect(product.isRational());
    expect(product.mathematicallyEquals(ExactAlgebraicValue::integer(2)));
    expect(classifyExactAlgebraic(product) ==
           ExactRealClassification::Rational);
    const auto extracted = product.toRationalInt64();
    expect(extracted.has_value() && extracted->first == 2 &&
           extracted->second == 1);
  }

  // 5. sqrt(2) * sqrt(3) is EXACTLY sqrt(6): real and irrational.
  {
    const auto sqrt2 = ExactAlgebraicValue::sqrtOfUnsigned(2);
    const auto sqrt3 = ExactAlgebraicValue::sqrtOfUnsigned(3);
    const auto product = sqrt2.multiply(sqrt3);
    expect(product.isReal());
    expect(!product.isRational());
    expect(product.mathematicallyEquals(
        ExactAlgebraicValue::sqrtOfUnsigned(6)));
    expect(classifyExactAlgebraic(product) ==
           ExactRealClassification::Irrational);
  }

  // 6. ADVERSARIAL: i is algebraic degree 2 but NOT real. It belongs to
  // NEITHER DualJ Rational nor DualJ Irrational: classification is
  // NonReal (an invalid runtime-domain state), never Irrational, and
  // branch commit rejects it against any authorized verdict.
  {
    const auto i = ExactAlgebraicValue::imaginaryUnit();
    expect(!i.isReal());
    expect(!i.isRational());
    expect(i.algebraicDegree() == 2);
    expect(classifyExactAlgebraic(i) == ExactRealClassification::NonReal);
    expect(classifyExactAlgebraic(i) != ExactRealClassification::Irrational);
    const auto ordinaryCommit = commitExactBranch(
        i, NumericBinaryOperationVerdict::ordinary(rational));
    expect(ordinaryCommit.status ==
           ExactBranchCommitStatus::NonRealCandidate);
    expect(!ordinaryCommit.branch.has_value());
    const auto forkCommit = commitExactBranch(
        i, NumericBinaryOperationVerdict::fork(rational, irrational));
    expect(forkCommit.status == ExactBranchCommitStatus::NonRealCandidate);
  }

  // 7. Evidence validation: the evidence branch must belong to the
  // statically authorized verdict. sqrt(2) under an Ordinary(Rational)
  // verdict is an invariant violation (EvidenceOutsideAuthority) — the
  // runtime NEVER widens a contract to fit evidence.
  {
    const auto sqrt2 = ExactAlgebraicValue::sqrtOfUnsigned(2);
    const auto bad = commitExactBranch(
        sqrt2, NumericBinaryOperationVerdict::ordinary(rational));
    expect(bad.status == ExactBranchCommitStatus::EvidenceOutsideAuthority);
    expect(!bad.branch.has_value());
    const auto good = commitExactBranch(
        sqrt2, NumericBinaryOperationVerdict::ordinary(irrational));
    expect(good.status == ExactBranchCommitStatus::Committed);
    expect(good.branch.has_value() && *good.branch == irrational);
  }

  // 8. Q * Q stays Ordinary(Q): exact rational candidates commit to the
  // closed verdict; the authorized fork {Q, I} accepts BOTH evidenced
  // branches exactly as authorized.
  {
    const auto two = ExactAlgebraicValue::integer(2);
    const auto closedCommit = commitExactBranch(
        two, NumericBinaryOperationVerdict::ordinary(rational));
    expect(closedCommit.status == ExactBranchCommitStatus::Committed);
    expect(closedCommit.branch.has_value() &&
           *closedCommit.branch == rational);
    const auto fork = NumericBinaryOperationVerdict::fork(rational,
                                                          irrational);
    const auto rationalCommit = commitExactBranch(two, fork);
    expect(rationalCommit.status == ExactBranchCommitStatus::Committed);
    expect(rationalCommit.branch.has_value() &&
           *rationalCommit.branch == rational);
    const auto irrationalCommit =
        commitExactBranch(ExactAlgebraicValue::sqrtOfUnsigned(2), fork);
    expect(irrationalCommit.status == ExactBranchCommitStatus::Committed);
    expect(irrationalCommit.branch.has_value() &&
           *irrationalCommit.branch == irrational);
    // Validation is against the DECLARED alternatives only: a Rational
    // candidate commits to the Rational branch of any verdict that
    // declares one, regardless of what the other declared branch is.
    const auto outside = commitExactBranch(
        two, NumericBinaryOperationVerdict::fork(
                 rational, SemanticType::builtin(BuiltinTypeKind::Int64)));
    expect(outside.status == ExactBranchCommitStatus::Committed);
    expect(outside.branch.has_value() && *outside.branch == rational);
  }

  // 9/10. Copy behavior: a copy is mathematically equal but an
  // independent object; assigning elsewhere never mutates the source.
  // Mathematical equality is not object identity.
  {
    const auto sqrt2 = ExactAlgebraicValue::sqrtOfUnsigned(2);
    ExactAlgebraicValue copy = sqrt2;
    expect(copy.mathematicallyEquals(sqrt2));
    copy = ExactAlgebraicValue::sqrtOfUnsigned(3);
    expect(!copy.mathematicallyEquals(sqrt2));
    expect(sqrt2.mathematicallyEquals(
        ExactAlgebraicValue::sqrtOfUnsigned(2)));
    // Two independently constructed sqrt(2)s are equal as values but
    // are distinct objects — the substrate never collapses identity
    // into mathematical equality.
    const auto another = ExactAlgebraicValue::sqrtOfUnsigned(2);
    expect(another.mathematicallyEquals(sqrt2));
    expect(&another != &sqrt2);
  }

  // Add/subtract exactness spot checks: sqrt(2) + (1 - sqrt(2)) is
  // EXACTLY 1 (the I + I fork witness from the authority table).
  {
    const auto sqrt2 = ExactAlgebraicValue::sqrtOfUnsigned(2);
    const auto one = ExactAlgebraicValue::integer(1);
    const auto sum = sqrt2.add(one.subtract(sqrt2));
    expect(sum.isReal());
    expect(sum.isRational());
    expect(sum.mathematicallyEquals(one));
  }

  std::cerr << "EXACT_ALGEBRAIC_BACKEND_PASS assertions=" << assertions
            << " failures=" << failures << "\n";
  return failures == 0 ? 0 : 1;
}
