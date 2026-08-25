#ifndef DUALJ_SEMANTICS_FUNCTIONSEMANTICS_H
#define DUALJ_SEMANTICS_FUNCTIONSEMANTICS_H

#include "DualJ/Semantics/SemanticTypes.h"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace dualj::semantics {

// Stable source/function-semantic parameter position.
//
// This is deliberately not BindingId and not ContractParameterIndex.
// Compiler-local binding identity, function semantic position, and public
// contract boundary position are separate layers.
class FunctionParameterIndex {
public:
  constexpr explicit FunctionParameterIndex(
      std::uint32_t value)
      : value_(value) {}

  [[nodiscard]] constexpr std::uint32_t
  value() const {
    return value_;
  }

  friend constexpr bool operator==(
      FunctionParameterIndex,
      FunctionParameterIndex) = default;

  friend constexpr auto operator<=>(
      FunctionParameterIndex,
      FunctionParameterIndex) = default;

private:
  std::uint32_t value_;
};

// Function entry semantics are independent of assignment semantics.
//
// Borrow:
//   caller retains ownership at the function boundary.
//
// Consume:
//   ownership crosses the function boundary.
//
// Read versus Mutate is deliberately NOT represented here. Both are
// Borrow entry dispositions and are inferred/declared on a separate axis.
enum class FunctionParameterEntryDisposition
    : std::uint8_t {
  Borrow,
  Consume,
};

struct FunctionParameterSemantic {
  FunctionParameterIndex parameter;
  SemanticType type;
  FunctionParameterEntryDisposition entryDisposition;

  friend constexpr bool operator==(
      const FunctionParameterSemantic&,
      const FunctionParameterSemantic&) = default;
};

// Function-result value types are a distinct language-semantic layer.
//
// Unit is a real produced source/function result value, but it is
// deliberately not a SemanticType. SemanticType describes the produced
// value universe (builtin today, nominal-ready); Unit is the absence of
// such a value.
//
// Divergence / future Never is not represented here: it is control-flow
// bottom, not a produced value type.
enum class FunctionResultValueTypeKind
    : std::uint8_t {
  Unit,
  Mvm,
};

struct FunctionResultValueType {
  FunctionResultValueTypeKind kind;
  std::optional<SemanticType> mvmType;

  [[nodiscard]] static constexpr
  FunctionResultValueType unit() {
    return FunctionResultValueType{
        FunctionResultValueTypeKind::Unit,
        std::nullopt,
    };
  }

  [[nodiscard]] static constexpr
  FunctionResultValueType mvm(
      SemanticType type) {
    return FunctionResultValueType{
        FunctionResultValueTypeKind::Mvm,
        type,
    };
  }

  friend constexpr bool operator==(
      const FunctionResultValueType&,
      const FunctionResultValueType&) = default;
};

// Result expectation is signature authority, not dispatch authority.
//
// Infer means the eventual function-body result analysis must infer the value
// type from producing completion paths.
//
// Explicit means `-> T` is an expected semantic result contract. It does not
// authorize a post-hoc conversion of the produced result.
enum class FunctionResultExpectationKind
    : std::uint8_t {
  Infer,
  Explicit,
};

struct FunctionResultExpectation {
  FunctionResultExpectationKind kind;
  std::optional<FunctionResultValueType> valueType;

  [[nodiscard]] static constexpr
  FunctionResultExpectation infer() {
    return FunctionResultExpectation{
        FunctionResultExpectationKind::Infer,
        std::nullopt,
    };
  }

  [[nodiscard]] static constexpr
  FunctionResultExpectation explicitType(
      FunctionResultValueType type) {
    return FunctionResultExpectation{
        FunctionResultExpectationKind::Explicit,
        type,
    };
  }

  friend constexpr bool operator==(
      const FunctionResultExpectation&,
      const FunctionResultExpectation&) = default;
};

struct FunctionSignatureSemanticView {
  std::span<const FunctionParameterSemantic>
      parameters;

  // Keep existing aggregate view construction source-compatible while the
  // parser/HIR result producer remains intentionally absent.
  FunctionResultExpectation resultExpectation =
      FunctionResultExpectation::infer();
};

// Owning semantic representation of one function signature.
//
// This is not AST/HIR/MLIR. It is the minimal language-semantic substrate
// that those representations may later produce.
//
// The signature now owns parameter entry semantics and function-result
// expectation. Function-body completion/result evidence remains a separate
// analysis authority.
class FunctionSignatureSemantic {
public:
  explicit FunctionSignatureSemantic(
      std::vector<FunctionParameterSemantic> parameters,
      FunctionResultExpectation resultExpectation =
          FunctionResultExpectation::infer())
      : parameters_(std::move(parameters)),
        resultExpectation_(resultExpectation) {}

