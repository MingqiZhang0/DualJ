// RUN: dualj run %S/../../examples/first.duj | FileCheck %s
// CHECK: {{.*}}first.duj: execution Normal
// CHECK: execution time: {{[0-9]+\.[0-9][0-9][0-9] (ns|μs|ms|s)}} | total run time: {{[0-9]+\.[0-9][0-9][0-9] (ns|μs|ms|s)}}{{$}}
