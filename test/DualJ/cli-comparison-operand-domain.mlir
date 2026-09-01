// 0.0.3 comparison-operand domain (DLR operator matrix): comparisons are
// authorized only for Int64/Float64 (executable) and Bool/VectorFloat64/
// nominal Struct (language-valid, NotExec). Float32 and TypeInfo have no
// comparison operators; they fail closed as ordinary source-invalid
// operand-type errors, exactly like String.
// RUN: not dualj check %S/Inputs/comparison_float32_eq.duj 2>&1 | FileCheck %s --check-prefix=F32EQ
// RUN: not dualj check %S/Inputs/comparison_float32_lt.duj 2>&1 | FileCheck %s --check-prefix=F32LT
// RUN: not dualj check %S/Inputs/comparison_typeinfo_eq.duj 2>&1 | FileCheck %s --check-prefix=TYPEINFO
// F32EQ: error: Float32 has no comparison operators in v0
// F32LT: error: Float32 has no comparison operators in v0
// TYPEINFO: error: TypeInfo has no comparison operators in v0
