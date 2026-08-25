// Gate D (D1): the dedicated persistent exact-classification
// declaration `Rational ? Irrational x` (either spelling order) is ONE
// canonical declared domain {Rational, Irrational}. It is a contextual
// declaration form only - never a general union TypeExpr grammar.
// RUN: dualj check %S/Inputs/exact-class-declaration.duj | FileCheck %s --check-prefix=CHECK-OK
// CHECK-OK: {{.*}}exact-class-declaration.duj: check OK

// Duplicate-class domains are rejected structurally.
// RUN: not dualj check %S/Inputs/exact-class-domain-duplicate.duj 2>&1 | FileCheck %s --check-prefix=DUPLICATE
// DUPLICATE: error: exact-classification declaration duplicates class 'Rational'; the declared domain is exactly Rational ? Irrational

// Arbitrary TypeExpr ? TypeExpr domains are rejected: no general union.
// RUN: not dualj check %S/Inputs/exact-class-domain-arbitrary.duj 2>&1 | FileCheck %s --check-prefix=ARBITRARY
// ARBITRARY: error: 'Int64 ? Float64' is not an exact-classification domain; the only declared domain is Rational ? Irrational

// U is an Empty slot, never a value: reading before the first
// assignment is rejected through the existing uninitialized-binding
// authority.
// RUN: not dualj check %S/Inputs/exact-class-read-uninitialized.duj 2>&1 | FileCheck %s --check-prefix=UNINITIALIZED
// UNINITIALIZED: error: source binding has not been initialized

// A value whose class is outside the declared domain is rejected
// (Int64 is not a domain member).
// RUN: not dualj check %S/Inputs/exact-class-domain-out-of-domain.duj 2>&1 | FileCheck %s --check-prefix=DOMAIN
// DOMAIN: error: assigned value's class is outside the declared Rational ? Irrational domain
