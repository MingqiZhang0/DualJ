// N1.4/N1.5 (backend ON only): exact value construction and the full
// source-to-handle numeric classification fork execution.
// REQUIRES: exact-backend

// Exact construction executes: sqrt(2) commits Irrational, sqrt(4)
// commits Rational.
// RUN: dualj check %S/Inputs/exact-sqrt-construction.duj | FileCheck %s --check-prefix=SQRT-CHECK
// RUN: dualj run %S/Inputs/exact-sqrt-construction.duj | FileCheck %s --check-prefix=SQRT-EXEC
// SQRT-CHECK: {{.*}}exact-sqrt-construction.duj: check OK
// SQRT-EXEC: {{.*}}exact-sqrt-construction.duj: execution Normal

// The full fork chain end to end: sqrt(2)*sqrt(2) -> exact 2 ->
// Rational evidence -> Rational case; sqrt(2)*sqrt(3) -> exact sqrt(6)
// -> Irrational evidence -> Irrational case.
// RUN: dualj check %S/Inputs/exact-fork-branches.duj | FileCheck %s --check-prefix=FORK-CHECK
// RUN: dualj run %S/Inputs/exact-fork-branches.duj | FileCheck %s --check-prefix=FORK-EXEC
// FORK-CHECK: {{.*}}exact-fork-branches.duj: check OK
// FORK-EXEC: 2
// FORK-EXEC-NEXT: 1
// FORK-EXEC-NEXT: {{.*}}exact-fork-branches.duj: execution Normal

// The N1 not-executable fixture now EXECUTES with the backend: backend
// availability changes Executable/Ready, never Valid.
// RUN: dualj check %S/Inputs/numeric-classification-fork-not-executable.duj | FileCheck %s --check-prefix=LIFT-CHECK
// RUN: dualj run %S/Inputs/numeric-classification-fork-not-executable.duj | FileCheck %s --check-prefix=LIFT-EXEC
// LIFT-CHECK: {{.*}}numeric-classification-fork-not-executable.duj: check OK
// LIFT-EXEC: {{.*}}numeric-classification-fork-not-executable.duj: execution Normal
