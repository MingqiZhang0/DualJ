// RUN: dualj check %S/Inputs/repair-a-result-case-binder.duj | FileCheck %s --check-prefix=CHECK
// RUN: dualj run %S/Inputs/repair-a-result-case-binder.duj | FileCheck %s --check-prefix=EXEC
// CHECK-NOT: AnalysisIncomplete
// CHECK: {{.*}}repair-a-result-case-binder.duj: check OK
// EXEC-NOT: AnalysisIncomplete
// EXEC: 42
// EXEC-NEXT: {{.*}}repair-a-result-case-binder.duj: execution Normal
