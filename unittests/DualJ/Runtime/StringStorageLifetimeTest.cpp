#include "DualJ/Runtime/ReferenceExecutor.h"
#include "DualJ/Runtime/ReferenceExecutionContext.h"
#include "DualJ/Runtime/RuntimeOutputSink.h"
#include "DualJ/Source/ProductionSourceDiscardabilityAuthority.h"
#include "DualJ/Source/StandardHostCallables.h"

#include <cstdint>
#include <functional>
#include <iostream>
#include <optional>
#include <source_location>
#include <string>
#include <string_view>
#include <vector>

// DualJ String v0 STORAGE-LIFETIME certificates (closeout). These
// distinguish FOUR objects explicitly:
//
//   ValueInstance identity retention - historical ids are kept (a
//     lightweight id+type+released tombstone may survive forever);
//   dynamic payload reclamation - the String BYTES are released
//     exactly once, at the final owner's cleanup retirement;
//   active cleanup obligation - bounded by live duties;
//   historical cleanup trace - event history, never erased.
//
// The certificates use the TEST-ONLY introspection hooks
// (ReferenceExecutionControls::hostCallObserver / finalInspector);
// .duj source has no access to the store, the ledger, or either hook.

using namespace dualj::semantics;
using namespace dualj::source;
using namespace dualj::runtime;

namespace {

std::size_t assertionCount = 0;

[[nodiscard]] bool expect(
    bool condition,
    std::source_location location = std::source_location::current()) {
  ++assertionCount;
  if (!condition)
    std::cerr << "failed string-storage-lifetime assertion at "
              << location.line() << "\n";
  return condition;
}

struct Observation {
  std::size_t liveStrings = 0;
  std::size_t activeDuties = 0;
  std::size_t ledgerEntries = 0;
  std::size_t retainedIdentities = 0;
};

struct HostObservation {
  std::vector<Observation> calls;
  Observation final;
  bool sawFinal = false;
};

class CapturedSink final : public RuntimeOutputSink {
public:
  void writeInt64(std::int64_t) override {}
  void writeUtf8Line(std::string_view) override {}
};

struct ProgramRun {
  SourceProgramSemanticAnalysis analysis;
  ReferenceProgramPreparation preparation;
  SourceProgramExecutionReadiness readiness;
  ReferenceExecutionResult execution;
  HostObservation observation;
};

[[nodiscard]] Observation observe(const RuntimeValueStore &store,
                                  const ReferenceCleanupLedger &ledger) {
  return Observation{store.liveStringPayloadCount(),
                     ledger.activeCount(), ledger.entryCount(),
                     store.retainedIdentityCount()};
}

[[nodiscard]] ProgramRun runProgram(std::string_view source) {
  ProductionSourceDiscardabilityAuthority discardability;
  ConservativeSourceIterationAuthority iteration;
  const auto hostDeclarations = standardHostCallableDeclarations();
  const SourceSemanticAuthorities authorities{
      {}, discardability, iteration, hostDeclarations};
  auto analysis =
      analyzeDualJSourceProgramSemantics(source, authorities);
  CapturedSink sink;
  std::vector<ReferenceHostCallableBinding> bindings;
  for (const auto &declaration : hostDeclarations) {
    if (declaration.identity == printlnIntExternalCallableId())
      bindings.push_back(ReferenceHostCallableBinding{
          declaration, [&sink](std::int64_t) {}, {}});
    if (declaration.identity == printlnExternalCallableId())
      bindings.push_back(ReferenceHostCallableBinding{
          declaration, {}, [&sink](std::string_view) {}});
  }
  auto preparation = prepareReferenceProgram(analysis, bindings);
  const ReferenceEngineCapabilityAuthority capability{preparation};
  auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(),
      capability);
  HostObservation observation;
  ReferenceExecutionControls controls;
  controls.hostCallObserver = [&](const RuntimeValueStore &store,
                                  const ReferenceCleanupLedger &ledger) {
    observation.calls.push_back(observe(store, ledger));
  };
  controls.finalInspector = [&](const RuntimeValueStore &store,
                                const ReferenceCleanupLedger &ledger) {
    observation.final = observe(store, ledger);
    observation.sawFinal = true;
  };
  auto execution = readiness.ready()
                       ? executeReferenceProgram(preparation,
                                                 *readiness.certificate,
                                                 controls)
                       : ReferenceExecutionResult{};
  return ProgramRun{std::move(analysis), std::move(preparation),
                    std::move(readiness), std::move(execution),
                    std::move(observation)};
}

[[nodiscard]] std::size_t countTrace(const ProgramRun &run,
                                     ReferenceTraceEventKind kind) {
  std::size_t count = 0;
  for (const auto &event : run.execution.trace)
    if (event.kind == kind)
      ++count;
  return count;
}

} // namespace

