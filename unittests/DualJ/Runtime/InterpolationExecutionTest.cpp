// N2 Gate C: interpolated String `$"..."` end-to-end execution tests.
//
// Interpolation is a String-PRODUCING expression, not an output form:
// holes evaluate left-to-right (EO-0), each renders through the ONE
// Presentation Authority (never approximated, never reclassified), the
// complete String is assembled in memory and minted as ONE ordinary
// runtime String, and only then can print/println (Gate B) observe it.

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
    std::cerr << "failed interpolation-execution assertion at "
              << where.line() << "\n";
  }
  return condition;
}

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
  std::size_t finalLiveStrings = 0;
  bool sawFinal = false;
};

[[nodiscard]] ProgramRun runProgram(std::string_view sourceText) {
  ProductionSourceDiscardabilityAuthority discardability;
  ConservativeSourceIterationAuthority iteration;
  const auto hostDeclarations = standardHostCallableDeclarations();
  const SourceSemanticAuthorities authorities{{}, discardability, iteration,
                                              hostDeclarations};
  auto analysis = analyzeDualJSourceProgramSemantics(sourceText, authorities);
  CapturedSink sink;
  auto preparation = prepareReferenceProgram(analysis, {}, &sink);
  const ReferenceEngineCapabilityAuthority capability{preparation};
  auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
  ReferenceExecutionControls controls;
  controls.maxSteps = 100000;
  std::size_t finalLiveStrings = 0;
  bool sawFinal = false;
  controls.finalInspector = [&](const RuntimeValueStore &store,
                                const ReferenceCleanupLedger &) {
    sawFinal = true;
    finalLiveStrings = store.liveStringPayloadCount();
  };
  auto execution =
      readiness.ready()
          ? executeReferenceProgram(preparation, *readiness.certificate,
                                    controls)
          : ReferenceExecutionResult{};
  return ProgramRun{std::move(analysis), std::move(preparation),
                    std::move(readiness), std::move(execution),
                    std::move(sink.output), finalLiveStrings, sawFinal};
}

// Full program: Valid, executes Normal, exact output bytes, and no live
// String payloads after frame teardown.
void expectProgram(std::string_view source, const std::string &expected,
                   std::source_location where =
                       std::source_location::current()) {
  auto run = runProgram(source);
  if (!expect(run.analysis.unitStatus() == CompilationUnitCheckStatus::Valid,
              where))
    return;
  if (!expect(run.readiness.ready(), where))
    return;
  if (!expect(run.execution.isNormal(), where))
    return;
  if (run.output != expected) {
    std::cerr << "output mismatch at line " << where.line() << "\n  expected: ["
              << expected << "]\n  actual:   [" << run.output << "]\n";
    expect(false, where);
  }
  expect(run.sawFinal && run.finalLiveStrings == 0, where);
}

// Source-level rejection: analysis must not be Valid.
void expectInvalid(std::string_view source,
                   std::source_location where =
                       std::source_location::current()) {
  auto run = runProgram(source);
  expect(run.analysis.unitStatus() != CompilationUnitCheckStatus::Valid, where);
}

} // namespace

