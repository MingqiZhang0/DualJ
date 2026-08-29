#!/usr/bin/env python3
"""Collect reproducible F7-7R1 scope-projection evidence.

The driver requires an absolute compiler path, removes inherited ``DUALJ_*``
variables, and treats missing required counters as an error. Production
projection remains authoritative; ``--shadow`` only enables the differential
research oracle.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import statistics
import subprocess
import sys
import time


DETAIL = re.compile(r"^DUALJ_PERF_DETAIL ([a-z0-9_]+)=([0-9]+)$")


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def clean_environment(research: bool, shadow: bool) -> dict[str, str]:
    env = {key: value for key, value in os.environ.items()
           if not key.startswith("DUALJ_")}
    env["DUALJ_PERF_DETAIL"] = "1"
    if research:
        env["DUALJ_PROJECT_RESEARCH"] = "1"
    if shadow:
        env["DUALJ_PROJECT_SHADOW"] = "1"
    return env


def parse_detail(stderr: bytes) -> dict[str, int]:
    counters: dict[str, int] = {}
    for line in stderr.decode(errors="replace").splitlines():
        if match := DETAIL.match(line):
            counters[match.group(1)] = int(match.group(2))
    return counters


def invoke(binary: Path, workload: Path, research: bool,
           shadow: bool) -> dict[str, object]:
    start = time.perf_counter_ns()
    completed = subprocess.run(
        [str(binary), "check", str(workload)],
        env=clean_environment(research, shadow),
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
    )
    return {
        "wall_ns": time.perf_counter_ns() - start,
        "exit": completed.returncode,
        "stdout_sha256": hashlib.sha256(completed.stdout).hexdigest(),
        "semantic_stderr_sha256": hashlib.sha256(b"\n".join(
            line for line in completed.stderr.splitlines()
            if not line.startswith(b"DUALJ_PERF_DETAIL "))).hexdigest(),
        "counters": parse_detail(completed.stderr),
        "shadow_marker": b"DUALJ_PROJECT_" in completed.stderr and
                         b"MISMATCH" in completed.stderr,
    }


def summarize(values: list[int]) -> dict[str, int | float | list[int]]:
    return {
        "samples_ns": values,
        "median_ns": int(statistics.median(values)),
        "mean_ns": statistics.mean(values),
        "min_ns": min(values),
        "max_ns": max(values),
    }


def median_counters(runs: list[dict[str, object]]) -> dict[str, int]:
    maps = [run["counters"] for run in runs]
    assert all(isinstance(item, dict) for item in maps)
    keys = set().union(*(item.keys() for item in maps))
    return {key: int(statistics.median([item[key] for item in maps]))
            for key in keys}


def git(repo: Path, *args: str) -> str:
    return subprocess.run(["git", *args], cwd=repo, check=True,
                          capture_output=True, text=True).stdout.strip()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--repo", type=Path, required=True)
    parser.add_argument("--dualj", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--warmup", type=int, default=1)
    parser.add_argument("--repeat", type=int, default=3)
    parser.add_argument("--shadow", action="store_true")
    parser.add_argument("--overhead", action="store_true",
                        help="interleave detail-only baseline and research")
    parser.add_argument("--required-counter", action="append", default=[])
    parser.add_argument("workloads", nargs="+")
    args = parser.parse_args()

    repo = args.repo.resolve()
    binary = args.dualj.resolve()
    if not binary.is_absolute() or not binary.is_file():
        parser.error("--dualj must resolve to an existing absolute file")
    if args.repeat < 1 or args.warmup < 0:
        parser.error("repeat must be positive and warmup non-negative")

    workloads: list[tuple[str, Path]] = []
    for raw in args.workloads:
        label, separator, path_text = raw.partition("=")
        path = Path(path_text).resolve()
        if not separator or not path.is_file():
            parser.error(f"workload must be label=existing-file: {raw}")
        workloads.append((label, path))

    stat = binary.stat()
    payload: dict[str, object] = {
        "schema": "dualj-f7-7r1-project-research-v1",
        "identity": {
            "git_head": git(repo, "rev-parse", "HEAD"),
            "git_branch": git(repo, "branch", "--show-current"),
            "binary": str(binary),
            "binary_sha256": sha256(binary),
            "binary_size": stat.st_size,
            "binary_mtime_ns": stat.st_mtime_ns,
        },
        "warmup": args.warmup,
        "repeat": args.repeat,
        "shadow": args.shadow,
        "overhead": args.overhead,
        "workloads": {},
    }
    failed = False
    records = payload["workloads"]
    assert isinstance(records, dict)
    for label, path in workloads:
        for _ in range(args.warmup):
            warmup = invoke(binary, path, True, args.shadow)
            if warmup["exit"] != 0 or warmup["shadow_marker"]:
                raise RuntimeError(f"warmup failed: {label}")

        if args.overhead:
            baseline: list[dict[str, object]] = []
            research: list[dict[str, object]] = []
            for iteration in range(args.repeat):
                order = (False, True) if iteration % 2 == 0 else (True, False)
                for enabled in order:
                    run = invoke(binary, path, enabled, False)
                    (research if enabled else baseline).append(run)
            runs = baseline + research
            base_summary = summarize([int(run["wall_ns"])
                                      for run in baseline])
            research_summary = summarize([int(run["wall_ns"])
                                          for run in research])
            record: dict[str, object] = {
                "path": str(path), "sha256": sha256(path),
                "size": path.stat().st_size,
                "baseline": base_summary, "research": research_summary,
                "median_overhead_percent":
                    (int(research_summary["median_ns"]) /
                     int(base_summary["median_ns"]) - 1.0) * 100.0,
            }
        else:
            runs = [invoke(binary, path, True, args.shadow)
                    for _ in range(args.repeat)]
            record = {
                "path": str(path), "sha256": sha256(path),
                "size": path.stat().st_size,
                "wall": summarize([int(run["wall_ns"]) for run in runs]),
                "runs": runs,
                "counter_medians": median_counters(runs),
            }
        signatures = {(run["exit"], run["stdout_sha256"],
                       run["semantic_stderr_sha256"]) for run in runs}
        if any(run["exit"] != 0 or run["shadow_marker"] for run in runs) or \
                len(signatures) != 1:
            failed = True
        counter_runs = research if args.overhead else runs
        for key in args.required_counter:
            if any(key not in run["counters"] for run in counter_runs):
                raise RuntimeError(f"required counter missing: {label}: {key}")
        records[label] = record
        if args.overhead:
            print(f"{label}: overhead={record['median_overhead_percent']:+.2f}%",
                  file=sys.stderr)
        else:
            wall = record["wall"]
            assert isinstance(wall, dict)
            print(f"{label}: median={int(wall['median_ns']) / 1e6:.3f} ms",
                  file=sys.stderr)

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(payload, indent=2, sort_keys=True) + "\n",
                           encoding="utf-8")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
