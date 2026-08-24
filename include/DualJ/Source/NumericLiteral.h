#ifndef DUALJ_SOURCE_NUMERICLITERAL_H
#define DUALJ_SOURCE_NUMERICLITERAL_H

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>

namespace dualj::source {

namespace detail {

[[nodiscard]] inline bool
outOfRangeFloatLiteralUnderflows(std::string_view spelling) {
  const auto exponentMarker = spelling.find_first_of("eE");
  const auto mantissa = spelling.substr(0, exponentMarker);
  std::int64_t exponent = 0;
  if (exponentMarker != std::string_view::npos) {
    std::size_t cursor = exponentMarker + 1;
    bool negative = false;
    if (cursor < spelling.size() &&
        (spelling[cursor] == '+' || spelling[cursor] == '-')) {
      negative = spelling[cursor] == '-';
      ++cursor;
    }
    while (cursor < spelling.size()) {
      exponent = std::min<std::int64_t>(
          1000000, exponent * 10 + (spelling[cursor] - '0'));
      ++cursor;
    }
    if (negative)
      exponent = -exponent;
  }

  std::int64_t digitsBeforePoint = 0;
  std::int64_t digitIndex = 0;
  std::optional<std::int64_t> firstNonzero;
  bool beforePoint = true;
  for (const char byte : mantissa) {
    if (byte == '.') {
      beforePoint = false;
      continue;
    }
    if (beforePoint)
      ++digitsBeforePoint;
    if (byte != '0' && !firstNonzero.has_value())
      firstNonzero = digitIndex;
    ++digitIndex;
  }
  if (!firstNonzero.has_value())
    return true;
  const auto decimalOrder =
      exponent + digitsBeforePoint - *firstNonzero - 1;
  return decimalOrder < 0;
}

} // namespace detail

// Raw token spelling and span remain authoritative. Numeric consumers use
// this decode-only spelling so separators never acquire semantic meaning.
[[nodiscard]] inline std::string
normalizedNumericSpelling(std::string_view raw) {
  std::string normalized;
  normalized.reserve(raw.size());
  for (const char byte : raw)
    if (byte != '_')
      normalized.push_back(byte);
  return normalized;
}

[[nodiscard]] inline std::optional<std::int64_t>
decodeInt64Literal(std::string_view raw) {
  const auto normalized = normalizedNumericSpelling(raw);
  std::int64_t value = 0;
  const auto parsed = std::from_chars(normalized.data(),
                                      normalized.data() + normalized.size(),
                                      value);
  if (parsed.ec != std::errc() ||
      parsed.ptr != normalized.data() + normalized.size())
    return std::nullopt;
  return value;
}

[[nodiscard]] inline std::optional<std::uint64_t>
decodeUint64Literal(std::string_view raw) {
  const auto normalized = normalizedNumericSpelling(raw);
  std::uint64_t value = 0;
  const auto parsed = std::from_chars(normalized.data(),
                                      normalized.data() + normalized.size(),
                                      value);
  if (parsed.ec != std::errc() ||
      parsed.ptr != normalized.data() + normalized.size())
    return std::nullopt;
  return value;
}

[[nodiscard]] inline std::optional<double>
decodeFloat64Literal(std::string_view raw) {
  const auto normalized = normalizedNumericSpelling(raw);
  double value = 0.0;
  const auto parsed = std::from_chars(normalized.data(),
                                      normalized.data() + normalized.size(),
                                      value, std::chars_format::general);
  if (parsed.ec == std::errc::result_out_of_range &&
      parsed.ptr == normalized.data() + normalized.size()) {
    if (detail::outOfRangeFloatLiteralUnderflows(normalized))
      return 0.0;
    return std::numeric_limits<double>::infinity();
  }
  if (parsed.ec != std::errc() ||
      parsed.ptr != normalized.data() + normalized.size())
    return std::nullopt;
  return value;
}

} // namespace dualj::source

#endif // DUALJ_SOURCE_NUMERICLITERAL_H
