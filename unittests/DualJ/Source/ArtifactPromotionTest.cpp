#include "DualJ/Source/SourceArtifactPromotionOracle.h"
#include "DualJ/Source/SourceCallableContractFormation.h"
#include "DualJ/Source/SourceProgramReadiness.h"

#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

using namespace dualj::source;

namespace {

class AllowedDiscard final : public SourceDiscardabilityAuthority {
public:
  SourceDiscardabilityDecision query(const SourceDiscardQuery &) const override {
    return SourceDiscardabilityDecision::Allowed;
  }
};

class UnknownIteration final : public SourceIterationAuthority {
public:
  SourceIterationResolution resolve(const SourceIterationQuery &) const override {
    return SourceIterationResolution::unknown();
  }
};

AllowedDiscard discard;
UnknownIteration iteration;
SourceSemanticAuthorities authorities{{}, discard, iteration};

class AllExecution final : public SourceExecutionCapabilityAuthority {
public:
  SourceExecutionAvailabilityAnswer queryExecutionAvailability(
      ResolvedCallableIdentity) const override {
    return {SourceExecutionAvailability::Supported, {}};
  }
};

void clearEnv() {
  unsetenv("DUALJ_F7_R2A");
  unsetenv("DUALJ_F7_R2A_REPORT");
  unsetenv("DUALJ_F7_R2B");
  unsetenv("DUALJ_F7_R2B_BUDGET_BYTES");
  unsetenv("DUALJ_F7_R2B_REPORT");
  unsetenv("DUALJ_ARTIFACT_PROMOTION");
  unsetenv("DUALJ_ARTIFACT_PROMOTION_BUDGET_BYTES");
  unsetenv("DUALJ_ARTIFACT_PROMOTION_REPORT");
}

void setMode(std::string_view mode, std::size_t budget) {
  clearEnv();
  setenv("DUALJ_F7_R2B", std::string{mode}.c_str(), 1);
  setenv("DUALJ_F7_R2B_BUDGET_BYTES", std::to_string(budget).c_str(), 1);
}

SourceProgramContractAnalysis analyze(std::string_view source,
                                      std::string_view mode,
                                      std::size_t budget) {
  setMode(mode, budget);
  return analyzeDualJSourceProgram(source, authorities);
}

bool equivalent(const SourceProgramContractAnalysis &optimized,
                const SourceProgramContractAnalysis &reference) {
  std::vector<std::string> reasons;
  return compareNormalizedSourceProgramResults(
      optimized.program, reference.program, optimized.typeContext.get(),
      reasons);
}

} // namespace

