// RUN: not dualj run %S/../../examples/invalid.duj 2>&1 | FileCheck %s
// CHECK: {{.*}}invalid.duj:10:13: error: canonical callable signature mismatch
// The executor must not be entered for invalid source.
// CHECK-NOT: execution Normal
// CHECK-NOT: execution time:
// CHECK-NOT: total run time:
// CHECK-NOT: reference engine fault
