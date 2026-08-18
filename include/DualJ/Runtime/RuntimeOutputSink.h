#ifndef DUALJ_RUNTIME_RUNTIMEOUTPUTSINK_H
#define DUALJ_RUNTIME_RUNTIMEOUTPUTSINK_H

#include <cstdint>
#include <string_view>

namespace dualj::runtime {

// ---------------------------------------------------------------------------
// The generic host stdout primitive of the Reference Runtime (0.0.1
// program-stdout).
//
// A RuntimeOutputSink writes already-prepared values to the host's
// standard output: one Int64 as a newline-terminated decimal line, or
// exact UTF-8 bytes (length-aware: pointer + length, never NUL-terminated
// assumptions) followed by one final newline. It knows nothing about
// DualJ source, callables, AST, filenames, editor/application semantics,
// formatting policies, or the tool layer; the host embedding supplies the
// concrete sink. Source-level meaning (println_int / println recognition
// and their canonical contracts) lives in the Source layer; the runtime
// executes a host-bound callable by invoking the sink through this
// interface. This is the ONLY host-capability boundary program stdout
// crosses.
// ---------------------------------------------------------------------------
class RuntimeOutputSink {
public:
  virtual ~RuntimeOutputSink() = default;

  virtual void writeInt64(std::int64_t value) = 0;

  // Writes the exact decoded UTF-8 bytes, then ONE newline. The sink
  // never re-interprets escapes; the literal pipeline already decoded
  // them.
  virtual void writeUtf8Line(std::string_view bytes) = 0;
};

} // namespace dualj::runtime

#endif // DUALJ_RUNTIME_RUNTIMEOUTPUTSINK_H
