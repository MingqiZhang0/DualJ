// RUN: dualj run %S/../../examples/hello.duj | FileCheck %s
// Real String program stdout precedes tool status.
// CHECK: Hello from DualJ
// CHECK: {{.*}}hello.duj: execution Normal
// CHECK: execution time: {{[0-9]+\.[0-9][0-9][0-9] (ns|μs|ms|s)}} | total run time: {{[0-9]+\.[0-9][0-9][0-9] (ns|μs|ms|s)}}{{$}}
