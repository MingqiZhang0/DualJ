#ifndef DUALJ_SOURCE_TYPEOBSERVATION_H
#define DUALJ_SOURCE_TYPEOBSERVATION_H

#include "DualJ/Semantics/TypeObservation.h"
#include "DualJ/Source/SourceSyntax.h"

#include <optional>

namespace dualj::source {

// Resolves the dedicated contextual syntax to the ONE Semantics-level static
// pattern. Gate G accepts only the exact-class observation surface; ordinary
// and nominal TypeExpr formation is intentionally not involved.
[[nodiscard]] inline std::optional<semantics::TypePattern>
resolveTypeObservationPattern(const SourceTypePatternSyntax &syntax) {
  switch (syntax.kind) {
  case SourceTypePatternKind::Concrete: {
    if (!syntax.concrete.has_value() || !syntax.domainMembers.empty())
      return std::nullopt;
    const auto builtin =
        resolveBuiltinTypeSpelling(syntax.concrete->spelling);
    if (!builtin.has_value())
      return std::nullopt;
    const auto type = semantics::SemanticType::builtin(*builtin);
    if (!semantics::isExactClassDomainMember(type))
      return std::nullopt;
    return semantics::TypePattern::concreteType(type);
  }
  case SourceTypePatternKind::UnclarifiedFamily:
    if (syntax.concrete.has_value() || !syntax.domainMembers.empty())
      return std::nullopt;
    return semantics::TypePattern::unclarifiedFamily();
  case SourceTypePatternKind::UnclarifiedExactDomain: {
    if (syntax.concrete.has_value() || syntax.domainMembers.size() != 2)
      return std::nullopt;
    const auto first =
        resolveBuiltinTypeSpelling(syntax.domainMembers[0].spelling);
    const auto second =
        resolveBuiltinTypeSpelling(syntax.domainMembers[1].spelling);
    if (!first.has_value() || !second.has_value())
      return std::nullopt;
    const auto firstType = semantics::SemanticType::builtin(*first);
    const auto secondType = semantics::SemanticType::builtin(*second);
    if (!semantics::isExactClassDomainMember(firstType) ||
        !semantics::isExactClassDomainMember(secondType) ||
        firstType == secondType)
      return std::nullopt;
    // Presence of this canonical tag is the Gate D domain identity. Source
    // member order and spelling never enter the resulting semantic pattern.
    return semantics::TypePattern::unclarifiedExact();
  }
  }
  return std::nullopt;
}

} // namespace dualj::source

#endif // DUALJ_SOURCE_TYPEOBSERVATION_H
