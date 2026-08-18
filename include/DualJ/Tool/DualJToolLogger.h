#ifndef DUALJ_TOOL_DUALJTOOLLOGGER_H
#define DUALJ_TOOL_DUALJTOOLLOGGER_H

#include <cstdio>
#include <string>

namespace dualj::tool {

// ---------------------------------------------------------------------------
// 'dualj -log' local tool logging (0.0.1). ONE logging session owns:
//
//   metadata (version / timestamp / mode / source / cwd / etu)
//   the STDOUT / STDERR capture produced by the caller
//   the RESULT block (exit_code / execution_status / execution_time)
//   append-open, flush, close
//
// The session is PURE TOOL LAYER: it re-infers no semantics, remaps no
// exit code, and knows nothing about the Reference Executor, the .duj
// language, or the timer. The caller supplies every fact; the session
// only records them. Existing log files are APPENDED, never truncated.
// No directory is ever created (fail closed: the caller reports exit 10
// and does not run the DualJ operation when the log cannot be opened).
//
// Security: only the caller-supplied facts and captured output are
// written. No environment variables, tokens, machine inventory, or
// source-file contents are logged.
// ---------------------------------------------------------------------------
class DualJToolLogSession {
public:
  DualJToolLogSession(std::string version, std::string mode,
                      std::string source, std::string workingDirectory,
                      std::string etu, std::string logPath);

  DualJToolLogSession(const DualJToolLogSession &) = delete;
  DualJToolLogSession &operator=(const DualJToolLogSession &) = delete;

  ~DualJToolLogSession();

  // Opens the log path in APPEND mode. False: the log file could not be
  // created/opened - the caller must fail closed (exit 10) BEFORE running
  // the DualJ operation. Does not create parent directories.
  [[nodiscard]] bool open();

  // Appends ONE complete log entry and flushes. False on any write/flush
  // failure: the caller must report exit 10 and print no save
  // confirmation.
  [[nodiscard]] bool appendEntry(int exitCode,
                                 const std::string &executionStatus,
                                 const std::string &executionTime,
                                 const std::string &stdoutText,
                                 const std::string &stderrText);

  // Final flush + close. False on any late flush/close failure: the
  // caller must report exit 10 (the log request itself failed).
  [[nodiscard]] bool close();

  // Default log path: replace the FINAL ".duj" extension of the source
  // path with ".log" (a source without ".duj" appends ".log"). The log
  // lives beside the source; no directory creation, no git-root/project
  // discovery.
  [[nodiscard]] static std::string
  derivedLogPath(const std::string &source);

  // Current LOCAL system time in unambiguous ISO-8601 form with a numeric
  // UTC offset, e.g. "2026-08-16T17:51:00+08:00". Seconds resolution;
  // never locale-dependent.
  [[nodiscard]] static std::string formatTimestampNow();

  // Resolved presentation of a log path: absolute + lexically normalized;
  // a HOME prefix is DISPLAYED as "~". The real filesystem path is never
  // changed.
  [[nodiscard]] static std::string presentPath(const std::string &path);

  [[nodiscard]] const std::string &path() const { return path_; }

private:
  std::string version_;
  std::string mode_;
  std::string source_;
  std::string workingDirectory_;
  std::string etu_;
  std::string path_;
  std::FILE *file_ = nullptr;
};

} // namespace dualj::tool

#endif // DUALJ_TOOL_DUALJTOOLLOGGER_H
