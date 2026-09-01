---
title: Ownership and Lifetime
applies_to: "0.0.3"
document_kind: language-reference
surface_ids: [L31]
---

# Ownership and Lifetime

Applies to: **DualJ 0.0.3**

DualJ's programmer-visible value model distinguishes bindings from values and value instances.

## Binding and current value

A binding is a source name that can have a current value. The binding can remain in scope even when it temporarily has no current value, for example after a Move.

## Value instance

A value instance identifies one semantic value through ownership transfer.

A Move preserves the same value instance while changing which binding or function boundary owns it. A Copy creates an independent value instance.

## Copy types

The 0.0.3 Copy types are:

- `Int64`;
- `Float64`;
- `Float32`;
- `Bool`;
- `Rational` and `Irrational` (exact values are immutable and Copy);
- `TypeInfo`;
- Structs whose fields are all Copy.

Copy assignment leaves the source binding usable and gives the destination an independent value.

```duj
x = 1
y = x
println(x)
println(y)
```

## Move types

The 0.0.3 Move types include:

- `String`;
- `VectorFloat64`;
- Structs with at least one Move field.

Move assignment transfers the current value to the destination. The source binding becomes moved-from and cannot be read until reinitialized.

```duj
first = "hello"
second = first
first = "again"
```

## Borrow

An ordinary function parameter uses the default caller-retains/read contract. The caller keeps ownership and the callee may read the value allowed by that contract.

A borrowed Move value cannot simply be moved out of the callee boundary as though the callee owned it.

## `consuming`

A `consuming` parameter transfers ownership to the callee at function entry. A caller-visible named source must acknowledge that transfer at the call site with the contextual `consuming` marker.

See [Parameters and `consuming`](../functions/parameters-and-consuming.md).

## Use after Move or consume

Reading a binding after its current value has been moved or consumed is invalid.

Reassigning the binding is legal and establishes a new current value.

## Field reads and field MoveOut

Reading a Copy-typed Struct field copies the field value. Reading a Move-typed field yields a borrowed projection: the value stays owned by its aggregate. DualJ 0.0.3 does not authorize moving a Move-typed value out of a Struct field (field MoveOut). See [Structs](../types/structs.md).

## Cleanup responsibility

Move values can carry lifetime cleanup responsibility. The language-visible contract is that the owned value's lifetime is discharged correctly when its ownership lifetime ends.

The Reference does not expose runtime cleanup ledgers, carrier objects, storage IDs, or implementation tombstones as language concepts.
