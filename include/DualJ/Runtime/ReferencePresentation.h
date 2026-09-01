#ifndef DUALJ_RUNTIME_REFERENCEPRESENTATION_H
#define DUALJ_RUNTIME_REFERENCEPRESENTATION_H

// N2 Gate A — the Unified Presentation Authority.
//
// ONE DualJ-owned renderer for every output surface:
//
//   runtime value
//     -> Presentation Authority (this boundary)
//     -> deterministic UTF-8 text
//     -> print / println / interpolation / RuntimeOutputSink
//
// print, println, and interpolation holes render the same value
// identically; only output termination differs (N2 PRINT/PRINTLN law).
//
// PRESENTATION != APPROXIMATION (USER-FROZEN): this authority never
// approximates. Exact Rational renders as canonical p/q (reduced,
// positive denominator, q == 1 prints p alone, arbitrary precision —
// never Int64-routed); exact Irrational renders as the exact DualJ-owned
// form (pretty quadratic subset, else the total root(P, k) fallback).
// Decimal text appears only for Int64 scalars, which ARE decimal.
//
// Presentation OBSERVES the store: it never classifies, never mints,
// never mutates, never releases, and never mints classification
// evidence. It is not a semantic authority and produces no contract.

#include "DualJ/Runtime/ReferenceRuntimeValue.h"

#include <optional>
#include <string>

namespace dualj::runtime {

// The canonical DualJ presentation of ONE runtime value as deterministic
// UTF-8 text. Printable domain v0 (N2 doc, Gate A/B):
//
//   String    -> its own bytes verbatim
//   Int64     -> decimal, '-' sign, no '+'
//   Bool      -> true / false (the source spellings)
//   Rational  -> exactPresentation() canonical p/q   (backend-ON only)
//   Irrational-> exactPresentation() exact form      (backend-ON only)
//
// Everything else — Float64, VectorFloat64, nominal aggregates, retired
// (erased) identities, unknown identities, and (backend-OFF) exact types
// that cannot exist at runtime — is NOT printable: std::nullopt,
// fail-closed. There is no fallback rendering and no approximation.
[[nodiscard]] std::optional<std::string>
presentRuntimeValue(const RuntimeValueStore &store,
                    RuntimeValueInstanceId value);

} // namespace dualj::runtime

#endif // DUALJ_RUNTIME_REFERENCEPRESENTATION_H
