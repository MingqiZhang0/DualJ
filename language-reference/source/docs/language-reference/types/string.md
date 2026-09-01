---
title: String
applies_to: "0.0.3"
document_kind: language-reference
surface_ids: [L9, L31, L32]
---

# String

Applies to: **DualJ 0.0.3**

`String` is DualJ's immutable UTF-8 String type in 0.0.3.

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

## Interpolated Strings

An interpolated String is a String-producing expression:

```duj
function main() -> Unit
    Int64 a = 1
    Int64 b = 2
    println($"sum: {a + b}")
end
```

Each `{expression}` hole is an ordinary expression; holes are evaluated strictly left-to-right under EO-0, and each hole must produce exactly one value of a printable type (the same printable domain as the `print`/`println` intrinsics, defined in [Standard Environment Output](../../standard-environment/output.md)). The result is an ordinary fresh String value; interpolated Strings are valid anywhere a String expression is valid.

Inside an interpolated String, `{{` and `}}` are the literal-brace escapes and produce a single `{` or `}` character; a lone `}` that does not close a hole is invalid source with a dedicated diagnostic.

## Parameters

A normal String parameter borrows the caller's value. A `consuming` String parameter transfers ownership at function entry.

See [Parameters and `consuming`](../functions/parameters-and-consuming.md).

## Struct fields

A Struct can contain a String field, making the containing Struct a Move type. Constructing such a Struct is supported.

Reading a Move-typed field yields a borrowed projection of the field; moving the value out of the field (field MoveOut) is not part of 0.0.3. See [Structs](structs.md). Note the Reference Engine boundary: constructing or reading fields of a cleanup-bearing (Move) Struct is language-valid but NotExec in the current Reference Engine.

## Operations not present in 0.0.3

DualJ 0.0.3 does not define String:

- concatenation;
- indexing;
- length;
- comparison;
- formatting.

All binary operators with a String operand are source-invalid; this is not merely a Reference Engine limitation. Interpolation is the defined way to build a String from values.

## Output

`print` and `println` accept String arguments but are not String syntax; they are compiler-owned output intrinsics documented in [Standard Environment Output](../../standard-environment/output.md).