int main() {
  bool ok = true;

  // A: literal -> live payload = 1, one live duty.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    s = \"literal\"\n"
        "    println_int(0)\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.calls.size() == 1);
    ok &= expect(run.observation.calls[0].liveStrings == 1);
    ok &= expect(run.observation.calls[0].activeDuties == 1);
    ok &= expect(run.observation.calls[0].retainedIdentities >= 1);
    ok &= expect(run.observation.sawFinal);
    ok &= expect(run.observation.final.liveStrings == 0);
    ok &= expect(run.observation.final.activeDuties == 0);
  }

  // B: Move -> still live payload = 1, SAME V, no copy, duty travels.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    a = \"x\"\n"
        "    b = a\n"
        "    println_int(0)\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.calls.size() == 1);
    ok &= expect(run.observation.calls[0].liveStrings == 1);
    ok &= expect(run.observation.calls[0].activeDuties == 1);
    ok &= expect(run.observation.calls[0].retainedIdentities >= 1);
    ok &= expect(run.observation.final.liveStrings == 0);
  }

  // C: println twice -> live payload unchanged both times (Read does
  // not release or transfer).
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    s = \"h\"\n"
        "    println(s)\n"
        "    println(s)\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.calls.size() == 2);
    ok &= expect(run.observation.calls[0].liveStrings == 1);
    ok &= expect(run.observation.calls[1].liveStrings == 1);
    ok &= expect(run.observation.final.liveStrings == 0);
  }

  // D: reinit -> old payload released exactly once, new payload live.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    s = \"first\"\n"
        "    s = \"second\"\n"
        "    println_int(0)\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.calls.size() == 1);
    ok &= expect(run.observation.calls[0].liveStrings == 1);
    ok &= expect(run.observation.calls[0].retainedIdentities >= 2);
    ok &= expect(run.observation.final.liveStrings == 0);
  }

  // E: normal scope exit (nested helper frame) -> payload released.
  {
    auto run = runProgram(
        "function helper() -> Unit\n"
        "    t = \"temp\"\n"
        "end\n"
        "\n"
        "function main() -> Unit\n"
        "    helper()\n"
        "    println_int(0)\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.calls.size() == 1);
    ok &= expect(run.observation.calls[0].liveStrings == 0);
    ok &= expect(run.observation.calls[0].activeDuties == 0);
    ok &= expect(run.observation.calls[0].retainedIdentities >= 1);
  }

  // F: break -> payload released exactly once (still owned until the
  // frame exits; the final inspector sees the release).
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    while s = \"temp\"; true\n"
        "        break\n"
        "    end\n"
        "    println_int(0)\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.calls[0].liveStrings == 1);
    ok &= expect(run.observation.final.liveStrings == 0);
  }

  // G: continue -> initializer not re-created (no accumulation), one
  // live payload mid-loop, released once at the end.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    c = 0\n"
        "    while s = \"temp\"; c < 3\n"
        "        c = c + 1\n"
        "        continue\n"
        "    end\n"
        "    println_int(0)\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.calls[0].liveStrings == 1);
    ok &= expect(run.observation.calls[0].retainedIdentities >= 1);
    ok &= expect(run.observation.final.liveStrings == 0);
  }

  // H: early return -> payload released once.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    while s = \"temp\"; true\n"
        "        return\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.sawFinal);
    ok &= expect(run.observation.final.liveStrings == 0);
    ok &= expect(run.observation.final.activeDuties == 0);
  }

  // I: condition-false-first -> initializer ran once (identity exists),
  // body zero times, payload released once at frame exit.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    while s = \"temp\"; false\n"
        "        s = \"never\"\n"
        "    end\n"
        "    println_int(0)\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.calls[0].liveStrings == 1);
    ok &= expect(run.observation.calls[0].retainedIdentities >= 1);
    ok &= expect(run.observation.final.liveStrings == 0);
  }

  // J: double release fails closed (store-level; the ledger-level
  // double-retirement law is frozen-covered).
  {
    RuntimeValueStore store;
    const auto value = store.mintString(
        SemanticType::builtin(BuiltinTypeKind::String), "payload");
    ok &= expect(store.liveStringPayloadCount() == 1);
    ok &= expect(store.releaseDynamicPayload(value));
    ok &= expect(store.liveStringPayloadCount() == 0);
    ok &= expect(store.payloadReleased(value));
    ok &= expect(!store.releaseDynamicPayload(value)); // double release
    ok &= expect(store.retainedIdentityCount() == 1);   // tombstone kept
  }

  // K: large repeated temporary-String workload: 5000 iterations x 2
  // temporaries. Historical identity count GROWS (intentional), but
  // live payload count stays bounded by live ownership (1 mid-loop,
  // 0 final) and the ledger's retained tombstones stay bounded.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    c = 0\n"
        "    while c = 0; c < 5000\n"
        "        t = \"temp\"\n"
        "        t = \"temp2\"\n"
        "        if c == 100\n"
        "            println_int(0)\n"
        "        end\n"
        "        c = c + 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.calls.size() == 1);
    // Mid-loop: exactly one live String payload (the current t),
    // regardless of how many temporaries were already released.
    ok &= expect(run.observation.calls[0].liveStrings == 1);
    ok &= expect(run.observation.calls[0].activeDuties == 1);
    ok &= expect(run.observation.sawFinal);
    ok &= expect(run.observation.final.liveStrings == 0);
    ok &= expect(run.observation.final.activeDuties == 0);
    // Identity history is intentionally retained and grows:
    ok &= expect(run.observation.final.retainedIdentities >= 10000);
    // Ledger metadata is bounded (active duties + retired window):
    ok &= expect(run.observation.final.ledgerEntries <=
                 ReferenceCleanupLedger::kRetiredTombstoneWindow + 1);
  }

  if (!ok)
    return 1;
  std::cout << "STRING_STORAGE_LIFETIME_PASS assertions="
            << assertionCount << "\n";
  return 0;
}
