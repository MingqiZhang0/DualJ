#include "DualJ/Semantics/ExactSqrtClassification.h"

#include <cstdint>
#include <cstdlib>

using namespace dualj::semantics;

// Static exact-sqrt classification (N1.4-B): exact integer
// perfect-square decisions across the full nonnegative Int64 domain,
// with explicit boundary coverage. No floating point, no std::sqrt, no
// tolerance — the authority is exact integer arithmetic and is
// FLINT-free by design (self-hosting criterion).

// Core witnesses.
static_assert(isPerfectSquareNonnegativeInt64(0));
static_assert(isPerfectSquareNonnegativeInt64(1));
static_assert(!isPerfectSquareNonnegativeInt64(2));
static_assert(!isPerfectSquareNonnegativeInt64(3));
static_assert(isPerfectSquareNonnegativeInt64(4));
static_assert(!isPerfectSquareNonnegativeInt64(5));
static_assert(!isPerfectSquareNonnegativeInt64(6));
static_assert(!isPerfectSquareNonnegativeInt64(7));
static_assert(!isPerfectSquareNonnegativeInt64(8));
static_assert(isPerfectSquareNonnegativeInt64(9));
static_assert(!isPerfectSquareNonnegativeInt64(15));
static_assert(isPerfectSquareNonnegativeInt64(16));

// Defensive totality: negative input is outside the construction
// contract and never classifies as a perfect square.
static_assert(!isPerfectSquareNonnegativeInt64(-1));
static_assert(!isPerfectSquareNonnegativeInt64(-4));
static_assert(!isPerfectSquareNonnegativeInt64(INT64_MIN));

// Boundary: the largest square <= INT64_MAX is 3037000499^2 =
// 9223372030926249001; its successor square 3037000500^2 overflows the
// Int64 domain. Adjacent non-squares must classify correctly.
static_assert(isPerfectSquareNonnegativeInt64(9223372030926249001LL));
static_assert(!isPerfectSquareNonnegativeInt64(9223372030926249000LL));
static_assert(!isPerfectSquareNonnegativeInt64(9223372030926249002LL));
static_assert(!isPerfectSquareNonnegativeInt64(INT64_MAX));
static_assert(!isPerfectSquareNonnegativeInt64(INT64_MAX - 1));

// Large perfect squares near the boundary.
static_assert(isPerfectSquareNonnegativeInt64(3037000499LL * 3037000499LL));
static_assert(isPerfectSquareNonnegativeInt64(1000000000LL * 1000000000LL));
static_assert(!isPerfectSquareNonnegativeInt64(1000000000LL * 1000000000LL +
                                               1));

// Classification: Rational iff perfect square, Irrational otherwise.
static_assert(classifyExactSqrtOfNonnegativeInt64(0) ==
              SemanticType::builtin(BuiltinTypeKind::Rational));
static_assert(classifyExactSqrtOfNonnegativeInt64(4) ==
              SemanticType::builtin(BuiltinTypeKind::Rational));
static_assert(classifyExactSqrtOfNonnegativeInt64(2) ==
              SemanticType::builtin(BuiltinTypeKind::Irrational));
static_assert(classifyExactSqrtOfNonnegativeInt64(3) ==
              SemanticType::builtin(BuiltinTypeKind::Irrational));
static_assert(classifyExactSqrtOfNonnegativeInt64(9223372030926249001LL) ==
              SemanticType::builtin(BuiltinTypeKind::Rational));
static_assert(classifyExactSqrtOfNonnegativeInt64(INT64_MAX) ==
              SemanticType::builtin(BuiltinTypeKind::Irrational));

namespace {

bool exhaustiveSweepHold() {
  // Exhaustive small-domain cross-check against incrementally tracked
  // squares: no cleverness, just counting.
  std::int64_t nextRoot = 0;
  for (std::int64_t n = 0; n <= 100000; ++n) {
    while ((nextRoot + 1) * (nextRoot + 1) <= n)
      ++nextRoot;
    const bool expected = nextRoot * nextRoot == n;
    if (isPerfectSquareNonnegativeInt64(n) != expected)
      return false;
  }
  return true;
}

struct ExactSqrtClassificationRuntimeGuard {
  ExactSqrtClassificationRuntimeGuard() {
    if (!exhaustiveSweepHold())
      std::abort();
  }
};

const ExactSqrtClassificationRuntimeGuard exactSqrtClassificationGuard{};

} // namespace
