#include "DualJ/Runtime/ExactAlgebraicValue.h"

// FLINT qqbar is the exact-algebraic backend: an implementation of an
// exact algorithm (unique reduced minimal polynomial in Z[x] plus an
// isolating interval, with precision maintained automatically so that
// all operations are exact). It is a trusted dependency for evidence
// production, never a semantic authority. FLINT headers appear ONLY in
// this translation unit; the public carrier header is backend-agnostic.

#include <flint/arb.h>
#include <flint/fmpq.h>
#include <flint/fmpz.h>
#include <flint/qqbar.h>

#include <bit>
#include <cstdlib>
#include <string>

namespace dualj::runtime {

struct ExactAlgebraicValue::Impl {
  qqbar_t value;

  Impl() { qqbar_init(value); }
  ~Impl() { qqbar_clear(value); }

  Impl(const Impl &) = delete;
  Impl &operator=(const Impl &) = delete;
};

ExactAlgebraicValue::ExactAlgebraicValue(std::unique_ptr<Impl> impl) noexcept
    : impl_(std::move(impl)) {}

ExactAlgebraicValue::ExactAlgebraicValue(const ExactAlgebraicValue &other)
    : impl_(std::make_unique<Impl>()) {
  // Deep exact copy: mathematically equal, physically independent.
  qqbar_set(impl_->value, other.impl_->value);
}

ExactAlgebraicValue::ExactAlgebraicValue(ExactAlgebraicValue &&) noexcept =
    default;

ExactAlgebraicValue &
ExactAlgebraicValue::operator=(const ExactAlgebraicValue &other) {
  if (this != &other)
    qqbar_set(impl_->value, other.impl_->value);
  return *this;
}

ExactAlgebraicValue &
ExactAlgebraicValue::operator=(ExactAlgebraicValue &&) noexcept = default;

ExactAlgebraicValue::~ExactAlgebraicValue() = default;

ExactAlgebraicValue ExactAlgebraicValue::integer(std::int64_t value) {
  auto impl = std::make_unique<Impl>();
  qqbar_set_si(impl->value, value);
  return ExactAlgebraicValue(std::move(impl));
}

ExactAlgebraicValue ExactAlgebraicValue::rational(std::int64_t numerator,
                                                  std::int64_t denominator) {
  if (denominator == 0) {
    // Internal-API precondition violation: fail closed, never fabricate
    // an exact value.
    std::abort();
  }
  auto impl = std::make_unique<Impl>();
  fmpz_t num, den;
  fmpz_init(num);
  fmpz_init(den);
  fmpz_set_si(num, numerator);
  // fmpq_set_si's denominator is UNSIGNED: a negative int64 would
  // silently wrap to a huge positive denominator. Normalize the sign
  // onto the numerator (fmpz, so INT64_MIN magnitudes are safe).
  if (denominator < 0) {
    fmpz_set_ui(den, ~(static_cast<std::uint64_t>(denominator)) + 1u);
    fmpz_neg(num, num);
  } else {
    fmpz_set_ui(den, static_cast<std::uint64_t>(denominator));
  }
  fmpq_t q;
  fmpq_init(q);
  fmpq_set_fmpz_frac(q, num, den);
  fmpq_canonicalise(q);
  qqbar_set_fmpq(impl->value, q);
  fmpq_clear(q);
  fmpz_clear(num);
  fmpz_clear(den);
  return ExactAlgebraicValue(std::move(impl));
}

ExactAlgebraicValue
ExactAlgebraicValue::sqrtOfUnsigned(std::uint64_t radicand) {
  auto impl = std::make_unique<Impl>();
  qqbar_sqrt_ui(impl->value, radicand);
  return ExactAlgebraicValue(std::move(impl));
}

ExactAlgebraicValue ExactAlgebraicValue::imaginaryUnit() {
  auto impl = std::make_unique<Impl>();
  qqbar_i(impl->value);
  return ExactAlgebraicValue(std::move(impl));
}

ExactAlgebraicValue
ExactAlgebraicValue::add(const ExactAlgebraicValue &other) const {
  auto impl = std::make_unique<Impl>();
  qqbar_add(impl->value, impl_->value, other.impl_->value);
  return ExactAlgebraicValue(std::move(impl));
}

ExactAlgebraicValue
ExactAlgebraicValue::subtract(const ExactAlgebraicValue &other) const {
  auto impl = std::make_unique<Impl>();
  qqbar_sub(impl->value, impl_->value, other.impl_->value);
  return ExactAlgebraicValue(std::move(impl));
}

ExactAlgebraicValue
ExactAlgebraicValue::multiply(const ExactAlgebraicValue &other) const {
  auto impl = std::make_unique<Impl>();
  qqbar_mul(impl->value, impl_->value, other.impl_->value);
  return ExactAlgebraicValue(std::move(impl));
}

bool ExactAlgebraicValue::isReal() const {
  return qqbar_is_real(impl_->value) != 0;
}

bool ExactAlgebraicValue::isRational() const {
  return qqbar_is_rational(impl_->value) != 0;
}

bool ExactAlgebraicValue::isInteger() const {
  return qqbar_is_integer(impl_->value) != 0;
}

std::int64_t ExactAlgebraicValue::algebraicDegree() const {
  return qqbar_degree(impl_->value);
}

bool ExactAlgebraicValue::mathematicallyEquals(
    const ExactAlgebraicValue &other) const {
  return qqbar_equal(impl_->value, other.impl_->value) != 0;
}

std::optional<std::pair<std::int64_t, std::int64_t>>
ExactAlgebraicValue::toRationalInt64() const {
  if (!isRational())
    return std::nullopt;
  fmpz_t num, den;
  fmpz_init(num);
  fmpz_init(den);
  // _qqbar_get_fmpq aborts on non-rational input; guarded above.
  _qqbar_get_fmpq(num, den, impl_->value);
  std::optional<std::pair<std::int64_t, std::int64_t>> result;
  if (fmpz_fits_si(num) && fmpz_fits_si(den))
    result = std::pair<std::int64_t, std::int64_t>{fmpz_get_si(num),
                                                   fmpz_get_si(den)};
  fmpz_clear(num);
  fmpz_clear(den);
  return result;
}

namespace {

// DualJ-owned decimal text of one arbitrary-precision integer. Base 10,
// locale-independent, owned by DualJ — never a FLINT debug print.
std::string fmpzDecimalText(const fmpz_t value) {
  char *text = fmpz_get_str(nullptr, 10, value);
  std::string result(text);
  flint_free(text);
  return result;
}

// Absolute-value decimal text of a coefficient.
std::string fmpzAbsDecimalText(const fmpz_t value) {
  fmpz_t magnitude;
  fmpz_init(magnitude);
  fmpz_abs(magnitude, value);
  std::string result = fmpzDecimalText(magnitude);
  fmpz_clear(magnitude);
  return result;
}

// DualJ-owned sparse polynomial text from ascending Z[x] coefficients of
// the primitive minimal polynomial: terms descending in degree, joined
// by " + " / " - ", coefficient 1/-1 omitted on x terms, x^1 written x.
std::string minimalPolynomialText(const fmpz *coeffs, slong degree) {
  std::string out;
  bool first = true;
  for (slong d = degree; d >= 0; --d) {
    const fmpz *coeff = coeffs + d;
    if (fmpz_is_zero(coeff))
      continue;
    const int sign = fmpz_sgn(coeff);
    std::string body;
    if (d == 0) {
      body = fmpzAbsDecimalText(coeff);
    } else {
      const std::string power =
          d == 1 ? std::string("x") : "x^" + std::to_string(d);
      body = fmpz_is_pm1(coeff)
                 ? power
                 : fmpzAbsDecimalText(coeff) + "*" + power;
    }
    if (first) {
      if (sign < 0)
        out += "-";
      out += body;
      first = false;
    } else {
      out += sign < 0 ? " - " : " + ";
      out += body;
    }
  }
  return out;
}

// The 1-based index of x among the REAL roots of its minimal polynomial,
// in increasing order — a DualJ-owned selector, deliberately independent
// of FLINT's canonical root order (which is real-first DESCENDING).
slong dualjRealRootIndex(const qqbar_t x) {
  const slong degree = qqbar_degree(x);
  qqbar_ptr roots = _qqbar_vec_init(degree);
  qqbar_conjugates(roots, x);
  slong index = 1;
  for (slong i = 0; i < degree; ++i) {
    if (!qqbar_is_real(roots + i))
      continue;
    if (qqbar_equal(roots + i, x))
      continue;
    if (qqbar_cmp_re(roots + i, x) < 0)
      ++index;
  }
  // _qqbar_vec_clear clears each element AND frees the vector itself.
  _qqbar_vec_clear(roots, degree);
  return index;
}

} // namespace

std::string ExactAlgebraicValue::exactPresentation() const {
  // Precondition of the real-only law: DualJ exact values are real.
  // Presentation renders legal exact values; it never classifies.
  if (!isReal())
    std::abort();

  if (isRational()) {
    // Canonical p/q: fmpq from qqbar is reduced with positive
    // denominator; q == 1 prints p alone. Arbitrary precision — never
    // routed through Int64.
    fmpq_t rational;
    fmpq_init(rational);
    qqbar_get_fmpq(rational, impl_->value);
    const std::string numerator = fmpzDecimalText(fmpq_numref(rational));
    const std::string denominator = fmpzDecimalText(fmpq_denref(rational));
    fmpq_clear(rational);
    if (denominator == "1")
      return numerator;
    return numerator + "/" + denominator;
  }

  if (algebraicDegree() == 2) {
    // Pretty quadratic subset: the canonical tuple with
    // x = (a + b*sqrt(c))/q, q > 0. factoring=1 selects the minimal
    // (squarefree) radicand — the deterministic choice.
    fmpz_t a, b, c, q;
    fmpz_init(a);
    fmpz_init(b);
    fmpz_init(c);
    fmpz_init(q);
    qqbar_get_quadratic(a, b, c, q, impl_->value, 1);
    const std::string qText = fmpzDecimalText(q);
    const std::string cText = fmpzDecimalText(c);
    std::string radicalBody =
        fmpz_is_pm1(b)
            ? "sqrt(" + cText + ")"
            : fmpzAbsDecimalText(b) + "*sqrt(" + cText + ")";
    std::string text;
    if (fmpz_is_zero(a)) {
      if (fmpz_sgn(b) < 0)
        text += "-";
      text += radicalBody;
      if (!fmpz_is_one(q))
        text += "/" + qText;
    } else {
      const std::string numerator = fmpzDecimalText(a) +
                                    (fmpz_sgn(b) > 0 ? " + " : " - ") +
                                    radicalBody;
      text = fmpz_is_one(q) ? numerator : "(" + numerator + ")/" + qText;
    }
    fmpz_clear(a);
    fmpz_clear(b);
    fmpz_clear(c);
    fmpz_clear(q);
    return text;
  }

  // Total exact fallback: root(P, k) where P is the unique primitive
  // minimal polynomial (positive leading coefficient) in DualJ-owned
  // sparse text and k is the 1-based index among its real roots in
  // increasing order. Exact, deterministic, provenance-independent.
  return "root(" +
         minimalPolynomialText(QQBAR_COEFFS(impl_->value),
                               qqbar_degree(impl_->value)) +
         ", " + std::to_string(dualjRealRootIndex(impl_->value)) + ")";
}

namespace {

// ---------------------------------------------------------------------
// Approximation Gate: DualJ-owned exact -> IEEE-754 conversion.
//
// Everything below is arbitrary-precision INTEGER arithmetic over the
// exact value. No host float/double arithmetic ever participates: the
// destination value is assembled as raw bits and materialized with
// std::bit_cast. There is no intermediate Float64 on the binary32 path
// (no double rounding) and no decimal text anywhere on this path.
// ---------------------------------------------------------------------

struct IeeeBinaryFormat {
  int precision;     // significand bits including the implicit leading one
  int emin;          // minimum normal exponent
  int emax;          // maximum normal exponent
  int mantissaBits;  // stored mantissa bits (precision - 1)
  int bias;
  std::uint64_t signBit;
};

constexpr IeeeBinaryFormat kBinary32{24, -126, 127, 23, 127,
                                     0x80000000ULL};
constexpr IeeeBinaryFormat kBinary64{53, -1022, 1023, 52, 1023,
                                     0x8000000000000000ULL};

// round-to-nearest-even(N * 2^shift / D) for N >= 0, D > 0, exactly.
void roundQuotientNearest(fmpz_t out, const fmpz_t N, const fmpz_t D,
                          slong shift) {
  fmpz_t num, den, quotient, remainder;
  fmpz_init(num);
  fmpz_init(den);
  fmpz_init(quotient);
  fmpz_init(remainder);
  if (shift >= 0) {
    fmpz_mul_2exp(num, N, static_cast<ulong>(shift));
    fmpz_set(den, D);
  } else {
    fmpz_set(num, N);
    fmpz_mul_2exp(den, D, static_cast<ulong>(-shift));
  }
  // Positive operands: truncated division IS floor division.
  fmpz_tdiv_qr(quotient, remainder, num, den);
  fmpz_t twiceRemainder;
  fmpz_init(twiceRemainder);
  fmpz_mul_2exp(twiceRemainder, remainder, 1);
  const int comparison = fmpz_cmp(twiceRemainder, den);
  if (comparison > 0 || (comparison == 0 && fmpz_is_odd(quotient)))
    fmpz_add_ui(quotient, quotient, 1); // ties to even
  fmpz_clear(twiceRemainder);
  fmpz_swap(out, quotient);
  fmpz_clear(num);
  fmpz_clear(den);
  fmpz_clear(quotient);
  fmpz_clear(remainder);
}

// The magnitude bits (without sign) of RN(N / D) for N > 0, D > 0,
// round-to-nearest ties-to-even. Handles normal, subnormal,
// underflow-to-zero, and overflow ranges explicitly.
std::uint64_t roundFmpqMagnitude(const fmpz_t N, const fmpz_t D,
                                 const IeeeBinaryFormat &format) {
  // e = floor(log2(N / D)): candidate e0 = bits(N) - bits(D), corrected
  // by one exact comparison against D * 2^e0.
  const slong e0 =
      static_cast<slong>(fmpz_bits(N)) - static_cast<slong>(fmpz_bits(D));
  slong exponent = e0;
  {
    fmpz_t left, right;
    fmpz_init(left);
    fmpz_init(right);
    if (e0 >= 0) {
      fmpz_mul_2exp(right, D, static_cast<ulong>(e0));
      fmpz_set(left, N);
    } else {
      fmpz_mul_2exp(left, N, static_cast<ulong>(-e0));
      fmpz_set(right, D);
    }
    if (fmpz_cmp(left, right) < 0)
      exponent = e0 - 1;
    fmpz_clear(left);
    fmpz_clear(right);
  }

  const std::uint64_t infinityBits =
      (static_cast<std::uint64_t>(format.emax + 1 + format.bias)
       << format.mantissaBits);

  fmpz_t mantissa;
  fmpz_init(mantissa);
  std::uint64_t bits = 0;
  if (exponent >= format.emin) {
    // Normal range: round v * 2^(p-1-e) to an integer significand.
    roundQuotientNearest(mantissa, N, D,
                         static_cast<slong>(format.precision) - 1 - exponent);
    if (fmpz_bits(mantissa) > static_cast<flint_bitcnt_t>(format.precision)) {
      // Rounding carried out of the significand: 2^p -> 2^(p-1), e + 1.
      fmpz_tdiv_q_2exp(mantissa, mantissa, 1);
      ++exponent;
    }
    if (exponent > format.emax) {
      // Round-to-nearest overflow -> infinity (the mantissa carry and
      // the e > emax test together implement the exact overflow
      // threshold, ties-to-even included).
      bits = infinityBits;
    } else {
      const std::uint64_t significand = fmpz_get_ui(mantissa);
      bits = (static_cast<std::uint64_t>(exponent + format.bias)
              << format.mantissaBits) |
             (significand - (std::uint64_t{1} << (format.precision - 1)));
    }
  } else {
    // Subnormal range: fixed shift in units of the minimum subnormal.
    roundQuotientNearest(mantissa, N, D,
                         static_cast<slong>(format.precision) - 1 -
                             format.emin);
    const std::uint64_t significand =
        fmpz_is_zero(mantissa) ? 0 : fmpz_get_ui(mantissa);
    if (significand == (std::uint64_t{1} << (format.precision - 1)))
      bits = std::uint64_t{1} << format.mantissaBits; // minimum normal
    else
      bits = significand; // exponent field 0 (zero stays zero)
  }
  fmpz_clear(mantissa);
  return bits;
}

// Round-to-nearest-even of a signed dyadic c * 2^e2 (exact interval
// bound or exact rational numerator/denominator pair).
std::uint64_t roundDyadicNearest(const fmpz_t c, slong e2,
                                 const IeeeBinaryFormat &format) {
  if (fmpz_is_zero(c))
    return 0;
  const bool negative = fmpz_sgn(c) < 0;
  fmpz_t N, D;
  fmpz_init(N);
  fmpz_init(D);
  fmpz_abs(N, c);
  fmpz_one(D);
  if (e2 < 0)
    fmpz_mul_2exp(D, D, static_cast<ulong>(-e2));
  else if (e2 > 0)
    fmpz_mul_2exp(N, N, static_cast<ulong>(e2));
  const std::uint64_t bits = roundFmpqMagnitude(N, D, format);
  fmpz_clear(N);
  fmpz_clear(D);
  return negative ? bits | format.signBit : bits;
}

// Round-to-nearest-even of an exact rational (canonical fmpq).
std::uint64_t roundRationalNearest(const fmpq_t q,
                                   const IeeeBinaryFormat &format) {
  if (fmpq_is_zero(q))
    return 0; // exact zero is +0
  const bool negative = fmpq_sgn(q) < 0;
  fmpz_t N;
  fmpz_init(N);
  fmpz_abs(N, fmpq_numref(q));
  const std::uint64_t bits = roundFmpqMagnitude(N, fmpq_denref(q), format);
  fmpz_clear(N);
  return negative ? bits | format.signBit : bits;
}

// The complete conversion: rationals round directly from the canonical
// fmpq (exact ties included); irrationals are bracketed by exact dyadic
// interval bounds until nearest-even rounding of both bounds agrees
// (monotonicity of RN). An irrational is never exactly representable
// and never exactly on a tie, so the bracket always closes.
std::uint64_t exactToIeeeBits(const qqbar_t value,
                              const IeeeBinaryFormat &format) {
  if (qqbar_is_rational(value)) {
    fmpq_t rational;
    fmpq_init(rational);
    qqbar_get_fmpq(rational, value);
    const std::uint64_t bits = roundRationalNearest(rational, format);
    fmpq_clear(rational);
    return bits;
  }
  slong precision = 64;
  for (;; precision *= 2) {
    arb_t enclosure;
    arb_init(enclosure);
    qqbar_get_arb_re(enclosure, value, precision);
    fmpz_t lo, hi, sharedExponent;
    fmpz_init(lo);
    fmpz_init(hi);
    fmpz_init(sharedExponent);
    arb_get_interval_fmpz_2exp(lo, hi, sharedExponent, enclosure);
    if (!fmpz_fits_si(sharedExponent))
      std::abort(); // precision bookkeeping invariant
    const slong e2 = fmpz_get_si(sharedExponent);
    // RN is monotone: RN(x) lies between RN(lo) and RN(hi). The bracket
    // closes when both bounds round to the same bits; a bound exactly
    // on a tie point keeps the bracket open and precision doubles (an
    // irrational x is never itself a tie, so this terminates).
    const std::uint64_t flo = roundDyadicNearest(lo, e2, format);
    const std::uint64_t fhi = roundDyadicNearest(hi, e2, format);
    fmpz_clear(lo);
    fmpz_clear(hi);
    fmpz_clear(sharedExponent);
    arb_clear(enclosure);
    if (flo == fhi)
      return flo;
  }
}

} // namespace

// Approximation Gate: explicit exact -> IEEE conversion. The exact value
// is OBSERVED (never modified, consumed, or reclassified); the result is
// assembled from raw bits — no host floating-point arithmetic, no double
// intermediate, no decimal text.
float ExactAlgebraicValue::approximateToBinary32() const {
  // Precondition of the real-only law: DualJ exact values are real.
  if (!isReal())
    std::abort();
  const std::uint64_t bits = exactToIeeeBits(impl_->value, kBinary32);
  return std::bit_cast<float>(static_cast<std::uint32_t>(bits));
}

double ExactAlgebraicValue::approximateToBinary64() const {
  if (!isReal())
    std::abort();
  const std::uint64_t bits = exactToIeeeBits(impl_->value, kBinary64);
  return std::bit_cast<double>(bits);
}

ExactRealClassification
classifyExactAlgebraic(const ExactAlgebraicValue &candidate) {
  // The DualJ evidence law over an exact algebraic candidate. Realness
  // is mandatory: a non-real algebraic value (e.g. i, algebraic degree
  // 2) belongs to NEITHER DualJ Rational nor DualJ Irrational. Degree is
  // explanatory evidence only.
  if (!candidate.isReal())
    return ExactRealClassification::NonReal;
  return candidate.isRational() ? ExactRealClassification::Rational
                                : ExactRealClassification::Irrational;
}

ExactBranchCommit commitExactBranch(
    const ExactAlgebraicValue &candidate,
    const semantics::NumericBinaryOperationVerdict &authorized) {
  const auto classification = classifyExactAlgebraic(candidate);
  if (classification == ExactRealClassification::NonReal)
    return ExactBranchCommit{ExactBranchCommitStatus::NonRealCandidate,
                             std::nullopt};

  const auto branch =
      classification == ExactRealClassification::Rational
          ? semantics::SemanticType::builtin(
                semantics::BuiltinTypeKind::Rational)
          : semantics::SemanticType::builtin(
                semantics::BuiltinTypeKind::Irrational);

  // The static authority is superior: the evidence branch must already
  // belong to the authorized verdict. The runtime never widens a
  // contract to fit evidence.
  if (authorized.isOrdinary()) {
    if (branch == authorized.ordinaryType())
      return ExactBranchCommit{ExactBranchCommitStatus::Committed, branch};
    return ExactBranchCommit{
        ExactBranchCommitStatus::EvidenceOutsideAuthority, std::nullopt};
  }
  if (branch == authorized.forkFirst() || branch == authorized.forkSecond())
    return ExactBranchCommit{ExactBranchCommitStatus::Committed, branch};
  return ExactBranchCommit{ExactBranchCommitStatus::EvidenceOutsideAuthority,
                           std::nullopt};
}

} // namespace dualj::runtime
