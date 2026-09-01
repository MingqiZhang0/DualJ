#include "DualJ/Runtime/ReferenceExecutor.h"
#include "DualJ/Runtime/ReferenceExecutionContext.h"
#include "DualJ/Runtime/RuntimeOutputSink.h"
#include "DualJ/Source/ProductionSourceDiscardabilityAuthority.h"
#include "DualJ/Source/StandardHostCallables.h"

#include <cstdint>
#include <functional>
#include <iostream>
#include <map>
#include <optional>
#include <source_location>
#include <string>
#include <string_view>
#include <vector>

// Gate D (D2/D3): persistent exact-classification binding U/Q/I slot
// execution certificates. A `Rational ? Irrational x` declaration
// creates ONE slot whose declared domain is exactly
// {Rational, Irrational} (binding metadata) and whose runtime state is
// Empty (U - there is NO RuntimeValueInstance). Assignments of
// already-resolved exact values perform the full legal transition
// matrix
//
//   U -> Q   U -> I   Q -> Q   Q -> I   I -> I   I -> Q
//
// transactionally (RHS fully evaluated first; the old owned value is
// retired only as the new one commits). D3 adds target-domain
// absorption: an unresolved exact classification fork may land ONLY in
// this declared domain (the domain is the contextual authority);
// ordinary contexts keep the frozen fork rejection. The active class
// is ALWAYS derived from the authoritative RuntimeValueStore type of
// the current value (observed through `handle x` elimination); no Q/I
// tag is ever stored beside a value. Backend-OFF this suite is not
// built: the exact classes then have no runtime representation and the
// same programs are Valid + NotExecutable (lit boundary coverage).
//
// Every certificate uses REAL source through the production chain:
// parse -> semantic analysis -> prepareReferenceProgram -> readiness
// -> executeReferenceProgram.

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
    std::cerr << "failed exact-class-domain assertion at "
              << location.line() << "\n";
  return condition;
}

class CapturedSink final : public RuntimeOutputSink {
public:
  void writeUtf8(std::string_view bytes) override {
    captured.append(bytes.data(), bytes.size());
  }
  std::string captured;
};

struct FinalObservation {
  bool sawFinal = false;
  std::size_t liveStrings = 0;
  std::size_t activeDuties = 0;
};

struct ProgramRun {
  SourceProgramSemanticAnalysis analysis;
  ReferenceProgramPreparation preparation;
  SourceProgramExecutionReadiness readiness;
  ReferenceExecutionResult execution;
  std::string output;
  FinalObservation final;
};

// The production chain with an optional additional final-state
// observation callback (D4 retirement evidence through the TEST-ONLY
// store hooks).
[[nodiscard]] ProgramRun
runProgramObserved(std::string_view source,
                   std::function<void(const RuntimeValueStore &,
                                      const ReferenceCleanupLedger &)>
                       observe) {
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
  ReferenceExecutionControls controls{100000, {}, true};
  FinalObservation final;
  controls.finalInspector = [&](const RuntimeValueStore &store,
                                const ReferenceCleanupLedger &ledger) {
    final.sawFinal = true;
    final.liveStrings = store.liveStringPayloadCount();
    final.activeDuties = ledger.activeCount();
    if (observe)
      observe(store, ledger);
  };
  auto execution = readiness.ready()
                       ? executeReferenceProgram(preparation,
                                                 *readiness.certificate,
                                                 controls)
                       : ReferenceExecutionResult{};
  return ProgramRun{std::move(analysis), std::move(preparation),
                    std::move(readiness), std::move(execution),
                    std::move(sink.captured), std::move(final)};
}

[[nodiscard]] ProgramRun runProgram(std::string_view source) {
  return runProgramObserved(source, nullptr);
}

[[nodiscard]] std::size_t countTrace(const ProgramRun &run,
                                     ReferenceTraceEventKind kind) {
  std::size_t count = 0;
  for (const auto &event : run.execution.trace)
    if (event.kind == kind)
      ++count;
  return count;
}

[[nodiscard]] bool hasDiagnostic(const SourceProgramSemanticAnalysis &program,
                                 SourceDiagnosticKind kind) {
  for (const auto &function : program.analysis().program.functions)
    for (const auto &diagnostic : function.diagnostics)
      if (diagnostic.kind == kind)
        return true;
  return false;
}

