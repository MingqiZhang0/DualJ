---
title: Names and Scopes
applies_to: "0.0.2"
document_kind: language-reference
surface_ids: [L16, L17, L21, L22, L23, L24, L25, L27, L28]
---

# Names and Scopes

Applies to: **DualJ 0.0.2**

## Declaration before use

Callable/value lookup is single-pass for the current source scope. A function call to a function declared later in the file is not retroactively repaired and is invalid.

Struct type formation has separate nominal-type behavior and can use forward nominal references as described in [Structs](../types/structs.md).

## Namespaces

Value bindings and callable names share a scope namespace: a function and a value binding cannot occupy the same name in the same scope.

The nominal type namespace is separate. A value binding can share the spelling of a Struct type.

## Shadowing

An inner scope can shadow a name from an outer scope.

Declaring the same name twice in one lexical scope is invalid.

## Programmer-visible scopes

DualJ 0.0.2 introduces scopes for:

- the program root;
- each function body;
- `if` and `else` branches;
- `while` headers and bodies;
- `for` bodies at the grammar/analysis level;
- discard blocks.

Bindings declared inside a branch or loop body cease to be available after that scope ends.

For initialized `while`, a new binding created in the initializer is visible to the condition and body, and ends with the loop scope.

Assignments to an existing outer binding from inside a branch update that outer binding rather than creating an automatic shadow binding.

## Nested functions and capture

Nested functions are a recognized and executable declaration form when they do not require unsupported capture semantics. Capturing an outer local value is not established in 0.0.2 and produces analysis-unavailable behavior rather than a completed valid contract.
