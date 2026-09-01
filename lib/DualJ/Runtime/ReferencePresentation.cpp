#include "DualJ/Runtime/ReferencePresentation.h"

// The Presentation Authority's exact branch calls
// ExactAlgebraicValue::exactPresentation() — the DualJ-owned exact
// renderer. Backend-OFF builds never compile or reference it: exact
// values cannot exist at runtime there, and presentation fails closed
// rather than approximating.
//
// Approximation Gate: Float32/Float64 present as the CANONICAL shortest
// round-trip decimal (see canonicalFloatText below). This is
// presentation of an already-approximate value — never an approximation
// of an exact one.

#include <charconv>
#include <cmath>
#include <string>

namespace dualj::runtime {

namespace {

// Canonical floating presentation law (Approximation Gate, frozen):
//
//   - finite: the SHORTEST decimal that converts back to the SAME IEEE
//     value when parsed as the SAME destination type (round-trip), via
//     std::to_chars with no format/precision argument. std::to_chars is
//     locale-independent by the C++ standard (it never consults the
//     global C locale — no ',' decimal separator can appear), and its
//     shortest-round-trip guarantee is the documented contract.
//   - -0.0 presents as "-0" (signed zero is preserved, never
//     canonicalized away).
//   - infinity: "inf" / "-inf"; NaN: "nan" (all NaN payloads present as
//     the one canonical spelling — presentation canonicalization, not
//     bitwise identity).
//
// Presentation text is human-facing canonical text; it is NOT a
// numerical conversion authority (the approx.* path never goes through
// text).
template <typename Float>
std::string canonicalFloatText(Float value) {
  if (std::isnan(value))
    return "nan";
  if (std::isinf(value))
    return std::signbit(value) ? "-inf" : "inf";
  char buffer[64];
  const auto rendered =
      std::to_chars(buffer, buffer + sizeof(buffer), value);
  return std::string(buffer, rendered.ptr);
}

} // namespace

std::optional<std::string>
presentRuntimeValue(const RuntimeValueStore &store,
                    RuntimeValueInstanceId value) {
  const auto *type = store.typeOf(value);
  if (type == nullptr)
    return std::nullopt;
  const auto builtin = type->asBuiltin();
  if (!builtin.has_value())
    return std::nullopt; // nominal aggregates: not printable in v0

  switch (*builtin) {
  case semantics::BuiltinTypeKind::Int64: {
    const auto *scalar = store.scalar(value);
    if (scalar == nullptr || scalar->kind != RuntimeScalarKind::Int64)
      return std::nullopt;
    return std::to_string(scalar->int64Value);
  }
  case semantics::BuiltinTypeKind::Bool: {
    const auto *scalar = store.scalar(value);
    if (scalar == nullptr || scalar->kind != RuntimeScalarKind::Bool)
      return std::nullopt;
    return scalar->boolValue ? std::string("true") : std::string("false");
  }
  case semantics::BuiltinTypeKind::String: {
    // String values present as their own bytes verbatim. A retired
    // (erased) identity has no store entry at all: fail closed.
    const auto *text = store.string(value);
    if (text == nullptr)
      return std::nullopt;
    return text->bytes;
  }
  case semantics::BuiltinTypeKind::Float64: {
    const auto *scalar = store.scalar(value);
    if (scalar == nullptr || scalar->kind != RuntimeScalarKind::Float64)
      return std::nullopt;
    return canonicalFloatText(scalar->float64Value);
  }
  case semantics::BuiltinTypeKind::Float32: {
    const auto *scalar = store.scalar(value);
    if (scalar == nullptr || scalar->kind != RuntimeScalarKind::Float32)
      return std::nullopt;
    return canonicalFloatText(scalar->float32Value);
  }
  case semantics::BuiltinTypeKind::Rational:
  case semantics::BuiltinTypeKind::Irrational: {
#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
    const auto *exact = store.exactReal(value);
    if (exact == nullptr)
      return std::nullopt; // released payload: fail closed
    return exact->exactValue().exactPresentation();
#else
    // Backend OFF: exact values cannot exist at runtime. Fail closed —
    // NEVER a decimal approximation.
    return std::nullopt;
#endif
  }
  case semantics::BuiltinTypeKind::TypeInfo: {
    const auto *descriptor = store.typeInfo(value);
    if (descriptor == nullptr ||
        !semantics::isObservedTypeWellFormed(descriptor->observed))
      return std::nullopt;
    if (descriptor->observed.kind ==
        semantics::ObservedType::Kind::Unclarified)
      return std::string("Unclarified<Rational,Irrational>");
    const auto builtin = descriptor->observed.concrete->asBuiltin();
    if (builtin == semantics::BuiltinTypeKind::Rational)
      return std::string("Rational");
    if (builtin == semantics::BuiltinTypeKind::Irrational)
      return std::string("Irrational");
    return std::nullopt;
  }
  case semantics::BuiltinTypeKind::VectorFloat64:
    // Not printable in v0.
    return std::nullopt;
  }
  return std::nullopt;
}

} // namespace dualj::runtime
