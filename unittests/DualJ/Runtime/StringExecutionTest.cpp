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

// DualJ String v0 runtime certificates (S10-S19). Every certificate
// executes REAL source through the production chain:
//
//   parse -> semantic analysis (production discardability + standard
//   host callables) -> prepareReferenceProgram(host bindings) ->
//   readiness -> executeReferenceProgram (trace enabled)
//
//   S10  println(String) real stdout via the captured host sink
//   S11  println twice does NOT consume (CallerRetains / Read)
//   S12  reinitialization: old value cleaned exactly once, new value
//        remains valid until normal cleanup
//   S13  Move preserves SAME V across a consuming function boundary
//   S14  moved-from authority invalid under existing frozen law
//   S15  function-boundary String law (CallerRetains parameter)
//   S16  while-header condition-false-first: cleanup exactly once
//   S17  while-header break: cleanup exactly once
//   S18  while-header continue: initializer still once (5 binding
//        establishments, not 8) and cleanup exactly once
//   S19  while-header return: cleanup exactly once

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
    std::cerr << "failed string-execution assertion at "
              << location.line() << "\n";
  return condition;
}

// Host sink capture: the SAME generic host boundary the tool driver
// implements, captured for deterministic assertions.
class CapturedSink final : public RuntimeOutputSink {
public:
  void writeInt64(std::int64_t value) override {
    captured += std::to_string(value);
    captured.push_back('\n');
  }
  void writeUtf8Line(std::string_view bytes) override {
    captured.append(bytes.data(), bytes.size());
    captured.push_back('\n');
  }
  std::string captured;
};

struct ProgramRun {
  SourceProgramSemanticAnalysis analysis;
  ReferenceProgramPreparation preparation;
  SourceProgramExecutionReadiness readiness;
  ReferenceExecutionResult execution;
  std::string output;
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
  std::vector<ReferenceHostCallableBinding> bindings;
  for (const auto &declaration : hostDeclarations) {
    if (declaration.identity == printlnIntExternalCallableId())
      bindings.push_back(ReferenceHostCallableBinding{
          declaration, [&sink](std::int64_t value) {
            sink.writeInt64(value);
          }, {}});
    if (declaration.identity == printlnExternalCallableId())
      bindings.push_back(ReferenceHostCallableBinding{
          declaration, {},
          [&sink](std::string_view bytes) { sink.writeUtf8Line(bytes); }});
  }
  auto preparation = prepareReferenceProgram(analysis, bindings);
  const ReferenceEngineCapabilityAuthority capability{preparation};
  auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(),
      capability);
  ReferenceExecutionControls controls{100000, {}, true};
  auto execution = readiness.ready()
                       ? executeReferenceProgram(preparation,
                                                 *readiness.certificate,
                                                 controls)
                       : ReferenceExecutionResult{};
  return ProgramRun{std::move(analysis), std::move(preparation),
                    std::move(readiness), std::move(execution),
                    std::move(sink.captured)};
}

[[nodiscard]] std::size_t countTrace(const ProgramRun &run,
                                     ReferenceTraceEventKind kind) {
  std::size_t count = 0;
  for (const auto &event : run.execution.trace)
    if (event.kind == kind)
      ++count;
  return count;
}

// The runtime identity that was consumed at a call boundary (SAME-V).
[[nodiscard]] std::uint64_t consumedIdentity(const ProgramRun &run) {
  for (const auto &event : run.execution.trace)
    if (event.kind == ReferenceTraceEventKind::Consume)
      return event.value;
  return 0;
}

} // namespace

