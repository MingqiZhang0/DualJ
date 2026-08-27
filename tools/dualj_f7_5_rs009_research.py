#!/usr/bin/env python3
"""Deterministic F7-5R1 RS-009 research workload generator.

Generated files are PERFORMANCE_DIAGNOSTIC_ONLY. They exercise compiler
analysis; they are not numerical-runtime benchmarks and are not language
conformance authorities.
"""

from __future__ import annotations

import argparse
import hashlib
import random
from pathlib import Path


SEED = 7509


def assignment_program(assignments: int, padding: int) -> str:
    lines = [
        "# PERFORMANCE_DIAGNOSTIC_ONLY: F7-5R1 RS-009 scaling",
        "function main() -> Unit",
        "    Float64 source = 1.0",
        "    Float64 acc = 0.0",
    ]
    for index in range(padding):
        lines.append(f"    Float64 pad{index} = {index}.0")
    for _ in range(assignments):
        lines.append("    acc = acc + source")
    lines.extend(['    println($"acc = {acc}")', "end", ""])
    return "\n".join(lines)


def scalar_call_program(count: int) -> str:
    lines = [
        "# PERFORMANCE_DIAGNOSTIC_ONLY: F7-5R1 scalar-call control",
        "function bump(Float64 x) -> Float64",
        "    x + 1.0",
        "end",
        "",
        "function main() -> Unit",
    ]
    for index in range(count):
        lines.append(f"    Float64 v{index} = bump({index}.0)")
    lines.append("    Float64 acc = v0")
    for index in range(1, count):
        lines.append(f"    acc = acc + v{index}")
    lines.extend(['    println($"acc = {acc}")', "end", ""])
    return "\n".join(lines)


def scalar_corpus_case(index: int, rng: random.Random) -> str:
    repeats = 2 + rng.randrange(7)
    lines = ["function main() -> Unit", f"    Float64 x = {index}.0"]
    for step in range(repeats):
        lines.append(f"    x = x + {step + 1}.0")
    lines.extend(['    println($"x = {x}")', "end", ""])
    return "\n".join(lines)


def branch_corpus_case(index: int, rng: random.Random) -> str:
    delta = 1 + rng.randrange(9)
    return f"""function choose_{index}(Bool flag) -> Float64
    Float64 x = {index}.0
    if flag
        x = x + {delta}.0
    else
        x = x + {delta + 1}.0
    end
    x = x + 1.0
    x
end

function main() -> Unit
    Float64 y = choose_{index}(true)
    y = y + 1.0
    println($"y = {{y}}")
end
"""


def loop_corpus_case(index: int, rng: random.Random) -> str:
    limit = 2 + rng.randrange(5)
    return f"""function loop_{index}() -> Float64
    Int64 i = 0
    Float64 x = {index}.0
    while i < {limit}
        x = x + 1.0
        i = i + 1
    end
    x = x + 1.0
    x
end

function main() -> Unit
    Float64 y = loop_{index}()
    println($"y = {{y}}")
end
"""


def nested_call_corpus_case(index: int, rng: random.Random) -> str:
    bias = 1 + rng.randrange(7)
    return f"""function leaf_{index}(Float64 x) -> Float64
    x + {bias}.0
end

function middle_{index}(Float64 x) -> Float64
    Float64 y = leaf_{index}(x)
    y = y + 1.0
    y
end

function main() -> Unit
    Float64 z = middle_{index}({index}.0)
    z = middle_{index}(z)
    println($"z = {{z}}")
end
"""


def aggregate_copy_corpus_case(index: int, rng: random.Random) -> str:
    nested = rng.randrange(2) == 0
    if nested:
        return f"""struct Inner{index}
    Float64 x, y
end

struct Outer{index}
    Inner{index} inner
    Float64 z
end

function main() -> Unit
    Outer{index} a = Outer{index}(inner = Inner{index}(x = 1.0, y = 2.0), z = 3.0)
    Outer{index} b = a
    a = b
    Float64 x = a.inner.x
    x = x + 1.0
    println($"x = {{x}}")
end
"""
    return f"""struct Pair{index}
    Float64 x, y
end

function main() -> Unit
    Pair{index} a = Pair{index}(x = 1.0, y = 2.0)
    Pair{index} b = a
    a = b
    Float64 x = a.x
    x = x + 1.0
    println($"x = {{x}}")
end
"""


