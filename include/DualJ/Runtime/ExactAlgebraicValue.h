#ifndef DUALJ_RUNTIME_EXACTALGEBRAICVALUE_H
#define DUALJ_RUNTIME_EXACTALGEBRAICVALUE_H

// Exact algebraic runtime substrate (N1.2, PATH B).
//
// This header is the INTERNAL exact-algebraic carrier boundary of the
// Reference Engine. It deliberately exposes NO third-party headers and
// NO representation details: the backend (FLINT qqbar) is an
// implementation of an exact algorithm and an evidence-producing trusted
// dependency, never a semantic authority. DualJ source semantics
// (NumericClassificationAuthority) must remain unchanged if the backend
// is replaced.
//
// Authority boundary (frozen by N1/N1.1):
//
//   NumericClassificationAuthority   legal result domain of an operation
//     != ExactAlgebraicValue         physical exact carrier
//     != classification evidence     exact witness about ONE candidate
//     != active alternative commit   publication of an authorized branch
//
// REPRESENTATION-DOMAIN LAW: DualJ Irrational means R \ Q. This carrier
// covers only the exact real ALGEBRAIC numbers — a supported subset, not
// the definition of the source semantic class.
//
// REAL-ONLY LAW: the backend is complex-capable, but DualJ Rational and
// Irrational values are real by definition. A non-real candidate (e.g. i)
// belongs to NEITHER class; algebraic degree is NOT realness.
//
// This substrate is API-level only in N1.2: no DualJ source syntax
// constructs these values yet, and supportedSemanticsOf still fails
// closed for Rational/Irrational (source execution remains HOLD).

#include "DualJ/Semantics/NumericClassificationAuthority.h"
#include "DualJ/Semantics/SemanticTypes.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace dualj::runtime {

// One exact algebraic value. Copyable (deep exact copy), movable,
// RAII-managed: construction and destruction go through the backend's
// documented init/clear lifecycle exactly once per object. Copies are
// mathematically equal but independent objects — mathematical equality
// never defines object identity.
class ExactAlgebraicValue {
public:
  ExactAlgebraicValue(const ExactAlgebraicValue &);
  ExactAlgebraicValue(ExactAlgebraicValue &&) noexcept;
  ExactAlgebraicValue &operator=(const ExactAlgebraicValue &);
  ExactAlgebraicValue &operator=(ExactAlgebraicValue &&) noexcept;
  ~ExactAlgebraicValue();

  // Construction operations. These are carrier operations, NOT DualJ
  // source syntax: N1.2 adds no source-level constructors.
  static ExactAlgebraicValue integer(std::int64_t value);
  // Precondition: denominator != 0 (internal API; violation aborts).
  static ExactAlgebraicValue rational(std::int64_t numerator,
                                      std::int64_t denominator);
  static ExactAlgebraicValue sqrtOfUnsigned(std::uint64_t radicand);
  // The imaginary unit. Exists so the real-only invariant can be tested
  // adversarially; it is NOT a legal DualJ Rational/Irrational value.
  static ExactAlgebraicValue imaginaryUnit();

  // Exact arithmetic, mirroring the operators the
  // NumericClassificationAuthority classifies in v0. Division stays out.
  [[nodiscard]] ExactAlgebraicValue add(const ExactAlgebraicValue &) const;
  [[nodiscard]] ExactAlgebraicValue
  subtract(const ExactAlgebraicValue &) const;
  [[nodiscard]] ExactAlgebraicValue
  multiply(const ExactAlgebraicValue &) const;

  // Exact predicates. These are evidence-producing queries over the
  // canonical exact representation (unique reduced minimal polynomial +
  // isolating interval), never approximations.
  [[nodiscard]] bool isReal() const;
  [[nodiscard]] bool isRational() const;
  [[nodiscard]] bool isInteger() const;
  [[nodiscard]] std::int64_t algebraicDegree() const;

  // Exact mathematical equality of two algebraic values. This is value
  // equality only; it says nothing about object/ValueInstance identity.
  [[nodiscard]] bool mathematicallyEquals(
      const ExactAlgebraicValue &) const;

