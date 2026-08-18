// RUN: dualj check %S/Inputs/handle-protocol-boundary.duj | FileCheck %s --check-prefix=CHECK
// RUN: dualj run %S/Inputs/handle-protocol-boundary.duj | FileCheck %s --check-prefix=EXEC
// CHECK: {{.*}}handle-protocol-boundary.duj: check OK
// EXEC: 42
// EXEC-NEXT: 42
// EXEC-NEXT: 42
// EXEC-NEXT: 7
// EXEC-NEXT: {{.*}}handle-protocol-boundary.duj: execution Normal
