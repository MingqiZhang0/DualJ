#include "DualJ/Tool/AdaptiveExecutionTimeFormat.h"

#include <chrono>
#include <cstdint>
#include <iostream>
#include <source_location>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

// DualJ 0.0.1 adaptive execution-time display: deterministic formatter
// certificates. Every case injects a KNOWN nanosecond duration and
// verifies the exact formatted string - unit selection is never tested
// through wall-clock timing.

namespace {

std::size_t assertionCount = 0;

[[nodiscard]] bool expect(
    bool condition,
    std::source_location location = std::source_location::current()) {
  ++assertionCount;
  if (!condition)
    std::cerr << "failed adaptive-execution-time-format assertion at "
              << location.line() << "\n";
  return condition;
}

[[nodiscard]] std::string format(std::int64_t nanoseconds) {
  return dualj::tool::formatAdaptiveExecutionTime(
      std::chrono::nanoseconds{nanoseconds});
}

} // namespace

int main() {
  bool ok = true;
  const std::vector<std::pair<std::int64_t, std::string_view>> cases{
      // Zero and sub-microsecond (ns unit).
      {0, "0.000 ns"},
      {1, "1.000 ns"},
      {20, "20.000 ns"},
      {400, "400.000 ns"},
      {428, "428.000 ns"},
      {899, "899.000 ns"},
      // 900 ns: the ns -> micro boundary.
      {900, "0.900 \xCE\xBCs"},
      {901, "0.901 \xCE\xBCs"},
      {20'000, "20.000 \xCE\xBCs"},
      {700'000, "700.000 \xCE\xBCs"},
      {899'999, "899.999 \xCE\xBCs"},
      // 900_000 ns: the micro -> milli boundary.
      {900'000, "0.900 ms"},
      {20'000'000, "20.000 ms"},
      {899'000'000, "899.000 ms"},
      {899'999'999, "899.999 ms"},
      // 900_000_000 ns: the milli -> second boundary.
      {900'000'000, "0.900 s"},
      {1'200'000'000, "1.200 s"},
      {87'241'000'000, "87.241 s"},
      // Best-effort beyond [0.9, 999): seconds indefinitely.
      {1'000'000'000'000, "1000.000 s"},
  };
  for (const auto &[durationNs, expected] : cases)
    ok &= expect(format(durationNs) == expected);

  // etu=<unit> fixed-unit rendering: the SAME nanosecond duration
  // rendered with a requested display unit. Exactly three fractional
  // digits; a fixed unit is never auto-downgraded (100 ns stays
  // "0.000 ms" under Milliseconds).
  using dualj::tool::ExecutionTimeUnit;
  const auto formatUnit = [](std::int64_t nanoseconds,
                             ExecutionTimeUnit unit) {
    return dualj::tool::formatExecutionTime(
        std::chrono::nanoseconds{nanoseconds}, unit);
  };
  const std::vector<
      std::tuple<std::int64_t, ExecutionTimeUnit, std::string_view>>
      fixedCases{
          {0, ExecutionTimeUnit::Nanoseconds, "0.000 ns"},
          {100, ExecutionTimeUnit::Nanoseconds, "100.000 ns"},
          {94'231, ExecutionTimeUnit::Nanoseconds, "94231.000 ns"},
          {1'000'000'000, ExecutionTimeUnit::Nanoseconds,
           "1000000000.000 ns"},
          {0, ExecutionTimeUnit::Microseconds, "0.000 \xCE\xBCs"},
          {100, ExecutionTimeUnit::Microseconds, "0.100 \xCE\xBCs"},
          {94'231, ExecutionTimeUnit::Microseconds, "94.231 \xCE\xBCs"},
          {1'234'567, ExecutionTimeUnit::Microseconds,
           "1234.567 \xCE\xBCs"},
          {0, ExecutionTimeUnit::Milliseconds, "0.000 ms"},
          {100, ExecutionTimeUnit::Milliseconds, "0.000 ms"},
          {94'231, ExecutionTimeUnit::Milliseconds, "0.094 ms"},
          {1'234'567, ExecutionTimeUnit::Milliseconds, "1.234 ms"},
          {1'000'000'000, ExecutionTimeUnit::Milliseconds,
           "1000.000 ms"},
          {0, ExecutionTimeUnit::Seconds, "0.000 s"},
          {100, ExecutionTimeUnit::Seconds, "0.000 s"},
          {94'231, ExecutionTimeUnit::Seconds, "0.000 s"},
          {1'000'000'000, ExecutionTimeUnit::Seconds, "1.000 s"},
          {1'234'567'890, ExecutionTimeUnit::Seconds, "1.234 s"},
      };
  for (const auto &[durationNs, unit, expected] : fixedCases)
    ok &= expect(formatUnit(durationNs, unit) == expected);

  // Auto equivalence: formatExecutionTime(_, Auto) is exactly the
  // adaptive algorithm (the adaptive baseline is preserved verbatim).
  for (const auto nanoseconds : {0, 1, 899, 900, 94'231, 900'000,
                                899'999'999, 900'000'000})
    ok &= expect(formatUnit(nanoseconds, ExecutionTimeUnit::Auto) ==
                 format(nanoseconds));

  // No-gap totality over the boundary neighborhoods: consecutive
  // thresholds must be adjacent units, never a skipped or overlapping
  // range.
  ok &= expect(format(899).ends_with("ns"));
  ok &= expect(format(900).ends_with("\xCE\xBCs"));
  ok &= expect(format(899'999).ends_with("\xCE\xBCs"));
  ok &= expect(format(900'000).ends_with("ms"));
  ok &= expect(format(899'999'999).ends_with("ms"));
  ok &= expect(format(900'000'000).ends_with("s"));

  if (!ok)
    return 1;
  std::cout << "ADAPTIVE_EXECUTION_TIME_FORMAT_PASS assertions="
            << assertionCount << "\n";
  return 0;
}
