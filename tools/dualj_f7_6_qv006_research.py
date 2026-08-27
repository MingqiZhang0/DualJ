#!/usr/bin/env python3
"""Generate and run the deterministic F7-6R1 QV-006 flow corpus.

This is a research harness, not a compiler authority.  It writes only below
--output, invokes `dualj check` with the opt-in shadow oracle, and fails on any
unexpected verdict or shadow mismatch.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import re
import subprocess
import sys


SEED = 760061
DETAIL = re.compile(r"^DUALJ_PERF_DETAIL ([a-z0-9_]+)=([0-9]+)$")


def function(name: str, parameters: str, result: str, body: list[str]) -> str:
    lines = [f"function {name}({parameters}) -> {result}"]
    lines.extend(f"  {line}" if line else "" for line in body)
    lines.append("end")
    return "\n".join(lines) + "\n"


def cases(count_per_family: int) -> list[tuple[str, str, bool, str]]:
    rng = random.Random(SEED)
    generated: list[tuple[str, str, bool, str]] = []
    for index in range(count_per_family):
        value = rng.randrange(1, 1_000_000)
        name = f"nested_if_{index:03d}"
        source = function(
            name, "Bool a, Bool b", "Int64",
            ["Int64 x", "if a", "  if b", f"    x = {value}",
             "  else", f"    x = {value + 1}", "  end", "else",
             f"  x = {value + 2}", "end", "x"],
        )
        generated.append((name, source, True, "nested_if"))

        name = f"sequential_if_{index:03d}"
        source = function(
            name, "Bool a, Bool b", "Int64",
            [f"Int64 x = {value}", "if a", "  x = x + 1", "else",
             "  x = x + 2", "end", "if b", "  x = x + 3", "else",
             "  x = x + 4", "end", "x"],
        )
        generated.append((name, source, True, "sequential_if"))

        name = f"while_flow_{index:03d}"
        source = function(
            name, "Bool keep", "Int64",
            [f"Int64 x = {value}", "while keep", "  x = x + 1", "  break",
             "end", "x"],
        )
        generated.append((name, source, True, "while"))

        name = f"branch_local_{index:03d}"
        source = function(
            name, "Bool flag", "Unit",
            ["if flag", f"  Int64 local = {value}", "else",
             f"  Int64 local = {value + 1}", "end", "()"],
        )
        generated.append((name, source, True, "branch_local"))

        name = f"multi_binding_{index:03d}"
        source = function(
            name, "Bool flag", "Int64",
            ["Int64 a", "Int64 b", "Int64 c", "if flag",
             f"  a = {value}", f"  b = {value + 1}",
             f"  c = {value + 2}", "else", f"  a = {value + 3}",
             f"  b = {value + 4}", f"  c = {value + 5}", "end",
             "a + b + c"],
        )
        generated.append((name, source, True, "multi_binding"))

        name = f"early_return_{index:03d}"
        source = function(
            name, "Bool flag", "Int64",
            ["Int64 x", "if flag", f"  return {value}", "else",
             f"  x = {value + 1}", "end", "x"],
        )
        generated.append((name, source, True, "early_return"))

        name = f"possible_uninitialized_{index:03d}"
        source = function(
            name, "Bool flag", "Int64",
            ["Int64 x", "if flag", f"  x = {value}", "end", "x"],
        )
        generated.append((name, source, False, "possible_uninitialized"))

        name = f"possible_moved_{index:03d}"
        source = function(
            name, "Bool flag", "String",
            [f'String x = "x{value}"', "String y", "if flag", "  y = x",
             "end", "x"],
        )
        generated.append((name, source, False, "possible_moved"))

        name = f"nested_loop_{index:03d}"
        source = function(
            name, "Bool outer, Bool inner", "Int64",
            [f"Int64 x = {value}", "while outer", "  while inner",
             "    x = x + 1", "    break", "  end", "  x = x + 2",
             "  break", "end", "x"],
        )
        generated.append((name, source, True, "nested_loop"))
    return generated


def parse_detail(stderr: str) -> dict[str, int]:
    result: dict[str, int] = {}
    for line in stderr.splitlines():
        match = DETAIL.match(line)
        if match:
            result[match.group(1)] = int(match.group(2))
    return result


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--dualj", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--count-per-family", type=int, default=40)
    args = parser.parse_args()

    args.output.mkdir(parents=True, exist_ok=True)
    corpus = cases(args.count_per_family)
    manifest: list[dict[str, object]] = []
    totals: dict[str, int] = {}
    maxima: dict[str, int] = {}
    valid = 0
    invalid = 0
    failures: list[str] = []
    env = os.environ.copy()
    env["DUALJ_PERF_DETAIL"] = "1"
    env["DUALJ_QV006_RESEARCH"] = "1"

    for name, source, expected_valid, family in corpus:
        path = args.output / f"{name}.duj"
        path.write_text(source, encoding="utf-8")
        digest = hashlib.sha256(source.encode("utf-8")).hexdigest()
        completed = subprocess.run(
            [str(args.dualj), "check", str(path)],
            text=True, capture_output=True, env=env, check=False,
        )
        observed_valid = completed.returncode == 0
        detail = parse_detail(completed.stderr)
        mismatch = detail.get("qv006_shadow_mismatches", 0)
        if observed_valid != expected_valid or mismatch != 0 or \
                "DUALJ_QV006_SHADOW_MISMATCH" in completed.stderr:
            failures.append(
                f"{name}: expected_valid={expected_valid} "
                f"exit={completed.returncode} mismatch={mismatch}"
            )
        valid += int(observed_valid)
        invalid += int(not observed_valid)
        maximum_keys = {
            "qv006_max_b", "qv006_max_raw_state_id",
            "qv006_max_states_per_arena", "qv006_shadow_actual_bytes",
            "qv006_shadow_dense_byte_capacity",
        }
        for key, value in detail.items():
            if (key.startswith("qv006_") or key in {
                    "flow_join_calls", "flow_wellformed_calls",
                    "flow_wellformed_ns"}) and key not in maximum_keys:
                totals[key] = totals.get(key, 0) + value
            if key in maximum_keys:
                maxima[key] = max(maxima.get(key, 0), value)
        manifest.append({
            "file": path.name,
            "family": family,
            "expected_valid": expected_valid,
            "exit": completed.returncode,
            "sha256": digest,
        })

    manifest_path = args.output / "manifest.json"
    manifest_path.write_text(
        json.dumps({"seed": SEED, "cases": manifest}, indent=2,
                   sort_keys=True) + "\n",
        encoding="utf-8",
    )
    summary = {
        "seed": SEED,
        "programs": len(corpus),
        "valid": valid,
        "invalid": invalid,
        "failures": failures,
        "totals": totals,
        "maxima": maxima,
        "manifest_sha256": hashlib.sha256(
            manifest_path.read_bytes()).hexdigest(),
    }
    (args.output / "summary.json").write_text(
        json.dumps(summary, indent=2, sort_keys=True) + "\n",
        encoding="utf-8",
    )
    print(json.dumps(summary, indent=2, sort_keys=True))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
