#ifndef DUALJ_RUNTIME_REFERENCEEXECUTOR_H
#define DUALJ_RUNTIME_REFERENCEEXECUTOR_H

#include "DualJ/Runtime/ReferenceExecutionContext.h"
#include "DualJ/Runtime/ReferenceProgramPreparation.h"
#include "DualJ/Runtime/RuntimeValueRootAccounting.h"
#include "DualJ/Source/SourceProgramReadiness.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace dualj::runtime {
using namespace dualj::source;

// ---------------------------------------------------------------------
// Step 240-E reference execution API.
//
//   executeReferenceProgram(preparation, certificate, controls)
//
// is the ONE production execution entry: it validates provenance
// (preparation.analysisInstanceId == certificate.instanceId() -- cross-
// analysis pairing is EngineFault / API misuse, never a source
// diagnostic), then validates the certificate's EXECUTION-CAPABILITY
// claims against this preparation (N1.5.1: every certificate-reachable
// internal callable must be prepared here and every reachable external
// callable must carry a host runtime binding here -- analysis provenance
// alone does not carry the capability Ready was proven against, since
// host bindings are preparation inputs; capability-equivalent
// preparations of one analysis remain interchangeable), locates the
// certificate's prepared entry callable, creates an empty-argument
// entry frame, executes it, discharges the Unit result, verifies the
// cleanup ledger is empty, and returns Normal.
//
//   invokeValidatedCallable(...)
//
// is the TEST-ONLY observable direct-invocation seam. It is not a
// product entry, not external FFI, and not a second invocation
// semantics: it directly calls one prepared callable with validated
// runtime scalar / supported Struct arguments and reports the result.
//
// Outcomes: Normal / EngineFault / ResourceExhaustion /
// HostCancellation. Divergence is NOT an outcome (a genuinely divergent
// loop simply continues until the optional host budget fires);
// StructuredFatal remains reserved and unreachable.
// ---------------------------------------------------------------------

enum class ReferenceExecutionOutcomeKind : std::uint8_t {
  Normal,
  EngineFault,
  ResourceExhaustion,
  HostCancellation,
};

struct ReferenceExecutionOutcome {
  ReferenceExecutionOutcomeKind kind =
      ReferenceExecutionOutcomeKind::EngineFault;
  std::string message;

  [[nodiscard]] static ReferenceExecutionOutcome normal() {
    return {ReferenceExecutionOutcomeKind::Normal, {}};
  }
  [[nodiscard]] static ReferenceExecutionOutcome
  engineFault(std::string message) {
    return {ReferenceExecutionOutcomeKind::EngineFault, std::move(message)};
  }
  [[nodiscard]] static ReferenceExecutionOutcome
  resourceExhaustion(std::string message) {
    return {ReferenceExecutionOutcomeKind::ResourceExhaustion,
            std::move(message)};
  }
  [[nodiscard]] static ReferenceExecutionOutcome
  hostCancellation(std::string message) {
    return {ReferenceExecutionOutcomeKind::HostCancellation,
            std::move(message)};
  }

  [[nodiscard]] bool isNormal() const {
    return kind == ReferenceExecutionOutcomeKind::Normal;
  }
};

// OPTIONAL host-side execution budget / cancellation hooks (tests and
// debugging). Exceeding the budget produces ResourceExhaustion /
// HostCancellation -- never language-level divergence, never
// StructuredFatal, never a source diagnostic. Production semantics must
// not depend on the budget: absent controls mean unbounded execution.
struct ReferenceExecutionControls {
  std::optional<std::uint64_t> maxSteps;
  std::function<bool()> cancelled;
  bool traceEnabled = false;
  // TEST-ONLY runtime introspection hooks (C++ only; .duj source has no
  // access to the store, the ledger, or these callbacks). Both default
  // to empty: production semantics never depend on them.
  //
  // hostCallObserver: invoked inside the engine immediately after every
  // host observable effect (external host callable execution, and
  // print/println program output), with the live
  // value store and cleanup ledger.
  // finalInspector: invoked inside the engine after the entry frame's
  // obligations are retired and the ledger-empty check passed, just
  // before the engine tears down - the final live state.
  std::function<void(const RuntimeValueStore &,
                     const ReferenceCleanupLedger &)>
      hostCallObserver;
  std::function<void(const RuntimeValueStore &,
                     const ReferenceCleanupLedger &)>
      finalInspector;

  // RM-R1 RESEARCH/TEST-ONLY shadow verification. Disabled by default;
  // neither the counters nor the callback participate in execution
  // decisions, semantic ownership, cleanup, or RuntimeValueStore lookup.
  bool rootAccountingEnabled = false;
  std::function<void(const RuntimeValueRootAccountingSnapshot &)>
      rootAccountingObserver;
};

// Deterministic test-only trace. Event ids/order are engine artifacts
// and are NOT part of the observable semantic contract; they exist to
// certify runtime invariants (SAME-V identity chains, copy freshness,
// cleanup emptiness) in tests.
enum class ReferenceTraceEventKind : std::uint8_t {
  CallEnter,
  CallExit,
  BindingEstablished, // a value entered a slot (init / reinit / overwrite)
  Copy,               // fresh identity (value = fresh, a = source)
  Consume,            // ownership transfer (value moved; a = from-slot)
  ResultStage,        // result staged (value; a = callee symbol)
  Cleanup,            // obligation retired (value)
};

struct ReferenceTraceEvent {
  ReferenceTraceEventKind kind;
  std::uint64_t value = 0; // runtime value identity (0 when none)
  std::uint64_t a = 0;
  std::uint64_t b = 0;
  std::uint64_t symbol = 0; // CallableSymbolId for CallEnter / CallExit
};

