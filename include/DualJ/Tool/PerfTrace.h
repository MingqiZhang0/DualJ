#ifndef DUALJ_TOOL_PERFTRACE_H
#define DUALJ_TOOL_PERFTRACE_H

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string_view>

namespace dualj::tool {

// F7-1 opt-in coarse phase timing for the CLI tool.
//
// The process evaluates DUALJ_PERF_TRACE exactly once (first call; any
// non-empty value other than "0" enables tracing). Disabled by default:
// no output is produced, stdout/stderr/exit behavior is unchanged, and a
// disabled Scope costs a single predictable branch per stage. When
// enabled, records are written to stderr as:
//
//   DUALJ_PERF phase=<phase> ns=<nanoseconds>
//
// Scope timers are STAGE granularity only. They must never be attached to
// per-node, per-binding, per-CFG-edge, or per-fixed-point-iteration work;
// fine-grained counters belong to a later gate.
class PerfTrace {
public:
  [[nodiscard]] static bool enabled() {
    static const bool value = [] {
      const char *raw = std::getenv("DUALJ_PERF_TRACE");
      return raw != nullptr && raw[0] != '\0' && raw[0] != '0';
    }();
    return value;
  }

  static void emit(std::string_view phase,
                   std::chrono::steady_clock::duration elapsed) {
    std::cerr << "DUALJ_PERF phase=" << phase << " ns="
              << std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed)
                     .count()
              << "\n";
  }

  // RAII stage timer. The clock is only read when tracing is enabled.
  class Scope {
  public:
    explicit Scope(std::string_view phase) : phase_(phase) {
      if (enabled())
        start_.emplace(std::chrono::steady_clock::now());
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() {
      if (start_.has_value())
        emit(phase_, std::chrono::steady_clock::now() - *start_);
    }

  private:
    std::string_view phase_;
    std::optional<std::chrono::steady_clock::time_point> start_;
  };
};

} // namespace dualj::tool

#endif // DUALJ_TOOL_PERFTRACE_H
