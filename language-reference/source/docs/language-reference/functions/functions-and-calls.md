---
title: Functions and Calls
applies_to: "0.0.2"
document_kind: language-reference
surface_ids: [L16, L17, L19, L20]
---

# Functions and Calls

Applies to: **DualJ 0.0.2**

## Declaration

The source shape is:

```text
function name(parameters) -> ResultType
    body
end
```

Example:

```duj
function add(Int64 a, Int64 b) -> Int64
    a + b
end
```

Parameters are type-first: every parameter spells its own TypeExpr before its name. There is no grouped-parameter shorthand — `function f(Int64 a, b) -> Unit` is invalid; the comma is a parameter boundary and no hidden type-group propagation exists. The pre-0.0.1 spelling `function f(x : Int64) -> Unit` is rejected as invalid source.

The result annotation is required source syntax for every ordinary function. Omitting it is invalid; DualJ 0.0.2 does not infer a source-level function result contract. A contract may be one ordinary result type or a closed set of [Function Result Alternatives](result-alternatives.md).

The `->` result annotation belongs on the function header before the statement separator/newline.

## Calls

Calls use:

```duj
value = add(1, 2)
```

Arity and argument types must match the established callable signature exactly. DualJ 0.0.2 performs no implicit argument type conversion. A call whose static contract has multiple alternatives or an ERROR alternative must be resolved by `try`, `handle`, `discard`, or legal direct forwarding before it can be used as an ordinary value.

EO-0 evaluates the callable/receiver first, call arguments left-to-right, and only then invokes the callee. An abrupt argument skips later arguments and the invocation without rolling back earlier effects. The ownership consequences of parameters and `consuming` are defined in [Parameters and `consuming`](parameters-and-consuming.md).

## Tail result

The normal result of the last statement in a function body is the function's tail result.

```duj
function answer() -> Int64
    42
end
```

An empty body or a non-value tail produces Unit.

An expression statement before the tail can be evaluated and have its value dropped; only the final normal value determines the tail result.

## Explicit return

`return expression` transfers control out of the function with a value. Bare `return` produces Unit. See [Return Statements](../statements/return-statements.md).

A function body must establish a result compatible with its declared result type.

## Conditional tail values

An `if`/`else` in tail position can produce a value when both branches establish a compatible value. A value-demanded conditional without an `else` has an implicit Unit false path and is invalid when that cannot satisfy the demanded result.

## Declaration before use

A function call does not resolve to a function declared later in the source file under 0.0.2 single-pass callable resolution.

## Nested functions

Nested function declarations are supported when they do not require unavailable capture semantics. Capturing an outer local binding is not established in 0.0.2.

## Recursion

Recursive callable formation is recognized by the analysis pipeline but complete recursive callable semantics are not established in 0.0.2. Recursive use therefore belongs to [Limitations and Deferred Syntax](../appendices/reserved-and-deferred-syntax.md).

## `main`

`main` is not a language keyword or a special function declaration form. In the language it is an ordinary function name.

The fact that `dualj run` selects a root-level `main` with specific eligibility requirements is Tool Reference policy. See [`dualj` CLI](../../tool-reference/dualj-cli.md).
