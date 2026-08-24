// RUN: not dualj check %S/../../examples/does-not-exist.duj 2>&1 | FileCheck %s
// RUN: not dualj run %S/../../examples/does-not-exist.duj 2>&1 | FileCheck %s
// CHECK: {{.*}}does-not-exist.duj: error: cannot load source file: no such file
// No semantic diagnostic may be fabricated for a missing file,
// and no execution-timing line may appear (execution never started).
// CHECK-NOT: : error: callable
// CHECK-NOT: execution time:
// CHECK-NOT: total run time:
