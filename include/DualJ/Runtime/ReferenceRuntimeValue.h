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
// The store is per-execution and immutable once populated: identities are
// minted monotonically, payloads are never mutated, and aggregates are
// shared-const. This is a reference engine: no layout, no ABI, no
// allocation strategy is frozen here.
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

// TEST/RESEARCH-ONLY population observation. These counters describe the
// physical contents of RuntimeValueStore; they are never semantic authority
// and deliberately do not claim that a retained payload is runtime-live.
// RM-R0 uses the distinction to measure execution-history retention before a
// liveness/reclamation architecture exists.
struct RuntimeValueStorePopulation {
  std::uint64_t totalMintedIdentities = 0;
  std::size_t retainedStoreEntries = 0;
  std::size_t retainedScalarEntries = 0;
  std::size_t retainedAggregateEntries = 0;
  std::size_t retainedStringEntries = 0;
  std::size_t retainedTypeInfoEntries = 0;
  std::size_t retainedExactRealEntries = 0;
  std::size_t releasedTombstones = 0;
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

  [[nodiscard]] RuntimeValueInstanceId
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

  // Host/runtime reclamation of a DEAD exact-real payload (N1.3.1).
  //
  // This is NOT source cleanup: the value carries no source-visible
  // cleanup obligation (Rational/Irrational are Copy, requiresCleanup
  // = false). It is host memory management of an expensive immutable
  // representation, invoked by the executor at points where the value
  // is provably runtime-dead (temporary discharge, slot retirement,
  // frame teardown). The identity tombstone (id + SemanticType +
  // released state) is retained exactly as releaseDynamicPayload keeps
  // it; only the payload REFERENCE is dropped. A shared payload stays
  // alive through the remaining references — only the last live
  // reference finalizes it.
  //
  // Returns false for unknown, already-released, or non-exact values
  // (fail-closed; callers treat false on a live expectation as an
  // invariant violation).
  [[nodiscard]] bool releaseExactRealPayload(RuntimeValueInstanceId value);

  // -----------------------------------------------------------------
  // Storage-lifetime closeout (String v0): dynamic payload reclamation.
  //
  // Releasing a value drops its DYNAMIC payload (the String bytes; the
  // aggregate payload clears too) but KEEPS the lightweight identity
  // tombstone: ValueInstanceId + SemanticType + released state. The
  // identity is never re-minted and historical trace references stay
  // valid. Called by the executor exactly once, immediately after the
  // final cleanup obligation of the value is retired. Returns false
  // when the value is unknown or ALREADY released (double release
  // fails closed instead of silently passing).
  [[nodiscard]] bool releaseDynamicPayload(RuntimeValueInstanceId value);

  // TEST-ONLY runtime introspection (C++ engine APIs; .duj source has
  // no access).
  [[nodiscard]] std::size_t liveStringPayloadCount() const;
  [[nodiscard]] std::size_t retainedIdentityCount() const {
    return values_.size();
  }
  [[nodiscard]] bool payloadReleased(RuntimeValueInstanceId value) const;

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
  // sound here because payloads are never mutated and the store owns
  // every value for the whole execution: the shared payload outlives
  // every referencing identity. Mathematical equality of payloads never
  // defines ValueInstance identity, and payload pointer equality is
  // never used as value identity.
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
    // std::monostate = RELEASED tombstone: the dynamic payload was
  // reclaimed; only the identity (map key) + type + released state
  // remain. Scalar payloads are value-embedded (not dynamic) and
  // this store never releases them.
    std::variant<std::monostate, RuntimeScalarPayload,
                 std::shared_ptr<const RuntimeAggregateValue>,
                 std::shared_ptr<const RuntimeStringPayload>,
                 RuntimeTypeInfoPayload,
                 std::shared_ptr<const RuntimeExactRealPayload>>
        payload;
  };

  std::optional<RuntimeValueInstanceId>
  copyValueRecursive(RuntimeValueInstanceId source);

  std::uint64_t nextId_ = 1;
  std::map<std::uint64_t, StoredValue> values_;
  RuntimeValueStoreResearchObserver *researchObserver_ = nullptr;
};

} // namespace dualj::runtime

#endif // DUALJ_RUNTIME_REFERENCERUNTIMEVALUE_H
