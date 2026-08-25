---
title: DualJ Standard Environment
applies_to: "0.0.2"
document_kind: standard-environment
---

# DualJ Standard Environment

Applies to: **DualJ 0.0.2**

The Standard Environment contains canonical source-visible facilities that are available to `.duj` programs but are not declared by user source.

DualJ 0.0.2 provides the compiler-owned output intrinsics:

- [`print(x) -> Unit`](output.md)
- [`println(x) -> Unit`](output.md)

and the numeric intrinsics documented with their owning language pages: `sqrt` and `approx.float32`/`approx.float64` (see [Exact Classification](../language-reference/types/exact-classification.md) and [Built-in Types](../language-reference/types/builtin-types.md)).

These intrinsics use ordinary call-expression syntax but are not user-declared callables and are not part of the grammar. A user-declared function of the same name takes precedence: the intrinsic is consulted only when the callee did not resolve to a user-declared function.

Test-only injected host callables are not part of the production Standard Environment.
