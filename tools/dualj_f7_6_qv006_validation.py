#!/usr/bin/env python3
"""Run the frozen F7-6R1 corpus through R2 validation modes.

The generated source is imported from the R1 harness, preserving seed 760061
and all 360 program semantics.  Compiler output is compared after removing
only opt-in DUALJ_PERF_DETAIL records; ordinary diagnostics remain byte-exact.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

from dualj_f7_6_qv006_research import DETAIL, SEED, cases


MODES = ("reference", "validated", "verify")


def semantic_stderr(stderr: str) -> str:
    return "\n".join(
        line for line in stderr.splitlines()
        if not line.startswith("DUALJ_PERF_DETAIL ")
    ) + ("\n" if stderr.endswith("\n") else "")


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

    failures: list[str] = []
    totals = {mode: {} for mode in MODES}
    manifest: list[dict[str, object]] = []
    observed_valid = 0
    observed_invalid = 0
    for name, source, expected_valid, family in cases(args.count_per_family):
        path = args.output / f"{name}.duj"
        path.write_text(source, encoding="utf-8")
        runs: dict[str, tuple[int, str, str]] = {}
        mode_details: dict[str, dict[str, int]] = {}
        for mode in MODES:
            env = os.environ.copy()
            env["DUALJ_FLOW_VALIDATION"] = mode
            env["DUALJ_PERF_DETAIL"] = "1"
            env.pop("DUALJ_QV006_RESEARCH", None)
            completed = subprocess.run(
                [str(args.dualj), "check", str(path)],
                text=True, capture_output=True, env=env, check=False,
            )
            runs[mode] = (
                completed.returncode,
                completed.stdout,
                semantic_stderr(completed.stderr),
            )
            detail = parse_detail(completed.stderr)
            mode_details[mode] = detail
            for key, value in detail.items():
                if key.startswith("qv006_") or key in {
                    "states_published_valid", "states_published_invalid",
                    "states_published_unknown", "fact_local_validation_count",
                    "fact_local_validation_ns", "reference_full_validation_ns",
                    "validated_query_ns", "flow_wellformed_ns",
                }:
                    totals[mode][key] = totals[mode].get(key, 0) + value

        reference = runs["reference"]
        valid = reference[0] == 0
        observed_valid += int(valid)
        observed_invalid += int(not valid)
        if valid != expected_valid:
            failures.append(f"{name}: expected_valid={expected_valid} exit={reference[0]}")
        for mode in ("validated", "verify"):
            if runs[mode] != reference:
                failures.append(f"{name}: {mode} output differs from reference")
        if mode_details["verify"].get("qv006_verify_mismatches", 0) != 0:
            failures.append(f"{name}: VERIFY mismatch")
        manifest.append({
            "file": path.name,
            "family": family,
            "expected_valid": expected_valid,
            "sha256": hashlib.sha256(source.encode()).hexdigest(),
        })

    summary = {
        "seed": SEED,
        "programs": len(manifest),
        "valid": observed_valid,
        "invalid": observed_invalid,
        "failures": failures,
        "totals": totals,
        "manifest_sha256": hashlib.sha256(
            json.dumps(manifest, sort_keys=True).encode()
        ).hexdigest(),
    }
    (args.output / "manifest.json").write_text(
        json.dumps(manifest, indent=2, sort_keys=True) + "\n",
        encoding="utf-8",
    )
    (args.output / "summary.json").write_text(
        json.dumps(summary, indent=2, sort_keys=True) + "\n",
        encoding="utf-8",
    )
    print(json.dumps(summary, indent=2, sort_keys=True))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
