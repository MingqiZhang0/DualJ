---
title: Conditional Statements
applies_to: "0.0.3"
document_kind: language-reference
surface_ids: [L23]
---

# Conditional Statements

Applies to: **DualJ 0.0.3**

## Syntax

```text
if condition
    then-body
[elseif condition
    elseif-body]...
[else
    else-body]
end
```

## Condition

The condition must produce `Bool`.

```duj
if true
    println(1)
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

`elseif` is a reserved keyword and introduces a nested conditional in the else position without an extra `end`:

```duj
if a < 0
    println(0)
elseif a == 0
    println(1)
else
    println(2)
end
```

An `elseif` chain is exactly nested `if` syntax: each `elseif` condition is a new condition in the residual branch.

## Typestate guard refinement

A direct condition of the form `x.istype(...)` over a persistent classification binding additionally refines the compiler's flow knowledge on the two branches: the true branch keeps only the typestates matching the pattern and the false branch keeps the remainder. This narrowing changes compiler knowledge only; it never changes the declaration or the runtime value. The full law, including `elseif` residual chains and the reason a failed `Rational` guard does not imply Irrational, is defined in [Typestate Observation and Narrowing](../values/typestate-observation.md).
