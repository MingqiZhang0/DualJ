#include "DualJ/Runtime/ReferenceExecutor.h"
#include "DualJ/Runtime/ReferenceExecutionContext.h"
#include "DualJ/Runtime/RuntimeOutputSink.h"
#include "DualJ/Source/ProductionSourceDiscardabilityAuthority.h"
#include "DualJ/Source/StandardHostCallables.h"

#include <cstdint>
#include <iostream>
#include <optional>
#include <source_location>
#include <string>
#include <string_view>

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
  ReferenceExecutionControls controls{100000, {}, true};
  FinalObservation final;
  controls.finalInspector = [&](const RuntimeValueStore &store,
                                const ReferenceCleanupLedger &ledger) {
    final.sawFinal = true;
    final.liveStrings = store.liveStringPayloadCount();
    final.activeDuties = ledger.activeCount();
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

  if (!ok)
    return 1;
  std::cout << "EXACT_CLASS_DOMAIN_EXECUTION_PASS assertions="
            << assertionCount << "\n";
  return 0;
}
