#!/usr/bin/env python3
"""Run the frozen 264-program F7-7 scope corpus in all R2 modes."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys

from dualj_f7_7_scope_corpus import SEED, cases


DETAIL = re.compile(r"^DUALJ_PERF_DETAIL ([a-z0-9_]+)=([0-9]+)$")
MODES = ("reference", "fast", "verify")
REQUIRED = {
    "project_queries", "project_fast_hits", "project_fast_fallbacks",
    "project_reference_executions", "project_verify_executions",
    "project_verify_mismatches",
}


def parse_detail(stderr: bytes) -> dict[str, int]:
    result: dict[str, int] = {}
    for line in stderr.decode(errors="replace").splitlines():
        if match := DETAIL.match(line):
            result[match.group(1)] = int(match.group(2))
    return result


def semantic_stderr(stderr: bytes) -> bytes:
    return b"\n".join(line for line in stderr.splitlines()
                       if not line.startswith(b"DUALJ_PERF_DETAIL "))


def environment(mode: str) -> dict[str, str]:
    env = {key: value for key, value in os.environ.items()
           if not key.startswith("DUALJ_")}
    env.update({"DUALJ_PERF_DETAIL": "1", "DUALJ_PROJECT_MODE": mode})
    return env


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

    corpus = cases(args.count_per_family)
    totals = {mode: {key: 0 for key in REQUIRED} for mode in MODES}
    manifest: list[dict[str, object]] = []
    failures: list[str] = []
    valid = 0
    invalid = 0
    verify_executions = 0
    for name, source, expected_valid, family in corpus:
        path = args.output / f"{name}.duj"
        path.write_text(source, encoding="utf-8")
        runs: dict[str, dict[str, object]] = {}
        for mode in MODES:
            completed = subprocess.run(
                [str(binary), "check", str(path)], env=environment(mode),
                capture_output=True, check=False)
            counters = parse_detail(completed.stderr)
            missing = REQUIRED.difference(counters)
            if missing:
                failures.append(f"{name}/{mode}: missing counters {sorted(missing)}")
            for key in REQUIRED:
                totals[mode][key] += counters.get(key, 0)
            runs[mode] = {
                "exit": completed.returncode,
                "stdout_sha256": hashlib.sha256(completed.stdout).hexdigest(),
                "semantic_stderr_sha256": hashlib.sha256(
                    semantic_stderr(completed.stderr)).hexdigest(),
                "counters": {key: counters.get(key, 0) for key in REQUIRED},
                "mismatch_marker":
                    b"DUALJ_PROJECT_VERIFY_MISMATCH" in completed.stderr,
            }
        signatures = {(run["exit"], run["stdout_sha256"],
                       run["semantic_stderr_sha256"])
                      for run in runs.values()}
        observed_valid = int(runs["reference"]["exit"]) == 0
        if observed_valid:
            valid += 1
        else:
            invalid += 1
        verify_executions += int(
            runs["verify"]["counters"]["project_verify_executions"])
        if observed_valid != expected_valid or len(signatures) != 1 or any(
                bool(run["mismatch_marker"]) for run in runs.values()):
            failures.append(
                f"{name}: expected_valid={expected_valid} "
                f"exits={[runs[mode]['exit'] for mode in MODES]} "
                f"equivalent={len(signatures) == 1}")
        manifest.append({
            "file": path.name, "family": family,
            "expected_valid": expected_valid,
            "sha256": hashlib.sha256(source.encode()).hexdigest(),
            "runs": runs,
        })

    manifest_path = args.output / "manifest-r2.json"
    manifest_path.write_text(json.dumps({"seed": SEED, "cases": manifest},
                                        indent=2, sort_keys=True) + "\n",
                             encoding="utf-8")
    summary = {
        "schema": "dualj-f7-7r2-scope-qualification-v1",
        "seed": SEED, "families": 22, "programs": len(corpus),
        "valid": valid, "invalid": invalid, "modes": list(MODES),
        "totals": totals, "verify_executions": verify_executions,
        "eligible_identity_comparisons":
            totals["verify"]["project_fast_hits"],
        "authoritative_fallback_only":
            totals["verify"]["project_fast_fallbacks"],
        "verify_mismatches": totals["verify"]["project_verify_mismatches"],
        "failures": failures,
        "manifest_sha256": hashlib.sha256(manifest_path.read_bytes()).hexdigest(),
    }
    (args.output / "summary-r2.json").write_text(
        json.dumps(summary, indent=2, sort_keys=True) + "\n",
        encoding="utf-8")
    print(json.dumps(summary, indent=2, sort_keys=True))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