int main() {
  bool ok = true;

  // S10 + S11: real stdout through the runtime host boundary; println
  // reads (CallerRetains) and does NOT consume.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    message = \"Hello from DualJ\"\n"
        "    println(message)\n"
        "    println(message)\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.readiness.ready());
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output ==
                 "Hello from DualJ\nHello from DualJ\n");
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Consume) == 0);
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 1);
  }

  // S12: reinitialization cleanup exactly once per retired value; the
  // second value survives until normal frame cleanup.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    s = \"first\"\n"
        "    s = \"second\"\n"
        "    println(s)\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "second\n");
    // "first" retires at the reinitialization; "second" retires at
    // frame exit: exactly two retirements of two DISTINCT identities.
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 2);
    std::uint64_t firstCleanup = 0;
    std::uint64_t secondCleanup = 0;
    for (const auto &event : run.execution.trace)
      if (event.kind == ReferenceTraceEventKind::Cleanup) {
        if (firstCleanup == 0)
          firstCleanup = event.value;
        else
          secondCleanup = event.value;
      }
    ok &= expect(firstCleanup != 0 && secondCleanup != 0 &&
                 firstCleanup != secondCleanup);
  }

  // S13: Move preserves SAME V across a consuming boundary: the value
  // identity established by the literal is the SAME identity consumed
  // at the call, returned, re-bound, and finally retired exactly once.
  {
    auto run = runProgram(
        "function passthrough(consuming String s) -> String\n"
        "    s\n"
        "end\n"
        "\n"
        "function main() -> Unit\n"
        "    message = \"moved\"\n"
        "    message = passthrough(consuming message)\n"
        "    println(message)\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.readiness.ready());
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "moved\n");
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Consume) == 1);
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Copy) == 0);
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 1);
    const auto moved = consumedIdentity(run);
    std::uint64_t established = 0;
    for (const auto &event : run.execution.trace)
      if (event.kind == ReferenceTraceEventKind::BindingEstablished)
        established = event.value;
    ok &= expect(moved != 0 && moved == established);
  }

  // S14: moved-from authority invalid under the existing frozen law
  // (UseAfterConsume), decided by ordinary semantic analysis.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    s = \"x\"\n"
        "    t = s\n"
        "    println(s)\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus ==
                 CompilationUnitCheckStatus::Invalid);
    // The frozen moved-from verdict for Move types: the ordinary
    // assignment authority invalidates the moved-from binding (the
    // diagnostic family is the frozen UseAfterMove one, decided by
    // normal semantic analysis - no String-specific rule).
    bool useAfterMove = false;
    const auto scanStream = [&](const SourceDiagnostic &diagnostic) {
      if (diagnostic.kind == SourceDiagnosticKind::UseAfterMove)
        useAfterMove = true;
    };
    for (const auto &diagnostic :
         run.analysis.analysis.program.programDiagnostics)
      scanStream(diagnostic);
    for (const auto &function : run.analysis.analysis.program.functions)
      for (const auto &diagnostic : function.diagnostics)
        scanStream(diagnostic);
    ok &= expect(useAfterMove);
  }

  // S15: function-boundary String law, CallerRetains (Borrowed)
  // parameter: a parameter read is legal and the caller keeps owning.
  {
    auto run = runProgram(
        "function show(String s) -> Unit\n"
        "    println(s)\n"
        "end\n"
        "\n"
        "function main() -> Unit\n"
        "    show(\"hi\")\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "hi\n");
  }

  // S16: while-header condition-false-first: initializer ran once
  // (Valid + execution), body zero times, String cleanup exactly once.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    while s = \"temp\"; false\n"
        "        s = \"never\"\n"
        "    end\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.execution.isNormal());
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 1);
  }

  // S17: while-header break: cleanup exactly once, break exits without
  // re-running the initializer.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    while s = \"temp\"; true\n"
        "        break\n"
        "    end\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.execution.isNormal());
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 1);
  }

  // S18: while-header continue: the initializer still runs ONCE
  // (5 binding establishments: c init + 3 re-inits + s init; a
  // re-created-per-iteration initializer would yield 8), and the
  // String cleanup happens exactly once.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    c = 0\n"
        "    while s = \"temp\"; c < 3\n"
        "        c = c + 1\n"
        "        continue\n"
        "    end\n"
        "    println_int(c)\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output == "3\n");
    ok &= expect(countTrace(run, ReferenceTraceEventKind::
                            BindingEstablished) == 5);
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 1);
  }

  // S19: while-header return: the return unwinds with exactly one
  // String cleanup.
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    while s = \"temp\"; true\n"
        "        return\n"
        "    end\n"
        "end\n");
    ok &= expect(run.analysis.unitStatus ==
                 CompilationUnitCheckStatus::Valid);
    ok &= expect(run.execution.isNormal());
    ok &= expect(countTrace(run, ReferenceTraceEventKind::Cleanup) == 1);
  }

  // UTF-8 runtime certificate: exact byte-preserving stdout through the
  // sink (no locale, no wchar, no replacement characters).
  {
    auto run = runProgram(
        "function main() -> Unit\n"
        "    println(\"\xE4\xBD\xA0\xE5\xA5\xBD\xEF\xBC\x8C"
        "DualJ\")\n"
        "end\n");
    ok &= expect(run.execution.isNormal());
    ok &= expect(run.output ==
                 "\xE4\xBD\xA0\xE5\xA5\xBD\xEF\xBC\x8C"
                 "DualJ\n");
  }

  if (!ok)
    return 1;
  std::cout << "STRING_EXECUTION_PASS assertions=" << assertionCount
            << "\n";
  return 0;
}
