#ifndef DUALJ_RUNTIME_RUNTIMEOUTPUTSINK_H
#define DUALJ_RUNTIME_RUNTIMEOUTPUTSINK_H

#include <string_view>

namespace dualj::runtime {

// ---------------------------------------------------------------------------
// The generic host stdout primitive of the Reference Runtime (program
// stdout).
//
// A RuntimeOutputSink writes already-presented UTF-8 bytes (length-aware:
// pointer + length, never NUL-terminated assumptions) to the host's
// standard output. It knows nothing about DualJ source, callables, AST,
// filenames, editor/application semantics, formatting policies, values,
// or classifications; the host embedding supplies the concrete sink.
// Source-level meaning (the print/println intrinsics) lives in the Source
// layer; presentation lives in the ONE Presentation Authority; the
// runtime hands TEXT ONLY through this interface. This is the ONLY
// host-capability boundary program stdout crosses.
//
// Gate B.1: the historical writeInt64 / writeUtf8Line line-oriented
// surface existed solely for the removed println_int / retired
// println(String) host callables and is gone. writeUtf8 is the ONE
// primitive.
// ---------------------------------------------------------------------------
class RuntimeOutputSink {
public:
  virtual ~RuntimeOutputSink() = default;

  // The ONE byte-oriented output primitive. Deliberately stupid: it
  // writes exactly the given bytes and NOTHING else — no newline, no
  // separator, no flushing semantics, no re-interpretation, no
  // formatting. print(x) is writeUtf8(Present(x)); println(x) is
  // writeUtf8(Present(x)) followed by writeUtf8("\n"). The sink never
  // learns which of the two produced a byte sequence.
  virtual void writeUtf8(std::string_view bytes) = 0;
};

} // namespace dualj::runtime

#endif // DUALJ_RUNTIME_RUNTIMEOUTPUTSINK_H
