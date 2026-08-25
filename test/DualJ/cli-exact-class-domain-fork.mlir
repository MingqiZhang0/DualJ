// Gate D (D3): target-domain absorption of unresolved exact
// classification forks (exact backend only). The SAME fork expression
// lands in the declared {Rational, Irrational} domain and commits its
// actual class at runtime; ordinary contexts keep the frozen rejection.
// REQUIRES: exact-backend
// RUN: dualj check %S/Inputs/exact-class-domain-fork.duj | FileCheck %s --check-prefix=CHECK-OK
// RUN: dualj run %S/Inputs/exact-class-domain-fork.duj | FileCheck %s --check-prefix=EXEC
// CHECK-OK: {{.*}}exact-class-domain-fork.duj: check OK
// EXEC: Q 2
// EXEC-NEXT: I sqrt(6)
// EXEC-NEXT: {{.*}}exact-class-domain-fork.duj: execution Normal

// The SAME unresolved fork remains rejected in an ordinary context:
// the expected type of a declaration must not filter it.
// RUN: not dualj check %S/Inputs/numeric-classification-fork-ordinary-context.duj 2>&1 | FileCheck %s --check-prefix=ORDINARY
// ORDINARY: error: unresolved result computation cannot initialize an ordinary binding
