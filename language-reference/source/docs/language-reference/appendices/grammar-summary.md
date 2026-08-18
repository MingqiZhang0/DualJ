---
title: Grammar Summary
applies_to: "0.0.1"
document_kind: language-reference-grammar
---

# Grammar Summary

Applies to: **DualJ 0.0.1**

This is a compact descriptive grammar summary. Semantic validity is defined by the referenced pages; parser recognition alone is not a validity certificate.

```text
program              := statement*

statement            := function-declaration
                       | struct-declaration
                       | if-statement
                       | return-statement
                       | result-handling-statement
                       | discard-statement
                       | for-statement              # semantics Not-0.0.1
                       | while-statement
                       | break-statement
                       | continue-statement
                       | variable-declaration
                       | assignment
                       | compound-assignment
                       | increment-statement
                       | expression

function-declaration := "function" name "(" parameter-list? ")"
                         "->" function-result-contract separator body "end"

function-result-contract := result-alternative ("?" result-alternative)*
result-alternative       := type ("!")?

parameter-list       := parameter ("," parameter)*
parameter            := ("consuming")? type parameter-name
parameter-name       := identifier | quantity-variable
                         # each parameter repeats its OWN TypeExpr;
                         # grouped shorthand (Int64 a, b) is invalid

struct-declaration   := "struct" type-name separator field-line* "end"
field-line           := type field-name ("," field-name)* separator
                         # one TypeExpr per line; field order preserved;
                         # field initializers are not a 0.0.1 form

if-statement         := "if" expression separator body
                         ("else" separator body)? "end"

while-statement      := "while" expression separator body "end"
                       | "while" assignment ";" expression separator body "end"
                         # the header initializer stays assignment-only:
                         # no typed-declaration / compound / increment
                         # initializer forms exist

for-statement        := "for" name "in" expression separator body "end"
                         # grammar-recognized; usable semantics Not-0.0.1

return-statement     := "return" expression?

result-handling-statement := "handle" callable-invocation separator
                             result-case+ "end"
result-case          := "case" result-alternative identifier? separator body

discard-statement    := "discard" expression
                       | "discard" separator body "end"

variable-declaration := type declarator ("," declarator)*
declarator           := declaration-name ("=" expression)?
declaration-name     := identifier | quantity-variable
                         # ONE TypeExpr per statement; each declarator is
                         # an independent declaration event, left-to-right
assignment           := identifier "=" expression
                         # quantity-variable declaration/parameter/read forms
                         # are documented separately; this summary does not
                         # infer additional quantity assignment semantics.

compound-assignment  := compound-target compound-op expression
compound-op          := "+=" | "-=" | "*=" | "/="
increment-statement  := increment-target ("++" | "--")
compound-target      := identifier | quantity-variable
increment-target     := identifier | quantity-variable
                         # ordinary binding targets only; statement-only
                         # forms with Unit outward result; \= does not
                         # exist; prefix/chained increment is absent

expression           := primary
                       | expression binary-op expression
                       | expression "." name

primary              := integer-literal
                       | float-literal
                       | bool-literal
                       | string-literal
                       | "()"
                       | name
                       | call
                       | nominal-construction
                       | quantity-occurrence
                       | try-result-expression
                       | "(" expression ")"

quantity-occurrence  := quantity-variable
                       | quantity-element-reference     # Not-0.0.1 semantics
                       | quantity-iteration-reference   # Not-0.0.1 semantics
quantity-variable    := "\\cmd" | "\\cmd_{d}"

call                 := name "(" argument-list? ")"
callable-invocation  := call
try-result-expression := "try" callable-invocation
argument-list        := argument ("," argument)*
argument             := expression
                       | "consuming" name

nominal-construction := type-name "(" field-clause-list? ")"
field-clause-list    := field-clause ("," field-clause)*
field-clause         := name "=" expression

binary-op            := "+" | "-" | "*" | "/" | "<" | "<=" | "==" | "!=" | "\\"
                         # "\\" has no authorized 0.0.1 operator semantics
```

The pre-0.0.1 colon-typed declaration spelling (`name : Type` in statement, parameter, or struct-field position) is removed source and reports a dedicated invalid-syntax diagnostic; it appears in no production above.

Quantity occurrence suffix grammar and lexical restrictions are documented in [Quantity Symbols](../expressions/quantity-symbols.md).

The exact parser accepts some syntactic shapes that later semantic analysis rejects or marks unavailable; the canonical semantic pages always take precedence over interpreting this grammar as feature support.
