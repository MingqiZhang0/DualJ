#include "DualJ/Runtime/ExactAlgebraicValue.h"

#include <cstdint>
#include <iostream>
#include <limits>
#include <source_location>
#include <string>

using namespace dualj::runtime;
using namespace dualj::semantics;

// N2 Gate A substrate: EXACT PRESENTATION of ExactAlgebraicValue.
//
// PRESENTATION != APPROXIMATION: every expected text below is the
// canonical exact spelling of the mathematical value. No decimal point,
// no exponent, no rounding, no FLINT debug/stdout formatting anywhere on
// this path — the renderer is DualJ-owned text built from the canonical
// exact representation (reduced fmpq / primitive minimal polynomial /
// the (a + b*sqrt(c))/q quadratic tuple with minimal squarefree c).
//
// Rational law: canonical p/q — reduced, positive denominator, q == 1
// prints p alone, arbitrary precision (never routed through Int64).
// Irrational law: pretty quadratic subset when the degree-2 canonical
// tuple exists, else the total exact fallback root(P, k) with P the
// primitive minimal polynomial and k the 1-based index among its real
// roots in increasing order. Presentation is provenance-independent: it
// is a function of the mathematical value only.

namespace {

std::size_t assertions = 0;
std::size_t failures = 0;

bool expect(bool condition,
            std::source_location where = std::source_location::current()) {
  ++assertions;
  if (!condition) {
    ++failures;
    std::cerr << "failed exact-presentation assertion at " << where.line()
              << "\n";
  }
  return condition;
}

// The value and its classification survive presentation untouched:
// presentation observes; it never mutates, reclassifies, or mints
// evidence.
void expectStable(const ExactAlgebraicValue &value, bool wasRational) {
  expect(value.isReal());
  expect(value.isRational() == wasRational);
  expect(classifyExactAlgebraic(value) ==
         (wasRational ? ExactRealClassification::Rational
                      : ExactRealClassification::Irrational));
}

// Present twice: rendering is deterministic and does not consume or
// modify the value.
void expectPresentation(const ExactAlgebraicValue &value,
                        const std::string &expected, bool wasRational) {
  const std::string first = value.exactPresentation();
  const std::string second = value.exactPresentation();
  expect(first == expected);
  expect(second == expected);
  expect(first == second);
  // The returned text is DualJ-owned: it survives further backend churn
  // and the destruction of the source value's peers.
  ExactAlgebraicValue churn = ExactAlgebraicValue::sqrtOfUnsigned(2);
  churn = churn.multiply(churn);
  expect(first == expected);
  expectStable(value, wasRational);
}

} // namespace

