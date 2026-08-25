// Gate G1 keeps source meaning backend-independent while preserving Gate D's
// existing whole-callable exact-payload readiness firewall.
// REQUIRES: no-exact-backend
// RUN: dualj check %S/Inputs/type-observation.duj | FileCheck %s --check-prefix=CHECK
// RUN: not dualj run %S/Inputs/type-observation.duj 2>&1 | FileCheck %s --check-prefix=HOLD
// CHECK: {{.*}}type-observation.duj: check OK
// HOLD: {{.*}}type-observation.duj: valid source, but reference engine cannot execute this entry
// HOLD: UnsupportedRuntimeType
// HOLD-NOT: execution Normal
