#include "DualJ/Runtime/ReferenceExecutor.h"
#include "DualJ/Runtime/RuntimeOutputSink.h"
#include "DualJ/Source/ProductionSourceDiscardabilityAuthority.h"
#include "DualJ/Source/StandardHostCallables.h"

#include <iostream>
#include <source_location>
#include <string>
#include <string_view>

using namespace dualj::runtime;
using namespace dualj::semantics;
using namespace dualj::source;

namespace {

std::size_t assertions = 0;
std::size_t failures = 0;

bool expect(bool condition,
            std::source_location where = std::source_location::current()) {
  ++assertions;
  if (!condition) {
    ++failures;
    std::cerr << "failed Gate G1 assertion at " << where.line() << "\n";
  }
  return condition;
}

class CapturedSink final : public RuntimeOutputSink {
public:
  void writeUtf8(std::string_view bytes) override { output += bytes; }
  std::string output;
};

struct ProgramRun {
  SourceProgramSemanticAnalysis analysis;
  ReferenceProgramPreparation preparation;
  SourceProgramExecutionReadiness readiness;
  ReferenceExecutionResult execution;
  std::string output;
};

ProgramRun runProgram(std::string_view source) {
  ProductionSourceDiscardabilityAuthority discardability;
  ConservativeSourceIterationAuthority iteration;
  const auto host = standardHostCallableDeclarations();
  const SourceSemanticAuthorities authorities{{}, discardability, iteration,
                                              host};
  auto analysis = analyzeDualJSourceProgramSemantics(source, authorities);
  CapturedSink sink;
  auto preparation = prepareReferenceProgram(analysis, {}, &sink);
  const ReferenceEngineCapabilityAuthority capability{preparation};
  auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
  ReferenceExecutionResult execution;
  if (readiness.ready()) {
    ReferenceExecutionControls controls;
    controls.maxSteps = 100000;
    controls.traceEnabled = true;
    execution = executeReferenceProgram(preparation, *readiness.certificate,
                                        controls);
  }
  return {std::move(analysis), std::move(preparation), std::move(readiness),
          std::move(execution), std::move(sink.output)};
}

bool hasDiagnostic(const SourceProgramSemanticAnalysis &analysis,
                   SourceDiagnosticKind kind) {
  for (const auto &function : analysis.analysis().program.functions)
    for (const auto &diagnostic : function.diagnostics)
      if (diagnostic.kind == kind)
        return true;
  return false;
}

std::size_t countTrace(const ProgramRun &run, ReferenceTraceEventKind kind) {
  std::size_t count = 0;
  for (const auto &event : run.execution.trace)
    count += event.kind == kind;
  return count;
}

} // namespace

