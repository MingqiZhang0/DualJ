#include "DualJ/Semantics/NumericClassificationAuthority.h"

#include <cstdlib>

using namespace dualj::semantics;

// Numeric classification fork v0 (N1): the frozen closure table of the
// compiler-owned exact-real classification authority. Every fact here is
// a compile-time constant: the authority is header-only and constexpr,
// so the table is verified by the compiler itself, with a runtime guard
// mirroring the NumericContractAnalysisTest pattern.
//
// The three frozen formation conditions under test:
//   COVERAGE     — a verdict's class set covers the operation's range;
//   DISJOINTNESS — Q and I never overlap, so a fork has one active
//                  branch;
//   GENUINE FORK — both fork branches are reachable (closed rows must
//                  NEVER produce a fork).

namespace {

constexpr SemanticType rational =
    SemanticType::builtin(BuiltinTypeKind::Rational);
constexpr SemanticType irrational =
    SemanticType::builtin(BuiltinTypeKind::Irrational);
constexpr SemanticType int64 = SemanticType::builtin(BuiltinTypeKind::Int64);
constexpr SemanticType float64 =
    SemanticType::builtin(BuiltinTypeKind::Float64);
constexpr SemanticType boolean = SemanticType::builtin(BuiltinTypeKind::Bool);
constexpr SemanticType string = SemanticType::builtin(BuiltinTypeKind::String);
constexpr SemanticType vector =
    SemanticType::builtin(BuiltinTypeKind::VectorFloat64);

constexpr auto add = NumericBinaryArithmeticOperator::Add;
constexpr auto sub = NumericBinaryArithmeticOperator::Subtract;
constexpr auto mul = NumericBinaryArithmeticOperator::Multiply;

// The classification-class predicate is exact: only the two builtin
// exact-real classes qualify; no ordinary scalar and no nominal type.
static_assert(isNumericClassificationClass(rational));
static_assert(isNumericClassificationClass(irrational));
static_assert(!isNumericClassificationClass(int64));
static_assert(!isNumericClassificationClass(float64));
static_assert(!isNumericClassificationClass(boolean));
static_assert(!isNumericClassificationClass(string));
static_assert(!isNumericClassificationClass(vector));

// Closed rows: Q (op) Q is always Ordinary(Q) and must NEVER fork.
static_assert(classifyNumericBinaryOperation(add, rational, rational)
                  ->isOrdinary());
static_assert(classifyNumericBinaryOperation(add, rational, rational)
                  ->ordinaryType() == rational);
static_assert(classifyNumericBinaryOperation(sub, rational, rational)
                  ->isOrdinary());
static_assert(classifyNumericBinaryOperation(sub, rational, rational)
                  ->ordinaryType() == rational);
static_assert(classifyNumericBinaryOperation(mul, rational, rational)
                  ->isOrdinary());
static_assert(classifyNumericBinaryOperation(mul, rational, rational)
                  ->ordinaryType() == rational);

// Mixed add/subtract rows: one irrational addend dominates; closed in I,
// never a fork.
static_assert(classifyNumericBinaryOperation(add, irrational, rational)
                  ->isOrdinary());
static_assert(classifyNumericBinaryOperation(add, irrational, rational)
                  ->ordinaryType() == irrational);
static_assert(classifyNumericBinaryOperation(add, rational, irrational)
                  ->isOrdinary());
static_assert(classifyNumericBinaryOperation(add, rational, irrational)
                  ->ordinaryType() == irrational);
static_assert(classifyNumericBinaryOperation(sub, irrational, rational)
                  ->isOrdinary());
static_assert(classifyNumericBinaryOperation(sub, irrational, rational)
                  ->ordinaryType() == irrational);
static_assert(classifyNumericBinaryOperation(sub, rational, irrational)
                  ->isOrdinary());
static_assert(classifyNumericBinaryOperation(sub, rational, irrational)
                  ->ordinaryType() == irrational);

// Genuine-fork rows. sqrt(2)+(1-sqrt(2)) = 1 in Q while sqrt(2)+sqrt(3)
// is irrational; sqrt(2)*sqrt(2) = 2 in Q while sqrt(2)*sqrt(3) is
// irrational; q=0 collapses I*Q to 0 in Q while q!=0 stays irrational.
// Presentation order is frozen as {Rational, Irrational}.
static_assert(classifyNumericBinaryOperation(add, irrational, irrational)
                  ->isFork());
static_assert(classifyNumericBinaryOperation(add, irrational, irrational)
                  ->forkFirst() == rational);
static_assert(classifyNumericBinaryOperation(add, irrational, irrational)
                  ->forkSecond() == irrational);
static_assert(classifyNumericBinaryOperation(sub, irrational, irrational)
                  ->isFork());
static_assert(classifyNumericBinaryOperation(sub, irrational, irrational)
                  ->forkFirst() == rational);
static_assert(classifyNumericBinaryOperation(sub, irrational, irrational)
                  ->forkSecond() == irrational);
static_assert(classifyNumericBinaryOperation(mul, irrational, irrational)
                  ->isFork());
static_assert(classifyNumericBinaryOperation(mul, irrational, irrational)
                  ->forkFirst() == rational);
static_assert(classifyNumericBinaryOperation(mul, irrational, irrational)
                  ->forkSecond() == irrational);
static_assert(classifyNumericBinaryOperation(mul, irrational, rational)
                  ->isFork());
static_assert(classifyNumericBinaryOperation(mul, irrational, rational)
                  ->forkFirst() == rational);
static_assert(classifyNumericBinaryOperation(mul, irrational, rational)
                  ->forkSecond() == irrational);
static_assert(classifyNumericBinaryOperation(mul, rational, irrational)
                  ->isFork());
static_assert(classifyNumericBinaryOperation(mul, rational, irrational)
                  ->forkFirst() == rational);
static_assert(classifyNumericBinaryOperation(mul, rational, irrational)
                  ->forkSecond() == irrational);

// Unauthorized combinations yield no verdict: any operand outside the
// classification classes — including the ordinary exact numerics Int64
// and Float64, which stay governed by the existing exact-type law. The
// mixed Rational/Irrational rows above are the ONLY mixed case this
// authority accepts.
static_assert(!classifyNumericBinaryOperation(add, irrational, int64)
                 .has_value());
static_assert(!classifyNumericBinaryOperation(add, int64, irrational)
                 .has_value());
static_assert(!classifyNumericBinaryOperation(mul, rational, int64)
                 .has_value());
static_assert(!classifyNumericBinaryOperation(sub, float64, rational)
                 .has_value());
static_assert(!classifyNumericBinaryOperation(add, rational, float64)
                 .has_value());
static_assert(!classifyNumericBinaryOperation(add, irrational, boolean)
                 .has_value());
static_assert(!classifyNumericBinaryOperation(add, string, rational)
                 .has_value());
static_assert(!classifyNumericBinaryOperation(mul, irrational, string)
                 .has_value());
static_assert(!classifyNumericBinaryOperation(add, vector, irrational)
                 .has_value());

bool runtimeClassificationAuthorityTestsHold() {
  if (!isNumericClassificationClass(rational) ||
      !isNumericClassificationClass(irrational) ||
      isNumericClassificationClass(int64))
    return false;
  const auto closed = classifyNumericBinaryOperation(mul, rational, rational);
  if (!closed.has_value() || !closed->isOrdinary() ||
      closed->ordinaryType() != rational)
    return false;
  const auto fork =
      classifyNumericBinaryOperation(mul, irrational, irrational);
  if (!fork.has_value() || !fork->isFork() ||
      fork->forkFirst() != rational || fork->forkSecond() != irrational)
    return false;
  return !classifyNumericBinaryOperation(add, irrational, int64).has_value();
}

struct ClassificationAuthorityRuntimeGuard {
  ClassificationAuthorityRuntimeGuard() {
    if (!runtimeClassificationAuthorityTestsHold())
      std::abort();
  }
};

const ClassificationAuthorityRuntimeGuard
    classificationAuthorityRuntimeGuard{};

} // namespace
