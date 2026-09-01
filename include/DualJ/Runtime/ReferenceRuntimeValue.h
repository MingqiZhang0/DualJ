#ifndef DUALJ_RUNTIME_REFERENCERUNTIMEVALUE_H
#define DUALJ_RUNTIME_REFERENCERUNTIMEVALUE_H

#include "DualJ/Semantics/SemanticTypes.h"
#include "DualJ/Semantics/TypeObservation.h"
#include "DualJ/Runtime/ExactAlgebraicValue.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <variant>
#include <vector>

namespace dualj::runtime {

// ---------------------------------------------------------------------
// Step 240-B runtime value model.
//
// The reference executor realizes the frozen DualJ value ontology:
//
//   RuntimePayload            -- the concrete, host-independent logical
//                                payload of one value (inline scalars, or
//                                an aggregate tree of child values).
//   RuntimeValueInstance      -- one payload bound to one executor-local
//                                RuntimeValueInstanceId (concrete value
//                                identity; minted fresh per execution).
//   RuntimeStorageObject /    -- NOT represented here: no storage object
//   carrier                     exists for the Step-240 subset. Carriers
//                                are runtime SLOTS (ReferenceExecutionContext)
//                                whose authority moves independently of the
//                                value identity (SAME-V semantics).
//
// Copy semantics: a Copy of a value mints a FRESH identity (fresh payload
// for scalars; recursively fresh identities for aggregates). Move/Consume
// transfer: the SAME identity, a different carrier -- implemented by the
// executor slots, never by this store.
//
// RM-R2 live-store reclamation: the store holds CURRENTLY ADDRESSABLE
// live RuntimeValueInstances plus narrowly bounded unpublished
// transaction state -- NOT the execution-wide mint history. Identities
// are still minted monotonically and are never reused (nextId_ never
// moves backwards), payloads are never mutated, and aggregates are
// shared-const exclusive trees. A dead value's production entry is
// erased through the retirement authority below; the historical fact
// that an id once existed requires no retained store node. This is a
// reference engine: no layout, no ABI, no allocation strategy is frozen
// here.
// ---------------------------------------------------------------------

struct RuntimeValueInstanceIdTag;
using RuntimeValueInstanceId = semantics::StrongId<RuntimeValueInstanceIdTag>;

// The supported Step-240 scalar payload universe.
enum class RuntimeScalarKind : std::uint8_t {
  Int64,
  Float64,
  Bool,
  // Approximation Gate (0.0.2): IEEE-754 binary32 scalar. Ordinary Copy
  // scalar, same identity/store architecture as Float64.
  Float32,
};

struct RuntimeScalarPayload {
  RuntimeScalarKind kind = RuntimeScalarKind::Int64;
  std::int64_t int64Value = 0;
  double float64Value = 0.0;
  float float32Value = 0.0f;
  bool boolValue = false;

  [[nodiscard]] static constexpr RuntimeScalarPayload int64(std::int64_t value) {
    return {RuntimeScalarKind::Int64, value, 0.0, 0.0f, false};
  }
  [[nodiscard]] static constexpr RuntimeScalarPayload float64(double value) {
    return {RuntimeScalarKind::Float64, 0, value, 0.0f, false};
  }
  [[nodiscard]] static constexpr RuntimeScalarPayload float32(float value) {
    return {RuntimeScalarKind::Float32, 0, 0.0, value, false};
  }
  [[nodiscard]] static constexpr RuntimeScalarPayload boolean(bool value) {
    return {RuntimeScalarKind::Bool, 0, 0.0, 0.0f, value};
  }

  friend constexpr bool operator==(const RuntimeScalarPayload &,
                                   const RuntimeScalarPayload &) = default;
};

// One aggregate (nominal struct) runtime value: the nominal semantic type
// plus its child values in DENSE prepared-struct field order. Child
// identities are unique and owned exactly once by this aggregate; field
// projection uses prepared field slot indices, never offsets or layout.
struct RuntimeAggregateValue {
  semantics::SemanticType type;
  std::vector<RuntimeValueInstanceId> children;
};

// One String v0 runtime value: the exact decoded UTF-8 payload bytes,
// owned by the runtime store. String values live in the SAME identity
// and storage architecture as every other runtime value (one
// RuntimeValueInstanceId space, one store) - there is no second
// identity system. The bytes are immutable; no runtime operation
// mutates them.
struct RuntimeStringPayload {
  std::string bytes;
};

// Exact real runtime payload (N1.3): the DualJ-owned ABSTRACT carrier
// for exact Rational/Irrational runtime values. The concrete payload
// (ExactAlgebraicPayload, FLINT-backed) lives in the optional exact
// backend; this base is backend-agnostic, so the store and the default
// (backend-OFF) build never see FLINT/GMP/MPFR.
//
// ONE carrier backs BOTH semantic classes: the payload is just an exact
// number; the committed semantic class (Rational or Irrational) lives in
// the StoredValue's SemanticType, established BEFORE the ValueInstance
// is published and immutable afterwards. The payload NEVER mints a
// semantic type.
class RuntimeExactRealPayload {
public:
  virtual ~RuntimeExactRealPayload() = default;

