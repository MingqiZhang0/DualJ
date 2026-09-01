#include "DualJ/Runtime/ReferencePresentation.h"

#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
#include "DualJ/Runtime/ExactValueConstruction.h"
#endif

#include <cstdint>
#include <climits>
#include <clocale>
#include <iostream>
#include <limits>
#include <source_location>
#include <string>

using namespace dualj::runtime;
using namespace dualj::semantics;

// N2 Gate A — Presentation Authority tests.
//
// The authority renders runtime values to deterministic UTF-8 text and
// does NOTHING else: it never classifies, never mints, never mutates,
// never releases, never approximates. PRESENTATION != APPROXIMATION:
// exact values render through the DualJ-owned exactPresentation() —
// never a decimal. The fail-closed domain (VectorFloat64,
// nominal aggregates, retired (erased) identities, unknown identities)
// yields std::nullopt, never a fallback spelling.

namespace {

std::size_t assertions = 0;
std::size_t failures = 0;

bool expect(bool condition,
            std::source_location where = std::source_location::current()) {
  ++assertions;
  if (!condition) {
    ++failures;
    std::cerr << "failed reference-presentation assertion at "
              << where.line() << "\n";
  }
  return condition;
}

constexpr SemanticType int64Type =
    SemanticType::builtin(BuiltinTypeKind::Int64);
constexpr SemanticType boolType = SemanticType::builtin(BuiltinTypeKind::Bool);
constexpr SemanticType float64Type =
    SemanticType::builtin(BuiltinTypeKind::Float64);
constexpr SemanticType stringType =
    SemanticType::builtin(BuiltinTypeKind::String);

void expectPresentation(const RuntimeValueStore &store,
                        RuntimeValueInstanceId value,
                        const std::string &expected) {
  const auto first = presentRuntimeValue(store, value);
  const auto second = presentRuntimeValue(store, value);
  expect(first.has_value());
  expect(second.has_value());
  if (first.has_value())
    expect(*first == expected);
  if (first.has_value() && second.has_value())
    expect(*first == *second);
}

} // namespace

