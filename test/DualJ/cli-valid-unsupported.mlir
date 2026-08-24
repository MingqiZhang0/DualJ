// RUN: dualj check %S/../../examples/unsupported.duj | FileCheck %s --check-prefix=CHECK-OK
// RUN: not dualj run %S/../../examples/unsupported.duj 2>&1 | FileCheck %s
// CHECK-OK: {{.*}}unsupported.duj: check OK
// CHECK: {{.*}}unsupported.duj: valid source, but reference engine cannot execute this entry
// CHECK: {{.*}}unsupported.duj:1:1: error: not executable by reference engine: UnsupportedPrimitiveOperation: Int64 division is not supported
// Internal step-name hygiene regression: no development-step numbering
// may leak into user-facing diagnostics.
// CHECK-NOT: Step 240
// CHECK-NOT: Step240
// CHECK-NOT: step240
// CHECK-NOT: execution Normal
// CHECK-NOT: execution time:
// CHECK-NOT: total run time:
