---
title: Notation
applies_to: "0.0.2"
document_kind: language-reference
---

# Notation

Applies to: **DualJ 0.0.2**

This reference uses compact grammar fragments to describe source forms. They are descriptive notation for the 0.0.2 grammar, not a separate parser specification.

## Conventions

- Literal source text appears in code font, for example `function`, `:`, and `->`.
- A metavariable such as `expression` names a syntactic category.
- `[item]` means an optional item in prose grammar.
- `{item}` means zero or more repetitions in prose grammar.
- `A | B` means an alternative.
- `...` in prose examples is explanatory omission and is not literal DualJ syntax.

## Status annotations

A grammar-recognized form can still be **Not-0.0.2** at the semantic layer. The [Grammar Summary](../appendices/grammar-summary.md) links such forms to [Limitations and Deferred Syntax](../appendices/reserved-and-deferred-syntax.md).

## Terms

The [Glossary](../appendices/glossary.md) owns programmer-facing definitions such as *binding*, *value instance*, *Copy*, *Move*, and *tail result*.
