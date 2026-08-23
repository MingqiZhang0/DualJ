// RUN: dualj check %S/../../examples/result_alternatives_v0.duj | FileCheck %s --check-prefix=CHECK
// RUN: dualj run %S/../../examples/result_alternatives_v0.duj | FileCheck %s --check-prefix=EXEC
// RUN: dualj run %S/../../examples/result_alternatives_order.duj | FileCheck %s --check-prefix=ORDER
// ORDER certifies EO-0 for both call arguments and eager binary siblings:
// propagation after middle prints 1,2 and suppresses last/callee (3,4).
// CHECK: {{.*}}result_alternatives_v0.duj: check OK
// EXEC: value = 42
// EXEC-NEXT: error = bad
// EXEC-NEXT: forwarded = 42
// EXEC: {{.*}}result_alternatives_v0.duj: execution Normal
// ORDER: 1
// ORDER-NEXT: 2
// ORDER-NEXT: 1
// ORDER-NEXT: 2
// ORDER-NOT: 3
// ORDER-NOT: 4
// ORDER: {{.*}}result_alternatives_order.duj: execution Normal
