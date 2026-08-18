#include "DualJ/Tool/LoadedSourceFile.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>

namespace dualj::tool {

namespace {

// Tool policy bound: a source unit larger than this is refused up front
// (clean load failure, never a huge allocation). 1 GiB is far beyond any
// real .duj unit and keeps the loader deterministic on hostile inputs.
constexpr std::uintmax_t kMaximumSourceBytes = 1u << 30;

[[nodiscard]] SourceFileLoadError makeLoadError(std::string path,
                                                SourceFileLoadFailureKind kind,
                                                std::string reason) {
  SourceFileLoadError error;
  error.kind = kind;
  error.message = std::move(reason);
  return error;
}

} // namespace

SourceFileLoadResult loadDualJSourceFile(const std::string &path) {
  SourceFileLoadResult result;

  // Classify the path WITHOUT opening first: std::filesystem gives
  // deterministic answers for missing files, directories, and other
  // non-regular entries, where stream seek/tell semantics vary by
  // platform (a directory can even report an end position).
  std::error_code statusError;
  const auto fileStatus = std::filesystem::status(path, statusError);
  if (statusError) {
    const bool notFound =
        statusError == std::errc::no_such_file_or_directory;
    result.error = makeLoadError(
        path, notFound ? SourceFileLoadFailureKind::NotFound
                       : SourceFileLoadFailureKind::Unreadable,
        notFound ? "no such file: " + path
                 : "cannot stat \"" + path + "\": " +
                       statusError.message());
    return result;
  }
  if (!std::filesystem::is_regular_file(fileStatus)) {
    result.error = makeLoadError(path, SourceFileLoadFailureKind::NotRegularFile,
                                 "not a regular file: " + path);
    return result;
  }
  std::error_code sizeError;
  const auto size = std::filesystem::file_size(path, sizeError);
  if (sizeError) {
    result.error = makeLoadError(path, SourceFileLoadFailureKind::Unreadable,
                                 "cannot determine size of \"" + path +
                                     "\": " + sizeError.message());
    return result;
  }
  if (size > kMaximumSourceBytes) {
    result.error = makeLoadError(
        path, SourceFileLoadFailureKind::Unreadable,
        "source file too large: " + path);
    return result;
  }

  // Read the exact bytes in one pass. No text-mode translation, no
  // newline rewriting, no BOM handling: the source buffer is the file's
  // bytes, and the parser's existing byte-level assumptions are
  // respected verbatim.
  LoadedSourceFile file;
  file.path = path;
  file.text.resize(static_cast<std::size_t>(size));
  if (!file.text.empty()) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
      result.error = makeLoadError(path, SourceFileLoadFailureKind::Unreadable,
                                   "cannot open \"" + path + "\"");
      return result;
    }
    input.read(file.text.data(),
               static_cast<std::streamsize>(file.text.size()));
    if (!input && !input.eof()) {
      result.error = makeLoadError(path, SourceFileLoadFailureKind::Unreadable,
                                   "read failed for \"" + path + "\"");
      return result;
    }
    const auto got = static_cast<std::uintmax_t>(input.gcount());
    if (got != size) {
      // File shrank or grew between stat and read: retry once from a
      // consistent snapshot is overkill for a tool input; report the
      // honest read error instead of fabricating bytes.
      result.error = makeLoadError(path, SourceFileLoadFailureKind::Unreadable,
                                   "file changed while reading: " + path);
      return result;
    }
  }
  result.file = std::move(file);
  return result;
}

} // namespace dualj::tool
