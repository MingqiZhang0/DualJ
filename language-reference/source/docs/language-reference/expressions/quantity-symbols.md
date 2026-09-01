---
title: Quantity Symbols
applies_to: "0.0.3"
document_kind: language-reference
surface_ids: [L11a, L11b, L11c]
---

# Quantity Symbols

Applies to: **DualJ 0.0.3**

DualJ 0.0.3 recognizes a catalog of quantity-style names introduced with two backslashes.

## Catalog

The catalog contains forty-one commands:

- 23 standard lowercase Greek-letter names;
- 6 lowercase variants: `varepsilon`, `vartheta`, `varkappa`, `varsigma`, `varphi`, `varrho`;
- 11 uppercase Greek-letter names;
- `hbar`.

The source spelling uses the ASCII command name, for example `\\alpha`, `\\Gamma`, or `\\hbar`.

Unknown quantity commands are invalid.

## Defined variable forms

These are Defined in DualJ 0.0.3:

```text
\\cmd
\\cmd_{d}
```

where `d` is a decimal identity label without leading zeros.

Quantity variables can participate in declaration, parameter, and binding-read behavior under the same ownership/type rules as ordinary bindings.

## Element and iteration references

These forms are grammar-recognized:

```text
\\cmd_[d]
\\cmd_(d)
```

but their place/projection/iteration semantics are **Not-0.0.3**. With an otherwise visible base binding, current semantic analysis reports that the necessary semantics are unavailable rather than establishing a valid 0.0.3 operation.

Parser recognition does not make these usable language features.

See [Limitations and Deferred Syntax](../appendices/reserved-and-deferred-syntax.md).