int main() {
  constexpr std::string_view observationProgram = R"duj(
function main() -> Unit
    Rational ? Irrational x
    println(x.type())
    println(x.istype(Unclarified))
    println(x.istype(Unclarified<>))
    println(x.istype(Unclarified<Rational, Irrational>))
    println(x.istype(Unclarified<Irrational, Rational>))
    println(x.istype(Rational))
    println(x.istype(Irrational))
    x = sqrt(4)
    println(x.type())
    println(x.istype(Rational))
    println(x.istype(Irrational))
    println(x.istype(Unclarified))
    println(x.istype(Unclarified<>))
    println(x.istype(Unclarified<Rational, Irrational>))
    x = sqrt(2)
    println(x.type())
    println(x.istype(Rational))
    println(x.istype(Irrational))
    println(x.istype(Unclarified))
end
)duj";

  auto observed = runProgram(observationProgram);
  expect(observed.analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  expect(observed.readiness.ready());
  expect(observed.execution.isNormal());
  expect(observed.output ==
         "Unclarified<Rational,Irrational>\n"
         "true\ntrue\ntrue\ntrue\nfalse\nfalse\n"
         "Rational\ntrue\nfalse\nfalse\nfalse\nfalse\n"
         "Irrational\nfalse\ntrue\nfalse\n");
  // Observation creates only its own TypeInfo/Bool results: the observed x
  // is never copied, moved, consumed, or given a cleanup obligation.
  expect(countTrace(observed, ReferenceTraceEventKind::Copy) == 0);
  expect(countTrace(observed, ReferenceTraceEventKind::Consume) == 0);
  expect(countTrace(observed, ReferenceTraceEventKind::Cleanup) == 0);
#else
  // The source meaning is available, while Gate D's whole-callable exact
  // payload readiness boundary remains fail-closed.
  expect(!observed.readiness.ready());
  expect(!observed.preparation.unsupported().empty());
  expect(observed.preparation.unsupported().front().reason ==
         ReferenceUnsupportedReasonKind::UnsupportedRuntimeType);
  expect(!observed.readiness.diagnostics.empty());
  expect(observed.readiness.diagnostics.front().kind ==
         SourceProgramReadinessDiagnosticKind::ReachableExecutionBindingMissing);
#endif

  constexpr std::string_view narrowedReadProgram = R"duj(
function main() -> Unit
    Rational ? Irrational direct
    direct = sqrt(4)
    Rational direct_q = direct
    direct = sqrt(2)
    Irrational direct_i = direct

    Rational ? Irrational x
    x = sqrt(2) * sqrt(2)
    if x.istype(Rational)
        Rational saved = x
        println(saved)
        x = sqrt(2)
        Irrational changed = x
        println(saved)
        println(changed)
    else
        Irrational saved_i = x
        println(saved_i)
        x = sqrt(4)
        Rational changed_q = x
        println(saved_i)
        println(changed_q)
    end
    Rational ? Irrational y = sqrt(2)
    if y.istype(Irrational)
        Irrational observed_i = y
        println(observed_i)
    end
end
)duj";
  auto narrowedReads = runProgram(narrowedReadProgram);
  expect(narrowedReads.analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  expect(narrowedReads.readiness.ready());
  expect(narrowedReads.execution.isNormal());
  expect(narrowedReads.output == "2\n2\nsqrt(2)\nsqrt(2)\n");
#else
  expect(!narrowedReads.readiness.ready());
#endif

  // G6 execution termination audit (performed before running this source):
  // - assignment: the only fallthrough changes Q to I;
  // - continue: the state changes Q to I before every continue;
  // - break: the first body entry exits immediately;
  // - reentry: the induction variable increments on the only body path;
  // - nested/shadowed: every active guard is changed to I on fallthrough.
  // There are no hidden case/handler, return, or alternate continue paths.
  constexpr std::string_view loopProgram = R"duj(
function main() -> Unit
    Rational ? Irrational assigned = sqrt(4)
    while assigned.istype(Rational)
        assigned = sqrt(2)
    end
    println(assigned.type())

    Rational ? Irrational continued = sqrt(4)
    while continued.istype(Rational)
        continued = sqrt(2)
        continue
    end
    println(continued.type())

    Rational ? Irrational broken = sqrt(4)
    while broken.istype(Rational)
        break
    end
    println(broken.type())

    Int64 iteration = 0
    while iteration < 2
        Rational ? Irrational local
        println(local.type())
        local = sqrt(4)
        println(local.type())
        iteration++
    end

    Rational ? Irrational outer = sqrt(4)
    while outer.istype(Rational)
        Rational ? Irrational inner = sqrt(4)
        while inner.istype(Rational)
            inner = sqrt(2)
        end
        outer = sqrt(2)
    end
    println(outer.type())

    Rational ? Irrational shadowed = sqrt(4)
    while shadowed.istype(Rational)
        if true
            Rational ? Irrational shadowed
            println(shadowed.type())
            shadowed = sqrt(2)
            println(shadowed.type())
        end
        println(shadowed.type())
        shadowed = sqrt(2)
    end
    println(shadowed.type())
end
)duj";
  auto loops = runProgram(loopProgram);
  expect(loops.analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  expect(loops.readiness.ready());
  expect(loops.execution.isNormal());
  expect(loops.output ==
         "Irrational\nIrrational\nRational\n"
         "Unclarified<Rational,Irrational>\nRational\n"
         "Unclarified<Rational,Irrational>\nRational\nIrrational\n"
         "Unclarified<Rational,Irrational>\nIrrational\n"
         "Rational\nIrrational\n");
#else
  expect(!loops.readiness.ready());
#endif

  // G7: singleton flow knowledge changes the ordinary read only. The
  // classification eliminator still consumes the complete Gate D protocol,
  // including the currently unreachable alternative.
  constexpr std::string_view narrowedProtocolProgram = R"duj(
function main() -> Unit
    Rational ? Irrational x = sqrt(4)
    if x.istype(Rational)
        handle x
        case Rational r
            println($"Q {r}")
        case Irrational i
            println("unexpected")
        end
    end
end
)duj";
  auto narrowedProtocol = runProgram(narrowedProtocolProgram);
  expect(narrowedProtocol.analysis.unitStatus() ==
         CompilationUnitCheckStatus::Valid);
