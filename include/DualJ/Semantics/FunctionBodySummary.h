#ifndef DUALJ_SEMANTICS_FUNCTIONBODYSUMMARY_H
#define DUALJ_SEMANTICS_FUNCTIONBODYSUMMARY_H

#include "DualJ/Semantics/PublicContract.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace dualj::semantics {

// Analysis knowledge and public contract semantics are different layers.
//
// AnalysisFact<T>::unknown() means:
//   "the compiler analysis cannot currently prove this fact".
//
// It must NEVER be silently translated into a public-contract value such as
// ResultRelation::Unspecified. Contract projection must handle missing
// analysis knowledge explicitly.
template <typename T>
class AnalysisFact {
public:
  [[nodiscard]] static constexpr
  AnalysisFact unknown() {
    return AnalysisFact{std::nullopt};
  }

  [[nodiscard]] static constexpr
  AnalysisFact known(T value) {
    return AnalysisFact{
        std::optional<T>{value}};
  }

  [[nodiscard]] constexpr bool
  isKnown() const {
    return value_.has_value();
  }

  [[nodiscard]] constexpr
  const std::optional<T>& value() const {
    return value_;
  }

  friend constexpr bool operator==(
      const AnalysisFact&,
      const AnalysisFact&) = default;

private:
  constexpr explicit AnalysisFact(
      std::optional<T> value)
      : value_(value) {}

  std::optional<T> value_;
};

enum class AnalysisCollectionKnowledge : std::uint8_t {
  Unknown,
  Known,
};

// For set-like body facts, "unknown" and "known empty" are intentionally
// distinct:
//
//   unknown     -> the analysis has not proved the set,
//   known empty -> the analysis proved there are no such body facts.
template <typename T>
class AnalysisSetView {
public:
  [[nodiscard]] static constexpr
  AnalysisSetView unknown() {
    return AnalysisSetView{
        AnalysisCollectionKnowledge::Unknown,
        {}};
  }

  [[nodiscard]] static constexpr
  AnalysisSetView known(
      std::span<const T> values) {
    return AnalysisSetView{
        AnalysisCollectionKnowledge::Known,
        values};
  }

  [[nodiscard]] constexpr bool
  isKnown() const {
    return knowledge_ ==
        AnalysisCollectionKnowledge::Known;
  }

  [[nodiscard]] constexpr
  AnalysisCollectionKnowledge knowledge() const {
    return knowledge_;
  }

  [[nodiscard]] constexpr
  std::span<const T> values() const {
    return values_;
  }

private:
  constexpr AnalysisSetView(
      AnalysisCollectionKnowledge knowledge,
      std::span<const T> values)
      : knowledge_(knowledge),
        values_(values) {}

  AnalysisCollectionKnowledge knowledge_;
  std::span<const T> values_;
};

// This is a precise BODY-analysis summary.
//
// BoundaryOwnership is intentionally absent. Ordinary borrow versus Consume
// is a function-boundary/signature semantic fact and must never be inferred
// from assignmentModeForType().
struct ParameterBodySummary {
  ContractParameterIndex parameter;

  AnalysisFact<AccessPermission> access;
  AnalysisFact<ShapePermission> shape;
  AnalysisFact<StoragePermission> storage;
};

struct ResultBodySummary {
  AnalysisFact<ResultOwnership> ownership;
  AnalysisFact<ResultRelation> relation;
};

struct ObservableBodySummary {
  AnalysisFact<IoPermission> io;
  AnalysisFact<PanicPermission> panic;
  AnalysisFact<NumericContract> numerics;
};

struct FunctionBodySummaryView {
  std::span<const ParameterBodySummary> parameters;

  ResultBodySummary result;

  AnalysisSetView<LifetimeDependency>
      lifetimeDependencies;

  AnalysisSetView<CapabilityRetention>
      capabilityRetentions;

  AnalysisSetView<CallableUseContract>
      callableUses;

  ObservableBodySummary observable;
};

[[nodiscard]] constexpr bool
isPreciseBodyResultRelation(
    const ResultRelation& relation,
    std::size_t parameterCount) {
  switch (relation.kind()) {
  case ResultRelation::Kind::SemanticallyIndependent:
    return !relation.parameterIndex().has_value();

  case ResultRelation::Kind::SameValueInstanceAsParameter:
  case ResultRelation::Kind::ViewOfParameter: {
    const auto parameter =
        relation.parameterIndex();

    return parameter.has_value() &&
           parameter->value() <
               parameterCount;
  }

  case ResultRelation::Kind::Unspecified:
    // Public Unspecified is not an analysis fact.
    return false;
  }

  return false;
}

