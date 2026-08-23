#ifndef DUALJ_RUNTIME_EXACTVALUECONSTRUCTION_H
#define DUALJ_RUNTIME_EXACTVALUECONSTRUCTION_H

// ExactValueConstructionAuthority (N1.3, hardened in N1.3.1) — the ONLY
// authority that mints the semantic class of a new exact
// Rational/Irrational ValueInstance.
//
// AUTHORITY CLOSURE (N1.3.1): this boundary is enforced by the type
// system, not by caller discipline:
//
//   - ExactAlgebraicPayload has NO public constructor: no caller can
//     pair an exact value with a self-asserted classification record.
//     Payloads are created only inside constructExactRealValue, which
//     computes the classification from the exact value itself
//     (transient evidence) and records the committed decision.
//   - RuntimeValueStore::mintExactReal is PRIVATE: the only mint path
//     for exact values is the Construction Authority below. Even a
//     hostile RuntimeExactRealPayload subclass whose classification()
//     lies cannot enter the store, because there is no public mint.
//   - The public entry points take ONLY an exact candidate value (and
//     for fork commits, the static authority's verdict). There is no
//     parameter through which a caller can assert a class.
//
// It is deliberately distinct from the NumericClassificationAuthority:
//
//   NumericClassificationAuthority (static):
//       operand classes + operator -> legal result domain
//       (I * I -> Fork{Q, I})
//
//   ExactValueConstructionAuthority (runtime):
//       concrete exact candidate + exact evidence -> which semantic
//       class may be minted for THIS new ValueInstance
//
// The commit transaction is atomic and one-directional:
//
//   exact candidate
//     -> exact classification evidence (transient)
//     -> Construction Authority (this file)
//     -> static contract validation (for fork commits)
//     -> ValueInstance created with its FINAL semantic identity
//     -> publish
//
// RECORD != EVIDENCE: the payload's stored classification is a record
// OF an already-committed decision; it is created BY the classifier and
// can never be supplied TO the classifier. There is no half-committed
// state and no post-hoc semantic mutation. An expected/requested type
// is NEVER an input here — expected type validates compatibility
// downstream; it is never evidence and never construction authority.
//
// Non-real candidates (e.g. i) are rejected as an invalid runtime-domain
// state; they can never mint Rational or Irrational.

#include "DualJ/Runtime/ExactAlgebraicValue.h"
#include "DualJ/Runtime/ReferenceRuntimeValue.h"

#include <atomic>
#include <cstddef>
#include <memory>
#include <optional>

namespace dualj::runtime {

enum class ExactValueConstructionStatus : std::uint8_t {
  // The candidate classified to Rational or Irrational and the store
  // minted a ValueInstance with that final semantic identity.
  Constructed,
  // The candidate is not real: an invalid runtime-domain state, never a
  // semantic alternative. Nothing is minted.
  NonRealCandidate,
  // The store rejected the mint although the evidence was consistent:
  // an internal invariant violation (must be unreachable in correct
  // operation; mapped to EngineFault by the execution layer).
  StoreRejected,
};

struct ExactValueConstructionResult {
  ExactValueConstructionStatus status;
  std::optional<semantics::SemanticType> semanticClass;
  std::optional<RuntimeValueInstanceId> instance;
};

// Construction Authority entry point (the ONLY exact-value mint path).
// Classifies the candidate (exact, transient evidence), creates the
// immutable payload with the decision record, and mints the
// ValueInstance whose StoredValue SemanticType IS the committed class.
// There is intentionally NO requested-type parameter: no caller can ask
// this authority to manufacture a class.
[[nodiscard]] ExactValueConstructionResult
constructExactRealValue(RuntimeValueStore &store,
                        const ExactAlgebraicValue &candidate);

// The concrete exact-algebraic payload: an immutable exact value plus a
// RECORD of the already-validated classification decision made at
// construction time. Construction is CLOSED (N1.3.1): only the
// Construction Authority can create payloads, and it always derives the
// record from the exact value — a lying record cannot be manufactured.
class ExactAlgebraicPayload final : public RuntimeExactRealPayload {
public:
  ~ExactAlgebraicPayload() override;

  ExactAlgebraicPayload(const ExactAlgebraicPayload &) = delete;
  ExactAlgebraicPayload &operator=(const ExactAlgebraicPayload &) = delete;

  [[nodiscard]] ExactRealClassification classification() const override {
    return record_;
  }

  [[nodiscard]] const ExactAlgebraicValue &exactValue() const override {
    return value_;
  }

  // Backend-owned exact read access (tests and future executor
  // integration). Never exposes FLINT types.
  [[nodiscard]] const ExactAlgebraicValue &value() const { return value_; }

  // TEST INSTRUMENTATION: exact live-instance count, proving exactly-
  // once construction/destruction across store churn, reclamation, and
  // teardown.
  [[nodiscard]] static std::size_t liveInstanceCount() {
    return liveInstances_.load();
  }

private:
  ExactAlgebraicPayload(ExactAlgebraicValue value,
                        ExactRealClassification classificationRecord);

  [[nodiscard]] static std::shared_ptr<const ExactAlgebraicPayload>
  create(ExactAlgebraicValue value,
         ExactRealClassification classificationRecord);

  // The Construction Authority is the sole creator.
  friend ExactValueConstructionResult
  constructExactRealValue(RuntimeValueStore &store,
                          const ExactAlgebraicValue &candidate);

  ExactAlgebraicValue value_;
  ExactRealClassification record_;
  static std::atomic<std::size_t> liveInstances_;
};

enum class ExactForkCommitStatus : std::uint8_t {
  Committed,
  NonRealCandidate,
  EvidenceOutsideAuthority,
  StoreRejected,
};

struct ExactForkCommitResult {
  ExactForkCommitStatus status;
  std::optional<semantics::SemanticType> branch;
  std::optional<RuntimeValueInstanceId> instance;
};

// The full N1.3 runtime commit chain for a numeric classification fork:
//
//   exact candidate
//     -> exact evidence (classifyExactAlgebraic)
//     -> static contract validation (commitExactBranch against the
//        NumericBinaryOperationVerdict the static authority produced)
//     -> Construction Authority mint (this file)
//     -> ValueInstance published with the committed branch class
//
// The static NumericClassificationAuthority remains superior: evidence
// outside the authorized verdict is an invariant violation, never a
// contract widening.
[[nodiscard]] ExactForkCommitResult commitExactForkOutcome(
    RuntimeValueStore &store, const ExactAlgebraicValue &candidate,
    const semantics::NumericBinaryOperationVerdict &authorized);

} // namespace dualj::runtime

#endif // DUALJ_RUNTIME_EXACTVALUECONSTRUCTION_H
