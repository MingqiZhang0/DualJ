#ifndef DUALJ_RUNTIME_APPROXIMATESCALAR_H
#define DUALJ_RUNTIME_APPROXIMATESCALAR_H

// Approximation Gate: DualJ-owned Int64 -> IEEE-754 binary32/binary64
// conversion. Pure integer bit arithmetic — no host floating-point
// operation is ever performed (the C++ standard leaves integer->float
// rounding implementation-defined; this path is deterministic on every
// host). Round-to-nearest, ties to even. An Int64 magnitude never
// exceeds the destination range, so overflow is impossible and never
// handled here.

#include <bit>
#include <cstdint>

namespace dualj::runtime {

namespace detail {

// Round the nonzero magnitude `mag` (whose most significant bit is
// `msb`) to `precision` significand bits with round-to-nearest,
// ties-to-even. Returns the (precision)-bit significand INCLUDING the
// implicit leading bit, plus a carry flag meaning "rounding carried
// out" (significand became 2^precision and the exponent must rise).
struct RoundedSignificand {
  std::uint64_t significand;
  bool carried;
};

[[nodiscard]] constexpr RoundedSignificand
roundMagnitudeNearestEven(std::uint64_t mag, int msb, int precision) {
  if (msb <= precision - 1) {
    // Exactly representable: shift the significand left into place.
    return {mag << (precision - 1 - msb), false};
  }
  const int drop = msb - (precision - 1);
  const std::uint64_t kept = mag >> drop;
  const std::uint64_t remainder = mag & ((std::uint64_t{1} << drop) - 1);
  const std::uint64_t half = std::uint64_t{1} << (drop - 1);
  std::uint64_t rounded = kept;
  if (remainder > half || (remainder == half && (kept & 1) != 0))
    ++rounded;
  if (rounded == (std::uint64_t{1} << precision))
    return {rounded >> 1, true};
  return {rounded, false};
}

} // namespace detail

// The IEEE-754 binary32 bits of approx.float32(Int64): sign, then the
// correctly rounded magnitude. Exact zero is +0 (bit pattern 0); the
// sign path never produces -0 here because Int64 has no negative zero.
[[nodiscard]] constexpr std::uint32_t
int64ToBinary32Bits(std::int64_t value) {
  if (value == 0)
    return 0;
  const bool negative = value < 0;
  const std::uint64_t mag =
      negative ? std::uint64_t{0} - static_cast<std::uint64_t>(value)
               : static_cast<std::uint64_t>(value);
  const int msb = 63 - std::countl_zero(mag);
  const auto rounded = detail::roundMagnitudeNearestEven(mag, msb, 24);
  const int exponent = msb + (rounded.carried ? 1 : 0);
  const std::uint32_t bits =
      (static_cast<std::uint32_t>(exponent + 127) << 23) |
      static_cast<std::uint32_t>(rounded.significand & 0x7fffff);
  return negative ? bits | 0x80000000u : bits;
}

// The IEEE-754 binary64 bits of approx.float64(Int64).
[[nodiscard]] constexpr std::uint64_t
int64ToBinary64Bits(std::int64_t value) {
  if (value == 0)
    return 0;
  const bool negative = value < 0;
  const std::uint64_t mag =
      negative ? std::uint64_t{0} - static_cast<std::uint64_t>(value)
               : static_cast<std::uint64_t>(value);
  const int msb = 63 - std::countl_zero(mag);
  const auto rounded = detail::roundMagnitudeNearestEven(mag, msb, 53);
  const int exponent = msb + (rounded.carried ? 1 : 0);
  const std::uint64_t bits =
      (static_cast<std::uint64_t>(exponent + 1023) << 52) |
      (rounded.significand & 0xfffffffffffffULL);
  return negative ? bits | 0x8000000000000000ULL : bits;
}

} // namespace dualj::runtime

#endif // DUALJ_RUNTIME_APPROXIMATESCALAR_H