int main() {
  // A/B: literal-only and empty interpolation produce ordinary Strings.
  expectProgram(
      "function main() -> Unit\n"
      "    String s = $\"hello\"\n"
      "    print(s)\n"
      "end\n",
      "hello");
  expectProgram(
      "function main() -> Unit\n"
      "    print($\"\")\n"
      "end\n",
      "");

  // C/D/E: Int64, Bool, String holes through the ONE Presentation
  // Authority.
  expectProgram(
      "function main() -> Unit\n"
      "    Int64 x = 42\n"
      "    print($\"x = {x}\")\n"
      "end\n",
      "x = 42");
  expectProgram(
      "function main() -> Unit\n"
      "    print($\"x = {true}\")\n"
      "end\n",
      "x = true");
  expectProgram(
      "function main() -> Unit\n"
      "    String x = \"abc\"\n"
      "    print($\"x = {x}\")\n"
      "end\n",
      "x = abc");

  // F: multiple holes, left-to-right assembly.
  expectProgram(
      "function main() -> Unit\n"
      "    Int64 a = 2\n"
      "    Int64 b = 3\n"
      "    Int64 c = a + b\n"
      "    println($\"{a} + {b} = {c}\")\n"
      "end\n",
      "2 + 3 = 5\n");

  // G: the embedded LF escape decodes inside an interpolation segment.
  expectProgram(
      "function main() -> Unit\n"
      "    Int64 x = 7\n"
      "    print($\"a\\n{x}\")\n"
      "end\n",
      "a\n7");

  // Brace law: {{ and }} are literal braces inside interpolation.
  expectProgram(
      "function main() -> Unit\n"
      "    Int64 x = 42\n"
      "    print($\"{{\")"
      "\n    print($\"}}\")\n"
      "    println($\"{{{x}}}\")\n"
      "end\n",
      "{}{42}\n");

  // Ordinary strings stay ordinary: no interpolation without $.
  expectProgram(
      "function main() -> Unit\n"
      "    Int64 x = 42\n"
      "    print(\"x = {x}\")\n"
      "end\n",
      "x = {x}");

  // Presentation equivalence: the hole fragment bytes equal the direct
  // Gate B presentation bytes for the same value.
  {
    auto direct = runProgram(
        "function main() -> Unit\n"
        "    Int64 x = 42\n"
        "    print(x)\n"
        "end\n");
    auto holed = runProgram(
        "function main() -> Unit\n"
        "    Int64 x = 42\n"
        "    print($\"{x}\")\n"
        "end\n");
    expect(direct.execution.isNormal() && holed.execution.isNormal());
    expect(direct.output == holed.output);
    expect(direct.output == "42");
  }

  // Evaluation order (EO-0): holes evaluate left-to-right, exactly once
  // each, BEFORE the completed String is observed. mark() prints its
  // argument as a side effect: the mark bytes 1,2,3 must precede the
  // assembled "123".
  expectProgram(
      "function mark(Int64 n) -> Int64\n"
      "    print(n)\n"
      "    n\n"
      "end\n"
      "function main() -> Unit\n"
      "    String s = $\"{mark(1)}{mark(2)}{mark(3)}\"\n"
      "    print(s)\n"
      "end\n",
      "123123");

  // Abrupt completion: the try-hole propagates the ERROR outcome; the
  // later hole never executes (no "99"), the String is never minted, and
  // NO partial text reaches the sink (print is never called on a
  // half-built interpolation).
  expectProgram(
      "function valueOrError(Bool fail) -> Int64 ? String!\n"
      "    if fail\n"
      "        \"boom\"\n"
      "    else\n"
      "        42\n"
      "    end\n"
      "end\n"
      "function mark(Int64 n) -> Int64\n"
      "    print(n)\n"
      "    n\n"
      "end\n"
      "function run(Bool fail) -> Int64 ? String!\n"
      "    print($\"pre {try valueOrError(fail)} {mark(99)}\")\n"
      "    0\n"
      "end\n"
      "function main() -> Unit\n"
      "    handle run(true)\n"
      "    case Int64 v\n"
      "        println(v)\n"
      "    case String! e\n"
      "        println(e)\n"
      "    end\n"
      "end\n",
      "boom\n");

  // Holes are observational: bindings survive interpolation unchanged.
  expectProgram(
      "function main() -> Unit\n"
      "    String name = \"abc\"\n"
      "    String s = $\"name = {name}\"\n"
      "    print(name)\n"
      "    print(s)\n"
      "    print(name)\n"
      "end\n",
      "abcname = abcabc");

  // Assigned interpolated Strings are ordinary Strings: repeat reads.
  expectProgram(
      "function main() -> Unit\n"
      "    Int64 x = 5\n"
      "    String s = $\"x = {x}\"\n"
      "    print(s)\n"
      "    print(s)\n"
      "end\n",
      "x = 5x = 5");

  // Loop stress: repeated temporary interpolation in a loop; every
  // iteration's temporary is reclaimed at its death point and teardown
  // leaves zero live String payloads (asserted inside expectProgram).
  expectProgram(
      "function main() -> Unit\n"
      "    while Int64 i = 0; i < 100\n"
      "        print($\"{i};\")\n"
      "        i++\n"
      "    end\n"
      "end\n",
      [] {
        std::string expected;
        for (int i = 0; i < 100; ++i)
          expected += std::to_string(i) + ";";
        return expected;
      }());

  // Interpolation result used far from print: crosses an ordinary call
  // boundary as a CallerRetains String argument.
  expectProgram(
      "function describe(String s) -> Unit\n"
      "    println(s)\n"
      "end\n"
      "function main() -> Unit\n"
      "    Int64 x = 3\n"
      "    describe($\"v={x}\")\n"
      "end\n",
      "v=3\n");

  // Approximation Gate: Float64 holes ARE printable now (canonical
  // float presentation); the non-printable hole witness is a Unit-valued
  // call.
  expectProgram(
      "function main() -> Unit\n"
      "    print($\"{1.5}\")\n"
      "end\n",
      "1.5");
  expectInvalid(
      "function main() -> Unit\n"
      "    print($\"{println(\"a\")}\")\n"
      "end\n");

  // Negative: unresolved result alternatives in a hole — interpolation
  // is NOT an implicit handler (fork firewall).
  expectInvalid(
      "function valueOrError(Bool fail) -> Int64 ? String!\n"
      "    if fail\n"
      "        \"boom\"\n"
      "    else\n"
      "        42\n"
      "    end\n"
      "end\n"
      "function main() -> Unit\n"
      "    print($\"{valueOrError(true)}\")\n"
      "end\n");

#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  // H/I: exact values interpolate as exact text — never a decimal.
  expectProgram(
      "function main() -> Unit\n"
      "    Rational x = sqrt(4)\n"
      "    print($\"x = {x}\")\n"
      "end\n",
      "x = 2");
  expectProgram(
      "function main() -> Unit\n"
      "    Irrational x = sqrt(2)\n"
      "    print($\"exact = {x}\")\n"
      "end\n",
      "exact = sqrt(2)");
  // Presentation equivalence for exact values: identical bytes through
  // print(x) and the hole.
  {
    auto direct = runProgram(
        "function main() -> Unit\n"
        "    Irrational x = sqrt(2)\n"
        "    print(x)\n"
        "end\n");
    auto holed = runProgram(
        "function main() -> Unit\n"
        "    Irrational x = sqrt(2)\n"
        "    print($\"{x}\")\n"
        "end\n");
    expect(direct.output == holed.output);
    expect(direct.output == "sqrt(2)");
    expect(direct.output.find('.') == std::string::npos);
  }
  // Interpolation never consumes/reclassifies the exact binding: x is
  // printable again and still feeds the authorized fork.
  expectProgram(
      "function multiply(Irrational a, Irrational b) -> Irrational ? Rational\n"
      "    a * b\n"
      "end\n"
      "function main() -> Unit\n"
      "    Irrational x = sqrt(2)\n"
      "    String s = $\"x = {x}\"\n"
      "    print(s)\n"
      "    print(x)\n"
      "    handle multiply(x, x)\n"
      "    case Rational v\n"
      "        println(v)\n"
      "    case Irrational w\n"
      "        print(w)\n"
      "    end\n"
      "end\n",
      "x = sqrt(2)sqrt(2)2\n");
  // Fork firewall for exact forks: an unresolved Rational ? Irrational
  // outcome cannot be interpolated implicitly.
  expectInvalid(
      "function multiply(Irrational a, Irrational b) -> Irrational ? Rational\n"
      "    a * b\n"
      "end\n"
      "function main() -> Unit\n"
      "    Irrational x = sqrt(2)\n"
      "    print($\"{multiply(x, x)}\")\n"
      "end\n");
#else
  // Backend OFF firewall: source meaning identical (interpolation of an
  // exact value is VALID source), execution honestly NotExecutable.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Irrational x = sqrt(2)\n"
        "    print($\"exact = {x}\")\n"
        "end\n");
    expect(run.analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
    expect(!run.readiness.ready());
    expect(run.output.empty());
  }
  // String/Int64/Bool interpolation executes identically OFF.
  expectProgram(
      "function main() -> Unit\n"
      "    Int64 x = 42\n"
      "    print($\"x = {x}\")\n"
      "end\n",
      "x = 42");
#endif

  std::cerr << "INTERPOLATION_EXECUTION_PASS assertions=" << assertions
            << " failures=" << failures << "\n";
  return failures == 0 ? 0 : 1;
}
