#!/usr/bin/env python3
"""Interleaved F7-7R2 REFERENCE/FAST wall and counter qualification."""

from __future__ import annotations

import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import re
import statistics
import subprocess
import sys
import time


DETAIL = re.compile(r"^DUALJ_PERF_DETAIL ([a-z0-9_]+)=([0-9]+)$")
SIZE_SUFFIX = re.compile(r"([0-9]+)$")
REQUIRED = {
    "project_queries", "project_fast_hits", "project_fast_fallbacks",
    "project_reference_executions", "project_verify_executions",
    "project_verify_mismatches", "project_fast_ns", "project_fallback_ns",
    "flow_project_ns",
}


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def environment(mode: str, detail: bool) -> dict[str, str]:
    env = {key: value for key, value in os.environ.items()
           if not key.startswith("DUALJ_")}
    env["DUALJ_PROJECT_MODE"] = mode
    if detail:
        env["DUALJ_PERF_DETAIL"] = "1"
    return env


def parse_detail(stderr: bytes) -> dict[str, int]:
    result: dict[str, int] = {}
    for line in stderr.decode(errors="replace").splitlines():
        if match := DETAIL.match(line):
            result[match.group(1)] = int(match.group(2))
    return result


def semantic_stderr(stderr: bytes) -> bytes:
    return b"\n".join(line for line in stderr.splitlines()
                       if not line.startswith(b"DUALJ_PERF_DETAIL "))


def invoke(binary: Path, workload: Path, mode: str,
           detail: bool) -> dict[str, object]:
    start = time.perf_counter_ns()
    completed = subprocess.run(
        [str(binary), "check", str(workload)],
        env=environment(mode, detail), capture_output=True, check=False)
    return {
        "wall_ns": time.perf_counter_ns() - start,
        "exit": completed.returncode,
        "stdout_sha256": sha256_bytes(completed.stdout),
        "semantic_stderr_sha256": sha256_bytes(
            semantic_stderr(completed.stderr)),
        "counters": parse_detail(completed.stderr),
        "verify_marker": b"DUALJ_PROJECT_VERIFY_MISMATCH" in completed.stderr,
    }


def summary(samples: list[int]) -> dict[str, object]:
    return {
        "samples_ns": samples,
        "median_ns": int(statistics.median(samples)),
        "mean_ns": statistics.mean(samples),
        "min_ns": min(samples),
        "max_ns": max(samples),
    }


def median_counters(runs: list[dict[str, object]]) -> dict[str, int]:
    maps = [run["counters"] for run in runs]
    assert all(isinstance(item, dict) for item in maps)
    missing = sorted(key for key in REQUIRED
                     if any(key not in item for item in maps))
    if missing:
        raise RuntimeError(f"required detail counters missing: {missing}")
    keys = set.intersection(*(set(item) for item in maps))
    return {key: int(statistics.median([item[key] for item in maps]))
            for key in keys}


def fit(points: list[tuple[int, int]]) -> dict[str, float]:
    xs = [math.log(float(x)) for x, _ in points]
    ys = [math.log(float(y)) for _, y in points]
    x_mean = statistics.mean(xs)
    y_mean = statistics.mean(ys)
    denominator = sum((x - x_mean) ** 2 for x in xs)
    slope = sum((x - x_mean) * (y - y_mean)
                for x, y in zip(xs, ys)) / denominator
    intercept = y_mean - slope * x_mean
    predicted = [intercept + slope * x for x in xs]
    total = sum((y - y_mean) ** 2 for y in ys)
    residual = sum((y - value) ** 2
                   for y, value in zip(ys, predicted))
    return {"slope": slope, "r_squared": 1.0 - residual / total}


