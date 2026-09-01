---
title: Grammar Summary
applies_to: "0.0.3"
document_kind: language-reference-grammar
---

# Grammar Summary

Applies to: **DualJ 0.0.3**

This is a compact descriptive grammar summary. Semantic validity is defined by the referenced pages; parser recognition alone is not a validity certificate.

```text
program              := statement*

statement            := function-declaration
                       | struct-declaration
                       | if-statement
                       | return-statement
                       | result-handling-statement
                       | classification-handling-statement
                       | discard-statement
                       | for-statement              # semantics Not-0.0.3
                       | while-statement
                       | break-statement
                       | continue-statement
                       | variable-declaration
                       | exact-class-declaration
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
                         # field initializers are not a 0.0.3 form

if-statement         := "if" expression separator body
                         ("elseif" expression separator body)*
                         ("else" separator body)? "end"

while-statement      := "while" expression separator body "end"
                       | "while" while-header-init ";" expression separator body "end"
while-header-init    := assignment | variable-declaration
                         # the header initializer is an assignment or a typed
                         # declaration; compound / increment forms do not
                         # appear in a header

for-statement        := "for" name "in" expression separator body "end"
                         # grammar-recognized; usable semantics Not-0.0.3

return-statement     := "return" expression?

result-handling-statement := "handle" callable-invocation separator
                             result-case+ "end"
classification-handling-statement := "handle" name separator
                             result-case+ "end"
                         # eliminates a persistent exact-classification
                         # binding; cases are the declared domain's classes
result-case          := "case" result-alternative identifier? separator body

discard-statement    := "discard" expression
                       | "discard" separator body "end"

variable-declaration := type declarator ("," declarator)*
declarator           := declaration-name ("=" expression)?
declaration-name     := identifier | quantity-variable
                         # ONE TypeExpr per statement; each declarator is
                         # an independent declaration event, left-to-right
exact-class-declaration := "Rational" "?" "Irrational" declarator ("," declarator)*
                       | "Irrational" "?" "Rational" declarator ("," declarator)*
                         # dedicated contextual declaration form;
                         # canonicalizes to the declared domain
                         # {Rational, Irrational}; NOT a general TypeExpr
assignment           := assignment-target "=" expression
assignment-target    := identifier | quantity-variable
                         # the parser also grammar-recognizes quantity
                         # element/iteration references here, but their
                         # semantics are Not-0.0.3 (see the limitations
                         # appendix); quantity-variable
                         # declaration/parameter/read forms are documented
                         # separately.

compound-assignment  := compound-target compound-op expression
compound-op          := "+=" | "-=" | "*=" | "/="
increment-statement  := increment-target ("++" | "--")
compound-target      := identifier | quantity-variable
increment-target     := identifier | quantity-variable
                         # ordinary binding targets only; statement-only
                         # forms with Unit outward result; \= does not
                         # exist; prefix/chained increment is absent

expression           := primary
                       | "-" expression
                       | expression binary-op expression
                       | expression "." name
                       | typestate-observation
                       | typestate-predicate

typestate-observation := name "." "type" "(" ")"
typestate-predicate  := name "." "istype" "(" type-pattern ")"
                         # dedicated observation forms over a persistent
                         # classification binding root; not calls, fields,
                         # or methods
type-pattern         := "Rational" | "Irrational"
                       | "Unclarified" | "Unclarified" "<" ">"
                       | "Unclarified" "<" type ("," type)+ ">"
                         # the ONLY "<...>" source form; there is no
                         # general TypeExpr "<" grammar

primary              := integer-literal
                       | float-literal
                       | bool-literal
                       | string-literal
                       | interpolated-string
                       | "()"
                       | name
                       | call
                       | nominal-construction
                       | quantity-occurrence
                       | try-result-expression
                       | "(" expression ")"

interpolated-string  := "$\"" (string-segment | "{" expression "}")* "\""

quantity-occurrence  := quantity-variable
                       | quantity-element-reference     # Not-0.0.3 semantics
                       | quantity-iteration-reference   # Not-0.0.3 semantics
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

binary-op            := "+" | "-" | "*" | "/" | "<" | "<=" | ">" | ">=" | "==" | "!=" | "\\"
                         # "\\" has no authorized 0.0.3 operator semantics
```

The pre-0.0.1 colon-typed declaration spelling (`name : Type` in statement, parameter, or struct-field position) is removed source and reports a dedicated invalid-syntax diagnostic; it appears in no production above.

Quantity occurrence suffix grammar and lexical restrictions are documented in [Quantity Symbols](../expressions/quantity-symbols.md).

The exact parser accepts some syntactic shapes that later semantic analysis rejects or marks unavailable; the canonical semantic pages always take precedence over interpreting this grammar as feature support.
