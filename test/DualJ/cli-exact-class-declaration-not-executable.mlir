// Gate D (D1) execution boundary (backend OFF only): the persistent
// exact-classification declaration is source-expressible and Valid;
// without the optional exact backend the preparation authority fails
// closed - the exact-real classes have no runtime representation.
// REQUIRES: no-exact-backend
// RUN: dualj check %S/Inputs/exact-class-declaration.duj | FileCheck %s --check-prefix=HOLD-CHECK
// RUN: not dualj run %S/Inputs/exact-class-declaration.duj 2>&1 | FileCheck %s --check-prefix=HOLD
// HOLD-CHECK: {{.*}}exact-class-declaration.duj: check OK
// HOLD: {{.*}}exact-class-declaration.duj: valid source, but reference engine cannot execute this entry
// HOLD: UnsupportedRuntimeType
// HOLD-NOT: execution Normal
