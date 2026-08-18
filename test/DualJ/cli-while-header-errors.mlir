// RUN: not dualj check %S/Inputs/while_strict_bool_invalid.duj 2>&1 | FileCheck %s --check-prefix=BOOL
// RUN: not dualj check %S/Inputs/while_malformed_missing_condition.duj 2>&1 | FileCheck %s --check-prefix=COND
// RUN: not dualj check %S/Inputs/while_malformed_missing_initializer.duj 2>&1 | FileCheck %s --check-prefix=INIT
// RUN: not dualj check %S/Inputs/while_malformed_double_semicolon.duj 2>&1 | FileCheck %s --check-prefix=DOUBLE
// The strict-Bool failure belongs to ordinary semantic analysis.
// BOOL: error: while condition must normally produce Bool
// Malformed headers fail cleanly; none is recovered into another form.
// COND: error: expected source expression
// INIT: error: expected source expression
// DOUBLE: error: expected source expression
