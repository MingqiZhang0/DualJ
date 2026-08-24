// RUN: dualj run %S/../../examples/output.duj | FileCheck %s
// Real program stdout happens during execution and precedes tool status.
// CHECK: sum_to(10) = 55
// CHECK: {{.*}}output.duj: execution Normal
// CHECK: execution time: {{[0-9]+\.[0-9][0-9][0-9] (ns|μs|ms|s)}} | total run time: {{[0-9]+\.[0-9][0-9][0-9] (ns|μs|ms|s)}}{{$}}
