---
title: Status and Scope
applies_to: "0.0.3"
document_kind: language-reference
---

# Status and Scope

Applies to: **DualJ 0.0.3**

## What this reference defines

The DLR defines programmer-facing `.duj` source syntax and semantics for DualJ 0.0.3, including:

- lexical forms and grammar;
- types and literals;
- bindings and scopes;
- Copy, Move, borrow, and ownership transfer;
- expression and operator validity, including EO-0 deterministic sequencing on the current eager expression surface;
- functions and control flow;
- closed function-result alternatives, including `try`, exhaustive `handle` statements, result-aware `discard`, and legal direct forwarding;
- exact `Rational`/`Irrational` classification, persistent exact-classification bindings, and typestate observation with flow narrowing;
- String and Struct behavior.

## What this reference does not define

The DLR does not define:

- the internal AST, semantic-analysis data structures, prepared executor forms, runtime ledgers, or C++ representation;
- command-line exit codes, timing output, file-loading policy, or `main` entry selection;
- the host-visible output behavior of the `print`/`println` intrinsics beyond their documented byte laws;
- future `.policy` or `.target` syntax;
- roadmap features that are not part of DualJ 0.0.3.

Those subjects belong to the [Tool Reference](../../tool-reference/README.md), [Standard Environment](../../standard-environment/README.md), or future references.

## Language status

Reference pages use these language-status terms:

- **Defined** — part of DualJ 0.0.3 source semantics.
- **Invalid** — rejected by the established semantic rules.
- **Not-0.0.3** — a form may be lexically or grammatically recognized, but its semantics are not part of DualJ 0.0.3.

Parser recognition alone does not establish a language feature.

## Reference Engine status

When execution capability matters, pages distinguish:

- **Executable** — the Reference Engine can execute semantically valid uses of the described form.
- **NotExec** — the program may be valid DualJ, but the Reference Engine cannot execute the relevant operation in 0.0.3.
- **Mixed** — capability depends on a type or variant; the page gives a matrix.
- **N/A** — execution capability is not applicable because the construct is not part of the current valid language.

The command-line tool expresses some of these states with exit codes, but exit codes are Tool Reference behavior rather than language semantics.

## Defined language versus current engine

A feature can be defined in the language while not executable by the 0.0.3 Reference Engine. Examples include Int64 division and some comparison operations. See [Operators](../expressions/operators.md).

## EO-0 constitutional amendment

On 2026-08-17 the language authority deliberately closed the former general binary-order gap. EO-0 makes deterministic source sequencing a DualJ language guarantee — introduced in 0.0.1 and carried forward unchanged by 0.0.2 and 0.0.3 — for the currently defined eager expression surface:

- eager binary operands evaluate left, then right, then the operator;
- a callable/receiver evaluates first, arguments evaluate left-to-right, then the callee is invoked;
- abrupt completion skips later eager siblings and the enclosing operation;
- earlier completed effects are not rolled back;
- conditions run before control bodies, and only selected or reached paths execute.

This amendment records and freezes the implementation behavior on the current surface. It does not add array/index places, general assignment destinations, `&&`, `||`, or any other absent syntax.

## Remaining authority gap

The reference does not silently turn current implementation behavior into a language guarantee when no frozen language authority establishes the rule.

For DualJ 0.0.3, the exact rule for a value-returning `return` appearing inside a loop body is not generalized beyond established, authority-backed cases.

These gaps do not make the rest of the language undefined.

For a consolidated 0.0.3 boundary map, see [Limitations and Deferred Syntax](../appendices/reserved-and-deferred-syntax.md).

## Version scope

This reference describes **DualJ 0.0.3 only**. Future or planned syntax is excluded unless a token or grammar form already affects 0.0.3 source and therefore must be identified as reserved or deferred.