int main() {
  // Rational: zero.
  expectPresentation(ExactAlgebraicValue::rational(0, 7), "0",
                     /*wasRational=*/true);

  // Rational: positive/negative integers (q == 1 prints p alone).
  expectPresentation(ExactAlgebraicValue::integer(2), "2",
                     /*wasRational=*/true);
  expectPresentation(ExactAlgebraicValue::integer(-2), "-2",
                     /*wasRational=*/true);
  expectPresentation(ExactAlgebraicValue::rational(4, 2), "2",
                     /*wasRational=*/true);

  // Rational: proper fraction, reduced.
  expectPresentation(ExactAlgebraicValue::rational(2, 3), "2/3",
                     /*wasRational=*/true);
  expectPresentation(ExactAlgebraicValue::rational(4, 6), "2/3",
                     /*wasRational=*/true);

  // Rational: negative fraction — the sign lives on the numerator;
  // denominator normalization: 2/-3 and -4/6 both render -2/3.
  expectPresentation(ExactAlgebraicValue::rational(-2, 3), "-2/3",
                     /*wasRational=*/true);
  expectPresentation(ExactAlgebraicValue::rational(2, -3), "-2/3",
                     /*wasRational=*/true);
  expectPresentation(ExactAlgebraicValue::rational(-4, 6), "-2/3",
                     /*wasRational=*/true);

  // Rational: arbitrary precision — never truncated to Int64.
  // 2^63 and 2^126 exceed the Int64 range; the text is exact.
  {
    const auto twoTo63 = ExactAlgebraicValue::integer(
                             std::numeric_limits<std::int64_t>::max())
                             .add(ExactAlgebraicValue::integer(1));
    expectPresentation(twoTo63, "9223372036854775808",
                       /*wasRational=*/true);
    expectPresentation(twoTo63.multiply(twoTo63),
                       "85070591730234615865843651857942052864",
                       /*wasRational=*/true);
    // Arbitrary-precision fraction: (3/7) * 2^63, already reduced.
    const auto bigFraction =
        ExactAlgebraicValue::rational(3, 7).multiply(twoTo63);
    expectPresentation(bigFraction, "27670116110564327424/7",
                       /*wasRational=*/true);
  }

  // Irrational pretty quadratic subset: sqrt(2), -sqrt(2), sqrt(6).
  expectPresentation(ExactAlgebraicValue::sqrtOfUnsigned(2), "sqrt(2)",
                     /*wasRational=*/false);
  expectPresentation(ExactAlgebraicValue::integer(0).subtract(
                         ExactAlgebraicValue::sqrtOfUnsigned(2)),
                     "-sqrt(2)", /*wasRational=*/false);
  expectPresentation(ExactAlgebraicValue::sqrtOfUnsigned(6), "sqrt(6)",
                     /*wasRational=*/false);

  // Provenance independence: sqrt(2) * sqrt(3) presents the mathematical
  // value sqrt(6), never a replay of the source expression.
  expectPresentation(ExactAlgebraicValue::sqrtOfUnsigned(2).multiply(
                         ExactAlgebraicValue::sqrtOfUnsigned(3)),
                     "sqrt(6)", /*wasRational=*/false);

  // Quadratic subset canonical forms: minimal squarefree radicand,
  // content reduction, coefficient/denominator suppression.
  expectPresentation(ExactAlgebraicValue::sqrtOfUnsigned(8), "2*sqrt(2)",
                     /*wasRational=*/false);
  expectPresentation(ExactAlgebraicValue::sqrtOfUnsigned(5).multiply(
                         ExactAlgebraicValue::rational(1, 2)),
                     "sqrt(5)/2", /*wasRational=*/false);
  // (1 + sqrt(5))/2 — the golden ratio, with parentheses.
  expectPresentation(ExactAlgebraicValue::rational(1, 2).add(
                         ExactAlgebraicValue::sqrtOfUnsigned(5).multiply(
                             ExactAlgebraicValue::rational(1, 2))),
                     "(1 + sqrt(5))/2", /*wasRational=*/false);

  // Total exact fallback for a higher-degree algebraic irrational:
  // sqrt(2) + sqrt(3) has primitive minimal polynomial x^4 - 10*x^2 + 1
  // with four real roots; sqrt(2) + sqrt(3) is the largest, index 4.
  expectPresentation(ExactAlgebraicValue::sqrtOfUnsigned(2).add(
                         ExactAlgebraicValue::sqrtOfUnsigned(3)),
                     "root(x^4 - 10*x^2 + 1, 4)", /*wasRational=*/false);

  // NO-APPROXIMATION EVIDENCE: exact presentations of irrational values
  // contain no decimal point and no exponent marker; they are the exact
  // canonical forms asserted above, byte for byte.
  {
    const std::string sqrt2 =
        ExactAlgebraicValue::sqrtOfUnsigned(2).exactPresentation();
    expect(sqrt2.find('.') == std::string::npos);
    expect(sqrt2.find('e') == std::string::npos);
    expect(sqrt2.find('E') == std::string::npos);
    const std::string fallback =
        ExactAlgebraicValue::sqrtOfUnsigned(2)
            .add(ExactAlgebraicValue::sqrtOfUnsigned(3))
            .exactPresentation();
    expect(fallback.find('.') == std::string::npos);
  }

  std::cerr << "EXACT_PRESENTATION_PASS assertions=" << assertions
            << " failures=" << failures << "\n";
  return failures == 0 ? 0 : 1;
}
