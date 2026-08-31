#ifndef DUALJ_SEMANTICS_AGGREGATEVALUESEMANTICS_H
#define DUALJ_SEMANTICS_AGGREGATEVALUESEMANTICS_H

#include "DualJ/Semantics/SemanticState.h"
#include "DualJ/Semantics/SemanticTypes.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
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
// TRUST BOUNDARY (Phase 4A):
//   This header is the L0 pure theorem layer. Its kernels live in
//   namespace detail and operate on ALREADY-VERIFIED evidence: the
//   registries, the field schema, and the semantics resolver are
//   trusted inputs. They are NOT a production authority boundary:
//   nothing here can prove that a schema belongs to a type or that a
//   TypeSemantics value is authoritative for a type. The production
//   path is the Source-layer boundary
//   (dualj::source::SourceAggregateSemantics.h), which derives schema
//   and TypeSemantics from the authoritative SourceProgramTypeContext
//   and exposes neither as caller inputs.
//
//   TypeSemantics authority is the type system. This layer consumes it
//   through the resolver; it never re-derives Copy/Move/cleanup from
//   children, layout, size, or storage count.
//
// Construction is the NEXT phase: detail::formAggregateValue is only the
// data-structure population primitive construction will later call.
// Its output is a PRE-PUBLICATION structural graph fragment; the
// runtime operations (detail::copyAggregateValue,
// detail::moveAggregateValue, detail::retireAggregateCleanup) require a
// runtime-valid state -- isAggregateValueRegistryCoherent on top of
// identity/topology well-formedness and graph type coherence. No
// constructor, no staged initialization, no field replacement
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

// A field-schema entry consumed by formation. The Source authority
// boundary builds it from the authoritative nominal descriptor plus the
// unified type-semantics query; the semantics layer never re-derives
// field types from layout and never invents schema authority.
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

// Identity/topology well-formedness (this predicate deliberately does
// NOT judge semantic type coherence -- see
// isAggregateRegistryTypeCoherent):
//   - parent values unique;
//   - per record: FieldIds unique, child values unique, child != parent;
//   - single owner: no value appears as a child in two records;
//   - acyclic: walking owner links from any record terminates (each
//     value has at most one owner record, so the owner chain is a
//     functional graph; more steps than records proves a cycle).
//
// F7-3I1: the four conjuncts are unchanged; only their algorithms are
// cheaper. Uniqueness conjuncts are decided by sort + adjacent
// comparison of scratch copies (in a totally ordered sequence a
// duplicate exists iff two equal elements become adjacent), and
// acyclicity is decided by iterative three-state coloring of the
// functional owner graph. No property of the input span is assumed;
// every conjunct is established by this function before it is relied
// upon, exactly as in the reference pairwise/walk formulation.
[[nodiscard]] constexpr bool
isAggregateRegistryWellFormed(
    std::span<const AggregateValueRecord> aggregateRegistry) {
  const std::size_t recordCount = aggregateRegistry.size();

  // Conjunct 1 (parent values unique): scratch copy of the parent
  // identities, sorted; a duplicate parent becomes an equal adjacent
  // pair. Exactly the reference's pairwise predicate, in O(M log M).
  std::vector<ValueInstanceId> parents;
  parents.reserve(recordCount);
  std::size_t childEntryCount = 0;
  for (const auto& record : aggregateRegistry) {
    parents.push_back(record.value);
    childEntryCount += record.children.size();
  }
  std::sort(parents.begin(), parents.end());
  if (std::adjacent_find(parents.begin(), parents.end()) != parents.end())
    return false;

  // Conjunct 2 (per-record rules, structurally unchanged from the
  // reference): child value != own parent, FieldIds unique inside one
  // record, child values unique inside one record. k (fields per
  // aggregate) is schema-bounded, so the O(k^2) pairwise form stays.
  for (const auto& record : aggregateRegistry) {
    for (std::size_t c = 0; c < record.children.size(); ++c) {
      if (record.children[c].value == record.value)
        return false;
      for (std::size_t d = c + 1; d < record.children.size(); ++d)
        if (record.children[c].field == record.children[d].field ||
            record.children[c].value == record.children[d].value)
          return false;
    }
  }

  // Conjunct 3 (single owner): the reference rejected a child value
  // duplicated inside one record (conjunct 2) AND a child value owned by
  // two distinct records (one O(E) cross-record scan per child, O(E^2)
  // total). That conjunction is exactly "all E child identities in the
  // world are pairwise distinct": conjunct 2 above remains in force for
  // the within-record case, so the sorted adjacent scan below decides
  // the same predicate in O(E log E). The scratch doubles as the
  // child -> owner index for acyclicity (each child identity is unique
  // once this conjunct holds).
  struct ChildOwnerEntry {
    ValueInstanceId child;
    std::size_t ownerIndex;
  };
  std::vector<ChildOwnerEntry> childOwners;
  childOwners.reserve(childEntryCount);
  for (std::size_t i = 0; i < recordCount; ++i)
    for (const auto& child : aggregateRegistry[i].children)
      childOwners.push_back(ChildOwnerEntry{child.value, i});
  std::sort(childOwners.begin(), childOwners.end(),
            [](const ChildOwnerEntry& a, const ChildOwnerEntry& b) {
              return a.child < b.child;
            });
  for (std::size_t i = 1; i < childOwners.size(); ++i)
    if (childOwners[i - 1].child == childOwners[i].child)
      return false; // a child value has exactly one owner

  // Conjunct 4 (acyclicity). With parent uniqueness and single ownership
  // established above, the owner relation is a partial function on the M
  // records: owner(i) = the unique record holding
  // aggregateRegistry[i].value as a child, if any. The reference walk
  // from every start rejected iff some owner chain exceeded M steps; in
  // a functional graph over M nodes a chain exceeds M steps iff it never
  // terminates, iff the graph contains a cycle. Three-state coloring
  // (unvisited / visiting / done) with an explicit path stack detects
  // exactly that -- iteratively, without recursion.
  constexpr std::size_t noOwner = ~std::size_t(0);
  std::vector<std::size_t> owner(recordCount, noOwner);
  for (std::size_t i = 0; i < recordCount; ++i) {
    const auto it = std::lower_bound(
        childOwners.begin(), childOwners.end(), aggregateRegistry[i].value,
        [](const ChildOwnerEntry& entry, ValueInstanceId value) {
          return entry.child < value;
        });
    if (it != childOwners.end() && it->child == aggregateRegistry[i].value)
      owner[i] = it->ownerIndex;
  }
  enum class VisitState : std::uint8_t { unvisited, visiting, done };
  std::vector<VisitState> state(recordCount, VisitState::unvisited);
  std::vector<std::size_t> path;
  for (std::size_t start = 0; start < recordCount; ++start) {
    if (state[start] != VisitState::unvisited)
      continue;
    std::size_t current = start;
    while (current != noOwner && state[current] == VisitState::unvisited) {
      state[current] = VisitState::visiting;
      path.push_back(current);
      current = owner[current];
    }
    if (current != noOwner && state[current] == VisitState::visiting)
      return false; // functional graph re-entered its live path: a cycle
    for (const std::size_t node : path)
      state[node] = VisitState::done;
    path.clear();
  }
  return true;
}

