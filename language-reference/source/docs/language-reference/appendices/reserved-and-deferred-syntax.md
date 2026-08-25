---
title: Limitations and Deferred Syntax
applies_to: "0.0.2"
document_kind: language-reference
---

# Limitations and Deferred Syntax

Applies to: **DualJ 0.0.2**

This page is the consolidated boundary map for DualJ 0.0.2. It records what is not part of the current language, what is valid language but not executable by the current Reference Engine, what the Standard Environment or stock CLI does not provide, and where the language reference intentionally leaves an authority gap.

It is **not a roadmap**. Nothing listed here implies that a future DualJ version will add the feature.

## Read the category before reading the item

The word “unsupported” is intentionally avoided because it collapses different states.

| Category | Meaning |
|---|---|
| **Not-0.0.2** | source-visible or grammar-recognized surface whose semantics are not part of DualJ 0.0.2 |
| **SourceInvalid / absent** | the 0.0.2 language does not define the source feature |
| **Defined but NotExec** | valid DualJ semantics exist, but the 0.0.2 Reference Engine cannot execute the relevant case |
| **Standard Environment limitation** | not supplied by the canonical 0.0.2 host environment; not a grammar rule |
| **Tool limitation** | behavior/constraint of the stock `dualj` product rather than `.duj` semantics |
| **Authority gap** | current implementation behavior exists, but this reference does not promote it into a language guarantee |

For the full status model, see [Status and Scope](../foundations/status-and-scope.md).

## Grammar-recognized but Not-0.0.2

### `for` iteration semantics

`for` and `in` are globally reserved keywords and the parser recognizes:

```text
for x in expression
    body
end
```

Usable iterable/iteration semantics are **Not-0.0.2**. Parser recognition does not certify a valid for-loop program.

See [Iteration Statements](../statements/iteration-statements.md).

### Quantity element references

```text
\\cmd_[d]
```

is grammar-recognized, but place/projection semantics for this element-reference form are Not-0.0.2.

See [Quantity Symbols](../expressions/quantity-symbols.md).

### Quantity iteration references

```text
\\cmd_(d)
```

is grammar-recognized, but iteration-reference semantics are Not-0.0.2.

See [Quantity Symbols](../expressions/quantity-symbols.md).

### Recursion

Ordinary function syntax and call syntax can form a recursive dependency, and the analysis pipeline detects it, but a complete recursive callable contract is not established in 0.0.2.

Recursive callable semantics are therefore not a usable 0.0.2 capability.

See [Functions and Calls](../functions/functions-and-calls.md).

## SourceInvalid or absent 0.0.2 language features

The following are not Defined DualJ 0.0.2 language features.

### Removed declaration spelling

The pre-0.0.1 colon-typed declaration spelling is **removed**, not deprecated and not aliased:

```text
x : Int64            # Invalid
x : Int64 = 1        # Invalid
function f(x : Int64) -> Int64  # Invalid
function f(consuming s : String) -> Unit # Invalid
struct P
    x : Float64      # Invalid
end
```

DualJ 0.0.2 declares bindings type-first (`Int64 x`, `function f(Int64 x) -> Unit`, `Float64 x` fields). No compatibility mode, migration flag, warning-then-accept, or automatic rewriting exists.

### Prefix and chained increment

Prefix `++i` / `--i` and chained forms are **not part of the migrated surface**: `++i`, `--i`, `i++++`, `++i++` are Invalid. No AST node exists for them.

Chained increment is **closed**: `REJECT / CLOSED`, not a backlog feature. Prefix increment/decrement is deferred pending an independent decision (statement-only duplicates postfix; value-producing would open side-effect expression semantics).

### Compound-assignment extensions

Compound assignment is restricted to existing ordinary assignable binding targets. `object.field += x`, `array[i] += x`, and `foo().x += x` are not 0.0.2 forms, and `\=` does not exist.

### Ownership/member operations

- general `consume x` expression syntax;
- field mutation such as `p.x = value`;
- moving a Move-typed field out of a Struct;
- methods;
- consuming receivers;
- arbitrary rvalue member roots.

The supported ownership-transfer source surface is the `consuming` parameter/call-boundary mechanism. See [Parameters and `consuming`](../functions/parameters-and-consuming.md) and [Structs](../types/structs.md).

### Type/program structure

- type generics / type-parameter syntax;
- modules;
- imports;
- multi-file source-program composition;
- overload resolution.

Result alternatives are not general unions, and neither is the persistent exact-classification declaration (`Rational ? Irrational x`): both are closed, dedicated forms over statically declared alternatives/domains. Ordinary TypeExpr does not accept `?` or `!`, and 0.0.2 has no `A | B`, default/wildcard handle case, guard, or-pattern, expression-valued handle statement, automatic ERROR conversion, open/generic result row, `Never`, throw/catch, async result carrier, result FFI ABI, or entrypoint ERROR mapping. See [Function Result Alternatives](../functions/result-alternatives.md) and [Exact Classification](../types/exact-classification.md).

`Unclarified` is not a type and not a value. It exists only as an `istype(...)` pattern family; declarations, parameters, and result annotations involving any `Unclarified` spelling are invalid, and there is no general `TypeExpr <...>` grammar. See [Typestate Observation and Narrowing](../values/typestate-observation.md).

The only narrowing authority is the direct `x.istype(...)` guard. DualJ 0.0.2 does not define `Bool` predicate provenance, narrowing through `!`/`&&`/`||`, narrowing of arbitrary expressions, fields, or unstable places, or dynamic type patterns.

The stock CLI accepts one source file as the program input; this tool fact does not create a module system.

### String operations

DualJ 0.0.2 does not define:

