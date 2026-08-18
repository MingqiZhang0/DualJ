#ifndef DUALJ_TOOL_ADAPTIVEEXECUTIONTIMEFORMAT_H
#define DUALJ_TOOL_ADAPTIVEEXECUTIONTIMEFORMAT_H

#include <chrono>
#include <string>

namespace dualj::tool {

// ---------------------------------------------------------------------------
// Adaptive execution-time display V0 (pre-publish 0.0.1). Pure
// presentation: it consumes the already-measured host duration and
// produces one deterministic formatted line fragment. It measures
// nothing, runs no clock, and knows nothing about the Reference
// Executor, source semantics, or program output.
//
// Supported display units: ns, \xCE\xBCs (micro, UTF-8), ms, s.
//
// Preferred display interval [0.9, 999) with NO gaps, exact thresholds
// in nanoseconds:
//
//   duration_ns < 900                          -> ns
//   900 <= duration_ns < 900_000               -> \xCE\xBCs
//   900_000 <= duration_ns < 900_000_000       -> ms
//   duration_ns >= 900_000_000                 -> s
//
// Fixed precision: exactly 3 digits after the decimal point for every
// unit. A zero (or sub-nanosecond) measurement renders as "0.000 ns".
//
// Determinism: the implementation is pure integer arithmetic over the
// nanosecond count - no floating point, no locale, no rounding policy,
// and the micro spelling is emitted as explicit UTF-8 bytes.
// ---------------------------------------------------------------------------
[[nodiscard]] std::string
formatAdaptiveExecutionTime(std::chrono::nanoseconds duration);

// ---------------------------------------------------------------------------
// Execution-time display unit override (CLI `etu=<unit>`, 0.0.1). Pure
// presentation: the requested unit selects the DISPLAY unit only. The
// measured duration, the timer, and every semantic fact are untouched.
// `Auto` is exactly the adaptive algorithm above (the default).
//
//   Auto          adaptive unit selection (default, see above)
//   Nanoseconds   fixed nanoseconds ("ns")
//   Microseconds  fixed microseconds, displayed with the UTF-8 \xCE\xBCs
//   Milliseconds  fixed milliseconds ("ms")
//   Seconds       fixed seconds ("s")
//
// Fixed units use the same 3-fractional-digit integer rendering over the
// SAME nanosecond duration; a fixed unit is never auto-downgraded (a
// 100 ns duration displays as "0.000 ms" under Milliseconds).
// ---------------------------------------------------------------------------
enum class ExecutionTimeUnit : std::uint8_t {
  Auto,
  Nanoseconds,
  Microseconds,
  Milliseconds,
  Seconds,
};

[[nodiscard]] std::string
formatExecutionTime(std::chrono::nanoseconds duration,
                    ExecutionTimeUnit unit);

} // namespace dualj::tool

#endif // DUALJ_TOOL_ADAPTIVEEXECUTIONTIMEFORMAT_H