// Semantic child lookup: resolve the Field(parentV, FieldId) carrier.
// Unknown parent, wrong-owner FieldId, and bogus ordinal all fail
// closed. This is the identity seam consumed by field Read (Phase 3C):
// a read never mints, moves, or retires anything through this query.
[[nodiscard]] constexpr const AggregateValueRecord*
findAggregateRecord(
    std::span<const AggregateValueRecord> aggregateRegistry,
    ValueInstanceId parent, std::uint64_t* examined = nullptr) {
  for (const auto& record : aggregateRegistry) {
    if (examined != nullptr)
      ++*examined;
    if (record.value == parent)
      return &record;
  }
  return nullptr;
}

// Semantic type coherence of the graph (distinct from identity/
// topology well-formedness above). This validator judges only what the
// graph itself can prove; source declaration authority stays at the
// Source boundary:
//   - every aggregate record root type is nominal;
//   - every nominal-typed child IS an aggregate value: a record for
//     child.value must exist, and its type must equal the carrier's
//     declared type;
//   - no builtin-typed child may masquerade as an aggregate record
//     parent.
//
// F7-3I1: the reference resolved each child value with a LINEAR scan
// (findAggregateRecord) returning the FIRST record in input order
// carrying the queried identity. On malformed spans with duplicate
// parent identities that first-match choice is observable, and this
// validator is independently callable on such spans (no external
// well-formedness precondition). The local index below preserves the
// behavior exactly: entries are sorted by (parent identity, original
// input index), so the first entry of an equal-identity range is the
// smallest original input index -- the same record the linear scan
// returned. Index build O(M log M), lookups O(E log M).
[[nodiscard]] constexpr bool
isAggregateRegistryTypeCoherent(
    std::span<const AggregateValueRecord> aggregateRegistry) {
  struct ParentIndexEntry {
    ValueInstanceId parent;
    std::size_t inputIndex;
  };
  std::vector<ParentIndexEntry> index;
  index.reserve(aggregateRegistry.size());
  for (std::size_t i = 0; i < aggregateRegistry.size(); ++i)
    index.push_back(ParentIndexEntry{aggregateRegistry[i].value, i});
  std::sort(index.begin(), index.end(),
            [](const ParentIndexEntry& a, const ParentIndexEntry& b) {
              if (a.parent != b.parent)
                return a.parent < b.parent;
              return a.inputIndex < b.inputIndex;
            });
  const auto findFirstByParent =
      [&index, &aggregateRegistry](ValueInstanceId parent)
      -> const AggregateValueRecord* {
    const auto it = std::lower_bound(
        index.begin(), index.end(), parent,
        [](const ParentIndexEntry& entry, ValueInstanceId value) {
          return entry.parent < value;
        });
    if (it == index.end() || it->parent != parent)
      return nullptr;
    return &aggregateRegistry[it->inputIndex];
  };
  for (const auto& record : aggregateRegistry) {
    if (!record.type.asNominal().has_value())
      return false; // aggregate record root type must be nominal
    for (const auto& child : record.children) {
      const auto* childRecord = findFirstByParent(child.value);
      if (child.type.asNominal().has_value()) {
        if (childRecord == nullptr)
          return false; // nominal child missing its aggregate record
        if (childRecord->type != child.type)
          return false; // nested declared type != nested record type
      } else if (childRecord != nullptr) {
        return false; // builtin child masquerading as aggregate parent
      }
    }
  }
  return true;
}

