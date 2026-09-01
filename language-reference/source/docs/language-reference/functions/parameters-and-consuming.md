---
title: Parameters and consuming
applies_to: "0.0.3"
document_kind: language-reference
surface_ids: [L3, L18]
---

# Parameters and `consuming`

Applies to: **DualJ 0.0.3**

## Ordinary parameters borrow

An ordinary parameter uses the default caller-retains/read contract:

```duj
function show(Int64 x) -> Int64
    x
end
```

The caller retains ownership. The function receives read access allowed by the parameter contract.

For Move types, borrowing does not give the callee permission to move the caller's value out as an owned result.

## `consuming` parameters

`consuming` is a contextual spelling in parameter position:

```duj
function id(consuming String s) -> String
    s
end
```

The parameter shape is `consuming TypeExpr name`: the contextual `consuming` modifier comes before the parameter's own TypeExpr.

Ownership transfers to the callee at function entry. The same value instance crosses the consuming boundary; consuming is not a Copy operation.

A consuming parameter is legal for Copy types too. The boundary still establishes callee ownership even though the type does not carry Move cleanup semantics.

## Call-site acknowledgement

When a transferring parameter consumes a caller-visible named source, the call acknowledges the transfer:

```duj
value = id(consuming message)
```

The call-site marker is acknowledgement of the parameter contract. It does not independently invent an ownership transition.

Using `consuming` on a non-transferring parameter is invalid. Omitting the acknowledgement when a named caller source is transferred is invalid.

Consuming a value that the caller does not own is invalid.

## Argument evaluation order

Under EO-0, a function or method-shaped invocation evaluates its callable or receiver first, then evaluates arguments **strictly left-to-right**, then invokes the callee.

All arguments are evaluated before ownership transfer is committed at call entry. This ordering is part of the frozen callable semantics and is a language guarantee for calls.

If evaluation of an argument completes abruptly, later arguments are not evaluated and the callee is not invoked. Effects of the callable/receiver and earlier arguments are not rolled back.

A later argument cannot consume, retire, or replace authority that an earlier argument's established witness still requires.

The same EO-0 constitution freezes eager binary operands as left then right. See [Operators](../expressions/operators.md).