- String concatenation;
- indexing;
- length;
- String comparison;
- formatting.

All binary operators on `String` are SourceInvalid in 0.0.2. String interpolation (`$"...{expression}..."`) IS defined and is the canonical way to build a String from values. See [String](../types/string.md) and [Operators](../expressions/operators.md).

### Operators and numeric syntax

DualJ 0.0.2 does not define these as operators/source forms:

```text
&&
||
!      (unary logical-not)
%
\=     (not a compound-assignment member)
```

A single `\` token is parser-recognized and has a precedence position, but no semantic binary-operator rule authorizes it; a binary use is Invalid. See [Operators](../expressions/operators.md).

Generic type-parameter shape (`Vector<Float64>`, `Map<String, Vector<Float64>>`) is not implemented in 0.0.2. The current TypeExpr is a single identifier, so no semantic-feedback parsing exists today; the future generic/comparison ambiguity (`a < b > c`) remains bounded and unfrozen.

Compound assignment and postfix increment/decrement are never value-producing: `Int64 y = (x += 1)`, `println(i++)`, and `i++ + 1` are Invalid. They also never apply to a binding that does not already exist: `x += 1` with no visible `x` is Invalid (no implicit first binding).

## Defined language cases that are NotExec

These are **not missing language semantics**. They are valid-language / current-engine gaps.

| Defined language case | Reference Engine 0.0.2 |
|---|---|
| `Int64 / Int64` | NotExec |
| `Bool < Bool`, `Bool <= Bool`, `Bool > Bool`, `Bool >= Bool` | NotExec |
| `VectorFloat64 == != < <= > >= VectorFloat64` | NotExec |
| same-type nominal Struct `== != < <= > >=` | NotExec |
| syntactically valid integer literal whose digits exceed the engine's Int64 decode range | source remains valid; engine NotExec |
| exact-classification programs (exact `sqrt`/arithmetic, `Rational ? Irrational` bindings, `type()`/`istype(...)`) | executable only with the optional exact algebraic backend; otherwise valid but NotExec — see [Exact Classification](../types/exact-classification.md) |
| cleanup-bearing (Move-field) Struct construction and field access | NotExec — see [Structs](../types/structs.md) |

VectorFloat64 arithmetic (`+ - * /`) is **not** in this table because it is SourceInvalid, not a Reference Engine gap. Exact division and exact comparisons are likewise SourceInvalid, not engine gaps.

See [Operators](../expressions/operators.md) and [Literals](../types/literals.md).

## Standard Environment limitations

The canonical DualJ 0.0.2 output facility is the compiler-owned `print`/`println` intrinsic pair documented in [Standard Environment Output](../../standard-environment/output.md). The environment does not provide:

- stdin input;
- file I/O;
- additional print/format variants;
- output of values outside the printable domain (for example `Unit`, `VectorFloat64`, or nominal Struct values).

These are Standard Environment boundaries, not missing grammar constructs.

## Stock CLI / execution-product limitations

The stock `dualj` CLI has a deliberately small execution surface.

### Entry policy

`dualj run` selects the root-level function named `main` and applies the current entry eligibility rules, including zero source parameters and explicit `-> Unit`.

A source file can therefore be valid DualJ while having no entry that `dualj run` can execute.

### Execution controls

The stock CLI installs no default execution step budget or host-cancellation control. A genuinely divergent loop can therefore continue running until an external action terminates the process.

Exit-code paths for execution resource limits or host cancellation exist at the execution-control/embedder layer but are not ordinary stock-CLI triggers.

See [`dualj` CLI](../../tool-reference/dualj-cli.md).

## EO-0 constitutional amendment and remaining authority gap

EO-0 deliberately promotes deterministic sequencing for the current eager expression surface into a language promise. It does not make absent expression or destination forms part of 0.0.2.

### General binary operand evaluation order — closed

The former authority gap is closed by the 2026-08-17 EO-0 constitutional amendment. Eager binary operands evaluate left-to-right before the operator. Calls evaluate callable/receiver, arguments left-to-right, then invoke. Abrupt completion skips later eager siblings; earlier effects are not rolled back.

Array/index places and general place assignment remain absent source forms, so EO-0 records no current execution claim for them. `&&` and `||` also remain absent rather than being introduced by this amendment.

See [Operators](../expressions/operators.md) and [Parameters and `consuming`](../functions/parameters-and-consuming.md).

### Value-returning `return` inside a loop body

The current implementation has a specific behavior for non-Unit `return expression` occurring inside loop bodies, while tested Unit-return cases are established. DLR-0 did not identify sufficient frozen authority to generalize the implementation behavior into a broader language rule.

The reference therefore does not claim such a general guarantee.

See [Return Statements](../statements/return-statements.md).

## Boundaries that are not language limitations

Some frequently encountered constraints belong to another documentation layer:

- `.duj` is the conventional source extension, but the CLI does not enforce it as language syntax;
- `main` entry selection is Tool Reference policy, not a special language declaration;
- `print` / `println` are compiler-owned output intrinsics, not statements;
- `.policy` and `.target` are separate domains, not missing `.duj` keywords.

See [Status and Scope](../foundations/status-and-scope.md).

## Summary

When a DualJ 0.0.2 program cannot be written or run, identify the layer first:

```text
Is the source form part of 0.0.2 semantics?
    no  -> Not-0.0.2 or SourceInvalid/absent

Is it valid DualJ but the Reference Engine cannot execute it?
    yes -> NotExec

Is the missing facility host/CLI behavior rather than language syntax?
    yes -> Standard Environment or Tool limitation

Does only implementation behavior exist without frozen language authority?
    yes -> authority gap; the DLR makes no new promise
```
