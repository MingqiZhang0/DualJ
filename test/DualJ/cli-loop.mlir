// RUN: dualj check %S/../../examples/sum_to.duj | FileCheck %s --check-prefix=CHECK-OK
// RUN: dualj run %S/../../examples/sum_to.duj | FileCheck %s --check-prefix=CHECK-EXEC
// CHECK-OK: {{.*}}sum_to.duj: check OK
// CHECK-EXEC: {{.*}}sum_to.duj: execution Normal
