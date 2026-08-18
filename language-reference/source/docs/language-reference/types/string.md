---
title: String
applies_to: "0.0.1"
document_kind: language-reference
surface_ids: [L9, L31, L32]
---

# String

Applies to: **DualJ 0.0.1**

`String` is DualJ's immutable UTF-8 String type in 0.0.1.

## Literal form

```duj
message = "hello"
```

String literal lexical rules, valid escapes, and UTF-8 validation are defined in [Lexical Structure](../foundations/lexical-structure.md).

## Move semantics

`String` is a Move type.

```duj
first = "hello"
second = first
```

After the assignment, `second` owns the same value instance that was previously current in `first`. `first` no longer has a current value and cannot be read until it is reinitialized.

```duj
first = "again"
```

Reinitialization is legal.

See [Ownership and Lifetime](../values/ownership-and-lifetime.md).

## Fresh literal values

Each evaluation of a String literal produces a fresh value instance. String interning is not part of the language semantics.

## Parameters

A normal String parameter borrows the caller's value. A `consuming` String parameter transfers ownership at function entry.

See [Parameters and `consuming`](../functions/parameters-and-consuming.md).

## Struct fields

A Struct can contain a String field, making the containing Struct a Move type. Constructing such a Struct is supported.

Reading a Move-typed field out of a Struct is not authorized in 0.0.1 because field MoveOut is absent.

## Operations not present in 0.0.1

DualJ 0.0.1 does not define String:

- concatenation;
- indexing;
- length;
- comparison;
- interpolation;
- formatting.

All binary operators with a String operand are source-invalid; this is not merely a Reference Engine limitation.

## Output

`println(String)` is not String syntax and is not a language primitive. It belongs to the [Standard Environment](../../standard-environment/output.md).
