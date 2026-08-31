#ifndef DUALJ_SOURCE_SOURCEAGGREGATESEMANTICS_H
#define DUALJ_SOURCE_SOURCEAGGREGATESEMANTICS_H

#include "DualJ/Semantics/AggregateValueSemantics.h"
#include "DualJ/Semantics/SemanticTypes.h"
#include "DualJ/Source/SourceProgramTypeContext.h"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace dualj::source {

namespace aggregate_world_validation_detail {

class FrameAggregateWorldValidationAccess;

// Private production capability consumed only by the SourceResultProducer
// Frame path.  The constructor is closed to one access class whose definition
// exists only in SourceResultProducer.cpp.  Public and standalone callers
// therefore cannot manufacture the permit; the public Copy overload below
// has no witness, trust, owner or generation parameter.
class AggregateWorldValidationPermit final {
public:
  AggregateWorldValidationPermit(const AggregateWorldValidationPermit &) =
      delete;
  AggregateWorldValidationPermit &
  operator=(const AggregateWorldValidationPermit &) = delete;
  AggregateWorldValidationPermit(AggregateWorldValidationPermit &&) = delete;
  AggregateWorldValidationPermit &
  operator=(AggregateWorldValidationPermit &&) = delete;

  [[nodiscard]] bool matches(
      const SourceProgramTypeContext &context,
      std::span<const semantics::ValueRecord> values,
      std::span<const semantics::AggregateValueRecord> graph,
      const void *owner, std::uint64_t generation) const {
    return valid_ && !tool::PerfDetail::qv011ForceUnknown() &&
           owner_ == owner && generation_ == generation &&
           context_ == &context &&
           frozenAuthority_ == context.flowValidationAuthority().get() &&
           authorityDomain_ == context.identity().value() &&
           valueData_ == values.data() && valueSize_ == values.size() &&
           graphData_ == graph.data() && graphSize_ == graph.size();
  }

  [[nodiscard]] const void *owner() const { return owner_; }
  [[nodiscard]] std::uint64_t generation() const { return generation_; }
  [[nodiscard]] const void *context() const { return context_; }
  [[nodiscard]] const void *frozenAuthority() const {
    return frozenAuthority_;
  }
  [[nodiscard]] std::uint64_t authorityDomain() const {
    return authorityDomain_;
  }
  [[nodiscard]] std::string_view function() const { return function_; }
  [[nodiscard]] bool valid() const { return valid_; }

private:
  friend class FrameAggregateWorldValidationAccess;

  AggregateWorldValidationPermit(
      const void *owner, std::uint64_t generation,
      const SourceProgramTypeContext *context, const void *frozenAuthority,
      std::uint64_t authorityDomain, const void *valueData,
      std::size_t valueSize, const void *graphData, std::size_t graphSize,
      std::string_view function, bool valid)
      : owner_(owner), generation_(generation), context_(context),
        frozenAuthority_(frozenAuthority), authorityDomain_(authorityDomain),
        valueData_(valueData), valueSize_(valueSize), graphData_(graphData),
        graphSize_(graphSize), function_(function), valid_(valid) {}

  const void *owner_;
  std::uint64_t generation_;
  const SourceProgramTypeContext *context_;
  const void *frozenAuthority_;
  std::uint64_t authorityDomain_;
  const void *valueData_;
  std::size_t valueSize_;
  const void *graphData_;
  std::size_t graphSize_;
  std::string_view function_;
  bool valid_;
};

} // namespace aggregate_world_validation_detail

// ---------------------------------------------------------------------
// L1 production authority boundary for Struct v0 aggregate ownership.
//
// The frozen coupling law: type authority owns the facts; aggregate
// ownership consumes them. On this path a caller can NEVER separately
// assert a type, a field schema, and a Copy/Move/cleanup mode:
//
//   - the field schema is DERIVED here from the authoritative finalized
//     SourceNominalTypeDescriptor owned by the SourceProgramTypeContext
//     (field set/count, canonical FieldIds, field SemanticTypes) plus
//     the unified typeSemantics query (field TypeSemantics);
//   - the aggregate TypeSemantics are DERIVED here from the same
//     context, applied to the type stored in the aggregate record;
//   - pre-existing records are VERIFIED against that authority before
//     any operation (graph-vs-authority consistency).
//
// There is deliberately NO proof/evidence object a caller could
// construct: the coupling is achieved by the ABSENCE of schema and
// semantics parameters, not by wrapping them. All operations delegate
// to the L0 prevalidated helpers in dualj::semantics::detail after
// authoritative derivation/verification.
// ---------------------------------------------------------------------

