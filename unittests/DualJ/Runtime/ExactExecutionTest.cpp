#include "DualJ/Runtime/ExactValueConstruction.h"
#include "DualJ/Runtime/ReferenceExecutor.h"
#include "DualJ/Source/ProductionSourceDiscardabilityAuthority.h"
#include "DualJ/Source/StandardHostCallables.h"

#include <algorithm>
#include <iostream>
#include <memory>
#include <optional>
#include <source_location>
#include <string>
#include <string_view>
#include <vector>

using namespace dualj::runtime;
using namespace dualj::semantics;
using namespace dualj::source;

// Exact execution integration (N1.4-H/I/J/K + N1.5): REAL source
// programs through parse -> analyze -> classify -> prepare -> readiness
// -> execute -> commit -> forward -> handle/case -> reclaim. Backend-ON
// only. Every classification below is exact; no Float64, no tolerance.

namespace {

std::size_t assertions = 0;
std::size_t failures = 0;

bool expect(bool condition,
            std::source_location where = std::source_location::current()) {
  ++assertions;
  if (!condition) {
    ++failures;
    std::cerr << "failed exact-execution assertion at " << where.line()
              << "\n";
  }
  return condition;
}

SourceProgramSemanticAnalysis analyze(std::string_view source) {
  ProductionSourceDiscardabilityAuthority discardability;
  ConservativeSourceIterationAuthority iteration;
  const auto hostDeclarations = standardHostCallableDeclarations();
  const SourceSemanticAuthorities authorities{{}, discardability, iteration,
                                              hostDeclarations};
  return analyzeDualJSourceProgramSemantics(source, authorities);
}

// Gate B.1: program output is captured through the ONE output primitive.
// The sink is heap-allocated so its address is stable across the
// PreparedProgram move (the preparation holds the pointer).
class CapturedSink final : public RuntimeOutputSink {
public:
  void writeUtf8(std::string_view bytes) override {
    output.append(bytes.data(), bytes.size());
  }
  std::string output;
};

struct PreparedProgram {
  SourceProgramSemanticAnalysis program;
  std::shared_ptr<CapturedSink> sink{std::make_shared<CapturedSink>()};
  std::optional<ReferenceProgramPreparation> preparation;
};

PreparedProgram prepareValid(std::string_view source) {
  PreparedProgram prepared{analyze(source), std::make_shared<CapturedSink>(),
                           std::nullopt};
  expect(prepared.program.unitStatus() == CompilationUnitCheckStatus::Valid);
  prepared.preparation =
      prepareReferenceProgram(prepared.program, {}, prepared.sink.get());
  return prepared;
}

ReferenceExecutionResult runMain(const PreparedProgram &prepared,
                                 ReferenceExecutionControls controls) {
  const ReferenceEngineCapabilityAuthority capability{
      *prepared.preparation};
  const auto readiness = analyzeProgramExecutionReadiness(
      prepared.program, SourceEntrySelectionRequest::defaultRootMain(),
      capability);
  expect(readiness.ready());
  if (!readiness.ready())
    return {ReferenceExecutionOutcome::engineFault("not ready"), {}};
  return executeReferenceProgram(*prepared.preparation,
                                 *readiness.certificate, controls);
}

} // namespace

