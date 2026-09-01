---
title: Exact Classification
applies_to: "0.0.3"
document_kind: language-reference
---

# Exact Classification

Applies to: **DualJ 0.0.3**

DualJ 0.0.3 defines two exact real-number classification types, `Rational` and `Irrational`, and a dedicated persistent declaration form whose binding may hold either class over its lifetime.

## Exact values

`Rational` and `Irrational` values are exact. A `Rational` value is an exact rational number; an `Irrational` value is an exact irrational real number. `Float64` and `Float32` are approximate types and are never a substitute for an exact value: there is no implicit conversion between exact and approximate types in either direction.

There are no `Rational` or `Irrational` literals. Exact values enter source through the `sqrt` construction intrinsic and through closed exact arithmetic:

```duj
Irrational x = sqrt(2)
Rational y = sqrt(4)
```

`sqrt` accepts exactly one argument, which must be a non-negative `Int64` literal; a computed or bound `Int64` argument is not accepted in 0.0.3. Its result class is value-dependent: the square root of a perfect square is `Rational`, otherwise `Irrational`.

Exact `+`, `-`, and `*` are closed over the exact classes. Some exact operations have a value-dependent result class; for example, `Irrational * Irrational` is statically a numeric classification fork with the two NORMAL alternatives `Irrational ? Rational`, which must be resolved through the ordinary result-alternative machinery (`handle`, `try` where applicable, `discard`, direct forwarding, or absorption into a classification binding as defined below). See [Function Result Alternatives](../functions/result-alternatives.md).

Exact division and exact comparisons (`==`, `!=`, `<`, `<=`, `>`, `>=`) have no classification authority in 0.0.3: applying them to an exact-class operand is invalid.

The only exact-to-approximate crossing is the explicit approximation intrinsics `approx.float32(x)` and `approx.float64(x)`, which accept an exact (`Int64`, `Rational`, or `Irrational`) argument and produce a `Float32` or `Float64` value. Applying them to an already-approximate argument is invalid; there is no approximate-to-exact path.

## Persistent exact-classification declarations

```duj
Rational ? Irrational x
```

declares ONE persistent binding whose **declared domain** is exactly `{Rational, Irrational}`. The reversed spelling `Irrational ? Rational x` is accepted and canonicalizes to the SAME declared domain, whose canonical presentation order is `Rational, Irrational`.

This is a dedicated contextual declaration form. It is NOT a general union type:

- there is no general `TypeExpr ? TypeExpr` grammar: outside this declaration form, `?` appears only in function result contracts (see [Function Result Alternatives](../functions/result-alternatives.md)), never in ordinary TypeExpr positions such as expression or parameter types;
- `Rational ? Rational x`, `Irrational ? Irrational x`, and arbitrary domains such as `Int64 ? Float64 x` are invalid;
- no Optional, no nullable value, no third runtime numeric type, and no general sum type is introduced.

Initializers and multiple declarators follow the ordinary declaration rules: `Rational ? Irrational a = sqrt(4), b` declares two bindings of the same declared domain.

## Slot states

A persistent classification binding has exactly three logical slot states:

- **U (Empty)**: the slot holds no runtime value. U is not null, not `Optional.None`, not a runtime value, and not printable as a value. Reading the binding as an ordinary value while it is U is rejected through the ordinary uninitialized-binding authority.
- **Q**: the slot holds a present owned value whose authoritative runtime type is `Rational`.
- **I**: the slot holds a present owned value whose authoritative runtime type is `Irrational`.

The declared domain is permanent binding metadata for the complete lexical lifetime. The current state is the slot's emptiness plus, when present, the authoritative type of the current value. No parallel class tag exists beside a value, so a state such as "slot says Rational but the payload is Irrational" is not representable.

## Assignment

The declared domain is the assignment authority for the whole lifetime; it does not change and does not narrow. Successful ordinary assignments may perform:

```text
U -> Q    U -> I    Q -> Q    Q -> I    I -> I    I -> Q
```

There is no ordinary `Q -> U` or `I -> U`. U arises only from beginning a new lexical lifetime: every re-entry of a loop body, branch, or `handle` case body starts a loop-local or case-local declaration Empty again.

Assignment is transactional:

1. the right-hand side is fully evaluated;
2. its exact class is validated against the declared domain;
3. the new owned value is prepared;
4. only then is the slot state committed;
5. the old owned value is retired as the commit lands, under the frozen ownership rules.

If right-hand-side evaluation fails — for example an ERROR alternative propagates through `try` — the outcome propagates WITHOUT touching the destination slot: the old value remains, identical in value and class. A statically out-of-domain class means the program never runs.

Assignment from another exact binding performs the frozen exact immutable Copy: the destination receives a fresh value identity sharing the same immutable exact payload.

## Target-domain absorption of unresolved forks

An unresolved exact classification fork, such as `sqrt(2) * sqrt(3)`, may initialize or assign to a persistent classification binding IF AND ONLY IF the binding's declared domain is exactly `{Rational, Irrational}`:

```duj
Rational ? Irrational x
x = sqrt(2) * sqrt(3)
```

The declared domain of the target is the contextual authority that permits absorption. The committed runtime class is the actual exact class of the computed value: `sqrt(2) * sqrt(2)` is exactly `2` (Rational), while `sqrt(2) * sqrt(3)` is exactly `sqrt(6)` (Irrational).

Ordinary contexts that rejected unresolved forks continue to reject them unchanged.

## Reads and elimination

An ordinary read of a persistent classification binding denotes the persistent `{Rational, Irrational}` classification unless flow-sensitive narrowing applies (see [Typestate Observation and Narrowing](../values/typestate-observation.md)). The canonical elimination is `handle` over the binding, whose cases dispatch on the authoritative runtime type of the current value:

```duj
Rational ? Irrational x
x = sqrt(4)
handle x
case Rational r
    println(r)
case Irrational i
    println(i)
end
```

`handle` on a classification binding consults the permanent declared domain, never a narrowed current class. A case may be unreachable on a given path, but the protocol is unchanged.

## Reference Engine readiness

Source checking of exact classification is backend-independent: `dualj check` validates these programs in every configuration.

Reference Engine EXECUTION of exact values requires the optional exact algebraic backend. Without it, the same programs remain valid DualJ but are not executable: the tool reports the valid-but-not-executable boundary (exit code 5 is Tool behavior; see [`dualj` CLI](../../tool-reference/dualj-cli.md)). Exact classification is never silently lowered, a declared domain is never erased to an ordinary type, and Empty is never executed as null.

The readiness boundary is whole-callable: a function that declares a persistent classification binding must be able to execute both possible exact payload classes, even on paths where the binding is observed while still Empty.

## Observation

The current class of a classification binding can be observed without reading its value through the dedicated observation forms `x.type()` and `x.istype(...)`, including while the slot is Empty. See [Typestate Observation and Narrowing](../values/typestate-observation.md).
