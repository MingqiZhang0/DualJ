#include "DualJ/Tool/DualJToolDriver.h"

#include "DualJ/Tool/AdaptiveExecutionTimeFormat.h"
#include "DualJ/Tool/PerfDetail.h"
#include "DualJ/Tool/PerfTrace.h"

#include "DualJ/Runtime/ReferenceExecutor.h"
#include "DualJ/Runtime/ReferenceProgramPreparation.h"
#include "DualJ/Runtime/RuntimeOutputSink.h"
#include "DualJ/Source/ProductionSourceDiscardabilityAuthority.h"
#include "DualJ/Source/SourceProgramTypeContext.h"
#include "DualJ/Source/StandardHostCallables.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string_view>
#include <system_error>
#include <utility>

namespace dualj::tool {

using namespace dualj::runtime;
using namespace dualj::source;

int dualJExitCode(DualJToolOutcomeKind kind) {
  switch (kind) {
  case DualJToolOutcomeKind::Normal:
    return 0;
  case DualJToolOutcomeKind::UsageError:
    return 2;
  case DualJToolOutcomeKind::FileLoadFailure:
    return 3;
  case DualJToolOutcomeKind::SourceInvalid:
    return 4;
  case DualJToolOutcomeKind::NotExecutableByReferenceEngine:
    return 5;
  case DualJToolOutcomeKind::EngineFault:
    return 6;
  case DualJToolOutcomeKind::ResourceExhaustion:
    return 7;
  case DualJToolOutcomeKind::HostCancellation:
    return 8;
  case DualJToolOutcomeKind::SemanticAnalysisUnavailable:
    return 9;
  case DualJToolOutcomeKind::LogFileFailure:
    // -log tool logging I/O: the log file could not be created or
    // written. Never a language/source/engine outcome.
    return 10;
  case DualJToolOutcomeKind::FileCreateFailure:
    // `dualj create`: the destination exists or cannot be created.
    return 11;
  }
  return 70; // unreachable; kept total for a no-default switch
}

const char *dualJOutcomeName(DualJToolOutcomeKind kind) {
  switch (kind) {
  case DualJToolOutcomeKind::Normal:
    return "Normal";
  case DualJToolOutcomeKind::UsageError:
    return "UsageError";
  case DualJToolOutcomeKind::FileLoadFailure:
    return "FileLoadFailure";
  case DualJToolOutcomeKind::SourceInvalid:
    return "SourceInvalid";
  case DualJToolOutcomeKind::NotExecutableByReferenceEngine:
    return "NotExecutableByReferenceEngine";
  case DualJToolOutcomeKind::EngineFault:
    return "EngineFault";
  case DualJToolOutcomeKind::ResourceExhaustion:
    return "ResourceExhaustion";
  case DualJToolOutcomeKind::HostCancellation:
    return "HostCancellation";
  case DualJToolOutcomeKind::SemanticAnalysisUnavailable:
    return "SemanticAnalysisUnavailable";
  case DualJToolOutcomeKind::LogFileFailure:
    return "LogFileFailure";
  case DualJToolOutcomeKind::FileCreateFailure:
    return "FileCreateFailure";
  }
  return "Unknown";
}

namespace {

// The fixed production authority set for a self-contained .duj unit:
// no host callables (the standard host-callable set is empty since Gate
// B.1), the ONE canonical production discardability authority (installed,
// not defined, here), the conservative iteration authority (for-loops are
// recognized but not certifiable in v0), and the canonical standard host
// callable declarations (the Source layer is their owner, the driver only
// spreads them into the analysis authorities). check and run share this
// exact set, so the language rule is identical in both modes.
struct DriverAuthorities {
  ProductionSourceDiscardabilityAuthority discardability;
  ConservativeSourceIterationAuthority iteration;
  std::vector<SourceCanonicalCallableDeclaration> hostDeclarations{
      standardHostCallableDeclarations()};
  SourceSemanticAuthorities combined{
      {}, discardability, iteration, hostDeclarations};
};

// The host embedding's concrete RuntimeOutputSink: writes exact UTF-8
// bytes on the real process stdout. This is a host stdout primitive - it
// knows nothing about .duj source, callables, AST, values, or tool
// status; program output and tool reporting stay separate. UTF-8 writes
// are length-aware (pointer + length), never NUL-terminated assumptions.
class StdoutOutputSink final : public RuntimeOutputSink {
public:
  // The ONE byte-exact output primitive for print/println. Writes exactly
  // the given bytes — no newline, no formatting, no flush policy.
  void writeUtf8(std::string_view bytes) override {
    std::cout.write(bytes.data(),
                    static_cast<std::streamsize>(bytes.size()));
  }
};

[[nodiscard]] std::string renderLocation(const LoadedSourceFile &file,
                                         const SourceSpan &span) {
  return file.path + ":" + std::to_string(span.begin.line) + ":" +
         std::to_string(span.begin.column);
}

[[nodiscard]] std::string renderDiagnosticLine(const LoadedSourceFile &file,
                                               const SourceSpan &span,
                                               const std::string &message) {
  return renderLocation(file, span) + ": error: " + message;
}

// One rendered source diagnostic, ordered by its authoritative span so the
// whole report is deterministic regardless of analysis stream order.
struct OrderedDiagnosticLine {
  std::size_t offset = 0;
  std::uint32_t line = 0;
  std::uint32_t column = 0;
  std::string text;
};

void collectSourceDiagnostics(const LoadedSourceFile &file,
                              const SourceProgramSemanticAnalysis &program,
                              std::vector<OrderedDiagnosticLine> &out) {
  const auto add = [&](const SourceSpan &span, const std::string &message) {
    out.push_back(OrderedDiagnosticLine{span.begin.offset, span.begin.line,
                                       span.begin.column,
                                       renderDiagnosticLine(file, span,
                                                            message)});
  };
  // Exactly the streams that feed deriveCompilationUnitCheckStatus:
  // syntax, nominal type formation, lexical, whole-program result,
  // per-function, and contract formation. No stream outside that set is
  // rendered, so the renderer can never contradict the unit status.
  for (const auto &diagnostic : program.analysis().program.syntaxDiagnostics)
    add(diagnostic.span, diagnostic.message);
  if (program.analysis().typeContext)
    for (const auto &diagnostic : program.analysis().typeContext->diagnostics())
      add(diagnostic.span, diagnostic.message);
  for (const auto &diagnostic : program.analysis().program.lexical.diagnostics)
    add(diagnostic.span, diagnostic.message);
  for (const auto &diagnostic : program.analysis().program.programDiagnostics)
    add(diagnostic.span, diagnostic.message);
  for (const auto &function : program.analysis().program.functions)
    for (const auto &diagnostic : function.diagnostics)
      add(diagnostic.span, diagnostic.message);
  for (const auto &record : program.analysis().formation.records)
    for (const auto &diagnostic : record.diagnostics)
      add(diagnostic.span, diagnostic.message);
}

[[nodiscard]] std::vector<std::string> renderSourceDiagnostics(
    const LoadedSourceFile &file,
    const SourceProgramSemanticAnalysis &program) {
  std::vector<OrderedDiagnosticLine> ordered;
  collectSourceDiagnostics(file, program, ordered);
  std::stable_sort(
      ordered.begin(), ordered.end(),
      [](const OrderedDiagnosticLine &lhs, const OrderedDiagnosticLine &rhs) {
        if (lhs.offset != rhs.offset)
          return lhs.offset < rhs.offset;
        if (lhs.line != rhs.line)
          return lhs.line < rhs.line;
        return lhs.column < rhs.column;
      });
  // Different analysis streams can report the SAME defect at the SAME
  // authoritative span with identical wording (e.g. formation + result
  // analysis both observe one signature mismatch). The renderer collapses
  // exact (location, message) duplicates; it never re-interprets wording.
  std::vector<std::string> lines;
  lines.reserve(ordered.size());
  for (auto &entry : ordered)
    if (lines.empty() || lines.back() != entry.text)
      lines.push_back(std::move(entry.text));
  return lines;
}

// Readiness facts are tool-level NotExecutable answers, never language
// diagnostics. Where the diagnostic names an internal callable, its
// formation record span is the best existing authoritative location;
// otherwise the line is file-level and no location is fabricated.
[[nodiscard]] std::vector<std::string> renderReadinessDiagnostics(
    const LoadedSourceFile &file,
    const SourceProgramSemanticAnalysis &program,
    const SourceProgramExecutionReadiness &readiness) {
  std::vector<std::string> lines;
  lines.reserve(readiness.diagnostics.size());
  for (const auto &diagnostic : readiness.diagnostics) {
    std::string prefix = file.path + ":";
    if (diagnostic.related.has_value() &&
        diagnostic.related->kind() == ResolvedCallableKind::Internal) {
      const auto *record = program.findFormationRecord(
          CallableSymbolId{diagnostic.related->value()});
      if (record != nullptr)
        prefix = renderLocation(file, record->span) + ":";
    }
    lines.push_back(prefix + " error: not executable by reference engine: " +
                    diagnostic.message);
  }
  return lines;
}

[[nodiscard]] DualJToolReport reportSourceFailure(
    const LoadedSourceFile &file, CompilationUnitCheckStatus status,
    std::vector<std::string> diagnostics) {
  DualJToolReport report;
  report.kind = status == CompilationUnitCheckStatus::Invalid
                    ? DualJToolOutcomeKind::SourceInvalid
                    : DualJToolOutcomeKind::SemanticAnalysisUnavailable;
  report.diagnostics = std::move(diagnostics);
  return report;
}

// Analyzes the loaded unit exactly once. The source buffer (file.text)
// lives on the caller's stack above this scope, so every artifact
// derived from it -- parse trees, spans, string_views -- stays valid
// for the whole analysis/preparation/execution lifetime.
[[nodiscard]] SourceProgramSemanticAnalysis
analyzeLoadedUnit(const LoadedSourceFile &file) {
  DriverAuthorities authorities;
  return analyzeDualJSourceProgramSemantics(file.text, authorities.combined);
}

} // namespace

DualJToolReport checkDualJFile(const std::string &path) {
  // F7-1: total spans the whole check driver (after CLI dispatch), with
  // load timed separately; the analysis stages report their own phases.
  PerfTrace::Scope checkTotalTimer("total");
  const auto load = [&] {
    PerfTrace::Scope loadTimer("load");
    return loadDualJSourceFile(path);
  }();
  if (!load.file.has_value()) {
    DualJToolReport report;
    report.kind = DualJToolOutcomeKind::FileLoadFailure;
    report.diagnostics.push_back(path + ": error: cannot load source file: " +
                                load.error->message);
    return report;
  }
  const LoadedSourceFile &file = *load.file;
  const auto program = analyzeLoadedUnit(file);
  // F7-2: emit aggregated detail counters once per completed analysis.
  PerfDetail::emitSummary();
  switch (program.unitStatus()) {
  case CompilationUnitCheckStatus::Valid: {
    DualJToolReport report;
    report.kind = DualJToolOutcomeKind::Normal;
    report.status = file.path + ": check OK";
    return report;
  }
  case CompilationUnitCheckStatus::Invalid:
  case CompilationUnitCheckStatus::AnalysisUnavailable:
    return reportSourceFailure(file, program.unitStatus(),
                               renderSourceDiagnostics(file, program));
  }
  DualJToolReport report;
  report.kind = DualJToolOutcomeKind::EngineFault;
  report.diagnostics.push_back(file.path + ": error: internal tool fault");
  return report;
}

DualJToolReport runDualJFile(const std::string &path,
                             ExecutionTimeUnit executionTimeUnit) {
  // Run-pipeline timing starts after CLI dispatch has selected `run`, at
  // the driver boundary immediately before source loading. It deliberately
  // excludes process/loader startup and CLI argument parsing.
  const auto runStart = std::chrono::steady_clock::now();
  const auto load = loadDualJSourceFile(path);
  if (!load.file.has_value()) {
    DualJToolReport report;
    report.kind = DualJToolOutcomeKind::FileLoadFailure;
    report.diagnostics.push_back(path + ": error: cannot load source file: " +
                                load.error->message);
    return report;
  }
  const LoadedSourceFile &file = *load.file;
  const auto program = analyzeLoadedUnit(file);
  // Source validity gates execution reachability-blind: an invalid unit
  // never reaches the executor in either mode.
  if (program.unitStatus() != CompilationUnitCheckStatus::Valid)
    return reportSourceFailure(file, program.unitStatus(),
                               renderSourceDiagnostics(file, program));

  // STEP 240: ONE reference executor. Preparation projects the SAME
  // analysis lineage; the readiness authority answers from the SAME
  // preparation; the certificate's provenance token is the SAME token the
  // analysis was issued. Ordinary orchestration cannot mix artifacts from
  // unrelated analyses.
  //
  // N2 Gate B/B.1: the compiler-owned print/println intrinsics write
  // through the program-output capability — the sink, handed to
  // preparation directly. The sink receives presented text only; it
  // never sees a runtime value, a classification, or a backend object.
  // The standard host-callable set is empty (Gate B.1 removed
  // println_int); no host bindings exist to wire.
  StdoutOutputSink sink;
  const auto preparation = [&] {
    PerfDetail::Timer preparationTimer(PerfDetail::referencePreparationNs);
    return prepareReferenceProgram(program, {}, &sink);
  }();
  const ReferenceEngineCapabilityAuthority capability{preparation};
  const auto readiness = [&] {
    PerfDetail::Timer readinessTimer(PerfDetail::readinessNs);
    return analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), capability);
  }();
  PerfDetail::emitSummary();
  if (!readiness.ready()) {
    DualJToolReport report;
    report.kind = DualJToolOutcomeKind::NotExecutableByReferenceEngine;
    report.status = file.path + ": valid source, but reference engine "
                    "cannot execute this entry";
    report.diagnostics =
        renderReadinessDiagnostics(file, program, readiness);
    // Execution never started: no timing line.
    return report;
  }

  // Execution timing V0: steady (monotonic) clock, measuring ONLY the
  // Reference Executor call. Load, parse, analysis, preparation, and
  // readiness are deliberately outside this boundary. The .duj program
  // cannot observe the timer: it is host instrumentation around the
  // engine, never engine state.
  // RM-R1 RESEARCH-ONLY hook. This is deliberately undocumented CLI
  // surface and must be removed before a production freeze; the supported
  // seam is ReferenceExecutionControls. Shadow accounting is default-off.
  const bool rmR1RootAccountingReport = [] {
    const char *requested = std::getenv("DUALJ_RM_R1_ROOT_ACCOUNTING");
    return requested != nullptr && std::string_view(requested) == "1";
  }();
  std::optional<RuntimeValueRootAccountingSnapshot> rmR1Accounting;
  ReferenceExecutionControls controls;
  if (rmR1RootAccountingReport) {
    controls.rootAccountingEnabled = true;
    controls.rootAccountingObserver =
        [&](const RuntimeValueRootAccountingSnapshot &snapshot) {
          rmR1Accounting = snapshot;
        };
  }
  const auto executionStart = std::chrono::steady_clock::now();
  const auto execution = executeReferenceProgram(
      preparation, *readiness.certificate, controls);
  const auto executionEnd = std::chrono::steady_clock::now();
  const auto executionElapsed = executionEnd - executionStart;
  const auto totalRunElapsed = executionEnd - runStart;
  // Adaptive SI display: unit selection happens in the isolated Tool
  // formatter over the highest-precision duration available from the
  // steady clock (nanoseconds), never via an intermediate millisecond
  // conversion. The measurement boundary is unchanged.
  const auto executionNanoseconds =
      std::chrono::duration_cast<std::chrono::nanoseconds>(
          executionElapsed);
  const auto totalRunNanoseconds =
      std::chrono::duration_cast<std::chrono::nanoseconds>(totalRunElapsed);

  if (rmR1Accounting.has_value()) {
    const auto &accounting = *rmR1Accounting;
    std::cout.flush();
    std::cerr << "dualj-rm-r1-root-accounting: total_minted="
              << accounting.totalMinted
              << " retained_entries=" << accounting.retainedStoreEntries
              << " high_water_retained_entries="
              << accounting.highWaterRetainedStoreEntries
              << " owner_roots=" << accounting.currentOwnerRoots
              << " evaluator_roots=" << accounting.currentEvaluatorRoots
              << " slot_owner_roots=" << accounting.currentSlotOwnerRoots
              << " staging_roots=" << accounting.currentStagingRoots
              << " borrow_pins=" << accounting.currentBorrowPins
              << " cleanup_pins=" << accounting.currentCleanupPins
              << " aggregate_edges=" << accounting.currentAggregateEdges
              << " rooted_values=" << accounting.currentRootedValueInstances
              << " addressable_values="
              << accounting.transitiveAddressableValueInstances
              << " orphan_minted=" << accounting.currentOrphanMintedValues
              << " high_water_owner_roots="
              << accounting.highWaterOwnerRoots
              << " high_water_borrow_pins="
              << accounting.highWaterBorrowPins
              << " high_water_aggregate_edges="
              << accounting.highWaterAggregateEdges
              << " high_water_addressable_values="
              << accounting.highWaterAddressableValues
              << " active_cleanup_duties="
              << accounting.activeCleanupDuties
              << " atomic_owner_transfers="
              << accounting.atomicOwnerTransfers
              << " partial_failure_values="
              << accounting.partialFailureValues
              << " unwind_retired_values="
              << accounting.unwindRetiredValues
              << " consistent=" << (accounting.consistent ? 1 : 0);
    if (!accounting.error.empty())
      std::cerr << " error=" << accounting.error;
    std::cerr << '\n';
  }

  DualJToolReport report;
  // etu=<unit> is presentation only: the SAME measured duration is
  // formatted with the requested display unit (Auto = adaptive).
  report.executionTime =
      formatExecutionTime(executionNanoseconds, executionTimeUnit);
  // The total uses the established adaptive formatter independently of the
  // execution-only `etu` presentation override. Both observations share the
  // execution end point and are emitted as one physical Tool-output line.
  report.timing = "execution time: " + report.executionTime +
                  " | total run time: " +
                  formatAdaptiveExecutionTime(totalRunNanoseconds);
  switch (execution.outcome.kind) {
  case ReferenceExecutionOutcomeKind::Normal:
    report.kind = DualJToolOutcomeKind::Normal;
    report.status = file.path + ": execution Normal";
    report.executionStatus = "Normal";
    return report;
  case ReferenceExecutionOutcomeKind::EngineFault:
    report.kind = DualJToolOutcomeKind::EngineFault;
    report.diagnostics.push_back(file.path + ": error: reference engine fault: " +
                                execution.outcome.message);
    report.executionStatus = "EngineFault";
    return report;
  case ReferenceExecutionOutcomeKind::ResourceExhaustion:
    report.kind = DualJToolOutcomeKind::ResourceExhaustion;
    report.diagnostics.push_back(file.path + ": error: resource exhaustion: " +
                                execution.outcome.message);
    report.executionStatus = "ResourceExhaustion";
    return report;
  case ReferenceExecutionOutcomeKind::HostCancellation:
    report.kind = DualJToolOutcomeKind::HostCancellation;
    report.diagnostics.push_back(file.path + ": error: host cancellation: " +
                                execution.outcome.message);
    report.executionStatus = "HostCancellation";
    return report;
  }
  report.kind = DualJToolOutcomeKind::EngineFault;
  report.diagnostics.push_back(file.path + ": error: unknown execution outcome");
  report.executionStatus = "EngineFault";
  return report;
}

