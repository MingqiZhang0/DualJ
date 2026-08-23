// N1 execution gate (backend OFF only): an uninitialized Irrational
// declaration is source-expressible, Valid, and reachable; without the
// optional exact backend the preparation authority fails closed —
// exact-real classification classes have no runtime representation
// (every finite binary float is rational, so Float64 can never be exact
// Irrational authority).
// REQUIRES: no-exact-backend
// RUN: dualj check %S/Inputs/numeric-classification-fork-not-executable.duj | FileCheck %s --check-prefix=HOLD-CHECK
// RUN: not dualj run %S/Inputs/numeric-classification-fork-not-executable.duj 2>&1 | FileCheck %s --check-prefix=HOLD
// HOLD-CHECK: {{.*}}numeric-classification-fork-not-executable.duj: check OK
// HOLD: {{.*}}numeric-classification-fork-not-executable.duj: valid source, but reference engine cannot execute this entry
// HOLD: UnsupportedRuntimeType
// HOLD-NOT: execution Normal

// The fork EXAMPLE executes its fork from main (0.0.2): backend OFF
// keeps it source-Valid and honestly NotExecutable.
// RUN: dualj check %S/../../examples/numeric_classification_fork.duj | FileCheck %s --check-prefix=FORK-HOLD-CHECK
// RUN: not dualj run %S/../../examples/numeric_classification_fork.duj 2>&1 | FileCheck %s --check-prefix=FORK-HOLD
// FORK-HOLD-CHECK: {{.*}}numeric_classification_fork.duj: check OK
// FORK-HOLD: {{.*}}numeric_classification_fork.duj: valid source, but reference engine cannot execute this entry
// FORK-HOLD-NOT: execution Normal
