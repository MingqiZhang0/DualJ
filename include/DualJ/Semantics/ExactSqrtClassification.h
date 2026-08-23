#ifndef DUALJ_SEMANTICS_EXACTSQRTCLASSIFICATION_H
#define DUALJ_SEMANTICS_EXACTSQRTCLASSIFICATION_H

// Static exact-square-root classification (N1.4).
//
// This is the compiler-owned STATIC authority for the exact-sqrt
// construction contract. It is deliberately FLINT-free: a future
// DualJ-written compiler must be able to determine source meaning
// without any optional execution backend (self-hosting criterion).
// Everything here is exact integer arithmetic — no std::sqrt, no
// floating point, no tolerance, no rounding heuristics.
//
// The v0 construction contract covers the exact square root of a
// NONNEGATIVE Int64 literal only:
//
//   sqrt(n) is Rational   iff n is an exact perfect square
//   sqrt(n) is Irrational otherwise
//
// Negative input is outside this contract (the language has no
// negative integer literals and no Complex type); the grammar layer
// rejects it before classification.

#include "DualJ/Semantics/SemanticTypes.h"

#include <cstdint>

namespace dualj::semantics {

// Exact perfect-square decision over the full nonnegative Int64
// domain. Overflow-safe: the candidate root is bounded by division
// (root <= value / root), so no 128-bit multiplication is ever needed.
[[nodiscard]] constexpr bool
isPerfectSquareNonnegativeInt64(std::int64_t value) {
  if (value < 0)
    return false; // defensive: outside the construction contract
  // Binary search for floor(sqrt(value)).
  std::uint64_t target = static_cast<std::uint64_t>(value);
  std::uint64_t low = 0;
  std::uint64_t high = target < 3037000500ULL ? target : 3037000500ULL;
  while (low < high) {
    const std::uint64_t mid = low + (high - low + 1) / 2;
    // mid <= 3037000500 and target < 2^63, so mid <= target / mid
    // exactly when mid*mid <= target, computed without overflow.
    if (mid <= target / mid)
      low = mid;
    else
      high = mid - 1;
  }
  return low != 0 ? (target % low == 0 && target / low == low)
                  : (target == 0);
}

// The static construction authority: the semantic class of sqrt(n)
// for a nonnegative Int64 n. Rational iff n is an exact perfect
// square; Irrational otherwise.
[[nodiscard]] constexpr SemanticType
classifyExactSqrtOfNonnegativeInt64(std::int64_t value) {
  return SemanticType::builtin(isPerfectSquareNonnegativeInt64(value)
                                   ? BuiltinTypeKind::Rational
                                   : BuiltinTypeKind::Irrational);
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_EXACTSQRTCLASSIFICATION_H
