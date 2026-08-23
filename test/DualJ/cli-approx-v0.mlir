// Approximation Gate: approx.float32 / approx.float64 end-to-end.
// approx.* is the explicit EXACT -> APPROXIMATE boundary; the exact
// source value is observed and unchanged. Int64 approximation is
// backend-independent (DualJ-owned integer conversion).

// Int64 approx works in BOTH backend configurations.
// RUN: dualj check %S/Inputs/approx-int64.duj | FileCheck %s --check-prefix=INT-CHECK
// RUN: dualj run %S/Inputs/approx-int64.duj | FileCheck %s --check-prefix=INT
// INT-CHECK: {{.*}}approx-int64.duj: check OK
// INT: 42
// INT-NEXT: 16777216{{.*}}approx-int64.duj: execution Normal

// No implicit exact -> float conversion: assignment of an Int64 to a
// Float64 binding is rejected at source analysis.
// RUN: not dualj check %S/Inputs/approx-implicit-rejected.duj 2>&1 | FileCheck %s --check-prefix=IMPLICIT
// IMPLICIT: error
// IMPLICIT-NOT: execution Normal

// approx is not a cast: a Float64 argument (approximate -> approximate)
// is rejected.
// RUN: not dualj check %S/Inputs/approx-approximate-input-rejected.duj 2>&1 | FileCheck %s --check-prefix=APPROXIN
// APPROXIN: approx.* requires one exact numeric argument
// APPROXIN-NOT: execution Normal
