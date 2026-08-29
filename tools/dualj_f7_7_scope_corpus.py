#!/usr/bin/env python3
"""Generate and validate the deterministic F7-7R1 scope corpus."""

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


SEED = 770071
DETAIL = re.compile(r"^DUALJ_PERF_DETAIL ([a-z0-9_]+)=([0-9]+)$")


def function(name: str, parameters: str, result: str,
             body: list[str]) -> str:
    lines = [f"function {name}({parameters}) -> {result}"]
    lines.extend(f"  {line}" if line else "" for line in body)
    lines.append("end")
    return "\n".join(lines) + "\n"


def declarations(prefix: str, count: int, seed: int,
                 indent: str = "") -> list[str]:
    return [f"{indent}Int64 {prefix}{index} = {seed + index}"
            for index in range(count)]


def cases(count_per_family: int) -> list[tuple[str, str, bool, str]]:
    rng = random.Random(SEED)
    generated: list[tuple[str, str, bool, str]] = []
    for index in range(count_per_family):
        value = rng.randrange(10, 1_000_000)
        adversarial_width = 128 + index * 8

        name = f"deep_nested_{index:03d}"
        depth = index + 2
        body = []
        for level in range(depth):
            indent = "  " * level
            body.extend([f"{indent}if flag",
                         f"{indent}  Int64 l{level} = {level}"])
        body.extend(f"{'  ' * level}end" for level in reversed(range(depth)))
        body.append("()")
        generated.append((name, function(name, "Bool flag", "Unit", body), True,
                          "nested_scope_depth"))

        name = f"branch_local_{index:03d}"
        body = ["if flag", f"  Int64 local = {value}", "else",
                f"  Int64 local = {value + 1}", "end", "()"]
        generated.append((name, function(name, "Bool flag", "Unit", body),
                          True, "branch_local"))

        name = f"sequential_branches_{index:03d}"
        body = [f"Int64 x = {value}"]
        for sibling in range(index + 2):
            body.extend(["if flag", f"  x = x + {2 * sibling + 1}",
                         "else", f"  x = x + {2 * sibling + 2}", "end"])
        body.append("x")
        generated.append((name, function(name, "Bool flag", "Int64", body),
                          True, "sequential_branches"))

        name = f"while_scope_{index:03d}"
        body = [f"Int64 x = {value}", "while keep", "  Int64 local = x",
                "  x = x + 1", "  break", "end", "x"]
        generated.append((name, function(name, "Bool keep", "Int64", body),
                          True, "while"))

        name = f"nested_loops_{index:03d}"
        body = [f"Int64 x = {value}", "while outer", "  Int64 a = x",
                "  while inner", "    Int64 b = a", "    x = x + b",
                "    break", "  end", "  break", "end", "x"]
        generated.append((name, function(name, "Bool outer, Bool inner", "Int64",
                                         body), True, "nested_loops"))

        name = f"break_continue_{index:03d}"
        body = ["while Int64 i = 0; i < 4", "  Int64 local = i",
                "  if i == 1", "    i++", "    continue", "  end",
                "  if i == 3", "    break", "  end", "  i++", "end", "()"]
        generated.append((name, function(name, "", "Unit", body), True,
                          "break_continue"))

        name = f"early_return_{index:03d}"
        body = ["if flag", f"  Int64 local = {value}", "  return local",
                "else", f"  return {value + 1}", "end"]
        generated.append((name, function(name, "Bool flag", "Int64", body),
                          True, "early_return"))

        name = f"unreachable_{index:03d}"
        body = ["if flag", "  return", "else", "  ()", "end", "return",
                f"Int64 dead = {value}"]
        generated.append((name, function(name, "Bool flag", "Unit", body),
                          True, "unreachable"))

        name = f"shadowed_names_{index:03d}"
        body = [f"Int64 x = {value}", "if flag", "  Int64 x = 2",
                "  if flag", "    Int64 x = 3", "  end", "end", "x"]
        generated.append((name, function(name, "Bool flag", "Int64", body),
                          True, "shadowed_names"))

        name = f"uninitialized_{index:03d}"
        body = ["Int64 x", "if flag", f"  x = {value}", "end", "x"]
        generated.append((name, function(name, "Bool flag", "Int64", body),
                          False, "uninitialized"))

        name = f"moved_{index:03d}"
        body = [f'String x = "x{value}"', "if flag", "  String y = x",
                "end", "x"]
        generated.append((name, function(name, "Bool flag", "String", body),
                          False, "moved"))

        name = f"nominal_cleanup_{index:03d}"
        nominal = "struct Holder\n  String label\nend\n\n"
        body = ["if flag", f'  Holder local = Holder(label = "h{value}")',
                "end", "()"]
        generated.append((name, nominal + function(name, "Bool flag", "Unit", body),
                          True, "nominal_cleanup"))

        name = f"intrinsic_cleanup_{index:03d}"
        body = ["if flag", f'  String local = "s{value}"', "end", "()"]
        generated.append((name, function(name, "Bool flag", "Unit", body),
                          True, "intrinsic_cleanup"))

        name = f"consumed_local_{index:03d}"
        take = function(f"take_{index:03d}", "consuming String value", "Unit",
                        ["()"])
        body = ["if flag", f'  String local = "c{value}"',
                f"  take_{index:03d}(consuming local)", "end", "()"]
        generated.append((name, take + "\n" + function(name, "Bool flag", "Unit", body),
                          False, "consumed_local"))

        name = f"multi_declaration_{index:03d}"
        body = ["if flag", f"  Int64 a = {value}, b = {value + 1}, "
                f"c = {value + 2}", "end", "()"]
        generated.append((name, function(name, "Bool flag", "Unit", body),
                          True, "multi_declaration"))

        name = f"empty_scopes_{index:03d}"
        body = ["if flag", "  ()", "else", "  ()", "end", "()"]
        generated.append((name, function(name, "Bool flag", "Unit", body),
                          True, "adversarial_x0"))

        name = f"drop_one_{index:03d}"
        body = ["if flag", f"  Int64 one = {value}", "end", "()"]
        generated.append((name, function(name, "Bool flag", "Unit", body),
                          True, "adversarial_x1"))

        name = f"drop_constant_{index:03d}"
        body = [*declarations("o", adversarial_width, value), "if flag",
                *declarations("c", 4, value + adversarial_width, "  "),
                "end", "()"]
        generated.append((name, function(name, "Bool flag", "Unit", body),
                          True, "adversarial_x4"))

        name = f"large_outer_tiny_inner_{index:03d}"
        body = [*declarations("o", adversarial_width, value), "if flag",
                f"  Int64 local = {value + 100}", "end", "()"]
        generated.append((name, function(name, "Bool flag", "Unit", body),
                          True, "large_outer_tiny_inner"))

        name = f"tiny_outer_large_inner_{index:03d}"
        body = [f"Int64 outer = {value}", "if flag",
                *declarations("i", adversarial_width, value + 100, "  "),
                "end", "()"]
        generated.append((name, function(name, "Bool flag", "Unit", body),
                          True, "tiny_outer_large_inner"))

        name = f"half_drop_{index:03d}"
        half = adversarial_width // 2
        body = [*declarations("o", half, value), "if flag",
                *declarations("i", half, value + 100, "  "), "end", "()"]
        generated.append((name, function(name, "Bool flag", "Unit", body),
                          True, "adversarial_half_drop"))

        name = f"near_all_drop_{index:03d}"
        body = ["if flag",
                *declarations("i", adversarial_width, value, "  "),
                "end", "()"]
        generated.append((name, function(name, "Bool flag", "Unit", body),
                          True, "adversarial_near_all_drop"))
    return generated


