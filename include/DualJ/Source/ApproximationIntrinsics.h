#ifndef DUALJ_SOURCE_APPROXIMATIONINTRINSICS_H
#define DUALJ_SOURCE_APPROXIMATIONINTRINSICS_H

// The compiler-owned explicit-approximation intrinsics (Approximation
// Gate, 0.0.2):
//
//   approx.float32(x)  exact value x -> NEW IEEE-754 binary32 value
//   approx.float64(x)  exact value x -> NEW IEEE-754 binary64 value
//
// approx.* is EXACT -> APPROXIMATE, explicitly invoked, round-to-nearest
// ties-to-even. It is NOT a general cast system: no integer narrowing,
// no wrapping, no saturation, no float->integer rounding, and no
// approximate->approximate conversion (approx.float32(Float64) is
// rejected — that belongs to a future conversion gate). The source value
// is never consumed, mutated, or reclassified.
//
// The qualified spelling `approx.float32` is parsed as ONE
// compiler-owned callee spelling (a Call node whose text is the dotted
// name); the parser recognizes exactly this shape structurally. No
// namespaces, no member dispatch, no method syntax is introduced.
//
// ONE shared classification decides for every consumer (producer lane,
// flow lane, runtime preparation) — no scattered string matching. A
// dotted callee can never resolve to a user-declared function (user
// identifiers cannot contain '.'), so no shadowing conflict exists.
//
// BACKEND FIREWALL: the accepted source domain is Int64, Rational,
// Irrational (the exact real numbers of the current taxonomy). Source
// validity is backend-independent; Rational/Irrational arguments execute
// only with the exact algebraic backend (OFF: Valid + NotExecutable),
// while Int64 arguments execute in both configurations.

#include "DualJ/Semantics/SemanticTypes.h"
#include "DualJ/Source/SourceSyntax.h"

#include <optional>
#include <string_view>

namespace dualj::source {

// The reserved compiler-owned qualified spellings.
inline constexpr std::string_view kApproxFloat32Spelling = "approx.float32";
inline constexpr std::string_view kApproxFloat64Spelling = "approx.float64";

// The exact source domain of approx.*: the exact real numbers of the
// current numeric taxonomy. Int64 IS an exact numeric type (exact
// integers); Float32/Float64 are NOT (approximate -> approximate is a
// deferred conversion-gate concern).
[[nodiscard]] inline bool
isApproximableExactV0(semantics::SemanticType type) {
  const auto builtin = type.asBuiltin();
  if (!builtin.has_value())
    return false;
  switch (*builtin) {
  case semantics::BuiltinTypeKind::Int64:
  case semantics::BuiltinTypeKind::Rational:
  case semantics::BuiltinTypeKind::Irrational:
    return true;
  case semantics::BuiltinTypeKind::Float64:
  case semantics::BuiltinTypeKind::Float32:
  case semantics::BuiltinTypeKind::Bool:
  case semantics::BuiltinTypeKind::String:
  case semantics::BuiltinTypeKind::TypeInfo:
  case semantics::BuiltinTypeKind::VectorFloat64:
    return false;
  }
  return false;
}

struct ApproxCallClassification {
  enum class Kind : std::uint8_t {
    // Different callee spelling — not an approximation intrinsic.
    NotApprox,
    // Wrong argument count.
    InvalidArity,
    // One argument whose type is not in the exact source domain.
    NotApproximable,
    // Valid approximation; target is the destination builtin type.
    Approximable,
  };

  Kind kind = Kind::NotApprox;
  semantics::SemanticType target =
      semantics::SemanticType::builtin(semantics::BuiltinTypeKind::Float64);
};

// The ONE approximation-call classification, shared by all analysis
// lanes and runtime preparation. `node` must be a Call node whose callee
// did not resolve to a user-declared function. `argumentType` is the
// caller-computed semantic type of the single argument (nullopt when the
// argument carries no Mvm value type, e.g. Unit).
[[nodiscard]] inline ApproxCallClassification
classifyApproxCall(const SourceSyntaxNode &node,
                   std::optional<semantics::SemanticType> argumentType) {
  ApproxCallClassification result;
  if (node.text == kApproxFloat32Spelling) {
    result.target = semantics::SemanticType::builtin(
        semantics::BuiltinTypeKind::Float32);
  } else if (node.text == kApproxFloat64Spelling) {
    result.target = semantics::SemanticType::builtin(
        semantics::BuiltinTypeKind::Float64);
  } else {
    return result;
  }
  if (node.children.size() != 1) {
    result.kind = ApproxCallClassification::Kind::InvalidArity;
    return result;
  }
  result.kind =
      argumentType.has_value() && isApproximableExactV0(*argumentType)
          ? ApproxCallClassification::Kind::Approximable
          : ApproxCallClassification::Kind::NotApproximable;
  return result;
}

} // namespace dualj::source

#endif // DUALJ_SOURCE_APPROXIMATIONINTRINSICS_H
