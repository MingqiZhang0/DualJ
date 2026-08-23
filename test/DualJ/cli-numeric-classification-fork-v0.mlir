// 0.0.2: the fork example now EXECUTES the fork from main, so it
// requires the exact backend (backend OFF: Valid + NotExecutable,
// covered by cli-numeric-classification-fork-not-executable.mlir).
// REQUIRES: exact-backend
// RUN: dualj check %S/../../examples/numeric_classification_fork.duj | FileCheck %s --check-prefix=CHECK-OK
// RUN: dualj run %S/../../examples/numeric_classification_fork.duj | FileCheck %s --check-prefix=CHECK-EXEC
// sqrt(2)*sqrt(2) is exactly 2 (Rational branch); sqrt(2)*sqrt(3) is
// exactly sqrt(6) (Irrational branch). Exact presentation, never a
// decimal approximation.
// CHECK-OK: {{.*}}numeric_classification_fork.duj: check OK
// CHECK-EXEC: rational: 2
// CHECK-EXEC-NEXT: irrational: sqrt(6)
// CHECK-EXEC-NEXT: {{.*}}numeric_classification_fork.duj: execution Normal

// An unresolved fork is rejected in every ordinary value context; the
// expected type of a declaration must not filter it.
// RUN: not dualj check %S/Inputs/numeric-classification-fork-ordinary-context.duj 2>&1 | FileCheck %s --check-prefix=ORDINARY
// ORDINARY: error: unresolved result computation cannot initialize an ordinary binding

// A genuine two-NORMAL fork must not collapse through try.
// RUN: not dualj check %S/Inputs/numeric-classification-fork-try.duj 2>&1 | FileCheck %s --check-prefix=TRY
// TRY: error: try requires exactly one NORMAL result alternative

// Numeric v0 forks carry no ERROR role; direct forwarding into one
// mismatches the canonical role target.
// RUN: not dualj check %S/Inputs/numeric-classification-fork-error-role.duj 2>&1 | FileCheck %s --check-prefix=ERROR-ROLE
// ERROR-ROLE: error: tail direct forwarding requires exact canonical payload and role targets
