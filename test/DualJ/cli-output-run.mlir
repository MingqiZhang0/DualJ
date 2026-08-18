// RUN: dualj run %S/../../examples/output.duj | FileCheck %s
// Real program stdout happens during execution and precedes tool status.
// CHECK: 55
// CHECK: {{.*}}output.duj: execution Normal
// CHECK: execution time: {{[0-9]+\.[0-9][0-9][0-9] (ns|μs|ms|s)}}