int main() {
  RuntimeValueStore store;
  const std::size_t identitiesBefore = store.retainedIdentityCount();

  // Int64: decimal, '-' sign, no '+', including the extremes.
  expectPresentation(store,
                     store.mintScalar(int64Type, RuntimeScalarPayload::int64(0)),
                     "0");
  expectPresentation(store,
                     store.mintScalar(int64Type, RuntimeScalarPayload::int64(42)),
                     "42");
  expectPresentation(store,
                     store.mintScalar(int64Type,
                                      RuntimeScalarPayload::int64(-42)),
                     "-42");
  expectPresentation(
      store,
      store.mintScalar(int64Type, RuntimeScalarPayload::int64(
                                      std::numeric_limits<std::int64_t>::max())),
      "9223372036854775807");
  expectPresentation(
      store,
      store.mintScalar(int64Type, RuntimeScalarPayload::int64(
                                      std::numeric_limits<std::int64_t>::min())),
      "-9223372036854775808");

  // Bool: the source spellings.
  expectPresentation(store,
                     store.mintScalar(boolType, RuntimeScalarPayload::boolean(true)),
                     "true");
  expectPresentation(store,
                     store.mintScalar(boolType, RuntimeScalarPayload::boolean(false)),
                     "false");

  // String: its own decoded bytes verbatim — including embedded
  // newlines, which presentation must NOT terminate or escape.
  expectPresentation(store, store.mintString(stringType, "hello"), "hello");
  expectPresentation(store, store.mintString(stringType, ""), "");
  expectPresentation(store, store.mintString(stringType, "a\nb\t\\\"c"),
                     "a\nb\t\\\"c");

  // Approximation Gate: Float32/Float64 present as the canonical
  // shortest round-trip decimal (locale-independent, NaN/Inf/-0 spelled
  // deliberately). Rendering repeats deterministically.
  expectPresentation(store,
                     store.mintScalar(float64Type,
                                      RuntimeScalarPayload::float64(1.5)),
                     "1.5");
  expectPresentation(store,
                     store.mintScalar(float64Type,
                                      RuntimeScalarPayload::float64(0.0)),
                     "0");
  expectPresentation(store,
                     store.mintScalar(float64Type,
                                      RuntimeScalarPayload::float64(-0.0)),
                     "-0");
  expectPresentation(
      store,
      store.mintScalar(SemanticType::builtin(BuiltinTypeKind::Float32),
                       RuntimeScalarPayload::float32(1.5f)),
      "1.5");
  // NaN/Inf spellings are deliberate and canonical (all NaN payloads
  // present as the one spelling — canonicalization, not bitwise
  // identity).
  expectPresentation(store,
                     store.mintScalar(float64Type, RuntimeScalarPayload::float64(
                                        std::numeric_limits<double>::infinity())),
                     "inf");
  expectPresentation(store,
                     store.mintScalar(float64Type, RuntimeScalarPayload::float64(
                                        -std::numeric_limits<double>::infinity())),
                     "-inf");
  expectPresentation(store,
                     store.mintScalar(float64Type, RuntimeScalarPayload::float64(
                                        std::numeric_limits<double>::quiet_NaN())),
                     "nan");
  // Locale adversarial: std::to_chars is locale-independent by the C++
  // standard ([charconv] never consults the global locale). If the host
  // C library offers a comma-decimal locale, prove the point; otherwise
  // the guarantee is structural.
  if (std::setlocale(LC_ALL, "de_DE.UTF-8") != nullptr ||
      std::setlocale(LC_ALL, "fr_FR.UTF-8") != nullptr) {
    expectPresentation(store,
                       store.mintScalar(float64Type,
                                        RuntimeScalarPayload::float64(1.5)),
                       "1.5");
    std::setlocale(LC_ALL, "C");
  }

  // Fail-closed domain: unknown identities and retired (erased) entries
  // have no presentation.
  {
    expect(!presentRuntimeValue(store, RuntimeValueInstanceId(999999))
                .has_value());

    const auto doomed = store.mintString(stringType, "gone");
    expect(store.transitionOwnership(doomed,
                                     RuntimeValueOwnershipKind::Unpublished,
                                     RuntimeValueOwnershipKind::Evaluator));
    expect(store.retireOwnedTree(doomed,
                                 RuntimeValueOwnershipKind::Evaluator));
    expect(!presentRuntimeValue(store, doomed).has_value());

    // A scalar payload whose kind disagrees with the declared type is an
    // internal inconsistency: fail closed, never render.
    const auto mismatched =
        store.mintScalar(boolType, RuntimeScalarPayload::int64(7));
    expect(!presentRuntimeValue(store, mismatched).has_value());
  }

  // Presentation OBSERVES: no minting, no mutation, no release. The
  // store's identity count grew only through the mints above; the live
  // string payloads from the printable section are all still live.
  expect(store.retainedIdentityCount() > identitiesBefore);
  expect(store.liveStringPayloadCount() == 3);

#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  // Exact values (backend ON): Rational renders as canonical p/q;
  // Irrational renders as the DualJ-owned exact form. sqrt(2) * sqrt(3)
  // presents sqrt(6) — the mathematical value, never provenance replay.
  {
    const auto twoThirds = constructExactRealValue(
        store, ExactAlgebraicValue::rational(2, 3));
    expect(twoThirds.status == ExactValueConstructionStatus::Constructed);
    expect(twoThirds.instance.has_value());
    if (twoThirds.instance.has_value())
      expectPresentation(store, *twoThirds.instance, "2/3");

    const auto sqrt2 = constructExactRealValue(
        store, ExactAlgebraicValue::sqrtOfUnsigned(2));
    expect(sqrt2.status == ExactValueConstructionStatus::Constructed);
    if (sqrt2.instance.has_value())
      expectPresentation(store, *sqrt2.instance, "sqrt(2)");

    const auto sqrt6 = constructExactRealValue(
        store, ExactAlgebraicValue::sqrtOfUnsigned(2).multiply(
                   ExactAlgebraicValue::sqrtOfUnsigned(3)));
    expect(sqrt6.status == ExactValueConstructionStatus::Constructed);
    if (sqrt6.instance.has_value())
      expectPresentation(store, *sqrt6.instance, "sqrt(6)");

    const auto fallback = constructExactRealValue(
        store, ExactAlgebraicValue::sqrtOfUnsigned(2).add(
                   ExactAlgebraicValue::sqrtOfUnsigned(3)));
    expect(fallback.status == ExactValueConstructionStatus::Constructed);
    if (fallback.instance.has_value())
      expectPresentation(store, *fallback.instance,
                         "root(x^4 - 10*x^2 + 1, 4)");

    // Presentation does not alter the committed classification, does
    // not release the payload, and does not mint new identities.
    if (sqrt2.instance.has_value()) {
      const std::size_t before = store.retainedIdentityCount();
      const auto again = presentRuntimeValue(store, *sqrt2.instance);
      expect(again.has_value() && *again == "sqrt(2)");
      expect(store.retainedIdentityCount() == before);
      expect(store.exactReal(*sqrt2.instance) != nullptr);
      const auto *type = store.typeOf(*sqrt2.instance);
      expect(type != nullptr &&
             *type == SemanticType::builtin(BuiltinTypeKind::Irrational));
    }
    if (twoThirds.instance.has_value()) {
      const auto *type = store.typeOf(*twoThirds.instance);
      expect(type != nullptr &&
             *type == SemanticType::builtin(BuiltinTypeKind::Rational));
    }
  }
#else
  // Backend OFF: exact types have no runtime values and presentation
  // fails closed — there is no approximation path to reach instead.
  {
    // Backend OFF: exact types have no runtime values and presentation
    // fails closed — there is no approximation path to reach instead.
    // (Nothing to mint here; exact values cannot exist at runtime OFF.)
  }
#endif

  std::cerr << "REFERENCE_PRESENTATION_PASS assertions=" << assertions
            << " failures=" << failures << "\n";
  return failures == 0 ? 0 : 1;
}
