// RUN: not dualj check %S/../../examples/invalid.duj 2>&1 | FileCheck %s
// CHECK: {{.*}}invalid.duj:10:13: error: canonical callable signature mismatch
// TD-04: the primary body diagnostic must NOT be followed by a causally
// downstream formation-stage "knowledge-incomplete" cascade.
// CHECK-NOT: knowledge-incomplete