def move_corpus_case(index: int, rng: random.Random) -> str:
    suffix = rng.randrange(1000)
    return f"""function main() -> Unit
    String a = "a{index}"
    String b = "b{suffix}"
    a = b
    String c = "c{index}"
    a = c
    println(a)
end
"""


def aggregate_move_corpus_case(index: int, rng: random.Random) -> str:
    suffix = rng.randrange(1000)
    return f"""struct Box{index}
    String value
end

function main() -> Unit
    Box{index} a = Box{index}(value = "a{index}")
    Box{index} b = Box{index}(value = "b{suffix}")
    a = b
    println(a.value)
end
"""


def consume_corpus_case(index: int, rng: random.Random) -> str:
    del rng
    return f"""function forward_{index}(VectorFloat64 value) -> Unit
    discard take(consuming value)
end
"""


def early_return_corpus_case(index: int, rng: random.Random) -> str:
    delta = 1 + rng.randrange(5)
    return f"""function early_{index}(Bool flag) -> Float64
    Float64 x = {index}.0
    if flag
        return x
    end
    x = x + {delta}.0
    x
end

function main() -> Unit
    Float64 y = early_{index}(false)
    println($"y = {{y}}")
end
"""


def invalid_corpus_case(index: int, rng: random.Random) -> str:
    if rng.randrange(2) == 0:
        return f"""function invalid_{index}() -> Unit
    Float64 x = 1.0
    x = true
end
"""
    return f"""function invalid_{index}() -> Unit
    Float64 x
    x = x + 1.0
end
"""


def write_file(path: Path, text: str, manifest: list[str]) -> None:
    path.write_text(text, encoding="utf-8")
    digest = hashlib.sha256(text.encode("utf-8")).hexdigest()
    manifest.append(f"{digest}  {path.name}")


def generate_benchmarks(destination: Path) -> None:
    destination.mkdir(parents=True, exist_ok=True)
    manifest: list[str] = []
    for padding in (10, 50, 100, 250, 500, 1000):
        name = f"assignment_a800_p{padding}.duj"
        write_file(destination / name, assignment_program(800, padding), manifest)
    for assignments in (50, 100, 250, 500, 1000):
        name = f"assignment_a{assignments}_p100.duj"
        write_file(destination / name, assignment_program(assignments, 100), manifest)
    write_file(
        destination / "assignment_heavy_a2000_p1000.duj",
        assignment_program(2000, 1000),
        manifest,
    )
    write_file(
        destination / "low_v_control_a20_p0.duj",
        assignment_program(20, 0),
        manifest,
    )
    write_file(
        destination / "scalar_calls_800.duj", scalar_call_program(800), manifest
    )
    (destination / "SHA256SUMS").write_text("\n".join(manifest) + "\n", encoding="utf-8")


def generate_corpus(destination: Path) -> None:
    destination.mkdir(parents=True, exist_ok=True)
    rng = random.Random(SEED)
    manifest: list[str] = []
    specifications = [
        (80, "scalar", scalar_corpus_case),
        (60, "branch", branch_corpus_case),
        (50, "loop", loop_corpus_case),
        (40, "nested_call", nested_call_corpus_case),
        (40, "aggregate_copy", aggregate_copy_corpus_case),
        (20, "move", move_corpus_case),
        (10, "aggregate_move", aggregate_move_corpus_case),
        (10, "consume", consume_corpus_case),
        (20, "early_return", early_return_corpus_case),
        (10, "invalid", invalid_corpus_case),
    ]
    serial = 0
    for count, category, generator in specifications:
        for local in range(count):
            name = f"{serial:03d}_{category}_{local:03d}.duj"
            write_file(destination / name, generator(serial, rng), manifest)
            serial += 1
    (destination / "SHA256SUMS").write_text("\n".join(manifest) + "\n", encoding="utf-8")
    (destination / "SEED").write_text(f"{SEED}\n", encoding="utf-8")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("kind", choices=("benchmarks", "corpus"))
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    if args.kind == "benchmarks":
        generate_benchmarks(args.destination)
    else:
        generate_corpus(args.destination)


if __name__ == "__main__":
    main()
