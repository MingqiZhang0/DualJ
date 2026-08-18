#include "DualJ/Tool/DualJToolLogger.h"

#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <string_view>
#include <utility>

namespace dualj::tool {

namespace {

// The fixed entry separator lines. Exact separator shape is presentation,
// not a language contract.
constexpr std::string_view kEntrySeparator =
    "============================================================\n";
constexpr std::string_view kSectionSeparator =
    "------------------------------------------------------------\n";

[[nodiscard]] bool endsWith(std::string_view text, std::string_view suffix) {
  return text.size() >= suffix.size() &&
         text.substr(text.size() - suffix.size()) == suffix;
}

// Writes one captured section: the section header, then the exact
// captured bytes, then an empty marker line when nothing was captured.
[[nodiscard]] bool writeSection(std::FILE *file, std::string_view header,
                                std::string_view text) {
  if (std::fputs(std::string(header).c_str(), file) == EOF)
    return false;
  if (text.empty()) {
    if (std::fputs("<empty>\n", file) == EOF)
      return false;
    return true;
  }
  if (std::fwrite(text.data(), 1, text.size(), file) != text.size())
    return false;
  if (!endsWith(text, "\n"))
    if (std::fputc('\n', file) == EOF)
      return false;
  return true;
}

} // namespace

DualJToolLogSession::DualJToolLogSession(std::string version,
                                         std::string mode,
                                         std::string source,
                                         std::string workingDirectory,
                                         std::string etu, std::string logPath)
    : version_(std::move(version)), mode_(std::move(mode)),
      source_(std::move(source)),
      workingDirectory_(std::move(workingDirectory)), etu_(std::move(etu)),
      path_(std::move(logPath)) {}

DualJToolLogSession::~DualJToolLogSession() {
  if (file_ != nullptr)
    std::fclose(file_);
}

bool DualJToolLogSession::open() {
  file_ = std::fopen(path_.c_str(), "a");
  return file_ != nullptr;
}

bool DualJToolLogSession::appendEntry(int exitCode,
                                      const std::string &executionStatus,
                                      const std::string &executionTime,
                                      const std::string &stdoutText,
                                      const std::string &stderrText) {
  if (file_ == nullptr)
    return false;
  const auto write = [this](const std::string &text) {
    return std::fwrite(text.data(), 1, text.size(), file_) == text.size();
  };
  if (!write(std::string(kEntrySeparator)))
    return false;
  if (!write("DualJ Tool Log\n"))
    return false;
  if (!write(std::string(kEntrySeparator)))
    return false;
  if (!write("\n"))
    return false;
  if (!write("version: " + version_ + "\n"))
    return false;
  if (!write("timestamp: " + formatTimestampNow() + "\n"))
    return false;
  if (!write("mode: " + mode_ + "\n"))
    return false;
  if (!write("source: " + source_ + "\n"))
    return false;
  if (!write("working_directory: " + workingDirectory_ + "\n"))
    return false;
  if (!write("etu: " + etu_ + "\n"))
    return false;
  if (!write("\n"))
    return false;
  if (!write(std::string(kSectionSeparator)))
    return false;
  if (!write("STDOUT\n"))
    return false;
  if (!write(std::string(kSectionSeparator)))
    return false;
  if (!write("\n"))
    return false;
  if (!writeSection(file_, "", stdoutText))
    return false;
  if (!write("\n"))
    return false;
  if (!write(std::string(kSectionSeparator)))
    return false;
  if (!write("STDERR\n"))
    return false;
  if (!write(std::string(kSectionSeparator)))
    return false;
  if (!write("\n"))
    return false;
  if (!writeSection(file_, "", stderrText))
    return false;
  if (!write("\n"))
    return false;
  if (!write(std::string(kSectionSeparator)))
    return false;
  if (!write("RESULT\n"))
    return false;
  if (!write(std::string(kSectionSeparator)))
    return false;
  if (!write("\n"))
    return false;
  if (!write("exit_code: " + std::to_string(exitCode) + "\n"))
    return false;
  if (!write("execution_status: " + executionStatus + "\n"))
    return false;
  if (!write("execution_time: " + executionTime + "\n"))
    return false;
  if (!write("\n"))
    return false;
  if (!write(std::string(kEntrySeparator)))
    return false;
  return std::fflush(file_) == 0;
}

bool DualJToolLogSession::close() {
  if (file_ == nullptr)
    return false;
  const bool ok = std::fclose(file_) == 0;
  file_ = nullptr;
  return ok;
}

std::string DualJToolLogSession::derivedLogPath(const std::string &source) {
  constexpr std::string_view kDujExtension = ".duj";
  if (endsWith(source, kDujExtension))
    return source.substr(0, source.size() - kDujExtension.size()) + ".log";
  return source + ".log";
}

std::string DualJToolLogSession::formatTimestampNow() {
  const std::time_t now = std::time(nullptr);
  std::tm local{};
  ::localtime_r(&now, &local);
  // Numeric UTC offset from the local broken-down time (glibc exposes the
  // offset directly; the same value is derivable from mktime/gmtime on
  // other POSIX platforms).
  long offsetSeconds = local.tm_gmtoff;
  const char sign = offsetSeconds < 0 ? '-' : '+';
  if (offsetSeconds < 0)
    offsetSeconds = -offsetSeconds;
  const long offsetHours = offsetSeconds / 3600;
  const long offsetMinutes = (offsetSeconds % 3600) / 60;
  std::ostringstream out;
  out << std::put_time(&local, "%Y-%m-%dT%H:%M:%S") << sign << std::setw(2)
      << std::setfill('0') << offsetHours << ':' << std::setw(2)
      << offsetMinutes;
  return out.str();
}

std::string DualJToolLogSession::presentPath(const std::string &path) {
  std::error_code error;
  auto resolved = std::filesystem::absolute(path, error).lexically_normal();
  std::string text = resolved.string();
  const char *home = std::getenv("HOME");
  if (home != nullptr && home[0] != '\0') {
    const std::string homePrefix{home};
    if (text == homePrefix)
      return "~";
    if (text.size() > homePrefix.size() &&
        text.compare(0, homePrefix.size(), homePrefix) == 0 &&
        text[homePrefix.size()] == '/') {
      text = "~" + text.substr(homePrefix.size());
    }
  }
  return text;
}

} // namespace dualj::tool
