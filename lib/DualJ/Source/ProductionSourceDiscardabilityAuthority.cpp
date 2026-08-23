#include "DualJ/Source/ProductionSourceDiscardabilityAuthority.h"

namespace dualj::source {

SourceDiscardabilityDecision ProductionSourceDiscardabilityAuthority::query(
    const SourceDiscardQuery &query) const {
  // The exact frozen scope: owned, independent, scalar builtin results.
  if (query.ownership != semantics::FunctionResultOwnership::Owned)
    return SourceDiscardabilityDecision::Unknown;
  if (query.relation != semantics::FunctionResultRelationKind::SemanticallyIndependent)
    return SourceDiscardabilityDecision::Unknown;
  if (query.type.kind != semantics::FunctionResultValueTypeKind::Mvm ||
      !query.type.mvmType.has_value())
    return SourceDiscardabilityDecision::Unknown;
  const auto builtin = query.type.mvmType->asBuiltin();
  if (!builtin.has_value())
    return SourceDiscardabilityDecision::Unknown;
  switch (*builtin) {
  case semantics::BuiltinTypeKind::Int64:
  case semantics::BuiltinTypeKind::Float64:
  case semantics::BuiltinTypeKind::Bool:
    return SourceDiscardabilityDecision::Allowed;
  case semantics::BuiltinTypeKind::Rational:
  case semantics::BuiltinTypeKind::Irrational:
    // Numeric classification classes are Copy scalars with no cleanup
    // obligation: discardability follows the Int64/Float64 precedent.
    return SourceDiscardabilityDecision::Allowed;
  case semantics::BuiltinTypeKind::VectorFloat64:
    // A vector result is not a scalar result; outside the deferred gap.
    return SourceDiscardabilityDecision::Unknown;
  case semantics::BuiltinTypeKind::String:
    // String v0 is a storage-backed Move value; no frozen authority has
    // authorized discarding it. Fail closed, never a fabricated Allowed.
    return SourceDiscardabilityDecision::Unknown;
  }
  return SourceDiscardabilityDecision::Unknown;
}

} // namespace dualj::source
