#ifndef DUALJ_SEMANTICS_CALLERVISIBLEPARAMETERATTRIBUTION_H
#define DUALJ_SEMANTICS_CALLERVISIBLEPARAMETERATTRIBUTION_H

#include "DualJ/Semantics/FunctionSemantics.h"
#include "DualJ/Semantics/ParameterAccessAnalysis.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace dualj::semantics {

// Analysis knowledge describing which caller-retained function parameters
// may be the semantic roots of one value/view/dependent capability.
//
// Known empty:
//
//   the capability is proven not to originate from a caller-visible
//   parameter root.
//
// Unknown:
//
//   the analysis cannot determine its caller-visible parameter roots.
//
// These states must never be collapsed.
class CallerVisibleParameterRoots {
public:
  [[nodiscard]]
  static CallerVisibleParameterRoots unknown() {
    return CallerVisibleParameterRoots{
        false,
        {}};
  }

  [[nodiscard]]
  static CallerVisibleParameterRoots known(
      std::vector<FunctionParameterIndex> roots) {
    std::sort(
        roots.begin(),
        roots.end());

    roots.erase(
        std::unique(
            roots.begin(),
            roots.end()),
        roots.end());

    return CallerVisibleParameterRoots{
        true,
        std::move(roots)};
  }

  [[nodiscard]]
  bool isKnown() const {
    return known_;
  }

  [[nodiscard]]
  std::span<const FunctionParameterIndex>
  roots() const {
    return std::span<
        const FunctionParameterIndex>{
        roots_};
  }

private:
  CallerVisibleParameterRoots(
      bool known,
      std::vector<FunctionParameterIndex> roots)
      : known_(known),
        roots_(std::move(roots)) {}

  bool known_;
  std::vector<FunctionParameterIndex> roots_;
};

// A root set is function-valid only when every known root denotes a
// caller-retained (Borrow) parameter.
//
// Consume parameters deliberately do not become caller-visible access roots.
[[nodiscard]]
inline bool
isCallerVisibleParameterRootsWithinFunction(
    const CallerVisibleParameterRoots& roots,
    const FunctionSignatureSemanticView& signature) {
  if (!isFunctionSignatureSemanticWellFormed(
          signature))
    return false;

  if (!roots.isKnown())
    return true;

  for (const auto root : roots.roots()) {
    const auto index =
        static_cast<std::size_t>(
            root.value());

    if (index >=
        signature.parameters.size())
      return false;

    if (signature.parameters[index]
            .entryDisposition !=
        FunctionParameterEntryDisposition::Borrow)
      return false;
  }

  return true;
}

// Direct function-parameter origin.
//
// Borrow   -> known {parameter}
// Consume  -> known {}
//
// Consume is ownership transfer, not caller-visible retained access.
[[nodiscard]]
inline std::optional<CallerVisibleParameterRoots>
callerVisibleRootsForFunctionParameter(
    const FunctionSignatureSemanticView& signature,
    std::size_t parameterIndex) {
  if (!isFunctionSignatureSemanticWellFormed(
          signature))
    return std::nullopt;

  if (parameterIndex >=
      signature.parameters.size())
    return std::nullopt;

  const auto& parameter =
      signature.parameters[parameterIndex];

  switch (parameter.entryDisposition) {
  case FunctionParameterEntryDisposition::Borrow:
    return CallerVisibleParameterRoots::known(
        std::vector<FunctionParameterIndex>{
            parameter.parameter});

  case FunctionParameterEntryDisposition::Consume:
    return CallerVisibleParameterRoots::known({});
  }

  return std::nullopt;
}

// A fresh/internal semantic value with no dependency on caller parameters
// has a proven-empty caller-visible root set.
[[nodiscard]]
inline CallerVisibleParameterRoots
callerVisibleRootsForIndependentValue() {
  return CallerVisibleParameterRoots::known({});
}

// A view, alias, or other dependent capability inherits the possible
// caller-visible semantic roots of its source.
//
// This does not claim storage identity or noalias.
[[nodiscard]]
inline CallerVisibleParameterRoots
propagateCallerVisibleParameterRoots(
    const CallerVisibleParameterRoots& source) {
  return source;
}

// Control-flow / origin join.
//
// Unknown dominates because one branch with unknown origin means the joined
// capability's caller-visible roots are not completely known.
//
// Otherwise the may-origin sets are unioned.
[[nodiscard]]
inline CallerVisibleParameterRoots
joinCallerVisibleParameterRoots(
    const CallerVisibleParameterRoots& lhs,
    const CallerVisibleParameterRoots& rhs) {
  if (!lhs.isKnown() ||
      !rhs.isKnown())
    return CallerVisibleParameterRoots::unknown();

  std::vector<FunctionParameterIndex>
      joined{
          lhs.roots().begin(),
          lhs.roots().end()};

  joined.insert(
      joined.end(),
      rhs.roots().begin(),
      rhs.roots().end());

  return CallerVisibleParameterRoots::known(
      std::move(joined));
}

// Attribute one proven logical mutation to the corresponding access-analysis
// evidence.
//
// Known roots:
//   every possible caller-visible root receives positive mutation evidence.
//
// Known empty:
//   mutation is proven internal/non-caller-visible; no parameter changes.
//
// Unknown roots:
//   do NOT invent Mutate for every parameter.
//   Instead, access coverage becomes incomplete for each Borrow parameter.
//   Existing positive mutation evidence is preserved.
//
// This keeps analysis uncertainty separate from public permission.
[[nodiscard]]
inline std::optional<
    std::vector<ParameterAccessEvidence>>
attributeCallerVisibleMutation(
    const FunctionSignatureSemanticView& signature,
    const CallerVisibleParameterRoots& targetRoots,
    std::span<const ParameterAccessEvidence>
        before) {
  if (!isFunctionSignatureSemanticWellFormed(
          signature))
    return std::nullopt;

  if (before.size() !=
      signature.parameters.size())
    return std::nullopt;

  for (const auto& evidence : before) {
    if (!analyzeParameterAccess(
             evidence)
             .has_value())
      return std::nullopt;
  }

  if (!isCallerVisibleParameterRootsWithinFunction(
          targetRoots,
          signature))
    return std::nullopt;

  std::vector<ParameterAccessEvidence>
      after{
          before.begin(),
          before.end()};

  if (!targetRoots.isKnown()) {
    for (std::size_t i = 0;
         i < signature.parameters.size();
         ++i) {
      if (signature.parameters[i]
              .entryDisposition ==
          FunctionParameterEntryDisposition::Borrow) {
        after[i].coverage =
            ParameterAccessCoverage::Incomplete;
      }
    }

    return after;
  }

  for (const auto root :
       targetRoots.roots()) {
    const auto index =
        static_cast<std::size_t>(
            root.value());

    if (index >= after.size())
      return std::nullopt;

    after[index]
        .callerVisibleMutationObserved =
        true;
  }

  return after;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_CALLERVISIBLEPARAMETERATTRIBUTION_H