// Resolve the authoritative finalized descriptor of a nominal
// SemanticType in THIS program. Read-only enumeration over the
// context's existing authoritative descriptors; builtin types, foreign
// domains, and non-finalized declarations yield nullptr.
[[nodiscard]] inline const SourceNominalTypeDescriptor*
findAuthoritativeNominalDescriptor(
    const SourceProgramTypeContext& context,
    semantics::SemanticType type) {
  const auto nominal = type.asNominal();
  if (!nominal.has_value())
    return nullptr;
  for (const auto& descriptor : context.nominalTypes())
    if (descriptor.state == SourceNominalFormationState::Finalized &&
        descriptor.instance == *nominal)
      return &descriptor;
  return nullptr;
}

// Derive the authoritative aggregate field schema of a nominal type:
// exactly the descriptor's fields (identity + type) paired with the
// unified type-semantics query. Any gap (unknown type, unfinalized
// declaration, unresolvable field semantics) fails closed.
[[nodiscard]] inline std::optional<
    std::vector<semantics::AggregateFieldSchema>>
deriveAuthoritativeAggregateSchema(
    const SourceProgramTypeContext& context,
    semantics::SemanticType type) {
  const auto* descriptor =
      findAuthoritativeNominalDescriptor(context, type);
  if (descriptor == nullptr)
    return std::nullopt;

  std::vector<semantics::AggregateFieldSchema> schema;
  schema.reserve(descriptor->fields.size());
  for (const auto& field : descriptor->fields) {
    const auto fieldSemantics = context.typeSemantics(field.type);
    if (!fieldSemantics.has_value())
      return std::nullopt;
    schema.push_back(semantics::AggregateFieldSchema{field.id, field.type,
                                                     *fieldSemantics});
  }
  return schema;
}

// Graph-vs-authority verification: every record's carriers must equal
// the authoritative schema of the record's OWN type -- same count, same
// FieldIds in order, same field types, same field semantics. A record
// formed outside this boundary with a foreign schema, a forged field
// type, or forged field semantics is rejected here even when the L0
// graph is internally coherent.
[[nodiscard]] inline bool
isAggregateRegistryAuthoritativelyConsistent(
    const SourceProgramTypeContext& context,
    std::span<const semantics::AggregateValueRecord>
        aggregateRegistry) {
  // F7-6R0: QV-005 cross-lane attribution (opt-in; superset envelope of
  // the instantiation-path aggregate_qv06_ns timer).
  const bool observe = tool::PerfDetail::enabled();
  if (observe) {
    ++tool::PerfDetail::qv005Calls;
    tool::PerfDetail::qv005RecordsExamined += aggregateRegistry.size();
  }
  tool::PerfDetail::Timer qv005Timer(tool::PerfDetail::qv005Ns);
  for (const auto& record : aggregateRegistry) {
    const auto schema =
        deriveAuthoritativeAggregateSchema(context, record.type);
    if (!schema.has_value())
      return false;
    if (schema->size() != record.children.size())
      return false;
    for (std::size_t i = 0; i < schema->size(); ++i) {
      const auto& expected = (*schema)[i];
      const auto& actual = record.children[i];
      if (actual.field != expected.field ||
          actual.type != expected.type ||
          actual.semantics != expected.semantics)
        return false;
    }
  }
  return true;
}

// Production formation: the schema is derived from authority inside
// this function; the caller supplies only the type and the child value
// identities. Construction/staged initialization remains unauthorized;
// this is only the verified data-structure population primitive.
[[nodiscard]] inline std::optional<
    semantics::detail::FormedAggregateValue>
formAggregateValue(
    const SourceProgramTypeContext& context,
    semantics::SemanticType type, semantics::ValueInstanceId parent,
    std::span<const semantics::ValueInstanceId> children) {
  const auto schema = deriveAuthoritativeAggregateSchema(context, type);
  if (!schema.has_value())
    return std::nullopt;
  return semantics::detail::formAggregateValue(*schema, type, parent,
                                               children);
}

