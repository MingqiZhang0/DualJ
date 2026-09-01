---
title: Structs
applies_to: "0.0.3"
document_kind: language-reference
surface_ids: [L28, L29, L30, L31]
---

# Structs

Applies to: **DualJ 0.0.3**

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

`Float64 x, y, z` is exactly three ordered fields `x`, `y`, `z`; declaration order is preserved. Field initializers are not a 0.0.3 form (`Float64 x = 1.0` inside a struct is invalid). The pre-0.0.1 field spelling `name : Type` is rejected as invalid source.

Nested Struct declarations are invalid in 0.0.3.

Field types can be built-in or nominal types. Nominal references can be formed across declarations, but a by-value recursive type cycle is invalid.

Duplicate type names and duplicate field names are invalid.

## Construction

Construction uses named clauses:

```duj
p = Pair(x=20, y=22)
```

Construction must provide every field exactly once and in declaration order. Each clause initializer is an ordinary expression, evaluated exactly once in declaration order.

Construction is atomic: a construction either publishes one complete aggregate value or, if any initializer fails or an ERROR propagates, publishes nothing and leaves no partial value observable.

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

An arbitrary rvalue expression is not a valid field-access root in 0.0.3.

A field is not a binding: a field has no independent declaration, no assignment authority of its own (field mutation is not defined), and no independent typestate. The field belongs to its containing aggregate value.

## Copy and Move Structs

A Struct is Copy if every field is Copy. If any field is Move, the Struct is Move.

Reading a Copy field produces a fresh, independently owned copy. Reading a Move-typed field yields a borrowed projection of the field value: the field stays owned by its aggregate, and moving the value out of a field (field MoveOut) is not part of 0.0.3.

The Reference Engine executes aggregates whose fields are all cleanup-free. A cleanup-bearing Struct (one with a Move field) is language-valid but NotExec in the 0.0.3 Reference Engine, including construction and field reads of such an aggregate.

General Copy/Move rules are defined in [Ownership and Lifetime](../values/ownership-and-lifetime.md).

## Functions

Copy Structs can be passed and returned through Copy semantics. Move Structs can cross a consuming parameter boundary. A `consuming` parameter is also accepted for Copy Structs; the boundary then transfers the same value instance instead of copying it.

## Operations not present in 0.0.3

DualJ 0.0.3 does not define:

- field mutation such as `p.x = 2`;
- field MoveOut;
- methods;
- consuming receivers;
- arbitrary rvalue member roots;
- generic Struct parameters;
- general `consume` expressions;
- layout or ABI guarantees for Struct values.

## Comparisons

Same-type nominal Struct comparison with `==`, `!=`, `<`, `<=`, `>`, and `>=` is language-valid at the type-analysis level, but the 0.0.3 Reference Engine does not execute these nominal comparisons. The canonical operator matrix is in [Operators](../expressions/operators.md).
