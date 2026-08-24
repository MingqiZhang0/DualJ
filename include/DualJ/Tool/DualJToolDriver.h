#ifndef DUALJ_TOOL_DUALJTOOLDRIVER_H
#define DUALJ_TOOL_DUALJTOOLDRIVER_H

#include <string>
#include <string_view>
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
  // `dualj create` file-creation failure (exit 11): the destination
  // already exists or cannot be created. Never a language/source/engine
  // outcome; existing files are never overwritten.
  FileCreateFailure,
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
// the optional same-line execution-time and total-run-time report (stdout,
// after status), present exactly when the Reference Executor was actually
// invoked - regardless of its outcome. Language observable I/O and tool
// status rendering stay separate: the driver never claims the .duj program
// printed anything, and the timing line is host instrumentation the program
// cannot observe.
struct DualJToolReport {
  DualJToolOutcomeKind kind = DualJToolOutcomeKind::Normal;
  std::string status;
  std::vector<std::string> diagnostics;
  std::string timing;
  // Structured result facts for '-log' tool logging (added for the
  // logging closeout). `executionTime` retains only the executor interval
  // for the RESULT summary; `timing` also includes the total run-pipeline
  // interval. executionStatus is the outcome name of an actually-executed
  // run (empty = execution never started, e.g. check or pre-execution
  // failure).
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
// only the execution-time field's unit (Auto = the adaptive default). The
// total-run-time field always uses the established adaptive format. The
// override never reaches the executor, the analysis, or the .duj program;
// the measurement boundary around executeReferenceProgram is unchanged.
[[nodiscard]] DualJToolReport
runDualJFile(const std::string &path,
             ExecutionTimeUnit executionTimeUnit);

// Adaptive default (the historical single-argument form): equivalent to
// runDualJFile(path, ExecutionTimeUnit::Auto).
[[nodiscard]] inline DualJToolReport runDualJFile(const std::string &path) {
  return runDualJFile(path, ExecutionTimeUnit::Auto);
}

// The ONE canonical default-main template written by `dualj create -d`.
// Source text is tool data: the compiler defines its semantics, the CLI
// only writes these exact bytes. Its validity is proven by regression
// tests through the ordinary `dualj check` path, never re-derived here.
inline constexpr std::string_view kDualJDefaultMainSource =
    "function main() -> Unit\n"
    "    ()\n"
    "end\n";

// "Create a NEW DualJ source file." Strictly create-only: an existing
// destination (of any kind) is rejected with FileCreateFailure and never
// truncated. withDefaultMain selects kDualJDefaultMainSource over the
// empty file. The .duj extension rule is CLI grammar (enforced by the
// command-line parser); this function creates exactly the path given.
[[nodiscard]] DualJToolReport
createDualJSourceFile(const std::string &path, bool withDefaultMain);

} // namespace dualj::tool

#endif // DUALJ_TOOL_DUALJTOOLDRIVER_H
