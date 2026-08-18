// RUN: not dualj check %S/Inputs/singleton-handle-invalid.duj 2>&1 | FileCheck %s
// CHECK: handle requires a nontrivial result protocol; an ordinary single-NORMAL call is used directly
// TD-04: the trivial-protocol primary must NOT be accompanied by a causally
// downstream "knowledge-incomplete" cascade.
// CHECK-NOT: knowledge-incomplete
