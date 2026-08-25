# DualJ

**DualJ is an experimental systems and scientific programming language that aims to combine Julia-like ergonomics, explicit safety, and predictable performance.**

Write the program in `.duj`.
Let execution policy decide *how* it runs without changing *what* it means.

> **Target release:** DualJ 0.0.2 — pre-release development snapshot.

---

## Why DualJ?

Scientific code often starts simple and becomes difficult to control as performance requirements grow.

DualJ is exploring a different path:

- keep everyday code concise and readable;
- make ownership, movement, and mutation explicit enough to reason about;
- keep program semantics independent from optimization and execution strategy;
- leave room for lower-level control when it is actually needed.

The long-term idea is simple:

```text
.duj
what the program means

.policy
how the program should run
```

A policy may choose placement, parallelism, memory strategy, or hardware targets, but it must not silently change the meaning of the `.duj` program.

---

## A small example

```duj
function fibonacci(Int64 n) -> Int64
    Int64 a = 0, b = 1, i = 0

    while i < n
        Int64 next = a + b
        a = b
        b = next
        i++
    end

    a
end

function main() -> Unit
    println($"fibonacci(10) = {fibonacci(10)}")
end
```

Run it with:

```sh
dualj check examples/fibonacci.duj
dualj run examples/fibonacci.duj
```

Output:

```text
fibonacci(10) = 55
```

---

## Result Alternatives

DualJ 0.0.2 also includes an explicit result model.

```duj
function parseValue(Bool fail) -> Int64 ? String!
    if fail
        "bad input"
    else
        42
    end
end
```

Here:

```text
Int64
```

is a normal result, while:

```text
String!
```

is an error result.

A caller can propagate an error with `try`:

```duj
function loadValue(Bool fail) -> Int64 ? String!
    try parseValue(fail)
end
```

or handle every possible result explicitly:

```duj
handle parseValue(true)
case Int64 value
    println(value)
case String! err
    println(err)
end
```

This is not an exception system and not a general-purpose union type. The full rules are documented in the Language Reference.

---

## Predictable evaluation

DualJ 0.0.2 defines deterministic evaluation for its current eager expression surface.

For example:

```duj
first() + second()
```

evaluates `first()` before `second()`.

Function arguments are also evaluated left-to-right.

If `try` propagates an error, later work is not executed, while effects that already happened are not rolled back.

The exact rules are part of the DLR rather than duplicated here.

---

## What works in 0.0.2?

The first release is intentionally small, but it already includes a usable language/toolchain slice:

- scalar values and `String`;
- nominal structs;
- typed bindings and declarations;
- assignment and reinitialization;
- compound assignment and `i++` / `i--`;
- functions and calls;
- explicit Copy / Move / Consume behavior;
- `if` / `elseif` / `else`;
- `while`;
- `break` / `continue`;
- `return` and `discard`;
- Result Alternatives with `try` and `handle`;
- deterministic eager evaluation order;
- `print` / `println` program output;
- genuine `$"..."` String interpolation;
- exact `Rational` / `Irrational` values with exact presentation (e.g. `sqrt(2)`, `2/3`);
- persistent exact-classification bindings with `x.type()`, static
  `x.istype(...)` predicates, and flow-sensitive Rational/Irrational reads;
- `Float32` / `Float64` with canonical shortest round-trip presentation;
- explicit exact-to-approximate conversion through `approx.float32` / `approx.float64`;
- semantic checking;
- a Reference Engine for executable programs;
- a command-line tool with `check` and `run`;
- local execution logs and execution-time display.

The 0.0.2 development surface also supports multiline layout and trailing
commas in ordinary parenthesized calls, parameters, constructions, and groups;
`>` / `>=`; true `Int64` / `Float64` prefix negation; scientific notation;
and between-digit numeric separators. See
[DualJ 0.0.2 Source Ergonomics](docs/DUALJ_SOURCE_ERGONOMICS_0_0_2.md).
The typestate surface and its deliberate limits are recorded in
[Gate G typestate observation and flow refinement](docs/DUALJ_GATE_G_TYPESTATE_OBSERVATION_AND_FLOW_REFINEMENT.md),
with a runnable example at
[`examples/typestate_observation_and_narrowing.duj`](examples/typestate_observation_and_narrowing.duj).

DualJ deliberately separates:

```text
valid DualJ program
```

from:

```text
currently executable by the Reference Engine
```

A feature can be valid language semantics even if the current reference runtime does not execute it yet.

---

## Quick start

### Build

From the repository root:

```sh
cmake -S . -B build-linux -G Ninja
cmake --build build-linux
```

The build-tree executable is:

```text
build-linux/bin/dualj
```

You can also install it locally:

```sh
cmake --install build-linux --prefix "$HOME/.local"
```

If needed:

```sh
export PATH="$HOME/.local/bin:$PATH"
```

### Try it

```sh
dualj --version
dualj check examples/first.duj
dualj run examples/first.duj
```

Or run Fibonacci:

```sh
dualj run examples/fibonacci.duj
```

---

## CLI

The main commands are:

```text
dualj check <file.duj>
dualj run <file.duj>

dualj --help
dualj --version
```

Execution-time formatting is available with:

```sh
dualj etu=auto run examples/first.duj
dualj etu=ms run examples/first.duj
```

Local invocation logging:

```sh
dualj -log run examples/first.duj
```

For the complete CLI contract, see the CLI Reference.

---

## Documentation

The README is intentionally only an introduction.

For exact language rules, use the documentation:

- **[DualJ Language Reference 0.0.1](language-reference/source/docs/language-reference/README.md)** — the frozen 0.0.1 programmer-facing language reference. The 0.0.2 deltas (exact numbers, print/println, interpolation, approximation, persistent exact classification, and typestate observation/narrowing) are recorded under `docs/` until the reference is regenerated.
- **[Offline Language Reference Reader](language-reference/README.md)** — bundled local reader.
- **[`dualj` CLI Reference](language-reference/source/docs/tool-reference/dualj-cli.md)** — full command-line behavior.

If README and the DLR ever differ on language semantics, the DLR is the authority.

---

## Project direction

DualJ is still early.

The project is ultimately exploring whether one language can provide a smooth path from straightforward scientific code to explicit systems-level control without splitting program meaning across multiple competing layers.

Some longer-term areas include:

- execution policies;
- CPU and GPU targets;
- simulated hardware;
- explicit memory placement;
- parallel execution;
- inspectable optimization decisions.

These are directions, not promises about the current 0.0.2 surface.

---

## Status

DualJ 0.0.2 is an early development release intended for language implementation, experimentation, and hands-on testing.

Interfaces and behavior may still change.

For exact current capabilities and limitations, see the **DualJ Language Reference**.
