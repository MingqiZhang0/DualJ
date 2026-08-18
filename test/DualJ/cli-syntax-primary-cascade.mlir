// RUN: not dualj check %S/Inputs/syntax-primary-cascade.duj 2>&1 | FileCheck %s
// TD-04: the syntax primary is reported; the semantic stages must NOT pile
// on causally downstream completeness cascades (knowledge-incomplete,
// coverage-incomplete, missing provisional contract, flow authority).
// CHECK: error: function is missing end
// CHECK-NOT: knowledge-incomplete
// CHECK-NOT: source result coverage is incomplete
// CHECK-NOT: no complete provisional contract
// CHECK-NOT: no complete source flow authority
