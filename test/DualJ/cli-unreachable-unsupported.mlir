// RUN: dualj check %S/../../examples/unreachable_unsupported.duj | FileCheck %s --check-prefix=CHECK-OK
// RUN: dualj run %S/../../examples/unreachable_unsupported.duj | FileCheck %s --check-prefix=CHECK-EXEC
// CHECK-OK: {{.*}}unreachable_unsupported.duj: check OK
// CHECK-EXEC: {{.*}}unreachable_unsupported.duj: execution Normal