  // A RECORD of the already-validated classification decision that was
  // committed when this payload was constructed — never a live tag that
  // re-decides or creates mathematical truth, and never a third
  // semantic branch (NonReal payloads are rejected at mint time).
  [[nodiscard]] virtual ExactRealClassification classification() const = 0;

  // Backend-owned exact read access for executor arithmetic and
  // classification. Returns the immutable exact value; the generic
  // runtime never sees the backend's own types (no FLINT crosses this
  // interface).
  [[nodiscard]] virtual const ExactAlgebraicValue &exactValue() const = 0;
};

// The per-execution concrete value store. The only authority that mints
// RuntimeValueInstanceIds. Deterministic: identities are minted in
// evaluation order, so a deterministic execution yields deterministic
// numbering (numbering itself is NOT observable DualJ semantics).
struct ExactValueConstructionResult;
struct ExactForkCommitResult;

struct RuntimeTypeInfoPayload {
  semantics::ObservedType observed;
};

// RM-R2 production ownership state of one live store entry. This is the
// smallest production encoding of the RM-R1-proven lifetime transitions:
// every entry is either unpublished transaction state, rooted by exactly
// one carrier (Evaluator/Slot/Staging), or exclusively owned by one
// aggregate parent edge. Borrows and cleanup duties are NOT ownership and
// are tracked elsewhere (shadow verification / cleanup ledger); they never
// appear here. AggregateChild entries are retired only through their
// parent's recursive retirement.
enum class RuntimeValueOwnershipKind : std::uint8_t {
  Unpublished,
  Evaluator,
  Slot,
  Staging,
  AggregateChild,
};

// TEST/RESEARCH-ONLY population observation. These counters describe the
// physical contents of RuntimeValueStore; they are never semantic
// authority. Post-RM-R2 the store holds live addressable entries plus
// bounded unpublished transaction state, so retainedStoreEntries tracks
// the live working set while totalMintedIdentities keeps growing
// monotonically with execution history.
struct RuntimeValueStorePopulation {
  std::uint64_t totalMintedIdentities = 0;
  std::size_t retainedStoreEntries = 0;
  std::size_t highWaterRetainedStoreEntries = 0;
  std::size_t retainedScalarEntries = 0;
  std::size_t retainedAggregateEntries = 0;
  std::size_t retainedStringEntries = 0;
  std::size_t retainedTypeInfoEntries = 0;
  std::size_t retainedExactRealEntries = 0;
  std::size_t aggregateChildEdges = 0;
};

enum class RuntimeStoredValueKind : std::uint8_t {
  Scalar,
  Aggregate,
  String,
  TypeInfo,
  ExactReal,
};

// RESEARCH-ONLY mint observation seam. The store remains the sole minting
// authority and this observer cannot affect lookup, payload, identity, or
// retention. It is absent in default execution. RM-R1 uses it to place every
// successful mint into shadow MintedUnpublished state before the executor
// publishes an owning carrier or an aggregate edge.
class RuntimeValueStoreResearchObserver {
public:
  virtual ~RuntimeValueStoreResearchObserver() = default;
  virtual void valueMinted(
      RuntimeValueInstanceId value, RuntimeStoredValueKind kind,
      std::span<const RuntimeValueInstanceId> aggregateChildren) = 0;
};

class RuntimeValueStore {
public:
  RuntimeValueStore() = default;

  RuntimeValueStore(const RuntimeValueStore &) = delete;
  RuntimeValueStore &operator=(const RuntimeValueStore &) = delete;

  void setResearchObserver(RuntimeValueStoreResearchObserver *observer) {
    researchObserver_ = observer;
  }

  [[nodiscard]] RuntimeValueInstanceId
  mintScalar(semantics::SemanticType type, RuntimeScalarPayload payload);

  // RM-R2 exclusive-tree enforcement at the live-store mutation boundary.
  // A parent may adopt a child only if the child exists, is not the
  // parent itself, occurs exactly once in the child list, has no existing
  // aggregate parent, and is currently transferable (Unpublished or
  // Evaluation-owned). Because the parent identity is freshly minted,
  // these facts also exclude cycles. Any violation fails closed with
  // std::nullopt and mutates nothing; successful adoption atomically
  // re-roots every child as AggregateChild of the new parent.
  [[nodiscard]] std::optional<RuntimeValueInstanceId>
  mintAggregate(semantics::SemanticType type,
                std::vector<RuntimeValueInstanceId> children);

  // String v0: mints a fresh owned String value carrying the exact
  // decoded UTF-8 bytes. Fresh identity per mint - no interning.
  [[nodiscard]] RuntimeValueInstanceId
  mintString(semantics::SemanticType type, std::string bytes);

  // Gate G: compiler-owned immutable TypeInfo descriptor. The observed
  // binding remains untouched; this mints only the result of x.type().
  [[nodiscard]] RuntimeValueInstanceId
  mintTypeInfo(semantics::ObservedType observed);

  [[nodiscard]] bool contains(RuntimeValueInstanceId value) const;

  // Returns nullptr when the value is unknown or is not a scalar.
  [[nodiscard]] const RuntimeScalarPayload *
  scalar(RuntimeValueInstanceId value) const;

  // Returns nullptr when the value is unknown or is not an aggregate.
  [[nodiscard]] const RuntimeAggregateValue *
  aggregate(RuntimeValueInstanceId value) const;

  // Returns nullptr when the value is unknown or is not a String.
  [[nodiscard]] const RuntimeStringPayload *
  string(RuntimeValueInstanceId value) const;

  [[nodiscard]] const RuntimeTypeInfoPayload *
  typeInfo(RuntimeValueInstanceId value) const;

  // Returns nullptr when the value is unknown or is not an exact real.
  [[nodiscard]] const RuntimeExactRealPayload *
  exactReal(RuntimeValueInstanceId value) const;

  // -----------------------------------------------------------------
  // RM-R2 production retirement authority. ALL production store deletion
  // passes through retireOwnedTree / rollbackUnpublishedAfter; no caller
  // erases values_ directly. Both fail closed.
  //
  // Ownership publication/transfer mirrors the RM-R1-proven carrier
  // transitions on the production entry: a value is published from
  // Unpublished to exactly one carrier root and transferred atomically
  // between carriers (a Move is an ownership transfer, never death +
  // resurrection -- store membership is uninterrupted).
  [[nodiscard]] bool transitionOwnership(RuntimeValueInstanceId value,
                                         RuntimeValueOwnershipKind from,
                                         RuntimeValueOwnershipKind to);

  // Retires a dead live value whose last strong carrier root has ended:
  // validates the entry exists (unknown/already-retired fails closed on
  // double retirement), validates the expected carrier ownership, then
  // recursively retires the exclusive aggregate child tree (children in
  // post-order before the parent) and erases the production entry.
  // nextId_ is untouched; retired ids are never reused; further lookup
  // of the id fails. For an exact-real value only THIS identity's
  // shared_ptr payload reference is dropped; a shared immutable payload
  // survives through other live fresh identities.
  [[nodiscard]] bool retireOwnedTree(RuntimeValueInstanceId value,
                                     RuntimeValueOwnershipKind expectedOwner);

  // Transactional rollback of an unpublished mint prefix after a partial
  // failure (recursive Copy prefix, partial aggregate construction).
  // Erases every UNPUBLISHED tree minted after the checkpoint (ids are
  // monotonic, so transaction roots have id > checkpoint; their exclusive
  // children retire recursively). Published carrier-owned values above
  // the checkpoint belong to other live flows (e.g. a propagated outcome
  // minted by a nested call) and are never rolled back. nextId_ stays
  // advanced; rolled-back ids are never reused. Fails closed if an
  // unpublished tree is internally inconsistent.
  [[nodiscard]] bool rollbackUnpublishedAfter(std::uint64_t checkpoint);

  // Monotonic mint observation (never decreases, never reused). This is
  // the production evidence for tests that need total execution mint
  // history; the live store itself stays bounded.
  [[nodiscard]] std::uint64_t totalMintedIdentities() const {
    return nextId_ - 1;
  }

