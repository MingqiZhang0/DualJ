// RUN: dualj check %S/Inputs/handle-result-identifier.duj | FileCheck %s --check-prefix=CHECK
// RUN: dualj run %S/Inputs/handle-result-identifier.duj | FileCheck %s --check-prefix=EXEC
// RUN: not dualj check %S/Inputs/old-result-handler-invalid.duj 2>&1 | FileCheck %s --check-prefix=OLD
// RUN: not dualj check %S/Inputs/handle-keyword-binding-invalid.duj 2>&1 | FileCheck %s --check-prefix=RESERVED
// CHECK: {{.*}}handle-result-identifier.duj: check OK
// EXEC: 42
// EXEC-NEXT: {{.*}}handle-result-identifier.duj: execution Normal
// OLD: case has no matching handle statement
// RESERVED: expected a parameter name after the parameter type