// Production whole Copy: verifies registry authority, then derives the
// aggregate mode from the record's type through the context. The source
// state must be runtime-valid (ValueRecord-coherent); the result emits
// one ValueRecord delta per fresh identity (createdValues). No
// caller-supplied TypeSemantics exists on this path.
template <typename MintFreshValue>
[[nodiscard]] inline std::optional<semantics::detail::AggregateCopyResult>
copyAggregateValue(
    const SourceProgramTypeContext& context,
    std::span<const semantics::ValueRecord> valueRegistry,
    std::span<const semantics::AggregateValueRecord> aggregateRegistry,
    semantics::ValueInstanceId sourceParent,
    semantics::ValueInstanceId freshParent,
    MintFreshValue&& mintFreshValue) {
  if (tool::PerfDetail::enabled()) {
    ++tool::PerfDetail::qv011Queries;
    const auto mode = tool::PerfDetail::qv011Mode();
    if (mode == tool::PerfDetail::Qv011Mode::Reference) {
      ++tool::PerfDetail::qv011ReferenceExecutions;
    } else {
      ++tool::PerfDetail::qv011Fallbacks;
      ++tool::PerfDetail::qv011OriginFallbacks[
          tool::PerfDetail::qv011OriginIndex()];
      if (mode == tool::PerfDetail::Qv011Mode::Verify) {
        ++tool::PerfDetail::qv011VerifyExecutions;
        ++tool::PerfDetail::qv011VerifyFallbackOnly;
      }
    }
  }
  // F7-8R1 research shadow. An eligibility witness is issued only by a
  // canonical SourceResultProducer call site and is tied to this exact
  // context plus the exact input spans. It predicts the four-bit vector
  // {true,true,true,true}; every authoritative predicate is still run here
  // independently, and the ordinary production chain below still runs in
  // its frozen short-circuit order and controls the returned result.
  if (tool::PerfDetail::qv011ResearchEnabled()) {
    const bool eligible = tool::PerfDetail::qv011ResearchWitnessMatches(
        &context, valueRegistry.data(), valueRegistry.size(),
        aggregateRegistry.data(), aggregateRegistry.size());
    if (eligible) {
      ++tool::PerfDetail::qv011ShadowEligibleCalls;
      const bool authority = isAggregateRegistryAuthoritativelyConsistent(
          context, aggregateRegistry);
      const bool topology = semantics::isAggregateRegistryWellFormed(
          aggregateRegistry);
      const bool type = semantics::isAggregateRegistryTypeCoherent(
          aggregateRegistry);
      const bool value = semantics::isAggregateValueRegistryCoherent(
          valueRegistry, aggregateRegistry);
      tool::PerfDetail::qv011ShadowPredicateComparisons += 4;
      const std::uint64_t mismatches =
          static_cast<std::uint64_t>(!authority) +
          static_cast<std::uint64_t>(!topology) +
          static_cast<std::uint64_t>(!type) +
          static_cast<std::uint64_t>(!value);
      tool::PerfDetail::qv011ShadowMismatches += mismatches;
      if (mismatches != 0)
        std::abort();
    } else {
      ++tool::PerfDetail::qv011ShadowFallbackCalls;
    }
  }
  const auto origin = tool::PerfDetail::qv011OriginIndex();
  auto &qv011AuthorityLane =
      tool::PerfDetail::qv011AssignmentScopeDepth != 0
          ? tool::PerfDetail::qv011AssignmentAuthorityNs
          : tool::PerfDetail::qv011OtherAuthorityNs;
  if (!tool::PerfDetail::timeBoolPair(
          tool::PerfDetail::qv011AuthorityNs, qv011AuthorityLane,
          tool::PerfDetail::qv011OriginAuthorityNs[origin], [&] {
        return isAggregateRegistryAuthoritativelyConsistent(
            context, aggregateRegistry);
      }))
    return std::nullopt;
  const auto semanticsOf =
      [&context](semantics::SemanticType type) {
        return context.typeSemantics(type);
      };
  return semantics::detail::copyAggregateValue(
      valueRegistry, aggregateRegistry, semanticsOf, sourceParent,
      freshParent, mintFreshValue);
}

