#include "DualJ/Tool/DualJToolDriver.h"
#include "DualJ/Tool/DualJToolLogger.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <optional>
#include <sstream>
#include <streambuf>
#include <string>
#include <string_view>
#include <system_error>

namespace {

// The canonical version-number authority. `dualj --version` prints the
// three-line version block: this number, the fixed development-release
// notice, and the fixed release-metadata line (never a dynamic date).
constexpr std::string_view kToolVersion = "0.0.2";
constexpr std::string_view kDevelopmentReleaseNotice =
    "Internal development release. Features, behavior, and interfaces "
    "are subject to change.";
constexpr std::string_view kReleaseMetadataLine =
    "2026.08.18  Mingqi Zhang";

void printWelcome(std::ostream &out) {
  out << "Welcome to DualJ.\n\n"
      << "DualJ is an experimental programming language for scientific and "
         "systems programming,\n"
      << "with explicit semantics, safe data and memory handling, and "
         "controllable high-performance execution.\n\n"
      << "Program semantics and execution policy are kept separate: policy "
         "may change how a program runs,\n"
      << "but not what the program means.\n\n"
      << "Run 'dualj --help' to see available commands.\n";
}

// One help row: a two-space indent, the left item padded to a shared width,
// then the description. All aligned help columns are produced here so no row
// carries hand-counted spaces.
constexpr std::size_t kHelpIndentWidth = 2;
constexpr std::size_t kHelpColumnGapWidth = 2;

void printHelpRow(std::ostream &out, std::string_view item,
                  std::string_view description, std::size_t itemWidth) {
  out << std::string(kHelpIndentWidth, ' ') << std::left
      << std::setw(static_cast<int>(itemWidth)) << item << description << '\n';
}

struct HelpRow {
  std::string_view item;
  std::string_view description;
};

void printHelpRows(std::ostream &out, const HelpRow *rows, std::size_t count) {
  std::size_t itemWidth = 0;
  for (std::size_t i = 0; i < count; ++i)
    itemWidth = std::max(itemWidth, rows[i].item.size());
  itemWidth += kHelpColumnGapWidth;
  for (std::size_t i = 0; i < count; ++i)
    printHelpRow(out, rows[i].item, rows[i].description, itemWidth);
}

void printHelp(std::ostream &out) {
  out << "dualj - the DualJ source toolchain\n\n"
      << "USAGE:\n";
  // The description column is aligned: printHelpRows pads every command to
  // the longest command plus a fixed gap.
  constexpr HelpRow kUsageRows[] = {
      {"dualj check <file.duj>", "analyze a source file for semantic validity"},
      {"dualj run <file.duj>", "execute main() with the reference engine"},
      {"dualj etu=<unit> run <file.duj>",
       "execute with a fixed execution-time display unit"},
      {"dualj create <file.duj>", "create a new empty DualJ source file"},
      {"dualj create -d <file.duj>",
       "create a source file with the default main function"},
      {"dualj c [-d] <file.duj>", "alias of dualj create"},
      {"dualj --help", "show this help"},
      {"dualj --where", "print the path of the running DualJ executable"},
      {"dualj --version", "show the tool version"},
  };
  printHelpRows(out, kUsageRows, std::size(kUsageRows));
  out << '\n'
      // The etu option is presentation only: it selects the display unit
      // of the execution-time line, never the measurement itself.
      << "EXECUTION TIME UNIT:\n";
  constexpr HelpRow kExecutionTimeUnitRows[] = {
      {"auto", "adaptive unit selection (default)"},
      {"ns", "nanoseconds"},
      {"us", "microseconds (displayed as \xCE\xBCs)"},
      {"ms", "milliseconds"},
      {"s", "seconds"},
  };
  printHelpRows(out, kExecutionTimeUnitRows,
                std::size(kExecutionTimeUnitRows));
  out << '\n'
      // -log local tool logging: one appended entry per invocation.
      << "LOGGING:\n"
      << "  dualj -log run <file.duj> [<log-file>]\n"
      << "  dualj -log etu=<unit> run <file.duj> [<log-file>]\n"
      << "  dualj -log check <file.duj> [<log-file>]\n"
      << "  dualj -log etu=<unit> check <file.duj> [<log-file>]\n"
      << "  default log: <source.duj> -> <source.log> (beside the source)\n"
      << "  existing log files are appended\n"
      << "  custom log file follows the source argument\n"
      << "  failed DualJ operations are recorded in the log\n\n"
      // Human-readable exit-code descriptions. The NUMBERS are frozen
      // (0/1/2/3/4/5/6/7/8/9/10/11); these strings are
      // presentation only and never select or remap any code.
      << "EXIT CODES:\n";
  constexpr std::string_view kExitCodeDescriptions[] = {
      "success",
      "tool informational query failed",
      "invalid command-line usage",
      "source file could not be loaded",
      "source is not valid DualJ",
      "valid DualJ, but unsupported by the reference engine",
      "reference engine internal fault",
      "execution resource limit exceeded",
      "execution cancelled by the host",
      "semantic analysis unavailable",
      "log file could not be created or written",
      "source file could not be created",
  };
  // Exit-code numbers are right-aligned in a fixed two-digit field so the
  // single-digit and two-digit descriptions start in the same column.
  constexpr int kExitCodeFieldWidth = 2;
  for (std::size_t code = 0; code < std::size(kExitCodeDescriptions); ++code)
    out << std::string(kHelpIndentWidth, ' ') << std::right
        << std::setw(kExitCodeFieldWidth) << code
        << std::string(kHelpColumnGapWidth, ' ') << kExitCodeDescriptions[code]
        << '\n';
}

enum class Command : std::uint8_t { Check, Run };

// Resolves the executable that owns the current process, independently of
// argv[0], PATH, and the working directory. Keep the platform boundary here so
// future native implementations do not affect CLI parsing.
[[nodiscard]] std::optional<std::filesystem::path>
currentExecutablePath(std::error_code &error) {
#if defined(__linux__)
  auto path = std::filesystem::canonical("/proc/self/exe", error);
  if (error)
    return std::nullopt;
  return path;
#else
  error = std::make_error_code(std::errc::function_not_supported);
  return std::nullopt;
#endif
}

// CLI `etu=<unit>` spelling -> display-unit request. Strict: only the
// five documented ASCII spellings exist; anything else is invalid
// command-line usage (exit 2), never a silent fallback to auto.
[[nodiscard]] std::optional<dualj::tool::ExecutionTimeUnit>
parseExecutionTimeUnit(std::string_view spelling, std::ostream &error) {
  using dualj::tool::ExecutionTimeUnit;
  if (spelling == "auto")
    return ExecutionTimeUnit::Auto;
  if (spelling == "ns")
    return ExecutionTimeUnit::Nanoseconds;
  if (spelling == "us")
    return ExecutionTimeUnit::Microseconds;
  if (spelling == "ms")
    return ExecutionTimeUnit::Milliseconds;
  if (spelling == "s")
    return ExecutionTimeUnit::Seconds;
  error << "dualj: unknown execution time unit \"" << spelling
        << "\" (expected: auto, ns, us, ms, s)\n";
  return std::nullopt;
}

// Tee-style capture for the -log session: every byte written to the
// terminal stream is also copied into the capture sink. The terminal
// keeps its normal behavior; the log records the exact captured bytes
// (stdout and stderr separately). Used only by the logged invocation.
class TeeStreamBuf : public std::streambuf {
public:
  TeeStreamBuf(std::streambuf *terminal, std::streambuf *capture)
      : terminal_(terminal), capture_(capture) {}

protected:
  int_type overflow(int_type ch) override {
    if (ch != traits_type::eof()) {
      const char byte = traits_type::to_char_type(ch);
      terminal_->sputc(byte);
      capture_->sputc(byte);
    }
    return ch;
  }

