#ifndef DUALJ_SEMANTICS_PUBLICCONTRACT_H
#define DUALJ_SEMANTICS_PUBLICCONTRACT_H

#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace dualj::semantics {

// Compatibility is directional:
//
//   old public contract -> new public contract
//
// Compatible means that callers which were legal under the old contract
// remain legal, while the new implementation/public contract does not
// introduce caller-observable behavior outside the old envelope.
//
// Unknown is reserved for dimensions whose refinement cannot be decided
// mechanically by the current checker. It must never be treated as
// Compatible by default.
enum class CompatibilityDecision : std::uint8_t {
  Compatible,
  Breaking,
  Unknown,
};

// Boundary ownership is not an access-permission lattice.
//
// CallerRetains corresponds to an ordinary borrowed call boundary.
// OwnershipTransferred corresponds to Consume-like ownership transfer.
//
// Changing between these two states changes caller-visible ownership
// semantics in either direction and is therefore breaking by default.
enum class BoundaryOwnership : std::uint8_t {
  CallerRetains,
  OwnershipTransferred,
};

// Maximum access permission while caller ownership is retained.
//
// Mutation does not imply exclusivity or no-alias.
enum class AccessPermission : std::uint8_t {
  Read,
  Mutate,
};

// Logical shape and backing-storage disruption are intentionally separate.
// A shape change does not necessarily replace storage, and storage may be
// replaced while logical shape remains unchanged.
enum class ShapePermission : std::uint8_t {
  ShapeStable,
  MayChangeShape,
};

enum class StoragePermission : std::uint8_t {
  StorageStable,
  MayReplaceStorage,
};

enum class IoPermission : std::uint8_t {
  NoIO,
  MayIO,
};

enum class PanicPermission : std::uint8_t {
  NoPanic,
  MayPanic,
};

// Canonical call completion keeps normal reachability and divergence in one
// finite public envelope without collapsing mixed completion.  This is a
// callable-boundary fact; callee return/break/continue edges never cross into
// the caller.
enum class CallableCompletion : std::uint8_t {
  NormalOnly,
  MayDiverge,
  AlwaysDiverges,
};

// Contract Core v0 intentionally supports only strict numerics.
// Future numeric contracts must receive an explicit compatibility audit
// rather than being assigned an accidental ordinal ordering.
enum class NumericContract : std::uint8_t {
  Strict,
};

enum class InvocationPhase : std::uint8_t {
  DuringCall,
  MayAfterReturn,
};

enum class InvocationConcurrency : std::uint8_t {
  Serial,
  MayOverlap,
};

enum class InvocationCardinality : std::uint8_t {
  ZeroOrOne,
  ExactlyOne,
  ZeroOrMore,
  OneOrMore,
};

[[nodiscard]] constexpr CompatibilityDecision
classifyBoundaryOwnershipCompatibility(
    BoundaryOwnership oldOwnership,
    BoundaryOwnership newOwnership) {
  return oldOwnership == newOwnership
             ? CompatibilityDecision::Compatible
             : CompatibilityDecision::Breaking;
}

[[nodiscard]] constexpr CompatibilityDecision
classifyAccessCompatibility(
    AccessPermission oldPermission,
    AccessPermission newPermission) {
  if (oldPermission == newPermission)
    return CompatibilityDecision::Compatible;

  if (oldPermission == AccessPermission::Mutate &&
      newPermission == AccessPermission::Read)
    return CompatibilityDecision::Compatible;

  return CompatibilityDecision::Breaking;
}

[[nodiscard]] constexpr CompatibilityDecision
classifyShapeCompatibility(
    ShapePermission oldPermission,
    ShapePermission newPermission) {
  if (oldPermission == newPermission)
    return CompatibilityDecision::Compatible;

  if (oldPermission == ShapePermission::MayChangeShape &&
      newPermission == ShapePermission::ShapeStable)
    return CompatibilityDecision::Compatible;

  return CompatibilityDecision::Breaking;
}

[[nodiscard]] constexpr CompatibilityDecision
classifyStorageCompatibility(
    StoragePermission oldPermission,
    StoragePermission newPermission) {
  if (oldPermission == newPermission)
    return CompatibilityDecision::Compatible;

  if (oldPermission == StoragePermission::MayReplaceStorage &&
      newPermission == StoragePermission::StorageStable)
    return CompatibilityDecision::Compatible;

  return CompatibilityDecision::Breaking;
}

[[nodiscard]] constexpr CompatibilityDecision
classifyIoCompatibility(
    IoPermission oldPermission,
    IoPermission newPermission) {
  if (oldPermission == newPermission)
    return CompatibilityDecision::Compatible;

  if (oldPermission == IoPermission::MayIO &&
      newPermission == IoPermission::NoIO)
    return CompatibilityDecision::Compatible;

  return CompatibilityDecision::Breaking;
}

[[nodiscard]] constexpr CompatibilityDecision
classifyPanicCompatibility(
    PanicPermission oldPermission,
    PanicPermission newPermission) {
  if (oldPermission == newPermission)
    return CompatibilityDecision::Compatible;

  if (oldPermission == PanicPermission::MayPanic &&
      newPermission == PanicPermission::NoPanic)
    return CompatibilityDecision::Compatible;

  return CompatibilityDecision::Breaking;
}

[[nodiscard]] constexpr bool
callableCompletionAllowsNormal(CallableCompletion completion) {
  return completion != CallableCompletion::AlwaysDiverges;
}

[[nodiscard]] constexpr bool
callableCompletionAllowsDivergence(CallableCompletion completion) {
  return completion != CallableCompletion::NormalOnly;
}

[[nodiscard]] constexpr CompatibilityDecision
classifyCallableCompletionCompatibility(
    CallableCompletion oldCompletion,
    CallableCompletion newCompletion) {
  const bool normalSubset =
      !callableCompletionAllowsNormal(newCompletion) ||
      callableCompletionAllowsNormal(oldCompletion);
  const bool divergenceSubset =
      !callableCompletionAllowsDivergence(newCompletion) ||
      callableCompletionAllowsDivergence(oldCompletion);
  return normalSubset && divergenceSubset
             ? CompatibilityDecision::Compatible
             : CompatibilityDecision::Breaking;
}

