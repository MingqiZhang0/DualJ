#ifndef DUALJ_SOURCE_STANDARDHOSTCALLABLES_H
#define DUALJ_SOURCE_STANDARDHOSTCALLABLES_H

#include "DualJ/Source/SourceResultProducer.h"

#include <cstdint>
#include <vector>

namespace dualj::source {

// ---------------------------------------------------------------------------
// The standard host callable set of the source language.
//
// 0.0.2 (Gate B.1): the set is EMPTY. The historical v0.0.1 surface had
// two standard host callables for program stdout:
//
//   println_int(Int64) -> Unit   (external identity 1)
//   println(String)  -> Unit     (external identity 2)
//
// Both are REMOVED from the source-visible Standard Environment:
// println(String) was superseded by the compiler-owned println intrinsic
// (N2 Gate B), and println_int(Int64) was removed because Int64 output
// goes through the same unified Presentation Authority (N2 Gate B.1).
// Neither name is a reserved keyword: a user-declared function with the
// same spelling shadows the historical surface exactly like any user
// function.
//
// RETIRED IDENTITY LAW: external callable identities are never recycled.
// Values 1 and 2 are permanently reserved; no future callable may carry
// them. Removing a source API never frees its historical identity.
// ---------------------------------------------------------------------------

inline constexpr std::uint64_t kRetiredPrintlnIntExternalCallableValue = 1;
inline constexpr std::uint64_t kRetiredPrintlnExternalCallableValue = 2;

// Every standard host callable of the source language, in a fixed
// deterministic order. Currently EMPTY (both historical output callables
// are retired); the plumbing remains for future standard host callables.
// Tool embeddings spread this into their SourceSemanticAuthorities and
// install runtime bindings for the executable ones.
[[nodiscard]] std::vector<SourceCanonicalCallableDeclaration>
standardHostCallableDeclarations();

} // namespace dualj::source

#endif // DUALJ_SOURCE_STANDARDHOSTCALLABLES_H
