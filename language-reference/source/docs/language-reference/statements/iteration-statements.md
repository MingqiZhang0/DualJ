---
title: Iteration Statements
applies_to: "0.0.1"
document_kind: language-reference
surface_ids: [L24, L25, L26]
---

# Iteration Statements

Applies to: **DualJ 0.0.1**

## Plain `while`

```text
while condition
    body
end
```

The condition must produce `Bool`. It is evaluated before each iteration. The body executes while the condition is true.

## Initialized `while`

DualJ 0.0.1 also defines:

```text
while initializer; condition
    body
end
```

Example:

```duj
while i = 0; i < 3
    println_int(i)
    i = i + 1
end
```

The rules are:

1. the initializer executes exactly once;
2. the condition is evaluated before each iteration;
3. if false, the loop exits;
4. if true, the body executes;
5. normal body completion proceeds to the condition;
6. `continue` proceeds to the condition, not the initializer;
7. `break` exits the loop.

The initializer uses ordinary binding/assignment semantics. If it creates a new binding, that binding is visible in the condition and body and ends with the loop scope. If it names an existing binding, ordinary assignment/reinitialization rules apply.

The semicolon in this header is part of the initialized-while grammar.

## `break` and `continue`

`break` and `continue` target the innermost enclosing loop. Using either without an enclosing loop is invalid.

## Loop-local declaration lifetime

A declaration inside the `while` body re-establishes its binding on every body execution. The binding is loop-local: its lifetime ends when the iteration ends — at the loop back-edge (normal body completion or `continue`), at a `break` exit, or when a `return` unwinds the enclosing callable — and the next body execution declares it fresh. A loop-local binding is not visible in the condition and does not exist after the loop.

## Ownership across a loop back-edge

A Move binding cannot reach a loop back-edge in a state where its current-value status is unresolved or moved-from in a way that violates the established loop flow. A value transferred away on one path must be reinitialized on every path that reaches the next iteration when required by the loop's ownership analysis.

## `for`

The keywords `for` and `in` and the grammar shape

```text
for x in expression
    body
end
```

are recognized, but usable iteration semantics are **Not-0.0.1**. The production authority does not establish a valid iterable effect for ordinary source programs in 0.0.1.

See [Limitations and Deferred Syntax](../appendices/reserved-and-deferred-syntax.md).