def git(repo: Path, *args: str) -> str:
    return subprocess.run(["git", *args], cwd=repo, check=True,
                          capture_output=True, text=True).stdout.strip()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--repo", type=Path, required=True)
    parser.add_argument("--dualj", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--warmup", type=int, default=1)
    parser.add_argument("--repeat", type=int, default=5)
    parser.add_argument("--detail-repeat", type=int, default=3)
    parser.add_argument("--verify", action="store_true",
                        help="also run VERIFY as detail-only correctness evidence")
    parser.add_argument("--overhead-pairs", type=int, default=0,
                        help="interleaved FAST detail-off/detail-on pairs")
    parser.add_argument("workloads", nargs="+")
    args = parser.parse_args()
    repo = args.repo.resolve()
    binary = args.dualj.resolve()
    if not binary.is_absolute() or not binary.is_file():
        parser.error("--dualj must resolve to an existing absolute file")
    if (args.warmup < 1 or args.repeat < 1 or args.detail_repeat < 1 or
            args.overhead_pairs < 0):
        parser.error("warmup, repeat and detail-repeat must be positive")

    workloads: list[tuple[str, Path]] = []
    for raw in args.workloads:
        label, separator, path_text = raw.partition("=")
        path = Path(path_text).resolve()
        if not separator or not path.is_file():
            parser.error(f"workload must be label=existing-file: {raw}")
        workloads.append((label, path))

    binary_stat = binary.stat()
    payload: dict[str, object] = {
        "schema": "dualj-f7-7r2-project-qualification-v1",
        "identity": {
            "git_head": git(repo, "rev-parse", "HEAD"),
            "git_diff_sha256": sha256_bytes(subprocess.run(
                ["git", "diff", "--binary"], cwd=repo, check=True,
                capture_output=True).stdout),
            "git_branch": git(repo, "branch", "--show-current"),
            "binary": str(binary), "binary_sha256": sha256(binary),
            "binary_size": binary_stat.st_size,
            "binary_mtime_ns": binary_stat.st_mtime_ns,
        },
        "warmup": args.warmup, "repeat": args.repeat,
        "detail_repeat": args.detail_repeat, "workloads": {},
    }
    records = payload["workloads"]
    assert isinstance(records, dict)
    failed = False
    for label, path in workloads:
        for _ in range(args.warmup):
            for mode in ("reference", "fast"):
                invoke(binary, path, mode, False)
        wall: dict[str, list[dict[str, object]]] = {
            "reference": [], "fast": []}
        for iteration in range(args.repeat):
            order = ("reference", "fast") if iteration % 2 == 0 \
                else ("fast", "reference")
            for mode in order:
                wall[mode].append(invoke(binary, path, mode, False))
        detail_modes = ("reference", "fast", "verify") if args.verify else \
            ("reference", "fast")
        detail = {
            mode: [invoke(binary, path, mode, True)
                   for _ in range(args.detail_repeat)]
            for mode in detail_modes
        }
        all_runs = wall["reference"] + wall["fast"] + \
            [run for mode in detail_modes for run in detail[mode]]
        signatures = {(run["exit"], run["stdout_sha256"],
                       run["semantic_stderr_sha256"]) for run in all_runs}
        if len(signatures) != 1 or any(run["verify_marker"] for run in all_runs):
            failed = True
        reference = summary([int(run["wall_ns"])
                             for run in wall["reference"]])
        fast = summary([int(run["wall_ns"]) for run in wall["fast"]])
        reference_median = int(reference["median_ns"])
        fast_median = int(fast["median_ns"])
        record = {
            "path": str(path), "sha256": sha256(path),
            "size": path.stat().st_size,
            "output_equivalent": len(signatures) == 1,
            "reference": reference, "fast": fast,
            "median_delta_ns": fast_median - reference_median,
            "median_delta_percent":
                (fast_median / reference_median - 1.0) * 100.0,
            "median_speedup": reference_median / fast_median,
            "reference_counters": median_counters(detail["reference"]),
            "fast_counters": median_counters(detail["fast"]),
        }
        if args.verify:
            record["verify_counters"] = median_counters(detail["verify"])
        if args.overhead_pairs:
            invoke(binary, path, "fast", False)
            invoke(binary, path, "fast", True)
            overhead_runs: dict[str, list[dict[str, object]]] = {
                "off": [], "on": []}
            for iteration in range(args.overhead_pairs):
                order = (False, True) if iteration % 2 == 0 else (True, False)
                for enabled in order:
                    overhead_runs["on" if enabled else "off"].append(
                        invoke(binary, path, "fast", enabled))
            off = summary([int(run["wall_ns"])
                           for run in overhead_runs["off"]])
            on = summary([int(run["wall_ns"])
                          for run in overhead_runs["on"]])
            record["instrumentation_overhead"] = {
                "pairs": args.overhead_pairs, "off": off, "on": on,
                "median_percent":
                    (int(on["median_ns"]) / int(off["median_ns"]) - 1.0) *
                    100.0,
            }
        records[label] = record
        print(f"{label}: reference={reference_median / 1e6:.3f} ms "
              f"fast={fast_median / 1e6:.3f} ms "
              f"speedup={record['median_speedup']:.3f}x", file=sys.stderr)

    sized = [(int(match.group(1)), label)
             for label, _ in workloads
             if (match := SIZE_SUFFIX.search(label))]
    if len(sized) >= 3:
        sized.sort()
        scaling: dict[str, object] = {}
        for name, selector in {
                "reference_wall": lambda record: record["reference"]["median_ns"],
                "fast_wall": lambda record: record["fast"]["median_ns"],
                "reference_project": lambda record:
                    record["reference_counters"]["flow_project_ns"],
                "fast_project": lambda record:
                    record["fast_counters"]["project_fast_ns"],
        }.items():
            points = [(size, int(selector(records[label])))
                      for size, label in sized]
            if all(value > 0 for _, value in points):
                scaling[name] = {"points": points, **fit(points)}
        payload["scaling"] = scaling

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(payload, indent=2, sort_keys=True) + "\n",
                           encoding="utf-8")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
