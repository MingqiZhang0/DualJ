---
title: Operators
applies_to: "0.0.3"
document_kind: language-reference
surface_ids: [L12, L13]
---

# Operators

Applies to: **DualJ 0.0.3**

This page is the canonical owner of operator legality, precedence, associativity, result types, and Reference Engine capability.

## Precedence and associativity

Higher levels bind more tightly.

| Level | Operators |
|---:|---|
| 4 | `*` `/` `\` |
| 3 | `+` `-` |
| 2 | `<` `<=` `>` `>=` |
| 1 | `==` `!=` |

Binary operators associate left-to-right at the parser level. Unary minus binds more tightly than every binary operator.

The single-backslash token `\` occupies the parser precedence table but has no authorized operator semantics in DualJ 0.0.3, so a binary expression using it is invalid.

## Unary minus

`-x` negates a numeric operand. It is defined for `Int64` and `Float64` and is executable by the 0.0.3 Reference Engine. Exact-class (`Rational`/`Irrational`) and non-numeric operands are invalid: there is no authorized scalar negation for them.

## Type and engine matrix

| Operator | Language-valid operand types | Result | Reference Engine 0.0.3 |
|---|---|---|---|
| `+ - *` | `Int64, Int64`; `Float64, Float64` | operand type | executable |
| `+ - *` | exact-class operands (`Rational`/`Irrational`, including mixed exact pairs) | exact class or numeric classification fork — see [Exact Classification](../types/exact-classification.md) | executable with the exact algebraic backend; otherwise NotExec |
| `/` | `Int64, Int64`; `Float64, Float64` | operand type | Float64 executable; Int64 NotExec |
| `== !=` | same-type `Int64`, `Float64`, `Bool`, `VectorFloat64`, or nominal Struct; not `String`, not exact-class operands | `Bool` | scalar built-ins executable; Vector/nominal NotExec |
| `< <= > >=` | same-type `Int64`, `Float64`, `Bool`, `VectorFloat64`, or nominal Struct; not `String`, not exact-class operands | `Bool` | Int64/Float64 executable; Bool/Vector/nominal NotExec |
| `\` | none | none | N/A; source-invalid |

## Exact-type operands

There is no implicit promotion:

```duj
# invalid
x = 1 + 2.0
```

## Int64 arithmetic

`+`, `-`, and `*` are executable by the 0.0.3 Reference Engine using its defined wrapping Int64 behavior.

Int64 `/` is language-valid but the Reference Engine reports it as not executable.

## Compound assignment family

`+=`, `-=`, `*=`, `/=` are single tokens in the lexer (`x+=1` and `x += 1` are the same form; `x + = 1` is NOT a compound assignment).

They are statement forms, never expressions, and they are not part of the binary precedence table above: each compound assignment reuses exactly ONE underlying binary operator from the matrix on this page against the target binding's fixed type, then writes the result back under the frozen assignment rules.

- The target must be an EXISTING, INITIALIZED, assignable binding (no implicit first binding).
- The inherited capability matrix applies unchanged: `Int64 /=` is language-valid and Reference-Engine NotExec; `Float64 /=` is executable.
- String, Bool, VectorFloat64, and nominal Struct compound assignments are invalid, exactly like their binary counterparts.

`\=` does not exist. The statement rules (including the Unit outward result) are owned by [Bindings and Assignment](../values/bindings-and-assignment.md).

## Postfix increment and decrement

`i++` and `i--` are statement-only mutation sugar, never value-producing expressions, and they do not appear in the binary precedence table.

The increment type domain is **Int64 only**: the unit step is the frozen `Int64 + Int64` / `Int64 - Int64` authority on the constant `1`. Float64, Bool, String, VectorFloat64, and nominal increments are invalid — there is no exact-type unit-increment authority beyond Int64.

Prefix `++i` / `--i` and chained forms are not part of the surface; see [Reserved and Deferred Syntax](../appendices/reserved-and-deferred-syntax.md). The statement rules are owned by [Bindings and Assignment](../values/bindings-and-assignment.md).

## String operators

All binary operators with a String operand are source-invalid in 0.0.3. String comparison and concatenation are not defined.

## VectorFloat64 operators

VectorFloat64 arithmetic (`+ - * /`) is source-invalid.

VectorFloat64 comparison (`== != < <=`) is language-valid at the type-analysis layer but NotExec in the 0.0.3 Reference Engine. No VectorFloat64 value can be directly produced by ordinary 0.0.3 source syntax, so these cases are primarily part of the type-level surface.

## Nominal Struct comparisons

Same-type nominal Struct comparison with `==`, `!=`, `<`, or `<=` is language-valid at the type-analysis layer and NotExec in the Reference Engine.

## Binary operand evaluation order

**EO-0 constitutional amendment (2026-08-17):** an eager binary expression evaluates its left operand first, then its right operand, then performs the operator. Each reached operand is evaluated exactly once.

If the left operand completes abruptly, the right operand is not evaluated. If the right operand completes abruptly, the operator is not performed. Effects already completed by either operand are not rolled back.

This is observable language sequencing, not permission to infer a temporary anonymous union or to change the exact-type operator matrix. Function calls use the compatible callable/receiver-then-arguments rule described in [Parameters and `consuming`](../functions/parameters-and-consuming.md).
