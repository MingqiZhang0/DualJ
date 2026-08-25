---
title: Bindings and Assignment
applies_to: "0.0.2"
document_kind: language-reference
surface_ids: [L21, L22]
---

# Bindings and Assignment

Applies to: **DualJ 0.0.2**

DualJ distinguishes the existence of a binding from the current value held by that binding.

## Typed declaration

```duj
Int64 count
Float64 value = 1.0
```

A typed declaration writes the type first, then the binding name: `Type name`. The pre-0.0.1 colon spelling `name : Type` is not part of DualJ 0.0.2; it is rejected as invalid source.

A typed declaration can omit its initializer. The binding then exists but has no initialized value and cannot be read until assigned.

A parameter's type is required by the grammar itself: `function f(Int64 a) -> Unit`. A parameter without its own TypeExpr is invalid source.

## Multiple declarators

One typed declaration statement can declare several bindings of the SAME type:

```duj
Int64 a, b, c
Int64 x = 0, y = 1, i = 0
```

Rules:

- ONE TypeExpr per statement. `Int64 a, Float64 b` is invalid: write two statements.
- Every declarator is an independent declaration event with its own BindingId and its own optional initializer.
- Declarators run left-to-right. An earlier declarator is visible to later initializers; a later declarator is NOT visible to an earlier initializer.
- Duplicate names in one statement are invalid (`Int64 a = 1, a = 2` is a duplicate declaration, never a silent overwrite).

## Implicit first binding

If no binding named `x` exists in the current scope, a bare assignment creates one using the right-hand value's type:

```duj
x = 42
```

There is no `let`, `var`, or `auto` keyword in DualJ 0.0.2. Type-first declarations do not replace implicit first binding.

## Existing binding assignment

The same spelling assigns to an existing binding when one is already in scope:

```duj
x = 42
x = 43
```

A binding's type does not change over its lifetime. Assigning a value of a different type is invalid.

## Persistent exact-classification declaration

One dedicated declaration form gives a binding a two-class **declared domain** instead of a single type:

```duj
Rational ? Irrational x
```

Such a binding permanently accepts both `Rational` and `Irrational` assignments, begins in an Empty state with no value, and follows the transactional assignment law defined in [Exact Classification](../types/exact-classification.md). The declared domain never narrows; assignment compatibility always consults it. Flow-sensitive observation of such bindings is defined in [Typestate Observation and Narrowing](typestate-observation.md).

## EO-0 assignment sequencing

The only assignment target in the current source language is an ordinary binding. Its destination identity is therefore already designated before the right-hand expression begins. The right-hand expression is evaluated exactly once. If it completes normally, one legal assignment, overwrite, or reinitialization is performed. If it propagates an ERROR or otherwise completes abruptly, no final assignment occurs and earlier effects are not rolled back.

General place expressions and array/index assignment are not current source forms. Their future destination-provenance rules are not inferred from ordinary binding assignment.

## Compound assignment

```duj
Int64 x = 10
x += 2
x -= 2
x *= 2
```

The compound assignment family is `+=`, `-=`, `*=`, `/=`. Rules:

- The target must be an EXISTING, INITIALIZED, assignable binding. Compound assignment never performs implicit first binding: `x += 1` with no visible `x` is invalid.
- The underlying operator uses exactly the frozen binary operator authority (same exact-type operands, same result type). Compound assignment invents no conversion and no second arithmetic type checker.
- The operator result must be legal to write back into the binding's fixed type under the frozen assignment rules.
- The statement's outward result is Unit. Compound assignment is never a value-producing expression: `Int64 y = (x += 1)` and `println(x += 1)` are invalid.
- `Int64 /= Int64` inherits the frozen capability matrix exactly: language-valid, Reference Engine NotExec. `Float64 /=` is executable.
- A `\=` spelling does not exist; `\` has no authorized semantics.
- For the existing scalar/binding surface, the target binding is resolved once, the right-hand expression is evaluated once, the underlying operation is performed only after normal RHS completion, and one final write occurs. Abrupt RHS completion performs no operator or final write and rolls back no earlier effect.

## Postfix increment and decrement

```duj
Int64 i = 0
i++
i--
```

`i++` and `i--` are statement-only mutation sugar:

- The target must be an EXISTING, INITIALIZED, assignable binding.
- The increment domain is **Int64 only**. The unit step is the frozen `Int64 + Int64` / `Int64 - Int64` authority applied to the constant `1`; Float64 has no exact-type unit-increment authority, so `Float64 x++` is invalid.
- The statement's outward result is Unit. `i++` is never a value-producing expression: `Int64 x = i++`, `println(i++)`, and `i++ + 1` are invalid.
- Prefix `++i` / `--i` and any chained form (`i++++`, `++i++`) are not part of the migrated surface. See [Reserved and Deferred Syntax](../appendices/reserved-and-deferred-syntax.md).

## Reinitialization

An existing binding can have no current value because it was declared without an initializer or because a Move/consume operation transferred its value away.

Assignment to such a binding reinitializes it:

```duj
message = "first"
other = message
message = "second"
```

The final line is legal reinitialization.

## What decides the meaning of `x = e`

Two independent facts matter:

1. **lexical resolution** — whether the binding already exists;
2. **flow/ownership state** — whether that binding is initialized, uninitialized, or moved-from/consumed.

Lexical existence distinguishes first binding from assignment. Flow/ownership state distinguishes overwrite from reinitialization.

## Copy and Move behavior

The assignment syntax itself does not choose Copy versus Move. The source value's type semantics do.

See [Ownership and Lifetime](ownership-and-lifetime.md).
