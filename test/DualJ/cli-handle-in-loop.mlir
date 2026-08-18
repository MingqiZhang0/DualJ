// RUN: dualj check %S/Inputs/handle-in-loop.duj | FileCheck %s --check-prefix=CHECK
// RUN: dualj run %S/Inputs/handle-in-loop.duj | FileCheck %s --check-prefix=EXEC
// H-07: the frozen `handle` surface works inside a loop body, including the
// two-clause while form; iteration and per-iteration case dispatch compose.
// CHECK: {{.*}}handle-in-loop.duj: check OK
// EXEC: 3
// EXEC-NEXT: {{.*}}handle-in-loop.duj: execution Normal
