// RUN: dualj check %S/Inputs/while-loop-local-nominal-field-read.duj | FileCheck %s --check-prefix=CHECK-READ
// RUN: dualj run %S/Inputs/while-loop-local-nominal-field-read.duj | FileCheck %s --check-prefix=EXEC
// RUN: dualj check %S/Inputs/while-loop-local-nominal-no-field-read.duj | FileCheck %s --check-prefix=CHECK-DECL
// Regression pair: a nominal declared inside a loop body deliberately has
// no concrete representative binding (the abstract flow lane owns the
// fixed point there). Field projection on such a binding must classify
// from the authoritative flow fact and program type context — not fail
// closed into a coverage-only error. The no-read sibling pins the
// contrast: declaration alone was always accepted.
// CHECK-READ: {{.*}}while-loop-local-nominal-field-read.duj: check OK
// EXEC: 0
// EXEC-NEXT: {{.*}}while-loop-local-nominal-field-read.duj: execution Normal
// CHECK-DECL: {{.*}}while-loop-local-nominal-no-field-read.duj: check OK
