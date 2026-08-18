// RUN: dualj check %S/Inputs/typed_while_minimal.duj | FileCheck %s --check-prefix=MIN-CHECK
// RUN: dualj run %S/Inputs/typed_while_minimal.duj | FileCheck %s --check-prefix=MIN-EXEC
// RUN: dualj check %S/Inputs/typed_while_arithmetic.duj | FileCheck %s --check-prefix=ARITH-CHECK
// RUN: dualj run %S/Inputs/typed_while_arithmetic.duj | FileCheck %s --check-prefix=ARITH-EXEC
// RUN: dualj check %S/Inputs/typed_while_nested.duj | FileCheck %s --check-prefix=NEST-CHECK
// RUN: dualj run %S/Inputs/typed_while_nested.duj | FileCheck %s --check-prefix=NEST-EXEC
// RUN: not dualj check %S/Inputs/typed_while_scope_leak_invalid.duj 2>&1 | FileCheck %s --check-prefix=LEAK
// Typed initialized while `while Int64 i = 0; i < 2`: the one-time typed
// header initializer creates its binding in the dedicated WhileHeader
// loop scope, so the SAME authoritative BindingId resolves in the
// condition and the body, mutation flows through the frozen increment
// authority, and the binding dies with the loop scope.
// MIN-CHECK: {{.*}}typed_while_minimal.duj: check OK
// MIN-EXEC: 0
// MIN-EXEC: 1
// MIN-EXEC: {{.*}}typed_while_minimal.duj: execution Normal
// The arithmetic form closes the operator/runtime path too, not just
// identifier lookup.
// ARITH-CHECK: {{.*}}typed_while_arithmetic.duj: check OK
// ARITH-EXEC: 2
// ARITH-EXEC: 4
// ARITH-EXEC: 6
// ARITH-EXEC: {{.*}}typed_while_arithmetic.duj: execution Normal
// Nested form: the outer initializer binding i stays visible in the
// inner body, the inner initializer binding j owns its own loop scope
// (declared inside structured control, authorized through the abstract
// flow lane), and j never pollutes the outer scope.
// NEST-CHECK: {{.*}}typed_while_nested.duj: check OK
// NEST-EXEC: 1
// NEST-EXEC: 2
// NEST-EXEC: 3
// NEST-EXEC: 2
// NEST-EXEC: 4
// NEST-EXEC: 6
// NEST-EXEC: 3
// NEST-EXEC: 6
// NEST-EXEC: 9
// NEST-EXEC: {{.*}}typed_while_nested.duj: execution Normal
// The header binding must NOT leak past the loop: using i after the
// loop stays source-invalid.
// LEAK: error: identifier has no resolved source binding
