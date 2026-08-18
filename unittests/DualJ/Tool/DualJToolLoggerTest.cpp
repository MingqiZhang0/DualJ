#include "DualJ/Tool/DualJToolLogger.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include <unistd.h>

// DualJ 0.0.1 '-log' tool logger certificates. Deterministic parts only:
// default log path derivation, resolved path presentation, ISO-8601
// timestamp shape, and the appended-entry layout (a real temp file is
// written, read back, and removed). No wall-clock values are asserted.

namespace {

using dualj::tool::DualJToolLogSession;

std::size_t assertionCount = 0;
std::size_t failureCount = 0;

[[nodiscard]] bool expect(bool condition, const char *what) {
  ++assertionCount;
  if (!condition) {
    ++failureCount;
    std::cerr << "failed tool-logger assertion: " << what << "\n";
  }
  return condition;
}

[[nodiscard]] std::string readFile(const std::string &path) {
  std::ifstream input(path, std::ios::binary);
  std::ostringstream buffer;
  buffer << input.rdbuf();
  return buffer.str();
}

} // namespace

int main() {
  bool ok = true;

  // ---- derivedLogPath ----
  ok &= expect(DualJToolLogSession::derivedLogPath("first.duj") ==
                   "first.log",
               "first.duj -> first.log");
  ok &= expect(DualJToolLogSession::derivedLogPath("examples/first.duj") ==
                   "examples/first.log",
               "examples/first.duj -> examples/first.log");
  ok &= expect(
      DualJToolLogSession::derivedLogPath("tests/foo/bar.duj") ==
          "tests/foo/bar.log",
      "tests/foo/bar.duj -> tests/foo/bar.log");
  ok &= expect(DualJToolLogSession::derivedLogPath("x.duj.duj") ==
                   "x.duj.log",
               "final .duj replaced");
  ok &= expect(DualJToolLogSession::derivedLogPath("noext") == "noext.log",
               "no-extension source appends .log");

  // ---- presentPath (HOME substitution is presentation only) ----
  const char *home = std::getenv("HOME");
  if (home != nullptr && home[0] != '\0') {
    const std::string homePrefix{home};
    ok &= expect(DualJToolLogSession::presentPath(homePrefix + "/a/b.log") ==
                     "~/a/b.log",
                 "HOME prefix displayed as ~");
    ok &= expect(DualJToolLogSession::presentPath(homePrefix) == "~",
                 "HOME itself displayed as ~");
  }
  ok &= expect(
      DualJToolLogSession::presentPath("/tmp") == "/tmp",
      "non-HOME absolute path is normalized, not substituted");

  // ---- formatTimestampNow shape: YYYY-MM-DDTHH:MM:SS+HH:MM ----
  const std::string timestamp = DualJToolLogSession::formatTimestampNow();
  const auto digit = [](char c) { return c >= '0' && c <= '9'; };
  ok &= expect(timestamp.size() == 25, "timestamp length 25");
  ok &= expect(timestamp[4] == '-' && timestamp[7] == '-',
               "date separators");
  ok &= expect(timestamp[10] == 'T', "T separator");
  ok &= expect(timestamp[13] == ':' && timestamp[16] == ':',
               "time separators");
  ok &= expect(timestamp[19] == '+' || timestamp[19] == '-',
               "offset sign");
  ok &= expect(timestamp[22] == ':', "offset separator");
  bool digitsOk = true;
  for (const std::size_t position :
       {0u, 1u, 2u, 3u, 5u, 6u, 8u, 9u, 11u, 12u, 14u, 15u, 17u, 18u,
        20u, 21u, 23u, 24u})
    digitsOk &= digit(timestamp[position]);
  ok &= expect(digitsOk, "timestamp digits in every numeric position");

  // ---- appendEntry layout + append behavior over a real temp file ----
  const auto tempPath =
      std::filesystem::temp_directory_path() /
      (std::string{"dualj_tool_logger_test_"} +
       std::to_string(::getpid()) + ".log");
  std::filesystem::remove(tempPath);
  {
    DualJToolLogSession session{"dualj 0.0.1", "run", "a.duj", "/work",
                                "ms", tempPath.string()};
    ok &= expect(session.open(), "open temp log");
    ok &= expect(session.appendEntry(0, "Normal", "1.234 ms",
                                     "hello out\n", ""),
                 "first entry written");
    ok &= expect(session.appendEntry(3, "N/A", "N/A", "",
                                     "boom err\n"),
                 "second entry appended");
    ok &= expect(session.close(), "clean close");
  }
  const std::string content = readFile(tempPath.string());
  ok &= expect(content.find("DualJ Tool Log") != std::string::npos,
               "entry header present");
  ok &= expect(content.find("version: dualj 0.0.1") != std::string::npos,
               "version recorded");
  ok &= expect(content.find("mode: run") != std::string::npos,
               "mode recorded");
  ok &= expect(content.find("source: a.duj") != std::string::npos,
               "source recorded");
  ok &= expect(content.find("working_directory: /work") !=
                   std::string::npos,
               "cwd recorded");
  ok &= expect(content.find("etu: ms") != std::string::npos, "etu recorded");
  ok &= expect(content.find("hello out\n") != std::string::npos,
               "stdout captured");
  ok &= expect(content.find("<empty>\n") != std::string::npos,
               "empty stream marker");
  ok &= expect(content.find("exit_code: 0\n") != std::string::npos,
               "first exit code");
  ok &= expect(content.find("execution_status: Normal\n") !=
                   std::string::npos,
               "first status");
  ok &= expect(content.find("execution_time: 1.234 ms\n") !=
                   std::string::npos,
               "first time");
  ok &= expect(content.find("exit_code: 3\n") != std::string::npos,
               "second exit code");
  ok &= expect(content.find("boom err\n") != std::string::npos,
               "stderr captured");
  // Two complete entries: append, never truncate.
  std::size_t entries = 0;
  for (std::size_t at = content.find("DualJ Tool Log");
       at != std::string::npos; at = content.find("DualJ Tool Log", at + 1))
    ++entries;
  ok &= expect(entries == 2, "two entries appended");
  std::filesystem::remove(tempPath);

  // ---- open failure: missing parent directory must fail, never create
  // ----
  {
    DualJToolLogSession session{"dualj 0.0.1", "run", "a.duj", "/work",
                                "auto",
                                (tempPath.parent_path() /
                                 "missing-parent-dir-xyz" / "out.log")
                                    .string()};
    ok &= expect(!session.open(), "missing parent dir fails open");
  }

  if (ok && failureCount == 0) {
    std::cout << "DUALJ_TOOL_LOGGER_TESTS_PASS assertions=" << assertionCount
              << "\n";
    return 0;
  }
  std::cout << "DUALJ_TOOL_LOGGER_TESTS_FAIL assertions=" << assertionCount
            << " failures=" << failureCount << "\n";
  return 1;
}
