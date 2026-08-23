#ifndef DUALJ_SOURCE_EXACTSQRTINTRINSIC_H
#define DUALJ_SOURCE_EXACTSQRTINTRINSIC_H

// The compiler-owned exact-square-root construction intrinsic (N1.4-A).
//
// `sqrt(<nonnegative Int64 literal>)` is NOT a library function and NOT
// a host callable: its result class is value-dependent (Rational iff
// the radicand is an exact perfect square, else Irrational), which no
// fixed callable contract can express. It is a compiler-owned
// CONSTRUCTION authority with ordinary call-expression syntax.
//
// ONE shared predicate classifies the source node for every consumer
// (producer lane, flow lane, runtime preparation) — no scattered
// string matching. Shadowing follows the established host-callable
// law: the intrinsic is consulted ONLY when the callee did not resolve
// to a user-declared function, exactly like println.
//
// The v0 construction contract is deliberately narrow:
//   - exactly one argument;
//   - the argument must be a nonnegative Int64 literal (there are no
//     negative literals in the grammar; any negative-valued expression
//     is a non-literal Binary and is rejected here);
//   - no Complex, no Unknown.
//
// The perfect-square decision itself lives in the FLINT-free semantics
// authority (DualJ/Semantics/ExactSqrtClassification.h).

#include "DualJ/Semantics/ExactSqrtClassification.h"
#include "DualJ/Semantics/SemanticTypes.h"
#include "DualJ/Source/SourceSyntax.h"

#include <charconv>
#include <cstdint>
#include <string_view>

namespace dualj::source {

// The reserved compiler-owned spelling of the exact-sqrt construction.
inline constexpr std::string_view kExactSqrtIntrinsicSpelling = "sqrt";

struct ExactSqrtCallClassification {
  enum class Kind : std::uint8_t {
    // The node is not the exact-sqrt construction (different callee
    // spelling, or the callee resolved to a user-declared function —
    // checked by the caller before consulting this predicate).
    NotIntrinsic,
    // Valid construction: radicand and resultClass are set.
    Constructible,
    // The intrinsic spelling was used but the argument shape violates
    // the v0 construction contract.
    InvalidArgument,
  };

  Kind kind = Kind::NotIntrinsic;
  std::int64_t radicand = 0;
  semantics::SemanticType resultClass =
      semantics::SemanticType::builtin(semantics::BuiltinTypeKind::Rational);
};

// The ONE exact-sqrt call classification, shared by all analysis lanes
// and runtime preparation. `node` must be a Call node; the caller has
// already established that the callee did not resolve to a
// user-declared function.
[[nodiscard]] inline ExactSqrtCallClassification
classifyExactSqrtCall(const SourceSyntaxNode &node) {
  if (node.text != kExactSqrtIntrinsicSpelling)
    return {};
  if (node.children.size() != 1 ||
      node.children.front()->kind != SourceSyntaxKind::IntegerLiteral)
    return {ExactSqrtCallClassification::Kind::InvalidArgument, 0,
            semantics::SemanticType::builtin(
                semantics::BuiltinTypeKind::Rational)};
  std::int64_t radicand = 0;
  const std::string_view digits = node.children.front()->text;
  const auto parsed =
      std::from_chars(digits.data(), digits.data() + digits.size(), radicand);
  if (parsed.ec != std::errc() ||
      parsed.ptr != digits.data() + digits.size())
    return {ExactSqrtCallClassification::Kind::InvalidArgument, 0,
            semantics::SemanticType::builtin(
                semantics::BuiltinTypeKind::Rational)};
  return {ExactSqrtCallClassification::Kind::Constructible, radicand,
          semantics::classifyExactSqrtOfNonnegativeInt64(radicand)};
}

} // namespace dualj::source

#endif // DUALJ_SOURCE_EXACTSQRTINTRINSIC_H
