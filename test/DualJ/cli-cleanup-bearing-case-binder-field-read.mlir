// RUN: dualj check %S/Inputs/cleanup-bearing-case-binder-field-read.duj | FileCheck %s --check-prefix=CHECK-OK
// RUN: not dualj run %S/Inputs/cleanup-bearing-case-binder-field-read.duj 2>&1 | FileCheck %s
// TD-10: a cleanup-bearing nominal (String field) as a result-alternative
// payload bound by a handle case binder is fully valid at the semantic
// layer, and the reference engine fails closed at the frozen preparation
// authority — String struct fields have no aggregate Copy/Move/cleanup
// runtime authority yet. This pins the EXPLICIT deferred capability
// boundary: check OK, run NotExecutable (exit 5), precise reason.
// CHECK-OK: {{.*}}cleanup-bearing-case-binder-field-read.duj: check OK
// CHECK: {{.*}}cleanup-bearing-case-binder-field-read.duj: valid source, but reference engine cannot execute this entry
// CHECK: UnsupportedRuntimeStruct
// CHECK-NOT: execution Normal
