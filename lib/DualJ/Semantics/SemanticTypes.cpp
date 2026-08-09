#include "DualJ/Semantics/SemanticTypes.h"

#include <type_traits>

namespace dualj::semantics {

static_assert(!std::is_same_v<BindingId, ValueInstanceId>);
static_assert(!std::is_same_v<ValueInstanceId, StorageObjectId>);
static_assert(!std::is_same_v<StorageObjectId, CleanupScopeId>);
static_assert(!std::is_same_v<CleanupScopeId, StagingId>);

} // namespace dualj::semantics
