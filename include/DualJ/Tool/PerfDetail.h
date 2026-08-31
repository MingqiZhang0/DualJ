#ifndef DUALJ_TOOL_PERFDETAIL_H
#define DUALJ_TOOL_PERFDETAIL_H

#include <array>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string_view>
#include <vector>

namespace dualj::tool {

// F7-2 fine-grained hotspot attribution counters. Opt-in via
// DUALJ_PERF_DETAIL=1 (any non-empty value other than "0"). When disabled
// every instrumented site costs one predictable branch and increments
// nothing, so default compiler behavior is byte-for-byte unchanged. When
// enabled, counters aggregate process-wide and emitSummary() writes one
// "DUALJ_PERF_DETAIL <name>=<value>" record per counter to stderr; the
// instrumented phases additionally emit compact per-function records:
//
//   DUALJ_PERF_DETAIL component=contract function=<symbolId> flow_ns=<ns>
//   DUALJ_PERF_DETAIL component=contract function=<symbolId> result_ns=<ns>
//   DUALJ_PERF_DETAIL component=result  function=<callableId> nodes=<n>
//
// Counters are coarse components only: no per-node stderr, no heap, no
// locks. Fine-grained per-event tracing is out of scope for F7-2.
class PerfDetail {
public:
  enum class Qv011Mode : std::uint8_t { Reference, Validated, Verify };

  // F7-8R2 aggregate-world witness execution mode.  Full qualification made
  // Validated the production default; explicit reference and verify remain
  // available, while every unknown spelling fails safe to Reference.
  [[nodiscard]] static Qv011Mode qv011Mode() {
    static const Qv011Mode value = [] {
      const char *raw = std::getenv("DUALJ_QV011_MODE");
      if (raw == nullptr || raw[0] == '\0')
        return Qv011Mode::Validated;
      const std::string_view mode{raw};
      if (mode == "validated" || mode == "VALIDATED")
        return Qv011Mode::Validated;
      if (mode == "verify" || mode == "VERIFY")
        return Qv011Mode::Verify;
      return Qv011Mode::Reference;
    }();
    return value;
  }

  // Test/research seam: make every private witness ineligible without
  // changing the aggregate world.  VALIDATED/VERIFY must then execute the
  // complete authoritative fallback chain.
  [[nodiscard]] static bool qv011ForceUnknown() {
    static const bool value = [] {
      const char *raw = std::getenv("DUALJ_QV011_FORCE_UNKNOWN");
      return raw != nullptr && raw[0] != '\0' && raw[0] != '0';
    }();
    return value;
  }

  // Correctness-test seam only: start a Frame one step below exhaustion so
  // two predicate-relevant publications exercise saturation without an
  // impractical 2^64 transition loop.  No other spelling changes production.
  [[nodiscard]] static std::optional<std::uint64_t>
  qv011TestInitialGeneration() {
    static const std::optional<std::uint64_t> value = [] {
      const char *raw = std::getenv("DUALJ_QV011_TEST_INITIAL_GENERATION");
      if (raw != nullptr && std::string_view{raw} == "max-1")
        return std::optional<std::uint64_t>{~std::uint64_t{0} - 1};
      return std::optional<std::uint64_t>{};
    }();
    return value;
  }

  // Correctness-test seam only: corrupt one coordinate of the otherwise
  // valid private permit.  The production world and authoritative fallback
  // inputs remain untouched, so each spelling proves one fail-closed
  // provenance boundary without manufacturing a public trust token.
  [[nodiscard]] static std::string_view qv011TestPermitFault() {
    static const std::string_view value = [] {
      const char *raw = std::getenv("DUALJ_QV011_TEST_PERMIT_FAULT");
      if (raw == nullptr)
        return std::string_view{};
      const std::string_view fault{raw};
      if (fault == "owner" || fault == "generation" || fault == "context")
        return fault;
      return std::string_view{};
    }();
    return value;
  }

  [[nodiscard]] static bool enabled() {
    static const bool value = [] {
      const char *raw = std::getenv("DUALJ_PERF_DETAIL");
      return raw != nullptr && raw[0] != '\0' && raw[0] != '0';
    }();
    return value;
  }

  // F7-5R1 RS-009 research is separately opt-in so ordinary
  // DUALJ_PERF_DETAIL attribution does not pay for a shadow registry index.
  // The shadow is differential evidence only: production semantics continue
  // to consume the authoritative linear result.
  [[nodiscard]] static bool rs009ResearchEnabled() {
    static const bool value = [] {
      const char *raw = std::getenv("DUALJ_RS009_RESEARCH");
      return enabled() && raw != nullptr && raw[0] != '\0' && raw[0] != '0';
    }();
    return value;
  }

  // F7-6R1 QV-006 research is independently opt-in. The authoritative
  // source-flow well-formedness predicate is still recomputed on every call;
  // the arena-local shadow table is differential evidence only.
  [[nodiscard]] static bool qv006ResearchEnabled() {
    static const bool value = [] {
      const char *raw = std::getenv("DUALJ_QV006_RESEARCH");
      return enabled() && raw != nullptr && raw[0] != '\0' && raw[0] != '0';
    }();
    return value;
  }

  // F7-8R1 QV-011 research is independently opt-in. Production aggregate
  // Copy still executes the complete authority -> topology -> type -> value
  // validator chain. The research witness only predicts eligibility for an
  // exact SourceResultProducer-owned snapshot; the shadow then runs all four
  // authoritative predicates independently and aborts on disagreement.
  [[nodiscard]] static bool qv011ResearchEnabled() {
    static const bool value = [] {
      const char *raw = std::getenv("DUALJ_QV011_RESEARCH");
      return enabled() && raw != nullptr && raw[0] != '\0' && raw[0] != '0';
    }();
    return value;
  }

  // F7-7R1 projection research is separately opt-in. The authoritative
  // FunctionAnalyzer::project result remains the only result consumed by the
  // compiler. The optional shadow records a normalized candidate and aborts
  // on disagreement; it never answers a production query.
  [[nodiscard]] static bool projectResearchEnabled() {
    static const bool value = [] {
      const char *raw = std::getenv("DUALJ_PROJECT_RESEARCH");
      return enabled() && raw != nullptr && raw[0] != '\0' && raw[0] != '0';
    }();
    return value;
  }

  [[nodiscard]] static bool projectShadowEnabled() {
    static const bool value = [] {
      const char *raw = std::getenv("DUALJ_PROJECT_SHADOW");
      return projectResearchEnabled() && raw != nullptr && raw[0] != '\0' &&
             raw[0] != '0';
    }();
    return value;
  }

  static void emitFunction(std::string_view component,
                           std::uint64_t functionId, std::string_view field,
                           std::uint64_t value) {
    std::cerr << "DUALJ_PERF_DETAIL component=" << component
              << " function=" << functionId << " " << field << "=" << value
              << "\n";
  }

  static void emit(std::string_view name, std::uint64_t value) {
    std::cerr << "DUALJ_PERF_DETAIL " << name << "=" << value << "\n";
  }

  // RAII wall-clock accumulator; reads the clock only when enabled.
  class Timer {
  public:
    explicit Timer(std::uint64_t &accumulator) : accumulator_(accumulator) {
      if (enabled())
        start_.emplace(std::chrono::steady_clock::now());
    }
    Timer(const Timer &) = delete;
    Timer &operator=(const Timer &) = delete;
    ~Timer() {
      if (start_.has_value())
        accumulator_ += std::chrono::duration_cast<std::chrono::nanoseconds>(
                            std::chrono::steady_clock::now() - *start_)
                            .count();
    }

  private:
    std::uint64_t &accumulator_;
    std::optional<std::chrono::steady_clock::time_point> start_;
  };

  enum class Rs009LookupKind : std::size_t {
    retireDestination,
    sourceValue,
    selfStage,
    selfReinstall,
    count,
  };

  // Times applyCanonicalAssignment from entry, but commits the sample only
  // after the caller proves this is a non-aggregate overwrite of an
  // initialized destination. Marking also scopes the exact ValueRecord scans
  // below; nested semantic kernels remain authoritative and unchanged.
  class Rs009ScalarOverwriteTimer {
  public:
    Rs009ScalarOverwriteTimer() {
      if (rs009ResearchEnabled())
        start_.emplace(std::chrono::steady_clock::now());
    }
    Rs009ScalarOverwriteTimer(const Rs009ScalarOverwriteTimer &) = delete;
    Rs009ScalarOverwriteTimer &
    operator=(const Rs009ScalarOverwriteTimer &) = delete;
    ~Rs009ScalarOverwriteTimer() {
      if (!marked_)
        return;
      --rs009LookupScopeDepth;
      rs009ScalarOverwriteNs +=
          std::chrono::duration_cast<std::chrono::nanoseconds>(
              std::chrono::steady_clock::now() - *start_)
              .count();
    }

    void mark() {
      if (!start_.has_value() || marked_)
        return;
      marked_ = true;
      ++rs009ScalarOverwrites;
      ++rs009LookupScopeDepth;
    }

  private:
    std::optional<std::chrono::steady_clock::time_point> start_;
    bool marked_ = false;
  };

  [[nodiscard]] static bool rs009LookupScopeActive() {
    return rs009ResearchEnabled() && rs009LookupScopeDepth != 0;
  }

  static void observeRs009Lookup(
      Rs009LookupKind kind, std::uint64_t registrySize,
      std::uint64_t examined, std::uint64_t elapsedNs,
      std::optional<std::size_t> linearOrdinal,
      std::optional<std::size_t> shadowOrdinal,
      std::uint64_t shadowLookupNs) {
    if (!rs009LookupScopeActive())
      return;
    const auto slot = static_cast<std::size_t>(kind);
    ++rs009RegistryLookups;
    rs009RecordsExamined += examined;
    rs009LookupNs += elapsedNs;
    rs009ShadowLookupNs += shadowLookupNs;
    rs009RegistrySizeSum += registrySize;
    rs009MaxRecordsExamined =
        std::max(rs009MaxRecordsExamined, examined);
    rs009MaxRegistrySize = std::max(rs009MaxRegistrySize, registrySize);
    ++rs009LookupCallsByKind[slot];
    rs009LookupExaminedByKind[slot] += examined;
    rs009LookupNsByKind[slot] += elapsedNs;
    if (examined <= 8)
      ++rs009ScanHistogram[0];
    else if (examined <= 32)
      ++rs009ScanHistogram[1];
    else if (examined <= 128)
      ++rs009ScanHistogram[2];
    else if (examined <= 512)
      ++rs009ScanHistogram[3];
    else
      ++rs009ScanHistogram[4];
    ++rs009ShadowComparisons;
    if (linearOrdinal.has_value())
      ++rs009LinearFound;
    if (shadowOrdinal.has_value())
      ++rs009ShadowFound;
    if (linearOrdinal != shadowOrdinal) {
      ++rs009ShadowMismatches;
      std::abort(); // opt-in research differential invariant violation
    }
  }

  static void observeRs009ShadowInsertion(std::uint64_t capacity,
                                          std::uint64_t populated,
                                          std::uint64_t elapsedNs) {
    if (!rs009ResearchEnabled())
      return;
    rs009ShadowCapacityMax = std::max(rs009ShadowCapacityMax, capacity);
    rs009ShadowPopulatedMax = std::max(rs009ShadowPopulatedMax, populated);
    ++rs009ShadowInsertions;
    rs009ShadowMaintenanceNs += elapsedNs;
  }

