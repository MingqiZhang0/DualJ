---
title: Conditional Statements
applies_to: "0.0.1"
document_kind: language-reference
surface_ids: [L23]
---

# Conditional Statements

Applies to: **DualJ 0.0.1**

## Syntax

```text
if condition
    then-body
[else
    else-body]
end
```

## Condition

The condition must produce `Bool`.

```duj
if true
    println_int(1)
end
```

There is no implicit truthiness conversion from numbers, Strings, or Structs.

## Branch scope

The `if` and `else` bodies have their own lexical scopes. A binding declared inside a branch is not available after that branch scope ends.

Assignment to an already-existing outer binding affects that outer binding.

## Value behavior

A conditional in a value-demanded/tail position can produce a value when both branches establish compatible values.

If the conditional has no `else`, its false path contributes Unit. A context requiring a non-Unit value therefore cannot use a missing-else conditional unless the resulting contract remains valid.

## Else-if shape

DualJ 0.0.1 has no separate `elseif` keyword. Else-if behavior is expressed by nesting an `if` inside the `else` branch.
