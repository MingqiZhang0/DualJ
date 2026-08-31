#include "DualJ/Source/SourceCallableContractFormation.h"
#include "DualJ/Source/SourceAggregateSemantics.h"
#include "DualJ/Tool/PerfDetail.h"

#include <iostream>
#include <source_location>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

using namespace dualj::semantics;
using namespace dualj::source;

namespace {

static_assert(!std::is_default_constructible_v<
              dualj::source::aggregate_world_validation_detail::
                  AggregateWorldValidationPermit>);
static_assert(!std::is_copy_constructible_v<
              dualj::source::aggregate_world_validation_detail::
                  AggregateWorldValidationPermit>);
static_assert(!std::is_move_constructible_v<
              dualj::source::aggregate_world_validation_detail::
                  AggregateWorldValidationPermit>);

int assertions = 0;

[[nodiscard]] bool
expect(bool condition,
       std::source_location location = std::source_location::current()) {
  ++assertions;
  if (!condition)
    std::cerr << "failed aggregate-world witness assertion at "
              << location.line() << "\n";
  return condition;
}

[[nodiscard]] SourceSemanticAuthorities authorities() {
  static const std::vector<SourceKnownCallable> callables;
  static const ConservativeSourceDiscardabilityAuthority discardability;
  static const ConservativeSourceIterationAuthority iteration;
  return SourceSemanticAuthorities{callables, discardability, iteration};
}

constexpr std::string_view kNominals = R"duj(struct Inner
  Float64 x
end

struct Outer
  Inner inner
  Float64 y
end
)duj";

[[nodiscard]] bool analysisSucceeded(
    const SourceProgramContractAnalysis &analysis) {
  bool ok = expect(analysis.program.syntaxDiagnostics.empty());
  ok &= expect(analysis.program.programDiagnostics.empty());
  ok &= expect(!analysis.program.functions.empty());
  for (const auto &function : analysis.program.functions)
    ok &= expect(function.diagnostics.empty());
  return ok;
}

[[nodiscard]] bool productionTransitions(std::string_view expected) {
  const auto analysis = analyzeDualJSourceProgram(
      std::string{kNominals} + R"duj(
function make(Float64 x) -> Inner
  Inner(x = x)
end

function exercise(Float64 x, Bool cond) -> Inner
  a = make(x)
  b = a
  o = Outer(inner = b, y = x)
  c = o.inner
  if cond
    b = c
  else
    b = a
  end
  while cond
    b = c
    break
  end
  return c
end
)duj",
      authorities());
  bool ok = analysisSucceeded(analysis);

  const auto queries = dualj::tool::PerfDetail::qv011Queries;
  const auto hits = dualj::tool::PerfDetail::qv011WitnessHits;
  const auto fallbacks = dualj::tool::PerfDetail::qv011Fallbacks;
  ok &= expect(queries > 0);
  ok &= expect(dualj::tool::PerfDetail::qv011GenerationIncrements > 0);
  ok &= expect(dualj::tool::PerfDetail::qv011ScalarPreservingTransitions > 0);
  ok &= expect(dualj::tool::PerfDetail::qv011ValidatedDeltaTransitions > 0);
  ok &= expect(dualj::tool::PerfDetail::qv011RestorePreservingTransitions > 0);
  ok &= expect(dualj::tool::PerfDetail::qv011RestoreUnknownTransitions == 0);
  ok &= expect(dualj::tool::PerfDetail::qv011WitnessSizeBytes > 0);

  if (expected == "reference") {
    ok &= expect(hits == 0);
    ok &= expect(fallbacks == 0);
    ok &= expect(dualj::tool::PerfDetail::qv011ReferenceExecutions == queries);
  } else if (expected == "validated") {
    ok &= expect(hits == queries);
    ok &= expect(fallbacks == 0);
  } else if (expected == "verify") {
    ok &= expect(hits == queries);
    ok &= expect(fallbacks == 0);
    ok &= expect(dualj::tool::PerfDetail::qv011VerifyExecutions == queries);
    ok &= expect(
        dualj::tool::PerfDetail::qv011VerifyEligibleComparisons == queries);
    ok &= expect(
        dualj::tool::PerfDetail::qv011VerifyPredicateComparisons == 4 * queries);
    ok &= expect(dualj::tool::PerfDetail::qv011VerifyFallbackOnly == 0);
    ok &= expect(dualj::tool::PerfDetail::qv011VerifyMismatches == 0);
  } else if (expected == "unknown") {
    ok &= expect(hits == 0);
    ok &= expect(fallbacks == queries);
  } else if (expected == "verify-unknown") {
    ok &= expect(hits == 0);
    ok &= expect(fallbacks == queries);
    ok &= expect(dualj::tool::PerfDetail::qv011VerifyExecutions == queries);
    ok &= expect(dualj::tool::PerfDetail::qv011VerifyEligibleComparisons == 0);
    ok &= expect(dualj::tool::PerfDetail::qv011VerifyPredicateComparisons == 0);
    ok &= expect(dualj::tool::PerfDetail::qv011VerifyFallbackOnly == queries);
    ok &= expect(dualj::tool::PerfDetail::qv011VerifyMismatches == 0);
  } else {
    ok &= expect(false);
  }
  return ok;
}

[[nodiscard]] bool generationExhaustion() {
  const auto analysis = analyzeDualJSourceProgram(
      std::string{kNominals} + R"duj(
function exhaust(Float64 x, Float64 y) -> Inner
  a = Inner(x = x)
  return a
end
)duj",
      authorities());
  bool ok = analysisSucceeded(analysis);
  ok &= expect(dualj::tool::PerfDetail::qv011Queries > 0);
  ok &= expect(dualj::tool::PerfDetail::qv011GenerationExhaustions > 0);
  // max-1 -> max is the sole permitted increment per Frame.  The next
  // transition saturates fail-closed; no max -> 0 witness can be issued.
  ok &= expect(dualj::tool::PerfDetail::qv011GenerationIncrements ==
               dualj::tool::PerfDetail::qv011GenerationExhaustions);
  ok &= expect(dualj::tool::PerfDetail::qv011WitnessHits == 0);
  ok &= expect(dualj::tool::PerfDetail::qv011Fallbacks ==
               dualj::tool::PerfDetail::qv011Queries);
  ok &= expect(dualj::tool::PerfDetail::qv011RestorePreservingTransitions == 0);
  return ok;
}

} // namespace

int main(int argc, char **argv) {
  const std::string_view scenario = argc > 1 ? argv[1] : "";
  const std::string_view expected = argc > 2 ? argv[2] : "";
  bool ok = false;
  if (scenario == "production")
    ok = productionTransitions(expected);
  else if (scenario == "exhaustion")
    ok = generationExhaustion();
  else
    ok = expect(false);

  std::cout << (ok ? "AGGREGATE_WORLD_WITNESS_PASS"
                   : "AGGREGATE_WORLD_WITNESS_FAIL")
            << " assertions=" << assertions
            << " witness_bytes="
            << dualj::tool::PerfDetail::qv011WitnessSizeBytes << "\n";
  return ok ? 0 : 1;
}
