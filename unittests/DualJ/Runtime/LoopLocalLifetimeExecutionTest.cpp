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
#include <vector>

// DualJ 0.0.1 loop-local runtime declaration lifetime certificates.
// A declaration inside a while body re-establishes its binding on
// EVERY body execution: the reference executor discharges the loop's
// own loop-local slots (retire-if-present, then Empty) at the loop
// back-edge, at `continue`, and at a break exit, so the next
// iteration declares into an Empty slot instead of faulting with
// "declaration into an occupied slot".
//
// Every certificate uses REAL source through the production chain:
//
//   parse -> semantic analysis (production discardability + standard
//   host callables) -> prepareReferenceProgram -> readiness ->
//   executeReferenceProgram / invokeValidatedCallable
//
//   CERT-L1 fibonacci with per-iteration `Int64 next` declaration
//            (the acceptance-test failure): fibonacci(10) == 55 via
//            direct invocation and the production entry path
//   CERT-L2 `continue` with a loop-local declaration (10)
//   CERT-L3 nested loop `break` with a loop-local declaration: the
//            enclosing loop re-enters the nested body (2)
//   CERT-L4 loop-local String declaration + assignment, three
//            iterations: exactly one cleanup per back-edge (3)
//   CERT-L5 conditionally-declared loop-local: the untaken branch
//            leaves an Empty slot; discharge is a no-op (2)
//   CERT-L6 nested loop `break` with a loop-local String: the break
//            discharge releases the payload before re-entry (2
//            cleanups, ledger empty at termination)
//   CERT-L7 (R1) bare `return` from the body with a Copy loop-local:
//            the Return outcome propagates unchanged to callable/frame
//            unwind - NO loop-level discharge - execution Normal
//   CERT-L8 (R2) bare `return` with a String loop-local: frame
//            teardown is the single cleanup authority - payload
//            released exactly once, final live payloads/duties = 0
//   CERT-L9 (R3) `return` from an `if` branch inside the body:
//            While -> If child scope -> Return -> callable unwind
//            still releases the loop-local exactly once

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
    std::cerr << "failed loop-local-lifetime assertion at "
              << location.line() << "\n";
  return condition;
}

// Host sink capture: the SAME generic host boundary the tool driver
// implements, captured for deterministic assertions.
class CapturedSink final : public RuntimeOutputSink {
public:
  // Gate B.1: the ONE output primitive.
  void writeUtf8(std::string_view bytes) override {
    captured.append(bytes.data(), bytes.size());
  }
  std::string captured;
};

// Final live-state observation via the TEST-ONLY finalInspector hook:
// certifies the loop-local String occupant is gone after teardown.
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

[[nodiscard]] std::optional<CallableSymbolId>
findSymbol(const SourceProgramSemanticAnalysis &program,
           std::string_view name) {
  for (const auto &declaration : program.analysis().program.lexical.declarations)
    if (declaration.kind == SourceLexicalDeclarationKind::FunctionSymbol &&
        declaration.name == name && declaration.symbol.has_value())
      return declaration.symbol;
  return std::nullopt;
}

[[nodiscard]] std::optional<std::int64_t>
invokeInt64(const ReferenceProgramPreparation &preparation,
            CallableSymbolId symbol,
            std::initializer_list<ReferenceValidatedArgument> arguments,
            std::uint64_t maxSteps) {
  const ReferenceExecutionControls controls{maxSteps, {}, false};
  auto result =
      invokeValidatedCallable(preparation, symbol, arguments, controls);
  if (!result.isNormal() || !result.value.has_value() ||
      result.value->kind != ReferenceValidatedArgument::Kind::Int64)
    return std::nullopt;
  return result.value->int64Value;
}

// One shared unit: every callable is prepared from the same analysis,
// and main() covers the production entry path with output "55\n".
constexpr std::string_view source = R"duj(
function fibonacci(Int64 n) -> Int64
    Int64 a
    a = 0

    Int64 b
    b = 1

    Int64 i
    i = 0

    while i < n
        Int64 next
        next = a + b

        a = b
        b = next

        i = i + 1
    end

    a
end

function continue_local() -> Int64
    s = 0
    i = 0
    while i < 4
        i = i + 1
        Int64 t
        t = i
        s = s + t
        continue
    end
    s
end

function nested_break() -> Int64
    i = 0
    s = 0
    while i < 2
        j = 0
        while j < 3
            Int64 x
            x = 1
            s = s + x
            j = j + 1
            break
        end
        i = i + 1
    end
    s
end

