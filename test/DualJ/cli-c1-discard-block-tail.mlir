// C-1 closeout regression: discard BLOCK form in tail position of a
// Unit-typed function must be semantically valid, executable, and
// complete as Unit (never an internal engine fault).
// RUN: dualj check %S/Inputs/c1_discard_block_tail.duj | FileCheck %s --check-prefix=CHECK-OK
// RUN: dualj run %S/Inputs/c1_discard_block_tail.duj | FileCheck %s
// CHECK-OK: {{.*}}c1_discard_block_tail.duj: check OK
// CHECK: {{.*}}c1_discard_block_tail.duj: execution Normal
// CHECK: execution time: {{[0-9]+\.[0-9][0-9][0-9] (ns|μs|ms|s)}} | total run time: {{[0-9]+\.[0-9][0-9][0-9] (ns|μs|ms|s)}}{{$}}
// CHECK-NOT: fault
