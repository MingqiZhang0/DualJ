#ifndef DUALJ_SEMANTICS_NUMERICCLASSIFICATIONAUTHORITY_H
#define DUALJ_SEMANTICS_NUMERICCLASSIFICATIONAUTHORITY_H

#include "DualJ/Semantics/SemanticTypes.h"

#include <cstdint>
#include <optional>

namespace dualj::semantics {

// Numeric classification fork v0 (N1): the compiler-owned authority over
// the exact-real classification classes Rational (Q) and Irrational (I).
//
// These classes are mathematical semantic classes of exact real numbers,
// not representations and not approximations. Float64 can NEVER serve as
// Irrational authority: every finite binary floating-point value is a
// rational number, so a host float can witness Q but can never witness I.
//
// WHY A FORK EXISTS AT ALL
//
// Some numeric operations are mathematically non-closed over a single
// classification class: the result domain genuinely spans two disjoint
// mathematical classes. `Irrational * Irrational` is the canonical case:
// sqrt(2)*sqrt(2) = 2 is rational while sqrt(2)*sqrt(3) is irrational.
// The fork is therefore a property of MATHEMATICS, not of compiler
// uncertainty — the compiler knows the result is exactly one of the two
// classes; it cannot know which one without the (absent) value-level
// irrationality proof. The two-alternative unresolved outcome machinery
// (function result alternatives) already models exactly this closed
// completion protocol, so a non-closed operation becomes a SECOND
// producer kind of that machinery. Source syntax can never mint a fork:
// only this authority can.
//
// THE THREE FROZEN FORMATION CONDITIONS
//
// Every fork this authority produces satisfies all three:
//
//   1. COVERAGE. Range(op) over the declared operand classes is a subset
//      of A u B within the real universe: no result value can fall
//      outside the declared alternative set.
//   2. DISJOINTNESS. Q and I are disjoint by definition (Q n I = {}),
//      so at most one branch is ever active for any concrete result:
//      the fork is a genuine alternative, never an overlap.
//   3. GENUINE FORK. Both branches are reachable by real operands (see
//      the witnesses in the table below). A row whose range is closed
//      inside one class must NEVER produce a fork — Q+Q, Q-Q and Q*Q
//      are always Ordinary(Q), and the mixed-add rows are always
//      Ordinary(I).
//
// Protocol shape is frozen: exactly two alternatives, both NORMAL, no
// `!`/ERROR role exists in numeric v0; presentation order is always
// {Rational, Irrational} and downstream identity is set-like
// (payloadType + role), so source order is presentation-only.
//
// THE FROZEN CLOSURE TABLE (Q = Rational, I = Irrational)
//
//   Q+Q, Q-Q, Q*Q -> Ordinary(Q)   closed: must never fork
//   I+Q, Q+I, I-Q, Q-I -> Ordinary(I)
//        closed: rational + irrational is always irrational
//   I*Q, Q*I -> Fork{Q, I}
//        q = 0 gives 0 in Q; q != 0 gives irrational
//   I+I, I-I -> Fork{Q, I}
//        sqrt(2) + (1 - sqrt(2)) = 1 in Q; sqrt(2) + sqrt(3) irrational
//   I*I -> Fork{Q, I}
//        sqrt(2)*sqrt(2) = 2 in Q; sqrt(2)*sqrt(3) irrational
//
// Division is deliberately excluded in v0: divisor partiality (division
// by zero) is a completion question, not a classification question, and
// 0/q edge cases would have to be settled before I/Q rows are freezable.
//
// Any operand outside the classification classes is UNAUTHORIZED here:
// mixed Int64/Rational stays rejected by the existing exact-type law,
// and the mixed Rational/Irrational rows above are the ONLY mixed case
// this authority accepts. nullopt means "no classification authority" —
// callers must route it to the existing operand-type rejection.
//
// TWO CONTRACT KINDS, ONE TRANSPORT (N1.1 consolidation)
//
// The shared fork transport (alternative identity = payloadType + role,
// set-like comparison, exact forwarding, handle/case elimination) carries
// two DISTINCT contract kinds, and neither may impose its formation law
// on the other:
//
//   - COMPLETION CONTRACT (function result alternatives, v0.0.1): the
//     finite closed set of outcomes a callable is PERMITTED to expose.
//     Conservative over-approximation is legal:
//     ObservedOutcomes(f) subset-of DeclaredOutcomes(f). The declared
//     signature is the caller-visible authority; a declared alternative
//     without body evidence is tolerated.
//   - CLASSIFICATION CONTRACT (this authority): the EXACT mathematical
//     classification of one compiler-owned operation. The verdict itself
//     must satisfy Coverage, Disjointness and Genuine Fork/minimality —
//     this authority must never mint Fork{Q, I} for a closed Q*Q row.
//     But that minimality binds the AUTHORITY, not function signatures:
//     a function contract `-> Q ? I` is a Completion Contract and is not
//     rejected merely because its current body only produces Q.
//
// CLASSIFICATION EVIDENCE AND THE AUTHORITY CHAIN (N1.1, forward-looking)
//
// Static validity of Fork{A, B} does NOT imply the engine can classify a
// concrete computed value. The authority chain is one-directional and no
// layer may invent authority belonging to another:
//
//   source semantic classes
//     -> this authority (legal result domain of the operation)
//     -> closed Classification Fork
//     -> exact computation (runtime representation; never semantic truth)
//     -> classification evidence (an exact witness that one concrete
//        result belongs to one authorized class: e.g. a canonical minimal
//        polynomial of degree 1 proves Rational; degree > 1 proves
//        Irrational within the algebraic domain)
//     -> evidence validation against the authorized fork
//     -> active semantic alternative commit (branch identity established
//        BEFORE the ValueInstance is published; no post-commit mutation)
//
// A physical carrier or runtime tag is NEVER the authority; evidence is.
// Classifier inability is an execution-readiness fact (NotExecutable /
// NotReady / preparation-unsupported), never a third semantic branch —
// `Unknown` is not a mathematical class and must never enter the fork.

// True exactly for the two builtin exact-real classification classes.
// Nominal types are never classification classes.
[[nodiscard]] constexpr bool
isNumericClassificationClass(SemanticType type) {
  const auto builtin = type.asBuiltin();
  return builtin.has_value() &&
         (*builtin == BuiltinTypeKind::Rational ||
          *builtin == BuiltinTypeKind::Irrational);
}

// The operators this authority classifies. Division is not present: see
// the header comment.
enum class NumericBinaryArithmeticOperator : std::uint8_t {
  Add,
  Subtract,
  Multiply,
};

// The verdict of one classified operation: either an Ordinary result
// type (the operation is closed inside one class) or a Fork of exactly
// two classes. first/second are PRESENTATION ORDER ONLY — always
// Rational first, then Irrational; downstream alternative identity is
// set-like over (payloadType, role).
class NumericBinaryOperationVerdict {
public:
  enum class Kind : std::uint8_t {
    Ordinary,
    Fork,
  };

