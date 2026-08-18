---
title: Literals
applies_to: "0.0.1"
document_kind: language-reference
surface_ids: [L6, L7, L8, L9, L10]
---

# Literals

Applies to: **DualJ 0.0.1**

DualJ 0.0.1 has five literal families.

| Literal family | Example | Semantic type |
|---|---|---|
| Integer | `42` | `Int64` |
| Floating point | `3.5` | `Float64` |
| Boolean | `true` | `Bool` |
| String | `"hello"` | `String` |
| Unit | `()` | `Unit` flow value |

## Integer literals

Any syntactically valid decimal digit sequence has `Int64` type at the language-analysis level. The 0.0.1 Reference Engine requires the value to fit its Int64 runtime representation; an out-of-range integer can therefore be valid DualJ but **NotExec**.

## Floating-point literals

A Float64 literal requires digits before and after the decimal point.

## Boolean literals

`true` and `false` are globally reserved keywords and produce `Bool` values.

## String literals

Each String literal evaluation produces a fresh String value instance. String is a Move type. See [String](string.md) and [Ownership and Lifetime](../values/ownership-and-lifetime.md).

## Unit literal

`()` produces the Unit flow value. Unit is not a normal storable binding value in 0.0.1; for example, a variable of type `Unit` is not supported.
