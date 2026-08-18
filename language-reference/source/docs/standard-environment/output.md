---
title: Output
applies_to: "0.0.1"
document_kind: standard-environment
surface_ids: [SE1, SE2]
---

# Output

Applies to: **DualJ 0.0.1**

DualJ 0.0.1 provides two canonical output callables.

## `println(String) -> Unit`

```duj
function main() -> Unit
    message = "hello"
    println(message)
    println(message)
end
```

The parameter is caller-retains/read. Calling `println` does not consume a String binding. The host writes the String's UTF-8 bytes followed by a newline to standard output.

## `println_int(Int64) -> Unit`

```duj
function main() -> Unit
    println_int(42)
end
```

The parameter is caller-retains/read. The host writes the decimal Int64 representation followed by a newline to standard output.

## Language boundary

These callables are not `print` statements and are not grammar primitives. Their names/signatures come from the Standard Environment.

The 0.0.1 Standard Environment defines no stdin API, file I/O API, or additional print variants.
