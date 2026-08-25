// Gate D (D6) backend/readiness boundary (backend OFF only). The
// reference execution path SUPPORTS Gate D only with the exact
// backend; without it, the SAME programs that execute backend-ON are
// explicitly NOT READY through the existing capability/readiness
// authority - never silently lowered, never erased to an ordinary
// Rational, never executed as null. The not-ready reason is stable
// and intentional: UnsupportedRuntimeType.
// REQUIRES: no-exact-backend

// Declaration-only Gate D source: Valid, not executable.
// RUN: dualj check %S/Inputs/exact-class-declaration.duj | FileCheck %s --check-prefix=HOLD-CHECK
// RUN: not dualj run %S/Inputs/exact-class-declaration.duj 2>&1 | FileCheck %s --check-prefix=HOLD
// HOLD-CHECK: {{.*}}exact-class-declaration.duj: check OK
// HOLD: {{.*}}exact-class-declaration.duj: valid source, but reference engine cannot execute this entry
// HOLD: UnsupportedRuntimeType
// HOLD-NOT: execution Normal

// The D2 U/Q/I execution program: Valid, not executable.
// RUN: dualj check %S/Inputs/exact-class-domain-execution.duj | FileCheck %s --check-prefix=EXEC-CHECK
// RUN: not dualj run %S/Inputs/exact-class-domain-execution.duj 2>&1 | FileCheck %s --check-prefix=EXEC-HOLD
// EXEC-CHECK: {{.*}}exact-class-domain-execution.duj: check OK
// EXEC-HOLD: {{.*}}exact-class-domain-execution.duj: valid source, but reference engine cannot execute this entry
// EXEC-HOLD: UnsupportedRuntimeType
// EXEC-HOLD-NOT: execution Normal

// The D3 fork-absorption program: Valid, not executable.
// RUN: dualj check %S/Inputs/exact-class-domain-fork.duj | FileCheck %s --check-prefix=FORK-CHECK
// RUN: not dualj run %S/Inputs/exact-class-domain-fork.duj 2>&1 | FileCheck %s --check-prefix=FORK-HOLD
// FORK-CHECK: {{.*}}exact-class-domain-fork.duj: check OK
// FORK-HOLD: {{.*}}exact-class-domain-fork.duj: valid source, but reference engine cannot execute this entry
// FORK-HOLD: UnsupportedRuntimeType
// FORK-HOLD-NOT: execution Normal

// Ordinary already-supported programs remain ready EXACTLY as before:
// Gate D did not touch their readiness.
// RUN: dualj run %S/../../examples/arithmetic.duj | FileCheck %s --check-prefix=ORDINARY
// ORDINARY: {{.*}}arithmetic.duj: execution Normal
