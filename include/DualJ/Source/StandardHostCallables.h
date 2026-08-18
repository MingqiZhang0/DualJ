#ifndef DUALJ_SOURCE_STANDARDHOSTCALLABLES_H
#define DUALJ_SOURCE_STANDARDHOSTCALLABLES_H

#include "DualJ/Source/SourceResultProducer.h"

#include <cstdint>
#include <string_view>
#include <vector>

namespace dualj::source {

// ---------------------------------------------------------------------------
// The v0 standard host callables: source-level recognition of the minimal
// program-stdout ability (pre-publish 0.0.1).
//
//   println_int(Int64) -> Unit
//
// writes the Int64 to host stdout and produces Unit. The spelling is the
// deliberately narrow provisional builtin: no String, no text, no generic
// formatting, no stdin/file I/O, no streams, no printf, no overload sets.
//
// This layer owns the SOURCE-level meaning: the fixed external callable
// identity, the spelling, and the complete canonical contract (parameter
// type Int64 with CallerRetains/Read, result Unit Owned/Independent,
// ObservableSemantics with IoPermission::MayIO - println_int genuinely
// performs host I/O - NormalOnly completion). The RUNTIME layer owns the
// executable host binding; the host embedding (tool driver) wires the two
// together through prepareReferenceProgram's host-callable table. The CLI
// owns none of it.
// ---------------------------------------------------------------------------

inline constexpr std::uint64_t kPrintlnIntExternalCallableValue = 1;
inline constexpr std::string_view kPrintlnIntSpelling = "println_int";
// println(String) is a DISTINCT source callable with its own stable
// external identity; println_int's identity is never reused or renamed.
inline constexpr std::uint64_t kPrintlnExternalCallableValue = 2;
inline constexpr std::string_view kPrintlnSpelling = "println";

[[nodiscard]] ExternalCallableId printlnIntExternalCallableId();
[[nodiscard]] ExternalCallableId printlnExternalCallableId();

// The complete canonical declaration of println_int. This is the single
// source of truth for its identity, spelling, parameter/result types, and
// observable semantics; both semantic analysis (canonical callable
// resolution) and runtime preparation (host binding signature) consume it.
[[nodiscard]] SourceCanonicalCallableDeclaration
printlnIntCanonicalCallableDeclaration();

// The complete canonical declaration of println(String): parameter String
// with CallerRetains / Read (println reads, it does NOT consume), result
// Unit Owned/Independent, IoPermission::MayIO, NormalOnly.
[[nodiscard]] SourceCanonicalCallableDeclaration
printlnCanonicalCallableDeclaration();

// Every standard host callable of the v0 source language, in a fixed
// deterministic order. Tool embeddings spread this into their
// SourceSemanticAuthorities so the callables are recognized source
// language, and install runtime bindings for the executable ones.
[[nodiscard]] std::vector<SourceCanonicalCallableDeclaration>
standardHostCallableDeclarations();

} // namespace dualj::source

#endif // DUALJ_SOURCE_STANDARDHOSTCALLABLES_H
