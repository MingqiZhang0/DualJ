---
title: Expressions
applies_to: "0.0.3"
document_kind: language-reference
surface_ids: [L6, L7, L8, L9, L10, L15, L17, L29, L30]
---

# Expressions

Applies to: **DualJ 0.0.3**

The programmer-visible expression forms in 0.0.3 are:

1. non-Unit literal (`Int64`, `Float64`, `Bool`, `String`);
2. Unit literal `()`;
3. identifier read;
4. function call (including the compiler-owned `print`/`println`, `sqrt`, and `approx` intrinsics);
5. nominal Struct construction;
6. field access;
7. grouping;
8. unary minus;
9. binary operation;
10. interpolated String `$"...{expression}..."`;
11. typestate observation `x.type()`;
12. typestate predicate `x.istype(...)`;
13. `try` result expression;
14. quantity occurrence.

## Grouping

Parentheses group an expression:

```duj
x = (1 + 2) * 3
```

`()` with no enclosed expression is the Unit literal, not empty grouping.

## Identifier reads

Reading a binding requires that the binding exists and has a current value. A moved-from, consumed, or uninitialized binding cannot be read. A persistent classification binding whose slot is Empty likewise has no readable value, but it can still be observed: `x.type()` and `x.istype(...)` are observation forms, not value reads.

## Unary minus

`-x` is the unary minus operator over numeric operands. See [Operators](operators.md).

## Interpolated Strings and typestate observation

The interpolated-String form is defined in [String](../types/string.md). The typestate observation and predicate forms are defined in [Typestate Observation and Narrowing](../values/typestate-observation.md).

## Calls

Call expressions use:

```duj
f(a, b)
```

Call semantics are defined in [Functions and Calls](../functions/functions-and-calls.md).

## Struct construction and fields

Struct construction and field access are defined in [Structs](../types/structs.md).

## Binary expressions

Operator syntax and legality are defined in [Operators](operators.md).

EO-0 freezes deterministic sequencing for the current eager expression surface: eager binary operands run left-to-right, and calls evaluate the callable/receiver followed by arguments left-to-right before invocation. Abrupt completion skips later eager siblings and the enclosing operation; completed earlier effects are not rolled back. Conditional constructs evaluate their condition first and only the selected or reached path.

## `try` result expressions

`try` applies to exactly one callable invocation boundary. It exposes the sole NORMAL payload as an ordinary value and propagates exact ERROR alternatives through the enclosing function result contract. Its full validity, ownership, and propagation rules are defined in [Function Result Alternatives](../functions/result-alternatives.md).

## Quantity occurrences

Quantity-variable and reserved quantity-reference forms are defined in [Quantity Symbols](quantity-symbols.md).

## Assignment is not an expression

`=` is statement-level assignment. It is not an expression operator, so forms such as `f(x = 1)` are not assignment expressions in DualJ 0.0.3.