[[nodiscard]] constexpr CompatibilityDecision
classifyNumericCompatibility(
    NumericContract oldContract,
    NumericContract newContract) {
  if (oldContract == newContract)
    return CompatibilityDecision::Compatible;

  return CompatibilityDecision::Unknown;
}

[[nodiscard]] constexpr CompatibilityDecision
classifyInvocationPhaseCompatibility(
    InvocationPhase oldPhase,
    InvocationPhase newPhase) {
  if (oldPhase == newPhase)
    return CompatibilityDecision::Compatible;

  if (oldPhase == InvocationPhase::MayAfterReturn &&
      newPhase == InvocationPhase::DuringCall)
    return CompatibilityDecision::Compatible;

  return CompatibilityDecision::Breaking;
}

[[nodiscard]] constexpr CompatibilityDecision
classifyInvocationConcurrencyCompatibility(
    InvocationConcurrency oldConcurrency,
    InvocationConcurrency newConcurrency) {
  if (oldConcurrency == newConcurrency)
    return CompatibilityDecision::Compatible;

  if (oldConcurrency == InvocationConcurrency::MayOverlap &&
      newConcurrency == InvocationConcurrency::Serial)
    return CompatibilityDecision::Compatible;

  return CompatibilityDecision::Breaking;
}

[[nodiscard]] constexpr unsigned
minimumInvocationCount(InvocationCardinality cardinality) {
  switch (cardinality) {
  case InvocationCardinality::ZeroOrOne:
  case InvocationCardinality::ZeroOrMore:
    return 0;

  case InvocationCardinality::ExactlyOne:
  case InvocationCardinality::OneOrMore:
    return 1;
  }

  return 0;
}

