---
title: dualj CLI
applies_to: "0.0.3"
document_kind: tool-reference
surface_ids: [L33, T1, T2, T3, T4]
---

# `dualj` CLI

Applies to: **DualJ 0.0.3**

The `dualj` command-line tool checks DualJ source, executes programs with the Reference Engine, controls execution-time presentation, and can write local per-invocation tool logs. These facilities are Tool behavior; they do not change `.duj` language semantics.

## Installation from a source checkout

DualJ 0.0.3 supports a standard CMake installation of the real `dualj` executable. A per-user install under `~/.local` is recommended for development and early testing because it does not require `sudo` and gives the shell a stable `dualj` command independent of the build-tree path.

### 1. Configure and build

From the repository root:

```bash
cmake -S . -B build-linux -G Ninja
cmake --build build-linux
```

The build-tree executable is produced at:

```text
build-linux/bin/dualj
```

It can be run directly during development:

```bash
./build-linux/bin/dualj --version
./build-linux/bin/dualj check examples/first.duj
./build-linux/bin/dualj run examples/first.duj
```

### 2. Install for the current user

Install the built tool into the user's local prefix:

```bash
cmake --install build-linux --prefix "$HOME/.local"
```

The command-line executable is then installed as:

```text
$HOME/.local/bin/dualj
```

The current CMake/MLIR build may also install supporting development artifacts under the selected prefix, such as files below `lib/`. The public command-line entry point is the executable in `bin/`.

### 3. Verify PATH resolution

Check whether the installed executable is already visible to the shell:

```bash
command -v dualj
```

The expected result for the recommended per-user installation is:

```text
/home/<user>/.local/bin/dualj
```

If `command -v dualj` produces no result and `~/.local/bin` is not already in `PATH`, the current shell can be configured temporarily with:

```bash
export PATH="$HOME/.local/bin:$PATH"
```

DualJ does not require or modify a shell startup file as part of the CMake installation. Persisting this `PATH` change is a user/environment configuration choice.

### 4. Verify the installed CLI

From the repository root, verify the installed command rather than the build-tree path:

```bash
dualj --version
dualj check examples/first.duj
dualj run examples/first.duj
```

For DualJ 0.0.3, `dualj --version` begins with:

```text
dualj 0.0.3
```

`check examples/first.duj` should complete successfully, and `run examples/first.duj` should complete with normal execution.

### 5. Rebuild and reinstall after source changes

After rebuilding a newer local revision, update the installed executable by running the normal build and install commands again:

```bash
cmake --build build-linux
cmake --install build-linux --prefix "$HOME/.local"
```

Manual deletion of the previous `~/.local/bin/dualj` is not required.

### Installation boundary

This section documents installation of the **tool**. It does not change `.duj` language semantics, Reference Engine semantics, command spelling, or exit-code behavior. The installed `dualj` executable and the build-tree `build-linux/bin/dualj` are two locations for the same command-line product.

## Commands

```text
dualj check <file.duj>
dualj run <file.duj>
dualj etu=<unit> run <file.duj>

dualj create <file.duj>
dualj create -d <file.duj>
dualj c [-d] <file.duj>

dualj -log run <file.duj> [<log-file>]
dualj -log etu=<unit> run <file.duj> [<log-file>]
dualj -log check <file.duj> [<log-file>]
dualj -log etu=<unit> check <file.duj> [<log-file>]

dualj --help
dualj -h
dualj --where
dualj --version
```

The option order shown above is part of the 0.0.3 Tool surface. DualJ 0.0.3 does not define arbitrary option permutation.

The top-level informational invocations `dualj --help`, `dualj -h`, `dualj --version`, and `dualj --where` accept no additional arguments. Supplying an additional argument is a command-line usage error: the tool writes one concise diagnostic line to stderr, writes nothing to stdout, and exits with code 2. It does not print the help text or welcome message automatically after this error.

## Bare invocation and unknown commands

Running `dualj` without arguments prints a short welcome message and directs the user to `dualj --help`. This informational invocation writes to stdout and exits successfully.

```text
Welcome to DualJ.

DualJ is an experimental programming language for scientific and systems programming,
with explicit semantics, safe data and memory handling, and controllable high-performance execution.

Program semantics and execution policy are kept separate: policy may change how a program runs,
but not what the program means.

Run 'dualj --help' to see available commands.
```

An unrecognized top-level command prints only `dualj: unknown command "<command>"` to stderr and exits with code 2. It does not print the full help text; help is shown only when explicitly requested with `dualj --help` or `dualj -h`.