int main() {
  expect(ExactAlgebraicPayload::liveInstanceCount() == 0);

  // N1.4-H: exact construction executes; exact locals reclaim at frame
  // teardown. Static and runtime classes must agree (the executor
  // EngineFaults on disagreement).
  {
    const auto prepared = prepareValid(R"duj(
function main() -> Unit
    Irrational x = sqrt(2)
    Rational y = sqrt(4)
    ()
end
)duj");
    const auto execution = runMain(prepared, {10000, {}, true});
    expect(execution.isNormal());
    expect(ExactAlgebraicPayload::liveInstanceCount() == 0);
  }

  // N1.4-I/J + N1.5-A/B: BOTH fork branches through the REAL outcome
  // transport and the existing handle/case elimination. pick(0) multiplies
  // sqrt(2)*sqrt(2) (exact 2 -> Rational); pick(1) multiplies
  // sqrt(2)*sqrt(3) (exact sqrt(6) -> Irrational). The case that runs
  // proves the committed alternative identity.
  {
    const auto prepared = prepareValid(R"duj(
function mulSame() -> Irrational ? Rational
    sqrt(2) * sqrt(2)
end

function mulDiff() -> Irrational ? Rational
    sqrt(2) * sqrt(3)
end

function showSame() -> Unit
    handle mulSame()
    case Irrational value
        println(1)
    case Rational value
        println(2)
    end
end

function showDiff() -> Unit
    handle mulDiff()
    case Irrational value
        println(1)
    case Rational value
        println(2)
    end
end

function main() -> Unit
    showSame()
    showDiff()
    showSame()
    ()
end
)duj");
    const auto execution = runMain(prepared, {10000, {}, true});
    expect(execution.isNormal());
    // sqrt(2)*sqrt(2) -> Rational case (2), sqrt(2)*sqrt(3) ->
    // Irrational case (1), and repeated execution is deterministic.
    // Branch observability now flows through the program-output
    // capability (println of Int64 markers), not a host binding.
    expect(prepared.sink->output == "2\n1\n2\n");
    expect(ExactAlgebraicPayload::liveInstanceCount() == 0);
  }

  // N1.4-I ordinary rows: Q*Q is an ordinary Rational (no fork state),
  // I+Q is an ordinary Irrational. Exercise through ordinary result
  // contracts and Int64 markers.
  {
    const auto prepared = prepareValid(R"duj(
function qmul() -> Rational
    sqrt(4) * sqrt(9)
end

function iadd() -> Irrational
    sqrt(2) + sqrt(4)
end

function main() -> Unit
    Rational q = qmul()
    Irrational i = iadd()
    ()
end
)duj");
    const auto execution = runMain(prepared, {10000, {}, true});
    expect(execution.isNormal());
    expect(ExactAlgebraicPayload::liveInstanceCount() == 0);
  }

  // N1.4-K bounded temporary reclamation in a REAL loop: each
  // iteration constructs an exact local; the executor must reclaim at
  // the loop back-edge — live payloads stay bounded by the live set,
  // not by iteration count. The observer runs INSIDE the engine.
  {
    const auto prepared = prepareValid(R"duj(
function main() -> Unit
    while Int64 i = 0; i < 50
        Irrational t = sqrt(2)
        println(i)
        i++
    end
end
)duj");
    std::vector<std::size_t> observed;
    ReferenceExecutionControls controls{10000, {}, true};
    controls.hostCallObserver =
        [&](const RuntimeValueStore &, const ReferenceCleanupLedger &) {
          observed.push_back(ExactAlgebraicPayload::liveInstanceCount());
        };
    const auto execution = runMain(prepared, controls);
    expect(execution.isNormal());
    expect(observed.size() == 50);
    for (const auto count : observed)
      expect(count <= 1);
    expect(ExactAlgebraicPayload::liveInstanceCount() == 0);
  }

  // N1.4-K frame teardown: exact locals of a callee are reclaimed when
  // the frame retires — the caller observes zero live payloads after
  // every call, across repeated calls.
  {
    const auto prepared = prepareValid(R"duj(
function makeLocal() -> Int64
    Irrational x = sqrt(2)
    Rational y = sqrt(4)
    42
end

function main() -> Unit
    while Int64 i = 0; i < 10
        Int64 v = makeLocal()
        println(v)
        i++
    end
end
)duj");
    std::vector<std::size_t> observed;
    ReferenceExecutionControls controls{10000, {}, true};
    controls.hostCallObserver =
        [&](const RuntimeValueStore &, const ReferenceCleanupLedger &) {
          observed.push_back(ExactAlgebraicPayload::liveInstanceCount());
        };
    const auto execution = runMain(prepared, controls);
    expect(execution.isNormal());
    expect(observed.size() == 10);
    for (const auto count : observed)
      expect(count == 0);
    expect(ExactAlgebraicPayload::liveInstanceCount() == 0);
  }

  // N1.4-K discarded and statement-temporary exact values are reclaimed
  // at their discharge points (no manual release anywhere).
  {
    const auto prepared = prepareValid(R"duj(
function main() -> Unit
    discard sqrt(2)
    discard (sqrt(3) * sqrt(3))
    println(7)
    ()
end
)duj");
    std::vector<std::size_t> observed;
    ReferenceExecutionControls controls{10000, {}, true};
    controls.hostCallObserver =
        [&](const RuntimeValueStore &, const ReferenceCleanupLedger &) {
          observed.push_back(ExactAlgebraicPayload::liveInstanceCount());
        };
    const auto execution = runMain(prepared, controls);
    expect(execution.isNormal());
    expect(observed.size() == 1);
    if (!observed.empty())
      expect(observed.front() == 0);
    expect(ExactAlgebraicPayload::liveInstanceCount() == 0);
  }

  expect(ExactAlgebraicPayload::liveInstanceCount() == 0);

  std::cerr << "EXACT_EXECUTION_PASS assertions=" << assertions
            << " failures=" << failures << "\n";
  return failures == 0 ? 0 : 1;
}
