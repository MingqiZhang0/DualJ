#ifndef DUALJ_SEMANTICS_AGGREGATEVALUESEMANTICS_H
#define DUALJ_SEMANTICS_AGGREGATEVALUESEMANTICS_H

#include "DualJ/Semantics/SemanticState.h"
#include "DualJ/Semantics/SemanticTypes.h"

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace dualj::semantics {

// ---------------------------------------------------------------------
// Struct v0 aggregate value ownership.
//
// One aggregate value = ONE parent logical ValueInstance plus, for every
// logical field value, ONE child ValueInstance. The conceptual child
// carrier is Field(parentV, FieldId): the child is keyed by semantic
// FieldId -- never by byte range, address, offset, ABI slot, MLIR
// result, or LLVM extractvalue index.
//
// This is semantic ownership, NOT physical layout: a logical aggregate
// may map to zero, one, or many StorageObjects; the graph is unchanged
// by any representation choice, and no kernel here consults storage.
//
// Frozen laws implemented:
//   - whole Move preserves parent identity, child identities, and the
//     parent-child graph; only the external owner CARRIER changes;
//   - whole Copy mints a fresh parent and fresh children recursively;
//   - child field MoveOut is false: no partial move, no moved-child
//     flag, no availability vector, no holes;
//   - child cleanup obligations live exactly once inside the aggregate
//     hierarchy, anchored to the parent VALUE identity; the parent's
//     single external CleanupObligation carrier is the only externally
//     transferable unit.
//
// Construction is the NEXT phase: formAggregateValue is only the
// data-structure population primitive construction will later call.
// No constructor, no staged initialization, no field replacement
// execution, no escaping field view exists here.
// ---------------------------------------------------------------------

// The Field(parentV, FieldId) carrier: one child of one aggregate.
struct AggregateChildValue {
  FieldId field;
  ValueInstanceId value;
  SemanticType type;
  TypeSemantics semantics;

  friend constexpr bool operator==(const AggregateChildValue&,
                                   const AggregateChildValue&) = default;
};

// One aggregate value: parent identity + child carriers.
struct AggregateValueRecord {
  ValueInstanceId value;
  SemanticType type;
  std::vector<AggregateChildValue> children;

  friend bool operator==(const AggregateValueRecord&,
                         const AggregateValueRecord&) = default;
};

// A field-schema entry consumed by formation. The Source adapter (or a
// test) builds it from the frozen Phase 3A field identity plus the
// unified type-semantics query; the semantics layer never re-derives
// field types from layout.
struct AggregateFieldSchema {
  FieldId field;
  SemanticType type;
  TypeSemantics semantics;

  friend constexpr bool operator==(const AggregateFieldSchema&,
                                   const AggregateFieldSchema&) = default;
};

// Child cleanup obligation: lives exactly once inside the aggregate
// ownership hierarchy, anchored to the parent VALUE IDENTITY (never to
// an external carrier). Children have no external OwnerCarrier; they
// cannot independently escape as owners in v0.
struct AggregateChildCleanupObligation {
  ValueInstanceId child;
  ValueInstanceId parent;
  bool active;

  friend constexpr bool operator==(
      const AggregateChildCleanupObligation&,
      const AggregateChildCleanupObligation&) = default;
};

// Registry well-formedness:
//   - parent values unique;
//   - per record: FieldIds unique, child values unique, child != parent;
//   - single owner: no value appears as a child in two records;
//   - acyclic: walking owner links from any record terminates (each
//     value has at most one owner record, so the owner chain is a
//     functional graph; more steps than records proves a cycle).
[[nodiscard]] constexpr bool
isAggregateRegistryWellFormed(
    std::span<const AggregateValueRecord> aggregateRegistry) {
  for (std::size_t i = 0; i < aggregateRegistry.size(); ++i) {
    const auto& record = aggregateRegistry[i];
    for (std::size_t j = i + 1; j < aggregateRegistry.size(); ++j)
      if (record.value == aggregateRegistry[j].value)
        return false;
    for (std::size_t c = 0; c < record.children.size(); ++c) {
      if (record.children[c].value == record.value)
        return false;
      for (std::size_t d = c + 1; d < record.children.size(); ++d)
        if (record.children[c].field == record.children[d].field ||
            record.children[c].value == record.children[d].value)
          return false;
      for (std::size_t j = 0; j < aggregateRegistry.size(); ++j) {
        if (j == i)
          continue;
        for (const auto& other : aggregateRegistry[j].children)
          if (other.value == record.children[c].value)
            return false; // a child value has exactly one owner
      }
    }
  }

  // Acyclicity: follow owner links (record -> the record that owns its
  // parent value as a child) at most size() steps.
  for (std::size_t start = 0; start < aggregateRegistry.size(); ++start) {
    ValueInstanceId current = aggregateRegistry[start].value;
    for (std::size_t step = 0; step <= aggregateRegistry.size(); ++step) {
      std::optional<ValueInstanceId> next;
      for (const auto& record : aggregateRegistry)
        for (const auto& child : record.children)
          if (child.value == current)
            next = record.value;
      if (!next.has_value())
        break; // reached a root: acyclic from this start
      current = *next;
      if (step == aggregateRegistry.size())
        return false; // chain longer than the registry: cycle
    }
  }
  return true;
}

[[nodiscard]] constexpr bool
isAggregateChildCleanupRegistryWellFormed(
    std::span<const AggregateChildCleanupObligation> obligations) {
  for (std::size_t i = 0; i < obligations.size(); ++i)
    for (std::size_t j = i + 1; j < obligations.size(); ++j)
      if (obligations[i].child == obligations[j].child)
        return false;
  return true;
}

// Semantic child lookup: resolve the Field(parentV, FieldId) carrier.
// Unknown parent, wrong-owner FieldId, and bogus ordinal all fail
// closed. This is the identity seam consumed by field Read (Phase 3C):
// a read never mints, moves, or retires anything through this query.
[[nodiscard]] constexpr const AggregateValueRecord*
findAggregateRecord(
    std::span<const AggregateValueRecord> aggregateRegistry,
    ValueInstanceId parent) {
  for (const auto& record : aggregateRegistry)
    if (record.value == parent)
      return &record;
  return nullptr;
}

[[nodiscard]] constexpr std::optional<ValueInstanceId>
findAggregateChild(
    std::span<const AggregateValueRecord> aggregateRegistry,
    ValueInstanceId parent, FieldId field) {
  const auto* record = findAggregateRecord(aggregateRegistry, parent);
  if (record == nullptr)
    return std::nullopt;
  for (const auto& child : record->children)
    if (child.field == field)
      return child.value;
  return std::nullopt;
}

// Formation primitive (the data-structure population construction will
// later call). Gates: nominal type; single-owner dense field schema
// (ordinals exactly 0..n-1, matching Phase 3A formation); child count
// matches schema; child values unique and none equal to the parent.
// Emits the record plus one active child obligation per
// requiresCleanup field -- and none otherwise.
struct FormedAggregateValue {
  AggregateValueRecord record;
  std::vector<AggregateChildCleanupObligation> childObligations;
};

[[nodiscard]] inline std::optional<FormedAggregateValue>
formAggregateValue(std::span<const AggregateFieldSchema> schema,
                   SemanticType type, ValueInstanceId parent,
                   std::span<const ValueInstanceId> children) {
  if (!type.asNominal().has_value())
    return std::nullopt;
  if (children.size() != schema.size())
    return std::nullopt;

  // Single owner declaration, dense ordinals 0..n-1.
  for (std::size_t i = 0; i < schema.size(); ++i) {
    if (schema[i].field.ordinal().value() >= schema.size())
      return std::nullopt;
    for (std::size_t j = i + 1; j < schema.size(); ++j) {
      if (schema[i].field == schema[j].field)
        return std::nullopt;
      if (schema[i].field.ordinal() == schema[j].field.ordinal())
        return std::nullopt;
      if (schema[i].field.owner() != schema[j].field.owner())
        return std::nullopt;
    }
  }

  FormedAggregateValue formed{AggregateValueRecord{parent, type, {}}, {}};
  for (std::size_t i = 0; i < schema.size(); ++i) {
    if (children[i] == parent)
      return std::nullopt;
    for (std::size_t j = i + 1; j < children.size(); ++j)
      if (children[i] == children[j])
        return std::nullopt;
    formed.record.children.push_back(AggregateChildValue{
        schema[i].field, children[i], schema[i].type,
        schema[i].semantics});
    if (schema[i].semantics.requiresCleanup)
      formed.childObligations.push_back(AggregateChildCleanupObligation{
          children[i], parent, true});
  }
  return formed;
}

// Whole aggregate Copy: fresh parent, fresh children, recursively.
// The caller resolves the aggregate's TypeSemantics through the unified
// type-semantics query; a Move aggregate fails closed (a struct is Copy
// iff all fields are Copy -- the frozen TypeUniverse derivation, never
// size/layout/device/policy). Every minted identity is checked fresh
// against the existing graph and the already-minted set. The source
// graph is untouched; no identity is shared between source and copy.
struct AggregateCopyResult {
  std::vector<AggregateValueRecord> records; // fresh parent first
  std::vector<AggregateChildCleanupObligation> childObligations;
};

namespace detail {

[[nodiscard]] constexpr bool
isFreshInAggregateGraph(
    std::span<const AggregateValueRecord> aggregateRegistry,
    ValueInstanceId candidate) {
  for (const auto& record : aggregateRegistry) {
    if (record.value == candidate)
      return false;
    for (const auto& child : record.children)
      if (child.value == candidate)
        return false;
  }
  return true;
}

template <typename MintFreshValue>
[[nodiscard]] inline bool
copyAggregateSubtree(std::span<const AggregateValueRecord> registry,
                     ValueInstanceId sourceValue,
                     ValueInstanceId freshValue,
                     MintFreshValue&& mintFreshValue,
                     std::vector<ValueInstanceId>& minted,
                     AggregateCopyResult& result) {
  const auto* source = findAggregateRecord(registry, sourceValue);
  if (source == nullptr)
    return false;

  AggregateValueRecord copy{freshValue, source->type, {}};
  for (const auto& child : source->children) {
    // A Copy aggregate cannot contain a Move field; a contradiction
    // between the claimed aggregate mode and a child fails closed.
    if (child.semantics.assignmentMode != AssignmentMode::Copy)
      return false;

    const ValueInstanceId freshChild = mintFreshValue();
    if (!isFreshInAggregateGraph(registry, freshChild))
      return false;
    bool alreadyMinted = false;
    for (const auto& value : minted)
      if (value == freshChild)
        alreadyMinted = true;
    if (alreadyMinted)
      return false;
    minted.push_back(freshChild);

    if (child.type.asNominal().has_value()) {
      // A nominal child is itself an aggregate value: its record must
      // exist, and the copy recurses.
      if (!copyAggregateSubtree(registry, child.value, freshChild,
                                mintFreshValue, minted, result))
        return false;
    }

    copy.children.push_back(AggregateChildValue{
        child.field, freshChild, child.type, child.semantics});
    if (child.semantics.requiresCleanup)
      result.childObligations.push_back(AggregateChildCleanupObligation{
          freshChild, freshValue, true});
  }
  result.records.push_back(std::move(copy));
  return true;
}

} // namespace detail

template <typename MintFreshValue>
[[nodiscard]] inline std::optional<AggregateCopyResult>
copyAggregateValue(std::span<const AggregateValueRecord> aggregateRegistry,
                   TypeSemantics aggregateSemantics,
                   ValueInstanceId sourceParent,
                   ValueInstanceId freshParent,
                   MintFreshValue&& mintFreshValue) {
  if (!isAggregateRegistryWellFormed(aggregateRegistry))
    return std::nullopt;
  if (aggregateSemantics.assignmentMode != AssignmentMode::Copy)
    return std::nullopt;
  if (!detail::isFreshInAggregateGraph(aggregateRegistry, freshParent))
    return std::nullopt;

  AggregateCopyResult result{};
  std::vector<ValueInstanceId> minted{freshParent};
  if (!detail::copyAggregateSubtree(aggregateRegistry, sourceParent,
                                    freshParent, mintFreshValue, minted,
                                    result))
    return std::nullopt;

  // Fresh parent first (it is pushed last by the post-order recursion;
  // rotate it to the front for a canonical result shape).
  if (result.records.size() > 1) {
    AggregateValueRecord parent = std::move(result.records.back());
    result.records.pop_back();
    result.records.insert(result.records.begin(), std::move(parent));
  }
  return result;
}

// Whole aggregate Move: SAME parent value, SAME children, SAME graph;
// only the external owner carrier of the parent changes. The binding
// transition mirrors moveBindingIdentityIntoUninitialized exactly, but
// is gated on the caller-resolved aggregate TypeSemantics (the existing
// kernel is builtin-only via intrinsicTypeSemantics). The graph is
// untouched and child obligations -- anchored to the unchanged parent
// value identity -- require no action at all.
struct AggregateMoveResult {
  BindingFact source;
  BindingFact destination;
  ValueInstanceId movedValue;
  UninitializedDiagnosticFact sourceDiagnostic;
  std::optional<CleanupObligation> transferredExternalCleanup;

  friend bool operator==(const AggregateMoveResult&,
                         const AggregateMoveResult&) = default;
};

[[nodiscard]] inline std::optional<AggregateMoveResult>
moveAggregateValue(
    std::span<const ValueRecord> valueRegistry,
    std::span<const CleanupObligation> cleanupRegistry,
    std::span<const AggregateValueRecord> aggregateRegistry,
    const BindingFact& source, const BindingFact& destination,
    TypeSemantics aggregateSemantics) {
  if (!isValueRegistryWellFormed(valueRegistry) ||
      !isCleanupRegistryWellFormed(cleanupRegistry) ||
      !isAggregateRegistryWellFormed(aggregateRegistry))
    return std::nullopt;

  if (!isStraightLineBindingFactWellFormed(source) ||
      !isStraightLineBindingFactWellFormed(destination))
    return std::nullopt;

  if (source.init != InitState::Initialized ||
      destination.init != InitState::Uninitialized)
    return std::nullopt;

  if (source.binding == destination.binding)
    return std::nullopt;

  if (source.type != destination.type)
    return std::nullopt;

  if (aggregateSemantics.assignmentMode != AssignmentMode::Move)
    return std::nullopt;

  const auto sourceValue = source.identity.exactValue();
  if (!sourceValue.has_value())
    return std::nullopt;

  bool sourceRecordFound = false;
  for (const auto& record : valueRegistry) {
    if (record.value != *sourceValue)
      continue;
    if (record.type != source.type)
      return std::nullopt;
    sourceRecordFound = true;
    break;
  }
  if (!sourceRecordFound)
    return std::nullopt;

  // The moved value must be a formed aggregate value.
  if (findAggregateRecord(aggregateRegistry, *sourceValue) == nullptr)
    return std::nullopt;

  // External carrier transfer iff the aggregate requires cleanup; a
  // no-cleanup aggregate must have no external obligation.
  std::optional<CleanupObligation> transferred;
  if (aggregateSemantics.requiresCleanup) {
    transferred = transferActiveCleanupCarrierForMove(
        cleanupRegistry, *sourceValue, source.binding,
        destination.binding);
    if (!transferred.has_value())
      return std::nullopt;
  } else {
    for (const auto& obligation : cleanupRegistry)
      if (obligation.value == *sourceValue)
        return std::nullopt; // fake external obligation
  }

  return AggregateMoveResult{
      BindingFact{source.binding, source.type, InitState::Uninitialized,
                  IdentityState::none()},
      BindingFact{destination.binding, destination.type,
                  InitState::Initialized,
                  IdentityState::exact(*sourceValue)},
      *sourceValue,
      UninitializedDiagnosticFact{source.binding,
                                  UninitializedCause::MovedFrom},
      transferred,
  };
}

// Whole aggregate cleanup retirement: the parent's external obligation
// (iff requiresCleanup) and every descendant child obligation are
// discharged exactly once. An already-inactive child obligation is a
// double-cleanup witness and fails closed; a missing expected
// obligation or an unexpected (fake) obligation also fails closed.
struct AggregateCleanupRetirement {
  std::optional<CleanupObligation> retiredExternalCleanup;
  std::vector<AggregateChildCleanupObligation> retiredChildObligations;
};

namespace detail {

[[nodiscard]] inline bool
retireAggregateSubtree(
    std::span<const AggregateValueRecord> registry,
    std::span<const AggregateChildCleanupObligation> obligations,
    ValueInstanceId parent, AggregateCleanupRetirement& result) {
  const auto* record = findAggregateRecord(registry, parent);
  if (record == nullptr)
    return false;

  for (const auto& child : record->children) {
    const AggregateChildCleanupObligation* found = nullptr;
    for (const auto& obligation : obligations)
      if (obligation.child == child.value)
        found = &obligation;

    if (child.semantics.requiresCleanup) {
      if (found == nullptr)
        return false; // missing expected obligation
      if (found->parent != parent)
        return false; // anchored to a different parent: contradiction
      if (!found->active)
        return false; // double cleanup witness
      result.retiredChildObligations.push_back(
          AggregateChildCleanupObligation{found->child, found->parent,
                                          false});
    } else if (found != nullptr) {
      return false; // fake obligation on a no-cleanup child
    }

    if (child.type.asNominal().has_value())
      if (!retireAggregateSubtree(registry, obligations, child.value,
                                  result))
        return false;
  }
  return true;
}

} // namespace detail

[[nodiscard]] inline std::optional<AggregateCleanupRetirement>
retireAggregateCleanup(
    std::span<const CleanupObligation> cleanupRegistry,
    std::span<const AggregateChildCleanupObligation> childObligations,
    std::span<const AggregateValueRecord> aggregateRegistry,
    ValueInstanceId parent, BindingId carrier,
    TypeSemantics aggregateSemantics) {
  if (!isCleanupRegistryWellFormed(cleanupRegistry) ||
      !isAggregateChildCleanupRegistryWellFormed(childObligations) ||
      !isAggregateRegistryWellFormed(aggregateRegistry))
    return std::nullopt;

  if (findAggregateRecord(aggregateRegistry, parent) == nullptr)
    return std::nullopt;

  AggregateCleanupRetirement result{};
  if (aggregateSemantics.requiresCleanup) {
    result.retiredExternalCleanup = retireActiveCleanupForOverwrite(
        cleanupRegistry, parent, carrier);
    if (!result.retiredExternalCleanup.has_value())
      return std::nullopt;
  } else {
    for (const auto& obligation : cleanupRegistry)
      if (obligation.value == parent)
        return std::nullopt; // fake external obligation
  }

  if (!detail::retireAggregateSubtree(aggregateRegistry,
                                      childObligations, parent, result))
    return std::nullopt;
  return result;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_AGGREGATEVALUESEMANTICS_H
