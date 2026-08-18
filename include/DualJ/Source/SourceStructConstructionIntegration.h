#ifndef DUALJ_SOURCE_SOURCESTRUCTCONSTRUCTIONINTEGRATION_H
#define DUALJ_SOURCE_SOURCESTRUCTCONSTRUCTIONINTEGRATION_H

#include "DualJ/Semantics/SemanticTypes.h"

#include <cstddef>
#include <string>
#include <vector>

namespace dualj::source {

// ---------------------------------------------------------------------
// RETIRED PROTOTYPE MARKER (Struct v0 Closure S5).
//
// The Phase 5B.1 plan-driven construction prototype — the external
// plan (functionName / targetType / staging / statement positions) and
// the executeStructConstruction executor — was RETIRED in S5: the
// executor, the plan-driven Analyzer::executeConstruction walk, the
// outcome/failure-kind machinery, and the 166-assertion prototype test
// suite were deleted. Struct construction has exactly ONE production
// semantic engine (the source-syntax construction evaluator over the
// frozen SourceNominalConstruction resolution); a plan-shaped input is
// not construction authority anywhere.
//
// This header survives ONLY as the type carrier for
// SourceStructConstructionIntent — a dead plan-shape type kept so the
// Phase 5B.2 compile-time firewalls (P5B2-FIREWALL-*) can prove that
// no production publication/construction API accepts a plan-shaped
// input. It is NOT an API: no function here, and no production or
// test code may call it. Deleted along with this header when the
// firewalls move to a type-independent form.
// ---------------------------------------------------------------------

// The construction plan (RETIRED; type-only compile-time firewall
// marker). Positions were ordinals of the function body sequence
// statements (0-based, strictly increasing); the statement at each
// position WAS the field's initializer expression.
namespace detail {

struct SourceStructConstructionIntent {
  std::string functionName;
  semantics::SemanticType targetType;
  semantics::StagingId staging;
  std::vector<std::size_t> fieldInitializerPositions;
};

} // namespace detail

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCESTRUCTCONSTRUCTIONINTEGRATION_H