namespace aggregate_world_validation_detail {

// Private Frame-owned detail entry.  REFERENCE and every provenance mismatch use
// the public full-oracle overload above.  VALIDATED consumes an exact permit
// and executes no member of the four-validator chain.  VERIFY independently
// executes all four predicates (without short-circuit), compares each bit to
// the derived all-true vector, reports complete provenance and aborts on any
// disagreement, then runs the unchanged post-validation Copy body.
template <typename MintFreshValue>
[[nodiscard]] inline std::optional<semantics::detail::AggregateCopyResult>
copyAggregateValueWithValidationPermit(
    const SourceProgramTypeContext& context,
    std::span<const semantics::ValueRecord> valueRegistry,
    std::span<const semantics::AggregateValueRecord> aggregateRegistry,
    semantics::ValueInstanceId sourceParent,
    semantics::ValueInstanceId freshParent,
    const AggregateWorldValidationPermit& permit,
    const void *currentOwner, std::uint64_t currentGeneration,
    MintFreshValue&& mintFreshValue) {
  const auto mode = tool::PerfDetail::qv011Mode();
  if (mode == tool::PerfDetail::Qv011Mode::Reference)
    return copyAggregateValue(context, valueRegistry, aggregateRegistry,
                              sourceParent, freshParent,
                              std::forward<MintFreshValue>(mintFreshValue));

  const bool eligible = permit.matches(context, valueRegistry,
                                       aggregateRegistry, currentOwner,
                                       currentGeneration);
  if (tool::PerfDetail::enabled())
    ++tool::PerfDetail::qv011WitnessChecks;
  if (!eligible)
    return copyAggregateValue(context, valueRegistry, aggregateRegistry,
                              sourceParent, freshParent,
                              std::forward<MintFreshValue>(mintFreshValue));

  if (tool::PerfDetail::enabled()) {
    ++tool::PerfDetail::qv011Queries;
    ++tool::PerfDetail::qv011WitnessHits;
    ++tool::PerfDetail::qv011OriginWitnessHits[
        tool::PerfDetail::qv011OriginIndex()];
  }

  if (mode == tool::PerfDetail::Qv011Mode::Verify) {
    if (tool::PerfDetail::enabled()) {
      ++tool::PerfDetail::qv011VerifyExecutions;
      ++tool::PerfDetail::qv011VerifyEligibleComparisons;
      tool::PerfDetail::qv011VerifyPredicateComparisons += 4;
    }
    const auto origin = tool::PerfDetail::qv011OriginIndex();
    auto &authorityLane = tool::PerfDetail::qv011AssignmentScopeDepth != 0
                              ? tool::PerfDetail::qv011AssignmentAuthorityNs
                              : tool::PerfDetail::qv011OtherAuthorityNs;
    auto &topologyLane = tool::PerfDetail::qv011AssignmentScopeDepth != 0
                             ? tool::PerfDetail::qv011AssignmentTopologyNs
                             : tool::PerfDetail::qv011OtherTopologyNs;
    auto &typeLane = tool::PerfDetail::qv011AssignmentScopeDepth != 0
                         ? tool::PerfDetail::qv011AssignmentTypeCoherenceNs
                         : tool::PerfDetail::qv011OtherTypeCoherenceNs;
    auto &valueLane = tool::PerfDetail::qv011AssignmentScopeDepth != 0
                          ? tool::PerfDetail::qv011AssignmentValueCoherenceNs
                          : tool::PerfDetail::qv011OtherValueCoherenceNs;
    const bool authority = tool::PerfDetail::timeBoolPair(
        tool::PerfDetail::qv011AuthorityNs, authorityLane,
        tool::PerfDetail::qv011OriginAuthorityNs[origin], [&] {
          return isAggregateRegistryAuthoritativelyConsistent(
              context, aggregateRegistry);
        });
    const bool topology = tool::PerfDetail::timeBoolPair(
        tool::PerfDetail::qv011TopologyNs, topologyLane,
        tool::PerfDetail::qv011OriginTopologyNs[origin], [&] {
          return semantics::isAggregateRegistryWellFormed(aggregateRegistry);
        });
    const bool type = tool::PerfDetail::timeBoolPair(
        tool::PerfDetail::qv011TypeCoherenceNs, typeLane,
        tool::PerfDetail::qv011OriginTypeNs[origin], [&] {
          return semantics::isAggregateRegistryTypeCoherent(
              aggregateRegistry);
        });
    const bool value = tool::PerfDetail::timeBoolPair(
        tool::PerfDetail::qv011ValueCoherenceNs, valueLane,
        tool::PerfDetail::qv011OriginValueNs[origin], [&] {
          return semantics::isAggregateValueRegistryCoherent(
              valueRegistry, aggregateRegistry);
        });
    const std::uint64_t mismatches =
        static_cast<std::uint64_t>(!authority) +
        static_cast<std::uint64_t>(!topology) +
        static_cast<std::uint64_t>(!type) +
        static_cast<std::uint64_t>(!value);
    if (tool::PerfDetail::enabled())
      tool::PerfDetail::qv011VerifyMismatches += mismatches;
    if (mismatches != 0) {
      std::cerr << "DUALJ_QV011_VERIFY_MISMATCH function="
                << permit.function() << " origin=" << origin
                << " owner=" << permit.owner()
                << " witness_generation=" << permit.generation()
                << " current_generation=" << currentGeneration
                << " context=" << permit.context()
                << " current_context=" << &context
                << " frozen_authority=" << permit.frozenAuthority()
                << " authority_domain=" << permit.authorityDomain()
                << " witness_state="
                << (permit.valid() ? "Valid" : "Unknown")
                << " vector={authority=" << authority
                << ",topology=" << topology << ",type=" << type
                << ",value=" << value << "}\n";
      std::abort();
    }
  }

  const auto semanticsOf = [&context](semantics::SemanticType type) {
    return context.typeSemantics(type);
  };
  return semantics::detail::copyAggregateValueKnownValid(
      valueRegistry, aggregateRegistry, semanticsOf, sourceParent,
      freshParent, std::forward<MintFreshValue>(mintFreshValue));
}

} // namespace aggregate_world_validation_detail