DualJToolReport createDualJSourceFile(const std::string &path,
                                      bool withDefaultMain) {
  DualJToolReport report;
  // Create-only semantics: fopen mode "wx" is O_EXCL file creation - an
  // existing destination fails with EEXIST and is NEVER truncated or
  // overwritten. (The pre-check exists only to give the dedicated
  // message; the "x" mode is the actual guard.)
  {
    std::error_code error;
    if (std::filesystem::exists(std::filesystem::path(path), error)) {
      report.kind = DualJToolOutcomeKind::FileCreateFailure;
      report.diagnostics.push_back(path +
                                   ": error: cannot create source file: "
                                   "file already exists");
      return report;
    }
  }
  errno = 0;
  std::FILE *file = std::fopen(path.c_str(), "wx");
  if (file == nullptr) {
    const int errorNumber = errno;
    report.kind = DualJToolOutcomeKind::FileCreateFailure;
    report.diagnostics.push_back(
        path + ": error: cannot create source file: " +
        (errorNumber != 0
             ? std::generic_category().message(errorNumber)
             : std::string("unknown error")));
    return report;
  }
  bool written = true;
  if (withDefaultMain) {
    const std::string_view text = kDualJDefaultMainSource;
    written = std::fwrite(text.data(), 1, text.size(), file) == text.size();
  }
  if (std::fclose(file) != 0)
    written = false;
  if (!written) {
    // A failed write must not leave a misleading partial file behind.
    std::error_code error;
    std::filesystem::remove(std::filesystem::path(path), error);
    report.kind = DualJToolOutcomeKind::FileCreateFailure;
    report.diagnostics.push_back(path +
                                 ": error: cannot create source file: "
                                 "write failed");
    return report;
  }
  report.kind = DualJToolOutcomeKind::Normal;
  report.status = path + ": created";
  return report;
}

} // namespace dualj::tool
