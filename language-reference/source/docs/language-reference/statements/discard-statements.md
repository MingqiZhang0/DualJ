---
title: Discard Statements
applies_to: "0.0.3"
document_kind: language-reference
surface_ids: [L27]
---

# Discard Statements

Applies to: **DualJ 0.0.3**

DualJ provides an explicit discard construct whose semantic legality is governed by discardability.

## Expression form

```text
discard expression
```

For the production 0.0.3 authority, discardability is established for results that are:

- Owned;
- semantically independent; and
- one of the scalar built-in types `Int64`, `Float64`, or `Bool`, or one of the Copy, cleanup-free types `Rational`, `Irrational`, or `TypeInfo`.

Example:

```duj
function main() -> Unit
    discard 1 + 1
end
```

## Block form

```text
discard
    body
end
```

The block form can appear in grammar statement positions. Its discarded result is subject to the same discardability authority.

If the block is semantically valid and completes normally, the discard construct completes as Unit whether it appears in tail or non-tail position.

```duj
function main() -> Unit
    discard
        1 + 1
    end
end
```

## Values without established discardability

In the production 0.0.3 authority, discardability is not established for String, VectorFloat64, Float32, nominal Struct, Unit, borrowed results, or non-independent results. Such cases do not receive a valid discard certificate; current analysis reports the necessary discardability information as unavailable.

This is distinct from pretending the operation is an executable discard.

## Ownership

Discard does not imply Copy. A discard is only permitted when the semantic authority establishes that throwing away the produced result is safe under the current ownership rules.

## Interaction with function results

A valid discard block completes normally as Unit. Its inner tail value must not escape as the surrounding function result.

For a result-aware callable, `discard f()` is a dedicated protocol operation: the call is evaluated once and whichever declared alternative is active is consumed with its required cleanup. This does not make the payload type generally discardable in unrelated ordinary expression contexts.

In `discard try f()`, an ERROR alternative propagates out of the current function before discard is reached. Only the NORMAL payload exposed by `try` is discarded.

## Interaction with return

The 0.0.3 result-production rules do not permit one function frame to mix explicit `return` and explicit `discard`.
