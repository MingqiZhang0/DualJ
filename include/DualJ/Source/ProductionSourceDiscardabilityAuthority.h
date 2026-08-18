#ifndef DUALJ_SOURCE_PRODUCTIONSOURCEDISCARDABILITYAUTHORITY_H
#define DUALJ_SOURCE_PRODUCTIONSOURCEDISCARDABILITYAUTHORITY_H

#include "DualJ/Source/SourceResultProducer.h"

namespace dualj::source {

// ---------------------------------------------------------------------------
// THE canonical production discardability authority.
//
// Step 238 section 31 recorded exactly one deferred YELLOW for first-
// runnable production: the real production discardability authority for
// OWNED SCALAR RESULTS. This class is that authority and nothing more.
//
// Frozen scope (Step 241 minimum):
//
//   Allowed  iff  ownership == Owned
//                 relation == SemanticallyIndependent
//                 type is a scalar builtin result (Int64, Float64, Bool)
//
//   Unknown  otherwise (fail closed): borrowed results, non-independent
//            relations (SameValueInstanceAs / ViewOf), nominal struct
//            results, Unit, VectorFloat64, and every future value kind
//            are NOT yet authorized by any frozen authority.
//
//   Forbidden is NEVER fabricated: no frozen v0 value kind carries a
//   must-handle/linear obligation, and inventing a Forbidden verdict
//   would be a semantic fabrication, not a frozen fact.
//
// This is the one production authority. Embedding layers (the Step 241
// tool driver, future hosts) may instantiate and query it; they may not
// define their own language discard rules. The conservative
// ConservativeSourceDiscardabilityAuthority remains the standalone
// fallback for contexts that have not installed this authority.
// ---------------------------------------------------------------------------
class ProductionSourceDiscardabilityAuthority final
    : public SourceDiscardabilityAuthority {
public:
  [[nodiscard]] SourceDiscardabilityDecision query(
      const SourceDiscardQuery &query) const override;
};

} // namespace dualj::source

#endif // DUALJ_SOURCE_PRODUCTIONSOURCEDISCARDABILITYAUTHORITY_H
