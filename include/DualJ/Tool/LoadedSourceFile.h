#ifndef DUALJ_TOOL_LOADEDSOURCEFILE_H
#define DUALJ_TOOL_LOADEDSOURCEFILE_H

#include <cstdint>
#include <optional>
#include <string>

namespace dualj::tool {

// Step 241 source file model (smallest coherent single-file abstraction).
// A LoadedSourceFile owns the exact bytes read from disk and the requested
// path. No source-span ontology, no line table, no import system.
// Existing SourceSpan values already carry line/column, so the driver
// combines (LoadedSourceFile.path, SourceSpan) to render path:line:column.
//
// Lifetime rule (Step 241 requirement 31): the owned text buffer must
// outlive every analysis/preparation/execution artifact derived from it.
// The driver keeps the LoadedSourceFile alive in a scope that encloses all
// consumers; no string_view, span, or pointer into text escapes it.

enum class SourceFileLoadFailureKind : std::uint8_t {
  // The path does not name an existing file (open failed with ENOENT).
  NotFound,
  // The path exists but is not a regular readable file (e.g. a directory).
  NotRegularFile,
  // The file exists but could not be read (permissions, I/O error).
  Unreadable,
};

struct SourceFileLoadError {
  SourceFileLoadFailureKind kind;
  std::string message;
};

struct LoadedSourceFile {
  // Path exactly as requested on the command line (never canonicalized,
  // never rewritten). Used verbatim for diagnostic rendering.
  std::string path;
  // Exact file bytes, owned. No normalization, no encoding conversion:
  // the parser's existing byte-level assumptions are respected verbatim.
  std::string text;

  [[nodiscard]] bool empty() const { return text.empty(); }
};

struct SourceFileLoadResult {
  std::optional<LoadedSourceFile> file;
  std::optional<SourceFileLoadError> error;
};

// Reads the real filesystem file at `path` into an owned byte buffer.
// Deterministic: the same bytes on disk always produce the same text.
// Failure kinds are clean and never produce semantic diagnostics.
[[nodiscard]] SourceFileLoadResult loadDualJSourceFile(const std::string &path);

} // namespace dualj::tool

#endif // DUALJ_TOOL_LOADEDSOURCEFILE_H
