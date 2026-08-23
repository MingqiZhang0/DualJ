#include "DualJ/Runtime/ReferenceExecutor.h"
#include "DualJ/Runtime/ReferenceExecutionContext.h"
#include "DualJ/Source/ProductionSourceDiscardabilityAuthority.h"
#include "DualJ/Source/StandardHostCallables.h"

#include <cstdint>
#include <iostream>
#include <source_location>
#include <string_view>

// DualJ 0.0.1 occupied-slot declaration guard certificates. The
// guard is a RUNTIME INVARIANT GUARD, not a source diagnostic: with
// correct preparation plus the loop-local lifetime discharges, valid
// source can never re-execute a declaration-without-initializer into
// a Present slot. A genuine prepared/runtime-state contradiction must
// therefore fail closed as EngineFault - never silent overwrite,
// never implicit reinitialization, never auto-retire, never ignore.
//
// The TEST-ONLY executeOccupiedSlotProbe seam drives the REAL
// executor statement path against a hand-built occupied frame:
//
//   CERT-G1 Copy (Int64) occupant: contradictory introducesBinding
//            declaration -> EngineFault with the exact guard
//            wording "declaration into an occupied slot"
//   CERT-G2 String occupant (requiresCleanup, live owned payload +
//            active duty): the rejected declaration leaves the
//            occupant untouched (payload still live, duty still
//            active) and ordinary frame teardown then retires it
//            exactly once - no silent destroy-and-replace, no
//            double release, no leaked cleanup responsibility

using namespace dualj::semantics;
using namespace dualj::source;
using namespace dualj::runtime;

namespace {

std::size_t assertionCount = 0;
std::size_t failureCount = 0;

[[nodiscard]] bool expect(
    bool condition,
    std::source_location location = std::source_location::current()) {
  ++assertionCount;
  if (!condition) {
    ++failureCount;
    std::cerr << "failed occupied-slot-guard assertion at "
              << location.line() << "\n";
  }
  return condition;
}

} // namespace

int main() {
  bool ok = true;

  // A minimal real preparation through the production chain: the
  // probe only needs it to construct the engine; it is not consulted
  // by the guarded statement path.
  ProductionSourceDiscardabilityAuthority discardability;
  ConservativeSourceIterationAuthority iteration;
  const auto hostDeclarations = standardHostCallableDeclarations();
  const SourceSemanticAuthorities authorities{
      {}, discardability, iteration, hostDeclarations};
  auto analysis = analyzeDualJSourceProgramSemantics(
      "function main() -> Unit\n"
      "end\n",
      authorities);
  ok &= expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto preparation = prepareReferenceProgram(analysis);

  // CERT-G1: Copy (Int64) occupant. The guard must reject with the
  // exact production EngineFault wording, not accept or reword into
  // another category.
  {
    const ReferenceOccupiedSlotProbe probe{false, {}};
    const auto result = executeOccupiedSlotProbe(preparation, probe);
    ok &= expect(result.outcome.kind ==
                 ReferenceExecutionOutcomeKind::EngineFault);
    ok &= expect(result.outcome.message ==
                 "declaration into an occupied slot");
  }

  // CERT-G2: String occupant with a live owned payload and an active
  // cleanup duty. The rejected declaration must not silently
  // destroy-and-replace the old payload; ordinary frame teardown
  // must then retire it exactly once (no double release, no leaked
  // cleanup responsibility).
  {
    const ReferenceOccupiedSlotProbe probe{true, "live"};
    const auto result = executeOccupiedSlotProbe(preparation, probe);
    ok &= expect(result.outcome.kind ==
                 ReferenceExecutionOutcomeKind::EngineFault);
    ok &= expect(result.outcome.message ==
                 "declaration into an occupied slot");
    ok &= expect(result.occupantSurvivedRejection);
    ok &= expect(result.teardownSucceeded);
  }

  if (failureCount != 0)
    return 1;
  std::cout << "OCCUPIED_SLOT_GUARD_PASS assertions=" << assertionCount
            << "\n";
  return 0;
}
