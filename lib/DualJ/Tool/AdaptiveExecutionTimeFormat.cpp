#include "DualJ/Tool/AdaptiveExecutionTimeFormat.h"

#include <cstdint>
#include <iomanip>
#include <sstream>

namespace dualj::tool {

namespace {

// Exact nanosecond thresholds of the preferred [0.9, 999) display
// interval. The rule is total by construction: every duration_ns value
// falls into exactly one branch.
constexpr std::int64_t kMicrosecondInNanoseconds = 1'000;
constexpr std::int64_t kMillisecondInNanoseconds = 1'000'000;
constexpr std::int64_t kSecondInNanoseconds = 1'000'000'000;

// Each unit pairs its whole-part divisor with the scale that turns the
// remainder into exactly three fractional digits:
//   fractional = (nanoseconds % divisor) / fractionalScale
// ns has divisor 1, so the remainder is always 0 and its scale is 1
// (never divisor/1000, which would be a division by zero).
struct DisplayUnit {
  std::int64_t divisor;
  std::int64_t fractionalScale;
  const char *spelling;
};

[[nodiscard]] DisplayUnit selectDisplayUnit(std::int64_t durationNs) {
  if (durationNs < 900)
    return DisplayUnit{1, 1, "ns"};
  if (durationNs < 900 * kMicrosecondInNanoseconds)
    return DisplayUnit{kMicrosecondInNanoseconds, 1, "\xCE\xBCs"};
  if (durationNs < 900 * kMillisecondInNanoseconds)
    return DisplayUnit{kMillisecondInNanoseconds, 1'000, "ms"};
  return DisplayUnit{kSecondInNanoseconds, 1'000'000, "s"};
}

// Whole part and exactly three fractional digits, integer math only.
// Shared by the adaptive and every fixed-unit path: identical rounding/
// rendering conventions, no float, no locale.
[[nodiscard]] std::string renderWithDisplayUnit(std::int64_t durationNs,
                                                DisplayUnit unit) {
  const std::int64_t whole = durationNs / unit.divisor;
  const std::int64_t fractional =
      (durationNs % unit.divisor) / unit.fractionalScale;
  std::ostringstream formatted;
  formatted << whole << '.' << std::setw(3) << std::setfill('0')
            << fractional << ' ' << unit.spelling;
  return formatted.str();
}

[[nodiscard]] DisplayUnit fixedDisplayUnit(ExecutionTimeUnit unit) {
  switch (unit) {
  case ExecutionTimeUnit::Nanoseconds:
    return DisplayUnit{1, 1, "ns"};
  case ExecutionTimeUnit::Microseconds:
    return DisplayUnit{kMicrosecondInNanoseconds, 1, "\xCE\xBCs"};
  case ExecutionTimeUnit::Milliseconds:
    return DisplayUnit{kMillisecondInNanoseconds, 1'000, "ms"};
  case ExecutionTimeUnit::Seconds:
    return DisplayUnit{kSecondInNanoseconds, 1'000'000, "s"};
  case ExecutionTimeUnit::Auto:
    break;
  }
  return DisplayUnit{1, 1, "ns"}; // unreachable for Auto; total otherwise
}

} // namespace

std::string formatAdaptiveExecutionTime(std::chrono::nanoseconds duration) {
  return renderWithDisplayUnit(duration.count(),
                               selectDisplayUnit(duration.count()));
}

std::string formatExecutionTime(std::chrono::nanoseconds duration,
                                ExecutionTimeUnit unit) {
  if (unit == ExecutionTimeUnit::Auto)
    return formatAdaptiveExecutionTime(duration);
  return renderWithDisplayUnit(duration.count(), fixedDisplayUnit(unit));
}

} // namespace dualj::tool
