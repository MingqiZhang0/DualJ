// RUN: dualj check %S/Inputs/repair-d-loop-nominal-context.duj | FileCheck %s --check-prefix=CHECK
// RUN: dualj run %S/Inputs/repair-d-loop-nominal-context.duj | FileCheck %s --check-prefix=EXEC
// CHECK-NOT: finite source loop state did not converge monotonically
// CHECK: {{.*}}repair-d-loop-nominal-context.duj: check OK
// EXEC-NOT: finite source loop state did not converge monotonically
// EXEC: 42
// EXEC-NEXT: {{.*}}repair-d-loop-nominal-context.duj: execution Normal
