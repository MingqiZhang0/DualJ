// Gate G1 observation surface: the dedicated stable-binding intrinsics see
// Empty without reading a payload, canonicalize exact Unclarified domains,
// and then report the RuntimeValueStore-authoritative present class.
// REQUIRES: exact-backend
// RUN: dualj check %S/Inputs/type-observation.duj | FileCheck %s --check-prefix=CHECK
// RUN: dualj run %S/Inputs/type-observation.duj | FileCheck %s --check-prefix=EXEC
// CHECK: {{.*}}type-observation.duj: check OK
// EXEC: Unclarified<Rational,Irrational>
// EXEC-NEXT: true
// EXEC-NEXT: true
// EXEC-NEXT: true
// EXEC-NEXT: true
// EXEC-NEXT: false
// EXEC-NEXT: Rational
// EXEC-NEXT: true
// EXEC-NEXT: false
// EXEC-NEXT: Irrational
// EXEC-NEXT: true
// EXEC-NEXT: {{.*}}type-observation.duj: execution Normal
