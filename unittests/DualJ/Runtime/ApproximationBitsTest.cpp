#include "DualJ/Runtime/ApproximateScalar.h"
#include "DualJ/Runtime/ExactAlgebraicValue.h"

#include <bit>
#include <cstdint>
#include <limits>
#include <iostream>
#include <source_location>

// MPFR is the INDEPENDENT high-precision oracle for the deterministic
// corpus cross-check (test-only; the production conversion never calls
// it): fmpq -> mpq -> mpfr_set_q at 256-bit precision -> mpfr_get_flt /
// mpfr_get_d (correctly rounded, subnormal-aware). gmp.h must precede
// the FLINT headers (the fmpz<->mpz bridge is __GMP_H__-guarded).
#include <gmp.h>
#include <flint/fmpq.h>
#include <flint/fmpz.h>
#include <mpfr.h>

using namespace dualj::runtime;

// Approximation Gate bit-level certificates (backend ON): the exact ->
// IEEE-754 binary32/binary64 conversion is pinned at the BIT level
// (std::bit_cast), never by tolerance. Includes the double-rounding
// regression witness, tie cases, subnormal/underflow/overflow, and
// signed zero.

namespace {

std::size_t assertions = 0;
std::size_t failures = 0;

bool expect(bool condition,
            std::source_location where = std::source_location::current()) {
  ++assertions;
  if (!condition) {
    ++failures;
    std::cerr << "failed approximation-bits assertion at " << where.line()
              << "\n";
  }
  return condition;
}

std::uint32_t bits32(const ExactAlgebraicValue &value) {
  return std::bit_cast<std::uint32_t>(value.approximateToBinary32());
}

std::uint64_t bits64(const ExactAlgebraicValue &value) {
  return std::bit_cast<std::uint64_t>(value.approximateToBinary64());
}

// 2^k for k >= 0 as an exact value (multiply chain; no division exists
// in the exact construction authority).
ExactAlgebraicValue pow2(int k) {
  auto result = ExactAlgebraicValue::integer(1);
  const auto base = ExactAlgebraicValue::integer(std::int64_t{1} << 62)
                        .multiply(ExactAlgebraicValue::integer(2));
  while (k >= 63) {
    result = result.multiply(base);
    k -= 63;
  }
  return result.multiply(
      ExactAlgebraicValue::integer(std::int64_t{1} << k));
}

// 2^-k for k > 0 as an exact Rational (negative powers via fraction
// multiplication).
ExactAlgebraicValue pow2Neg(int k) {
  auto result = ExactAlgebraicValue::integer(1);
  while (k > 62) {
    result = result.multiply(
        ExactAlgebraicValue::rational(1, std::int64_t{1} << 62));
    k -= 62;
  }
  return result.multiply(
      ExactAlgebraicValue::rational(1, std::int64_t{1} << k));
}

} // namespace

