---
title: Function Result Alternatives
applies_to: "0.0.3"
document_kind: language-reference
---

# Function Result Alternatives

Applies to: **DualJ 0.0.3**

A function result contract is a closed, statically declared set of semantic alternatives:

```text
function-result-contract := result-alternative ("?" result-alternative)*
result-alternative       := type ("!")?
```

An alternative without `!` has the NORMAL role. An alternative with `!` has the ERROR role. In function result contracts and exact `case` selectors, `?` and `!` do not create a general union type and are not accepted by ordinary TypeExpr positions. (`?` has one additional dedicated use outside result contracts: the persistent exact-classification declaration `Rational ? Irrational x`, defined in [Exact Classification](../types/exact-classification.md). That form is likewise not a general union type.)

```duj
function parseLike(Bool chooseError) -> Int64 ? String!
    if chooseError
        "bad"
    else
        42
    end
end
```

The payload type is canonicalized using the ordinary type-identity authority. A canonical payload may occur only once in a contract, regardless of role, so `A ? A`, `A! ? A!`, and `A ? A!` are invalid. Source order is retained for diagnostics and documentation only; it is not dispatch priority and does not define runtime tag numbering.

## Ordinary production and direct forwarding

An ordinary result expression is formed in the enclosing function's result context. Its payload selects the unique alternative accepted by the existing ordinary result-production authority and thereby establishes that alternative's role. DualJ 0.0.3 currently performs no implicit numeric promotion or conversion, so this selection is exact for the current source language. An `if` in result context distributes that context to its terminal branches; it does not construct an anonymous union or join heterogeneous payload types.

A bare unresolved result-aware call in `return` or tail position is direct forwarding. Every statically declared source alternative must have an exact canonical payload and role target in the enclosing contract, and ownership/lifetime transport must be legal. Direct forwarding performs no ordinary conversion and never changes ERROR into NORMAL.

After a `handle` statement selects a branch, its binder is an ordinary payload value. Returning that binder is a new ordinary result-production event; the handled role is not attached to the binder.

## `try`

`try` accepts exactly one callable invocation boundary:

```text
try callable-invocation-expression
```

For an ordinary single NORMAL result, `try` is an identity operation. For a non-trivial contract, exactly one NORMAL alternative is required. Its payload continues as an ordinary value. Every ERROR alternative exits the current function through an exact same-payload, same-role target in the enclosing result contract. ERROR propagation performs no widening, wrapping, ordinary conversion, or role conversion, and it uses the normal scope-exit cleanup and lifetime authorities.

`try outer(inner())` does not resolve `inner()` merely because it is nested in the tried call. A non-trivial inner call needs its own `try`, handler, discard, or direct-forwarding context.

## Exhaustive `handle` statements

The statement-only handler form evaluates its invocation once and requires each statically declared alternative exactly once:

```duj
function parseLike(Bool chooseError) -> Int64 ? String!
    if chooseError
        "bad"
    else
        42
    end
end

function classify(Bool chooseError) -> Int64
    handle parseLike(chooseError)
    case Int64 value
        return value
    case String! error
        return 0
    end
end
```

Cases dispatch by exact canonical payload identity and role, not source order, subtype/RTTI matching, or runtime tag ordinal. A binder has the ordinary payload type; `!` never enters its type. A binderless case consumes and cleans its active payload before executing the branch body.

`Unit` and `Unit!` are legal alternatives and binderless selectors. A Unit case with a binder is invalid because Unit has no bindable payload. `Unit!` remains an ERROR alternative; it is not `Never`.

The handler is a statement, not an expression. It has no default/wildcard, guards, fallthrough syntax, or expression-valued form. Normal case completion yields Unit. If every reachable case terminates, the continuation after `end` is unreachable and no tail result is required there.

`handle` is globally reserved. `result` is an ordinary identifier and has no handler meaning.

## `handle` over a classification binding

The same statement form eliminates a persistent exact-classification binding (see [Exact Classification](../types/exact-classification.md)):

```duj
Rational ? Irrational x
x = sqrt(2)
handle x
case Rational r
    println(r)
case Irrational i
    println(i)
end
```

The cases are the declared domain's classes; each binder receives an ordinary payload of the case's class. Case selection uses the authoritative runtime type of the current value. `handle` on a classification binding consults the permanent declared domain, never flow-narrowed knowledge, although a case may be unreachable on a given path; see [Typestate Observation and Narrowing](../values/typestate-observation.md).

A classification `handle` subject is a binding name, not a callable invocation; the invocation form and the binding form are the only two `handle` subjects in 0.0.3.

## Discard and entry boundaries

`discard f()` evaluates one result-aware call once and consumes whichever alternative is active, including exactly-once cleanup. `discard try f()` does not suppress ERROR propagation: discard is reached only on the exposed NORMAL path. The block form `discard … end` and the general discardability rules are defined in [Discard Statements](../statements/discard-statements.md).

An unresolved multi/error result contract cannot escape the program entrypoint. DualJ does not infer a process exit code, exception, or foreign ABI mapping from `!`.

## Ownership, lifetime, and representation

Result transport preserves the ordinary Copy/Move, cleanup, escape, and View lifetime rules. Establishing an outgoing payload occurs before cleanup of the source frame. A result wrapper does not extend a borrow or View lifetime.

ERROR alternatives are ordinary structured results plus explicit control flow, not exception/unwind machinery. Physical tags and payload layout are implementation details and are not language ABI.

## EO-0 interaction

Result propagation obeys the EO-0 constitutional sequencing rule. Eager binary operands evaluate left-to-right, and calls evaluate callable/receiver followed by arguments left-to-right before invocation. If `try` propagates an ERROR, later eager siblings and the enclosing operation or call are not executed; earlier effects remain and are not rolled back.

For current binding assignment, the binding destination is already designated, then the RHS runs once. ERROR propagation performs no final assignment. Array/index destinations and general place expressions do not exist in the current source surface; their future interaction is therefore not a Result Alternatives v0 conformance blocker. When such a surface is introduced, it must designate constituents once, retain provenance/lifetime, evaluate the RHS, suppress the final store on ERROR, and preserve earlier effects.

## Excluded forms

DualJ 0.0.3 does not define general union types, `A | B`, default/wildcard cases, guards, or-patterns, expression-valued handlers, `Never`, throw/catch, automatic error conversion, open/generic result rows, async result carriers, result FFI ABI mapping, or entrypoint ERROR mapping.
