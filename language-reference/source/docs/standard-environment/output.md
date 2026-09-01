---
title: Output
applies_to: "0.0.3"
document_kind: standard-environment
surface_ids: [SE1, SE2]
---

# Output

Applies to: **DualJ 0.0.3**

DualJ 0.0.3 provides two canonical compiler-owned output intrinsics, `print` and `println`.

```duj
function main() -> Unit
    message = "hello"
    println(message)
    print(message)
    println(42)
end
```

## Byte laws

- `print(x)` writes the canonical presentation of `x` and appends NOTHING.
- `println(x)` writes the canonical presentation of `x` followed by exactly one newline (LF).

Both return `Unit`. Calling them does not consume a Move argument binding.

## Printable domain

The argument must be a single value of a printable type. The printable domain in 0.0.3 is exactly:

- `String` (including interpolated Strings);
- `Int64`;
- `Bool`;
- `Float64`;
- `Float32`;
- `Rational` and `Irrational` (exact presentation, never approximation);
- `TypeInfo` (the canonical typestate presentation produced by `x.type()`).

`Unit`, `VectorFloat64`, nominal Struct values, and unresolved multi-alternative results are not printable. `print`/`println` calls take exactly one argument.

Presentation of an exact value renders the exact value (for example `sqrt(2)`), never a Float64 approximation. Printing exact values is valid in every configuration; executing that output requires the exact algebraic backend, exactly like the rest of exact-classification execution (see [Exact Classification](../language-reference/types/exact-classification.md)).

## Language boundary

`print` and `println` are compiler-owned intrinsics, not `print` statements and not grammar primitives. They are resolved only when the callee name does not resolve to a user-declared function.

The 0.0.3 Standard Environment defines no stdin API, file I/O API, or additional print variants.
