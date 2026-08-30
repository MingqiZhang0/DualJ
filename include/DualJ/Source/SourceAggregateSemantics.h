#ifndef DUALJ_SOURCE_SOURCEAGGREGATESEMANTICS_H
#define DUALJ_SOURCE_SOURCEAGGREGATESEMANTICS_H

#include "DualJ/Semantics/AggregateValueSemantics.h"
#include "DualJ/Semantics/SemanticTypes.h"
#include "DualJ/Source/SourceProgramTypeContext.h"

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace dualj::source {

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
