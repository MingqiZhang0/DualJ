// RUN: dualj check %S/../../examples/message.duj | FileCheck %s --check-prefix=CHECK-OK
// RUN: dualj run %S/../../examples/message.duj | FileCheck %s
// CHECK-OK: {{.*}}message.duj: check OK
// literal -> runtime String -> binding -> println reads (twice).
// CHECK: Hello from DualJ
// CHECK: Hello from DualJ
// CHECK: {{.*}}message.duj: execution Normal