  std::streamsize xsputn(const char *text, std::streamsize count) override {
    terminal_->sputn(text, count);
    capture_->sputn(text, count);
    return count;
  }

  int sync() override {
    terminal_->pubsync();
    capture_->pubsync();
    return 0;
  }

private:
  std::streambuf *terminal_;
  std::streambuf *capture_;
};

// Runs one logged check/run invocation. Order (frozen by the closeout):
//   open the log APPEND (fail closed, exit 10, BEFORE the DualJ
//   operation) -> run/check with tee capture -> print the normal report
//   lines (captured) -> restore streams -> append + flush + close the
//   entry -> print the save confirmation ONLY for a successful DualJ
//   operation with a successful log write (the confirmation is printed
//   after the capture and is therefore never part of the entry).
[[nodiscard]] int
runLogged(Command selected,
          dualj::tool::ExecutionTimeUnit executionTimeUnit,
          const std::string &etuSpelling, const std::string &source,
          const std::string &logPath) {
  using dualj::tool::DualJToolLogSession;
  using dualj::tool::DualJToolOutcomeKind;
  const auto mode =
      std::string{selected == Command::Check ? "check" : "run"};
  const auto version =
      std::string("dualj ") + std::string(kToolVersion);

  DualJToolLogSession session{version,
                              mode,
                              source,
                              std::filesystem::current_path().string(),
                              etuSpelling,
                              logPath};
  if (!session.open()) {
    std::cerr << "dualj: log file could not be created or written: "
              << session.path() << "\n";
    return dualJExitCode(DualJToolOutcomeKind::LogFileFailure);
  }

  std::ostringstream capturedStdout;
  std::ostringstream capturedStderr;
  std::streambuf *const originalStdout = std::cout.rdbuf();
  std::streambuf *const originalStderr = std::cerr.rdbuf();
  TeeStreamBuf stdoutTee{originalStdout, capturedStdout.rdbuf()};
  TeeStreamBuf stderrTee{originalStderr, capturedStderr.rdbuf()};
  std::cout.rdbuf(&stdoutTee);
  std::cerr.rdbuf(&stderrTee);

  const auto report =
      selected == Command::Check
          ? dualj::tool::checkDualJFile(source)
          : dualj::tool::runDualJFile(source, executionTimeUnit);

  if (!report.status.empty())
    std::cout << report.status << "\n";
  if (!report.timing.empty())
    std::cout << report.timing << "\n";
  for (const auto &line : report.diagnostics)
    std::cerr << line << "\n";

  std::cout.rdbuf(originalStdout);
  std::cerr.rdbuf(originalStderr);

  const int exitCode = dualJExitCode(report.kind);
  const bool entryWritten = session.appendEntry(
      exitCode,
      report.executionStatus.empty() ? "N/A" : report.executionStatus,
      report.executionTime.empty() ? "N/A" : report.executionTime,
      capturedStdout.str(), capturedStderr.str());
  const bool closedCleanly = session.close();
  if (!entryWritten || !closedCleanly) {
    std::cerr << "dualj: log file could not be created or written: "
              << session.path() << "\n";
    return dualJExitCode(DualJToolOutcomeKind::LogFileFailure);
  }

  if (report.kind == DualJToolOutcomeKind::Normal) {
    const std::string basename =
        std::filesystem::path(logPath).filename().string();
    std::cout << "log file " << basename << " saved to "
              << DualJToolLogSession::presentPath(logPath) << "\n";
  }
  return exitCode;
}

int run(int argc, char **argv) {
  using dualj::tool::ExecutionTimeUnit;
  const auto usageError =
      dualJExitCode(dualj::tool::DualJToolOutcomeKind::UsageError);
  if (argc <= 1) {
    printWelcome(std::cout);
    return 0;
  }
  const std::string_view command = argv[1];
  if (command == "--where") {
    if (argc != 2) {
      std::cerr << "dualj: --where does not accept arguments\n";
      return usageError;
    }
    std::error_code error;
    const auto executable = currentExecutablePath(error);
    if (!executable.has_value()) {
      std::cerr << "dualj: unable to resolve the running executable path: "
                << error.message() << "\n";
      return 1;
    }
    std::cout << executable->string() << "\n";
    return 0;
  }
  for (int index = 2; index < argc; ++index) {
    if (std::string_view(argv[index]) == "--where") {
      std::cerr << "dualj: --where is only valid as: dualj --where\n";
      return usageError;
    }
  }
  if (command == "--help" || command == "-h") {
    if (argc != 2) {
      std::cerr << "dualj: " << command << " does not accept arguments\n";
      return usageError;
    }
    printHelp(std::cout);
    return 0;
  }
  if (command == "--version") {
    if (argc != 2) {
      std::cerr << "dualj: --version does not accept arguments\n";
      return usageError;
    }
    std::cout << "dualj " << kToolVersion << "\n"
              << kDevelopmentReleaseNotice << "\n"
              << kReleaseMetadataLine << "\n";
    return 0;
  }
  if (command == "-log") {
    // -log grammar (0.0.1), exact prefix order:
    //   dualj -log [etu=<unit>] run   <source> [<log-file>]
    //   dualj -log [etu=<unit>] check <source> [<log-file>]
    // Narrow logging exception: etu=<unit> check is legal HERE (check
    // still never times anything; the log records the requested etu and
    // N/A for execution_status/execution_time).
    int index = 2;
    ExecutionTimeUnit executionTimeUnit = ExecutionTimeUnit::Auto;
    std::string etuSpelling = "auto";
    if (index < argc &&
        std::string_view(argv[index]).starts_with("etu=")) {
      const std::string_view spelling = std::string_view(argv[index]);
      const auto unit =
          parseExecutionTimeUnit(spelling.substr(4), std::cerr);
      if (!unit.has_value())
        return usageError;
      executionTimeUnit = *unit;
      etuSpelling = std::string(spelling.substr(4));
      ++index;
    }
    if (index >= argc ||
        (std::string_view(argv[index]) != "run" &&
         std::string_view(argv[index]) != "check")) {
      std::cerr << "dualj: -log usage: dualj -log [etu=<unit>] run|check "
                   "<file.duj> [<log-file>]\n";
      return usageError;
    }
    const Command selected =
        std::string_view(argv[index]) == "check" ? Command::Check
                                                 : Command::Run;
    ++index;
    if (index >= argc) {
      std::cerr << "dualj: -log usage: dualj -log [etu=<unit>] run|check "
                   "<file.duj> [<log-file>]\n";
      return usageError;
    }
    const std::string source = argv[index];
    ++index;
    std::optional<std::string> customLogPath;
    if (index < argc) {
      customLogPath = std::string(argv[index]);
      ++index;
    }
    if (index < argc) {
      std::cerr << "dualj: -log usage: dualj -log [etu=<unit>] run|check "
                   "<file.duj> [<log-file>]\n";
      return usageError;
    }
    const std::string logPath =
        customLogPath.has_value()
            ? *customLogPath
            : dualj::tool::DualJToolLogSession::derivedLogPath(source);
    return runLogged(selected, executionTimeUnit, etuSpelling, source,
                     logPath);
  }
  if (command == "create" || command == "c") {
    // create grammar (0.0.1), exact prefix order; `c` is an exact alias:
    //   dualj create [-d] <file.duj>
    // The -d option (default main template) is valid ONLY immediately
    // after the command, never after the target: `dualj create x.duj -d`
    // is invalid usage (exit 2), not a reordered interpretation.
    // create/c share this ONE implementation path.
    const auto createUsage = [] {
      std::cerr << "dualj: create usage: dualj create [-d] <file.duj>\n";
    };
    int index = 2;
    bool withDefaultMain = false;
    if (index < argc && std::string_view(argv[index]) == "-d") {
      withDefaultMain = true;
      ++index;
    }
    if (index >= argc || index + 1 != argc) {
      createUsage();
      return usageError;
    }
    const std::string target = argv[index];
    // DualJ source destinations only: the target must already carry the
    // .duj extension. No silent rename, no silent append.
    if (!std::string_view(target).ends_with(".duj")) {
      std::cerr << "dualj: create target must be a .duj source file: "
                << target << "\n";
      return usageError;
    }
    const auto report =
        dualj::tool::createDualJSourceFile(target, withDefaultMain);
    if (!report.status.empty())
      std::cout << report.status << "\n";
    for (const auto &line : report.diagnostics)
      std::cerr << line << "\n";
    return dualJExitCode(report.kind);
  }
  Command selected;
  std::string path;
  ExecutionTimeUnit executionTimeUnit = ExecutionTimeUnit::Auto;
  if (command.starts_with("etu=")) {
    // V0 grammar: exactly `dualj etu=<unit> run <file.duj>`. The option
    // exists ONLY for run, exactly once, exactly in argv[1] position.
    // check/--help/--version, duplicates, and every misplaced form are
    // invalid usage (exit 2).
    const auto unit = parseExecutionTimeUnit(command.substr(4), std::cerr);
    if (!unit.has_value())
      return usageError;
    executionTimeUnit = *unit;
    if (argc != 4 || std::string_view(argv[2]) != "run") {
      std::cerr << "dualj: etu=<unit> is only valid as: "
                   "etu=<unit> run <file.duj>\n";
      return usageError;
    }
    selected = Command::Run;
    path = argv[3];
  } else if (command == "check") {
    if (argc != 3) {
      std::cerr << "dualj: check expects exactly one source file "
                   "argument\n";
      return usageError;
    }
    selected = Command::Check;
    path = argv[2];
  } else if (command == "run") {
    if (argc != 3) {
      std::cerr << "dualj: run expects exactly one source file argument\n";
      return usageError;
    }
    selected = Command::Run;
    path = argv[2];
  } else {
    std::cerr << "dualj: unknown command \"" << command << "\"\n";
    return usageError;
  }
  const auto report =
      selected == Command::Check
          ? dualj::tool::checkDualJFile(path)
          : dualj::tool::runDualJFile(path, executionTimeUnit);
  if (!report.status.empty())
    std::cout << report.status << "\n";
  if (!report.timing.empty())
    std::cout << report.timing << "\n";
  for (const auto &line : report.diagnostics)
    std::cerr << line << "\n";
  return dualJExitCode(report.kind);
}

} // namespace

int main(int argc, char **argv) { return run(argc, argv); }
