// RUN: not dualj check %S/Inputs/string_unknown_escape.duj 2>&1 | FileCheck %s --check-prefix=ESCAPE
// RUN: not dualj check %S/Inputs/string_unterminated.duj 2>&1 | FileCheck %s --check-prefix=UNTERM
// RUN: not dualj check %S/Inputs/string_type_mismatch.duj 2>&1 | FileCheck %s --check-prefix=TYPE
// RUN: not dualj check %S/Inputs/string_concat.duj 2>&1 | FileCheck %s --check-prefix=CONCAT
// RUN: not dualj check %S/Inputs/string_raw_newline.duj 2>&1 | FileCheck %s --check-prefix=NEWLINE
// RUN: not dualj check %S/Inputs/string_bad_utf8.duj 2>&1 | FileCheck %s --check-prefix=UTF8
// ESCAPE: error: unknown escape sequence in string literal
// UNTERM: error: string literal is missing its closing quote
// Gate B.1: with println_int retired, the println arity/type
// failure surface is the intrinsic printability diagnostic.
// TYPE: error: print/println argument type is not printable in v0
// CONCAT: error: String has no binary operators in v0
// NEWLINE: error: string literal cannot span a physical source line
// UTF8: error: string literal payload is not valid UTF-8
