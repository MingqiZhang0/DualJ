---
title: Structs
applies_to: "0.0.1"
document_kind: language-reference
surface_ids: [L28, L29, L30, L31]
---

# Structs

Applies to: **DualJ 0.0.1**

Structs define nominal aggregate types.

## Declaration

A Struct declaration is root-level:

```duj
struct Pair
    Int64 x
    Int64 y
end
```

Field lines are type-first: `Type name`. Several fields of one type may share a line:

```duj
struct Point
    Float64 x, y, z
end
```

`Float64 x, y, z` is exactly three ordered fields `x`, `y`, `z`; declaration order is preserved. Field initializers are not a 0.0.1 form (`Float64 x = 1.0` inside a struct is invalid). The pre-0.0.1 field spelling `name : Type` is rejected as invalid source.

Nested Struct declarations are invalid in 0.0.1.

Field types can be built-in or nominal types. Nominal references can be formed across declarations, but a by-value recursive type cycle is invalid.

Duplicate type names and duplicate field names are invalid.

## Construction

Construction uses named clauses:

```duj
p = Pair(x=20, y=22)
```

Construction must provide every field exactly once and in declaration order.

A zero-field Struct can be constructed with:

```duj
Empty()
```

`S()` is not a way to omit required fields from a non-empty Struct.

## Field access

Field access uses `.` and requires a lexical binding root:

```duj
value = p.x
```

Chained field access is supported:

```duj
value = outer.inner.x
```

An arbitrary rvalue expression is not a valid field-access root in 0.0.1.

## Copy and Move Structs

A Struct is Copy if every field is Copy. If any field is Move, the Struct is Move.

Reading a Copy field produces a copy. Reading a Move field out of a Struct is not authorized because field MoveOut is not part of 0.0.1.

General Copy/Move rules are defined in [Ownership and Lifetime](../values/ownership-and-lifetime.md).

## Functions

Copy Structs can be passed and returned through Copy semantics. Move Structs can cross a consuming parameter boundary.

## Operations not present in 0.0.1

DualJ 0.0.1 does not define:

- field mutation such as `p.x = 2`;
- field MoveOut;
- methods;
- consuming receivers;
- arbitrary rvalue member roots;
- generic Struct parameters.

## Comparisons

Same-type nominal Struct comparison with `==`, `!=`, `<`, and `<=` is language-valid at the type-analysis level, but the 0.0.1 Reference Engine does not execute these nominal comparisons. The canonical operator matrix is in [Operators](../expressions/operators.md).
