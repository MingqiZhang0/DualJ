// RUN: dualj check %S/Inputs/repair-b-branch-local-nominal-construction.duj | FileCheck %s --check-prefix=CHECK
// RUN: dualj run %S/Inputs/repair-b-branch-local-nominal-construction.duj | FileCheck %s --check-prefix=EXEC
// CHECK-NOT: AnalysisIncomplete
// CHECK: {{.*}}repair-b-branch-local-nominal-construction.duj: check OK
// EXEC-NOT: AnalysisIncomplete
// EXEC: 42
// EXEC-NEXT: 1
// EXEC-NEXT: {{.*}}repair-b-branch-local-nominal-construction.duj: execution Normal