// Production whole Move: verifies registry authority; the mode and
// cleanup requirement are derived from the record's type through the
// context.
[[nodiscard]] inline std::optional<semantics::detail::AggregateMoveResult>
moveAggregateValue(
    const SourceProgramTypeContext& context,
    std::span<const semantics::ValueRecord> valueRegistry,
    std::span<const semantics::CleanupObligation> cleanupRegistry,
    std::span<const semantics::AggregateValueRecord> aggregateRegistry,
    const semantics::BindingFact& source,
    const semantics::BindingFact& destination) {
  if (!isAggregateRegistryAuthoritativelyConsistent(context,
                                                    aggregateRegistry))
    return std::nullopt;
  const auto semanticsOf =
      [&context](semantics::SemanticType type) {
        return context.typeSemantics(type);
      };
  return semantics::detail::moveAggregateValue(
      valueRegistry, cleanupRegistry, aggregateRegistry, source,
      destination, semanticsOf);
}

// Production cleanup retirement: verifies registry authority; the
// cleanup requirement is derived from the record's type through the
// context; the state must be runtime-valid (ValueRecord-coherent).
[[nodiscard]] inline std::optional<
    semantics::detail::AggregateCleanupRetirement>
retireAggregateCleanup(
    const SourceProgramTypeContext& context,
    std::span<const semantics::ValueRecord> valueRegistry,
    std::span<const semantics::CleanupObligation> cleanupRegistry,
    std::span<const semantics::AggregateChildCleanupObligation>
        childObligations,
    std::span<const semantics::AggregateValueRecord> aggregateRegistry,
    semantics::ValueInstanceId parent, semantics::BindingId carrier) {
  if (!isAggregateRegistryAuthoritativelyConsistent(context,
                                                    aggregateRegistry))
    return std::nullopt;
  const auto semanticsOf =
      [&context](semantics::SemanticType type) {
        return context.typeSemantics(type);
      };
  return semantics::detail::retireAggregateCleanup(
      valueRegistry, cleanupRegistry, childObligations,
      aggregateRegistry, parent, carrier, semanticsOf);
}

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCEAGGREGATESEMANTICS_H
