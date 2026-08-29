#!/usr/bin/env python3
"""F7-6R3 repository-corpus default/reference/VERIFY qualification."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys


DETAIL = re.compile(r"^DUALJ_PERF_DETAIL ([a-z0-9_]+)=([0-9]+)$")
MODES = ("reference", "default", "verify")


def semantic_stderr(stderr: bytes) -> bytes:
    lines = stderr.splitlines(keepends=True)
    return b"".join(line for line in lines
                    if not line.startswith(b"DUALJ_PERF_DETAIL "))


def invoke(binary: Path, source: Path, mode: str) -> dict[str, object]:
    env = os.environ.copy()
    env["DUALJ_PERF_DETAIL"] = "1"
    env.pop("DUALJ_FLOW_VALIDATION_FORCE_UNKNOWN", None)
    env.pop("DUALJ_QV006_RESEARCH", None)
    if mode == "default":
        env.pop("DUALJ_FLOW_VALIDATION", None)
    else:
        env["DUALJ_FLOW_VALIDATION"] = mode
    completed = subprocess.run(
        [str(binary), "check", str(source)], env=env,
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
    )
    counters: dict[str, int] = {}
    for raw in completed.stderr.decode(errors="replace").splitlines():
        match = DETAIL.match(raw)
        if match:
            counters[match.group(1)] = int(match.group(2))
    return {
        "exit": completed.returncode,
        "stdout": completed.stdout,
        "stderr": semantic_stderr(completed.stderr),
        "counters": counters,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--dualj", type=Path, required=True)
    parser.add_argument("--root", type=Path, default=Path.cwd())
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--exclude", action="append", default=[])
    args = parser.parse_args()
    root = args.root.resolve()
    excluded = set(args.exclude)
    paths = sorted(
        path for path in root.rglob("*.duj")
        if not any(part.startswith("build-") for part in path.parts)
        and str(path.relative_to(root)) not in excluded
    )

    failures: list[str] = []
    exit_counts: dict[str, int] = {}
    totals = {mode: {} for mode in MODES}
    manifest: list[dict[str, object]] = []
    seen_hashes: set[str] = set()
    for path in paths:
        relative = str(path.relative_to(root))
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        if digest in seen_hashes:
            failures.append(f"duplicate program content: {relative}")
            continue
        seen_hashes.add(digest)
        runs = {mode: invoke(args.dualj.resolve(), path, mode)
                for mode in MODES}
        reference = runs["reference"]
        signature = (reference["exit"], reference["stdout"],
                     reference["stderr"])
        exit_key = str(reference["exit"])
        exit_counts[exit_key] = exit_counts.get(exit_key, 0) + 1
        for mode in ("default", "verify"):
            run = runs[mode]
            if (run["exit"], run["stdout"], run["stderr"]) != signature:
                failures.append(f"{relative}: {mode} differs from reference")
        if runs["verify"]["counters"].get("qv006_verify_mismatches", 0):
            failures.append(f"{relative}: VERIFY mismatch")
        for mode, run in runs.items():
            for key, value in run["counters"].items():
                if key.startswith("qv006_") or key in {
                    "states_published_valid", "states_published_invalid",
                    "states_published_unknown", "fact_local_validation_count",
                    "fact_local_validation_ns", "reference_full_validation_ns",
                    "validated_query_ns",
                }:
                    totals[mode][key] = totals[mode].get(key, 0) + value
        manifest.append({"path": relative, "sha256": digest,
                         "reference_exit": reference["exit"]})

    summary = {
        "schema": "dualj-f7-6r3-qv006-freeze-v1",
        "programs": len(manifest),
        "unique_sha256": len(seen_hashes),
        "exit_counts": exit_counts,
        "failures": failures,
        "totals": totals,
        "manifest_sha256": hashlib.sha256(
            json.dumps(manifest, sort_keys=True).encode()).hexdigest(),
    }
    args.output.write_text(json.dumps(summary, indent=2, sort_keys=True) + "\n",
                           encoding="utf-8")
    print(json.dumps(summary, indent=2, sort_keys=True))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