function conditional_local() -> Int64
    i = 0
    s = 0
    while i < 4
        if i < 2
            Int64 x
            x = 1
            s = s + x
        end
        i = i + 1
    end
    s
end

function main() -> Unit
    println(fibonacci(10))
end
)duj";

[[nodiscard]] ProgramRun runFixture() { return runProgram(source); }

} // namespace

int main() {
  bool ok = true;

  // CERT-L1: the acceptance-test Fibonacci program. Without the
  // back-edge discharge, iteration two faults with "declaration
  // into an occupied slot".
  {
    const auto run = runFixture();
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.readiness.ready());
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "55\n");
    const auto fibonacci = findSymbol(run.analysis, "fibonacci");
    ok &= expect(fibonacci.has_value());
    if (fibonacci.has_value()) {
      const auto value = invokeInt64(run.preparation, *fibonacci,
                                     {ReferenceValidatedArgument::int64(10)},
                                     100000);
      ok &= expect(value.has_value() && *value == 55);
    }
  }

  // CERT-L2: `continue` reaches the condition with the loop-local
  // discharged; s accumulates 1+2+3+4 = 10.
  {
    const auto run = runFixture();
    const auto symbol = findSymbol(run.analysis, "continue_local");
    ok &= expect(symbol.has_value());
    if (symbol.has_value()) {
      const auto value = invokeInt64(run.preparation, *symbol, {}, 100000);
      ok &= expect(value.has_value() && *value == 10);
    }
  }

  // CERT-L3: a break exit discharges the nested loop's locals so the
  // enclosing loop's next pass re-declares into an Empty slot (2).
  {
    const auto run = runFixture();
    const auto symbol = findSymbol(run.analysis, "nested_break");
    ok &= expect(symbol.has_value());
    if (symbol.has_value()) {
      const auto value = invokeInt64(run.preparation, *symbol, {}, 100000);
      ok &= expect(value.has_value() && *value == 2);
    }
  }

  // CERT-L5: a conditionally-declared loop-local leaves an Empty slot
  // when the branch is untaken; the discharge is a no-op there (2).
  {
    const auto run = runFixture();
    const auto symbol = findSymbol(run.analysis, "conditional_local");
    ok &= expect(symbol.has_value());
    if (symbol.has_value()) {
      const auto value = invokeInt64(run.preparation, *symbol, {}, 100000);
      ok &= expect(value.has_value() && *value == 2);
    }
  }

  // CERT-L4: a loop-local String declaration + assignment across
  // three iterations: each back-edge discharge retires the owned
  // payload exactly once, and the ledger is empty at termination.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    c = 0\n"
        "    while c < 3\n"
        "        String s\n"
        "        s = \"temp\"\n"
        "        c = c + 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.execution.isNormal());
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 3);
  }

  // CERT-L6: a break exit discharges a loop-local String before the
  // enclosing loop re-enters the nested body: one cleanup per break
  // exit (2) and an empty ledger at termination.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    i = 0\n"
        "    while i < 2\n"
        "        j = 0\n"
        "        while j < 3\n"
        "            String s\n"
        "            s = \"temp\"\n"
        "            j = j + 1\n"
        "            break\n"
        "        end\n"
        "        i = i + 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.execution.isNormal());
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 2);
  }

  // CERT-L7 (R1): bare `return` with a Copy loop-local. The Return
  // outcome propagates unchanged out of the While (the executor must
  // NOT discharge at the Return edge - frame teardown owns cleanup).
  // No occupied-slot fault, no cleanup events (Copy Int64 has none),
  // execution Normal.
  {
    auto run = runProgram(
        "function f() -> Unit\n"
        "    Int64 i\n"
        "    i = 0\n"
        "    while i < 10\n"
        "        Int64 x\n"
        "        x = i\n"
        "        return\n"
        "    end\n"
        "end\n"
        "\n"
        "function main() -> Unit\n"
        "    f()\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.readiness.ready());
    ok &= expect(run.execution.isNormal());
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 0);
  }

  // CERT-L8 (R2): bare `return` with a String loop-local. The Return
  // outcome skips the loop back-edge discharge; callable frame
  // teardown is the single cleanup authority and releases the
  // payload exactly once (1 Cleanup). Final live payloads/duties are
  // zero; the ledger-empty gate inside executeReferenceProgram passed
  // (execution Normal), which also proves no double release.
  {
    auto run = runProgram(
        "function f() -> Unit\n"
        "    Int64 i\n"
        "    i = 0\n"
        "    while i < 10\n"
        "        String s\n"
        "        s = \"hello\"\n"
        "        return\n"
        "    end\n"
        "end\n"
        "\n"
        "function main() -> Unit\n"
        "    f()\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.readiness.ready());
    ok &= expect(run.execution.isNormal());
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 1);
    ok &= expect(run.final.sawFinal);
    ok &= expect(run.final.liveStrings == 0);
    ok &= expect(run.final.activeDuties == 0);
  }

  // CERT-L9 (R3): `return` from an `if` branch inside the loop body.
  // While -> If child scope -> Return -> callable unwind still
  // releases the loop-local exactly once through frame teardown.
  {
    auto run = runProgram(
        "function f() -> Unit\n"
        "    Int64 i\n"
        "    i = 0\n"
        "    while i < 10\n"
        "        String s\n"
        "        s = \"hello\"\n"
        "        if true\n"
        "            return\n"
        "        end\n"
        "    end\n"
        "end\n"
        "\n"
        "function main() -> Unit\n"
        "    f()\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.readiness.ready());
    ok &= expect(run.execution.isNormal());
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 1);
    ok &= expect(run.final.sawFinal);
    ok &= expect(run.final.liveStrings == 0);
    ok &= expect(run.final.activeDuties == 0);
  }

  // -----------------------------------------------------------------
  // D0: GENERIC loop re-entry x ResultHandler case-body lexical local
  // lifetime. A local declared in a case body belongs to the enclosing
  // loop iteration's lexical lifetime: the loop back-edge / continue /
  // break discharge must cover it, so the next iteration declares into
  // an Empty slot instead of faulting "declaration into an occupied
  // slot". These are ordinary Int64/String programs — no Gate D
  // semantics involved.
  // -----------------------------------------------------------------

  // Shared result producer for the D0 cases: Int64 NORMAL below the
  // limit, String! ERROR otherwise.
  constexpr std::string_view kProduce =
      "function produce(Int64 value) -> Int64 ? String!\n"
      "    if value < 0\n"
      "        \"negative\"\n"
      "    else\n"
      "        value\n"
      "    end\n"
      "end\n"
      "\n";

  // CERT-L10 (D0 base): case-body uninitialized local + later
  // assignment, three iterations. Before the traversal fix, iteration
  // 1 faulted with "declaration into an occupied slot".
  {
    auto run = runProgram(
        std::string(kProduce) +
        "function main() -> Unit\n"
        "    while Int64 i = 0; i < 3\n"
        "        handle produce(i)\n"
        "        case Int64 value\n"
        "            Int64 doubled\n"
        "            doubled = value * 2\n"
        "            println($\"iter {i} doubled = {doubled}\")\n"
        "        case String! error\n"
        "            println(error)\n"
        "        end\n"
        "        i += 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus() ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.readiness.ready());
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output ==
                 "iter 0 doubled = 0\n"
                 "iter 1 doubled = 2\n"
                 "iter 2 doubled = 4\n");
  }

  // CERT-L11 (D0): MULTIPLE uninitialized locals in one case body; all
  // must start fresh on every iteration.
  {
    auto run = runProgram(
        std::string(kProduce) +
        "function main() -> Unit\n"
        "    while Int64 i = 0; i < 3\n"
        "        handle produce(i)\n"
        "        case Int64 value\n"
        "            Int64 a\n"
        "            Int64 b\n"
        "            a = value + 1\n"
        "            b = a * 10\n"
        "            println($\"{a},{b}\")\n"
        "        case String! error\n"
        "            println(error)\n"
        "        end\n"
        "        i += 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "1,10\n2,20\n3,30\n");
  }

  // CERT-L12 (D0): ALTERNATING cases across iterations. Iterations 0/2
  // enter case A, iteration 1 enters case B; the second entry into case
  // A must not see stale occupancy from the first.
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
        "        handle pick(i)\n"
        "        case Int64 value\n"
        "            Int64 localA\n"
        "            localA = value + 1\n"
        "            println($\"A {localA}\")\n"
        "        case String! error\n"
        "            String localB\n"
        "            localB = error\n"
        "            println($\"B {localB}\")\n"
        "        end\n"
        "        i += 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "A 1\nB odd\nA 21\n");
  }

  // CERT-L13 (D0): `continue` from inside a case body discharges the
  // iteration's case-body locals through the loop's continue edge.
  // The induction variable advances BEFORE the continue so the loop
  // still terminates (continue must not skip the only i update).
  {
    auto run = runProgram(
        std::string(kProduce) +
        "function main() -> Unit\n"
        "    while Int64 i = 0; i < 4\n"
        "        handle produce(i)\n"
        "        case Int64 value\n"
        "            Int64 x\n"
        "            x = value\n"
        "            if x == 2\n"
        "                i += 1\n"
        "                continue\n"
        "            end\n"
        "            println($\"keep {x}\")\n"
        "        case String! error\n"
        "            println(error)\n"
        "        end\n"
        "        i += 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "keep 0\nkeep 1\nkeep 3\n");
  }

  // CERT-L14 (D0): `break` from inside a case body discharges the
  // loop's locals through the break exit; nothing leaks afterwards.
  {
    auto run = runProgram(
        std::string(kProduce) +
        "function main() -> Unit\n"
        "    while Int64 i = 0; i < 10\n"
        "        handle produce(i)\n"
        "        case Int64 value\n"
        "            Int64 x\n"
        "            x = value\n"
        "            if x == 2\n"
        "                break\n"
        "            end\n"
        "            println(x)\n"
        "        case String! error\n"
        "            println(error)\n"
        "        end\n"
        "        i += 1\n"
        "    end\n"
        "    println(\"done\")\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "0\n1\ndone\n");
    ok &= expect(run.final.sawFinal && run.final.activeDuties == 0);
  }

  // CERT-L15 (D0): NESTED handle inside a case body inside a loop. The
  // inner case body's local is owned by the SAME loop iteration and
  // must be fresh on every pass.
  {
    auto run = runProgram(
        std::string(kProduce) +
        "function main() -> Unit\n"
        "    while Int64 i = 0; i < 2\n"
        "        handle produce(i)\n"
        "        case Int64 value\n"
        "            handle produce(value)\n"
        "            case Int64 inner\n"
        "                Int64 local\n"
        "                local = inner + 1\n"
        "                println($\"inner {local}\")\n"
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
    ok &= expect(run.output == "inner 1\ninner 2\n");
  }

  // CERT-L16 (D0): nested loop inside a case body manages its OWN
  // locals (ownership boundary); the case body's own local is the outer
  // loop's responsibility.
  {
    auto run = runProgram(
        std::string(kProduce) +
        "function main() -> Unit\n"
        "    while Int64 i = 0; i < 2\n"
        "        handle produce(i)\n"
        "        case Int64 value\n"
        "            Int64 base\n"
        "            base = value * 10\n"
        "            while Int64 j = 0; j < 2\n"
        "                Int64 inner\n"
        "                inner = base + j\n"
        "                println($\"i{i} j{j} = {inner}\")\n"
        "                j += 1\n"
        "            end\n"
        "        case String! error\n"
        "            println(error)\n"
        "        end\n"
        "        i += 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output ==
                 "i0 j0 = 0\ni0 j1 = 1\ni1 j0 = 10\ni1 j1 = 11\n");
  }

  // CERT-L17 (D0): heap-backed String case-body local: one cleanup per
  // back-edge, zero live payloads/duties at teardown (no leak, no
  // double retirement).
  {
    auto run = runProgram(
        std::string(kProduce) +
        "function main() -> Unit\n"
        "    while Int64 i = 0; i < 3\n"
        "        handle produce(i)\n"
        "        case Int64 value\n"
        "            String s\n"
        "            s = $\"v{value}\"\n"
        "            println(s)\n"
        "        case String! error\n"
        "            println(error)\n"
        "        end\n"
        "        i += 1\n"
        "    end\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "v0\nv1\nv2\n");
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 3);
    ok &= expect(run.final.sawFinal);
    ok &= expect(run.final.liveStrings == 0);
    ok &= expect(run.final.activeDuties == 0);
  }

  // CERT-L18 (D0): `return` from inside a case body inside a loop: the
  // Return outcome skips the loop back-edge discharge; frame teardown
  // is the single cleanup authority for the String local.
  {
    auto run = runProgram(
        std::string(kProduce) +
        "function f() -> Unit\n"
        "    while Int64 i = 0; i < 10\n"
        "        handle produce(i)\n"
        "        case Int64 value\n"
        "            String s\n"
        "            s = \"hello\"\n"
        "            return\n"
        "        case String! error\n"
        "            println(error)\n"
        "        end\n"
        "        i += 1\n"
        "    end\n"
        "end\n"
        "\n"
        "function main() -> Unit\n"
        "    f()\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 1);
    ok &= expect(run.final.sawFinal);
    ok &= expect(run.final.liveStrings == 0);
    ok &= expect(run.final.activeDuties == 0);
  }

  if (!ok)
    return 1;
  std::cout << "LOOP_LOCAL_LIFETIME_EXECUTION_PASS assertions="
            << assertionCount << "\n";
  return 0;
}
