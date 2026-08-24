// RUN: dualj check %S/../../examples/fibonacci.duj | FileCheck %s --check-prefix=CHECK-OK
// RUN: dualj run %S/../../examples/fibonacci.duj | FileCheck %s --check-prefix=CHECK-EXEC
// CHECK-OK: {{.*}}fibonacci.duj: check OK
// Loop-local runtime declaration lifetime: `Int64 next = a + b` inside
// the while body re-declares into an Empty slot on every iteration, so
// fibonacci(10) evaluates to 55 instead of faulting with
// "declaration into an occupied slot". The canonical example also
// exercises the full TYPE-FIRST surface: multi-declarator
// `Int64 a = 0, b = 1, i = 0` and postfix `i++`. Real program stdout
// happens during execution and precedes tool status.
// CHECK-EXEC: fibonacci(10) = 55
// CHECK-EXEC: {{.*}}fibonacci.duj: execution Normal
// CHECK-EXEC: execution time: {{[0-9]+\.[0-9][0-9][0-9] (ns|μs|ms|s)}} | total run time: {{[0-9]+\.[0-9][0-9][0-9] (ns|μs|ms|s)}}{{$}}
