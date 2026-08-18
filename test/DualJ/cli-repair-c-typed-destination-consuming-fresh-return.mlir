// RUN: dualj check %S/Inputs/repair-c-typed-destination-consuming-fresh-return.duj | FileCheck %s --check-prefix=CHECK
// RUN: dualj run %S/Inputs/repair-c-typed-destination-consuming-fresh-return.duj | FileCheck %s --check-prefix=EXEC
// CHECK-NOT: binding alias is rooted in a consumed value
// CHECK: {{.*}}repair-c-typed-destination-consuming-fresh-return.duj: check OK
// EXEC-NOT: binding alias is rooted in a consumed value
// EXEC: 41
// EXEC-NEXT: {{.*}}repair-c-typed-destination-consuming-fresh-return.duj: execution Normal
