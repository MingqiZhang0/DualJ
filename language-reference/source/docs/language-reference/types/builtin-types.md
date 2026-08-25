---
title: Built-in Types
applies_to: "0.0.2"
document_kind: language-reference
surface_ids: [L32]
---

# Built-in Types

Applies to: **DualJ 0.0.2**

## Type inventory

| Type spelling | Value semantics | Cleanup | Source value production |
|---|---|---|---|
| `Int64` | Copy | no | integer literal |
| `Float64` | Copy | no | floating-point literal, `approx.float64` |
| `Float32` | Copy | no | `approx.float32` (no literal form) |
| `Bool` | Copy | no | `true`, `false` |
| `Rational` | Copy | no | `sqrt`, closed exact arithmetic — see [Exact Classification](exact-classification.md) |
| `Irrational` | Copy | no | `sqrt`, closed exact arithmetic — see [Exact Classification](exact-classification.md) |
| `TypeInfo` | Copy | no | `x.type()` on a classification binding — see [Typestate Observation and Narrowing](../values/typestate-observation.md) |
| `VectorFloat64` | Move | yes | no literal or constructor in 0.0.2 |
| `String` | Move | yes | String literal, interpolated String |
| `Unit` | flow/result type | no | `()` |

Nominal Struct types are user-declared types rather than built-in spellings.

`Rational`, `Irrational`, and `TypeInfo` spellings are not usable as ordinary declaration types beyond their defined positions: `Rational` and `Irrational` are ordinary bindable types and the two members of the exact-classification declaration domain; `TypeInfo` is produced by `type()` observation and is not a declaration spelling. `Unclarified` is not a type at all; it exists only as an `istype` pattern family.

## Exact-type discipline

DualJ 0.0.2 does not perform implicit numeric promotion or conversion. In particular, approximate (`Float32`/`Float64`) and exact (`Rational`/`Irrational`) values never convert implicitly in either direction; the only crossing is the explicit `approx.float32`/`approx.float64` intrinsics.

These are invalid:

```duj
x = 1 + 2.0
b = 1 < 2.5
```

Assignment likewise requires the established binding type to match the assigned value type, except where the persistent exact-classification declaration law explicitly admits a value into a declared domain (see [Exact Classification](exact-classification.md)).

## Unit is special

`Unit` is a result/flow type rather than an ordinary storable value type. The Unit literal `()` can be a function result or statement/tail value, but this is not a valid variable declaration:

```duj
Unit x = ()
```

## Operator availability

Operator legality is defined only in [Operators](../expressions/operators.md). This page intentionally does not maintain a second operator matrix.

In particular, Reference Engine capability is not uniform across all language-valid operators.
