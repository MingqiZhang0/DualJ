---
title: Typestate Observation and Narrowing
applies_to: "0.0.2"
document_kind: language-reference
---

# Typestate Observation and Narrowing

Applies to: **DualJ 0.0.2**

DualJ 0.0.2 defines two dedicated observation forms for a persistent exact-classification binding (see [Exact Classification](../types/exact-classification.md)) and the flow-sensitive narrowing that follows from them.

## Three separate facts

For one persistent declaration:

```duj
Rational ? Irrational x
```

three different facts exist and MUST NOT be conflated:

1. **Declared domain** — the permanent binding metadata `D(x) = {Rational, Irrational}`. It is the assignment and classification-protocol authority for the complete lexical lifetime. It never narrows.
2. **Runtime typestate** — exactly one of Empty (U), Rational (Q), or Irrational (I) at each point of each execution. Empty is an empty slot with no runtime value, not a fabricated value.
3. **Flow knowledge** — a compiler-only set of possible typestates on a control-flow path, drawn from `{U}`, `{Q}`, `{I}`, `{Q,I}`, `{U,Q}`, `{U,I}`, `{U,Q,I}`. It is never a source type, a runtime value, a result alternative, or a declared domain.

Compiler uncertainty such as `{Q,I}` is NOT runtime Unclarified: it means every execution has a present concrete value and the compiler does not know which class is active. Unclarified is the observation of an Empty slot.

## Observation forms

Two dedicated forms observe the current typestate of a stable binding root:

```duj
x.type()
x.istype(Rational)
```

These receiver-looking forms are dedicated syntax, not calls, fields, or methods. The receiver MUST be the name of a persistent classification binding. Rvalue receivers such as `foo().type()`, other member spellings such as `x.foo()`, and `x.type(1)` are invalid; no general method or receiver system exists.

Observation is not an ordinary value read. It is therefore legal while the slot is Empty, and it never copies, moves, or otherwise touches a payload, never alters ownership or slot state, and never changes the declared domain.

### `type()` and TypeInfo

`x.type()` produces a `TypeInfo` value: an immutable, Copy, cleanup-free descriptor of the currently observed typestate. Its canonical presentations are:

| Current typestate | `x.type()` presents |
|---|---|
| Empty (U) | `Unclarified<Rational,Irrational>` |
| Rational (Q) | `Rational` |
| Irrational (I) | `Irrational` |

`TypeInfo` is printable through the ordinary output intrinsics. DualJ 0.0.2 defines no user construction of `TypeInfo`, no String conversion, no equality or dispatch over it, and no `TypeInfo`-to-type conversion. This is not unrestricted reflection.

### `istype(...)` and TypePattern

`x.istype(P)` is a `Bool` expression meaning: the currently observed typestate of `x` satisfies the statically resolved pattern `P`. The argument is syntax, not an expression; a dynamic pattern such as `x.istype(t)` does not exist.

The patterns are the concrete class spellings `Rational` and `Irrational`, plus the Unclarified observation family:

- `Unclarified` and `Unclarified<>` are equivalent open-family patterns and match any Unclarified observation;
- `Unclarified<Rational, Irrational>` is an exact domain specialization and matches only the Unclarified state of a binding whose canonical declared domain is exactly `{Rational, Irrational}`. Argument order does not matter: `Unclarified<Irrational, Rational>` denotes the same pattern. This is exact domain matching, not subset matching.

For a binding with declared domain `{Rational, Irrational}` whose slot is Empty:

```text
x.istype(Unclarified)                    == true
x.istype(Unclarified<>)                  == true
x.istype(Unclarified<Rational, Irrational>) == true
x.istype(Rational)                       == false
x.istype(Irrational)                     == false
```

Once the slot contains a Rational or Irrational value, every Unclarified pattern is false for that binding.

