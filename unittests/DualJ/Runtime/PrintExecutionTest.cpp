// N2 Gate B: print/println end-to-end execution tests.
//
// Real .duj source -> semantic analysis -> preparation -> readiness ->
// ReferenceExecutor -> presentRuntimeValue (the ONE Presentation
// Authority) -> RuntimeOutputSink::writeUtf8 -> captured bytes.
//
// The USER-FROZEN byte laws under test:
//   print(x)   writes Present(x) and NOTHING else         (PRINT LAW)
//   println(x) writes Present(x) then exactly ONE LF      (PRINTLN LAW)
//   print("a\n") output-equivalent to println("a")        (NEWLINE LAW)
//   println never inspects for an existing trailing newline
//   presentation never approximates and never classifies

#include "DualJ/Runtime/ReferenceExecutor.h"
#include "DualJ/Runtime/ReferenceExecutionContext.h"
#include "DualJ/Runtime/RuntimeOutputSink.h"
#include "DualJ/Source/ProductionSourceDiscardabilityAuthority.h"
#include "DualJ/Source/StandardHostCallables.h"

#include <cstdint>
#include <iostream>
#include <source_location>
#include <string>
#include <string_view>
#include <vector>

using namespace dualj;
using namespace dualj::runtime;
using namespace dualj::source;
using namespace dualj::semantics;

namespace {

std::size_t assertions = 0;
std::size_t failures = 0;

bool expect(bool condition,
            std::source_location where = std::source_location::current()) {
  ++assertions;
  if (!condition) {
    ++failures;
    std::cerr << "failed print-execution assertion at " << where.line()
              << "\n";
  }
  return condition;
}

// Byte-exact capture sink: every write lands verbatim in `output`. The
// sink is deliberately stupid — no newline logic anywhere (PRINT LAW).
class CapturedSink final : public RuntimeOutputSink {
public:
  void writeUtf8(std::string_view bytes) override {
    output.append(bytes.data(), bytes.size());
  }
  std::string output;
};

struct ProgramRun {
  SourceProgramSemanticAnalysis analysis;
  ReferenceProgramPreparation preparation;
  SourceProgramExecutionReadiness readiness;
  ReferenceExecutionResult execution;
  std::string output;
};

// Runs a complete program through the real authority chain. When
// installOutputCapability is false, preparation receives NO output sink:
// the program-output capability is honestly absent.
[[nodiscard]] ProgramRun runProgram(std::string_view sourceText,
                                    bool installOutputCapability = true) {
  ProductionSourceDiscardabilityAuthority discardability;
  ConservativeSourceIterationAuthority iteration;
  const auto hostDeclarations = standardHostCallableDeclarations();
  const SourceSemanticAuthorities authorities{{}, discardability, iteration,
                                              hostDeclarations};
  auto analysis = analyzeDualJSourceProgramSemantics(sourceText, authorities);
  CapturedSink sink;
  // Gate B.1: the standard host-callable set is empty; there are no host
  // bindings. print/println need only the program-output capability.
  auto preparation = prepareReferenceProgram(
      analysis, {}, installOutputCapability ? &sink : nullptr);
  const ReferenceEngineCapabilityAuthority capability{preparation};
  auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
  ReferenceExecutionControls controls;
  controls.maxSteps = 100000;
  auto execution =
      readiness.ready()
          ? executeReferenceProgram(preparation, *readiness.certificate,
                                    controls)
          : ReferenceExecutionResult{};
  return ProgramRun{std::move(analysis), std::move(preparation),
                    std::move(readiness), std::move(execution),
                    std::move(sink.output)};
}

// Executes `body` as the statements of main() and asserts: source Valid,
// execution Normal, and the program output is EXACTLY `expected`
// (byte-for-byte; nothing appended, nothing withheld). `preamble` carries
// any helper functions the body needs.
void expectOutput(std::string_view body, const std::string &expected,
                  std::string_view preamble = "",
                  std::source_location where =
                      std::source_location::current()) {
  const std::string source = std::string(preamble) +
                             "function main() -> Unit\n" +
                             std::string(body) + "\nend\n";
  auto run = runProgram(source);
  if (!expect(run.analysis.unitStatus() == CompilationUnitCheckStatus::Valid,
              where))
    return;
  if (!expect(run.readiness.ready(), where))
    return;
  if (!expect(run.execution.isNormal(), where))
    return;
  if (run.output != expected) {
    std::cerr << "output mismatch at line " << where.line() << "\n  expected:";
    for (const unsigned char byte : expected)
      std::cerr << " " << std::hex << static_cast<unsigned>(byte);
    std::cerr << "\n  actual:  ";
    for (const unsigned char byte : run.output)
      std::cerr << " " << std::hex << static_cast<unsigned>(byte);
    std::cerr << std::dec << "\n";
    expect(false, where);
  }
}

} // namespace