  // Exact rational extraction: the reduced numerator/denominator when
  // they fit the host Int64 (the substrate tests use small witnesses).
  // nullopt when the value is not rational or does not fit.
  [[nodiscard]] std::optional<std::pair<std::int64_t, std::int64_t>>
  toRationalInt64() const;

  // N2 Gate A EXACT PRESENTATION (backend-ON builds only): the canonical
  // DualJ-owned exact text of this value. Rational -> canonical p/q
  // (reduced, q > 0, q == 1 prints p alone; arbitrary precision, never
  // routed through Int64). Irrational -> pretty quadratic form when the
  // degree-2 canonical tuple exists (sqrt(2), -sqrt(2), sqrt(6),
  // (1 + sqrt(5))/2), else the total exact fallback
  // root(<primitive minimal polynomial>, <1-based index among the real
  // roots in increasing order>). NEVER a decimal approximation, never
  // backend debug output, and provenance-independent: the text is a
  // function of the mathematical value only.
  //
  // Precondition: isReal() (DualJ exact values are real by the
  // real-only law); a non-real candidate aborts — presentation is a
  // renderer of legal exact values, not a classifier.
  [[nodiscard]] std::string exactPresentation() const;

  // Approximation Gate (backend-ON only): the explicit exact ->
  // IEEE-754 conversion behind approx.float32 / approx.float64.
  // Round-to-nearest, ties-to-even, computed by DualJ-owned
  // arbitrary-precision integer arithmetic over the exact value —
  // NEVER through a host double/float intermediate (no double
  // rounding), never through presentation text. Rational values are
  // rounded directly from the canonical fmpq; irrational values are
  // bracketed by exact dyadic interval bounds until directed rounding
  // of both bounds agrees (an irrational is never exactly on a rounding
  // boundary, so this terminates). Overflow -> +/-inf, tiny negative
  // -> -0, subnormals handled explicitly; NaN is impossible (exact
  // reals are finite). Precondition: isReal(); a non-real candidate
  // aborts. The value is observed, never modified.
  [[nodiscard]] float approximateToBinary32() const;
  [[nodiscard]] double approximateToBinary64() const;

private:
  struct Impl;
  explicit ExactAlgebraicValue(std::unique_ptr<Impl>) noexcept;
  std::unique_ptr<Impl> impl_;
};

// The classification of ONE concrete exact candidate. NonReal is an
// engine/precondition state (an invalid runtime-domain candidate), NEVER
// a semantic alternative: DualJ forks have no Unknown branch and no
// complex branch.
enum class ExactRealClassification : std::uint8_t {
  Rational,
  Irrational,
  NonReal,
};

// The exact classifier. Computes classification evidence from the
// candidate's canonical exact representation:
//
//   isReal && isRational      -> Rational
//   isReal && !isRational     -> Irrational
//   !isReal                   -> NonReal (reject; never Irrational)
//
// Degree is explanatory evidence only; realness is mandatory.
[[nodiscard]] ExactRealClassification
classifyExactAlgebraic(const ExactAlgebraicValue &candidate);

enum class ExactBranchCommitStatus : std::uint8_t {
  // The candidate classified to a branch that the statically authorized
  // operation verdict authorizes; branch() holds the committed class.
  Committed,
  // The candidate is not real: an invalid runtime-domain state. This is
  // an engine/precondition failure, not a semantic outcome.
  NonRealCandidate,
  // The exact evidence contradicts the static authority (e.g. an
  // Irrational candidate under an Ordinary(Rational) verdict). The
  // static NumericClassificationAuthority is superior; the runtime must
  // never widen a contract to fit evidence. This is an invariant
  // violation, to be mapped to EngineFault by the execution layer.
  EvidenceOutsideAuthority,
};

struct ExactBranchCommit {
  ExactBranchCommitStatus status;
  // Present only when status == Committed.
  std::optional<semantics::SemanticType> branch;
};

// Evidence validation and branch commit in ONE transaction: the evidence
// is transient, produced from THIS candidate and immediately validated
// against the statically authorized verdict — detached evidence can
// never authorize a branch for a different value.
[[nodiscard]] ExactBranchCommit commitExactBranch(
    const ExactAlgebraicValue &candidate,
    const semantics::NumericBinaryOperationVerdict &authorized);

} // namespace dualj::runtime

#endif // DUALJ_RUNTIME_EXACTALGEBRAICVALUE_H
