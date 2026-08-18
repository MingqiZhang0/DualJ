#ifndef DUALJ_TOOL_DUALJTOOLDRIVER_H
#define DUALJ_TOOL_DUALJTOOLDRIVER_H

#include <string>
#include <vector>

#include "DualJ/Source/SourceProgramReadiness.h"
#include "DualJ/Tool/AdaptiveExecutionTimeFormat.h"
#include "DualJ/Tool/LoadedSourceFile.h"

namespace dualj::tool {

// ---------------------------------------------------------------------------
// Step 241 tool outcome taxonomy (distinct internal/tool categories).
// These are TOOL facts about one invocation; none of them is a language
// diagnostic kind and none re-states source semantics.
// ---------------------------------------------------------------------------
enum class DualJToolOutcomeKind : std::uint8_t {
  Normal,
  UsageError,
  FileLoadFailure,
  SourceInvalid,
  NotExecutableByReferenceEngine,
  EngineFault,
  ResourceExhaustion,
  HostCancellation,
  SemanticAnalysisUnavailable,
  // -log tool logging I/O failure (exit 10): the log file could not be
  // created or written. Produced by the CLI logging session, never by
  // the driver itself.
  LogFileFailure,
};

// Small documented tool exit-code convention (no frozen numeric taxonomy
// exists; these values are tool policy, never DualJ semantics).
[[nodiscard]] int dualJExitCode(DualJToolOutcomeKind kind);
[[nodiscard]] const char *dualJOutcomeName(DualJToolOutcomeKind kind);

// Source validity rules live in the canonical Source/Semantics layers,
// never here. The driver instantiates the ONE canonical production
// discardability authority (source::ProductionSourceDiscardabilityAuthority,
// DualJ/Source/ProductionSourceDiscardabilityAuthority.h) and queries it
// through the ordinary SourceDiscardabilityAuthority interface; it does
// not define any discard/validity rule of its own.

// One driver invocation's complete report. `status` is the single
// human-facing status line (host tool UI, printed on stdout);
// `diagnostics` are the rendered diagnostic lines (stderr); `timing` is
// the optional execution-time line (stdout, after status), present exactly
// when the Reference Executor was actually invoked - regardless of its
// outcome. Language observable I/O and tool status rendering stay
// separate: the driver never claims the .duj program printed anything,
// and the timing line is host instrumentation the program cannot observe.
struct DualJToolReport {
  DualJToolOutcomeKind kind = DualJToolOutcomeKind::Normal;
  std::string status;
  std::vector<std::string> diagnostics;
  std::string timing;
  // Structured result facts for '-log' tool logging (added for the
  // logging closeout). They duplicate nothing: timing is
  // "execution time: " + executionTime, and executionStatus is the
  // outcome name of an actually-executed run (empty = execution never
  // started, e.g. check or pre-execution failure).
  std::string executionStatus;
  std::string executionTime;

  [[nodiscard]] bool success() const {
    return kind == DualJToolOutcomeKind::Normal;
  }
};

// "Is this semantically valid DualJ source?" -- load, parse/analyze,
// derive the compilation-unit check status, render diagnostics, map to a
// tool outcome. Does NOT query runtime capability as source validity and
// does NOT require Reference Executor capability for success.
[[nodiscard]] DualJToolReport checkDualJFile(const std::string &path);

// "Can the selected entry be executed by the current engine, and if so
// execute it." -- load, analyze, prepareReferenceProgram, readiness
// against the ReferenceEngineCapabilityAuthority, then executeReferenceProgram
// (the ONE reference executor). Source validity and execution capability
// remain distinct: semantically valid source whose reachable callables are
// runtime-unsupported reports NotExecutableByReferenceEngine, never a
// language diagnostic.
//
// executionTimeUnit is the CLI `etu=<unit>` DISPLAY override: it selects
// the execution-time line unit only (Auto = the adaptive default). It
// never reaches the executor, the analysis, or the .duj program; the
// measurement boundary around executeReferenceProgram is unchanged.
[[nodiscard]] DualJToolReport
runDualJFile(const std::string &path,
             ExecutionTimeUnit executionTimeUnit);

// Adaptive default (the historical single-argument form): equivalent to
// runDualJFile(path, ExecutionTimeUnit::Auto).
[[nodiscard]] inline DualJToolReport runDualJFile(const std::string &path) {
  return runDualJFile(path, ExecutionTimeUnit::Auto);
}

} // namespace dualj::tool

#endif // DUALJ_TOOL_DUALJTOOLDRIVER_H
