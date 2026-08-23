// N2 Gate B (backend ON only): exact Rational/Irrational values print
// through the ONE Presentation Authority as exact canonical text —
// sqrt(2) prints "sqrt(2)", never a decimal approximation. Bytes:
// 73 71 72 74 28 32 29 = "sqrt(2)", 0a = the println LF, 32 0a = "2\n"
// (the exact Rational sqrt(4) in q == 1 integer spelling). The status
// path byte 2F ('/') follows the program output immediately.
// REQUIRES: exact-backend

// RUN: dualj check %S/Inputs/print-exact.duj | FileCheck %s --check-prefix=EXACT-CHECK
// RUN: dualj run %S/Inputs/print-exact.duj | od -An -tx1 | FileCheck %s --check-prefix=EXACT
// EXACT-CHECK: {{.*}}print-exact.duj: check OK
// EXACT: 73 71 72 74 28 32 29 0a 32 0a 2f

// N2 Gate C: exact Irrational interpolation — $"exact = {x}" renders
// sqrt(2) as exact text with NO trailing LF (print law). Bytes:
// "exact = sqrt(2)" = 65 78 61 63 74 20 3d 20 73 71 72 74 28 32 29.
// RUN: dualj run %S/Inputs/interpolation-exact.duj | od -An -tx1 | FileCheck %s --check-prefix=EXACT-INTERP
// EXACT-INTERP: 65 78 61 63 74 20 3d 20 73 71 72 74 28 32 29 2f

// Approximation Gate (backend ON): exact -> Float32/Float64 through real
// source. The exact value keeps its exact presentation; the approximate
// values carry the canonical shortest round-trip decimal. Bit-level
// correctness is pinned by DualJApproximationBitsTests; this proves the
// source -> runtime -> output path end to end.
// RUN: dualj check %S/Inputs/approx-exact.duj | FileCheck %s --check-prefix=APPROX-CHECK
// RUN: dualj run %S/Inputs/approx-exact.duj | FileCheck %s --check-prefix=APPROX
// APPROX-CHECK: {{.*}}approx-exact.duj: check OK
// APPROX: sqrt(2)
// APPROX-NEXT: 1.4142135
// APPROX-NEXT: 1.4142135623730951
// APPROX-NEXT: {{.*}}approx-exact.duj: execution Normal

// 0.0.2 example showcase: the explicit exact -> approximate boundary.
// RUN: dualj check %S/../../examples/exact_vs_approximate.duj | FileCheck %s --check-prefix=EVA-CHECK
// RUN: dualj run %S/../../examples/exact_vs_approximate.duj | FileCheck %s --check-prefix=EVA
// EVA-CHECK: {{.*}}exact_vs_approximate.duj: check OK
// EVA: exact = sqrt(2)
// EVA-NEXT: float32 = 1.4142135
// EVA-NEXT: float64 = 1.4142135623730951
// EVA-NEXT: still exact = sqrt(2)
// EVA-NEXT: {{.*}}exact_vs_approximate.duj: execution Normal
