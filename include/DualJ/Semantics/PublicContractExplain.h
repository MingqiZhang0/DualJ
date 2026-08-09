#ifndef DUALJ_SEMANTICS_PUBLICCONTRACTEXPLAIN_H
#define DUALJ_SEMANTICS_PUBLICCONTRACTEXPLAIN_H

#include "DualJ/Semantics/PublicContractOrigin.h"

#include <cstdint>
#include <optional>
#include <string>

namespace dualj::semantics {

// Human-readable explain formatting is versioned separately from both:
//
//   - semantic contract schema,
//   - canonical semantic byte encoding.
//
// Explain text is diagnostic output, never semantic authority.
inline constexpr std::uint32_t
    CanonicalContractExplainFormatV0 = 0;

[[nodiscard]]
std::optional<std::string>
explainCanonicalFunctionContract(
    const CanonicalFunctionContractView& contract);

[[nodiscard]]
std::optional<std::string>
explainCanonicalFunctionContract(
    const CanonicalFunctionContractView& contract,
    const ContractOriginMetadataView& metadata);

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_PUBLICCONTRACTEXPLAIN_H