  [[nodiscard]]
  FunctionSignatureSemanticView view() const {
    return FunctionSignatureSemanticView{
        std::span<const FunctionParameterSemantic>{
            parameters_},
        resultExpectation_,
    };
  }

  [[nodiscard]]
  const std::vector<FunctionParameterSemantic>&
  parameters() const {
    return parameters_;
  }

  [[nodiscard]] constexpr
  FunctionResultExpectation
  resultExpectation() const {
    return resultExpectation_;
  }

private:
  std::vector<FunctionParameterSemantic>
      parameters_;

  FunctionResultExpectation
      resultExpectation_;
};

namespace function_semantics_validation_detail {

[[nodiscard]] constexpr bool
isWellFormed(SemanticType type) {
  // This is a STRUCTURAL well-formedness check only. It deliberately does
  // not claim TypeUniverse membership: a nominal identity is structurally
  // well-formed by construction, and membership in a semantic identity
  // domain is validated by the analyses that resolve nominal types
  // against their owning TypeUniverse, never by this check.
  if (const auto builtin = type.asBuiltin();
      builtin.has_value()) {
    switch (*builtin) {
    case BuiltinTypeKind::Float64:
    case BuiltinTypeKind::Float32:
    case BuiltinTypeKind::Int64:
    case BuiltinTypeKind::Bool:
    case BuiltinTypeKind::VectorFloat64:
    case BuiltinTypeKind::String:
    case BuiltinTypeKind::Rational:
    case BuiltinTypeKind::Irrational:
    case BuiltinTypeKind::TypeInfo:
      return true;
    }

    return false;
  }

  return true;
}

[[nodiscard]] constexpr bool
isKnown(
    FunctionParameterEntryDisposition disposition) {
  switch (disposition) {
  case FunctionParameterEntryDisposition::Borrow:
  case FunctionParameterEntryDisposition::Consume:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(
    FunctionResultValueTypeKind kind) {
  switch (kind) {
  case FunctionResultValueTypeKind::Unit:
  case FunctionResultValueTypeKind::Mvm:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(
    FunctionResultExpectationKind kind) {
  switch (kind) {
  case FunctionResultExpectationKind::Infer:
  case FunctionResultExpectationKind::Explicit:
    return true;
  }

  return false;
}

} // namespace function_semantics_validation_detail

[[nodiscard]] constexpr bool
isFunctionResultValueTypeWellFormed(
    const FunctionResultValueType& type) {
  using namespace
      function_semantics_validation_detail;

  if (!isKnown(type.kind))
    return false;

  switch (type.kind) {
  case FunctionResultValueTypeKind::Unit:
    return !type.mvmType.has_value();

  case FunctionResultValueTypeKind::Mvm:
    return type.mvmType.has_value() &&
           isWellFormed(*type.mvmType);
  }

  return false;
}

[[nodiscard]] constexpr bool
isFunctionResultExpectationWellFormed(
    const FunctionResultExpectation& expectation) {
  using namespace
      function_semantics_validation_detail;

  if (!isKnown(expectation.kind))
    return false;

  switch (expectation.kind) {
  case FunctionResultExpectationKind::Infer:
    return !expectation.valueType.has_value();

  case FunctionResultExpectationKind::Explicit:
    return expectation.valueType.has_value() &&
           isFunctionResultValueTypeWellFormed(
               *expectation.valueType);
  }

  return false;
}

[[nodiscard]] constexpr bool
isFunctionParameterSemanticWellFormed(
    const FunctionParameterSemantic& parameter,
    std::size_t expectedIndex) {
  return parameter.parameter.value() ==
             expectedIndex &&
         function_semantics_validation_detail::
             isWellFormed(parameter.type) &&
         function_semantics_validation_detail::
             isKnown(
                 parameter.entryDisposition);
}

[[nodiscard]] constexpr bool
isFunctionSignatureSemanticWellFormed(
    const FunctionSignatureSemanticView& signature) {
  if (!isFunctionResultExpectationWellFormed(
          signature.resultExpectation))
    return false;

  for (std::size_t i = 0;
       i < signature.parameters.size();
       ++i) {
    if (!isFunctionParameterSemanticWellFormed(
            signature.parameters[i],
            i))
      return false;
  }

  return true;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_FUNCTIONSEMANTICS_H
