#ifndef DUALJ_RUNTIME_REFERENCERUNTIMEVALUE_H
#define DUALJ_RUNTIME_REFERENCERUNTIMEVALUE_H

#include "DualJ/Semantics/SemanticTypes.h"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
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
};

struct RuntimeScalarPayload {
  RuntimeScalarKind kind = RuntimeScalarKind::Int64;
  std::int64_t int64Value = 0;
  double float64Value = 0.0;
  bool boolValue = false;

  [[nodiscard]] static constexpr RuntimeScalarPayload int64(std::int64_t value) {
    return {RuntimeScalarKind::Int64, value, 0.0, false};
  }
  [[nodiscard]] static constexpr RuntimeScalarPayload float64(double value) {
    return {RuntimeScalarKind::Float64, 0, value, false};
  }
  [[nodiscard]] static constexpr RuntimeScalarPayload boolean(bool value) {
    return {RuntimeScalarKind::Bool, 0, 0.0, value};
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

// The per-execution concrete value store. The only authority that mints
// RuntimeValueInstanceIds. Deterministic: identities are minted in
// evaluation order, so a deterministic execution yields deterministic
// numbering (numbering itself is NOT observable DualJ semantics).
class RuntimeValueStore {
public:
  RuntimeValueStore() = default;

  RuntimeValueStore(const RuntimeValueStore &) = delete;
  RuntimeValueStore &operator=(const RuntimeValueStore &) = delete;

  [[nodiscard]] RuntimeValueInstanceId
  mintScalar(semantics::SemanticType type, RuntimeScalarPayload payload);

  [[nodiscard]] RuntimeValueInstanceId
  mintAggregate(semantics::SemanticType type,
                std::vector<RuntimeValueInstanceId> children);

  // String v0: mints a fresh owned String value carrying the exact
  // decoded UTF-8 bytes. Fresh identity per mint - no interning.
  [[nodiscard]] RuntimeValueInstanceId
  mintString(semantics::SemanticType type, std::string bytes);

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

  [[nodiscard]] const semantics::SemanticType *
  typeOf(RuntimeValueInstanceId value) const;

  [[nodiscard]] std::size_t size() const { return values_.size(); }

  // Frozen Copy law, realized: deep copy with FRESH identities recursively
  // (scalars get a fresh payload copy; aggregates get a fresh parent and
  // recursively fresh children). The source value is unchanged; no identity
  // is shared between source and copy. Fails (std::nullopt) on an unknown
  // source identity -- never fabricates a value.
  [[nodiscard]] std::optional<RuntimeValueInstanceId>
  copyValue(RuntimeValueInstanceId source);

private:
  struct StoredValue {
    semantics::SemanticType type;
    // std::monostate = RELEASED tombstone: the dynamic payload was
  // reclaimed; only the identity (map key) + type + released state
  // remain. Scalar payloads are value-embedded (not dynamic) and
  // this store never releases them.
    std::variant<std::monostate, RuntimeScalarPayload,
                 std::shared_ptr<const RuntimeAggregateValue>,
                 std::shared_ptr<const RuntimeStringPayload>>
        payload;
  };

  std::optional<RuntimeValueInstanceId>
  copyValueRecursive(RuntimeValueInstanceId source);

  std::uint64_t nextId_ = 1;
  std::map<std::uint64_t, StoredValue> values_;
};

} // namespace dualj::runtime

#endif // DUALJ_RUNTIME_REFERENCERUNTIMEVALUE_H