## `dualj --where`

`dualj --where` prints the canonical absolute path of the executable running the current process, followed by one newline. It does not search `PATH`, depend on the working directory, or report `argv[0]`. On Linux, the stock tool resolves `/proc/self/exe`, so invoking the executable through a symbolic link still reports the real executable path.

This is a top-level informational mode. It accepts no arguments and completes before source loading, parsing, semantic analysis, or execution preparation. If the running executable path cannot be resolved, the tool prints a diagnostic to stderr and exits with code 1.

## `dualj create`

`dualj create <file.duj>` creates a new empty source file; `dualj create -d <file.duj>` creates a source file containing the default entry skeleton:

```text
function main() -> Unit
    ()
end
```

`dualj c` is an alias of `dualj create`. The command refuses to overwrite an existing file; failure to create the source file exits with code 11. The target path must end in `.duj`; a target without the `.duj` extension is invalid command-line usage and exits with code 2. Creating a file performs no parsing, semantic analysis, or execution.

## `dualj check`

`check` loads the source and performs parsing/semantic validity analysis. It does not require the Reference Engine to be able to execute the valid program.

A semantically valid program can therefore pass `check` and later be NotExec under `run`.

`etu=<unit>` by itself does not apply to `check`. The special logged form `dualj -log etu=<unit> check ...` is legal so the requested setting can be recorded as log metadata, but it does **not** create an execution-time measurement. Logged `check` records `execution_status: N/A` and `execution_time: N/A`.

## `dualj run`

`run` performs the validity gate first, then Reference Engine readiness, then execution.

The default entry-selection policy selects the root-level function named `main`.

For the 0.0.3 tool, an executable entry must satisfy the current entry policy, including:

- root-level function;
- no source parameters;
- explicit result declaration;
- `-> Unit` under the current termination contract;
- complete callable contract.

These are **run/entry policy requirements**, not special language rules for the identifier `main`.

A source file can be valid DualJ yet have no eligible executable entry.

## Execution-time unit override (`etu`)

`etu` means **Execution Time Unit**. It changes only the presentation unit of the execution-time observation produced by `run`.

Accepted units are:

| Input | Display | Meaning |
|---|---|---|
| `auto` | adaptive | existing adaptive unit selection; this is the default |
| `ns` | `ns` | nanoseconds |
| `us` | `μs` | microseconds |
| `ms` | `ms` | milliseconds |
| `s` | `s` | seconds |

The CLI input spelling for microseconds is ASCII `us`; the displayed unit is UTF-8 `μs`.

Examples:

```bash
dualj run examples/first.duj
dualj etu=auto run examples/first.duj
dualj etu=ns run examples/first.duj
dualj etu=us run examples/first.duj
dualj etu=ms run examples/first.duj
dualj etu=s run examples/first.duj
```

`dualj run ...` and `dualj etu=auto run ...` use the same adaptive behavior. A fixed unit never causes automatic switching to another unit, even if the rounded display is `0.000` in the selected unit.

All execution-time displays use exactly three fractional digits.

`etu` does **not** change the timer source, the measured interval, the Reference Engine, execution semantics, timeout/resource behavior, program output, or `.duj`-observable state. The same measured duration is converted directly to the requested display unit.

## Local tool logging (`-log`)

`-log` records one `run` or `check` invocation in a local append-only text log while preserving normal terminal output. Logging is tee-style: stdout and stderr remain visible on the terminal and are also recorded in separate log sections.

### Default log path

Under the public `.duj` source-file convention, omitting the optional log path derives a sibling log by replacing the final `.duj` extension with `.log`:

```text
first.duj            -> first.log
examples/first.duj   -> examples/first.log
tests/foo/bar.duj    -> tests/foo/bar.log
```

Example:

```bash
dualj -log run examples/first.duj
```

A successful invocation has the following terminal shape:

```text
examples/first.duj: execution Normal
execution time: 49.904 μs | total run time: 380.217 μs
log file first.log saved to ~/dev/projects/DualJ/examples/first.log
```

The actual execution time varies. The `~` form is only a user-facing presentation of a resolved path beneath the user's home directory.

### Custom log path

An optional path after the source file overrides the derived sibling log:

```bash
dualj -log etu=ms run examples/first.duj logs/first-run.log
```

Only the explicit log path is used; the default sibling log is not additionally created.

The parent directory must already exist. DualJ 0.0.3 does not create missing log directories automatically.

### Append behavior

If the selected log file already exists, a new entry is appended. Existing entries are not truncated.

### Log entry contents

Each entry records Tool-level metadata and result data, including:

- DualJ tool version;
- local timestamp in an unambiguous ISO-8601 form with numeric UTC offset;
- mode (`run` or `check`);
- source path;
- working directory;
- requested ETU setting;
- separate `STDOUT` and `STDERR` sections;
- final exit code;
- execution status;
- execution time.

A successful `run` entry can have this shape:

```text
============================================================
DualJ Tool Log
============================================================

version: dualj 0.0.3
timestamp: 2026-08-16T18:09:12+08:00
mode: run
source: examples/first.duj
working_directory: /home/<user>/dev/projects/DualJ
etu: auto

------------------------------------------------------------
STDOUT
------------------------------------------------------------

examples/first.duj: execution Normal
execution time: 54.001 μs | total run time: 391.586 μs

------------------------------------------------------------
STDERR
------------------------------------------------------------

<empty>

------------------------------------------------------------
RESULT
------------------------------------------------------------

exit_code: 0
execution_status: Normal
execution_time: 54.001 μs

============================================================
```

The `STDOUT`/`STDERR` sections preserve what the Tool exposed on those streams. The `RESULT` section provides a compact Tool-level summary; its repetition of status/timing is intentional and does not represent a second execution or a second timing measurement.

For logged `check`, the result contains:

```text
execution_status: N/A
execution_time: N/A
```

`check` is not given a Reference Engine execution timer merely because `etu` or logging is present.

### Errors and log completion

A valid logged invocation records downstream failures such as source-loading errors, invalid DualJ, Reference Engine unsupported cases, and execution/tool diagnostics using their normal exit codes. Logging does not invent a separate "error log" category.

If the DualJ operation itself fails, normal error/diagnostic terminal behavior remains in effect and the failure is recorded in the selected log. The Tool does **not** print the successful `log file ... saved to ...` confirmation for a failed DualJ operation.

For a successful operation, the save-confirmation line is printed only after the log entry has been written and closed successfully. That confirmation line is not copied back into the same log entry.

If the requested log cannot be created, written, flushed, or closed, the Tool fails with exit code 10. A log that cannot be initialized causes the requested `run`/`check` action to fail closed rather than silently running without the requested log.

### Logging privacy boundary

The 0.0.3 log records the invocation metadata and output described above. It does not automatically dump the process environment, API keys/tokens, PATH contents, SSH configuration, arbitrary machine inventory, or the full `.duj` source text.

## Public diagnostic hygiene

User-facing diagnostics, stdout/stderr, Tool logs, help/version output, and public production API names describe current language/Tool behavior rather than internal development chronology.

Internal development-step and milestone identifiers are not part of the public DualJ 0.0.3 Tool vocabulary and must not appear in user-facing diagnostics or logs. They may remain in developer comments, tests, audit notes, or historical provenance where they help maintainers locate the origin of a rule or implementation.

For example, an unsupported-operation diagnostic may state that `Int64 division is not supported`; it should not require a user to know which internal development step introduced the Reference Engine behavior. Exact diagnostic prose is not otherwise frozen by this paragraph.

## Exit codes

| Code | Meaning |
|---:|---|
| 0 | success |
| 1 | tool informational query failed |
| 2 | invalid command-line usage |
| 3 | source file could not be loaded |
| 4 | source is not valid DualJ |
| 5 | valid DualJ, but unsupported by the Reference Engine / entry policy |
| 6 | Reference Engine internal fault |
| 7 | execution resource limit exceeded |
| 8 | execution cancelled by the host |
| 9 | semantic analysis unavailable |
| 10 | log file could not be created or written |
| 11 | source file could not be created (`dualj create`) |

The stock CLI installs no default execution step budget or cancellation control, so exit codes 7 and 8 are principally execution-control/embedder paths rather than normal stock-CLI triggers.

## Successful execution status

After successful execution the tool reports an execution-normal status. Program output from Standard Environment calls appears as host output before/around the tool status according to execution order.

## Execution timing

When the Reference Executor actually runs, the tool reports an execution-time line using `ns`, `μs`, `ms`, or `s` and exactly three fractional digits. Without an ETU override, the unit is selected adaptively.

This timing measures the Reference Executor interval rather than loading, parsing, semantic analysis, preparation, readiness, logging, or save-confirmation work. It is a Tool observation, not language-observable program state and not a benchmarking guarantee.

## File loading

The CLI does not enforce a `.duj` filename extension; `.duj` is the public source-file convention rather than a language-semantic requirement. The loader treats the file as binary bytes and applies tool-level loading constraints such as regular-file/size checks.