def parse_detail(stderr: str) -> dict[str, int]:
    counters: dict[str, int] = {}
    for line in stderr.splitlines():
        if match := DETAIL.match(line):
            counters[match.group(1)] = int(match.group(2))
    return counters


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--dualj", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--count-per-family", type=int, default=12)
    args = parser.parse_args()
    binary = args.dualj.resolve()
    if not binary.is_absolute() or not binary.is_file():
        parser.error("--dualj must resolve to an existing absolute file")
    args.output.mkdir(parents=True, exist_ok=True)

    env = {key: value for key, value in os.environ.items()
           if not key.startswith("DUALJ_")}
    env.update({"DUALJ_PERF_DETAIL": "1", "DUALJ_PROJECT_RESEARCH": "1",
                "DUALJ_PROJECT_SHADOW": "1"})
    corpus = cases(args.count_per_family)
    totals: dict[str, int] = {}
    maxima: dict[str, int] = {}
    manifest: list[dict[str, object]] = []
    failures: list[str] = []
    valid = 0
    invalid = 0
    maximum_keys = {"project_source_max", "project_domain_max",
                    "project_retained_max", "project_dropped_max",
                    "project_schema_max",
                    "project_wanted_find_max_examined",
                    "project_dropped_find_max_examined"}
    for name, source, expected_valid, family in corpus:
        path = args.output / f"{name}.duj"
        path.write_text(source, encoding="utf-8")
        completed = subprocess.run([str(binary), "check", str(path)], env=env,
                                   text=True, capture_output=True, check=False)
        counters = parse_detail(completed.stderr)
        observed_valid = completed.returncode == 0
        mismatch = (counters.get("project_shadow_mismatches", 0) +
                    counters.get("project_shadow_cleanup_mismatches", 0) +
                    counters.get("project_shadow_diagnostic_mismatches", 0))
        if observed_valid != expected_valid or mismatch != 0 or \
                "DUALJ_PROJECT_" in completed.stderr and \
                "MISMATCH" in completed.stderr:
            failures.append(f"{name}: expected_valid={expected_valid} "
                            f"exit={completed.returncode} mismatch={mismatch}")
        valid += int(observed_valid)
        invalid += int(not observed_valid)
        for key, value in counters.items():
            if key in maximum_keys:
                maxima[key] = max(maxima.get(key, 0), value)
            elif ((key.startswith("project_") and
                   not key.endswith("_median")) or
                  key == "flow_project_calls"):
                totals[key] = totals.get(key, 0) + value
        manifest.append({
            "file": path.name, "family": family,
            "expected_valid": expected_valid, "exit": completed.returncode,
            "sha256": hashlib.sha256(source.encode()).hexdigest(),
            "project_calls": counters.get("flow_project_calls", 0),
            "shadow_comparisons": counters.get("project_shadow_comparisons", 0),
        })

    manifest_path = args.output / "manifest.json"
    manifest_path.write_text(json.dumps({"seed": SEED, "cases": manifest},
                                        indent=2, sort_keys=True) + "\n",
                             encoding="utf-8")
    summary = {
        "seed": SEED, "families": 22, "programs": len(corpus),
        "valid": valid, "invalid": invalid, "failures": failures,
        "totals": totals, "maxima": maxima,
        "manifest_sha256": hashlib.sha256(manifest_path.read_bytes()).hexdigest(),
    }
    (args.output / "summary.json").write_text(
        json.dumps(summary, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps(summary, indent=2, sort_keys=True))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
