---
title: Literals
applies_to: "0.0.3"
document_kind: language-reference
surface_ids: [L6, L7, L8, L9, L10]
---

# Literals

Applies to: **DualJ 0.0.3**

DualJ 0.0.3 has five literal families.

| Literal family | Example | Semantic type |
|---|---|---|
| Integer | `42` | `Int64` |
| Floating point | `3.5` | `Float64` |
| Boolean | `true` | `Bool` |
| String | `"hello"` | `String` |
| Unit | `()` | `Unit` flow value |

## Integer literals

A decimal digit sequence (with optional `_` separators between digits) has `Int64` type at the language-analysis level. The 0.0.3 Reference Engine requires the value to fit its Int64 runtime representation; an out-of-range integer can therefore be valid DualJ but **NotExec**.

## Floating-point literals

A Float64 literal is decimal digits with an optional fractional part and an optional exponent (`3.5`, `1e5`, `2.5e-4`). When a decimal point is present, digits are required on both sides.

There is no `Float32` literal: `Float32` values arise only through `approx.float32` (see [Built-in Types](builtin-types.md)).

There are no exact-numeric literals: `Rational` and `Irrational` values arise through `sqrt` and closed exact arithmetic (see [Exact Classification](exact-classification.md)).

## Boolean literals

`true` and `false` are globally reserved keywords and produce `Bool` values.

## String literals

Each String literal evaluation produces a fresh String value instance. String is a Move type. The interpolated-String form `$"...{expression}..."` is a String-producing expression defined in [String](string.md), not a separate literal family. See [String](string.md) and [Ownership and Lifetime](../values/ownership-and-lifetime.md).

## Unit literal

`()` produces the Unit flow value. Unit is not a normal storable binding value in 0.0.3; for example, a variable of type `Unit` is not supported.