  static inline std::uint64_t rs009LookupScopeDepth = 0;
  static inline std::uint64_t rs009ScalarOverwrites = 0;
  static inline std::uint64_t rs009ScalarOverwriteNs = 0;
  static inline std::uint64_t rs009RegistryLookups = 0;
  static inline std::uint64_t rs009RecordsExamined = 0;
  static inline std::uint64_t rs009MaxRecordsExamined = 0;
  static inline std::uint64_t rs009RegistrySizeSum = 0;
  static inline std::uint64_t rs009MaxRegistrySize = 0;
  static inline std::uint64_t rs009LookupNs = 0;
  static inline std::uint64_t rs009ShadowLookupNs = 0;
  static inline std::uint64_t rs009ShadowComparisons = 0;
  static inline std::uint64_t rs009ShadowMismatches = 0;
  static inline std::uint64_t rs009LinearFound = 0;
  static inline std::uint64_t rs009ShadowFound = 0;
  static inline std::uint64_t rs009ShadowCapacityMax = 0;
  static inline std::uint64_t rs009ShadowPopulatedMax = 0;
  static inline std::uint64_t rs009ShadowInsertions = 0;
  static inline std::uint64_t rs009ShadowMaintenanceNs = 0;
  static inline std::array<std::uint64_t, 4> rs009LookupCallsByKind{};
  static inline std::array<std::uint64_t, 4> rs009LookupExaminedByKind{};
  static inline std::array<std::uint64_t, 4> rs009LookupNsByKind{};
  static inline std::array<std::uint64_t, 5> rs009ScanHistogram{};

  // Contract formation (formSourceCallableContracts).
  static inline std::uint64_t contractFunctions = 0;
  static inline std::uint64_t contractFlowNs = 0;
  static inline std::uint64_t contractResultNs = 0;

  // Result production (Analyzer).
  static inline std::uint64_t resultFunctionCalls = 0;
  static inline std::uint64_t resultNodeVisits = 0;
  static inline std::uint64_t resultFieldAccesses = 0;
  static inline std::uint64_t resultFieldPathSegments = 0;
  static inline std::uint64_t resultFieldWorldExamined = 0;
  static inline std::uint64_t resultProvenanceDerives = 0;
  static inline std::uint64_t resultProvenanceExamined = 0;
  static inline std::uint64_t resultIdentifierReads = 0;
  static inline std::uint64_t resultCallSites = 0;
  static inline std::uint64_t resultSnapshotCalls = 0;
  static inline std::uint64_t resultSnapshotExamined = 0;
  static inline std::uint64_t resultCallNs = 0;
  static inline std::uint64_t resultCallArgsNs = 0;
  static inline std::uint64_t resultCallResolveNs = 0;
  static inline std::uint64_t resultCallObserveNs = 0;
  static inline std::uint64_t resultCallKernelNs = 0;
  static inline std::uint64_t resultCallResultNs = 0;
  static inline std::uint64_t resultAssignNs = 0;
  static inline std::uint64_t resultAssignRetireNs = 0;

  // F7-8R0 contract-result envelope decomposition. These are real stages of
  // Analyzer::analyzeFunction, routed by AnalysisPass below so formation and
  // any authoritative production replay never contaminate one another.
  // The stages are siblings; their sum is comparable with the enclosing
  // contract_result_ns but does not include caller-side contract projection.
  static inline std::uint64_t resultPrepareContractNs = 0;
  static inline std::uint64_t resultPrepareProductionNs = 0;
  static inline std::uint64_t resultPrepareOtherNs = 0;
  static inline std::uint64_t resultBodyContractNs = 0;
  static inline std::uint64_t resultBodyProductionNs = 0;
  static inline std::uint64_t resultBodyOtherNs = 0;
  static inline std::uint64_t resultExitAggregationContractNs = 0;
  static inline std::uint64_t resultExitAggregationProductionNs = 0;
  static inline std::uint64_t resultExitAggregationOtherNs = 0;
  static inline std::uint64_t resultEvidenceContractNs = 0;
  static inline std::uint64_t resultEvidenceProductionNs = 0;
  static inline std::uint64_t resultEvidenceOtherNs = 0;
  static inline std::uint64_t resultSnapshotContractNs = 0;
  static inline std::uint64_t resultSnapshotProductionNs = 0;
  static inline std::uint64_t resultSnapshotOtherNs = 0;
  static inline std::uint64_t resultAssemblyContractNs = 0;
  static inline std::uint64_t resultAssemblyProductionNs = 0;
  static inline std::uint64_t resultAssemblyOtherNs = 0;

  // Whole-program linear scans inside per-function analysis.
  static inline std::uint64_t lexicalDeclScanCalls = 0;
  static inline std::uint64_t lexicalDeclScanExamined = 0;
  static inline std::uint64_t lexicalDeclScanMaxExamined = 0;
  static inline std::uint64_t lexicalDeclScanNs = 0;
  static inline std::uint64_t prepareFrameScanCalls = 0;
  static inline std::uint64_t prepareFrameScanExamined = 0;
  static inline std::uint64_t importDiagScanExamined = 0;

  // Lexical resolution container lookups (linear helpers).
  static inline std::uint64_t lexicalFindScopeCalls = 0;
  static inline std::uint64_t lexicalFindScopeExamined = 0;
  static inline std::uint64_t lexicalFindScopeMaxExamined = 0;
  static inline std::uint64_t lexicalFindScopeNs = 0;
  static inline std::uint64_t lexicalFindDeclarationCalls = 0;
  static inline std::uint64_t lexicalFindDeclarationExamined = 0;
  static inline std::uint64_t lexicalFindDeclarationMaxExamined = 0;
  static inline std::uint64_t lexicalFindDeclarationNs = 0;
  static inline std::uint64_t lexicalFindBindingCalls = 0;
  static inline std::uint64_t lexicalFindBindingExamined = 0;
  static inline std::uint64_t lexicalFindBindingMaxExamined = 0;
  static inline std::uint64_t lexicalFindBindingNs = 0;
  static inline std::uint64_t lexicalFindCallableCalls = 0;
  static inline std::uint64_t lexicalFindCallableExamined = 0;
  static inline std::uint64_t lexicalFindCallableMaxExamined = 0;
  static inline std::uint64_t lexicalFindCallableNs = 0;
  static inline std::uint64_t lexicalFindMathematicalCalls = 0;
  static inline std::uint64_t lexicalFindMathematicalExamined = 0;
  static inline std::uint64_t lexicalFindMathematicalMaxExamined = 0;
  static inline std::uint64_t lexicalFindMathematicalNs = 0;

  // -------------------------------------------------------------------
  // F7-3I2 post-I1 aggregate-result instantiation attribution.
  //
  // Region timers (ns): the phases of instantiateAggregateResultValue
  // plus the caller-side delta commit. timeBool preserves the exact
  // short-circuit structure of the validator chain: a validator's
  // callable is invoked only when the caller actually evaluates it,
  // exactly as production behaves without instrumentation.
  // -------------------------------------------------------------------

  // Increments a work counter only when enabled.
  static void count(std::uint64_t &counter, std::uint64_t amount) {
    if (enabled())
      counter += amount;
  }

  // Times one boolean predicate call. The callable is evaluated exactly
  // once and only when actually invoked; the clock is read only when
  // enabled.
  template <typename F>
  [[nodiscard]] static bool timeBool(std::uint64_t &accumulator, F &&fn) {
    if (!enabled())
      return fn();
    const auto start = std::chrono::steady_clock::now();
    const bool result = fn();
    accumulator += std::chrono::duration_cast<std::chrono::nanoseconds>(
                       std::chrono::steady_clock::now() - start)
                       .count();
    return result;
  }

  template <typename F>
  [[nodiscard]] static bool timeBoolPair(std::uint64_t &total,
                                         std::uint64_t &lane, F &&fn) {
    if (!enabled())
      return fn();
    const auto start = std::chrono::steady_clock::now();
    const bool result = fn();
    const auto elapsed =
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - start)
            .count();
    total += elapsed;
    lane += elapsed;
    return result;
  }