int main() {
  // 15.1 basic: print appends NOTHING; println appends exactly one LF.
  expectOutput("    print(\"a\")", "a");            // 61
  expectOutput("    println(\"a\")", "a\n");         // 61 0A

  // 15.2 newline law: print("a\n") == println("a") == 61 0A.
  expectOutput("    print(\"a\\n\")", "a\n");        // 61 0A
  {
    auto viaPrint = runProgram(
        "function main() -> Unit\n    print(\"a\\n\")\nend\n");
    auto viaPrintln = runProgram(
        "function main() -> Unit\n    println(\"a\")\nend\n");
    expect(viaPrint.execution.isNormal() && viaPrintln.execution.isNormal());
    expect(viaPrint.output == viaPrintln.output);
    expect(viaPrint.output == "a\n");
  }

  // 15.3 prefix newline: 0A 61 and STOP — no trailing newline.
  expectOutput("    print(\"\\na\")", "\na");        // 0A 61

  // 15.4 println never inspects for an existing trailing newline:
  // println("a\n") is 61 0A 0A, always one ADDITIONAL newline.
  expectOutput("    println(\"a\\n\")", "a\n\n");    // 61 0A 0A

  // 15.5 empty String: print writes zero bytes; println writes one LF.
  expectOutput("    print(\"\")", "");
  expectOutput("    println(\"\")", "\n");           // 0A

  // 15.6 newline-only payloads.
  expectOutput("    print(\"\\n\")", "\n");          // 0A
  expectOutput("    println(\"\\n\")", "\n\n");      // 0A 0A

  // 15.7 sequential writes: print("A") print("B") println("C") print("D")
  // is exactly 41 42 43 0A 44 — no final newline.
  expectOutput(
      "    print(\"A\")\n    print(\"B\")\n    println(\"C\")\n    print(\"D\")",
      "ABC\nD");

  // 15.8 an empty print between output contributes nothing.
  expectOutput("    print(\"A\")\n    print(\"\")\n    print(\"B\")", "AB");

  // 16 value presentation through print: Int64 and Bool. (The grammar
  // has no negative literals; 0 - 7 is the Int64 subtraction.)
  expectOutput("    print(42)", "42");
  expectOutput("    println(0 - 7)", "-7\n");
  expectOutput("    print(true)", "true");
  expectOutput("    println(false)", "false\n");

  // 17 non-consuming print: a bound value prints repeatedly, unchanged.
  expectOutput("    Int64 n = 7\n    print(n)\n    print(n)\n    print(n)",
               "777");
  expectOutput(
      "    String s = \"hi\"\n    print(s)\n    println(s)\n    print(s)",
      "hihi\nhi");

  // Gate B.1: println_int is REMOVED from the Standard Environment. A
  // program calling it fails source analysis as an unknown callable (the
  // retired external identity 1 is reserved, never reused).
  {
    const std::string removedSource =
        "function main() -> Unit\n    println_int(42)\nend\n";
    auto removed = runProgram(removedSource);
    expect(removed.analysis.unitStatus() !=
           CompilationUnitCheckStatus::Valid);
    expect(removed.output.empty());
  }

  // Gate B.1 shadowing: the spelling "println_int" is NOT a reserved
  // keyword — a user-declared function with that name is an ordinary
  // user function and wins over any intrinsic/external resolution.
  expectOutput(
      "    println_int(42)",
      "42\n",
      "function println_int(Int64 x) -> Unit\n"
      "    println(x)\n"
      "end\n");

  // Shadowing law (adversarial): a user-declared function named print or
  // println wins over the intrinsic — the intrinsic is consulted ONLY
  // when the callee did not resolve to a user-declared function. The
  // user functions here RETURN a value instead of printing: observable
  // proof is that the returned value flows through the (intrinsic)
  // output of the OTHER spelling.
  expectOutput(
      "    Int64 r = print(3)\n    println(r)",
      "103\n",
      "function print(Int64 x) -> Int64\n"
      "    x + 100\n"
      "end\n");
  expectOutput(
      "    Int64 r = println(4)\n    print(r)",
      "204",
      "function println(Int64 x) -> Int64\n"
      "    x + 200\n"
      "end\n");

  // 18 failure behavior: unsupported printability is rejected at SOURCE
  // analysis (before execution), and a missing output capability makes a
  // valid program honestly NotExecutable — never a silent no-op.
  // (Approximation Gate: Float64 IS printable now — the non-printable
  // witness is a Unit-valued call.)
  {
    const std::string unitPrintSource =
        "function main() -> Unit\n    print(print(\"a\"))\nend\n";
    auto run = runProgram(unitPrintSource);
    expect(run.analysis.unitStatus() != CompilationUnitCheckStatus::Valid);

    const std::string aritySource =
        "function main() -> Unit\n    print()\nend\n";
    auto badArity = runProgram(aritySource);
    expect(badArity.analysis.unitStatus() !=
           CompilationUnitCheckStatus::Valid);

    const std::string twoArgsSource =
        "function main() -> Unit\n    println(\"a\", \"b\")\nend\n";
    auto twoArgs = runProgram(twoArgsSource);
    expect(twoArgs.analysis.unitStatus() !=
           CompilationUnitCheckStatus::Valid);

    const std::string unitArgSource =
        "function main() -> Unit\n    println(println(\"a\"))\nend\n";
    auto unitArg = runProgram(unitArgSource);
    expect(unitArg.analysis.unitStatus() !=
           CompilationUnitCheckStatus::Valid);

    const std::string printable =
        "function main() -> Unit\n    print(\"a\")\nend\n";
    auto noCapability = runProgram(printable, /*installOutputCapability=*/false);
    expect(noCapability.analysis.unitStatus() ==
           CompilationUnitCheckStatus::Valid);
    expect(!noCapability.readiness.ready());
    expect(noCapability.output.empty());
  }

#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  // 16/14 exact value output (backend ON): direct print of reachable
  // exact values through real source. The presentation is the canonical
  // exact text — never a decimal approximation.
  //
  //   Rational: sqrt(4) is the exact rational 2 -> "2" (q == 1 spelling).
  expectOutput("    Rational r = sqrt(4)\n    println(r)", "2\n");
  //   Irrational: sqrt(2) -> "sqrt(2)" / "sqrt(2)\n".
  expectOutput("    Irrational x = sqrt(2)\n    print(x)", "sqrt(2)");
  expectOutput("    Irrational x = sqrt(2)\n    println(x)", "sqrt(2)\n");
  // 17 non-consuming exact print: print(x) print(x) -> sqrt(2)sqrt(2),
  // and x is still alive and still Irrational afterwards: passing it to
  // the authorized fork operation commits the Rational case with the
  // exact rational 2 (x * x == 2, exactly).
  expectOutput(
      "    Irrational x = sqrt(2)\n"
      "    print(x)\n"
      "    print(x)\n"
      "    handle multiply(x, x)\n"
      "    case Rational v\n"
      "        println(v)\n"
      "    case Irrational w\n"
      "        print(w)\n"
      "    end",
      "sqrt(2)sqrt(2)2\n",
      "function multiply(Irrational a, Irrational b) -> Irrational ? Rational\n"
      "    a * b\n"
      "end\n");
  // The rendered text contains no decimal point anywhere (exact output
  // evidence at the execution level).
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Irrational x = sqrt(2)\n"
        "    println(x)\n"
        "    Rational r = sqrt(4)\n"
        "    println(r)\n"
        "end\n");
    expect(run.execution.isNormal());
    expect(run.output == "sqrt(2)\n2\n");
    expect(run.output.find('.') == std::string::npos);
  }
#else
  // 25 backend OFF firewall: the same source is VALID (identical source
  // semantics) but honestly NotExecutable — never reinterpreted, never
  // approximated through Float64.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Irrational x = sqrt(2)\n"
        "    println(x)\n"
        "end\n");
    expect(run.analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
    expect(!run.readiness.ready());
    expect(run.output.empty());
  }
#endif

  std::cerr << "PRINT_EXECUTION_PASS assertions=" << assertions
            << " failures=" << failures << "\n";
  return failures == 0 ? 0 : 1;
}