  [[nodiscard]] static constexpr NumericBinaryOperationVerdict
  ordinary(SemanticType type) {
    return NumericBinaryOperationVerdict{Kind::Ordinary, type, type};
  }

  [[nodiscard]] static constexpr NumericBinaryOperationVerdict
  fork(SemanticType first, SemanticType second) {
    return NumericBinaryOperationVerdict{Kind::Fork, first, second};
  }

  [[nodiscard]] constexpr Kind kind() const { return kind_; }
  [[nodiscard]] constexpr bool isOrdinary() const {
    return kind_ == Kind::Ordinary;
  }
  [[nodiscard]] constexpr bool isFork() const { return kind_ == Kind::Fork; }

  // Ordinary payload. Meaningful only when isOrdinary().
  [[nodiscard]] constexpr SemanticType ordinaryType() const {
    return first_;
  }
  // Fork alternatives in frozen presentation order {Rational,
  // Irrational}. Meaningful only when isFork().
  [[nodiscard]] constexpr SemanticType forkFirst() const { return first_; }
  [[nodiscard]] constexpr SemanticType forkSecond() const { return second_; }

  friend constexpr bool
  operator==(const NumericBinaryOperationVerdict &,
             const NumericBinaryOperationVerdict &) = default;

private:
  constexpr NumericBinaryOperationVerdict(Kind kind, SemanticType first,
                                          SemanticType second)
      : kind_(kind), first_(first), second_(second) {}

  Kind kind_;
  SemanticType first_;
  SemanticType second_;
};

// The sole classification authority. Returns std::nullopt for every
// unauthorized combination: any non-classification-class operand, and
// (defensively) any operator outside the frozen enum.
[[nodiscard]] constexpr std::optional<NumericBinaryOperationVerdict>
classifyNumericBinaryOperation(NumericBinaryArithmeticOperator op,
                               SemanticType lhs, SemanticType rhs) {
  constexpr SemanticType rational =
      SemanticType::builtin(BuiltinTypeKind::Rational);
  constexpr SemanticType irrational =
      SemanticType::builtin(BuiltinTypeKind::Irrational);

  const bool lhsRational = lhs == rational;
  const bool lhsIrrational = lhs == irrational;
  const bool rhsRational = rhs == rational;
  const bool rhsIrrational = rhs == irrational;
  if (!(lhsRational || lhsIrrational) || !(rhsRational || rhsIrrational))
    return std::nullopt;

  switch (op) {
  case NumericBinaryArithmeticOperator::Add:
  case NumericBinaryArithmeticOperator::Subtract:
    // Closed rows never fork: Q stays Q; one irrational addend always
    // dominates to I. Only I (op) I spans both classes.
    if (lhsRational && rhsRational)
      return NumericBinaryOperationVerdict::ordinary(rational);
    if (lhsIrrational && rhsIrrational)
      return NumericBinaryOperationVerdict::fork(rational, irrational);
    return NumericBinaryOperationVerdict::ordinary(irrational);
  case NumericBinaryArithmeticOperator::Multiply:
    // Q*Q is closed. Every row involving I forks: a zero rational factor
    // collapses to 0 in Q, a nonzero one stays irrational.
    if (lhsRational && rhsRational)
      return NumericBinaryOperationVerdict::ordinary(rational);
    return NumericBinaryOperationVerdict::fork(rational, irrational);
  }

  return std::nullopt;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_NUMERICCLASSIFICATIONAUTHORITY_H
