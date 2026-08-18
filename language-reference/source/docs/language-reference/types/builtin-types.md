---
title: Built-in Types
applies_to: "0.0.1"
document_kind: language-reference
surface_ids: [L32]
---

# Built-in Types

Applies to: **DualJ 0.0.1**

## Type inventory

| Type spelling | Value semantics | Cleanup | Source value production |
|---|---|---|---|
| `Int64` | Copy | no | integer literal |
| `Float64` | Copy | no | floating-point literal |
| `Bool` | Copy | no | `true`, `false` |
| `VectorFloat64` | Move | yes | no literal or constructor in 0.0.1 |
| `String` | Move | yes | String literal |
| `Unit` | flow/result type | no | `()` |

Nominal Struct types are user-declared types rather than built-in spellings.

## Exact-type discipline

DualJ 0.0.1 does not perform implicit numeric promotion or conversion.

These are invalid:

```duj
x = 1 + 2.0
b = 1 < 2.5
```

Assignment likewise requires the established binding type to match the assigned value type.

## Unit is special

`Unit` is a result/flow type rather than an ordinary storable value type. The Unit literal `()` can be a function result or statement/tail value, but this is not a valid variable declaration:

```duj
Unit x = ()
```

## Operator availability

Operator legality is defined only in [Operators](../expressions/operators.md). This page intentionally does not maintain a second operator matrix.

In particular, Reference Engine capability is not uniform across all language-valid operators.