// F7-3I1: same predicate (cleanup child identities unique) as the
// reference pairwise scan, decided by sort + adjacent comparison of a
// scratch copy of the child identities. No input ordering assumed.
[[nodiscard]] constexpr bool
isAggregateChildCleanupRegistryWellFormed(
    std::span<const AggregateChildCleanupObligation> obligations) {
  std::vector<ValueInstanceId> children;
  children.reserve(obligations.size());
  for (const auto& obligation : obligations)
    children.push_back(obligation.child);
  std::sort(children.begin(), children.end());
  return std::adjacent_find(children.begin(), children.end()) ==
         children.end();
}

// ValueInstance <-> ValueRecord coherence (P4-D). This is
// semantic-STATE coherence -- distinct from source authority (the
// Source boundary separately proves the graph's types are the
// authoritative ones; two wrong statements agreeing is not authority).
//
// A RUNTIME-VALID aggregate state requires, for every aggregate record:
//   - exactly one ValueRecord for the parent value (existence, via the
//     reused uniqueness of isValueRegistryWellFormed), with
//     valueRecord.type == record.type;
//   - exactly one ValueRecord for every child value, with
//     valueRecord.type == child.type.
//
// Nested three-way agreement (carrier type / nested record type /
// ValueRecord type) follows transitively: carrier <-> nested record is
// isAggregateRegistryTypeCoherent; carrier <-> ValueRecord is this
// predicate. Storage is never consulted: type never derives from
// StorageObject, layout, or policy.
//
// Formation output is a PRE-PUBLICATION structural graph fragment and
// is NOT required to satisfy this predicate; the runtime operations
// (Copy / Move / cleanup retirement) require it.
// F7-3I1: the internal uniqueness gate (the reference re-ran the O(V^2)
// isValueRegistryWellFormed here) is established by this function itself
// as an equal-adjacent check on the sorted scratch identity index --
// exactly the same predicate, so malformed duplicate-value spans are
// still rejected before any lookup, with no reliance on any external
// caller having run QV3-01. Once uniqueness holds, each identity has at
// most one record, so the binary-search typeOf below returns the same
// record the reference linear first-match scan returned (first-match is
// unobservable under uniqueness; duplicate spans never reach the
// lookups). Index build O(V log V), lookups O((M + E) log V).
[[nodiscard]] constexpr bool
isAggregateValueRegistryCoherent(
    std::span<const ValueRecord> valueRegistry,
    std::span<const AggregateValueRecord> aggregateRegistry) {
  std::vector<const ValueRecord*> byIdentity;
  byIdentity.reserve(valueRegistry.size());
  for (const auto& record : valueRegistry)
    byIdentity.push_back(&record);
  std::sort(byIdentity.begin(), byIdentity.end(),
            [](const ValueRecord* a, const ValueRecord* b) {
              return a->value < b->value;
            });
  for (std::size_t i = 1; i < byIdentity.size(); ++i)
    if (byIdentity[i - 1]->value == byIdentity[i]->value)
      return false; // the internal value-identity uniqueness gate
  const auto typeOf = [&byIdentity](ValueInstanceId value)
      -> std::optional<SemanticType> {
    const auto it = std::lower_bound(
        byIdentity.begin(), byIdentity.end(), value,
        [](const ValueRecord* record, ValueInstanceId sought) {
          return record->value < sought;
        });
    if (it == byIdentity.end() || (*it)->value != value)
      return std::nullopt;
    return (*it)->type;
  };
  for (const auto& record : aggregateRegistry) {
    const auto parentType = typeOf(record.value);
    if (!parentType.has_value() || *parentType != record.type)
      return false;
    for (const auto& child : record.children) {
      const auto childType = typeOf(child.value);
      if (!childType.has_value() || *childType != child.type)
        return false;
    }
  }
  return true;
}

[[nodiscard]] constexpr std::optional<ValueInstanceId>
findAggregateChild(
    std::span<const AggregateValueRecord> aggregateRegistry,
    ValueInstanceId parent, FieldId field,
    std::uint64_t* examined = nullptr) {
  // F7-6R0: `examined` is an optional scan-volume sink (LS-009); the
  // parent-record scan increments it once per element inspected.
  const auto* record = findAggregateRecord(aggregateRegistry, parent, examined);
  if (record == nullptr)
    return std::nullopt;
  for (const auto& child : record->children)
    if (child.field == field)
      return child.value;
  return std::nullopt;
}