  template <typename F>
  [[nodiscard]] static bool timeBoolPair(std::uint64_t &total,
                                         std::uint64_t &lane,
                                         std::uint64_t &origin, F &&fn) {
    if (!enabled())
      return fn();
    const auto start = std::chrono::steady_clock::now();
    const bool result = fn();
    const auto elapsed =
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - start)
            .count();
    total += elapsed;
    lane += elapsed;
    origin += elapsed;
    return result;
  }

  // Region timers.
  static inline std::uint64_t aggregateInstantiationCalls = 0;
  static inline std::uint64_t aggregateInstantiationTotalNs = 0;
  static inline std::uint64_t aggregatePrepareNs = 0;
  static inline std::uint64_t aggregateProspectiveCopyNs = 0;
  // F7-3I3: one shared scratch build per prospective world replaces the
  // per-validator sort/index construction of QV3-01..QV3-04; the QV
  // timers below then measure the scratch-aware validator bodies. The
  // accounting identity is old(qv01..qv05) vs new(scratch_build +
  // scratch-aware qv01..qv05) -- build cost is never hidden.
  static inline std::uint64_t aggregateScratchBuildNs = 0;
  static inline std::uint64_t aggregateQv01Ns = 0;
  static inline std::uint64_t aggregateQv02Ns = 0;
  static inline std::uint64_t aggregateQv03Ns = 0;
  static inline std::uint64_t aggregateQv04Ns = 0;
  static inline std::uint64_t aggregateQv05Ns = 0;
  static inline std::uint64_t aggregateQv06Ns = 0;
  static inline std::uint64_t aggregateCommitNs = 0;

  // Work-volume counters (algorithmic work, counted at source level by
  // input sizes -- never by comparator callbacks).
  static inline std::uint64_t aggregateMintedIdentities = 0;
  static inline std::uint64_t aggregateValueRecordsCopied = 0;
  static inline std::uint64_t aggregateGraphRecordsCopied = 0;
  static inline std::uint64_t aggregateChildEdgesCopied = 0;
  static inline std::uint64_t aggregateCleanupObligationsCopied = 0;
  // F7-3I3 scratch volumes (the sort work formerly counted as per-
  // validator *_sorted / *_index_entries now happens once here).
  static inline std::uint64_t aggregateScratchValueEntries = 0;
  static inline std::uint64_t aggregateScratchParentEntries = 0;
  static inline std::uint64_t aggregateScratchChildOwnerEntries = 0;
  static inline std::uint64_t aggregateQv03Lookups = 0;
  static inline std::uint64_t aggregateQv04Lookups = 0;
  static inline std::uint64_t aggregateQv05IdsSorted = 0;
  static inline std::uint64_t aggregateQv06RecordsExamined = 0;
  static inline std::uint64_t aggregateQv06FieldsCompared = 0;

  // Second-level prepare-phase attribution (inside the recursive delta
  // construction): schema derivation and the formation gate (QV3-09),
  // the two freshness scans (QV3-07), and minted/emitted dedup volumes
  // (QV3-08). Freshness "examined" counters record full-scan sizes: on
  // the success path a fresh identity is never found, so each scan runs
  // to completion; on a failure path the instantiation aborts anyway.
  static inline std::uint64_t aggregateSchemaDeriveNs = 0;
  static inline std::uint64_t aggregateFormationNs = 0;
  static inline std::uint64_t aggregateFreshnessValueNs = 0;
  static inline std::uint64_t aggregateFreshnessGraphNs = 0;
  static inline std::uint64_t aggregateFreshnessValueCalls = 0;
  static inline std::uint64_t aggregateFreshnessValueRecordsExamined = 0;
  static inline std::uint64_t aggregateFreshnessGraphCalls = 0;
  static inline std::uint64_t aggregateFreshnessGraphRecordsExamined = 0;
  static inline std::uint64_t aggregateMintedDedupExamined = 0;
  static inline std::uint64_t aggregateEmittedDedupExamined = 0;

  // -------------------------------------------------------------------
  // F7-4R0 post-F7 whole-compiler reprofile.
  //
  // Pass scoping: the SAME Analyzer walk runs once under contract
  // formation and once under result production (F7-2's double analysis).
  // AnalysisPassScope marks which driver is active; the aggregate
  // instantiation counters below are routed by the CURRENT pass. The
  // pass never changes during one instantiation (single-threaded, no
  // reentrancy across passes), so the marker is read once at entry and
  // once at timer destruction. Disabled: one branch per site, no state
  // writes.
  // -------------------------------------------------------------------
  enum class AnalysisPass : std::uint8_t {
    none,
    contractFormation,
    resultProduction,
  };

  static inline AnalysisPass currentAnalysisPass = AnalysisPass::none;

  class AnalysisPassScope {
  public:
    explicit AnalysisPassScope(AnalysisPass pass) {
      if (!enabled())
        return;
      previous_ = currentAnalysisPass;
      currentAnalysisPass = pass;
      engaged_ = true;
    }
    AnalysisPassScope(const AnalysisPassScope &) = delete;
    AnalysisPassScope &operator=(const AnalysisPassScope &) = delete;
    ~AnalysisPassScope() {
      if (engaged_)
        currentAnalysisPass = previous_;
    }

  private:
    AnalysisPass previous_ = AnalysisPass::none;
    bool engaged_ = false;
  };

  // Increments the counter selected by the current analysis pass.
  static void countPass(std::uint64_t &contract, std::uint64_t &production,
                        std::uint64_t &other, std::uint64_t amount) {
    if (!enabled())
      return;
    switch (currentAnalysisPass) {
    case AnalysisPass::contractFormation:
      contract += amount;
      return;
    case AnalysisPass::resultProduction:
      production += amount;
      return;
    case AnalysisPass::none:
      other += amount;
      return;
    }
  }

  // RAII wall-clock accumulator routed by the current analysis pass at
  // destruction; reads the clock only when enabled.
  class PassTimer {
  public:
    PassTimer(std::uint64_t &contract, std::uint64_t &production,
              std::uint64_t &other)
        : contract_(contract), production_(production), other_(other) {
      if (enabled())
        start_.emplace(std::chrono::steady_clock::now());
    }
    PassTimer(const PassTimer &) = delete;
    PassTimer &operator=(const PassTimer &) = delete;
    ~PassTimer() {
      if (!start_.has_value())
        return;
      const auto elapsed =
          std::chrono::duration_cast<std::chrono::nanoseconds>(
              std::chrono::steady_clock::now() - *start_)
              .count();
      switch (currentAnalysisPass) {
      case AnalysisPass::contractFormation:
        contract_ += elapsed;
        return;
      case AnalysisPass::resultProduction:
        production_ += elapsed;
        return;
      case AnalysisPass::none:
        other_ += elapsed;
        return;
      }
    }

  private:
    std::uint64_t &contract_;
    std::uint64_t &production_;
    std::uint64_t &other_;
    std::optional<std::chrono::steady_clock::time_point> start_;
  };

  // Aggregate instantiation routed by analysis pass.
  static inline std::uint64_t aggregateContractInstantiationCalls = 0;
  static inline std::uint64_t aggregateContractInstantiationNs = 0;
  static inline std::uint64_t aggregateProductionInstantiationCalls = 0;
  static inline std::uint64_t aggregateProductionInstantiationNs = 0;
  static inline std::uint64_t aggregateOtherInstantiationCalls = 0;
  static inline std::uint64_t aggregateOtherInstantiationNs = 0;

  // analyzeFunction runs per pass (result_function_calls counts both).
  static inline std::uint64_t analysisFunctionRunsContract = 0;
  static inline std::uint64_t analysisFunctionRunsProduction = 0;
  static inline std::uint64_t analysisFunctionRunsOther = 0;

  // LM-001 commit-side evidence: IndexedValueRegistry commits on the
  // aggregate path are insert(end, ...) -> tryAppend merges; the counter
  // records the merged index length per commit (the O(V) merge work).
  static inline std::uint64_t indexedValueMergeCommits = 0;
  static inline std::uint64_t indexedValueMergedElements = 0;

  // F7-4R0: coarse timer for the per-field-access world membership scans
  // (LS-007/LS-008): 9.38M examined elements on Full-KG made the volume
  // visible in F7-2, but no timer isolated its cost. One timer covers
  // the parent inWorld scan and the per-segment childInWorld scans;
  // examined elements are counted per loop.
  static inline std::uint64_t resultFieldWorldScanNs = 0;
  static inline std::uint64_t resultFieldChildWorldExamined = 0;
  static inline std::uint64_t resultFieldParentWorldMaxExamined = 0;
  static inline std::uint64_t resultFieldChildWorldMaxExamined = 0;

  // -------------------------------------------------------------------
  // F7-6R0: narrow post-promotion attribution. All timers/counters are
  // opt-in (DUALJ_PERF_DETAIL) and never change semantics; trace-off
  // behavior stays byte-for-byte identical.
  // -------------------------------------------------------------------
  // applyCanonicalAssignment lane split (envelope = result_assign_ns):
  // nominal/aggregate lane, its Move/Copy sub-lanes, and the three
  // scalar kernel blocks (self / initialize / overwrite).
  static inline std::uint64_t assignNominalLaneCalls = 0;
  static inline std::uint64_t assignNominalLaneNs = 0;
  static inline std::uint64_t assignAggregateMoveCalls = 0;
  static inline std::uint64_t assignAggregateMoveNs = 0;
  static inline std::uint64_t assignAggregateCopyCalls = 0;
  static inline std::uint64_t assignAggregateCopyNs = 0;
  static inline std::uint64_t assignScalarSelfCalls = 0;
  static inline std::uint64_t assignScalarSelfNs = 0;
  static inline std::uint64_t assignScalarInitCalls = 0;
  static inline std::uint64_t assignScalarInitNs = 0;
  static inline std::uint64_t assignScalarOverwriteCalls = 0;
  static inline std::uint64_t assignScalarOverwriteNs = 0;
  // LS-013 findCallerBinding (lives inside result_call_kernel_ns; the
  // counters separate its scan volume from the rest of the kernel).
  static inline std::uint64_t ls013Calls = 0;
  static inline std::uint64_t ls013Examined = 0;
  static inline std::uint64_t ls013MaxExamined = 0;
  static inline std::uint64_t ls013Ns = 0;
  // LS-009 findAggregateChild (per field-access segment; outside the
  // LS-007/LS-008 world-scan timer).
  static inline std::uint64_t ls009Calls = 0;
  static inline std::uint64_t ls009Examined = 0;
  static inline std::uint64_t ls009MaxExamined = 0;
  static inline std::uint64_t ls009Ns = 0;

  // F7-6R0 flow fixed-point attribution. All *_ns are INCLUSIVE
  // envelopes along loop nesting: an outer loop's iteration-eval or
  // stable-pass timer contains the inner loop's entire fixed point
  // (join/wellformed/same/classify included). flow_join_ns contains
  // flow_wellformed_ns (join calls the well-formedness gate twice).
  static inline std::uint64_t flowLoopAnalysisCalls = 0;
  static inline std::uint64_t flowLoopIterations = 0;
  static inline std::uint64_t flowIterationEvalNs = 0;
  static inline std::uint64_t flowBackedgeNs = 0;
  static inline std::uint64_t flowJoinCalls = 0;
  static inline std::uint64_t flowJoinNs = 0;
  static inline std::uint64_t flowWellformedCalls = 0;
  static inline std::uint64_t flowWellformedNs = 0;
  static inline std::uint64_t flowSameEnvNs = 0;
  static inline std::uint64_t flowClassifyNs = 0;
  static inline std::uint64_t flowStablePassNs = 0;
  // F7-7R0 post-QV006 split. Probe/stable child timers are EXCLUSIVE
  // siblings but remain contained by iteration-eval/stable-pass envelopes.
  static inline std::uint64_t flowBranchCalls = 0;
  static inline std::uint64_t flowBranchNs = 0;
  static inline std::uint64_t flowProjectCalls = 0;
  static inline std::uint64_t flowProjectNs = 0;

  // F7-7R2 production projection-mode qualification. Counters and clocks are
  // collected only under DUALJ_PERF_DETAIL; the fast path itself has no
  // persistent state.
  static inline std::uint64_t projectQueries = 0;
  static inline std::uint64_t projectFastHits = 0;
  static inline std::uint64_t projectFastFallbacks = 0;
  static inline std::uint64_t projectReferenceExecutions = 0;
  static inline std::uint64_t projectVerifyExecutions = 0;
  static inline std::uint64_t projectVerifyMismatches = 0;
  static inline std::uint64_t projectFastNs = 0;
  static inline std::uint64_t projectFallbackNs = 0;

  // F7-7R1 project research. Site order:
  // handler, if-then, if-else, discard-block, fallthrough-backedge,
  // continue-backedge, while-false-exit, break-exit.
  static inline std::array<std::uint64_t, 8> projectSiteCalls{};
  static inline std::array<std::uint64_t, 8> projectSiteNs{};
  static inline std::array<std::uint64_t, 8> projectSiteSourceSum{};
  static inline std::array<std::uint64_t, 8> projectSiteDomainSum{};
  static inline std::array<std::uint64_t, 8> projectSiteDroppedSum{};
  // Phase order: ordinary, fixed-point probe, stable pass.
  static inline std::array<std::uint64_t, 3> projectPhaseCalls{};
  // Edge order matches SourceCleanupFlowEdgeKind.
  static inline std::array<std::uint64_t, 6> projectEdgeCalls{};
  // Geometry is an exclusive classification: no-op, retain-all non-noop,
  // drop-one, small-suffix, large-suffix, retained-prefix,
  // retained-interval, scattered, other.
  static inline std::array<std::uint64_t, 9> projectGeometry{};
  // X buckets: 0, 1, 2-4, 5-16, 17-64, >64.
  static inline std::array<std::uint64_t, 6> projectDropHistogram{};
  // X/S buckets: 0, (0,1%], (1%,5%], (5%,25%], (25%,50%], >50%.
  static inline std::array<std::uint64_t, 6> projectDropRatioHistogram{};
  static inline std::vector<std::uint64_t> projectSourceSizeSamples;
  static inline std::vector<std::uint64_t> projectDomainSizeSamples;
  static inline std::vector<std::uint64_t> projectRetainedSizeSamples;
  static inline std::vector<std::uint64_t> projectDroppedSizeSamples;
  static inline std::vector<std::uint64_t> projectSchemaSizeSamples;
  static inline std::uint64_t projectSourceSum = 0;
  static inline std::uint64_t projectDomainSum = 0;
  static inline std::uint64_t projectRetainedSum = 0;
  static inline std::uint64_t projectDroppedSum = 0;
  static inline std::uint64_t projectSchemaSum = 0;
  static inline std::uint64_t projectSourceMax = 0;
  static inline std::uint64_t projectDomainMax = 0;
  static inline std::uint64_t projectRetainedMax = 0;
  static inline std::uint64_t projectDroppedMax = 0;
  static inline std::uint64_t projectSchemaMax = 0;
  static inline std::uint64_t projectSourceCopyNs = 0;
  static inline std::uint64_t projectDomainMaterializeCalls = 0;
  static inline std::uint64_t projectDomainMaterializedBindings = 0;
  static inline std::uint64_t projectDomainMaterializeNs = 0;
  static inline std::uint64_t projectWantedLoopNs = 0;
  static inline std::uint64_t projectWantedFindCalls = 0;
  static inline std::uint64_t projectMissingRepairs = 0;
  static inline std::uint64_t projectTypeRepairs = 0;
  static inline std::uint64_t projectDiagnosticCandidates = 0;
  static inline std::uint64_t projectDiagnosticsEmitted = 0;
  static inline std::uint64_t projectDiagnosticNs = 0;
  static inline std::uint64_t projectSourceMaterializeCalls = 0;
  static inline std::uint64_t projectSourceMaterializedBindings = 0;
  static inline std::uint64_t projectSourceMaterializeNs = 0;
  static inline std::uint64_t projectDroppedLoopNs = 0;
  static inline std::uint64_t projectDroppedFindCalls = 0;
  static inline std::uint64_t projectCleanupClassifyCalls = 0;
  static inline std::uint64_t projectCleanupClassifyNs = 0;
  static inline std::uint64_t projectCleanupCandidates = 0;
  static inline std::uint64_t projectCleanupEmitted = 0;
  static inline std::uint64_t projectCleanupNominalCandidates = 0;
  static inline std::uint64_t projectCleanupInitializedDrops = 0;
  static inline std::uint64_t projectCleanupUninitializedDrops = 0;
  static inline std::uint64_t projectCleanupMaybeInitializedDrops = 0;
  static inline std::uint64_t projectCleanupMovedDrops = 0;
  static inline std::uint64_t projectCleanupExpiredDrops = 0;
  static inline std::uint64_t projectCleanupMaybeExpiredDrops = 0;
  static inline std::uint64_t projectPublicationNs = 0;
  static inline std::uint64_t projectOutputStateReused = 0;
  static inline std::uint64_t projectOutputStateNew = 0;
  static inline std::uint64_t projectSemanticNoops = 0;
  static inline std::uint64_t projectSameArena = 0;
  static inline std::uint64_t projectSameStateIdentity = 0;
  static inline std::uint64_t projectSameDomainIdentity = 0;
  static inline std::uint64_t projectRetainedPrefix = 0;
  static inline std::uint64_t projectDroppedSuffix = 0;
  static inline std::uint64_t projectUniqueSourceStates = 0;
  static inline std::uint64_t projectUniqueTargetStates = 0;
  static inline std::uint64_t projectUniqueTargetDomains = 0;
  static inline std::uint64_t projectUniqueSourceTargetPairs = 0;
  static inline std::uint64_t projectUniqueCompleteKeys = 0;
  static inline std::uint64_t projectUniqueLexicalExitScopes = 0;
  static inline std::uint64_t projectShadowEligible = 0;
  static inline std::uint64_t projectShadowFallback = 0;
  static inline std::uint64_t projectShadowComparisons = 0;
  static inline std::uint64_t projectShadowMismatches = 0;
  static inline std::uint64_t projectShadowCleanupComparisons = 0;
  static inline std::uint64_t projectShadowCleanupMismatches = 0;
  static inline std::uint64_t projectShadowDiagnosticComparisons = 0;
  static inline std::uint64_t projectShadowDiagnosticMismatches = 0;
  static inline std::uint64_t projectShadowNs = 0;
  static inline std::uint64_t flowProbeConditionNs = 0;
  static inline std::uint64_t flowProbeBodyNs = 0;
  static inline std::uint64_t flowStableConditionNs = 0;
  static inline std::uint64_t flowStableBodyNs = 0;
  static inline std::uint64_t flowStableBackedgeNs = 0;
  static inline std::uint64_t flowResultMaterializationNs = 0;

  // F7-6R1 QV-006 research-only reuse census and shadow oracle. A cache key
  // is (arena lifetime, FlowStateId, type-authority coordinate); raw state
  // IDs are deliberately never aggregated as semantic keys across arenas.
  static inline std::uint64_t qv006ArenaCount = 0;
  static inline std::uint64_t qv006StatesCreated = 0;
  static inline std::uint64_t qv006MaxStatesPerArena = 0;
  static inline std::uint64_t qv006MaxRawStateId = 0;
  static inline std::uint64_t qv006UniqueStateIdsChecked = 0;
  static inline std::uint64_t qv006UniqueCacheKeys = 0;
  static inline std::uint64_t qv006RepeatedStateChecks = 0;
  static inline std::uint64_t qv006CacheableRepeats = 0;
  static inline std::uint64_t qv006TotalB = 0;
  static inline std::uint64_t qv006UniqueB = 0;
  static inline std::uint64_t qv006TotalBSquared = 0;
  static inline std::uint64_t qv006UniqueBSquared = 0;
  static inline std::uint64_t qv006MaxB = 0;
  static inline std::uint64_t qv006TrueCount = 0;
  static inline std::uint64_t qv006FalseCount = 0;
  static inline std::uint64_t qv006AuthoritativeNs = 0;
  static inline std::uint64_t qv006UniqueAuthoritativeNs = 0;
  static inline std::uint64_t qv006RepeatedAuthoritativeNs = 0;
  static inline std::uint64_t qv006ShadowLookupNs = 0;
  static inline std::uint64_t qv006ShadowInsertionNs = 0;
  static inline std::uint64_t qv006ShadowSeedRecomputeNs = 0;
  static inline std::uint64_t qv006ShadowLookups = 0;
  static inline std::uint64_t qv006ShadowInsertions = 0;
  static inline std::uint64_t qv006ShadowComparisons = 0;
  static inline std::uint64_t qv006ShadowMismatches = 0;
  static inline std::uint64_t qv006ShadowLogicalBytes = 0;
  static inline std::uint64_t qv006ShadowDenseByteCapacity = 0;
  static inline std::uint64_t qv006ShadowActualBytes = 0;
  static inline std::uint64_t qv006LeftChecks = 0;
  static inline std::uint64_t qv006RepeatedLeftStates = 0;
  static inline std::uint64_t qv006RightChecks = 0;
  static inline std::uint64_t qv006RepeatedRightStates = 0;
  static inline std::uint64_t qv006DirectChecks = 0;
  static inline std::uint64_t qv006RepeatedDirectStates = 0;
  static inline std::uint64_t qv006PairChecks = 0;
  static inline std::uint64_t qv006UniquePairs = 0;
  static inline std::uint64_t qv006RepeatedPairs = 0;
  // Current distribution by FINAL checks-per-cache-key. A key migrates
  // between buckets as its check count increases.
  static inline std::array<std::uint64_t, 6> qv006ChecksPerStateHistogram{};
  static inline std::array<std::uint64_t, 5> qv006BHistogram{};
  // F7-6R2 arena-bound validation certificates. Event clocks are collected
  // only under DUALJ_PERF_DETAIL; normal mode pays no clock reads.
  static inline std::uint64_t qv006Queries = 0;
  static inline std::uint64_t qv006CertificateValidHits = 0;
  static inline std::uint64_t qv006CertificateInvalidHits = 0;
  static inline std::uint64_t qv006UnknownFallbacks = 0;
  static inline std::uint64_t qv006FullRecomputes = 0;
  static inline std::uint64_t qv006VerifyRecomputes = 0;
  static inline std::uint64_t qv006VerifyMismatches = 0;
  static inline std::uint64_t qv006StatesPublishedValid = 0;
  static inline std::uint64_t qv006StatesPublishedInvalid = 0;
  static inline std::uint64_t qv006StatesPublishedUnknown = 0;
  static inline std::array<std::uint64_t, 11> qv006ProvenanceCounts{};
  static inline std::uint64_t qv006FactLocalValidationCount = 0;
  static inline std::uint64_t qv006FactLocalValidationNs = 0;
  static inline std::uint64_t qv006ReferenceFullValidationNs = 0;
  static inline std::uint64_t qv006ValidatedQueryNs = 0;
  static inline std::uint64_t qv006CertificateLogicalBytes = 0;
  static inline std::uint64_t qv006CertificateCapacityBytes = 0;
  static inline std::uint64_t qv006EmbeddedStateBytes = 0;
  // LM-002 concrete iteration state snapshots (result phase).
  static inline std::uint64_t lm002SaveCalls = 0;
  static inline std::uint64_t lm002SaveNs = 0;
  static inline std::uint64_t lm002RestoreCalls = 0;
  static inline std::uint64_t lm002RestoreNs = 0;
  // F7-6R0: decomposition INSIDE the nominal/aggregate Copy assignment
  // lane (envelope = assign_aggregate_copy_ns): the recursive copy
  // kernel, the registry batch insert, and the provenance append
  // (appendCopiedAggregateProvenance scans frame.provenance per value).
  static inline std::uint64_t assignAggCopyKernelNs = 0;
  static inline std::uint64_t assignAggCopyInsertNs = 0;
  static inline std::uint64_t assignAggCopyProvenanceNs = 0;
  static inline std::uint64_t assignAggCopyProvenanceExamined = 0;
  // F7-6R0: QV-005 isAggregateRegistryAuthoritativelyConsistent across ALL
  // call sites (instantiation path's aggregate_qv06_ns is a subset
  // envelope of this timer; assignment/construction/publication lanes
  // were previously untimed).
  static inline std::uint64_t qv005Calls = 0;
  static inline std::uint64_t qv005Ns = 0;
  static inline std::uint64_t qv005RecordsExamined = 0;
  // F7-6R0: split inside semantics::detail::copyAggregateValue — entry
  // validation trio vs recursive subtree copy (freshness scans included).
  static inline std::uint64_t aggCopyValidationNs = 0;
  static inline std::uint64_t aggCopySubtreeNs = 0;
  // QV-011 exact entry-cluster decomposition. These predicates remain
  // authoritative and short-circuit in their original order.
  static inline std::uint64_t qv011Calls = 0;
  static inline std::uint64_t qv011AuthorityNs = 0;
  static inline std::uint64_t qv011TopologyNs = 0;
  static inline std::uint64_t qv011TypeCoherenceNs = 0;
  static inline std::uint64_t qv011ValueCoherenceNs = 0;
  static inline std::uint64_t qv011ValueRecords = 0;
  static inline std::uint64_t qv011AggregateRecords = 0;
  static inline std::uint64_t qv011ChildEdges = 0;
  static inline std::uint64_t qv011MaxValueRecords = 0;
  static inline std::uint64_t qv011MaxAggregateRecords = 0;
  static inline std::uint64_t qv011MaxChildEdges = 0;
  static inline std::uint64_t qv011AssignmentScopeDepth = 0;
  static inline std::uint64_t qv011AssignmentCalls = 0;
  static inline std::uint64_t qv011OtherCalls = 0;
  static inline std::uint64_t qv011AssignmentAuthorityNs = 0;
  static inline std::uint64_t qv011OtherAuthorityNs = 0;
  static inline std::uint64_t qv011AssignmentTopologyNs = 0;
  static inline std::uint64_t qv011OtherTopologyNs = 0;
  static inline std::uint64_t qv011AssignmentTypeCoherenceNs = 0;
  static inline std::uint64_t qv011OtherTypeCoherenceNs = 0;
  static inline std::uint64_t qv011AssignmentValueCoherenceNs = 0;
  static inline std::uint64_t qv011OtherValueCoherenceNs = 0;
  // F7-8R2 production witness accounting.  "verify eligible comparisons"
  // counts eligible executions; predicate comparisons separately counts the
  // four independently executed oracle bits.  Fallback-only VERIFY calls are
  // never described as independent comparisons.
  static inline std::uint64_t qv011Queries = 0;
  static inline std::uint64_t qv011WitnessHits = 0;
  static inline std::uint64_t qv011Fallbacks = 0;
  static inline std::uint64_t qv011ReferenceExecutions = 0;
  static inline std::uint64_t qv011VerifyExecutions = 0;
  static inline std::uint64_t qv011VerifyEligibleComparisons = 0;
  static inline std::uint64_t qv011VerifyPredicateComparisons = 0;
  static inline std::uint64_t qv011VerifyFallbackOnly = 0;
  static inline std::uint64_t qv011VerifyMismatches = 0;
  static inline std::uint64_t qv011WitnessChecks = 0;
  static inline std::uint64_t qv011GenerationIncrements = 0;
  static inline std::uint64_t qv011WitnessInvalidations = 0;
  static inline std::uint64_t qv011WitnessReestablishments = 0;
  static inline std::uint64_t qv011ScalarPreservingTransitions = 0;
  static inline std::uint64_t qv011ValidatedDeltaTransitions = 0;
  static inline std::uint64_t qv011RestorePreservingTransitions = 0;
  static inline std::uint64_t qv011RestoreUnknownTransitions = 0;
  static inline std::uint64_t qv011GenerationExhaustions = 0;
  static inline std::uint64_t qv011WitnessSizeBytes = 0;
  static inline std::uint64_t qv011FrameSizeBytes = 0;
  static inline std::uint64_t qv011IterationStateSizeBytes = 0;

  enum class Qv011Origin : std::size_t {
    assignment,
    declarationInitialization,
    constructionField,
    fieldExtraction,
    resultReturn,
    standaloneOther,
    count,
  };

  static inline Qv011Origin qv011CurrentOrigin = Qv011Origin::standaloneOther;
  static inline std::array<std::uint64_t,
                           static_cast<std::size_t>(Qv011Origin::count)>
      qv011OriginCalls{};
  static inline std::array<std::uint64_t,
                           static_cast<std::size_t>(Qv011Origin::count)>
      qv011OriginAuthorityNs{};
  static inline std::array<std::uint64_t,
                           static_cast<std::size_t>(Qv011Origin::count)>
      qv011OriginTopologyNs{};
  static inline std::array<std::uint64_t,
                           static_cast<std::size_t>(Qv011Origin::count)>
      qv011OriginTypeNs{};
  static inline std::array<std::uint64_t,
                           static_cast<std::size_t>(Qv011Origin::count)>
      qv011OriginValueNs{};
  static inline std::array<std::uint64_t,
                           static_cast<std::size_t>(Qv011Origin::count)>
      qv011OriginWitnessHits{};
  static inline std::array<std::uint64_t,
                           static_cast<std::size_t>(Qv011Origin::count)>
      qv011OriginFallbacks{};

  [[nodiscard]] static std::size_t qv011OriginIndex() {
    return static_cast<std::size_t>(qv011CurrentOrigin);
  }

  class Qv011OriginScope {
  public:
    explicit Qv011OriginScope(Qv011Origin origin) {
      if (!enabled())
        return;
      previous_ = qv011CurrentOrigin;
      qv011CurrentOrigin = origin;
    }
    Qv011OriginScope(const Qv011OriginScope &) = delete;
    Qv011OriginScope &operator=(const Qv011OriginScope &) = delete;
    ~Qv011OriginScope() {
      if (previous_.has_value())
        qv011CurrentOrigin = *previous_;
    }

  private:
    std::optional<Qv011Origin> previous_;
  };

  struct Qv011ResearchWitness {
    const void *context = nullptr;
    const void *valueData = nullptr;
    std::size_t valueSize = 0;
    const void *graphData = nullptr;
    std::size_t graphSize = 0;
    Qv011Origin origin = Qv011Origin::standaloneOther;
  };

  static inline std::optional<Qv011ResearchWitness>
      qv011CurrentResearchWitness;
  static inline std::uint64_t qv011ShadowEligibleCalls = 0;
  static inline std::uint64_t qv011ShadowFallbackCalls = 0;
  static inline std::uint64_t qv011ShadowPredicateComparisons = 0;
  static inline std::uint64_t qv011ShadowMismatches = 0;

  class Qv011ResearchEligibilityScope {
  public:
    Qv011ResearchEligibilityScope(const void *context,
                                  const void *valueData,
                                  std::size_t valueSize,
                                  const void *graphData,
                                  std::size_t graphSize) {
      if (!qv011ResearchEnabled())
        return;
      previous_ = qv011CurrentResearchWitness;
      qv011CurrentResearchWitness = Qv011ResearchWitness{
          context, valueData, valueSize, graphData, graphSize,
          qv011CurrentOrigin};
      engaged_ = true;
    }
    Qv011ResearchEligibilityScope(
        const Qv011ResearchEligibilityScope &) = delete;
    Qv011ResearchEligibilityScope &operator=(
        const Qv011ResearchEligibilityScope &) = delete;
    ~Qv011ResearchEligibilityScope() {
      if (engaged_)
        qv011CurrentResearchWitness = previous_;
    }

  private:
    std::optional<Qv011ResearchWitness> previous_;
    bool engaged_ = false;
  };

  [[nodiscard]] static bool qv011ResearchWitnessMatches(
      const void *context, const void *valueData, std::size_t valueSize,
      const void *graphData, std::size_t graphSize) {
    if (!qv011ResearchEnabled() ||
        !qv011CurrentResearchWitness.has_value())
      return false;
    const auto &witness = *qv011CurrentResearchWitness;
    return witness.context == context && witness.valueData == valueData &&
           witness.valueSize == valueSize &&
           witness.graphData == graphData && witness.graphSize == graphSize &&
           witness.origin == qv011CurrentOrigin &&
           witness.origin != Qv011Origin::standaloneOther;
  }

  class Qv011AssignmentScope {
  public:
    Qv011AssignmentScope() {
      if (enabled()) {
        ++qv011AssignmentScopeDepth;
        engaged_ = true;
      }
    }
    Qv011AssignmentScope(const Qv011AssignmentScope &) = delete;
    Qv011AssignmentScope &operator=(const Qv011AssignmentScope &) = delete;
    ~Qv011AssignmentScope() {
      if (engaged_)
        --qv011AssignmentScopeDepth;
    }

  private:
    bool engaged_ = false;
  };

  // Post-production fixed overhead and run-only preparation/readiness.
  static inline std::uint64_t programUnitStatusNs = 0;
  static inline std::uint64_t programCallGraphNs = 0;
  static inline std::uint64_t programAssemblyNs = 0;
  static inline std::uint64_t referencePreparationNs = 0;
  static inline std::uint64_t readinessNs = 0;

  // -------------------------------------------------------------------
  // F7-4R1 dual-analysis reuse research: per-pass operation-class
  // evidence. Node-kind visits are indexed by
  // static_cast<std::size_t>(SourceSyntaxKind) at the Source-layer call
  // site (PerfDetail deliberately does not know the enum); ordinals >=
  // 64 fold into the "other" counter.
  // -------------------------------------------------------------------
  static inline std::array<std::uint64_t, 64> nodeKindVisitsContract{};
  static inline std::array<std::uint64_t, 64> nodeKindVisitsProduction{};
  static inline std::uint64_t nodeKindVisitsOther = 0;

  static void countNodeKind(std::size_t kindOrdinal) {
    if (!enabled())
      return;
    switch (currentAnalysisPass) {
    case AnalysisPass::contractFormation:
      if (kindOrdinal < nodeKindVisitsContract.size())
        ++nodeKindVisitsContract[kindOrdinal];
      return;
    case AnalysisPass::resultProduction:
      if (kindOrdinal < nodeKindVisitsProduction.size())
        ++nodeKindVisitsProduction[kindOrdinal];
      return;
    case AnalysisPass::none:
      ++nodeKindVisitsOther;
      return;
    }
  }

  // Pass-routed operation counters (globals above already keep the
  // combined totals).
  static inline std::uint64_t callSitesContract = 0;
  static inline std::uint64_t callSitesProduction = 0;
  static inline std::uint64_t callSitesOther = 0;
  static inline std::uint64_t assignmentCallsContract = 0;
  static inline std::uint64_t assignmentCallsProduction = 0;
  static inline std::uint64_t assignmentCallsOther = 0;
  static inline std::uint64_t assignmentNsContract = 0;
  static inline std::uint64_t assignmentNsProduction = 0;
  static inline std::uint64_t assignmentNsOther = 0;
  static inline std::uint64_t fieldAccessesContract = 0;
  static inline std::uint64_t fieldAccessesProduction = 0;
  static inline std::uint64_t fieldAccessesOther = 0;

  static void observeProjectSizes(std::uint64_t source,
                                  std::uint64_t domain,
                                  std::uint64_t retained,
                                  std::uint64_t dropped,
                                  std::uint64_t schema) {
    if (!projectResearchEnabled())
      return;
    projectSourceSizeSamples.push_back(source);
    projectDomainSizeSamples.push_back(domain);
    projectRetainedSizeSamples.push_back(retained);
    projectDroppedSizeSamples.push_back(dropped);
    projectSchemaSizeSamples.push_back(schema);
    projectSourceSum += source;
    projectDomainSum += domain;
    projectRetainedSum += retained;
    projectDroppedSum += dropped;
    projectSchemaSum += schema;
    projectSourceMax = std::max(projectSourceMax, source);
    projectDomainMax = std::max(projectDomainMax, domain);
    projectRetainedMax = std::max(projectRetainedMax, retained);
    projectDroppedMax = std::max(projectDroppedMax, dropped);
    projectSchemaMax = std::max(projectSchemaMax, schema);
  }

  [[nodiscard]] static std::uint64_t
  projectSampleMedian(std::vector<std::uint64_t> samples) {
    if (samples.empty())
      return 0;
    const auto middle = samples.begin() + samples.size() / 2;
    std::nth_element(samples.begin(), middle, samples.end());
    if ((samples.size() & 1U) != 0)
      return *middle;
    const auto lower = *std::max_element(samples.begin(), middle);
    return (lower + *middle) / 2;
  }

  static void emitSummary() {
    if (!enabled())
      return;
    emit("contract_functions", contractFunctions);
    emit("contract_flow_ns", contractFlowNs);
    emit("contract_result_ns", contractResultNs);
    emit("result_function_calls", resultFunctionCalls);
    emit("result_node_visits", resultNodeVisits);
    emit("result_field_accesses", resultFieldAccesses);
    emit("result_field_path_segments", resultFieldPathSegments);
    emit("result_field_world_examined", resultFieldWorldExamined);
    emit("result_provenance_derives", resultProvenanceDerives);
    emit("result_provenance_examined", resultProvenanceExamined);
    emit("result_identifier_reads", resultIdentifierReads);
    emit("result_call_sites", resultCallSites);
    emit("result_snapshot_calls", resultSnapshotCalls);
    emit("result_snapshot_examined", resultSnapshotExamined);
    emit("result_call_ns", resultCallNs);
    emit("result_call_args_ns", resultCallArgsNs);
    emit("result_call_resolve_ns", resultCallResolveNs);
    emit("result_call_observe_ns", resultCallObserveNs);
    emit("result_call_kernel_ns", resultCallKernelNs);
    emit("result_call_result_ns", resultCallResultNs);
    emit("result_assign_ns", resultAssignNs);
    emit("result_assign_retire_ns", resultAssignRetireNs);
    emit("result_prepare_contract_ns", resultPrepareContractNs);
    emit("result_prepare_production_ns", resultPrepareProductionNs);
    emit("result_body_contract_ns", resultBodyContractNs);
    emit("result_body_production_ns", resultBodyProductionNs);
    emit("result_exit_aggregation_contract_ns",
         resultExitAggregationContractNs);
    emit("result_exit_aggregation_production_ns",
         resultExitAggregationProductionNs);
    emit("result_evidence_contract_ns", resultEvidenceContractNs);
    emit("result_evidence_production_ns", resultEvidenceProductionNs);
    emit("result_snapshot_contract_ns", resultSnapshotContractNs);
    emit("result_snapshot_production_ns", resultSnapshotProductionNs);
    emit("result_assembly_contract_ns", resultAssemblyContractNs);
    emit("result_assembly_production_ns", resultAssemblyProductionNs);
    emit("lexical_decl_scan_calls", lexicalDeclScanCalls);
    emit("lexical_decl_scan_examined", lexicalDeclScanExamined);
    emit("lexical_decl_scan_max_examined", lexicalDeclScanMaxExamined);
    emit("lexical_decl_scan_ns", lexicalDeclScanNs);
    emit("prepare_frame_scan_calls", prepareFrameScanCalls);
    emit("prepare_frame_scan_examined", prepareFrameScanExamined);
    emit("import_diag_scan_examined", importDiagScanExamined);
    emit("lexical_find_scope_calls", lexicalFindScopeCalls);
    emit("lexical_find_scope_examined", lexicalFindScopeExamined);
    emit("lexical_find_scope_max_examined", lexicalFindScopeMaxExamined);
    emit("lexical_find_scope_ns", lexicalFindScopeNs);
    emit("lexical_find_declaration_calls", lexicalFindDeclarationCalls);
    emit("lexical_find_declaration_examined", lexicalFindDeclarationExamined);
    emit("lexical_find_declaration_max_examined",
         lexicalFindDeclarationMaxExamined);
    emit("lexical_find_declaration_ns", lexicalFindDeclarationNs);
    emit("lexical_find_binding_calls", lexicalFindBindingCalls);
    emit("lexical_find_binding_examined", lexicalFindBindingExamined);
    emit("lexical_find_binding_max_examined", lexicalFindBindingMaxExamined);
    emit("lexical_find_binding_ns", lexicalFindBindingNs);
    emit("lexical_find_callable_calls", lexicalFindCallableCalls);
    emit("lexical_find_callable_examined", lexicalFindCallableExamined);
    emit("lexical_find_callable_max_examined",
         lexicalFindCallableMaxExamined);
    emit("lexical_find_callable_ns", lexicalFindCallableNs);
    emit("lexical_find_mathematical_calls", lexicalFindMathematicalCalls);
    emit("lexical_find_mathematical_examined", lexicalFindMathematicalExamined);
    emit("lexical_find_mathematical_max_examined",
         lexicalFindMathematicalMaxExamined);
    emit("lexical_find_mathematical_ns", lexicalFindMathematicalNs);
    emit("aggregate_instantiation_calls", aggregateInstantiationCalls);
    emit("aggregate_instantiation_total_ns", aggregateInstantiationTotalNs);
    emit("aggregate_prepare_ns", aggregatePrepareNs);
    emit("aggregate_prospective_copy_ns", aggregateProspectiveCopyNs);
    emit("aggregate_qv01_ns", aggregateQv01Ns);
    emit("aggregate_qv02_ns", aggregateQv02Ns);
    emit("aggregate_qv03_ns", aggregateQv03Ns);
    emit("aggregate_qv04_ns", aggregateQv04Ns);
    emit("aggregate_qv05_ns", aggregateQv05Ns);
    emit("aggregate_qv06_ns", aggregateQv06Ns);
    emit("aggregate_commit_ns", aggregateCommitNs);
    emit("aggregate_scratch_build_ns", aggregateScratchBuildNs);
    emit("aggregate_minted_identities", aggregateMintedIdentities);
    emit("aggregate_value_records_copied", aggregateValueRecordsCopied);
    emit("aggregate_graph_records_copied", aggregateGraphRecordsCopied);
    emit("aggregate_child_edges_copied", aggregateChildEdgesCopied);
    emit("aggregate_cleanup_obligations_copied",
         aggregateCleanupObligationsCopied);
    emit("aggregate_scratch_value_entries", aggregateScratchValueEntries);
    emit("aggregate_scratch_parent_entries", aggregateScratchParentEntries);
    emit("aggregate_scratch_child_owner_entries",
         aggregateScratchChildOwnerEntries);
    emit("aggregate_qv03_lookups", aggregateQv03Lookups);
    emit("aggregate_qv04_lookups", aggregateQv04Lookups);
    emit("aggregate_qv05_ids_sorted", aggregateQv05IdsSorted);
    emit("aggregate_qv06_records_examined", aggregateQv06RecordsExamined);
    emit("aggregate_qv06_fields_compared", aggregateQv06FieldsCompared);
    emit("aggregate_schema_derive_ns", aggregateSchemaDeriveNs);
    emit("aggregate_formation_ns", aggregateFormationNs);
    emit("aggregate_freshness_value_ns", aggregateFreshnessValueNs);
    emit("aggregate_freshness_graph_ns", aggregateFreshnessGraphNs);
    emit("aggregate_freshness_value_calls", aggregateFreshnessValueCalls);
    emit("aggregate_freshness_value_records_examined",
         aggregateFreshnessValueRecordsExamined);
    emit("aggregate_freshness_graph_calls", aggregateFreshnessGraphCalls);
    emit("aggregate_freshness_graph_records_examined",
         aggregateFreshnessGraphRecordsExamined);
    emit("aggregate_minted_dedup_examined", aggregateMintedDedupExamined);
    emit("aggregate_emitted_dedup_examined", aggregateEmittedDedupExamined);
    emit("aggregate_contract_instantiation_calls",
         aggregateContractInstantiationCalls);
    emit("aggregate_contract_instantiation_ns",
         aggregateContractInstantiationNs);
    emit("aggregate_production_instantiation_calls",
         aggregateProductionInstantiationCalls);
    emit("aggregate_production_instantiation_ns",
         aggregateProductionInstantiationNs);
    emit("aggregate_other_instantiation_calls",
         aggregateOtherInstantiationCalls);
    emit("aggregate_other_instantiation_ns", aggregateOtherInstantiationNs);
    emit("analysis_function_runs_contract", analysisFunctionRunsContract);
    emit("analysis_function_runs_production", analysisFunctionRunsProduction);
    emit("analysis_function_runs_other", analysisFunctionRunsOther);
    emit("indexed_value_merge_commits", indexedValueMergeCommits);
    emit("indexed_value_merged_elements", indexedValueMergedElements);
    emit("result_field_world_scan_ns", resultFieldWorldScanNs);
    emit("result_field_child_world_examined", resultFieldChildWorldExamined);
    emit("result_field_parent_world_max_examined",
         resultFieldParentWorldMaxExamined);
    emit("result_field_child_world_max_examined",
         resultFieldChildWorldMaxExamined);
    emit("assign_nominal_lane_calls", assignNominalLaneCalls);
    emit("assign_nominal_lane_ns", assignNominalLaneNs);
    emit("assign_aggregate_move_calls", assignAggregateMoveCalls);
    emit("assign_aggregate_move_ns", assignAggregateMoveNs);
    emit("assign_aggregate_copy_calls", assignAggregateCopyCalls);
    emit("assign_aggregate_copy_ns", assignAggregateCopyNs);
    emit("assign_scalar_self_calls", assignScalarSelfCalls);
    emit("assign_scalar_self_ns", assignScalarSelfNs);
    emit("assign_scalar_init_calls", assignScalarInitCalls);
    emit("assign_scalar_init_ns", assignScalarInitNs);
    emit("assign_scalar_overwrite_calls", assignScalarOverwriteCalls);
    emit("assign_scalar_overwrite_ns", assignScalarOverwriteNs);
    emit("ls013_calls", ls013Calls);
    emit("ls013_examined", ls013Examined);
    emit("ls013_max_examined", ls013MaxExamined);
    emit("ls013_ns", ls013Ns);
    emit("ls009_calls", ls009Calls);
    emit("ls009_examined", ls009Examined);
    emit("ls009_max_examined", ls009MaxExamined);
    emit("ls009_ns", ls009Ns);
    emit("flow_loop_analysis_calls", flowLoopAnalysisCalls);
    emit("flow_loop_iterations", flowLoopIterations);
    emit("flow_iteration_eval_ns", flowIterationEvalNs);
    emit("flow_backedge_ns", flowBackedgeNs);
    emit("flow_join_calls", flowJoinCalls);
    emit("flow_join_ns", flowJoinNs);
    emit("flow_wellformed_calls", flowWellformedCalls);
    emit("flow_wellformed_ns", flowWellformedNs);
    emit("flow_same_env_ns", flowSameEnvNs);
    emit("flow_classify_ns", flowClassifyNs);
    emit("flow_stable_pass_ns", flowStablePassNs);
    emit("flow_branch_calls", flowBranchCalls);
    emit("flow_branch_ns", flowBranchNs);
    emit("flow_project_calls", flowProjectCalls);
    emit("flow_project_ns", flowProjectNs);
    emit("project_queries", projectQueries);
    emit("project_fast_hits", projectFastHits);
    emit("project_fast_fallbacks", projectFastFallbacks);
    emit("project_reference_executions", projectReferenceExecutions);
    emit("project_verify_executions", projectVerifyExecutions);
    emit("project_verify_mismatches", projectVerifyMismatches);
    emit("project_fast_ns", projectFastNs);
    emit("project_fallback_ns", projectFallbackNs);
    emit("project_site_handler_calls", projectSiteCalls[0]);
    emit("project_site_handler_ns", projectSiteNs[0]);
    emit("project_site_handler_source_sum", projectSiteSourceSum[0]);
    emit("project_site_handler_domain_sum", projectSiteDomainSum[0]);
    emit("project_site_handler_dropped_sum", projectSiteDroppedSum[0]);
    emit("project_site_if_then_calls", projectSiteCalls[1]);
    emit("project_site_if_then_ns", projectSiteNs[1]);
    emit("project_site_if_then_source_sum", projectSiteSourceSum[1]);
    emit("project_site_if_then_domain_sum", projectSiteDomainSum[1]);
    emit("project_site_if_then_dropped_sum", projectSiteDroppedSum[1]);
    emit("project_site_if_else_calls", projectSiteCalls[2]);
    emit("project_site_if_else_ns", projectSiteNs[2]);
    emit("project_site_if_else_source_sum", projectSiteSourceSum[2]);
    emit("project_site_if_else_domain_sum", projectSiteDomainSum[2]);
    emit("project_site_if_else_dropped_sum", projectSiteDroppedSum[2]);
    emit("project_site_discard_calls", projectSiteCalls[3]);
    emit("project_site_discard_ns", projectSiteNs[3]);
    emit("project_site_discard_source_sum", projectSiteSourceSum[3]);
    emit("project_site_discard_domain_sum", projectSiteDomainSum[3]);
    emit("project_site_discard_dropped_sum", projectSiteDroppedSum[3]);
    emit("project_site_fallthrough_backedge_calls", projectSiteCalls[4]);
    emit("project_site_fallthrough_backedge_ns", projectSiteNs[4]);
    emit("project_site_fallthrough_backedge_source_sum",
         projectSiteSourceSum[4]);
    emit("project_site_fallthrough_backedge_domain_sum",
         projectSiteDomainSum[4]);
    emit("project_site_fallthrough_backedge_dropped_sum",
         projectSiteDroppedSum[4]);
    emit("project_site_continue_backedge_calls", projectSiteCalls[5]);
    emit("project_site_continue_backedge_ns", projectSiteNs[5]);
    emit("project_site_continue_backedge_source_sum",
         projectSiteSourceSum[5]);
    emit("project_site_continue_backedge_domain_sum",
         projectSiteDomainSum[5]);
    emit("project_site_continue_backedge_dropped_sum",
         projectSiteDroppedSum[5]);
    emit("project_site_while_false_exit_calls", projectSiteCalls[6]);
    emit("project_site_while_false_exit_ns", projectSiteNs[6]);
    emit("project_site_while_false_exit_source_sum", projectSiteSourceSum[6]);
    emit("project_site_while_false_exit_domain_sum", projectSiteDomainSum[6]);
    emit("project_site_while_false_exit_dropped_sum", projectSiteDroppedSum[6]);
    emit("project_site_break_exit_calls", projectSiteCalls[7]);
    emit("project_site_break_exit_ns", projectSiteNs[7]);
    emit("project_site_break_exit_source_sum", projectSiteSourceSum[7]);
    emit("project_site_break_exit_domain_sum", projectSiteDomainSum[7]);
    emit("project_site_break_exit_dropped_sum", projectSiteDroppedSum[7]);
    emit("project_phase_normal_calls", projectPhaseCalls[0]);
    emit("project_phase_probe_calls", projectPhaseCalls[1]);
    emit("project_phase_stable_calls", projectPhaseCalls[2]);
    emit("project_edge_normal_calls", projectEdgeCalls[0]);
    emit("project_edge_return_calls", projectEdgeCalls[1]);
    emit("project_edge_break_calls", projectEdgeCalls[2]);
    emit("project_edge_continue_calls", projectEdgeCalls[3]);
    emit("project_edge_loop_backedge_calls", projectEdgeCalls[4]);
    emit("project_edge_scope_exit_calls", projectEdgeCalls[5]);
    emit("project_geometry_noop", projectGeometry[0]);
    emit("project_geometry_retain_all_nonnoop", projectGeometry[1]);
    emit("project_geometry_drop_one", projectGeometry[2]);
    emit("project_geometry_small_suffix", projectGeometry[3]);
    emit("project_geometry_large_suffix", projectGeometry[4]);
    emit("project_geometry_retained_prefix", projectGeometry[5]);
    emit("project_geometry_retained_interval", projectGeometry[6]);
    emit("project_geometry_scattered", projectGeometry[7]);
    emit("project_geometry_other", projectGeometry[8]);
    emit("project_drop_0", projectDropHistogram[0]);
    emit("project_drop_1", projectDropHistogram[1]);
    emit("project_drop_2_4", projectDropHistogram[2]);
    emit("project_drop_5_16", projectDropHistogram[3]);
    emit("project_drop_17_64", projectDropHistogram[4]);
    emit("project_drop_gt_64", projectDropHistogram[5]);
    emit("project_drop_ratio_0", projectDropRatioHistogram[0]);
    emit("project_drop_ratio_le_1pct", projectDropRatioHistogram[1]);
    emit("project_drop_ratio_le_5pct", projectDropRatioHistogram[2]);
    emit("project_drop_ratio_le_25pct", projectDropRatioHistogram[3]);
    emit("project_drop_ratio_le_50pct", projectDropRatioHistogram[4]);
    emit("project_drop_ratio_gt_50pct", projectDropRatioHistogram[5]);
    emit("project_source_sum", projectSourceSum);
    emit("project_domain_sum", projectDomainSum);
    emit("project_retained_sum", projectRetainedSum);
    emit("project_dropped_sum", projectDroppedSum);
    emit("project_schema_sum", projectSchemaSum);
    emit("project_source_median", projectSampleMedian(projectSourceSizeSamples));
    emit("project_domain_median", projectSampleMedian(projectDomainSizeSamples));
    emit("project_retained_median",
         projectSampleMedian(projectRetainedSizeSamples));
    emit("project_dropped_median", projectSampleMedian(projectDroppedSizeSamples));
    emit("project_schema_median", projectSampleMedian(projectSchemaSizeSamples));
    emit("project_source_max", projectSourceMax);
    emit("project_domain_max", projectDomainMax);
    emit("project_retained_max", projectRetainedMax);
    emit("project_dropped_max", projectDroppedMax);
    emit("project_schema_max", projectSchemaMax);
    emit("project_source_copy_ns", projectSourceCopyNs);
    emit("project_domain_materialize_calls", projectDomainMaterializeCalls);
    emit("project_domain_materialized_bindings",
         projectDomainMaterializedBindings);
    emit("project_domain_materialize_ns", projectDomainMaterializeNs);
    emit("project_wanted_loop_ns", projectWantedLoopNs);
    emit("project_wanted_find_calls", projectWantedFindCalls);
    emit("project_wanted_find_examined", projectWantedFindCalls);
    emit("project_wanted_find_max_examined",
         projectWantedFindCalls == 0 ? 0 : 1);
    emit("project_missing_repairs", projectMissingRepairs);
    emit("project_type_repairs", projectTypeRepairs);
    emit("project_diagnostic_candidates", projectDiagnosticCandidates);
    emit("project_diagnostics_emitted", projectDiagnosticsEmitted);
    emit("project_diagnostic_ns", projectDiagnosticNs);
    emit("project_source_materialize_calls", projectSourceMaterializeCalls);
    emit("project_source_materialized_bindings",
         projectSourceMaterializedBindings);
    emit("project_source_materialize_ns", projectSourceMaterializeNs);
    emit("project_dropped_loop_ns", projectDroppedLoopNs);
    emit("project_dropped_find_calls", projectDroppedFindCalls);
    emit("project_dropped_find_examined", projectDroppedFindCalls);
    emit("project_dropped_find_max_examined",
         projectDroppedFindCalls == 0 ? 0 : 1);
    emit("project_cleanup_classify_calls", projectCleanupClassifyCalls);
    emit("project_cleanup_classify_ns", projectCleanupClassifyNs);
    emit("project_cleanup_candidates", projectCleanupCandidates);
    emit("project_cleanup_emitted", projectCleanupEmitted);
    emit("project_cleanup_nominal_candidates",
         projectCleanupNominalCandidates);
    emit("project_cleanup_initialized_drops",
         projectCleanupInitializedDrops);
    emit("project_cleanup_uninitialized_drops",
         projectCleanupUninitializedDrops);
    emit("project_cleanup_maybe_initialized_drops",
         projectCleanupMaybeInitializedDrops);
    emit("project_cleanup_moved_drops", projectCleanupMovedDrops);
    emit("project_cleanup_expired_drops", projectCleanupExpiredDrops);
    emit("project_cleanup_maybe_expired_drops",
         projectCleanupMaybeExpiredDrops);
    emit("project_publication_ns", projectPublicationNs);
    emit("project_output_state_reused", projectOutputStateReused);
    emit("project_output_state_new", projectOutputStateNew);
    emit("project_semantic_noops", projectSemanticNoops);
    emit("project_same_arena", projectSameArena);
    emit("project_same_state_identity", projectSameStateIdentity);
    emit("project_same_domain_identity", projectSameDomainIdentity);
    emit("project_retained_prefix", projectRetainedPrefix);
    emit("project_dropped_suffix", projectDroppedSuffix);
    emit("project_unique_source_states", projectUniqueSourceStates);
    emit("project_unique_target_states", projectUniqueTargetStates);
    emit("project_unique_target_domains", projectUniqueTargetDomains);
    emit("project_unique_source_target_pairs",
         projectUniqueSourceTargetPairs);
    emit("project_unique_complete_keys", projectUniqueCompleteKeys);
    emit("project_unique_lexical_exit_scopes",
         projectUniqueLexicalExitScopes);
    emit("project_shadow_eligible", projectShadowEligible);
    emit("project_shadow_fallback", projectShadowFallback);
    emit("project_shadow_comparisons", projectShadowComparisons);
    emit("project_shadow_mismatches", projectShadowMismatches);
    emit("project_shadow_cleanup_comparisons",
         projectShadowCleanupComparisons);
    emit("project_shadow_cleanup_mismatches",
         projectShadowCleanupMismatches);
    emit("project_shadow_diagnostic_comparisons",
         projectShadowDiagnosticComparisons);
    emit("project_shadow_diagnostic_mismatches",
         projectShadowDiagnosticMismatches);
    emit("project_shadow_ns", projectShadowNs);
    emit("flow_probe_condition_ns", flowProbeConditionNs);
    emit("flow_probe_body_ns", flowProbeBodyNs);
    emit("flow_stable_condition_ns", flowStableConditionNs);
    emit("flow_stable_body_ns", flowStableBodyNs);
    emit("flow_stable_backedge_ns", flowStableBackedgeNs);
    emit("flow_result_materialization_ns", flowResultMaterializationNs);
    emit("qv006_arena_count", qv006ArenaCount);
    emit("qv006_states_created", qv006StatesCreated);
    emit("qv006_max_states_per_arena", qv006MaxStatesPerArena);
    emit("qv006_max_raw_state_id", qv006MaxRawStateId);
    emit("qv006_unique_state_ids_checked", qv006UniqueStateIdsChecked);
    emit("qv006_unique_cache_keys", qv006UniqueCacheKeys);
    emit("qv006_repeated_state_checks", qv006RepeatedStateChecks);
    emit("qv006_cacheable_repeats", qv006CacheableRepeats);
    emit("qv006_total_b", qv006TotalB);
    emit("qv006_unique_b", qv006UniqueB);
    emit("qv006_total_b_squared", qv006TotalBSquared);
    emit("qv006_unique_b_squared", qv006UniqueBSquared);
    emit("qv006_max_b", qv006MaxB);
    emit("qv006_true_count", qv006TrueCount);
    emit("qv006_false_count", qv006FalseCount);
    emit("qv006_authoritative_ns", qv006AuthoritativeNs);
    emit("qv006_unique_authoritative_ns", qv006UniqueAuthoritativeNs);
    emit("qv006_repeated_authoritative_ns", qv006RepeatedAuthoritativeNs);
    emit("qv006_shadow_lookup_ns", qv006ShadowLookupNs);
    emit("qv006_shadow_insertion_ns", qv006ShadowInsertionNs);
    emit("qv006_shadow_seed_recompute_ns", qv006ShadowSeedRecomputeNs);
    emit("qv006_shadow_lookups", qv006ShadowLookups);
    emit("qv006_shadow_insertions", qv006ShadowInsertions);
    emit("qv006_shadow_comparisons", qv006ShadowComparisons);
    emit("qv006_shadow_mismatches", qv006ShadowMismatches);
    emit("qv006_shadow_logical_bytes", qv006ShadowLogicalBytes);
    emit("qv006_shadow_dense_byte_capacity",
         qv006ShadowDenseByteCapacity);
    emit("qv006_shadow_actual_bytes", qv006ShadowActualBytes);
    emit("qv006_left_checks", qv006LeftChecks);
    emit("qv006_repeated_left_states", qv006RepeatedLeftStates);
    emit("qv006_right_checks", qv006RightChecks);
    emit("qv006_repeated_right_states", qv006RepeatedRightStates);
    emit("qv006_direct_checks", qv006DirectChecks);
    emit("qv006_repeated_direct_states", qv006RepeatedDirectStates);
    emit("qv006_pair_checks", qv006PairChecks);
    emit("qv006_unique_pairs", qv006UniquePairs);
    emit("qv006_repeated_pairs", qv006RepeatedPairs);
    emit("qv006_checks_per_state_1", qv006ChecksPerStateHistogram[0]);
    emit("qv006_checks_per_state_2", qv006ChecksPerStateHistogram[1]);
    emit("qv006_checks_per_state_3_4", qv006ChecksPerStateHistogram[2]);
    emit("qv006_checks_per_state_5_8", qv006ChecksPerStateHistogram[3]);
    emit("qv006_checks_per_state_9_16", qv006ChecksPerStateHistogram[4]);
    emit("qv006_checks_per_state_gt_16", qv006ChecksPerStateHistogram[5]);
    emit("qv006_b_le_8", qv006BHistogram[0]);
    emit("qv006_b_le_32", qv006BHistogram[1]);
    emit("qv006_b_le_128", qv006BHistogram[2]);
    emit("qv006_b_le_512", qv006BHistogram[3]);
    emit("qv006_b_gt_512", qv006BHistogram[4]);
    emit("qv006_queries", qv006Queries);
    emit("qv006_certificate_valid_hits", qv006CertificateValidHits);
    emit("qv006_certificate_invalid_hits", qv006CertificateInvalidHits);
    emit("qv006_unknown_fallbacks", qv006UnknownFallbacks);
    emit("qv006_full_recomputes", qv006FullRecomputes);
    emit("qv006_verify_recomputes", qv006VerifyRecomputes);
    emit("qv006_verify_mismatches", qv006VerifyMismatches);
    emit("states_published_valid", qv006StatesPublishedValid);
    emit("states_published_invalid", qv006StatesPublishedInvalid);
    emit("states_published_unknown", qv006StatesPublishedUnknown);
    emit("provenance_empty", qv006ProvenanceCounts[0]);
    emit("provenance_insert", qv006ProvenanceCounts[1]);
    emit("provenance_update", qv006ProvenanceCounts[2]);
    emit("provenance_project", qv006ProvenanceCounts[3]);
    emit("provenance_join_existing_lhs", qv006ProvenanceCounts[4]);
    emit("provenance_join_existing_rhs", qv006ProvenanceCounts[5]);
    emit("provenance_join_derived", qv006ProvenanceCounts[6]);
    emit("provenance_standalone_unknown", qv006ProvenanceCounts[7]);
    emit("provenance_cross_arena_unknown", qv006ProvenanceCounts[8]);
    emit("provenance_unproven_unknown", qv006ProvenanceCounts[9]);
    emit("provenance_full_recompute", qv006ProvenanceCounts[10]);
    emit("fact_local_validation_count", qv006FactLocalValidationCount);
    emit("fact_local_validation_ns", qv006FactLocalValidationNs);
    emit("reference_full_validation_ns", qv006ReferenceFullValidationNs);
    emit("validated_query_ns", qv006ValidatedQueryNs);
    emit("qv006_certificate_logical_bytes", qv006CertificateLogicalBytes);
    emit("qv006_certificate_capacity_bytes", qv006CertificateCapacityBytes);
    emit("qv006_embedded_state_bytes", qv006EmbeddedStateBytes);
    emit("lm002_save_calls", lm002SaveCalls);
    emit("lm002_save_ns", lm002SaveNs);
    emit("lm002_restore_calls", lm002RestoreCalls);
    emit("lm002_restore_ns", lm002RestoreNs);
    emit("assign_agg_copy_kernel_ns", assignAggCopyKernelNs);
    emit("assign_agg_copy_insert_ns", assignAggCopyInsertNs);
    emit("assign_agg_copy_provenance_ns", assignAggCopyProvenanceNs);
    emit("assign_agg_copy_provenance_examined", assignAggCopyProvenanceExamined);
    emit("qv005_calls", qv005Calls);
    emit("qv005_ns", qv005Ns);
    emit("qv005_records_examined", qv005RecordsExamined);
    emit("agg_copy_validation_ns", aggCopyValidationNs);
    emit("agg_copy_subtree_ns", aggCopySubtreeNs);
    emit("qv011_calls", qv011Calls);
    emit("qv011_authority_ns", qv011AuthorityNs);
    emit("qv011_topology_ns", qv011TopologyNs);
    emit("qv011_type_coherence_ns", qv011TypeCoherenceNs);
    emit("qv011_value_coherence_ns", qv011ValueCoherenceNs);
    emit("qv011_value_records", qv011ValueRecords);
    emit("qv011_aggregate_records", qv011AggregateRecords);
    emit("qv011_child_edges", qv011ChildEdges);
    emit("qv011_max_value_records", qv011MaxValueRecords);
    emit("qv011_max_aggregate_records", qv011MaxAggregateRecords);
    emit("qv011_max_child_edges", qv011MaxChildEdges);
    emit("qv011_assignment_calls", qv011AssignmentCalls);
    emit("qv011_other_calls", qv011OtherCalls);
    emit("qv011_assignment_authority_ns", qv011AssignmentAuthorityNs);
    emit("qv011_other_authority_ns", qv011OtherAuthorityNs);
    emit("qv011_assignment_topology_ns", qv011AssignmentTopologyNs);
    emit("qv011_other_topology_ns", qv011OtherTopologyNs);
    emit("qv011_assignment_type_coherence_ns",
         qv011AssignmentTypeCoherenceNs);
    emit("qv011_other_type_coherence_ns", qv011OtherTypeCoherenceNs);
    emit("qv011_assignment_value_coherence_ns",
         qv011AssignmentValueCoherenceNs);
    emit("qv011_other_value_coherence_ns", qv011OtherValueCoherenceNs);
    emit("qv011_queries", qv011Queries);
    emit("qv011_witness_hits", qv011WitnessHits);
    emit("qv011_fallbacks", qv011Fallbacks);
    emit("qv011_reference_executions", qv011ReferenceExecutions);
    emit("qv011_verify_executions", qv011VerifyExecutions);
    emit("qv011_verify_eligible_comparisons",
         qv011VerifyEligibleComparisons);
    emit("qv011_verify_predicate_comparisons",
         qv011VerifyPredicateComparisons);
    emit("qv011_verify_fallback_only", qv011VerifyFallbackOnly);
    emit("qv011_verify_mismatches", qv011VerifyMismatches);
    emit("qv011_witness_checks", qv011WitnessChecks);
    emit("qv011_generation_increments", qv011GenerationIncrements);
    emit("qv011_witness_invalidations", qv011WitnessInvalidations);
    emit("qv011_witness_reestablishments", qv011WitnessReestablishments);
    emit("qv011_scalar_preserving_transitions",
         qv011ScalarPreservingTransitions);
    emit("qv011_validated_delta_transitions",
         qv011ValidatedDeltaTransitions);
    emit("qv011_restore_preserving_transitions",
         qv011RestorePreservingTransitions);
    emit("qv011_restore_unknown_transitions", qv011RestoreUnknownTransitions);
    emit("qv011_generation_exhaustions", qv011GenerationExhaustions);
    emit("qv011_witness_size_bytes", qv011WitnessSizeBytes);
    emit("qv011_frame_size_bytes", qv011FrameSizeBytes);
    emit("qv011_iteration_state_size_bytes", qv011IterationStateSizeBytes);
    emit("qv011_origin_assignment_calls", qv011OriginCalls[0]);
    emit("qv011_origin_declaration_initialization_calls",
         qv011OriginCalls[1]);
    emit("qv011_origin_construction_field_calls", qv011OriginCalls[2]);
    emit("qv011_origin_field_extraction_calls", qv011OriginCalls[3]);
    emit("qv011_origin_result_return_calls", qv011OriginCalls[4]);
    emit("qv011_origin_standalone_other_calls", qv011OriginCalls[5]);
    emit("qv011_origin_assignment_witness_hits",
         qv011OriginWitnessHits[0]);
    emit("qv011_origin_declaration_initialization_witness_hits",
         qv011OriginWitnessHits[1]);
    emit("qv011_origin_construction_field_witness_hits",
         qv011OriginWitnessHits[2]);
    emit("qv011_origin_field_extraction_witness_hits",
         qv011OriginWitnessHits[3]);
    emit("qv011_origin_result_return_witness_hits",
         qv011OriginWitnessHits[4]);
    emit("qv011_origin_standalone_other_witness_hits",
         qv011OriginWitnessHits[5]);
    emit("qv011_origin_assignment_fallbacks", qv011OriginFallbacks[0]);
    emit("qv011_origin_declaration_initialization_fallbacks",
         qv011OriginFallbacks[1]);
    emit("qv011_origin_construction_field_fallbacks",
         qv011OriginFallbacks[2]);
    emit("qv011_origin_field_extraction_fallbacks",
         qv011OriginFallbacks[3]);
    emit("qv011_origin_result_return_fallbacks",
         qv011OriginFallbacks[4]);
    emit("qv011_origin_standalone_other_fallbacks",
         qv011OriginFallbacks[5]);
    emit("qv011_origin_assignment_authority_ns", qv011OriginAuthorityNs[0]);
    emit("qv011_origin_declaration_initialization_authority_ns",
         qv011OriginAuthorityNs[1]);
    emit("qv011_origin_construction_field_authority_ns",
         qv011OriginAuthorityNs[2]);
    emit("qv011_origin_field_extraction_authority_ns",
         qv011OriginAuthorityNs[3]);
    emit("qv011_origin_result_return_authority_ns",
         qv011OriginAuthorityNs[4]);
    emit("qv011_origin_standalone_other_authority_ns",
         qv011OriginAuthorityNs[5]);
    emit("qv011_origin_assignment_topology_ns", qv011OriginTopologyNs[0]);
    emit("qv011_origin_declaration_initialization_topology_ns",
         qv011OriginTopologyNs[1]);
    emit("qv011_origin_construction_field_topology_ns",
         qv011OriginTopologyNs[2]);
    emit("qv011_origin_field_extraction_topology_ns",
         qv011OriginTopologyNs[3]);
    emit("qv011_origin_result_return_topology_ns",
         qv011OriginTopologyNs[4]);
    emit("qv011_origin_standalone_other_topology_ns",
         qv011OriginTopologyNs[5]);
    emit("qv011_origin_assignment_type_ns", qv011OriginTypeNs[0]);
    emit("qv011_origin_declaration_initialization_type_ns",
         qv011OriginTypeNs[1]);
    emit("qv011_origin_construction_field_type_ns", qv011OriginTypeNs[2]);
    emit("qv011_origin_field_extraction_type_ns", qv011OriginTypeNs[3]);
    emit("qv011_origin_result_return_type_ns", qv011OriginTypeNs[4]);
    emit("qv011_origin_standalone_other_type_ns", qv011OriginTypeNs[5]);
    emit("qv011_origin_assignment_value_ns", qv011OriginValueNs[0]);
    emit("qv011_origin_declaration_initialization_value_ns",
         qv011OriginValueNs[1]);
    emit("qv011_origin_construction_field_value_ns", qv011OriginValueNs[2]);
    emit("qv011_origin_field_extraction_value_ns", qv011OriginValueNs[3]);
    emit("qv011_origin_result_return_value_ns", qv011OriginValueNs[4]);
    emit("qv011_origin_standalone_other_value_ns", qv011OriginValueNs[5]);
    emit("qv011_shadow_eligible_calls", qv011ShadowEligibleCalls);
    emit("qv011_shadow_fallback_calls", qv011ShadowFallbackCalls);
    emit("qv011_shadow_predicate_comparisons",
         qv011ShadowPredicateComparisons);
    emit("qv011_shadow_mismatches", qv011ShadowMismatches);
    emit("program_unit_status_ns", programUnitStatusNs);
    emit("program_call_graph_ns", programCallGraphNs);
    emit("program_assembly_ns", programAssemblyNs);
    emit("reference_preparation_ns", referencePreparationNs);
    emit("readiness_ns", readinessNs);
    emit("call_sites_contract", callSitesContract);
    emit("call_sites_production", callSitesProduction);
    emit("call_sites_other", callSitesOther);
    emit("assignment_calls_contract", assignmentCallsContract);
    emit("assignment_calls_production", assignmentCallsProduction);
    emit("assignment_calls_other", assignmentCallsOther);
    emit("assignment_ns_contract", assignmentNsContract);
    emit("assignment_ns_production", assignmentNsProduction);
    emit("assignment_ns_other", assignmentNsOther);
    emit("rs009_scalar_overwrites", rs009ScalarOverwrites);
    emit("rs009_scalar_overwrite_ns", rs009ScalarOverwriteNs);
    emit("rs009_registry_lookups", rs009RegistryLookups);
    emit("rs009_records_examined", rs009RecordsExamined);
    emit("rs009_max_records_examined", rs009MaxRecordsExamined);
    emit("rs009_registry_size_sum", rs009RegistrySizeSum);
    emit("rs009_max_registry_size", rs009MaxRegistrySize);
    emit("rs009_lookup_ns", rs009LookupNs);
    emit("rs009_shadow_lookup_ns", rs009ShadowLookupNs);
    emit("rs009_shadow_comparisons", rs009ShadowComparisons);
    emit("rs009_shadow_mismatches", rs009ShadowMismatches);
    emit("rs009_linear_found", rs009LinearFound);
    emit("rs009_shadow_found", rs009ShadowFound);
    emit("rs009_shadow_capacity_max", rs009ShadowCapacityMax);
    emit("rs009_shadow_populated_max", rs009ShadowPopulatedMax);
    emit("rs009_shadow_insertions", rs009ShadowInsertions);
    emit("rs009_shadow_maintenance_ns", rs009ShadowMaintenanceNs);
    emit("rs009_retire_calls", rs009LookupCallsByKind[0]);
    emit("rs009_retire_examined", rs009LookupExaminedByKind[0]);
    emit("rs009_retire_ns", rs009LookupNsByKind[0]);
    emit("rs009_source_calls", rs009LookupCallsByKind[1]);
    emit("rs009_source_examined", rs009LookupExaminedByKind[1]);
    emit("rs009_source_ns", rs009LookupNsByKind[1]);
    emit("rs009_self_stage_calls", rs009LookupCallsByKind[2]);
    emit("rs009_self_stage_examined", rs009LookupExaminedByKind[2]);
    emit("rs009_self_stage_ns", rs009LookupNsByKind[2]);
    emit("rs009_self_reinstall_calls", rs009LookupCallsByKind[3]);
    emit("rs009_self_reinstall_examined", rs009LookupExaminedByKind[3]);
    emit("rs009_self_reinstall_ns", rs009LookupNsByKind[3]);
    emit("rs009_scan_le_8", rs009ScanHistogram[0]);
    emit("rs009_scan_le_32", rs009ScanHistogram[1]);
    emit("rs009_scan_le_128", rs009ScanHistogram[2]);
    emit("rs009_scan_le_512", rs009ScanHistogram[3]);
    emit("rs009_scan_gt_512", rs009ScanHistogram[4]);
    emit("field_accesses_contract", fieldAccessesContract);
    emit("field_accesses_production", fieldAccessesProduction);
    emit("field_accesses_other", fieldAccessesOther);
    emit("node_kind_visits_other", nodeKindVisitsOther);
    for (std::size_t kind = 0; kind < nodeKindVisitsContract.size();
         ++kind) {
      if (nodeKindVisitsContract[kind] != 0)
        emitFunction("nodekind_contract", kind, "visits",
                     nodeKindVisitsContract[kind]);
      if (nodeKindVisitsProduction[kind] != 0)
        emitFunction("nodekind_production", kind, "visits",
                     nodeKindVisitsProduction[kind]);
    }
  }
};

} // namespace dualj::tool

#endif // DUALJ_TOOL_PERFDETAIL_H
