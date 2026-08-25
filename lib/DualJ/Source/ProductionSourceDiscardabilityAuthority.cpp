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
  case semantics::BuiltinTypeKind::TypeInfo:
    // Exact classes and compiler-created TypeInfo descriptors are Copy values
    // with no cleanup obligation, so discarding their independent results is
    // mechanically complete.
    return SourceDiscardabilityDecision::Allowed;
  case semantics::BuiltinTypeKind::Float32:
    // Preserve the pre-Gate-G fail-closed approximation boundary.
    return SourceDiscardabilityDecision::Unknown;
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