#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  expect(narrowedProtocol.readiness.ready());
  expect(narrowedProtocol.execution.isNormal());
  expect(narrowedProtocol.output == "Q 2\n");
#else
  expect(!narrowedProtocol.readiness.ready());
  expect(!narrowedProtocol.preparation.unsupported().empty());
  expect(narrowedProtocol.preparation.unsupported().front().reason ==
         ReferenceUnsupportedReasonKind::UnsupportedRuntimeType);
#endif

  constexpr std::string_view invalidReads[] = {
      // U remains unreadable.
      "function main() -> Unit\n  Rational ? Irrational x\n  Rational r = x\nend\n",
      // MaybeInitialized remains unreadable even with a one-class mask.
      "function main(Bool flag) -> Unit\n  Rational ? Irrational x\n  "
      "if flag\n    x = sqrt(4)\n  end\n  Rational r = x\nend\n",
      // Q|I reuses the unresolved classification outcome, not a union read.
      "function main() -> Unit\n  Rational ? Irrational x\n  "
      "x = sqrt(2) * sqrt(2)\n  Rational r = x\nend\n",
  };
  for (const auto source : invalidReads) {
    auto invalid = runProgram(source);
    expect(invalid.analysis.unitStatus() != CompilationUnitCheckStatus::Valid);
  }

  constexpr std::string_view invalidPrograms[] = {
      "function main() -> Unit\n  Int64 x = 1\n  x.type()\nend\n",
      "function main() -> Unit\n  Rational ? Irrational x\n  "
      "Rational t = sqrt(4)\n  x.istype(t)\nend\n",
      "function main() -> Unit\n  Rational ? Irrational x\n  "
      "x.istype(Int64)\nend\n",
      "function main() -> Unit\n  Rational ? Irrational x\n  "
      "x.istype(Unclarified<Rational>)\nend\n",
      "function main() -> Unit\n  Rational ? Irrational x\n  "
      "x.istype(Unclarified<Rational, Rational>)\nend\n",
      "function main() -> Unit\n  Rational ? Irrational x\n  "
      "x.istype(Unclarified<Int64, Float64>)\nend\n",
  };
  for (const auto source : invalidPrograms) {
    auto invalid = runProgram(source);
    expect(invalid.analysis.unitStatus() != CompilationUnitCheckStatus::Valid);
    expect(hasDiagnostic(invalid.analysis,
                         SourceDiagnosticKind::InvalidTypeObservation));
  }

  // Unclarified is not an ordinary TypeExpr. Bare unknown type spellings are
  // syntactically recoverable in DualJ, but semantic analysis must reject
  // every declaration/contract position; angle syntax remains parse-invalid.
  constexpr std::string_view invalidTypeUses[] = {
      "function main() -> Unit\n  Unclarified x\nend\n",
      "function f(Unclarified x) -> Unit\n  ()\nend\n",
      "function f() -> Unclarified\n  ()\nend\n",
      "function main() -> Unit\n  Unclarified<> x\nend\n",
      "function f() -> Unclarified<Rational, Irrational>\n  ()\nend\n",
  };
  for (const auto source : invalidTypeUses) {
    auto invalid = runProgram(source);
    expect(invalid.analysis.unitStatus() != CompilationUnitCheckStatus::Valid);
  }

  // G4: Q|I is exhausted by Rational/Irrational elseif guards. The residual
  // else has an empty concrete set, so the canonical reachability authority
  // suppresses diagnostics from its syntactically present body.
  constexpr std::string_view unreachableResidualProgram = R"duj(
function main() -> Unit
    Rational ? Irrational x
    x = sqrt(2) * sqrt(2)
    if x.istype(Rational)
        ()
    elseif x.istype(Irrational)
        ()
    else
        unreachable_name
    end
    ()
end
)duj";
  auto unreachableResidual = runProgram(unreachableResidualProgram);
  expect(unreachableResidual.analysis.unitStatus() ==
         CompilationUnitCheckStatus::Valid);
  expect(!hasDiagnostic(unreachableResidual.analysis,
                        SourceDiagnosticKind::UnknownIdentifier));
#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  expect(unreachableResidual.readiness.ready());
  expect(unreachableResidual.execution.isNormal());
#else
  expect(!unreachableResidual.readiness.ready());
#endif

  std::cout << "TYPE_OBSERVATION_EXECUTION_TESTS_"
            << (failures == 0 ? "PASS" : "FAIL")
            << " assertions=" << assertions << " failures=" << failures
            << "\n";
  return failures == 0 ? 0 : 1;
}
