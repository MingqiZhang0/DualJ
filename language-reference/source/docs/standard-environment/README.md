---
title: DualJ Standard Environment
applies_to: "0.0.1"
document_kind: standard-environment
---

# DualJ Standard Environment

Applies to: **DualJ 0.0.1**

The Standard Environment contains canonical source-visible host facilities that are available to `.duj` programs but are not language syntax or grammar primitives.

DualJ 0.0.1 provides exactly two canonical output callables:

- [`println(String) -> Unit`](output.md)
- [`println_int(Int64) -> Unit`](output.md)

Test-only injected host callables are not part of the production Standard Environment.
