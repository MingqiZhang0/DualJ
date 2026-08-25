---
title: Return Statements
applies_to: "0.0.2"
document_kind: language-reference
surface_ids: [L20]
---

# Return Statements

Applies to: **DualJ 0.0.2**

## Syntax

```text
return expression
return
```

`return expression` leaves the function with the expression's value. Bare `return` leaves the function with Unit.

## Result compatibility

An explicit return must be compatible with the function's established result contract. An explicit declared result type cannot be contradicted by a returned value.

## Control flow

Statements after an unconditional return can be unreachable without becoming syntactically illegal merely because they are unreachable.

## Interaction with discard

One function frame cannot mix explicit `return` and explicit `discard` forms under the 0.0.2 result-production rules.

## Loop-body caution

The current implementation has a specific rule affecting value-returning `return` statements inside loop bodies, while bare Unit returns in Unit functions are established as valid in tested cases. DLR-0 did not identify a sufficiently explicit frozen authority to generalize that implementation behavior into a broader language rule.

Accordingly, this reference does **not** claim a new general guarantee for non-Unit `return expression` from inside loops. This is an intentional specification boundary, not permission to infer implementation behavior as normative semantics.