namespace function_body_summary_validation_detail {

// These helpers validate individual body-analysis facts only.
//
// They deliberately do not validate relations between independent facts.
// Cross-fact constraints remain the responsibility of final CCIR
// well-formedness so that:
//   malformed fact              -> InvalidInput
//   complete but contradictory  -> ProjectedContractInvalid
[[nodiscard]] constexpr bool
isKnownValue(AccessPermission value) {
  switch (value) {
  case AccessPermission::Read:
  case AccessPermission::Mutate:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnownValue(ShapePermission value) {
  switch (value) {
  case ShapePermission::ShapeStable:
  case ShapePermission::MayChangeShape:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnownValue(StoragePermission value) {
  switch (value) {
  case StoragePermission::StorageStable:
  case StoragePermission::MayReplaceStorage:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnownValue(ResultOwnership value) {
  switch (value) {
  case ResultOwnership::Owned:
  case ResultOwnership::Borrowed:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnownValue(IoPermission value) {
  switch (value) {
  case IoPermission::NoIO:
  case IoPermission::MayIO:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnownValue(PanicPermission value) {
  switch (value) {
  case PanicPermission::NoPanic:
  case PanicPermission::MayPanic:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnownValue(NumericContract value) {
  switch (value) {
  case NumericContract::Strict:
    return true;
  }

  return false;
}

template <typename T>
[[nodiscard]] constexpr bool
isKnownAnalysisFactValueWellFormed(
    const AnalysisFact<T>& fact) {
  if (!fact.isKnown())
    return true;

  if (!fact.value().has_value())
    return false;

  return isKnownValue(*fact.value());
}

// CapabilityRetention has both:
//
//   1. intrinsic structural validity,
//   2. cross-fact validity against ParameterContract.
//
// FunctionBodySummary can validate only (1), because BoundaryOwnership and
// the caller-visible retained access ceiling are deliberately not body facts.
[[nodiscard]] constexpr bool
isCapabilityRetentionStructurallyWellFormed(
    const CapabilityRetention& retention,
    std::size_t parameterCount) {
  if (!isKnownValue(retention.access))
    return false;

  if (!isContractEntityRefWithinFunction(
          retention.source,
          parameterCount))
    return false;

  if (retention.source.kind() !=
      ContractEntityKind::Parameter)
    return false;

  if (!isRetirementAnchorWellFormed(
          retention.retirement,
          parameterCount))
    return false;

  // CapabilityRetention represents capability surviving the call boundary.
  // CallBoundary would duplicate ordinary in-call parameter access rather
  // than describe a retained capability.
  if (retention.retirement.kind() ==
      RetirementAnchorKind::CallBoundary)
    return false;

  return true;
}

} // namespace function_body_summary_validation_detail

[[nodiscard]] constexpr bool
isFunctionBodySummaryWellFormed(
    const FunctionBodySummaryView& summary) {
  const std::size_t parameterCount =
      summary.parameters.size();

  for (std::size_t i = 0;
       i < parameterCount;
       ++i) {
    const auto& parameter =
        summary.parameters[i];

    if (parameter.parameter.value() != i)
      return false;

    if (!function_body_summary_validation_detail::
            isKnownAnalysisFactValueWellFormed(
                parameter.access) ||
        !function_body_summary_validation_detail::
            isKnownAnalysisFactValueWellFormed(
                parameter.shape) ||
        !function_body_summary_validation_detail::
            isKnownAnalysisFactValueWellFormed(
                parameter.storage))
      return false;
  }

  if (!function_body_summary_validation_detail::
          isKnownAnalysisFactValueWellFormed(
              summary.result.ownership))
    return false;

  if (summary.result.relation.isKnown()) {
    if (!summary.result.relation.value().has_value())
      return false;

    if (!isPreciseBodyResultRelation(
            *summary.result.relation.value(),
            parameterCount))
      return false;
  }

  if (summary.lifetimeDependencies.isKnown()) {
    for (const auto& dependency :
         summary.lifetimeDependencies.values()) {
      if (!isLifetimeDependencyWithinFunction(
              dependency,
              parameterCount))
        return false;
    }
  }

  if (summary.capabilityRetentions.isKnown()) {
    for (const auto& retention :
         summary.capabilityRetentions.values()) {
      if (!function_body_summary_validation_detail::
              isCapabilityRetentionStructurallyWellFormed(
                  retention,
                  parameterCount))
        return false;
    }
  }

  if (summary.callableUses.isKnown()) {
    for (const auto& callable :
         summary.callableUses.values()) {
      if (!isCallableUseContractWellFormed(
              callable,
              parameterCount))
        return false;
    }
  }

  if (!function_body_summary_validation_detail::
          isKnownAnalysisFactValueWellFormed(
              summary.observable.io) ||
      !function_body_summary_validation_detail::
          isKnownAnalysisFactValueWellFormed(
              summary.observable.panic) ||
      !function_body_summary_validation_detail::
          isKnownAnalysisFactValueWellFormed(
              summary.observable.numerics))
    return false;

  return true;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_FUNCTIONBODYSUMMARY_H