[[nodiscard]] constexpr bool
allowsRepeatedInvocation(InvocationCardinality cardinality) {
  switch (cardinality) {
  case InvocationCardinality::ZeroOrOne:
  case InvocationCardinality::ExactlyOne:
    return false;

  case InvocationCardinality::ZeroOrMore:
  case InvocationCardinality::OneOrMore:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
invocationCardinalityIsSubsetOf(
    InvocationCardinality candidate,
    InvocationCardinality envelope) {
  if (minimumInvocationCount(candidate) <
      minimumInvocationCount(envelope))
    return false;

  if (allowsRepeatedInvocation(candidate) &&
      !allowsRepeatedInvocation(envelope))
    return false;

  return true;
}

[[nodiscard]] constexpr CompatibilityDecision
classifyInvocationCardinalityCompatibility(
    InvocationCardinality oldCardinality,
    InvocationCardinality newCardinality) {
  return invocationCardinalityIsSubsetOf(
             newCardinality,
             oldCardinality)
             ? CompatibilityDecision::Compatible
             : CompatibilityDecision::Breaking;
}


// Public-contract references deliberately use stable parameter position,
// never BindingId, ValueInstanceId, StorageObjectId, SSA identity, or
// physical address.
class ContractParameterIndex {
public:
  constexpr explicit ContractParameterIndex(std::uint32_t value)
      : value_(value) {}

  [[nodiscard]] constexpr std::uint32_t value() const {
    return value_;
  }

  friend constexpr bool operator==(
      ContractParameterIndex,
      ContractParameterIndex) = default;

  friend constexpr auto operator<=>(
      ContractParameterIndex,
      ContractParameterIndex) = default;

private:
  std::uint32_t value_;
};

enum class ContractEntityKind : std::uint8_t {
  Parameter,
  Result,
};

// A public contract refers to semantic boundary entities, not compiler-local
// bindings or storage objects.
//
// Contract Core v0 needs parameters and the function result. Additional
// boundary entities may be added later only when a real semantic use case
// requires them.
class ContractEntityRef {
public:
  [[nodiscard]] static constexpr ContractEntityRef
  parameter(ContractParameterIndex parameter) {
    return ContractEntityRef{
        ContractEntityKind::Parameter,
        parameter,
    };
  }

  [[nodiscard]] static constexpr ContractEntityRef result() {
    return ContractEntityRef{
        ContractEntityKind::Result,
        std::nullopt,
    };
  }

  [[nodiscard]] constexpr ContractEntityKind kind() const {
    return kind_;
  }

  [[nodiscard]] constexpr
  std::optional<ContractParameterIndex> parameterIndex() const {
    return parameter_;
  }

  friend constexpr bool operator==(
      const ContractEntityRef&,
      const ContractEntityRef&) = default;

private:
  constexpr ContractEntityRef(
      ContractEntityKind kind,
      std::optional<ContractParameterIndex> parameter)
      : kind_(kind),
        parameter_(parameter) {}

  ContractEntityKind kind_;
  std::optional<ContractParameterIndex> parameter_;
};

// A lifetime dependency says:
//
//   dependent capability is valid only while source remains valid.
//
// Example:
//
//   result depends_on parameter 0
//
// This is intentionally a capability-validity relation rather than a raw
// pointer lifetime relation.
struct LifetimeDependency {
  ContractEntityRef dependent;
  ContractEntityRef source;

  friend constexpr bool operator==(
      const LifetimeDependency&,
      const LifetimeDependency&) = default;
};

[[nodiscard]] constexpr bool
isLifetimeDependencyWellFormed(
    const LifetimeDependency& dependency) {
  return dependency.dependent != dependency.source;
}

enum class RetirementAnchorKind : std::uint8_t {
  CallBoundary,
  EntityLifetime,
};

// A retained capability needs a point at which the capability is known to
// retire. "EntityLifetime(result)" can model, for example, a registration
// handle whose lifetime controls how long access to an input remains active.
//
// Contract Core v0 intentionally does not add an unbounded/unknown anchor.
class RetirementAnchor {
public:
  [[nodiscard]] static constexpr RetirementAnchor callBoundary() {
    return RetirementAnchor{
        RetirementAnchorKind::CallBoundary,
        std::nullopt,
    };
  }

  [[nodiscard]] static constexpr RetirementAnchor entityLifetime(
      ContractEntityRef entity) {
    return RetirementAnchor{
        RetirementAnchorKind::EntityLifetime,
        entity,
    };
  }

  [[nodiscard]] constexpr RetirementAnchorKind kind() const {
    return kind_;
  }

  [[nodiscard]] constexpr
  std::optional<ContractEntityRef> entity() const {
    return entity_;
  }

  friend constexpr bool operator==(
      const RetirementAnchor&,
      const RetirementAnchor&) = default;

private:
  constexpr RetirementAnchor(
      RetirementAnchorKind kind,
      std::optional<ContractEntityRef> entity)
      : kind_(kind),
        entity_(entity) {}

  RetirementAnchorKind kind_;
  std::optional<ContractEntityRef> entity_;
};

// Capability retention is separate from the source entity's ownership.
//
// In particular, retaining Mutate does not imply NoAlias or exclusivity.
struct CapabilityRetention {
  ContractEntityRef source;
  AccessPermission access;
  RetirementAnchor retirement;

  friend constexpr bool operator==(
      const CapabilityRetention&,
      const CapabilityRetention&) = default;
};

enum class ResultOwnership : std::uint8_t {
  Owned,
  Borrowed,
};

// ResultRelation describes semantic relation only.
//
// It deliberately does not claim:
//   - distinct backing storage,
//   - physical address identity,
//   - noalias,
//   - allocation strategy.
//
// "Unspecified" is a semantic public-contract state. It is NOT the same
// thing as an analysis lattice being unable to prove a fact.
class ResultRelation {
public:
  enum class Kind : std::uint8_t {
    SemanticallyIndependent,
    SameValueInstanceAsParameter,
    ViewOfParameter,
    Unspecified,
  };

  [[nodiscard]] static constexpr ResultRelation
  semanticallyIndependent() {
    return ResultRelation{
        Kind::SemanticallyIndependent,
        std::nullopt,
    };
  }

  [[nodiscard]] static constexpr ResultRelation
  sameValueInstanceAs(ContractParameterIndex parameter) {
    return ResultRelation{
        Kind::SameValueInstanceAsParameter,
        parameter,
    };
  }

  [[nodiscard]] static constexpr ResultRelation
  viewOf(ContractParameterIndex parameter) {
    return ResultRelation{
        Kind::ViewOfParameter,
        parameter,
    };
  }

  [[nodiscard]] static constexpr ResultRelation unspecified() {
    return ResultRelation{
        Kind::Unspecified,
        std::nullopt,
    };
  }

  [[nodiscard]] constexpr Kind kind() const {
    return kind_;
  }

  [[nodiscard]] constexpr
  std::optional<ContractParameterIndex> parameterIndex() const {
    return parameter_;
  }

  friend constexpr bool operator==(
      const ResultRelation&,
      const ResultRelation&) = default;

private:
  constexpr ResultRelation(
      Kind kind,
      std::optional<ContractParameterIndex> parameter)
      : kind_(kind),
        parameter_(parameter) {}

  Kind kind_;
  std::optional<ContractParameterIndex> parameter_;
};

// Contract Core v0 is deliberately conservative about result ownership.
// Ownership changes can affect caller cleanup/resource semantics, so no
// automatic Owned > Borrowed or Borrowed > Owned ordering is invented here.
[[nodiscard]] constexpr CompatibilityDecision
classifyResultOwnershipCompatibility(
    ResultOwnership oldOwnership,
    ResultOwnership newOwnership) {
  return oldOwnership == newOwnership
             ? CompatibilityDecision::Compatible
             : CompatibilityDecision::Breaking;
}

// Result relations are exact caller-visible semantic guarantees.
//
// A previously Unspecified relation may become more precise without
// invalidating an old caller. Losing a precise relation is breaking.
// Switching between two different precise relations is also conservatively
// breaking in Contract Core v0.
[[nodiscard]] constexpr CompatibilityDecision
classifyResultRelationCompatibility(
    const ResultRelation& oldRelation,
    const ResultRelation& newRelation) {
  if (oldRelation == newRelation)
    return CompatibilityDecision::Compatible;

  if (oldRelation.kind() == ResultRelation::Kind::Unspecified)
    return CompatibilityDecision::Compatible;

  return CompatibilityDecision::Breaking;
}



namespace contract_validation_detail {

[[nodiscard]] constexpr bool
isKnown(BoundaryOwnership value) {
  switch (value) {
  case BoundaryOwnership::CallerRetains:
  case BoundaryOwnership::OwnershipTransferred:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(AccessPermission value) {
  switch (value) {
  case AccessPermission::Read:
  case AccessPermission::Mutate:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(ShapePermission value) {
  switch (value) {
  case ShapePermission::ShapeStable:
  case ShapePermission::MayChangeShape:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(StoragePermission value) {
  switch (value) {
  case StoragePermission::StorageStable:
  case StoragePermission::MayReplaceStorage:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(ResultOwnership value) {
  switch (value) {
  case ResultOwnership::Owned:
  case ResultOwnership::Borrowed:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(IoPermission value) {
  switch (value) {
  case IoPermission::NoIO:
  case IoPermission::MayIO:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(PanicPermission value) {
  switch (value) {
  case PanicPermission::NoPanic:
  case PanicPermission::MayPanic:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(CallableCompletion value) {
  switch (value) {
  case CallableCompletion::NormalOnly:
  case CallableCompletion::MayDiverge:
  case CallableCompletion::AlwaysDiverges:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(NumericContract value) {
  switch (value) {
  case NumericContract::Strict:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(InvocationPhase value) {
  switch (value) {
  case InvocationPhase::DuringCall:
  case InvocationPhase::MayAfterReturn:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(InvocationConcurrency value) {
  switch (value) {
  case InvocationConcurrency::Serial:
  case InvocationConcurrency::MayOverlap:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnown(InvocationCardinality value) {
  switch (value) {
  case InvocationCardinality::ZeroOrOne:
  case InvocationCardinality::ExactlyOne:
  case InvocationCardinality::ZeroOrMore:
  case InvocationCardinality::OneOrMore:
    return true;
  }

  return false;
}

} // namespace contract_validation_detail

inline constexpr std::uint32_t
    CanonicalPublicContractSchemaV0 = 0;

// ParameterContract models the public boundary, not the current body summary.
//
// AccessPermission is present only while caller ownership is retained.
// A Consume-like ownership transfer deliberately has no fake Read/Mutate
// ordinal attached to it.
struct ParameterContract {
  ContractParameterIndex parameter;
  BoundaryOwnership boundaryOwnership;
  std::optional<AccessPermission> retainedAccess;
  ShapePermission shapePermission;
  StoragePermission storagePermission;

  friend constexpr bool operator==(
      const ParameterContract&,
      const ParameterContract&) = default;
};

struct ResultContract {
  ResultOwnership ownership;
  ResultRelation relation;

  friend constexpr bool operator==(
      const ResultContract&,
      const ResultContract&) = default;
};

struct ObservableSemantics {
  IoPermission io;
  PanicPermission panic;
  NumericContract numerics;

  friend constexpr bool operator==(
      const ObservableSemantics&,
      const ObservableSemantics&) = default;
};

// Callable-use semantics are internal CCIR capability even though the complete
// source spelling is intentionally deferred.
//
// The retirement anchor describes how long the callable capability may need
// to remain valid. InvocationPhase independently states whether invocation
// itself may happen after the function returns.
struct CallableUseContract {
  ContractParameterIndex parameter;
  RetirementAnchor retirement;
  InvocationPhase phase;
  InvocationConcurrency concurrency;
  InvocationCardinality cardinality;

  friend constexpr bool operator==(
      const CallableUseContract&,
      const CallableUseContract&) = default;
};

// Contract Core v0 deliberately keeps canonical semantic payload separate
// from source spelling, compiler-local identities, and serialized ownership.
//
// Signature/type canonicalization, requires/ensures predicate IR, generic
// symbolic contracts, and serialization are separate later slices.
struct CanonicalFunctionContractView {
  std::uint32_t schemaVersion;
  std::span<const ParameterContract> parameters;
  ResultContract result;
  std::span<const LifetimeDependency> lifetimeDependencies;
  std::span<const CapabilityRetention> capabilityRetentions;
  std::span<const CallableUseContract> callableUses;
  ObservableSemantics observable;
  // CallableCompletion is a real semantic promise: NormalOnly states that
  // normal completion is reachable and divergence is excluded.  It must
  // always be supplied from complete, proven completion evidence; there is
  // deliberately no default, because "unknown" is not a permission.
  CallableCompletion completion;
};

[[nodiscard]] constexpr bool
isContractEntityRefWithinFunction(
    ContractEntityRef entity,
    std::size_t parameterCount) {
  switch (entity.kind()) {
  case ContractEntityKind::Result:
    return !entity.parameterIndex().has_value();

  case ContractEntityKind::Parameter: {
    const auto parameter = entity.parameterIndex();
    return parameter.has_value() &&
           parameter->value() < parameterCount;
  }
  }

  return false;
}

[[nodiscard]] constexpr bool
isRetirementAnchorWellFormed(
    const RetirementAnchor& anchor,
    std::size_t parameterCount) {
  switch (anchor.kind()) {
  case RetirementAnchorKind::CallBoundary:
    return !anchor.entity().has_value();

  case RetirementAnchorKind::EntityLifetime:
    return anchor.entity().has_value() &&
           isContractEntityRefWithinFunction(
               *anchor.entity(),
               parameterCount);
  }

  return false;
}

[[nodiscard]] constexpr bool
isResultRelationWellFormed(
    const ResultRelation& relation,
    std::size_t parameterCount) {
  switch (relation.kind()) {
  case ResultRelation::Kind::SemanticallyIndependent:
  case ResultRelation::Kind::Unspecified:
    return !relation.parameterIndex().has_value();

  case ResultRelation::Kind::SameValueInstanceAsParameter:
  case ResultRelation::Kind::ViewOfParameter:
    return relation.parameterIndex().has_value() &&
           relation.parameterIndex()->value() < parameterCount;
  }

  return false;
}

[[nodiscard]] constexpr bool
isParameterContractWellFormed(
    const ParameterContract& parameter,
    std::size_t expectedIndex,
    std::size_t parameterCount) {
  if (!contract_validation_detail::isKnown(
          parameter.boundaryOwnership) ||
      !contract_validation_detail::isKnown(
          parameter.shapePermission) ||
      !contract_validation_detail::isKnown(
          parameter.storagePermission))
    return false;

  if (parameter.retainedAccess.has_value() &&
      !contract_validation_detail::isKnown(
          *parameter.retainedAccess))
    return false;

  if (expectedIndex >= parameterCount)
    return false;

  if (parameter.parameter.value() != expectedIndex)
    return false;

  switch (parameter.boundaryOwnership) {
  case BoundaryOwnership::CallerRetains:
    if (!parameter.retainedAccess.has_value())
      return false;
    break;

  case BoundaryOwnership::OwnershipTransferred:
    if (parameter.retainedAccess.has_value())
      return false;
    break;
  }

  // Logical shape mutation requires mutation authority.
  //
  // Storage replacement is intentionally NOT rejected under Read:
  // logical access and backing-storage stability are separate axes.
  if (parameter.retainedAccess ==
          std::optional<AccessPermission>{
              AccessPermission::Read} &&
      parameter.shapePermission ==
          ShapePermission::MayChangeShape)
    return false;

  return true;
}

[[nodiscard]] constexpr bool
isLifetimeDependencyWithinFunction(
    const LifetimeDependency& dependency,
    std::size_t parameterCount) {
  if (!isLifetimeDependencyWellFormed(dependency) ||
      !isContractEntityRefWithinFunction(
          dependency.dependent,
          parameterCount) ||
      !isContractEntityRefWithinFunction(
          dependency.source,
          parameterCount))
    return false;

  // Contract Core v0 models boundary lifetime dependency only as:
  //
  //   result capability depends_on caller parameter
  //
  // Delayed access retained by the callee is represented separately by
  // CapabilityRetention + RetirementAnchor. Keeping these relations
  // separate prevents a generic "escape" graph from acquiring ambiguous
  // ownership meaning.
  return dependency.dependent.kind() ==
             ContractEntityKind::Result &&
         dependency.source.kind() ==
             ContractEntityKind::Parameter;
}

[[nodiscard]] constexpr bool
isCapabilityRetentionWellFormed(
    const CapabilityRetention& retention,
    std::span<const ParameterContract> parameters) {
  const std::size_t parameterCount = parameters.size();

  if (!contract_validation_detail::isKnown(
          retention.access))
    return false;

  if (!isContractEntityRefWithinFunction(
          retention.source,
          parameterCount))
    return false;

  // Contract Core v0 models retained capabilities sourced from parameters.
  // More general retained-state entities can be added when a concrete
  // semantic use case requires them.
  if (retention.source.kind() !=
      ContractEntityKind::Parameter)
    return false;

  if (!isRetirementAnchorWellFormed(
          retention.retirement,
          parameterCount))
    return false;

  // ParameterContract.retainedAccess already describes access available
  // during the call. CapabilityRetention exists only for capability that
  // survives the call boundary. Allowing CallBoundary here would create
  // two canonical encodings of the same semantics and destabilize
  // serialization/fingerprinting.
  if (retention.retirement.kind() ==
      RetirementAnchorKind::CallBoundary)
    return false;

  const auto sourceIndex =
      retention.source.parameterIndex();

  if (!sourceIndex.has_value())
    return false;

  const auto index =
      static_cast<std::size_t>(sourceIndex->value());

  if (index >= parameterCount)
    return false;

  const auto& sourceParameter = parameters[index];

  // A retained borrow-like capability only makes sense when caller
  // ownership is retained at the call boundary.
  if (sourceParameter.boundaryOwnership !=
      BoundaryOwnership::CallerRetains)
    return false;

  if (!sourceParameter.retainedAccess.has_value())
    return false;

  // The retained capability may be narrower than the public parameter
  // access ceiling, but never wider.
  return classifyAccessCompatibility(
             *sourceParameter.retainedAccess,
             retention.access) ==
         CompatibilityDecision::Compatible;
}

[[nodiscard]] constexpr bool
isCallableUseContractWellFormed(
    const CallableUseContract& callable,
    std::size_t parameterCount) {
  if (!contract_validation_detail::isKnown(
          callable.phase) ||
      !contract_validation_detail::isKnown(
          callable.concurrency) ||
      !contract_validation_detail::isKnown(
          callable.cardinality))
    return false;

  if (callable.parameter.value() >= parameterCount)
    return false;

  if (!isRetirementAnchorWellFormed(
          callable.retirement,
          parameterCount))
    return false;

  // Invoking after return requires a capability that survives the call
  // boundary. A call-bound retirement anchor cannot support that.
  if (callable.phase ==
          InvocationPhase::MayAfterReturn &&
      callable.retirement.kind() ==
          RetirementAnchorKind::CallBoundary)
    return false;

  return true;
}

[[nodiscard]] constexpr bool
containsLifetimeDependency(
    std::span<const LifetimeDependency> dependencies,
    ContractEntityRef dependent,
    ContractEntityRef source) {
  for (const auto& dependency : dependencies) {
    if (dependency.dependent == dependent &&
        dependency.source == source)
      return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isRetirementAnchorSupportedBySourceLifetime(
    ContractEntityRef source,
    const RetirementAnchor& anchor,
    const CanonicalFunctionContractView& contract) {
  const std::size_t parameterCount =
      contract.parameters.size();

  if (!isContractEntityRefWithinFunction(
          source,
          parameterCount))
    return false;

  if (source.kind() !=
      ContractEntityKind::Parameter)
    return false;

  switch (anchor.kind()) {
  case RetirementAnchorKind::CallBoundary:
    return true;

  case RetirementAnchorKind::EntityLifetime: {
    const auto entity = anchor.entity();

    if (!entity.has_value() ||
        !isContractEntityRefWithinFunction(
            *entity,
            parameterCount))
      return false;

    // A capability may trivially be bounded by the source entity's
    // own lifetime.
    if (*entity == source)
      return true;

    // Contract Core v0 can express exactly one nontrivial cross-boundary
    // lifetime support relation:
    //
    //   result depends_on source-parameter
    //
    // Therefore a result-lifetime retirement anchor is valid only when
    // that dependency is explicitly present.
    if (entity->kind() ==
        ContractEntityKind::Result) {
      return containsLifetimeDependency(
          contract.lifetimeDependencies,
          *entity,
          source);
    }

    // Bounding a source capability by some other parameter would require
    // a parameter-to-parameter lifetime relation, which Contract Core v0
    // deliberately does not model.
    return false;
  }
  }

  return false;
}

[[nodiscard]] constexpr bool
isCanonicalFunctionContractWellFormed(
    const CanonicalFunctionContractView& contract) {
  if (contract.schemaVersion !=
      CanonicalPublicContractSchemaV0)
    return false;

  if (!contract_validation_detail::isKnown(
          contract.result.ownership) ||
      !contract_validation_detail::isKnown(
          contract.observable.io) ||
      !contract_validation_detail::isKnown(
          contract.observable.panic) ||
      !contract_validation_detail::isKnown(
          contract.completion) ||
      !contract_validation_detail::isKnown(
          contract.observable.numerics))
    return false;

  const std::size_t parameterCount =
      contract.parameters.size();

  for (std::size_t i = 0;
       i < parameterCount;
       ++i) {
    if (!isParameterContractWellFormed(
            contract.parameters[i],
            i,
            parameterCount))
      return false;
  }

  if (!isResultRelationWellFormed(
          contract.result.relation,
          parameterCount))
    return false;

  for (std::size_t i = 0;
       i < contract.lifetimeDependencies.size();
       ++i) {
    const auto& dependency =
        contract.lifetimeDependencies[i];

    if (!isLifetimeDependencyWithinFunction(
            dependency,
            parameterCount))
      return false;

    const auto sourceParameter =
        dependency.source.parameterIndex();

    if (!sourceParameter.has_value())
      return false;

    const auto sourceIndex =
        static_cast<std::size_t>(
            sourceParameter->value());

    if (sourceIndex >= parameterCount)
      return false;

    // A caller-visible lifetime dependency can only be maintained by a
    // source whose ownership remains with the caller.
    if (contract.parameters[sourceIndex].boundaryOwnership !=
        BoundaryOwnership::CallerRetains)
      return false;

    // Canonical CCIR contains each dependency once.
    for (std::size_t j = i + 1;
         j < contract.lifetimeDependencies.size();
         ++j) {
      if (contract.lifetimeDependencies[j] ==
          dependency)
        return false;
    }
  }

  for (std::size_t i = 0;
       i < contract.capabilityRetentions.size();
       ++i) {
    const auto& retention =
        contract.capabilityRetentions[i];

    if (!isCapabilityRetentionWellFormed(
            retention,
            contract.parameters))
      return false;

    if (!isRetirementAnchorSupportedBySourceLifetime(
            retention.source,
            retention.retirement,
            contract))
      return false;

    // Contract Core v0 has one maximum retained-capability envelope per
    // source parameter.
    for (std::size_t j = i + 1;
         j < contract.capabilityRetentions.size();
         ++j) {
      if (contract.capabilityRetentions[j].source ==
          retention.source)
        return false;
    }
  }

  for (std::size_t i = 0;
       i < contract.callableUses.size();
       ++i) {
    const auto& callable =
        contract.callableUses[i];

    if (!isCallableUseContractWellFormed(
            callable,
            parameterCount))
      return false;

    const auto callableIndex =
        static_cast<std::size_t>(
            callable.parameter.value());

    if (callableIndex >= parameterCount)
      return false;

    // Caller-retained callbacks need a lifetime proof whenever their
    // callable capability survives the call boundary. Ownership-transferred
    // callbacks are carried by callee ownership and therefore do not need
    // a caller lifetime dependency.
    if (contract.parameters[callableIndex].boundaryOwnership ==
            BoundaryOwnership::CallerRetains &&
        !isRetirementAnchorSupportedBySourceLifetime(
            ContractEntityRef::parameter(
                callable.parameter),
            callable.retirement,
            contract))
      return false;

    // One maximum invocation envelope per callback parameter keeps the
    // canonical representation unique.
    for (std::size_t j = i + 1;
         j < contract.callableUses.size();
         ++j) {
      if (contract.callableUses[j].parameter ==
          callable.parameter)
        return false;
    }
  }

  // A Borrowed result needs an explicit caller-maintained lifetime source
  // in Contract Core v0. External/static lifetime authorities are intentionally
  // not invented here; they require a future explicit contract entity.
  if (contract.result.ownership ==
          ResultOwnership::Borrowed &&
      contract.lifetimeDependencies.empty())
    return false;

  if (contract.result.ownership ==
          ResultOwnership::Borrowed &&
      contract.result.relation.kind() ==
          ResultRelation::Kind::SemanticallyIndependent)
    return false;

  // Result semantic relation and result ownership must agree with the
  // source parameter's boundary ownership.
  //
  // This prevents contracts such as:
  //
  //   CallerRetains(x) + Owned SameValueInstanceAs(x)
  //
  // which would imply two owning carriers for the same semantic value, and:
  //
  //   Consume(x) + Borrowed ViewOf(x)
  //
  // where Contract Core v0 has no surviving owner that could support the
  // returned borrowed capability.
  switch (contract.result.relation.kind()) {
  case ResultRelation::Kind::SemanticallyIndependent:
  case ResultRelation::Kind::Unspecified:
    break;

  case ResultRelation::Kind::ViewOfParameter: {
    const auto parameter =
        contract.result.relation.parameterIndex();

    if (!parameter.has_value())
      return false;

    const auto index =
        static_cast<std::size_t>(parameter->value());

    if (index >= parameterCount)
      return false;

    if (contract.result.ownership !=
        ResultOwnership::Borrowed)
      return false;

    if (contract.parameters[index].boundaryOwnership !=
        BoundaryOwnership::CallerRetains)
      return false;

    if (!containsLifetimeDependency(
            contract.lifetimeDependencies,
            ContractEntityRef::result(),
            ContractEntityRef::parameter(*parameter)))
      return false;

    break;
  }

  case ResultRelation::Kind::SameValueInstanceAsParameter: {
    const auto parameter =
        contract.result.relation.parameterIndex();

    if (!parameter.has_value())
      return false;

    const auto index =
        static_cast<std::size_t>(parameter->value());

    if (index >= parameterCount)
      return false;

    const auto sourceOwnership =
        contract.parameters[index].boundaryOwnership;

    switch (contract.result.ownership) {
    case ResultOwnership::Owned:
      // Ownership can cross into the callee and then be returned while
      // preserving the same ValueInstance.
      if (sourceOwnership !=
          BoundaryOwnership::OwnershipTransferred)
        return false;
      break;

    case ResultOwnership::Borrowed:
      // A borrowed whole-value result is supported only while the caller
      // retains the source owner, and therefore needs an explicit lifetime
      // dependency.
      if (sourceOwnership !=
          BoundaryOwnership::CallerRetains)
        return false;

      if (!containsLifetimeDependency(
              contract.lifetimeDependencies,
              ContractEntityRef::result(),
              ContractEntityRef::parameter(*parameter)))
        return false;

      break;
    }

    break;
  }
  }

  return true;
}


// Compatibility aggregation is deliberately monotone:
//
//   Breaking > Unknown > Compatible
//
// A proven breaking dimension cannot be cancelled by compatible narrowing
// elsewhere. Unknown also cannot silently collapse to Compatible.
[[nodiscard]] constexpr CompatibilityDecision
combineCompatibilityDecisions(
    CompatibilityDecision lhs,
    CompatibilityDecision rhs) {
  if (lhs == CompatibilityDecision::Breaking ||
      rhs == CompatibilityDecision::Breaking)
    return CompatibilityDecision::Breaking;

  if (lhs == CompatibilityDecision::Unknown ||
      rhs == CompatibilityDecision::Unknown)
    return CompatibilityDecision::Unknown;

  return CompatibilityDecision::Compatible;
}

[[nodiscard]] constexpr CompatibilityDecision
classifyRetirementAnchorCompatibility(
    const RetirementAnchor& oldAnchor,
    const RetirementAnchor& newAnchor) {
  if (oldAnchor == newAnchor)
    return CompatibilityDecision::Compatible;

  // Retiring at the call boundary is strictly no longer than retaining
  // capability into a caller-visible entity lifetime.
  if (newAnchor.kind() ==
      RetirementAnchorKind::CallBoundary)
    return CompatibilityDecision::Compatible;

  if (oldAnchor.kind() ==
      RetirementAnchorKind::CallBoundary)
    return CompatibilityDecision::Breaking;

  // Different entity-lifetime anchors are not ordered by Contract Core v0.
  // For example, result lifetime and parameter lifetime need not dominate
  // one another without additional proven lifetime relations.
  return CompatibilityDecision::Unknown;
}

[[nodiscard]] constexpr CompatibilityDecision
classifyParameterContractCompatibility(
    const ParameterContract& oldParameter,
    const ParameterContract& newParameter) {
  if (oldParameter.parameter !=
      newParameter.parameter)
    return CompatibilityDecision::Breaking;

  CompatibilityDecision decision =
      classifyBoundaryOwnershipCompatibility(
          oldParameter.boundaryOwnership,
          newParameter.boundaryOwnership);

  if (decision == CompatibilityDecision::Breaking)
    return decision;

  if (oldParameter.boundaryOwnership ==
      BoundaryOwnership::CallerRetains) {
    // Top-level callers only invoke this helper on well-formed contracts.
    // Missing retained access here therefore indicates an unsupported
    // standalone helper invocation rather than a semantic widening.
    if (!oldParameter.retainedAccess.has_value() ||
        !newParameter.retainedAccess.has_value())
      return CompatibilityDecision::Unknown;

    decision = combineCompatibilityDecisions(
        decision,
        classifyAccessCompatibility(
            *oldParameter.retainedAccess,
            *newParameter.retainedAccess));
  }

  decision = combineCompatibilityDecisions(
      decision,
      classifyShapeCompatibility(
          oldParameter.shapePermission,
          newParameter.shapePermission));

  decision = combineCompatibilityDecisions(
      decision,
      classifyStorageCompatibility(
          oldParameter.storagePermission,
          newParameter.storagePermission));

  return decision;
}

[[nodiscard]] constexpr CompatibilityDecision
classifyResultContractCompatibility(
    const ResultContract& oldResult,
    const ResultContract& newResult) {
  CompatibilityDecision decision =
      classifyResultOwnershipCompatibility(
          oldResult.ownership,
          newResult.ownership);

  decision = combineCompatibilityDecisions(
      decision,
      classifyResultRelationCompatibility(
          oldResult.relation,
          newResult.relation));

  return decision;
}

[[nodiscard]] constexpr CompatibilityDecision
classifyObservableSemanticsCompatibility(
    const ObservableSemantics& oldObservable,
    const ObservableSemantics& newObservable) {
  CompatibilityDecision decision =
      classifyIoCompatibility(
          oldObservable.io,
          newObservable.io);

  decision = combineCompatibilityDecisions(
      decision,
      classifyPanicCompatibility(
          oldObservable.panic,
          newObservable.panic));

  decision = combineCompatibilityDecisions(
      decision,
      classifyNumericCompatibility(
          oldObservable.numerics,
          newObservable.numerics));

  return decision;
}

// Lifetime dependencies constrain caller-valid result lifetime.
//
// Therefore a new dependency is a restriction and is breaking.
// Removing an old dependency strengthens the public guarantee and is
// compatible.
//
// Compatibility condition:
//
//   dependencies(new) subset_of dependencies(old)
[[nodiscard]] constexpr CompatibilityDecision
classifyLifetimeDependenciesCompatibility(
    std::span<const LifetimeDependency> oldDependencies,
    std::span<const LifetimeDependency> newDependencies) {
  for (const auto& newDependency : newDependencies) {
    if (!containsLifetimeDependency(
            oldDependencies,
            newDependency.dependent,
            newDependency.source))
      return CompatibilityDecision::Breaking;
  }

  return CompatibilityDecision::Compatible;
}

[[nodiscard]] constexpr const CapabilityRetention*
findCapabilityRetention(
    std::span<const CapabilityRetention> retentions,
    ContractEntityRef source) {
  for (const auto& retention : retentions) {
    if (retention.source == source)
      return &retention;
  }

  return nullptr;
}

[[nodiscard]] constexpr CompatibilityDecision
classifyCapabilityRetentionCompatibility(
    const CapabilityRetention& oldRetention,
    const CapabilityRetention& newRetention) {
  if (oldRetention.source !=
      newRetention.source)
    return CompatibilityDecision::Breaking;

  CompatibilityDecision decision =
      classifyAccessCompatibility(
          oldRetention.access,
          newRetention.access);

  decision = combineCompatibilityDecisions(
      decision,
      classifyRetirementAnchorCompatibility(
          oldRetention.retirement,
          newRetention.retirement));

  return decision;
}

// Absence of a retention entry means that no capability survives the call.
//
// old absent -> new present
//     widens callee permission and is breaking.
//
// old present -> new absent
//     removes retained capability and is compatible.
[[nodiscard]] constexpr CompatibilityDecision
classifyCapabilityRetentionsCompatibility(
    std::span<const CapabilityRetention> oldRetentions,
    std::span<const CapabilityRetention> newRetentions) {
  CompatibilityDecision decision =
      CompatibilityDecision::Compatible;

  for (const auto& newRetention : newRetentions) {
    const auto* oldRetention =
        findCapabilityRetention(
            oldRetentions,
            newRetention.source);

    if (oldRetention == nullptr)
      return CompatibilityDecision::Breaking;

    decision = combineCompatibilityDecisions(
        decision,
        classifyCapabilityRetentionCompatibility(
            *oldRetention,
            newRetention));

    if (decision == CompatibilityDecision::Breaking)
      return decision;
  }

  return decision;
}

[[nodiscard]] constexpr const CallableUseContract*
findCallableUse(
    std::span<const CallableUseContract> callableUses,
    ContractParameterIndex parameter) {
  for (const auto& callable : callableUses) {
    if (callable.parameter == parameter)
      return &callable;
  }

  return nullptr;
}

[[nodiscard]] constexpr CompatibilityDecision
classifyCallableUseCompatibility(
    const CallableUseContract& oldCallable,
    const CallableUseContract& newCallable) {
  if (oldCallable.parameter !=
      newCallable.parameter)
    return CompatibilityDecision::Breaking;

  CompatibilityDecision decision =
      classifyRetirementAnchorCompatibility(
          oldCallable.retirement,
          newCallable.retirement);

  decision = combineCompatibilityDecisions(
      decision,
      classifyInvocationPhaseCompatibility(
          oldCallable.phase,
          newCallable.phase));

  decision = combineCompatibilityDecisions(
      decision,
      classifyInvocationConcurrencyCompatibility(
          oldCallable.concurrency,
          newCallable.concurrency));

  decision = combineCompatibilityDecisions(
      decision,
      classifyInvocationCardinalityCompatibility(
          oldCallable.cardinality,
          newCallable.cardinality));

  return decision;
}

// Absence of a callable-use entry is the guarantee that this parameter is
// not invoked by this function under the currently modeled callable axis.
//
// Adding a use is therefore widening and breaking; removing one is
// compatible narrowing.
[[nodiscard]] constexpr CompatibilityDecision
classifyCallableUsesCompatibility(
    std::span<const CallableUseContract> oldCallableUses,
    std::span<const CallableUseContract> newCallableUses) {
  CompatibilityDecision decision =
      CompatibilityDecision::Compatible;

  for (const auto& newCallable : newCallableUses) {
    const auto* oldCallable =
        findCallableUse(
            oldCallableUses,
            newCallable.parameter);

    if (oldCallable == nullptr)
      return CompatibilityDecision::Breaking;

    decision = combineCompatibilityDecisions(
        decision,
        classifyCallableUseCompatibility(
            *oldCallable,
            newCallable));

    if (decision == CompatibilityDecision::Breaking)
      return decision;
  }

  return decision;
}

// This API separates invalid canonical input from a valid-but-undecidable
// compatibility relation:
//
//   nullopt  -> at least one input violates CCIR well-formedness
//   Unknown  -> both inputs are valid, but the current relation algebra
//               cannot prove a compatibility ordering
[[nodiscard]] constexpr
std::optional<CompatibilityDecision>
classifyCanonicalFunctionContractCompatibility(
    const CanonicalFunctionContractView& oldContract,
    const CanonicalFunctionContractView& newContract) {
  if (!isCanonicalFunctionContractWellFormed(oldContract) ||
      !isCanonicalFunctionContractWellFormed(newContract))
    return std::nullopt;

  // Contract Core v0 has positional parameters and no default/variadic
  // source-signature model yet. Changing arity is therefore breaking.
  if (oldContract.parameters.size() !=
      newContract.parameters.size())
    return CompatibilityDecision::Breaking;

  CompatibilityDecision decision =
      CompatibilityDecision::Compatible;

  for (std::size_t i = 0;
       i < oldContract.parameters.size();
       ++i) {
    decision = combineCompatibilityDecisions(
        decision,
        classifyParameterContractCompatibility(
            oldContract.parameters[i],
            newContract.parameters[i]));

    if (decision == CompatibilityDecision::Breaking)
      return decision;
  }

  decision = combineCompatibilityDecisions(
      decision,
      classifyResultContractCompatibility(
          oldContract.result,
          newContract.result));

  if (decision == CompatibilityDecision::Breaking)
    return decision;

  decision = combineCompatibilityDecisions(
      decision,
      classifyLifetimeDependenciesCompatibility(
          oldContract.lifetimeDependencies,
          newContract.lifetimeDependencies));

  if (decision == CompatibilityDecision::Breaking)
    return decision;

  decision = combineCompatibilityDecisions(
      decision,
      classifyCapabilityRetentionsCompatibility(
          oldContract.capabilityRetentions,
          newContract.capabilityRetentions));

  if (decision == CompatibilityDecision::Breaking)
    return decision;

  decision = combineCompatibilityDecisions(
      decision,
      classifyCallableUsesCompatibility(
          oldContract.callableUses,
          newContract.callableUses));

  if (decision == CompatibilityDecision::Breaking)
    return decision;

  decision = combineCompatibilityDecisions(
      decision,
      classifyObservableSemanticsCompatibility(
          oldContract.observable,
          newContract.observable));

  decision = combineCompatibilityDecisions(
      decision,
      classifyCallableCompletionCompatibility(
          oldContract.completion,
          newContract.completion));

  return decision;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_PUBLICCONTRACT_H
