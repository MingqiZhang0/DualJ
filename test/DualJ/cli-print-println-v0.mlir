// N2 Gate B: print/println end-to-end through real .duj source. The
// byte laws are USER-FROZEN: print appends NOTHING; println appends
// exactly ONE LF; print("a\n") is output-equivalent to println("a").
// od renders the byte stream; program output precedes the tool status
// line, so the status path byte 2F ('/') directly after the program
// bytes proves nothing was appended.

// RUN: dualj check %S/Inputs/print-law-abcd.duj | FileCheck %s --check-prefix=CHECK-OK
// RUN: dualj run %S/Inputs/print-law-abcd.duj | od -An -tx1 | FileCheck %s --check-prefix=ABCD
// CHECK-OK: {{.*}}print-law-abcd.duj: check OK
// ABCD: 41 42 43 0a 44 2f

// The newline-law equivalence: print("a\n") and println("a") emit the
// identical byte prefix 61 0A, followed immediately by the tool status.
// RUN: dualj run %S/Inputs/print-law-newline-a.duj | od -An -tx1 | FileCheck %s --check-prefix=LAW-A
// RUN: dualj run %S/Inputs/println-law-newline-b.duj | od -An -tx1 | FileCheck %s --check-prefix=LAW-B
// LAW-A: 61 0a 2f
// LAW-B: 61 0a 2f

// Value presentation through print: 42, -7, true, false\n, hello, then
// println("") contributes exactly one LF before the status line.
// RUN: dualj check %S/Inputs/print-values.duj | FileCheck %s --check-prefix=VALUES-CHECK
// RUN: dualj run %S/Inputs/print-values.duj | FileCheck %s --check-prefix=VALUES
// VALUES-CHECK: {{.*}}print-values.duj: check OK
// VALUES: 42-7
// VALUES-NEXT: truefalse
// VALUES-NEXT: hello
// VALUES-NEXT: {{.*}}print-values.duj: execution Normal

// Non-printable arguments are rejected at SOURCE analysis: the program
// never reaches execution, and the diagnostic names the law.
// RUN: not dualj check %S/Inputs/print-not-printable.duj 2>&1 | FileCheck %s --check-prefix=NOTPRINT
// NOTPRINT: print/println argument type is not printable in v0
// NOTPRINT-NOT: execution Normal

// Gate B.1: println_int is REMOVED from the Standard Environment — it
// fails source analysis as an unresolved callable (its external identity
// 1 is retired and reserved, never reused). The spelling is not a
// keyword: a user-declared println_int shadows normally (see
// PrintExecutionTest).
// RUN: not dualj check %S/Inputs/println-int-removed.duj 2>&1 | FileCheck %s --check-prefix=REMOVED
// REMOVED: error: external callable declaration was not resolved
// REMOVED-NOT: execution Normal