int main() {
  std::size_t assertions = 0;
  const auto expect = [&](bool condition, const char *message) {
    ++assertions;
    if (!condition)
      std::cerr << "artifact-promotion assertion failed: " << message << '\n';
    return condition;
  };
  bool ok = true;
  constexpr auto unlimited = std::numeric_limits<std::size_t>::max();

  const std::string_view allHit =
      "function leaf(Int64 x) -> Int64\n"
      "    x + 1\n"
      "end\n"
      "function main() -> Int64\n"
      "    leaf(4)\n"
      "end\n";
  const auto reference = analyze(allHit, "reference", unlimited);
  const auto promoted = analyze(allHit, "promotion", unlimited);
  ok &= expect(promoted.formation.promotionResearch != nullptr,
               "promotion state retained");
  ok &= expect(equivalent(promoted, reference),
               "all-hit promotion equals reference");
  const auto &allStats = *promoted.formation.promotionResearch;
  ok &= expect(allStats.promotedFunctions == 2 &&
                   allStats.replayedFunctions == 0,
               "all-hit promoted/replayed counts");
  ok &= expect(allStats.productionFlowFunctionExecutions == 0 &&
                   allStats.productionResultFunctionExecutions == 0,
               "all-hit skips production function work");
  ok &= expect(allStats.witnessMatches == 2 && allStats.witnessMisses == 0,
               "all-hit requires witness matches");

  const auto zero = analyze(allHit, "promotion", 0);
  ok &= expect(equivalent(zero, reference), "zero budget equals reference");
  const auto &zeroStats = *zero.formation.promotionResearch;
  ok &= expect(zeroStats.promotedFunctions == 0 &&
                   zeroStats.replayedFunctions == 2,
               "zero budget replays every root");
  ok &= expect(zeroStats.candidatesDroppedByBudget == 2,
               "zero budget records deterministic misses");
  ok &= expect(zeroStats.productionFlowFunctionExecutions == 2 &&
                   zeroStats.productionResultFunctionExecutions == 2,
               "zero budget executes reference helpers");

  const auto firstCharge = allStats.candidates.front().accountedRetainedBytes;
  const auto partial = analyze(allHit, "promotion", firstCharge);
  ok &= expect(equivalent(partial, reference),
               "partial budget equals reference");
  const auto &partialStats = *partial.formation.promotionResearch;
  ok &= expect(partialStats.candidatesRetained == 1 &&
                   partialStats.candidatesDroppedByBudget == 1,
               "partial budget retains deterministic prefix");
  ok &= expect(partialStats.promotedFunctions == 1 &&
                   partialStats.replayedFunctions == 1,
               "partial budget produces mixed assembly");

  const std::string_view demandMiss =
      "function caller(Int64 n) -> Int64\n"
      "    callee(n)\n"
      "end\n"
      "function callee(Int64 n) -> Int64\n"
      "    n + 1\n"
      "end\n";
  const auto demandReference = analyze(demandMiss, "reference", unlimited);
  const auto demandPromotion = analyze(demandMiss, "promotion", unlimited);
  ok &= expect(equivalent(demandPromotion, demandReference),
               "witness miss mixed result equals reference");
  const auto &demandStats = *demandPromotion.formation.promotionResearch;
  ok &= expect(demandStats.promotedFunctions == 1 &&
                   demandStats.replayedFunctions == 1,
               "demand-before-Complete mixes promotion and replay");
  ok &= expect(demandStats.productionFlowFunctionExecutions == 1 &&
                   demandStats.productionResultFunctionExecutions == 1,
               "only witness miss executes production body work");
  ok &= expect(demandStats.witnessMatches == 1 &&
                   demandStats.witnessMisses == 1,
               "promotion count is bounded by witness matches");

  const auto verified = analyze(allHit, "verify", unlimited);
  const auto &verifyStats = *verified.formation.promotionResearch;
  ok &= expect(verifyStats.verifyComparisons == 1 &&
                   verifyStats.verifyMismatches == 0,
               "VERIFY independently matches reference");

  setMode("reference", unlimited);
  const auto readinessReference =
      analyzeDualJSourceProgramSemantics(allHit, authorities);
  setMode("promotion", unlimited);
  const auto readinessPromotion =
      analyzeDualJSourceProgramSemantics(allHit, authorities);
  ok &= expect(readinessPromotion.unitStatus() ==
                   readinessReference.unitStatus(),
               "unit status remains reference-equivalent");
  bool edgesEqual = readinessPromotion.callEdges().size() ==
                    readinessReference.callEdges().size();
  if (edgesEqual)
    for (std::size_t i = 0; i < readinessPromotion.callEdges().size(); ++i) {
      const auto &a = readinessPromotion.callEdges()[i];
      const auto &b = readinessReference.callEdges()[i];
      edgesEqual = edgesEqual && a.caller == b.caller &&
                   a.callee == b.callee && a.span == b.span;
    }
  ok &= expect(edgesEqual, "call effects derive identical ordered call edges");
  const auto referenceEntry =
      resolveProgramEntry(readinessReference,
                          SourceEntrySelectionRequest::defaultRootMain());
  const auto promotionEntry =
      resolveProgramEntry(readinessPromotion,
                          SourceEntrySelectionRequest::defaultRootMain());
  bool reachabilityEqual = referenceEntry.symbol.has_value() &&
                           promotionEntry.symbol.has_value();
  if (reachabilityEqual) {
    const auto a = computeProgramReachability(*referenceEntry.symbol,
                                              readinessReference.callEdges());
    const auto b = computeProgramReachability(*promotionEntry.symbol,
                                              readinessPromotion.callEdges());
    reachabilityEqual = a.reachableInternal == b.reachableInternal &&
                        a.reachableExternal == b.reachableExternal;
  }
  ok &= expect(reachabilityEqual,
               "reachability projection remains reference-equivalent");
  AllExecution execution;
  const auto referenceReadiness = analyzeProgramExecutionReadiness(
      readinessReference, SourceEntrySelectionRequest::defaultRootMain(),
      execution);
  const auto promotionReadiness = analyzeProgramExecutionReadiness(
      readinessPromotion, SourceEntrySelectionRequest::defaultRootMain(),
      execution);
  bool readinessEqual =
      referenceReadiness.ready() == promotionReadiness.ready() &&
      referenceReadiness.diagnostics.size() ==
          promotionReadiness.diagnostics.size();
  if (readinessEqual)
    for (std::size_t i = 0; i < referenceReadiness.diagnostics.size(); ++i)
      readinessEqual = readinessEqual &&
                       referenceReadiness.diagnostics[i].kind ==
                           promotionReadiness.diagnostics[i].kind;
  ok &= expect(readinessEqual,
               "readiness disposition remains reference-equivalent");

  const std::string_view rootDiagnostic =
      "return 1\n"
      "function main() -> Int64\n"
      "    0\n"
      "end\n";
  const auto diagnosticReference =
      analyze(rootDiagnostic, "reference", unlimited);
  const auto diagnosticPromotion =
      analyze(rootDiagnostic, "promotion", unlimited);
  ok &= expect(equivalent(diagnosticPromotion, diagnosticReference),
               "root-only diagnostics remain reference-equivalent");
  ok &= expect(!diagnosticPromotion.program.programDiagnostics.empty() &&
                   diagnosticPromotion.program.programDiagnostics.front().kind ==
                       SourceDiagnosticKind::ReturnOutsideCallable,
               "root-only diagnostic is preserved");

  const std::string_view recursion =
      "function f(Int64 n) -> Int64\n"
      "    if n == 0\n"
      "        0\n"
      "    else\n"
      "        f(n - 1)\n"
      "    end\n"
      "end\n";
  const auto recursionReference = analyze(recursion, "reference", unlimited);
  const auto recursionPromotion = analyze(recursion, "promotion", unlimited);
  ok &= expect(equivalent(recursionPromotion, recursionReference),
               "recursion fail-closed replay equals reference");
  ok &= expect(recursionPromotion.formation.promotionResearch
                       ->promotedFunctions == 0 &&
                   recursionPromotion.formation.promotionResearch
                           ->replayedFunctions == 1,
               "recursion never promotes");

  // F7-4R2C freeze tests: the qualified default is Promotion; the reference
  // escape hatch and the fail-closed laws must survive future edits.
  clearEnv();
  const auto defaulted = analyzeDualJSourceProgram(allHit, authorities);
  ok &= expect(defaulted.formation.promotionResearch != nullptr &&
                   defaulted.formation.promotionResearch->executionMode ==
                       SourcePromotionExecutionMode::Promotion,
               "freeze: unset environment defaults to promotion");
  ok &= expect(defaulted.formation.promotionResearch->promotedFunctions == 2 &&
                   defaulted.formation.promotionResearch->replayedFunctions == 0,
               "freeze: default promotes the all-hit program");
  ok &= expect(equivalent(defaulted, reference),
               "freeze: default output equals forced reference");

  clearEnv();
  setenv("DUALJ_ARTIFACT_PROMOTION", "reference", 1);
  const auto forcedReference = analyzeDualJSourceProgram(allHit, authorities);
  ok &= expect(forcedReference.formation.promotionResearch == nullptr,
               "freeze: forced reference engages no promotion machinery");
  ok &= expect(equivalent(forcedReference, reference),
               "freeze: forced reference equals recorded reference");

  clearEnv();
  setenv("DUALJ_ARTIFACT_PROMOTION", "verify", 1);
  const auto stableVerify = analyzeDualJSourceProgram(allHit, authorities);
  ok &= expect(stableVerify.formation.promotionResearch != nullptr &&
                   stableVerify.formation.promotionResearch->verifyComparisons ==
                       1 &&
                   stableVerify.formation.promotionResearch->verifyMismatches ==
                       0,
               "freeze: stable verify runs the independent reference");

  clearEnv();
  setenv("DUALJ_ARTIFACT_PROMOTION_BUDGET_BYTES", "0", 1);
  const auto stableZero = analyzeDualJSourceProgram(allHit, authorities);
  ok &= expect(stableZero.formation.promotionResearch != nullptr &&
                   stableZero.formation.promotionResearch->promotedFunctions ==
                       0 &&
                   stableZero.formation.promotionResearch->replayedFunctions ==
                       2,
               "freeze: stable zero budget forces replay");
  ok &= expect(equivalent(stableZero, reference),
               "freeze: stable zero budget equals reference");

  clearEnv();
  const auto defaultDemand = analyzeDualJSourceProgram(demandMiss, authorities);
  ok &= expect(defaultDemand.formation.promotionResearch->promotedFunctions <=
                   defaultDemand.formation.promotionResearch->witnessMatches,
               "freeze: promotion never exceeds witness matches");
  ok &= expect(defaultDemand.formation.promotionResearch->witnessMisses ==
                   defaultDemand.formation.promotionResearch->replayedFunctions,
               "freeze: every witness miss replays");
  ok &= expect(equivalent(defaultDemand, demandReference),
               "freeze: default miss path equals reference");

  clearEnv();
  if (!ok)
    return 1;
  std::cout << "authority-validated artifact promotion: PASS assertions="
            << assertions << '\n';
  return 0;
}