int main() {
  // Reference anchors (independent of implementation): sqrt(2), 1/10,
  // 1/3 in both formats.
  expect(bits32(ExactAlgebraicValue::sqrtOfUnsigned(2)) == 0x3fb504f3u);
  expect(bits64(ExactAlgebraicValue::sqrtOfUnsigned(2)) ==
         0x3ff6a09e667f3bcdULL);
  expect(bits32(ExactAlgebraicValue::rational(1, 10)) == 0x3dcccccdUL);
  expect(bits64(ExactAlgebraicValue::rational(1, 10)) ==
         0x3fb999999999999aULL);
  expect(bits32(ExactAlgebraicValue::rational(1, 3)) == 0x3eaaaaabUL);
  expect(bits64(ExactAlgebraicValue::rational(1, 3)) ==
         0x3fd5555555555555ULL);
  expect(bits32(ExactAlgebraicValue::integer(0).subtract(
             ExactAlgebraicValue::sqrtOfUnsigned(2))) == 0xbfb504f3u);

  // Zero and small integers.
  expect(bits32(ExactAlgebraicValue::integer(0)) == 0x00000000u);
  expect(bits64(ExactAlgebraicValue::integer(0)) == 0x0ULL);
  expect(bits32(ExactAlgebraicValue::integer(1)) == 0x3f800000u);
  expect(bits32(ExactAlgebraicValue::integer(-1)) == 0xbf800000u);
  expect(bits64(ExactAlgebraicValue::integer(2)) == 0x4000000000000000ULL);

  // DOUBLE-ROUNDING REGRESSION WITNESS: x = 1 + 2^-24 + 2^-60 is just
  // above the binary32 tie 1 + 2^-24, so direct RN32(x) rounds UP to
  // 1 + 2^-23 (0x3f800001). An implementation routing through binary64
  // would first round x to the tie (exactly representable in binary64)
  // and then round ties-to-even DOWN to 0x3f800000 — wrong. The exact
  // rational is (2^60 + 2^36 + 1) / 2^60.
  {
    const auto witness = ExactAlgebraicValue::rational(
        (std::int64_t{1} << 60) + (std::int64_t{1} << 36) + 1,
        std::int64_t{1} << 60);
    expect(bits32(witness) == 0x3f800001u);
    expect(bits64(witness) == 0x3ff0000010000000ULL);
  }

  // Rational tie: 16777217 = 2^24 + 1 is exactly between 2^24 (even)
  // and 2^24 + 2; ties-to-even selects 2^24.
  expect(bits32(ExactAlgebraicValue::rational(16777217, 1)) ==
         0x4b800000u);
  // The same tie through the Int64 integer path (no FLINT involved).
  expect(int64ToBinary32Bits(16777217) == 0x4b800000u);
  // binary64 tie: 2^53 + 1 -> 2^53 (even).
  expect(int64ToBinary64Bits(9007199254740993LL) == 0x4340000000000000ULL);
  expect(int64ToBinary64Bits(0) == 0x0ULL);
  expect(int64ToBinary32Bits(-1) == 0xbf800000u);
  expect(int64ToBinary64Bits(std::numeric_limits<std::int64_t>::min()) ==
         0xc3e0000000000000ULL);
  // Nearest-but-not-tie Int64 cases.
  expect(int64ToBinary32Bits(16777216) == 0x4b800000u);
  expect(int64ToBinary32Bits(16777219) == 0x4b800002u);

  // binary32 subnormals and underflow.
  expect(bits32(pow2Neg(149)) == 0x00000001u); // minimum subnormal
  expect(bits32(pow2Neg(150)) == 0x00000000u); // tie at zero: +0
  expect(bits32(ExactAlgebraicValue::integer(0).subtract(pow2Neg(150))) ==
         0x80000000u); // negative tiny rounds to -0 (sign preserved)
  expect(bits32(pow2Neg(126)) == 0x00800000u); // minimum normal

  // binary64 subnormals and underflow.
  expect(bits64(pow2Neg(1074)) == 0x0000000000000001ULL);
  expect(bits64(pow2Neg(1075)) == 0x0ULL);
  expect(bits64(pow2Neg(1022)) == 0x0010000000000000ULL);

  // Overflow: 2^128 - 2^104 = FLT_MAX; the overflow tie 2^128 - 2^103
  // rounds ties-to-even to +inf; far beyond is +inf. Negative mirrors.
  expect(bits32(pow2(128).subtract(pow2(104))) == 0x7f7fffffu);
  expect(bits32(pow2(128).subtract(pow2(103))) == 0x7f800000u);
  expect(bits32(pow2(130)) == 0x7f800000u);
  expect(bits32(ExactAlgebraicValue::integer(0).subtract(pow2(130))) ==
         0xff800000u);
  // binary64 overflow: 2^1024 -> +inf; the tie 2^1024 - 2^970 -> +inf;
  // just below the tie -> DBL_MAX.
  expect(bits64(pow2(1024)) == 0x7ff0000000000000ULL);
  expect(bits64(pow2(1024).subtract(pow2(970))) == 0x7ff0000000000000ULL);
  expect(bits64(pow2(1024).subtract(pow2(970).multiply(
             ExactAlgebraicValue::rational(3, 2)))) == 0x7fefffffffffffffULL);

  // NaN is impossible from exact reals; the presentation of the
  // conversion results is checked in the presentation tests.

  // Deterministic corpus cross-check against MPFR (independent oracle).
  // A fixed LCG corpus of rationals plus the tie-neighborhood integers
  // must match mpfr_get_flt / mpfr_get_d bit-for-bit in both formats.
  // (The subnormal/overflow boundary sweep above is pinned by exact bit
  // expectations instead.)
  {
    const auto crossCheck = [](std::int64_t n, std::int64_t d) {
      const auto value = ExactAlgebraicValue::rational(n, d);
      fmpq_t q;
      fmpq_init(q);
      fmpz_t num, den;
      fmpz_init(num);
      fmpz_init(den);
      // n/d with sign on the numerator (fmpq_set_si's denominator is
      // unsigned).
      if (d < 0) {
        fmpz_set_si(num, -n);
        fmpz_set_ui(den, ~(static_cast<std::uint64_t>(d)) + 1u);
      } else {
        fmpz_set_si(num, n);
        fmpz_set_ui(den, static_cast<std::uint64_t>(d));
      }
      fmpq_set_fmpz_frac(q, num, den);
      fmpq_canonicalise(q);
      mpq_t mq;
      mpq_init(mq);
      fmpz_get_mpz(mpq_numref(mq), fmpq_numref(q));
      fmpz_get_mpz(mpq_denref(mq), fmpq_denref(q));
      mpfr_t m;
      mpfr_init2(m, 256);
      mpfr_set_q(m, mq, MPFR_RNDN);
      const auto expected32 =
          std::bit_cast<std::uint32_t>(mpfr_get_flt(m, MPFR_RNDN));
      const auto expected64 =
          std::bit_cast<std::uint64_t>(mpfr_get_d(m, MPFR_RNDN));
      mpfr_clear(m);
      mpq_clear(mq);
      fmpq_clear(q);
      fmpz_clear(num);
      fmpz_clear(den);
      expect(bits32(value) == expected32);
      expect(bits64(value) == expected64);
    };
    std::uint64_t state = 0x243F6A8885A308D3ULL; // fixed seed
    auto next = [&]() {
      state = state * 6364136223846793005ULL + 1442695040888963407ULL;
      return state >> 11;
    };
    for (int i = 0; i < 2000; ++i) {
      const auto n = static_cast<std::int64_t>(next());
      const auto d =
          static_cast<std::int64_t>((next() % 1000003ULL) + 1ULL);
      crossCheck(n, d);
    }
    // Halfway-heavy corpus: integers at the 2^24/2^53 tie neighborhoods.
    for (const std::int64_t base : {16777215LL, 16777217LL, 16777219LL,
                                    9007199254740991LL,
                                    9007199254740993LL}) {
      for (std::int64_t delta = -2; delta <= 2; ++delta)
        crossCheck(base + delta, 1);
    }
    mpfr_free_cache();
  }

  std::cerr << "APPROXIMATION_BITS_PASS assertions=" << assertions
            << " failures=" << failures << "\n";
  return failures == 0 ? 0 : 1;
}