// ---------------------------------------------------------------------
// F7-3I3: shared ephemeral validation scratch (Option A of
// docs/DUALJ_F7_3_SHARED_VALIDATION_SCRATCH_RESEARCH.md).
//
// The bundle carries DERIVED ORDERING AND LOOKUP DATA ONLY -- sorted
// copies of identities, original input positions, and pointers into the
// immutable prospective snapshot. It never carries validity facts (no
// "parentsUnique"/"worldValid" flags): every validator below still
// computes its own predicate from this data. The scratch answers "where
// is data located?", never "is the world valid?".
//
// Construction is TOTAL over arbitrary (including malformed) spans: it
// fills and sorts vectors and never rejects. Lifetime is one
// prospective-world validation on the caller's stack; the pointed-to
// registries must outlive it (they do: the prospective views are
// constructed before and destroyed after validation).
//
// The standalone validators above remain the self-establishing
// fail-closed authorities for every other caller; these detail
// overloads exist for the QV-010 hot path where QV3-01..QV3-04 run
// together over the same immutable prospective world.
// ---------------------------------------------------------------------
namespace detail {

struct ValidationValueIndexEntry {
  ValueInstanceId id;
  const ValueRecord* record;
};

struct ValidationParentIndexEntry {
  ValueInstanceId parent;
  std::size_t inputIndex;
};

struct ValidationChildOwnerEntry {
  ValueInstanceId child;
  std::size_t ownerIndex;
};

struct AggregateValidationScratch {
  // Sorted by id. Serves QV3-01 (uniqueness) and QV3-04 (its own
  // internal uniqueness gate + typeOf lookups). No original-input
  // position: QV3-04 rejects duplicate identities before any lookup, so
  // equal-key tie order is unobservable.
  std::vector<ValidationValueIndexEntry> valueIndex;
  // Sorted by (parent, inputIndex). The secondary inputIndex order
  // preserves QV3-03's reference first-match semantics on malformed
  // duplicate-parent spans: lower_bound(parent) lands on the smallest
  // original input index, exactly the first record the old linear scan
  // returned. Serves QV3-02 parent uniqueness and QV3-03 lookups.
  std::vector<ValidationParentIndexEntry> parentIndex;
  // Sorted by child. Serves QV3-02's global single-owner rule and the
  // owner relation for acyclicity coloring. NOT a parent lookup; QV3-03
  // never reads it.
  std::vector<ValidationChildOwnerEntry> childOwnerIndex;
};

// Fills and sorts the three derived indexes. Never rejects: duplicates,
// cycles, missing records, and wrong types are all just data here;
// validity is decided exclusively by the validators.
[[nodiscard]] inline AggregateValidationScratch
buildAggregateValidationScratch(
    std::span<const ValueRecord> valueRegistry,
    std::span<const AggregateValueRecord> aggregateRegistry) {
  AggregateValidationScratch scratch;
  scratch.valueIndex.reserve(valueRegistry.size());
  for (const auto& record : valueRegistry)
    scratch.valueIndex.push_back(
        ValidationValueIndexEntry{record.value, &record});
  std::sort(scratch.valueIndex.begin(), scratch.valueIndex.end(),
            [](const ValidationValueIndexEntry& a,
               const ValidationValueIndexEntry& b) {
              return a.id < b.id;
            });
  scratch.parentIndex.reserve(aggregateRegistry.size());
  std::size_t childEntryCount = 0;
  for (std::size_t i = 0; i < aggregateRegistry.size(); ++i) {
    scratch.parentIndex.push_back(
        ValidationParentIndexEntry{aggregateRegistry[i].value, i});
    childEntryCount += aggregateRegistry[i].children.size();
  }
  std::sort(scratch.parentIndex.begin(), scratch.parentIndex.end(),
            [](const ValidationParentIndexEntry& a,
               const ValidationParentIndexEntry& b) {
              if (a.parent != b.parent)
                return a.parent < b.parent;
              return a.inputIndex < b.inputIndex;
            });
  scratch.childOwnerIndex.reserve(childEntryCount);
  for (std::size_t i = 0; i < aggregateRegistry.size(); ++i)
    for (const auto& child : aggregateRegistry[i].children)
      scratch.childOwnerIndex.push_back(
          ValidationChildOwnerEntry{child.value, i});
  std::sort(scratch.childOwnerIndex.begin(), scratch.childOwnerIndex.end(),
            [](const ValidationChildOwnerEntry& a,
               const ValidationChildOwnerEntry& b) {
              return a.child < b.child;
            });
  return scratch;
}

// QV3-01 over shared scratch: value-identity uniqueness as an
// equal-adjacent scan of the sorted value index. The scan IS the
// predicate; the scratch carries no uniqueness claim.
[[nodiscard]] inline bool
isValueRegistryWellFormed(const AggregateValidationScratch& scratch) {
  const auto& index = scratch.valueIndex;
  for (std::size_t i = 1; i < index.size(); ++i)
    if (index[i - 1].id == index[i].id)
      return false;
  return true;
}

// QV3-02 over shared scratch: the same four conjuncts in the same
// logical order as the standalone validator, reading derived indexes
// instead of rebuilding them. QV3-02 establishes its own parent
// uniqueness (conjunct 1) and child single-ownership (conjunct 3)
// before its acyclicity reasoning (conjunct 4) relies on them -- no
// externally proven property is consumed.
[[nodiscard]] inline bool
isAggregateRegistryWellFormed(
    std::span<const AggregateValueRecord> aggregateRegistry,
    const AggregateValidationScratch& scratch) {
  const std::size_t recordCount = aggregateRegistry.size();

  // Conjunct 1 (parent values unique): equal parents are adjacent in
  // the (parent, inputIndex)-sorted index regardless of tie order.
  const auto& parents = scratch.parentIndex;
  for (std::size_t i = 1; i < parents.size(); ++i)
    if (parents[i - 1].parent == parents[i].parent)
      return false;

  // Conjunct 2 (per-record rules, unchanged): child value != own
  // parent, FieldIds unique inside one record, child values unique
  // inside one record.
  for (const auto& record : aggregateRegistry) {
    for (std::size_t c = 0; c < record.children.size(); ++c) {
      if (record.children[c].value == record.value)
        return false;
      for (std::size_t d = c + 1; d < record.children.size(); ++d)
        if (record.children[c].field == record.children[d].field ||
            record.children[c].value == record.children[d].value)
          return false;
    }
  }

  // Conjunct 3 (single owner): all E child identities pairwise
  // distinct, as equal-adjacent pairs in the sorted child-owner index.
  const auto& childOwners = scratch.childOwnerIndex;
  for (std::size_t i = 1; i < childOwners.size(); ++i)
    if (childOwners[i - 1].child == childOwners[i].child)
      return false; // a child value has exactly one owner

  // Conjunct 4 (acyclicity): identical to the standalone algorithm --
  // build the owner relation from the (now unique) child identities and
  // run iterative three-state coloring over the functional graph.
  constexpr std::size_t noOwner = ~std::size_t(0);
  std::vector<std::size_t> owner(recordCount, noOwner);
  for (std::size_t i = 0; i < recordCount; ++i) {
    const auto it = std::lower_bound(
        childOwners.begin(), childOwners.end(), aggregateRegistry[i].value,
        [](const ValidationChildOwnerEntry& entry, ValueInstanceId value) {
          return entry.child < value;
        });
    if (it != childOwners.end() && it->child == aggregateRegistry[i].value)
      owner[i] = it->ownerIndex;
  }
  enum class VisitState : std::uint8_t { unvisited, visiting, done };
  std::vector<VisitState> state(recordCount, VisitState::unvisited);
  std::vector<std::size_t> path;
  for (std::size_t start = 0; start < recordCount; ++start) {
    if (state[start] != VisitState::unvisited)
      continue;
    std::size_t current = start;
    while (current != noOwner && state[current] == VisitState::unvisited) {
      state[current] = VisitState::visiting;
      path.push_back(current);
      current = owner[current];
    }
    if (current != noOwner && state[current] == VisitState::visiting)
      return false; // functional graph re-entered its live path: a cycle
    for (const std::size_t node : path)
      state[node] = VisitState::done;
    path.clear();
  }
  return true;
}

// QV3-03 over shared scratch: lower_bound(parent) on the
// (parent, inputIndex)-sorted index returns the smallest original input
// index among equal parents -- the exact record the reference linear
// first-match scan returns on malformed duplicate-parent spans. No
// external well-formedness precondition: the index is total and both
// duplicates are present in it.
[[nodiscard]] inline bool
isAggregateRegistryTypeCoherent(
    std::span<const AggregateValueRecord> aggregateRegistry,
    const AggregateValidationScratch& scratch) {
  const auto& index = scratch.parentIndex;
  const auto findFirstByParent =
      [&index, &aggregateRegistry](ValueInstanceId parent)
      -> const AggregateValueRecord* {
    const auto it = std::lower_bound(
        index.begin(), index.end(), parent,
        [](const ValidationParentIndexEntry& entry, ValueInstanceId value) {
          return entry.parent < value;
        });
    if (it == index.end() || it->parent != parent)
      return nullptr;
    return &aggregateRegistry[it->inputIndex];
  };
  for (const auto& record : aggregateRegistry) {
    if (!record.type.asNominal().has_value())
      return false; // aggregate record root type must be nominal
    for (const auto& child : record.children) {
      const auto* childRecord = findFirstByParent(child.value);
      if (child.type.asNominal().has_value()) {
        if (childRecord == nullptr)
          return false; // nominal child missing its aggregate record
        if (childRecord->type != child.type)
          return false; // nested declared type != nested record type
      } else if (childRecord != nullptr) {
        return false; // builtin child masquerading as aggregate parent
      }
    }
  }
  return true;
}

// QV3-04 over shared scratch: the internal value-identity uniqueness
// gate is still evaluated HERE, by QV3-04 itself, before any lookup --
// no reliance on an earlier QV3-01 pass. After the gate each identity
// is unique, so binary search returns the same record the reference
// linear first-match scan returned.
[[nodiscard]] inline bool
isAggregateValueRegistryCoherent(
    std::span<const AggregateValueRecord> aggregateRegistry,
    const AggregateValidationScratch& scratch) {
  const auto& byIdentity = scratch.valueIndex;
  for (std::size_t i = 1; i < byIdentity.size(); ++i)
    if (byIdentity[i - 1].id == byIdentity[i].id)
      return false; // the internal value-identity uniqueness gate
  const auto typeOf = [&byIdentity](ValueInstanceId value)
      -> std::optional<SemanticType> {
    const auto it = std::lower_bound(
        byIdentity.begin(), byIdentity.end(), value,
        [](const ValidationValueIndexEntry& entry, ValueInstanceId sought) {
          return entry.id < sought;
        });
    if (it == byIdentity.end() || it->id != value)
      return std::nullopt;
    return it->record->type;
  };
  for (const auto& record : aggregateRegistry) {
    const auto parentType = typeOf(record.value);
    if (!parentType.has_value() || *parentType != record.type)
      return false;
    for (const auto& child : record.children) {
      const auto childType = typeOf(child.value);
      if (!childType.has_value() || *childType != child.type)
        return false;
    }
  }
  return true;
}

} // namespace detail

