// Approximation Gate: approx.float32 / approx.float64 end-to-end
// execution tests. approx.* is the explicit EXACT -> APPROXIMATE
// boundary: the source value is observed and survives unchanged; the
// result is an ordinary Float32/Float64 scalar; Float presentation flows
// through the ONE Presentation Authority (Gate A) into print/println
// (Gate B) and $"..." holes (Gate C) with no special-casing anywhere.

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
    std::cerr << "failed approximation-execution assertion at "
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
  auto execution =
      readiness.ready()
          ? executeReferenceProgram(preparation, *readiness.certificate,
                                    controls)
          : ReferenceExecutionResult{};
  return ProgramRun{std::move(analysis), std::move(preparation),
                    std::move(readiness), std::move(execution),
                    std::move(sink.output)};
}

void expectOutput(std::string_view source, const std::string &expected,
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
    std::cerr << "output mismatch at line " << where.line()
              << "\n  expected: [" << expected << "]\n  actual:   ["
              << run.output << "]\n";
    expect(false, where);
  }
}

void expectInvalid(std::string_view source,
                   std::source_location where =
                       std::source_location::current()) {
  auto run = runProgram(source);
  expect(run.analysis.unitStatus() != CompilationUnitCheckStatus::Valid,
         where);
}

} // namespace

int main() {
  // Int64 approximation is backend-independent (DualJ-owned integer
  // conversion; no exact backend needed).
  expectOutput(
      "function main() -> Unit\n"
      "    println(approx.float64(42))\n"
      "end\n",
      "42\n");
  expectOutput(
      "function main() -> Unit\n"
      "    println(approx.float32(16777217))\n"
      "end\n",
      "16777216\n"); // the tie rounds to 16777216 (shortest round-trip)
  expectOutput(
      "function main() -> Unit\n"
      "    Float32 f = approx.float32(1)\n"
      "    Float64 d = approx.float64(1)\n"
      "    print(f)\n"
      "    println(d)\n"
      "end\n",
      "11\n");

  // Float32/Float64 presentation is canonical shortest round-trip:
  // Float64 literals print through the SAME authority with no special
  // print path.
  expectOutput(
      "function main() -> Unit\n"
      "    println(1.5)\n"
      "    println(2.0)\n"
      "end\n",
      "1.5\n2\n");

  // Float holes in interpolation (Gate C reuses the same authority).
  expectOutput(
      "function main() -> Unit\n"
      "    Float32 f = approx.float32(3)\n"
      "    print($\"f = {f}\")\n"
      "end\n",
      "f = 3");

  // Float32 is an ordinary value: parameter and result positions work
  // through the generic scalar machinery.
  expectOutput(
      "function ident(Float32 v) -> Float32\n"
      "    v\n"
      "end\n"
      "function main() -> Unit\n"
      "    print(ident(approx.float32(5)))\n"
      "end\n",
      "5");

  // NEGATIVE: approx is not a cast — approximate -> approximate is
  // rejected, non-exact types are rejected, arity is enforced, and the
  // qualified spelling is closed (approx.int32 does not exist).
  expectInvalid(
      "function main() -> Unit\n"
      "    Float64 d = approx.float32(1.5)\n"
      "end\n");
  expectInvalid(
      "function main() -> Unit\n"
      "    Float64 d = approx.float64(approx.float32(1))\n"
      "end\n");
  expectInvalid(
      "function main() -> Unit\n"
      "    Float32 f = approx.float32(\"s\")\n"
      "end\n");
  expectInvalid(
      "function main() -> Unit\n"
      "    Float32 f = approx.float32(true)\n"
      "end\n");
  expectInvalid(
      "function main() -> Unit\n"
      "    Float32 f = approx.float32()\n"
      "end\n");
  expectInvalid(
      "function main() -> Unit\n"
      "    Float32 f = approx.float32(1, 2)\n"
      "end\n");
  expectInvalid(
      "function main() -> Unit\n"
      "    Float32 f = approx.int32(1)\n"
      "end\n");

  // NEGATIVE: no implicit exact -> float assignment. The declared type
  // must match the value's class; approximation is always explicit.
  expectInvalid(
      "function main() -> Unit\n"
      "    Float64 d = 42\n"
      "end\n");

#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  // Exact -> approximate through real source, exact value survives.
  expectOutput(
      "function main() -> Unit\n"
      "    Irrational x = sqrt(2)\n"
      "    Float32 y = approx.float32(x)\n"
      "    println(x)\n"
      "    println(y)\n"
      "end\n",
      "sqrt(2)\n1.4142135\n");
  expectOutput(
      "function main() -> Unit\n"
      "    Irrational x = sqrt(2)\n"
      "    Float64 y = approx.float64(x)\n"
      "    println(y)\n"
      "end\n",
      "1.4142135623730951\n");
  // Rational approximation: sqrt(4) is the exact rational 2.
  expectOutput(
      "function main() -> Unit\n"
      "    Rational r = sqrt(4)\n"
      "    println(approx.float32(r))\n"
      "    println(approx.float64(r))\n"
      "end\n",
      "2\n2\n");
  // The two semantic worlds side by side through interpolation: exact
  // part stays exact, approximate part is float text.
  expectOutput(
      "function main() -> Unit\n"
      "    Irrational x = sqrt(2)\n"
      "    Float32 y = approx.float32(x)\n"
      "    println($\"exact={x}, approximate={y}\")\n"
      "end\n",
      "exact=sqrt(2), approximate=1.4142135\n");
  // Non-consuming: approximating x twice and printing x afterwards all
  // observe the SAME exact value.
  expectOutput(
      "function main() -> Unit\n"
      "    Irrational x = sqrt(2)\n"
      "    Float32 a = approx.float32(x)\n"
      "    Float64 b = approx.float64(x)\n"
      "    print(x)\n"
      "    print(x)\n"
      "end\n",
      "sqrt(2)sqrt(2)");
#else
  // Backend OFF firewall: approx of an exact value is Valid source but
  // honestly NotExecutable; Int64 approx executes identically.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    Irrational x = sqrt(2)\n"
        "    Float32 y = approx.float32(x)\n"
        "end\n");
    expect(run.analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
    expect(!run.readiness.ready());
    expect(run.output.empty());
  }
#endif

  std::cerr << "APPROXIMATION_EXECUTION_PASS assertions=" << assertions
            << " failures=" << failures << "\n";
  return failures == 0 ? 0 : 1;
}
