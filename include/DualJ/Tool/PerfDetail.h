#ifndef DUALJ_TOOL_PERFDETAIL_H
#define DUALJ_TOOL_PERFDETAIL_H

#include <chrono>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string_view>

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
  [[nodiscard]] static bool enabled() {
    static const bool value = [] {
      const char *raw = std::getenv("DUALJ_PERF_DETAIL");
      return raw != nullptr && raw[0] != '\0' && raw[0] != '0';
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

  // Whole-program linear scans inside per-function analysis.
  static inline std::uint64_t lexicalDeclScanCalls = 0;
  static inline std::uint64_t lexicalDeclScanExamined = 0;
  static inline std::uint64_t prepareFrameScanCalls = 0;
  static inline std::uint64_t prepareFrameScanExamined = 0;
  static inline std::uint64_t importDiagScanExamined = 0;

  // Lexical resolution container lookups (linear helpers).
  static inline std::uint64_t lexicalFindScopeCalls = 0;
  static inline std::uint64_t lexicalFindScopeExamined = 0;
  static inline std::uint64_t lexicalFindDeclarationCalls = 0;
  static inline std::uint64_t lexicalFindDeclarationExamined = 0;
  static inline std::uint64_t lexicalFindBindingCalls = 0;
  static inline std::uint64_t lexicalFindBindingExamined = 0;
  static inline std::uint64_t lexicalFindCallableCalls = 0;
  static inline std::uint64_t lexicalFindCallableExamined = 0;
  static inline std::uint64_t lexicalFindMathematicalCalls = 0;
  static inline std::uint64_t lexicalFindMathematicalExamined = 0;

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
    emit("lexical_decl_scan_calls", lexicalDeclScanCalls);
    emit("lexical_decl_scan_examined", lexicalDeclScanExamined);
    emit("prepare_frame_scan_calls", prepareFrameScanCalls);
    emit("prepare_frame_scan_examined", prepareFrameScanExamined);
    emit("import_diag_scan_examined", importDiagScanExamined);
    emit("lexical_find_scope_calls", lexicalFindScopeCalls);
    emit("lexical_find_scope_examined", lexicalFindScopeExamined);
    emit("lexical_find_declaration_calls", lexicalFindDeclarationCalls);
    emit("lexical_find_declaration_examined", lexicalFindDeclarationExamined);
    emit("lexical_find_binding_calls", lexicalFindBindingCalls);
    emit("lexical_find_binding_examined", lexicalFindBindingExamined);
    emit("lexical_find_callable_calls", lexicalFindCallableCalls);
    emit("lexical_find_callable_examined", lexicalFindCallableExamined);
    emit("lexical_find_mathematical_calls", lexicalFindMathematicalCalls);
    emit("lexical_find_mathematical_examined", lexicalFindMathematicalExamined);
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
    emit("call_sites_contract", callSitesContract);
    emit("call_sites_production", callSitesProduction);
    emit("call_sites_other", callSitesOther);
    emit("assignment_calls_contract", assignmentCallsContract);
    emit("assignment_calls_production", assignmentCallsProduction);
    emit("assignment_calls_other", assignmentCallsOther);
    emit("assignment_ns_contract", assignmentNsContract);
    emit("assignment_ns_production", assignmentNsProduction);
    emit("assignment_ns_other", assignmentNsOther);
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