// ---------------------------------------------------------------------
// L0 pure kernels over prevalidated evidence. NOT a production
// authority boundary: schema and TypeSemantics enter as trusted
// evidence (schema span; semanticsOf resolver applied to the type
// stored in the graph). The Source production boundary derives both
// from the authoritative type context before calling these.
// ---------------------------------------------------------------------
namespace detail {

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
// This is a RUNTIME operation: the source state must be
// ValueRecord-coherent (isAggregateValueRegistryCoherent), and the
// result emits one ValueRecord delta per fresh identity
// (createdValues), exactly matching the existing Copy kernel law
// (copyAssignIntoUninitialized's createdValue) -- ValueRecord
// publication accompanies value creation. The aggregate's TypeSemantics
// are obtained by applying the trusted semanticsOf resolver to the type
// stored in the source record -- semantics is a function OF the type
// authority, never a detached second assertion. Move aggregate ->
// nullopt. Every minted identity is checked fresh against the existing
// graph, the value registry, and the already-minted set. The source
// graph is untouched; no identity is shared between source and copy.
struct AggregateCopyResult {
  std::vector<AggregateValueRecord> records; // fresh parent first
  std::vector<ValueRecord> createdValues;    // one per fresh identity
  std::vector<AggregateChildCleanupObligation> childObligations;
};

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
copyAggregateSubtree(std::span<const ValueRecord> valueRegistry,
                     std::span<const AggregateValueRecord> registry,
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
    // between the derived aggregate mode and a child fails closed.
    if (child.semantics.assignmentMode != AssignmentMode::Copy)
      return false;

    const ValueInstanceId freshChild = mintFreshValue();
    if (!isFreshInAggregateGraph(registry, freshChild) ||
        !isFreshValueInstanceId(valueRegistry, freshChild))
      return false;
    bool alreadyMinted = false;
    for (const auto& value : minted)
      if (value == freshChild)
        alreadyMinted = true;
    if (alreadyMinted)
      return false;
    minted.push_back(freshChild);

    if (child.type.asNominal().has_value()) {
      // A nominal child is itself an aggregate value: type coherence
      // (required by the caller of this helper) guarantees its record
      // exists with a matching type; the copy recurses.
      if (!copyAggregateSubtree(valueRegistry, registry, child.value,
                                freshChild, mintFreshValue, minted,
                                result))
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

template <typename SemanticsOf, typename MintFreshValue>
[[nodiscard]] inline std::optional<AggregateCopyResult>
copyAggregateValueAfterRegistryValidation(
    std::span<const ValueRecord> valueRegistry,
    std::span<const AggregateValueRecord> aggregateRegistry,
    SemanticsOf&& semanticsOf, ValueInstanceId sourceParent,
    ValueInstanceId freshParent, MintFreshValue&& mintFreshValue) {
  // F7-8R2 private consumer seam.  This is only the post-validation Copy
  // body; the public source API never calls it without an unforgeable private
  // Frame permit.  Fresh-ID, recursive shape, child ordering, carrier
  // creation, cleanup and storage semantics are exactly the frozen body.
  const auto* sourceRecord =
      findAggregateRecord(aggregateRegistry, sourceParent);
  if (sourceRecord == nullptr)
    return std::nullopt;

  const auto aggregateSemantics = semanticsOf(sourceRecord->type);
  if (!aggregateSemantics.has_value() ||
      aggregateSemantics->assignmentMode != AssignmentMode::Copy)
    return std::nullopt;

  if (!isFreshInAggregateGraph(aggregateRegistry, freshParent) ||
      !isFreshValueInstanceId(valueRegistry, freshParent))
    return std::nullopt;

  AggregateCopyResult result{};
  std::vector<ValueInstanceId> minted{freshParent};
  {
    tool::PerfDetail::Timer copySubtreeTimer(tool::PerfDetail::aggCopySubtreeNs);
    if (!copyAggregateSubtree(valueRegistry, aggregateRegistry,
                              sourceParent, freshParent, mintFreshValue,
                              minted, result))
      return std::nullopt;
  }

  // Fresh parent first (it is pushed last by the post-order recursion;
  // rotate it to the front for a canonical result shape).
  if (result.records.size() > 1) {
    AggregateValueRecord parent = std::move(result.records.back());
    result.records.pop_back();
    result.records.insert(result.records.begin(), std::move(parent));
  }

  // Publish one ValueRecord delta per fresh identity, types taken from the
  // already-proven graph carriers.  A nested identity is emitted once even
  // though it appears both as a child and as its own aggregate parent.
  std::vector<ValueInstanceId> emitted;
  const auto emitValueRecord =
      [&result, &emitted](ValueInstanceId value, SemanticType type) {
        for (const auto& existing : emitted)
          if (existing == value)
            return;
        emitted.push_back(value);
        result.createdValues.push_back(
            ValueRecord{value, type, std::nullopt});
      };
  for (const auto& record : result.records) {
    emitValueRecord(record.value, record.type);
    for (const auto& child : record.children)
      emitValueRecord(child.value, child.type);
  }
  return result;
}

inline void recordAggregateCopyQuery(
    std::span<const ValueRecord> valueRegistry,
    std::span<const AggregateValueRecord> aggregateRegistry) {
  if (!tool::PerfDetail::enabled())
    return;
  std::uint64_t childEdges = 0;
  for (const auto& record : aggregateRegistry)
    childEdges += record.children.size();
  ++tool::PerfDetail::qv011Calls;
  if (tool::PerfDetail::qv011AssignmentScopeDepth != 0)
    ++tool::PerfDetail::qv011AssignmentCalls;
  else
    ++tool::PerfDetail::qv011OtherCalls;
  ++tool::PerfDetail::qv011OriginCalls[
      tool::PerfDetail::qv011OriginIndex()];
  tool::PerfDetail::qv011ValueRecords += valueRegistry.size();
  tool::PerfDetail::qv011AggregateRecords += aggregateRegistry.size();
  tool::PerfDetail::qv011ChildEdges += childEdges;
  tool::PerfDetail::qv011MaxValueRecords = std::max(
      tool::PerfDetail::qv011MaxValueRecords,
      static_cast<std::uint64_t>(valueRegistry.size()));
  tool::PerfDetail::qv011MaxAggregateRecords = std::max(
      tool::PerfDetail::qv011MaxAggregateRecords,
      static_cast<std::uint64_t>(aggregateRegistry.size()));
  tool::PerfDetail::qv011MaxChildEdges =
      std::max(tool::PerfDetail::qv011MaxChildEdges, childEdges);
}

template <typename SemanticsOf, typename MintFreshValue>
[[nodiscard]] inline std::optional<AggregateCopyResult>
copyAggregateValueKnownValid(
    std::span<const ValueRecord> valueRegistry,
    std::span<const AggregateValueRecord> aggregateRegistry,
    SemanticsOf&& semanticsOf, ValueInstanceId sourceParent,
    ValueInstanceId freshParent, MintFreshValue&& mintFreshValue) {
  recordAggregateCopyQuery(valueRegistry, aggregateRegistry);
  return copyAggregateValueAfterRegistryValidation(
      valueRegistry, aggregateRegistry,
      std::forward<SemanticsOf>(semanticsOf), sourceParent, freshParent,
      std::forward<MintFreshValue>(mintFreshValue));
}

template <typename SemanticsOf, typename MintFreshValue>
[[nodiscard]] inline std::optional<AggregateCopyResult>
copyAggregateValue(std::span<const ValueRecord> valueRegistry,
                   std::span<const AggregateValueRecord> aggregateRegistry,
                   SemanticsOf&& semanticsOf,
                   ValueInstanceId sourceParent,
                   ValueInstanceId freshParent,
                   MintFreshValue&& mintFreshValue) {
  // F7-6R0/F7-8R2: public/standalone callers retain the complete topology ->
  // type -> value chain in its frozen short-circuit order.
  recordAggregateCopyQuery(valueRegistry, aggregateRegistry);
  {
    tool::PerfDetail::Timer copyValidationTimer(
        tool::PerfDetail::aggCopyValidationNs);
    auto& topologyLane = tool::PerfDetail::qv011AssignmentScopeDepth != 0
                             ? tool::PerfDetail::qv011AssignmentTopologyNs
                             : tool::PerfDetail::qv011OtherTopologyNs;
    auto& typeLane =
        tool::PerfDetail::qv011AssignmentScopeDepth != 0
            ? tool::PerfDetail::qv011AssignmentTypeCoherenceNs
            : tool::PerfDetail::qv011OtherTypeCoherenceNs;
    auto& valueLane =
        tool::PerfDetail::qv011AssignmentScopeDepth != 0
            ? tool::PerfDetail::qv011AssignmentValueCoherenceNs
            : tool::PerfDetail::qv011OtherValueCoherenceNs;
    bool valid = tool::PerfDetail::timeBoolPair(
        tool::PerfDetail::qv011TopologyNs, topologyLane,
        tool::PerfDetail::qv011OriginTopologyNs[
            tool::PerfDetail::qv011OriginIndex()],
        [&] { return isAggregateRegistryWellFormed(aggregateRegistry); });
    if (valid)
      valid = tool::PerfDetail::timeBoolPair(
          tool::PerfDetail::qv011TypeCoherenceNs, typeLane,
          tool::PerfDetail::qv011OriginTypeNs[
              tool::PerfDetail::qv011OriginIndex()], [&] {
            return isAggregateRegistryTypeCoherent(aggregateRegistry);
          });
    if (valid)
      valid = tool::PerfDetail::timeBoolPair(
          tool::PerfDetail::qv011ValueCoherenceNs, valueLane,
          tool::PerfDetail::qv011OriginValueNs[
              tool::PerfDetail::qv011OriginIndex()], [&] {
            return isAggregateValueRegistryCoherent(valueRegistry,
                                                     aggregateRegistry);
          });
    if (!valid)
      return std::nullopt;
  }
  return copyAggregateValueAfterRegistryValidation(
      valueRegistry, aggregateRegistry,
      std::forward<SemanticsOf>(semanticsOf), sourceParent, freshParent,
      std::forward<MintFreshValue>(mintFreshValue));
}

// Whole aggregate Move: SAME parent value, SAME children, SAME graph;
// only the external owner carrier of the parent changes. The binding
// transition mirrors moveBindingIdentityIntoUninitialized exactly, but
// is gated on the TypeSemantics derived by applying the trusted
// resolver to the aggregate record's type (the existing kernel is
// builtin-only via intrinsicTypeSemantics). The binding's declared type
// must equal the aggregate record's type. The graph is untouched and
// child obligations -- anchored to the unchanged parent value identity
// -- require no action at all.
struct AggregateMoveResult {
  BindingFact source;
  BindingFact destination;
  ValueInstanceId movedValue;
  UninitializedDiagnosticFact sourceDiagnostic;
  std::optional<CleanupObligation> transferredExternalCleanup;

  friend bool operator==(const AggregateMoveResult&,
                         const AggregateMoveResult&) = default;
};

template <typename SemanticsOf>
[[nodiscard]] inline std::optional<AggregateMoveResult>
moveAggregateValue(
    std::span<const ValueRecord> valueRegistry,
    std::span<const CleanupObligation> cleanupRegistry,
    std::span<const AggregateValueRecord> aggregateRegistry,
    const BindingFact& source, const BindingFact& destination,
    SemanticsOf&& semanticsOf) {
  if (!isValueRegistryWellFormed(valueRegistry) ||
      !isCleanupRegistryWellFormed(cleanupRegistry) ||
      !isAggregateRegistryWellFormed(aggregateRegistry) ||
      !isAggregateRegistryTypeCoherent(aggregateRegistry) ||
      !isAggregateValueRegistryCoherent(valueRegistry,
                                        aggregateRegistry))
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

  // The moved value must be a formed aggregate value whose record type
  // equals the binding's declared type.
  const auto* aggregateRecord =
      findAggregateRecord(aggregateRegistry, *sourceValue);
  if (aggregateRecord == nullptr)
    return std::nullopt;
  if (aggregateRecord->type != source.type)
    return std::nullopt;

  const auto aggregateSemantics = semanticsOf(aggregateRecord->type);
  if (!aggregateSemantics.has_value() ||
      aggregateSemantics->assignmentMode != AssignmentMode::Move)
    return std::nullopt;

  // External carrier transfer iff the aggregate requires cleanup; a
  // no-cleanup aggregate must have no external obligation.
  std::optional<CleanupObligation> transferred;
  if (aggregateSemantics->requiresCleanup) {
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
// (iff the authoritatively derived TypeSemantics requires cleanup) and
// every descendant child obligation are discharged exactly once. An
// already-inactive child obligation is a double-cleanup witness and
// fails closed; a missing expected obligation or an unexpected (fake)
// obligation also fails closed.
struct AggregateCleanupRetirement {
  std::optional<CleanupObligation> retiredExternalCleanup;
  std::vector<AggregateChildCleanupObligation> retiredChildObligations;
};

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

template <typename SemanticsOf>
[[nodiscard]] inline std::optional<AggregateCleanupRetirement>
retireAggregateCleanup(
    std::span<const ValueRecord> valueRegistry,
    std::span<const CleanupObligation> cleanupRegistry,
    std::span<const AggregateChildCleanupObligation> childObligations,
    std::span<const AggregateValueRecord> aggregateRegistry,
    ValueInstanceId parent, BindingId carrier,
    SemanticsOf&& semanticsOf) {
  if (!isCleanupRegistryWellFormed(cleanupRegistry) ||
      !isAggregateChildCleanupRegistryWellFormed(childObligations) ||
      !isAggregateRegistryWellFormed(aggregateRegistry) ||
      !isAggregateRegistryTypeCoherent(aggregateRegistry) ||
      !isAggregateValueRegistryCoherent(valueRegistry,
                                        aggregateRegistry))
    return std::nullopt;

  const auto* record = findAggregateRecord(aggregateRegistry, parent);
  if (record == nullptr)
    return std::nullopt;

  const auto aggregateSemantics = semanticsOf(record->type);
  if (!aggregateSemantics.has_value())
    return std::nullopt;

  AggregateCleanupRetirement result{};
  if (aggregateSemantics->requiresCleanup) {
    result.retiredExternalCleanup = retireActiveCleanupForOverwrite(
        cleanupRegistry, parent, carrier);
    if (!result.retiredExternalCleanup.has_value())
      return std::nullopt;
  } else {
    for (const auto& obligation : cleanupRegistry)
      if (obligation.value == parent)
        return std::nullopt; // fake external obligation
  }

  if (!retireAggregateSubtree(aggregateRegistry, childObligations,
                              parent, result))
    return std::nullopt;
  return result;
}

} // namespace detail

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_AGGREGATEVALUESEMANTICS_H