  // TEST-ONLY runtime introspection (C++ engine APIs; .duj source has
  // no access).
  [[nodiscard]] std::size_t liveStringPayloadCount() const;
  // Live (retained) store entries. Post-RM-R2 this tracks the addressable
  // working set, NOT execution history; use totalMintedIdentities() for
  // monotonic mint history.
  [[nodiscard]] std::size_t retainedIdentityCount() const {
    return values_.size();
  }

  [[nodiscard]] RuntimeValueStorePopulation populationSnapshot() const;

  [[nodiscard]] const semantics::SemanticType *
  typeOf(RuntimeValueInstanceId value) const;

  [[nodiscard]] std::size_t size() const { return values_.size(); }

  // Frozen Copy law, realized: deep copy with FRESH identities recursively
  // (scalars get a fresh payload copy; aggregates get a fresh parent and
  // recursively fresh children). The source value is unchanged; no identity
  // is shared between source and copy. Fails (std::nullopt) on an unknown
  // source identity -- never fabricates a value.
  //
  // Exact real values (N1.3): a Copy mints a FRESH ValueInstance identity
  // sharing the SAME immutable payload object. What is fresh is the
  // identity; what is shared is the immutable exact number. This is
  // sound because payloads are never mutated and each live store entry
  // holds its own shared_ptr reference: retiring one identity drops only
  // that reference, and the shared payload stays alive through the
  // remaining live identities. Mathematical equality of payloads never
  // defines ValueInstance identity, and payload pointer equality is
  // never used as value identity.
  //
  // A failed recursive Copy (e.g. a Move-only String descendant) is
  // transactional: every partially minted prefix entry is rolled back
  // before std::nullopt is returned.
  [[nodiscard]] std::optional<RuntimeValueInstanceId>
  copyValue(RuntimeValueInstanceId source);

private:
  // Exact-real minting is CLOSED (N1.3.1 authority closure): the only
  // mint path for exact Rational/Irrational values is the
  // ExactValueConstructionAuthority. The gate below is fail-closed on
  // every inconsistency (returns std::nullopt, never repairs, never
  // fabricates):
  //   - type must be builtin Rational or Irrational;
  //   - payload must be present;
  //   - the payload's recorded classification must EXACTLY match the
  //     claimed semantic class (Rational<->Rational,
  //     Irrational<->Irrational; a NonReal payload can never mint).
  // The semantic class is fixed at mint time and never mutates. Because
  // this mint is private, even a hostile RuntimeExactRealPayload
  // subclass with a lying classification() cannot enter the store.
  [[nodiscard]] std::optional<RuntimeValueInstanceId>
  mintExactReal(semantics::SemanticType type,
                std::shared_ptr<const RuntimeExactRealPayload> payload);

  friend ExactValueConstructionResult
  constructExactRealValue(RuntimeValueStore &store,
                          const ExactAlgebraicValue &candidate);
  friend ExactForkCommitResult commitExactForkOutcome(
      RuntimeValueStore &store, const ExactAlgebraicValue &candidate,
      const semantics::NumericBinaryOperationVerdict &authorized);

  struct StoredValue {
    semantics::SemanticType type;
    RuntimeValueOwnershipKind ownership = RuntimeValueOwnershipKind::Unpublished;
    // Payloads are immutable for the entry's whole live membership; the
    // entry (and with it the payload reference) is erased at retirement.
    std::variant<RuntimeScalarPayload,
                 std::shared_ptr<const RuntimeAggregateValue>,
                 std::shared_ptr<const RuntimeStringPayload>,
                 RuntimeTypeInfoPayload,
                 std::shared_ptr<const RuntimeExactRealPayload>>
        payload;
  };

  std::optional<RuntimeValueInstanceId>
  copyValueRecursive(RuntimeValueInstanceId source);
  bool retireTreeRecursive(RuntimeValueInstanceId value,
                           RuntimeValueOwnershipKind expectedOwner);
  void noteMinted();

  std::uint64_t nextId_ = 1;
  std::size_t highWaterEntries_ = 0;
  std::map<std::uint64_t, StoredValue> values_;
  RuntimeValueStoreResearchObserver *researchObserver_ = nullptr;
};

} // namespace dualj::runtime

#endif // DUALJ_RUNTIME_REFERENCERUNTIMEVALUE_H
