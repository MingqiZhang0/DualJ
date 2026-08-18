---
title: DualJ Language Reference
applies_to: "0.0.1"
document_kind: language-reference
---

# DualJ Language Reference

Applies to: **DualJ 0.0.1**

The DualJ Language Reference (DLR) defines the programmer-facing syntax and semantics of `.duj` source for DualJ 0.0.1.

It is a reference, not a tutorial. It describes what source forms mean, when they are valid, how values and bindings behave, and where current Reference Engine capability differs from language validity.

A core rule of this reference is:

```text
valid DualJ
    !=
executable by the DualJ 0.0.1 Reference Engine
```

See [Status and Scope](foundations/status-and-scope.md) before interpreting availability notes.

## 0.0.1 semantic highlights

DualJ 0.0.1 includes closed function-result alternatives such as `Int64 ? String!`. `?` separates statically declared outcomes and `!` marks an ERROR-role alternative; these forms are a computation-level result protocol, not a general union type or exception mechanism. Non-trivial result calls are resolved explicitly through `try`, exhaustive `handle` statements, result-aware `discard`, or legal direct forwarding. See [Function Result Alternatives](functions/result-alternatives.md).

EO-0 is also part of the 0.0.1 language contract. On the currently defined eager expression surface, binary operands evaluate left-to-right, calls evaluate the callable/receiver followed by arguments left-to-right, and abrupt completion suppresses later eager siblings without rolling back effects that already completed. See [Expressions](expressions/expressions.md), [Operators](expressions/operators.md), and [Status and Scope](foundations/status-and-scope.md).

## Reference sections

### Foundations

- [Status and Scope](foundations/status-and-scope.md)
- [Notation](foundations/notation.md)
- [Lexical Structure](foundations/lexical-structure.md)

### Types

- [Literals](types/literals.md)
- [Built-in Types](types/builtin-types.md)
- [String](types/string.md)
- [Structs](types/structs.md)

### Values and bindings

- [Names and Scopes](values/names-and-scopes.md)
- [Bindings and Assignment](values/bindings-and-assignment.md)
- [Ownership and Lifetime](values/ownership-and-lifetime.md)

### Expressions

- [Expressions](expressions/expressions.md)
- [Operators](expressions/operators.md)
- [Quantity Symbols](expressions/quantity-symbols.md)

### Functions

- [Functions and Calls](functions/functions-and-calls.md)
- [Function Result Alternatives](functions/result-alternatives.md)
- [Parameters and `consuming`](functions/parameters-and-consuming.md)

### Statements

- [Conditional Statements](statements/conditional-statements.md)
- [Iteration Statements](statements/iteration-statements.md)
- [Return Statements](statements/return-statements.md)
- [Discard Statements](statements/discard-statements.md)

### Appendices

- [Syntax Index](appendices/syntax-index.md)
- [Grammar Summary](appendices/grammar-summary.md)
- [Limitations and Deferred Syntax](appendices/reserved-and-deferred-syntax.md)
- [Glossary](appendices/glossary.md)

## Related documentation

The following are deliberately separate from the language reference:

- [Standard Environment](../standard-environment/README.md), including `println` and `println_int`.
- [Tool Reference](../tool-reference/README.md), including `dualj check`, `dualj run`, exit codes, entry selection, and execution timing.

`.policy` and `.target` are not part of the DualJ 0.0.1 language reference.
