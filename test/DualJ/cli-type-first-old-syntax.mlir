// TYPE-FIRST 0.0.1: the pre-0.0.1 colon-typed declaration spelling is
// REMOVED source. No compatibility mode, no warning-then-accept, no
// automatic rewriting: the file must be rejected as invalid DualJ.
// RUN: not dualj check %S/Inputs/type_first_old_syntax.duj 2>&1 | FileCheck %s
// CHECK: {{.*}}type_first_old_syntax.duj:2:7: error: ':' declaration syntax (name : Type) is removed; DualJ declares bindings as 'Type name'
// RUN: not dualj run %S/Inputs/type_first_old_syntax.duj 2>&1 | FileCheck %s
// CHECK-NOT: execution Normal
// CHECK-NOT: execution time:
// CHECK-NOT: total run time:
