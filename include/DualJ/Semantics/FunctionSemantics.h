#ifndef DUALJ_SEMANTICS_FUNCTIONSEMANTICS_H
#define DUALJ_SEMANTICS_FUNCTIONSEMANTICS_H

#include "DualJ/Semantics/SemanticTypes.h"

#include <compare>
#include <cstddef>
#include <cstdint>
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
  MvmTypeKind type;
  FunctionParameterEntryDisposition entryDisposition;

  friend constexpr bool operator==(
      const FunctionParameterSemantic&,
      const FunctionParameterSemantic&) = default;
};

struct FunctionSignatureSemanticView {
  std::span<const FunctionParameterSemantic>
      parameters;
};

// Owning semantic representation of one function signature.
//
// This is not AST/HIR/MLIR. It is the minimal language-semantic substrate
// that those representations may later produce.
//
// v0 intentionally owns only parameters. Function result/body semantics are
// added only when their authoritative representation has been designed.
class FunctionSignatureSemantic {
public:
  explicit FunctionSignatureSemantic(
      std::vector<FunctionParameterSemantic> parameters)
      : parameters_(std::move(parameters)) {}

  [[nodiscard]]
  FunctionSignatureSemanticView view() const {
    return FunctionSignatureSemanticView{
        std::span<const FunctionParameterSemantic>{
            parameters_},
    };
  }

  [[nodiscard]]
  const std::vector<FunctionParameterSemantic>&
  parameters() const {
    return parameters_;
  }

private:
  std::vector<FunctionParameterSemantic>
      parameters_;
};

namespace function_semantics_validation_detail {

[[nodiscard]] constexpr bool
isKnown(MvmTypeKind type) {
  switch (type) {
  case MvmTypeKind::Float64:
  case MvmTypeKind::Int64:
  case MvmTypeKind::Bool:
  case MvmTypeKind::VectorFloat64:
    return true;
  }

  return false;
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

} // namespace function_semantics_validation_detail

[[nodiscard]] constexpr bool
isFunctionParameterSemanticWellFormed(
    const FunctionParameterSemantic& parameter,
    std::size_t expectedIndex) {
  return parameter.parameter.value() ==
             expectedIndex &&
         function_semantics_validation_detail::
             isKnown(parameter.type) &&
         function_semantics_validation_detail::
             isKnown(
                 parameter.entryDisposition);
}

[[nodiscard]] constexpr bool
isFunctionSignatureSemanticWellFormed(
    const FunctionSignatureSemanticView& signature) {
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