Unclarified is an observation/type-pattern family. It is NOT null, not Optional, not a runtime payload, not a third result alternative, and not a general union. No `TypeExpr <...>` production exists: declarations, parameters, and result annotations involving any Unclarified spelling are invalid.

## Flow narrowing

Flow narrowing changes only what the compiler knows on a control-flow path. It does NOT change the declaration, the permanent declared domain, or any runtime value.

Only a direct condition `if x.istype(P)` (including `elseif x.istype(P)`, which is nested-`if` syntax) carries refinement. The true branch receives the states consistent with the pattern; the false/residual branch receives the remaining states. With incoming flow knowledge `{U,Q,I}`:

```text
if x.istype(Rational)
    true branch:  {Q}
    false branch: {U,I}
```

The false branch is NOT simply Irrational: Empty may still be possible. Refinement is exact finite-set intersection and difference; there are no pattern-specific else shortcuts.

A stored `Bool` carries no predicate provenance, and DualJ 0.0.2 defines no `!`, `&&`, or `||` narrowing rules: only the direct guard form narrows.

Narrowed ordinary reads become flow-sensitive. When the compiler knows the typestate is exactly `{Q}`, reading the binding in an ordinary context yields a `Rational` value, and likewise for `{I}`:

```duj
Rational ? Irrational x
x = sqrt(4)
if x.istype(Rational)
    Rational rational = x
    println(rational)
end
```

When the knowledge is `{Q,I}`, the read keeps the existing unresolved classification-fork behavior. When Empty remains possible, the ordinary read is rejected exactly as an uninitialized read. Observation through `type()` and `istype()` is not affected: it stays legal in every state.

A narrowing derived from a guard applies only to the guarded binding (the stable place). Fields, call results, and other places do not narrow.

## Assignment and narrowing

Assignment compatibility always consults the permanent declared domain, never a narrowed current class. A successful assignment invalidates stale narrowing and installs the knowledge corresponding to the new value: a Rational right-hand side installs `{Q}`, an Irrational right-hand side installs `{I}`, and an absorbed fork installs `{Q,I}`.

A failed or propagated assignment leaves the destination knowledge exactly unchanged; the transactional assignment law of [Exact Classification](../types/exact-classification.md) applies.

Copying from a narrowed source preserves the source and installs the corresponding destination possibility; the fresh value identity means later source and destination changes do not propagate as aliases.

## Narrowing and loops

Narrowing participates in the fixed-point reasoning of `while` loops:

- the loop body receives the condition-true refinement of a direct guard;
- `continue` contributes the current knowledge to the loop back-edge;
- an assignment inside the loop can invalidate narrowing, and no condition refinement survives a write unless the next test re-establishes it;
- the post-loop state joins the condition-false exit with every `break` exit targeting the loop.

A `break` taken while a binding is known Rational therefore preserves Rational as a post-loop possibility, so the post-loop state cannot in general be treated as "not Rational".

`return` is abrupt and never joins the normal continuation. Re-entering a lexical lifetime — for example a loop-local or case-local declaration — creates a fresh Empty slot with fresh knowledge and cannot inherit stale facts from a previous iteration or activation.

## Interaction with `handle`

`handle` over a classification binding remains declared-domain based: it is legal according to the permanent `D(x)` even when flow knowledge is a singleton. Its exhaustive cases, `try`, direct forwarding, result roles, and fork absorption are not redefined by narrowing. A case may be unreachable on a given path, but the protocol is unchanged.

## Deferred observation features

DualJ 0.0.2 does not define: general unions, Optional/null, algebraic sums, generic `TypeExpr` syntax, general methods or receivers, narrowing of arbitrary expressions or fields, narrowing of unstable places, dynamic type patterns, `Bool` predicate provenance, logical predicate composition (`!`, `&&`, `||`) for narrowing, arbitrary `TypeInfo` construction/equality/dispatch, or general reflection. See [Limitations and Deferred Syntax](../appendices/reserved-and-deferred-syntax.md).