// Shared observation prelude: handle-eliminate the CURRENT value of a
// persistent binding and print its derived class + payload.
constexpr std::string_view kObserve = R"duj(
    handle x
    case Rational r
        println($"Q {r}")
    case Irrational i
        println($"I {i}")
    end
)duj";

} // namespace

int main() {
  bool ok = true;

  // CERT-D2-1: a bare declaration creates an EMPTY slot (U) - no
  // RuntimeValueInstance, nothing printable - and execution continues
  // normally.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Rational ? Irrational x\n"
        "    println(\"declared\")\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.readiness.ready());
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "declared\n");
  }

  // CERT-D2-2/3: U -> Q and U -> I initialization, with the active
  // class derived from the store type through handle elimination. The
  // reverse declaration spelling Irrational ? Rational y is the SAME
  // canonical domain.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Rational ? Irrational x\n"
        "    x = sqrt(4)" +
        std::string(kObserve) +
        "    Irrational ? Rational y\n"
        "    y = sqrt(2)\n"
        "    handle y\n"
        "    case Rational r\n"
        "        println(\"unexpected\")\n"
        "    case Irrational i\n"
        "        println($\"rev I {i}\")\n"
        "    end\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "Q 2\nrev I sqrt(2)\n");
  }

  // CERT-D2-4: declaration with initializer + multi-declarator form.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Rational ? Irrational x = sqrt(4), y = sqrt(2)\n"
        "    handle x\n"
        "    case Rational r\n"
        "        println($\"x Q {r}\")\n"
        "    case Irrational i\n"
        "        println(\"unexpected\")\n"
        "    end\n"
        "    handle y\n"
        "    case Rational r\n"
        "        println(\"unexpected\")\n"
        "    case Irrational i\n"
        "        println($\"y I {i}\")\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "x Q 2\ny I sqrt(2)\n");
  }

  // CERT-D2-5: the full legal transition matrix across two bindings:
  // Q -> Q, Q -> I (x) and I -> I, I -> Q (y). Every reassignment is
  // observed through handle elimination AFTER the commit.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Rational ? Irrational x\n"
        "    Rational ? Irrational y\n"
        "    x = sqrt(4)\n"
        "    y = sqrt(2)\n"
        "    x = sqrt(9)\n"
        "    y = sqrt(8)" +
        std::string(kObserve) +
        "    x = sqrt(2)\n"
        "    y = sqrt(16)\n"
        "    handle x\n"
        "    case Rational r\n"
        "        println(\"unexpected\")\n"
        "    case Irrational i\n"
        "        println($\"x now I {i}\")\n"
        "    end\n"
        "    handle y\n"
        "    case Rational r\n"
        "        println($\"y now Q {r}\")\n"
        "    case Irrational i\n"
        "        println(\"unexpected\")\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "Q 3\nx now I sqrt(2)\ny now Q 4\n");
  }

  // CERT-D2-6: a handle case binder over a binding READ owns a FRESH
  // Copy instance (frozen exact immutable Copy semantics): one Copy
  // trace event per binder-ful elimination, source slot untouched.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Rational ? Irrational x\n"
        "    x = sqrt(4)" +
        std::string(kObserve) +
        std::string(kObserve) +
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "Q 2\nQ 2\n");
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Copy) == 2);
  }

  // CERT-D2-7 (transactional): an assignment whose RHS evaluation
  // fails (ERROR alternative from `try`) propagates WITHOUT touching
  // the destination slot: the callee unwinds cleanly (no fault, empty
  // ledger) and the caller's own binding keeps its exact value/class -
  // the old state survives a failed assignment.
  {
    auto run = runProgram(
        "function maybe(Bool fail) -> Rational ? String!\n"
        "    if fail\n"
        "        \"boom\"\n"
        "    else\n"
        "        sqrt(4)\n"
        "    end\n"
        "end\n"
        "\n"
        "function attempt() -> Unit ? String!\n"
        "    Rational ? Irrational x = sqrt(9)\n"
        "    x = try maybe(true)\n"
        "    println(\"unreachable\")\n"
        "end\n"
        "\n"
        "function main() -> Unit\n"
        "    Rational ? Irrational kept = sqrt(9)\n"
        "    handle attempt()\n"
        "    case Unit\n"
        "        println(\"unexpected\")\n"
        "    case String! error\n"
        "        println($\"caught {error}\")\n"
        "    end\n"
        "    handle kept\n"
        "    case Rational r\n"
        "        println($\"kept Q {r}\")\n"
        "    case Irrational i\n"
        "        println(\"unexpected\")\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "caught boom\nkept Q 3\n");
    ok &= expect(run.final.sawFinal);
    ok &= expect(run.final.liveStrings == 0);
    ok &= expect(run.final.activeDuties == 0);
  }

  // CERT-D2-8: a persistent binding declared inside a loop body begins
  // EVERY lexical lifetime Empty again (no occupied-slot fault, no
  // stale Q/I from the previous iteration).
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    while Int64 i = 0; i < 3\n"
        "        Rational ? Irrational y\n"
        "        y = sqrt(9)\n"
        "        handle y\n"
        "        case Rational r\n"
        "            println($\"iter Q {r}\")\n"
        "        case Irrational v\n"
        "            println(\"unexpected\")\n"
        "        end\n"
        "        i += 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "iter Q 3\niter Q 3\niter Q 3\n");
    ok &= expect(run.final.sawFinal);
    ok &= expect(run.final.activeDuties == 0);
  }

  // CERT-D2-9 (static): reading a still-U binding is rejected through
  // the ordinary uninitialized-binding authority. U is never a value.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Rational ? Irrational x\n"
        "    println(x)\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() !=
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(hasDiagnostic(
        run.analysis, SourceDiagnosticKind::UseOfUninitializedBinding));
  }

  // CERT-D2-10 (static): a value whose class is outside the declared
  // domain is rejected - Int64 is not a domain member.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Rational ? Irrational x\n"
        "    x = 1\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() !=
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(hasDiagnostic(run.analysis,
                               SourceDiagnosticKind::AssignmentTypeMismatch));
  }

  // CERT-D3-1 (D3): an unresolved exact classification fork is
  // ABSORBED by the declared domain - both runtime classes, determined
  // by the authoritative store type at elimination. sqrt(2)*sqrt(2)
  // is exactly 2 (Rational); sqrt(2)*sqrt(3) is exactly sqrt(6)
  // (Irrational).
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Rational ? Irrational x\n"
        "    x = sqrt(2) * sqrt(2)" +
        std::string(kObserve) +
        "    x = sqrt(2) * sqrt(3)" +
        std::string(kObserve) +
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "Q 2\nI sqrt(6)\n");
  }

  // CERT-D3-2 (D3): fork absorption at declaration initialization, and
  // fork-derived cross-class reassignment (Q -> I -> Q through forks).
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Rational ? Irrational x = sqrt(3) * sqrt(3)" +
        std::string(kObserve) +
        "    x = sqrt(2) * sqrt(3)" +
        std::string(kObserve) +
        "    x = sqrt(2) * sqrt(2)" +
        std::string(kObserve) +
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "Q 3\nI sqrt(6)\nQ 2\n");
  }

  // CERT-D3-3 (D3): a call whose declared contract is exactly
  // Rational ? Irrational absorbs through the SAME lane; a
  // domain-to-domain assignment (y = x) is the precise Copy transfer
  // (fresh identity, same class).
  {
    auto run = runProgram(
        "function roll(Bool pick) -> Rational ? Irrational\n"
        "    if pick\n"
        "        sqrt(4)\n"
        "    else\n"
        "        sqrt(2)\n"
        "    end\n"
        "end\n"
        "\n"
        "function main() -> Unit\n"
        "    Rational ? Irrational x\n"
        "    x = roll(true)" +
        std::string(kObserve) +
        "    Rational ? Irrational y\n"
        "    y = x\n"
        "    handle y\n"
        "    case Rational r\n"
        "        println($\"y Q {r}\")\n"
        "    case Irrational i\n"
        "        println(\"unexpected\")\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "Q 2\ny Q 2\n");
  }

  // CERT-D3-4 (static): the SAME unresolved fork remains rejected in
  // every ordinary context - target-domain absorption did NOT weaken
  // the frozen fork rule. The expected type of a declaration must not
  // filter it, and print stays an ordinary context.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Rational r = sqrt(2) * sqrt(3)\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() !=
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(hasDiagnostic(
        run.analysis, SourceDiagnosticKind::UnresolvedResultAlternatives));
  }
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    println(sqrt(2) * sqrt(3))\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() !=
                 CompilationUnitCheckStatus::Valid);
  }
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Int64 i = 0\n"
        "    i = sqrt(2) * sqrt(3)\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() !=
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(hasDiagnostic(
        run.analysis, SourceDiagnosticKind::UnresolvedResultAlternatives));
  }

  // CERT-D2-12 (static): handle over an ORDINARY binding keeps the
  // frozen rejection - Gate D did not relax the invocation authority.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Int64 i\n"
        "    i = 1\n"
        "    handle i\n"
        "    case Int64 v\n"
        "        println(v)\n"
        "    end\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() !=
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(hasDiagnostic(
        run.analysis, SourceDiagnosticKind::UnresolvedResultAlternatives));
  }

  // -----------------------------------------------------------------
  // D4: reassignment / ownership / cleanup stress. Exact classes are
  // {Copy, no-cleanup}: every overwrite retires the old production entry
  // exactly once (retireOwnedTree fails CLOSED on a double retirement,
  // so execution Normal is itself the no-double-retirement certificate),
  // the ledger never carries a duty for them, and the payload reference
  // of every retired identity is dropped with its entry.
  // -----------------------------------------------------------------

  // CERT-D4-1: repeated class crossings Q -> I -> Q -> ... including
  // fork-derived commits. 12 successful commits into ONE slot; the
  // active class follows store.typeOf(current value) at the end.
  // Phase 2 re-runs the identical deterministic program and proves
  // through the TEST-ONLY store hook that EVERY identity ever
  // committed into the slot has left the live production store
  // (retired exactly once + frame teardown retired the last) - no
  // leaked ownership obligation, no stale ValueInstance in the slot.
  constexpr std::string_view kCrossingSource =
      "function main() -> Unit\n"
      "    Rational ? Irrational x = sqrt(4)\n"
      "    x = sqrt(2)\n"
      "    x = sqrt(9)\n"
      "    x = sqrt(8)\n"
      "    x = sqrt(2) * sqrt(2)\n"
      "    x = sqrt(2) * sqrt(3)\n"
      "    x = sqrt(16)\n"
      "    x = sqrt(3) * sqrt(3)\n"
      "    x = sqrt(5) * sqrt(2)\n"
      "    x = sqrt(25)\n"
      "    x = sqrt(7)\n"
      "    x = sqrt(36)\n"
      "    handle x\n"
      "    case Rational r\n"
      "        println($\"final Q {r}\")\n"
      "    case Irrational i\n"
      "        println($\"final I {i}\")\n"
      "    end\n"
      "end\n";
  std::vector<std::uint64_t> committedIds;
  {
    auto run = runProgram(kCrossingSource);
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "final Q 6\n");
    ok &= expect(run.final.sawFinal);
    ok &= expect(run.final.liveStrings == 0);
    ok &= expect(run.final.activeDuties == 0);
    // The slot with the most BindingEstablished events is x's slot;
    // handle binders each hold one establishment.
    std::map<std::uint64_t, std::vector<std::uint64_t>> bySlot;
    for (const auto &event : run.execution.trace)
      if (event.kind == ReferenceTraceEventKind::BindingEstablished)
        bySlot[event.a].push_back(event.value);
    const std::vector<std::uint64_t> *densest = nullptr;
    for (const auto &[slot, values] : bySlot)
      if (densest == nullptr || values.size() > densest->size())
        densest = &values;
    ok &= expect(densest != nullptr && densest->size() == 12);
    if (densest != nullptr)
      committedIds = *densest;
  }
  {
    bool retirementHolds = true;
    auto run = runProgramObserved(
        kCrossingSource,
        [&](const RuntimeValueStore &store,
            const ReferenceCleanupLedger &) {
          // RM-R2: a retired identity keeps NO production store entry;
          // absence from the live store is the retirement evidence (the
          // ids came from this same run's BindingEstablished trace).
          for (const auto id : committedIds)
            retirementHolds =
                retirementHolds &&
                !store.contains(RuntimeValueInstanceId{id});
        });
    ok &= expect(run.execution.isNormal());
    ok &= expect(!committedIds.empty() && retirementHolds);
  }

  // CERT-D4-2: same-class replacement Q -> Q -> Q -> Q and
  // I -> I -> I -> I: each overwrite retires the previous owned value
  // exactly once; the class never leaves the declared domain.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Rational ? Irrational x = sqrt(4)\n"
        "    x = sqrt(9)\n"
        "    x = sqrt(16)\n"
        "    x = sqrt(25)\n"
        "    handle x\n"
        "    case Rational r\n"
        "        println($\"Q {r}\")\n"
        "    case Irrational i\n"
        "        println(\"unexpected\")\n"
        "    end\n"
        "    Rational ? Irrational y = sqrt(2)\n"
        "    y = sqrt(3)\n"
        "    y = sqrt(5)\n"
        "    y = sqrt(7)\n"
        "    handle y\n"
        "    case Rational r\n"
        "        println(\"unexpected\")\n"
        "    case Irrational i\n"
        "        println(\"I-class\")\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "Q 5\nI-class\n");
    ok &= expect(run.final.activeDuties == 0);
  }

  // CERT-D4-3: Copy identity law - y = x mints a FRESH ValueInstance
  // identity sharing the SAME immutable payload (trace Copy events are
  // fresh != source), and the two bindings are fully independent
  // afterwards (reassigning x never disturbs y).
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Rational ? Irrational x = sqrt(2)\n"
        "    Rational ? Irrational y\n"
        "    y = x\n"
        "    handle x\n"
        "    case Rational r\n"
        "        println(\"unexpected\")\n"
        "    case Irrational i\n"
        "        println($\"x I {i}\")\n"
        "    end\n"
        "    handle y\n"
        "    case Rational r\n"
        "        println(\"unexpected\")\n"
        "    case Irrational i\n"
        "        println($\"y I {i}\")\n"
        "    end\n"
        "    x = sqrt(4)\n"
        "    handle y\n"
        "    case Rational r\n"
        "        println(\"unexpected\")\n"
        "    case Irrational i\n"
        "        println($\"y still I {i}\")\n"
        "    end\n"
        "    handle x\n"
        "    case Rational r\n"
        "        println($\"x now Q {r}\")\n"
        "    case Irrational i\n"
        "        println(\"unexpected\")\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output ==
                 "x I sqrt(2)\ny I sqrt(2)\ny still I sqrt(2)\nx now Q 2\n");
    bool freshCopySeen = false;
    for (const auto &event : run.execution.trace)
      if (event.kind == ReferenceTraceEventKind::Copy &&
          event.value != event.a)
        freshCopySeen = true;
    ok &= expect(freshCopySeen);
  }

  // CERT-D4-4: the old owned value survives a failed assignment, in
  // value AND class, and the binding stays fully usable afterwards.
  // (The failing try propagates out of the callee without touching its
  // destination slot; the caller's own binding was never at risk and
  // continues the full transition matrix.)
  {
    auto run = runProgram(
        "function maybe(Bool fail) -> Rational ? String!\n"
        "    if fail\n"
        "        \"boom\"\n"
        "    else\n"
        "        sqrt(4)\n"
        "    end\n"
        "end\n"
        "\n"
        "function attempt() -> Unit ? String!\n"
        "    Rational ? Irrational x = sqrt(9)\n"
        "    x = try maybe(true)\n"
        "    println(\"unreachable\")\n"
        "end\n"
        "\n"
        "function main() -> Unit\n"
        "    Rational ? Irrational kept = sqrt(9)\n"
        "    handle attempt()\n"
        "    case Unit\n"
        "        println(\"unexpected\")\n"
        "    case String! error\n"
        "        println($\"caught {error}\")\n"
        "    end\n"
        "    handle kept\n"
        "    case Rational r\n"
        "        println($\"kept Q {r}\")\n"
        "    case Irrational i\n"
        "        println(\"unexpected\")\n"
        "    end\n"
        "    kept = sqrt(2)\n"
        "    handle kept\n"
        "    case Rational r\n"
        "        println(\"unexpected\")\n"
        "    case Irrational i\n"
        "        println($\"kept I {i}\")\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "caught boom\nkept Q 3\nkept I sqrt(2)\n");
    ok &= expect(run.final.sawFinal);
    ok &= expect(run.final.liveStrings == 0);
    ok &= expect(run.final.activeDuties == 0);
  }

  // -----------------------------------------------------------------
  // D5: loop re-entry + full lexical-lifetime matrix (D0 foundation x
  // Gate D binding). Every NEW lexical lifetime begins U / Empty even
  // if the previous iteration ended in Q or I; within one lifetime
  // assignments persist normally. Execution Normal across iterations
  // is itself the no-occupied-slot-fault certificate. Loop induction
  // is unconditionally advanced on every path (the one continue case
  // advances before continuing; the one break case exits
  // deterministically).
  // -----------------------------------------------------------------

  // Shared result producer for the case-body shapes.
  constexpr std::string_view kD5Produce =
      "function produce(Int64 value) -> Int64 ? String!\n"
      "    if value < 0\n"
      "        \"negative\"\n"
      "    else\n"
      "        value\n"
      "    end\n"
      "end\n"
      "\n";

  // CERT-D5-1 (loop body): declaration directly in the loop body with
  // ALTERNATING classes across iterations - each iteration's lifetime
  // starts Empty and commits independently.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    while Int64 i = 0; i < 3\n"
        "        Rational ? Irrational y\n"
        "        if i == 1\n"
        "            y = sqrt(2)\n"
        "        else\n"
        "            y = sqrt(4)\n"
        "        end\n"
        "        handle y\n"
        "        case Rational r\n"
        "            println($\"{i} Q {r}\")\n"
        "        case Irrational v\n"
        "            println($\"{i} I {v}\")\n"
        "        end\n"
        "        i += 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "0 Q 2\n1 I sqrt(2)\n2 Q 2\n");
    ok &= expect(run.final.activeDuties == 0);
  }

  // CERT-D5-2/3 (if branch / else branch inside a loop): distinct
  // branch lifetimes never contaminate one another across iterations.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    while Int64 i = 0; i < 2\n"
        "        if i == 0\n"
        "            Rational ? Irrational a\n"
        "            a = sqrt(4)\n"
        "            handle a\n"
        "            case Rational r\n"
        "                println($\"if Q {r}\")\n"
        "            case Irrational v\n"
        "                println(\"unexpected\")\n"
        "            end\n"
        "        else\n"
        "            Rational ? Irrational b\n"
        "            b = sqrt(2)\n"
        "            handle b\n"
        "            case Rational r\n"
        "                println(\"unexpected\")\n"
        "            case Irrational v\n"
        "                println($\"else I {v}\")\n"
        "            end\n"
        "        end\n"
        "        i += 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "if Q 2\nelse I sqrt(2)\n");
  }

  // CERT-D5-4 (ResultHandler case body inside a loop): the case-body
  // domain local belongs to the loop iteration's lexical lifetime.
  {
    auto run = runProgram(
        std::string(kD5Produce) +
        "function main() -> Unit\n"
        "    while Int64 i = 0; i < 3\n"
        "        handle produce(i)\n"
        "        case Int64 value\n"
        "            Rational ? Irrational y\n"
        "            y = sqrt(4)\n"
        "            handle y\n"
        "            case Rational r\n"
        "                println($\"case {i} Q {r}\")\n"
        "            case Irrational v\n"
        "                println(\"unexpected\")\n"
        "            end\n"
        "        case String! error\n"
        "            println(error)\n"
        "        end\n"
        "        i += 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "case 0 Q 2\ncase 1 Q 2\ncase 2 Q 2\n");
  }

  // CERT-D5-5 (nested ResultHandler inside a loop): the inner case
  // body's domain local is fresh on every pass.
  {
    auto run = runProgram(
        std::string(kD5Produce) +
        "function main() -> Unit\n"
        "    while Int64 i = 0; i < 2\n"
        "        handle produce(i)\n"
        "        case Int64 value\n"
        "            handle produce(value)\n"
        "            case Int64 inner\n"
        "                Rational ? Irrational y\n"
        "                y = sqrt(9)\n"
        "                handle y\n"
        "                case Rational r\n"
        "                    println($\"inner {i} Q {r}\")\n"
        "                case Irrational v\n"
        "                    println(\"unexpected\")\n"
        "                end\n"
        "            case String! error2\n"
        "                println(error2)\n"
        "            end\n"
        "        case String! error\n"
        "            println(error)\n"
        "        end\n"
        "        i += 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "inner 0 Q 3\ninner 1 Q 3\n");
  }

  // CERT-D5-6 (nested loop ownership boundary): the outer loop owns
  // the outer local, the inner loop owns its own - each discharged by
  // its own authority, neither absorbing the other's.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    while Int64 i = 0; i < 2\n"
        "        Rational ? Irrational outer\n"
        "        outer = sqrt(4)\n"
        "        while Int64 j = 0; j < 2\n"
        "            Rational ? Irrational inner\n"
        "            inner = sqrt(9)\n"
        "            handle inner\n"
        "            case Rational r\n"
        "                println($\"i{i} j{j} Q {r}\")\n"
        "            case Irrational v\n"
        "                println(\"unexpected\")\n"
        "            end\n"
        "            j += 1\n"
        "        end\n"
        "        handle outer\n"
        "        case Rational r\n"
        "            println($\"outer Q {r}\")\n"
        "        case Irrational v\n"
        "            println(\"unexpected\")\n"
        "        end\n"
        "        i += 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output ==
                 "i0 j0 Q 3\ni0 j1 Q 3\nouter Q 2\ni1 j0 Q 3\ni1 j1 Q 3\nouter Q 2\n");
  }

  // CERT-D5-7 (alternating case paths + persistence within ONE
  // lifetime): declared before the handle, assigned inside DIFFERENT
  // case bodies on different iterations, read after - one lifetime,
  // normal persistence, fresh Empty on re-entry.
  {
    auto run = runProgram(
        "function pick(Int64 i) -> Int64 ? String!\n"
        "    if i == 1\n"
        "        \"odd\"\n"
        "    else\n"
        "        i * 10\n"
        "    end\n"
        "end\n"
        "\n"
        "function main() -> Unit\n"
        "    while Int64 i = 0; i < 3\n"
        "        Rational ? Irrational y\n"
        "        handle pick(i)\n"
        "        case Int64 value\n"
        "            y = sqrt(4)\n"
        "        case String! error\n"
        "            y = sqrt(2)\n"
        "        end\n"
        "        handle y\n"
        "        case Rational r\n"
        "            println($\"{i} Q {r}\")\n"
        "        case Irrational v\n"
        "            println($\"{i} I {v}\")\n"
        "        end\n"
        "        i += 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "0 Q 2\n1 I sqrt(2)\n2 Q 2\n");
  }

  // CERT-D5-8 (fork absorption per iteration): the initializer absorb
  // works on every fresh lifetime.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    while Int64 i = 0; i < 2\n"
        "        Rational ? Irrational y = sqrt(2) * sqrt(2)\n"
        "        handle y\n"
        "        case Rational r\n"
        "            println($\"fork {i} Q {r}\")\n"
        "        case Irrational v\n"
        "            println(\"unexpected\")\n"
        "        end\n"
        "        i += 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "fork 0 Q 2\nfork 1 Q 2\n");
  }

  // CERT-D5-9 (continue and break edges): the loop's continue/break
  // discharge covers domain locals exactly like ordinary locals.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    while Int64 i = 0; i < 4\n"
        "        Rational ? Irrational y\n"
        "        y = sqrt(4)\n"
        "        if i == 2\n"
        "            i += 1\n"
        "            continue\n"
        "        end\n"
        "        handle y\n"
        "        case Rational r\n"
        "            println($\"keep {i} Q {r}\")\n"
        "        case Irrational v\n"
        "            println(\"unexpected\")\n"
        "        end\n"
        "        i += 1\n"
        "    end\n"
        "    while Int64 i = 0; i < 10\n"
        "        Rational ? Irrational z\n"
        "        z = sqrt(2)\n"
        "        if i == 1\n"
        "            break\n"
        "        end\n"
        "        handle z\n"
        "        case Rational r\n"
        "            println(\"unexpected\")\n"
        "        case Irrational v\n"
        "            println($\"b {i} I {v}\")\n"
        "        end\n"
        "        i += 1\n"
        "    end\n"
        "    println(\"done\")\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output ==
                 "keep 0 Q 2\nkeep 1 Q 2\nkeep 3 Q 2\nb 0 I sqrt(2)\ndone\n");
    ok &= expect(run.final.sawFinal);
    ok &= expect(run.final.activeDuties == 0);
  }

  // CERT-D5-10 (shadowing, ordinary rules unchanged): a nested-scope
  // domain declaration shadows the outer binding exactly like an
  // ordinary declaration would; the outer value/class is intact after
  // the branch.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Rational ? Irrational x\n"
        "    x = sqrt(4)\n"
        "    if true\n"
        "        Rational ? Irrational x\n"
        "        x = sqrt(2)\n"
        "        handle x\n"
        "        case Rational r\n"
        "            println(\"unexpected\")\n"
        "        case Irrational i\n"
        "            println($\"inner I {i}\")\n"
        "        end\n"
        "    end\n"
        "    handle x\n"
        "    case Rational r\n"
        "        println($\"outer Q {r}\")\n"
        "    case Irrational i\n"
        "        println(\"unexpected\")\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "inner I sqrt(2)\nouter Q 2\n");
  }

  // CERT-G7-1: flow-sensitive ordinary reads do not redefine the Gate D
  // classification protocol. Even on singleton Q/I paths, `handle x` still
  // accepts and eliminates the complete permanent declared domain. Direct
  // forwarding retains the same declared Rational ? Irrational result
  // protocol, and a narrowed assignment may still absorb an unresolved fork.
  {
    auto run = runProgram(
        "function choose(Bool rational) -> Rational ? Irrational\n"
        "    if rational\n"
        "        sqrt(4)\n"
        "    else\n"
        "        sqrt(2)\n"
        "    end\n"
        "end\n"
        "\n"
        "function forward(Bool rational) -> Rational ? Irrational\n"
        "    Rational ? Irrational value = choose(rational)\n"
        "    if value.istype(Rational)\n"
        "        return value\n"
        "    end\n"
        "    value\n"
        "end\n"
        "\n"
        "function main() -> Unit\n"
        "    Rational ? Irrational x = sqrt(4)\n"
        "    if x.istype(Rational)\n"
        "        Rational snapshot = x\n"
        "        x = sqrt(2)\n"
        "        println($\"snapshot {snapshot}\")\n"
        "        handle x\n"
        "        case Rational r\n"
        "            println(\"unexpected\")\n"
        "        case Irrational i\n"
        "            println($\"narrow I {i}\")\n"
        "        end\n"
        "        x = sqrt(2) * sqrt(2)\n"
        "    end\n"
        "    handle x\n"
        "    case Rational r\n"
        "        println($\"fork Q {r}\")\n"
        "    case Irrational i\n"
        "        println(\"unexpected\")\n"
        "    end\n"
        "    handle forward(true)\n"
        "    case Rational r\n"
        "        println($\"forward Q {r}\")\n"
        "    case Irrational i\n"
        "        println(\"unexpected\")\n"
        "    end\n"
        "    handle forward(false)\n"
        "    case Rational r\n"
        "        println(\"unexpected\")\n"
        "    case Irrational i\n"
        "        println($\"forward I {i}\")\n"
        "    end\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.readiness.ready());
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output ==
                 "snapshot 2\nnarrow I sqrt(2)\nfork Q 2\n"
                 "forward Q 2\nforward I sqrt(2)\n");
    bool freshCopySeen = false;
    for (const auto &event : run.execution.trace)
      if (event.kind == ReferenceTraceEventKind::Copy &&
          event.value != event.a)
        freshCopySeen = true;
    ok &= expect(freshCopySeen);
    ok &= expect(run.final.sawFinal);
    ok &= expect(run.final.liveStrings == 0);
    ok &= expect(run.final.activeDuties == 0);
  }

  // CERT-G7-2: `try` keeps its frozen propagation and transactional
  // assignment law inside a narrowed branch. The error exits the callee; the
  // still-owned Q value is torn down once, and no cleanup duty or String
  // payload leaks from the handled result.
  {
    auto run = runProgram(
        "function maybe(Bool fail) -> Rational ? String!\n"
        "    if fail\n"
        "        \"gate-g7\"\n"
        "    else\n"
        "        sqrt(4)\n"
        "    end\n"
        "end\n"
        "\n"
        "function attempt() -> Unit ? String!\n"
        "    Rational ? Irrational x = sqrt(9)\n"
        "    if x.istype(Rational)\n"
        "        x = try maybe(true)\n"
        "    end\n"
        "    println(\"unreachable\")\n"
        "end\n"
        "\n"
        "function main() -> Unit\n"
        "    handle attempt()\n"
        "    case Unit\n"
        "        println(\"unexpected\")\n"
        "    case String! error\n"
        "        println($\"caught {error}\")\n"
        "    end\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.readiness.ready());
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "caught gate-g7\n");
    ok &= expect(run.final.sawFinal);
    ok &= expect(run.final.liveStrings == 0);
    ok &= expect(run.final.activeDuties == 0);
  }

  if (!ok)
    return 1;
  std::cout << "EXACT_CLASS_DOMAIN_EXECUTION_PASS assertions="
            << assertionCount << "\n";
  return 0;
}
