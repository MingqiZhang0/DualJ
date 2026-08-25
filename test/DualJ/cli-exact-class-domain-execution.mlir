// Gate D (D2): persistent exact-classification binding U/Q/I execution
// (exact backend only): U -> Q -> I -> Q transitions with the active
// class derived from the authoritative store type at every
// elimination. Backend OFF stays Valid + NotExecutable (covered by
// cli-exact-class-declaration-not-executable.mlir).
// REQUIRES: exact-backend
// RUN: dualj check %S/Inputs/exact-class-domain-execution.duj | FileCheck %s --check-prefix=CHECK-OK
// RUN: dualj run %S/Inputs/exact-class-domain-execution.duj | FileCheck %s --check-prefix=EXEC
// CHECK-OK: {{.*}}exact-class-domain-execution.duj: check OK
// EXEC: Q 2
// EXEC-NEXT: I sqrt(2)
// EXEC-NEXT: Q 3
// EXEC-NEXT: {{.*}}exact-class-domain-execution.duj: execution Normal
