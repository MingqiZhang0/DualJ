// N2 Gate C: $"..." interpolated Strings through real .duj source.
// Interpolation CONSTRUCTS an ordinary String value; output then flows
// through the closed Gate B path (Presentation Authority -> writeUtf8).
// Backend independent: String/Int64/Bool interpolation behaves
// identically OFF and ON.

// Multiple holes assemble left-to-right: "2 + 3 = 5" + one LF (the
// println law), followed immediately by the tool status path byte 2F.
// RUN: dualj check %S/Inputs/interpolation-basic.duj | FileCheck %s --check-prefix=BASIC-CHECK
// RUN: dualj run %S/Inputs/interpolation-basic.duj | od -An -tx1 | FileCheck %s --check-prefix=BASIC
// BASIC-CHECK: {{.*}}interpolation-basic.duj: check OK
// BASIC: 32 20 2b 20 33 20 3d 20 35 0a 2f

// $"..." is an ordinary String VALUE independent of print: assigned to a
// String binding first, then printed. Output is exactly "hello" with NO
// trailing newline (print law), proven by the adjacent status byte.
// RUN: dualj run %S/Inputs/interpolation-string-value.duj | od -An -tx1 | FileCheck %s --check-prefix=VALUE
// VALUE: 68 65 6c 6c 6f 2f

// Fork firewall: an unresolved result-alternatives outcome cannot be
// interpolated implicitly — interpolation is not a hidden handler.
// RUN: not dualj check %S/Inputs/interpolation-fork-hole.duj 2>&1 | FileCheck %s --check-prefix=FORK
// FORK: error: interpolation hole must be resolved at its own callable boundary
// FORK-NOT: execution Normal
