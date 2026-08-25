#ifndef DUALJ_SOURCE_OUTPUTINTRINSICS_H
#define DUALJ_SOURCE_OUTPUTINTRINSICS_H

// The compiler-owned program-output intrinsics (N2 Gate B):
//
//   print(x)    writes Present(x) and appends NOTHING   (PRINT LAW)
//   println(x)  writes Present(x) then exactly ONE LF   (PRINTLN LAW)
//
// They are NOT library functions and NOT host callables: their argument
// domain is the open printable v0 set (String, Int64, Bool, Rational,
// Irrational), which no fixed canonical callable contract can express
// without a general overload system — and PRESENTATION != APPROXIMATION
// requires the runtime path to go through the ONE DualJ-owned
// Presentation Authority, never through a host formatter. They are
// compiler-owned operations with ordinary call-expression syntax.
//
// ONE shared classification decides for every consumer (producer lane,
// flow lane, runtime preparation) — no scattered string matching.
// Shadowing follows the established host-callable law: the intrinsic is
// consulted ONLY when the callee did not resolve to a user-declared
// function, exactly like the exact-sqrt construction.
//
// The BACKEND FIREWALL applies: printability is backend-independent
// source semantics. Backend OFF/ON agree on validity; only EXECUTION of
// exact-value output is capability-gated at preparation (OFF: Valid +
// NotExecutable). There is no Float64 rendering, no approximation, and
// no per-type host overload anywhere on this path.

#include "DualJ/Semantics/SemanticTypes.h"
#include "DualJ/Source/SourceSyntax.h"

#include <optional>
#include <string_view>

namespace dualj::source {

// The reserved compiler-owned spellings of the output intrinsics.
inline constexpr std::string_view kPrintIntrinsicSpelling = "print";
inline constexpr std::string_view kPrintlnIntrinsicSpelling = "println";

// The printable domain (N2 Gate A/B, extended by the Approximation
// Gate): exactly the types the DualJ Presentation Authority renders.
// Backend-independent: this is source SEMANTICS, not runtime capability.
// VectorFloat64, nominal aggregates, and Unit are NOT printable in v0.
[[nodiscard]] inline bool
isPrintableV0(semantics::SemanticType type) {
  const auto builtin = type.asBuiltin();
  if (!builtin.has_value())
    return false;
  switch (*builtin) {
  case semantics::BuiltinTypeKind::String:
  case semantics::BuiltinTypeKind::Int64:
  case semantics::BuiltinTypeKind::Bool:
  case semantics::BuiltinTypeKind::Float64:
  case semantics::BuiltinTypeKind::Float32:
  case semantics::BuiltinTypeKind::Rational:
  case semantics::BuiltinTypeKind::Irrational:
  case semantics::BuiltinTypeKind::TypeInfo:
    return true;
  case semantics::BuiltinTypeKind::VectorFloat64:
    return false;
  }
  return false;
}

struct OutputCallClassification {
  enum class Kind : std::uint8_t {
    // Different callee spelling — not an output intrinsic at all.
    NotOutput,
    // print / println with a wrong argument count.
    InvalidArity,
    // One argument whose type is not printable in v0 (or a Unit
    // argument, which carries no presentable value).
    NotPrintable,
    // Valid output operation. `newline` is the ONLY print/println
    // difference: println appends exactly one LF after the presentation.
    Printable,
  };

  Kind kind = Kind::NotOutput;
  bool newline = false;
};

// The ONE output-call classification, shared by all analysis lanes and
// runtime preparation. `node` must be a Call node; the caller has already
// established that the callee did not resolve to a user-declared
// function. `argumentType` is the caller-computed semantic type of the
// single argument (nullopt when the argument carries no Mvm value type,
// e.g. Unit); it is ignored unless the shape is print/println with
// exactly one argument.
[[nodiscard]] inline OutputCallClassification
classifyOutputCall(const SourceSyntaxNode &node,
                   std::optional<semantics::SemanticType> argumentType) {
  OutputCallClassification result;
  if (node.text == kPrintIntrinsicSpelling) {
    result.newline = false;
  } else if (node.text == kPrintlnIntrinsicSpelling) {
    result.newline = true;
  } else {
    return result;
  }
  if (node.children.size() != 1) {
    result.kind = OutputCallClassification::Kind::InvalidArity;
    return result;
  }
  result.kind = argumentType.has_value() && isPrintableV0(*argumentType)
                    ? OutputCallClassification::Kind::Printable
                    : OutputCallClassification::Kind::NotPrintable;
  return result;
}

} // namespace dualj::source

#endif // DUALJ_SOURCE_OUTPUTINTRINSICS_H
