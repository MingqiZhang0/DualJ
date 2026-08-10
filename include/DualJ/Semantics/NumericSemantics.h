#ifndef DUALJ_SEMANTICS_NUMERICSEMANTICS_H
#define DUALJ_SEMANTICS_NUMERICSEMANTICS_H

#include <cstdint>

namespace dualj::semantics {

// Authoritative source/language numeric semantic mode.
//
// Contract Core v0 currently admits only Strict. This type deliberately
// belongs below public-contract projection: it describes the language
// semantic regime in which a function is analyzed, not a caller-facing
// contract fact and not an optimization policy.
//
// Future numeric modes must not be added here without the corresponding
// source-semantics and compatibility audit.
enum class NumericSemanticMode : std::uint8_t {
  Strict,
};

[[nodiscard]]
constexpr bool
isNumericSemanticModeWellFormed(
    NumericSemanticMode mode) {
  switch (mode) {
  case NumericSemanticMode::Strict:
    return true;
  }

  return false;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_NUMERICSEMANTICS_H
