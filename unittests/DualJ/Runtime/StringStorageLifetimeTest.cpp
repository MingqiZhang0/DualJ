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
//   ValueInstance identity history - monotonic mint counting only (ids
//     are never reused); dead identities retain NO store entry post-RM-R2;
//   dynamic payload reclamation - the String BYTES are released
//     exactly once, at the final owner's cleanup retirement, when the
//     production entry is erased;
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
  std::size_t retainedIdentities = 0; // LIVE store entries (post-RM-R2)
  std::uint64_t totalMinted = 0;      // monotonic mint history
};

struct HostObservation {
  std::vector<Observation> calls;
  Observation final;
  bool sawFinal = false;
};

class CapturedSink final : public RuntimeOutputSink {
public:
  void writeUtf8(std::string_view) override {}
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
                     store.retainedIdentityCount(),
                     store.totalMintedIdentities()};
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
  auto preparation = prepareReferenceProgram(analysis, {}, &sink);
  const ReferenceEngineCapabilityAuthority capability{preparation};
  auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(),
      capability);
  HostObservation observation;
  ReferenceExecutionControls controls;
  controls.traceEnabled = true;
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
        "    println(0)\n"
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
        "    println(0)\n"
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
        "    println(0)\n"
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
        "    println(0)\n"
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
        "    println(0)\n"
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
        "    println(0)\n"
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
        "    println(0)\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.calls[0].liveStrings == 1);
    ok &= expect(run.observation.calls[0].retainedIdentities >= 1);
    ok &= expect(run.observation.final.liveStrings == 0);
  }

  // J: double retirement fails closed (store-level; the ledger-level
  // double-retirement law is frozen-covered). RM-R2: retirement erases
  // the production entry -- there is no permanent tombstone.
  {
    RuntimeValueStore store;
    const auto value = store.mintString(
        SemanticType::builtin(BuiltinTypeKind::String), "payload");
    ok &= expect(store.liveStringPayloadCount() == 1);
    ok &= expect(store.transitionOwnership(
        value, RuntimeValueOwnershipKind::Unpublished,
        RuntimeValueOwnershipKind::Slot));
    ok &= expect(store.retireOwnedTree(value, RuntimeValueOwnershipKind::Slot));
    ok &= expect(store.liveStringPayloadCount() == 0);
    ok &= expect(!store.contains(value));
    ok &= expect(!store.retireOwnedTree(value,
                                        RuntimeValueOwnershipKind::Slot));
    ok &= expect(store.retainedIdentityCount() == 0); // entry erased
    ok &= expect(store.totalMintedIdentities() == 1); // id never reused
    const auto fresh = store.mintString(
        SemanticType::builtin(BuiltinTypeKind::String), "next");
    ok &= expect(fresh.value() == value.value() + 1);
  }

  // K: large repeated temporary-String workload: 5000 iterations x 2
  // temporaries. Monotonic mint history GROWS (intentional), but the
  // live payload count and the retained production entries stay bounded
  // by live ownership (1 mid-loop, 0 final), and the ledger's retained
  // tombstones stay bounded.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    c = 0\n"
        "    while c = 0; c < 5000\n"
        "        t = \"temp\"\n"
        "        t = \"temp2\"\n"
        "        if c == 100\n"
        "            println(0)\n"
        "        end\n"
        "        c = c + 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.calls.size() == 1);
    // Mid-loop: exactly one live String payload (the current t),
    // regardless of how many temporaries were already retired.
    ok &= expect(run.observation.calls[0].liveStrings == 1);
    ok &= expect(run.observation.calls[0].activeDuties == 1);
    ok &= expect(run.observation.sawFinal);
    ok &= expect(run.observation.final.liveStrings == 0);
    ok &= expect(run.observation.final.activeDuties == 0);
    // RM-R2 population split: mint history grows with iterations while
    // the retained production store is EMPTY at normal completion.
    ok &= expect(run.observation.final.totalMinted >= 10000);
    ok &= expect(run.observation.final.retainedIdentities == 0);
    // Ledger metadata is bounded (active duties + retired window):
    ok &= expect(run.observation.final.ledgerEntries <=
                 ReferenceCleanupLedger::kRetiredTombstoneWindow + 1);
  }


  // L: a fresh String literal borrowed directly by a host call is an
  // evaluation-owned temporary. It stays live, with one active temporary
  // cleanup duty, through the host boundary and is discharged immediately
  // after the borrow ends.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    println(\"hello\")\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.readiness.ready());
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.calls.size() == 1);
    ok &= expect(run.observation.calls[0].liveStrings == 1);
    ok &= expect(run.observation.calls[0].activeDuties == 1);
    ok &= expect(run.observation.sawFinal);
    ok &= expect(run.observation.final.liveStrings == 0);
    ok &= expect(run.observation.final.activeDuties == 0);
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 1);
  }

  // M: the same temporary-lifetime law holds across a user callable's
  // CallerRetains boundary. The callee borrows; it never becomes the cleanup
  // carrier, and the caller-side temporary is retired after the call returns.
  {
    auto run = runProgram(
        "function show(String s) -> Unit\n"
        "    println(s)\n"
        "end\n"
        "\n"
        "function main() -> Unit\n"
        "    show(\"hello\")\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.readiness.ready());
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.calls.size() == 1);
    ok &= expect(run.observation.calls[0].liveStrings == 1);
    ok &= expect(run.observation.calls[0].activeDuties == 1);
    ok &= expect(run.observation.final.liveStrings == 0);
    ok &= expect(run.observation.final.activeDuties == 0);
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 1);
  }

  // N: a cleanup-bearing evaluation temporary produced by a non-tail
  // statement is not propagated to the next statement. Its temporary lifetime
  // ends at that statement boundary; no live payload or active duty survives
  // program termination.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    \"orphan\"\n"
        "    ()\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.readiness.ready());
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.sawFinal);
    ok &= expect(run.observation.final.liveStrings == 0);
    ok &= expect(run.observation.final.activeDuties == 0);
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 1);
  }

  // O: a loop statement is Unit-valued. If its body completes normally with
  // an evaluation-owned String as the final body value, that value must be
  // discharged at the back-edge rather than accumulating across iterations.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Int64 i = 0\n"
        "    while i < 3\n"
        "        if true\n"
        "            i += 1\n"
        "            \"body-temp\"\n"
        "        else\n"
        "            \"never\"\n"
        "        end\n"
        "    end\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.readiness.ready());
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.final.liveStrings == 0);
    ok &= expect(run.observation.final.activeDuties == 0);
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 3);
  }

  // P: repeated borrowed String temporaries remain storage-bounded. Exactly
  // one payload/duty is live at each host observation, the final live store
  // is empty even though monotonic mint history kept growing, and retired
  // cleanup metadata remains within the ledger tombstone window.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Int64 i = 0\n"
        "    while i < 5000\n"
        "        println(\"temp\")\n"
        "        i += 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.readiness.ready());
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.calls.size() == 5000);
    ok &= expect(!run.observation.calls.empty() &&
                 run.observation.calls.front().liveStrings == 1 &&
                 run.observation.calls.front().activeDuties == 1);
    ok &= expect(!run.observation.calls.empty() &&
                 run.observation.calls.back().liveStrings == 1 &&
                 run.observation.calls.back().activeDuties == 1);
    ok &= expect(run.observation.final.liveStrings == 0);
    ok &= expect(run.observation.final.activeDuties == 0);
    ok &= expect(run.observation.final.totalMinted >= 5000);
    ok &= expect(run.observation.final.retainedIdentities == 0);
    ok &= expect(run.observation.final.ledgerEntries <=
                 ReferenceCleanupLedger::kRetiredTombstoneWindow + 1);
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 5000);
  }

  // Q: a staged Move result passed to a consuming parameter transfers its
  // cleanup carrier at the call boundary. The callee result first lives under
  // kTemporaryCarrier; the consuming parameter adopts the SAME String and must
  // become the ledger carrier before the callee frame can retire it.
  {
    auto run = runProgram(
        "function make() -> String\n"
        "    \"staged\"\n"
        "end\n"
        "\n"
        "function sink(consuming String s) -> Unit\n"
        "    println(s)\n"
        "end\n"
        "\n"
        "function main() -> Unit\n"
        "    sink(make())\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.readiness.ready());
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.calls.size() == 1);
    ok &= expect(run.observation.calls[0].liveStrings == 1);
    ok &= expect(run.observation.calls[0].activeDuties == 1);
    ok &= expect(run.observation.sawFinal);
    ok &= expect(run.observation.final.liveStrings == 0);
    ok &= expect(run.observation.final.activeDuties == 0);
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 1);
  }

  // R: argument evaluation is transactional with respect to temporary
  // ownership. If a later `try` argument propagates an ERROR before the call
  // boundary commits, cleanup-bearing temporaries produced by earlier
  // arguments are discharged; direct binding reads remain untouched.
  {
    auto run = runProgram(
        "function make() -> String\n"
        "    \"first\"\n"
        "end\n"
        "\n"
        "function fail() -> Int64 ? String!\n"
        "    \"error\"\n"
        "end\n"
        "\n"
        "function use(String s, Int64 x) -> Unit\n"
        "    println(s)\n"
        "end\n"
        "\n"
        "function wrapper() -> Unit ? String!\n"
        "    use(make(), try fail())\n"
        "end\n"
        "\n"
        "function main() -> Unit\n"
        "    handle wrapper()\n"
        "    case Unit\n"
        "        ()\n"
        "    case String!\n"
        "        ()\n"
        "    end\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.readiness.ready());
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.observation.sawFinal);
    ok &= expect(run.observation.final.liveStrings == 0);
    ok &= expect(run.observation.final.activeDuties == 0);
    // One cleanup for the abandoned first argument and one for the propagated
    // String ERROR handled without a binder.
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 2);
  }

  if (!ok)
    return 1;
  std::cout << "STRING_STORAGE_LIFETIME_PASS assertions="
            << assertionCount << "\n";
  return 0;
}