struct ReferenceExecutionResult {
  ReferenceExecutionOutcome outcome;
  std::vector<ReferenceTraceEvent> trace;

  [[nodiscard]] bool isNormal() const { return outcome.isNormal(); }
};

// Production entry execution (Step 240 section 30/31).
[[nodiscard]] ReferenceExecutionResult executeReferenceProgram(
    const ReferenceProgramPreparation &preparation,
    const SourceExecutionReadinessCertificate &certificate,
    const ReferenceExecutionControls &controls = {});

// ---------------------------------------------------------------------
// TEST-ONLY direct invocation seam.
// ---------------------------------------------------------------------

// One validated runtime argument. Scalars carry their payload inline;
// Struct arguments carry their field values in DECLARATION order.
struct ReferenceValidatedArgument {
  enum class Kind : std::uint8_t {
    Unit,
    Int64,
    Float64,
    Bool,
    Struct,
    // Approximation Gate: binary32 validated argument (test API).
    Float32,
  };

  Kind kind = Kind::Unit;
  std::int64_t int64Value = 0;
  double float64Value = 0.0;
  float float32Value = 0.0f;
  bool boolValue = false;
  std::vector<ReferenceValidatedArgument> fields;

  [[nodiscard]] static ReferenceValidatedArgument unit() { return {}; }
  [[nodiscard]] static ReferenceValidatedArgument int64(std::int64_t value) {
    ReferenceValidatedArgument argument;
    argument.kind = Kind::Int64;
    argument.int64Value = value;
    return argument;
  }
  [[nodiscard]] static ReferenceValidatedArgument float64(double value) {
    ReferenceValidatedArgument argument;
    argument.kind = Kind::Float64;
    argument.float64Value = value;
    return argument;
  }
  [[nodiscard]] static ReferenceValidatedArgument float32(float value) {
    ReferenceValidatedArgument argument;
    argument.kind = Kind::Float32;
    argument.float32Value = value;
    return argument;
  }
  [[nodiscard]] static ReferenceValidatedArgument boolean(bool value) {
    ReferenceValidatedArgument argument;
    argument.kind = Kind::Bool;
    argument.boolValue = value;
    return argument;
  }
  [[nodiscard]] static ReferenceValidatedArgument
  structure(std::vector<ReferenceValidatedArgument> fields) {
    ReferenceValidatedArgument argument;
    argument.kind = Kind::Struct;
    argument.fields = std::move(fields);
    return argument;
  }
};

struct ReferenceInvocationResult {
  ReferenceExecutionOutcome outcome;
  std::optional<ReferenceValidatedArgument> value;
  std::vector<ReferenceTraceEvent> trace;
  // Semantic result identity for non-trivial result contracts. This is a
  // test-oracle projection, never a physical runtime tag or language ABI.
  std::optional<semantics::FunctionResultAlternative> alternative;

  [[nodiscard]] bool isNormal() const { return outcome.isNormal(); }
};

// Directly invokes one prepared callable with validated runtime
// arguments. Validates arity and per-parameter types against the
// PREPARED contract (mismatch is EngineFault / API misuse), then runs
// the prepared body and reports a payload snapshot of the result
// (deep-copied out of the engine; no engine identity escapes).
[[nodiscard]] ReferenceInvocationResult invokeValidatedCallable(
    const ReferenceProgramPreparation &preparation, CallableSymbolId symbol,
    std::span<const ReferenceValidatedArgument> arguments,
    const ReferenceExecutionControls &controls = {});

// Convenience overload for brace-list call sites.
[[nodiscard]] ReferenceInvocationResult invokeValidatedCallable(
    const ReferenceProgramPreparation &preparation, CallableSymbolId symbol,
    std::initializer_list<ReferenceValidatedArgument> arguments,
    const ReferenceExecutionControls &controls = {});

// ---------------------------------------------------------------------
// TEST-ONLY internal guard-probe seam.
// ---------------------------------------------------------------------

// Contrived contradictory runtime state for certifying the
// occupied-slot declaration guard FAILS CLOSED. Correct preparation
// plus the loop-local lifetime discharges make this shape unreachable
// from valid source: a declaration-without-initializer statement
// re-executing into a Present slot means prepared/runtime state was
// corrupted. The probe drives the REAL executor statement path
// against a hand-built occupied frame. Never part of the observable
// language semantics.
struct ReferenceOccupiedSlotProbe {
  // false: the occupied slot holds a Copy Int64 scalar value.
  // true:  the occupied slot holds a live owned String payload with
  //        an active cleanup duty.
  bool requiresCleanup = false;
  std::string payload; // String occupant payload (requiresCleanup only)
};

struct ReferenceOccupiedSlotProbeResult {
  ReferenceExecutionOutcome outcome;
  // requiresCleanup probes only: the rejected declaration left the
  // String occupant untouched (payload still live, not released).
  bool occupantSurvivedRejection = false;
  // Ordinary frame teardown then retired the untouched occupant
  // exactly once (empty ledger, no live payload) - no double
  // release, no leaked cleanup responsibility.
  bool teardownSucceeded = false;
};

// Certifies the occupied-slot declaration guard through the REAL
// executor path: a contradictory introducesBinding declaration into
// an already-Present slot must produce EngineFault("declaration into
// an occupied slot") and must not silently overwrite, auto-retire,
// or ignore the occupant. The supplied preparation is not consulted
// by the probe (it only satisfies engine construction).
[[nodiscard]] ReferenceOccupiedSlotProbeResult executeOccupiedSlotProbe(
    const ReferenceProgramPreparation &preparation,
    const ReferenceOccupiedSlotProbe &probe);

} // namespace dualj::runtime

#endif // DUALJ_RUNTIME_REFERENCEEXECUTOR_H
