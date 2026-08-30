#!/usr/bin/env python3
"""Reproducible F7 frontend wall/profile evidence collector.

The driver always invokes an explicit absolute ``dualj`` path and strips all
inherited ``DUALJ_*`` variables before applying the requested diagnostic mode.
It records raw samples and treats missing required counters as an error.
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
TRACE = re.compile(r"^DUALJ_PERF phase=([^ ]+) ns=([0-9]+)$")
PROMOTION = re.compile(r"^DUALJ_F7_R2B summary (.*)$")
COMPONENT = re.compile(
    r"^DUALJ_PERF_DETAIL component=([^ ]+) function=([0-9]+) "
    r"([a-z0-9_]+)=([0-9]+)$")


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def base_environment() -> dict[str, str]:
    return {key: value for key, value in os.environ.items()
            if not key.startswith("DUALJ_")}


def mode_environment(mode: str, profile: bool, trace_only: bool = False,
                     overrides: dict[str, str] | None = None) -> dict[str, str]:
    env = base_environment()
    if mode == "artifact-reference":
        env["DUALJ_ARTIFACT_PROMOTION"] = "reference"
    elif mode == "flow-reference":
        env["DUALJ_FLOW_VALIDATION"] = "reference"
    elif mode == "both-reference":
        env["DUALJ_ARTIFACT_PROMOTION"] = "reference"
        env["DUALJ_FLOW_VALIDATION"] = "reference"
    elif mode != "default":
        raise ValueError(f"unsupported mode: {mode}")
    if profile:
        env["DUALJ_PERF_DETAIL"] = "1"
        env["DUALJ_PERF_TRACE"] = "1"
        env["DUALJ_ARTIFACT_PROMOTION_REPORT"] = "stderr"
    elif trace_only:
        env["DUALJ_PERF_TRACE"] = "1"
    if overrides:
        env.update(overrides)
    return env


def parse_key_values(raw: str) -> dict[str, int | str]:
    result: dict[str, int | str] = {}
    for item in raw.split():
        key, separator, value = item.partition("=")
        if not separator:
            continue
        try:
            result[key] = int(value)
        except ValueError:
            result[key] = value
    return result


def invoke(binary: Path, workload: Path, mode: str, profile: bool,
           trace_only: bool = False,
           overrides: dict[str, str] | None = None) -> dict:
    start = time.perf_counter_ns()
    completed = subprocess.run(
        [str(binary), "check", str(workload)],
        env=mode_environment(mode, profile, trace_only, overrides),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    elapsed = time.perf_counter_ns() - start
    counters: dict[str, int] = {}
    phases: dict[str, int] = {}
    promotion: dict[str, int | str] = {}
    components: list[dict[str, int | str]] = []
    stderr_text = completed.stderr.decode(errors="replace")
    if profile or trace_only:
        for line in stderr_text.splitlines():
            if match := DETAIL.match(line):
                counters[match.group(1)] = int(match.group(2))
            elif match := TRACE.match(line):
                phases[match.group(1)] = int(match.group(2))
            elif match := PROMOTION.match(line):
                promotion = parse_key_values(match.group(1))
            elif match := COMPONENT.match(line):
                components.append({
                    "component": match.group(1),
                    "function": int(match.group(2)),
                    "field": match.group(3),
                    "value": int(match.group(4)),
                })
    return {
        "wall_ns": elapsed,
        "exit": completed.returncode,
        "stdout_sha256": hashlib.sha256(completed.stdout).hexdigest(),
        "stderr_sha256": hashlib.sha256(completed.stderr).hexdigest(),
        "counters": counters,
        "phases": phases,
        "promotion": promotion,
        "components": components,
    }


def summary(samples: list[int]) -> dict[str, int | float | list[int]]:
    return {
        "samples_ns": samples,
        "median_ns": int(statistics.median(samples)),
        "mean_ns": statistics.mean(samples),
        "min_ns": min(samples),
        "max_ns": max(samples),
    }


def median_maps(runs: list[dict], field: str) -> dict[str, int]:
    if not runs:
        return {}
    keys = set(runs[0][field])
    for index, run in enumerate(runs[1:], start=1):
        actual = set(run[field])
        if actual != keys:
            missing = sorted(keys - actual)
            extra = sorted(actual - keys)
            raise RuntimeError(
                f"inconsistent {field} keys in run {index}: "
                f"missing={missing} extra={extra}")
    return {key: int(statistics.median(
        [int(run[field][key]) for run in runs])) for key in keys}


def parse_workloads(items: list[str]) -> list[tuple[str, Path]]:
    parsed: list[tuple[str, Path]] = []
    for item in items:
        label, separator, raw_path = item.partition("=")
        if not separator:
            raise ValueError(f"workload must be label=path: {item}")
        path = Path(raw_path).resolve()
        if not path.is_file():
            raise ValueError(f"workload not found: {path}")
        parsed.append((label, path))
    return parsed


def git_text(repo: Path, *args: str) -> str:
    return subprocess.run(["git", *args], cwd=repo, check=True,
                          capture_output=True, text=True).stdout.strip()


def identity(repo: Path, binary: Path) -> dict:
    binary_stat = binary.stat()
    cache = binary.parent.parent / "CMakeCache.txt"
    return {
        "git_head": git_text(repo, "rev-parse", "HEAD"),
        "git_branch": git_text(repo, "branch", "--show-current"),
        "binary": str(binary),
        "binary_sha256": sha256(binary),
        "binary_size": binary_stat.st_size,
        "binary_mtime_ns": binary_stat.st_mtime_ns,
        "build_directory": str(binary.parent.parent),
        "cmake_cache": str(cache) if cache.is_file() else None,
    }


def semantic_signature(run: dict) -> tuple[int, str]:
    # Detail/profile stderr intentionally changes. Successful check stdout is
    # still required to be identical across repeated executions.
    return run["exit"], run["stdout_sha256"]


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--repo", type=Path, required=True)
    parser.add_argument("--dualj", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--mode", choices=("default", "artifact-reference",
                                            "flow-reference", "both-reference"),
                        default="default")
    parser.add_argument("--warmup", type=int, default=1)
    parser.add_argument("--repeat", type=int, default=7)
    parser.add_argument("--profile", action="store_true")
    parser.add_argument("--trace-only", action="store_true",
                        help="enable coarse phase trace without detail counters")
    parser.add_argument("--overhead", action="store_true",
                        help="interleave detail OFF/ON instead of profiling")
    parser.add_argument("--required-counter", action="append", default=[])
    parser.add_argument(
        "--environment", action="append", default=[], metavar="DUALJ_NAME=VALUE",
        help="set an explicit DUALJ_* research control after clearing inherited controls")
    parser.add_argument("workloads", nargs="+")
    args = parser.parse_args()
    if sum((args.profile, args.trace_only, args.overhead)) > 1:
        parser.error("--profile, --trace-only, and --overhead are mutually exclusive")

    repo = args.repo.resolve()
    binary = args.dualj.resolve()
    if not binary.is_file() or not binary.is_absolute():
        parser.error("--dualj must resolve to an existing absolute file")
    if args.repeat < 1 or args.warmup < 0:
        parser.error("repeat must be positive and warmup non-negative")
    try:
        workloads = parse_workloads(args.workloads)
    except ValueError as error:
        parser.error(str(error))
    overrides: dict[str, str] = {}
    for item in args.environment:
        key, separator, value = item.partition("=")
        if not separator or not key.startswith("DUALJ_"):
            parser.error("--environment requires DUALJ_NAME=VALUE")
        overrides[key] = value

    payload = {
        "schema": "dualj-f7-reprofile-v2",
        "identity": identity(repo, binary),
        "mode": args.mode,
        "profile": args.profile,
        "trace_only": args.trace_only,
        "overhead": args.overhead,
        "warmup": args.warmup,
        "repeat": args.repeat,
        "environment": overrides,
        "workloads": {},
    }
    failed = False
    for label, path in workloads:
        if args.overhead:
            invoke(binary, path, args.mode, False, overrides=overrides)
            invoke(binary, path, args.mode, True, overrides=overrides)
            off_runs: list[dict] = []
            on_runs: list[dict] = []
            for iteration in range(args.repeat):
                order = (False, True) if iteration % 2 == 0 else (True, False)
                for enabled in order:
                    run = invoke(binary, path, args.mode, enabled,
                                 overrides=overrides)
                    (on_runs if enabled else off_runs).append(run)
            if any(run["exit"] != 0 for run in off_runs + on_runs):
                failed = True
            for key in args.required_counter:
                if any(key not in run["counters"] for run in on_runs):
                    raise RuntimeError(
                        f"required counter missing: {label}: {key}")
            off = summary([run["wall_ns"] for run in off_runs])
            on = summary([run["wall_ns"] for run in on_runs])
            record = {
                "path": str(path), "sha256": sha256(path),
                "size": path.stat().st_size, "off": off, "on": on,
                "median_overhead_percent":
                    (on["median_ns"] / off["median_ns"] - 1.0) * 100.0,
            }
            payload["workloads"][label] = record
            print(f"{label}: OFF={off['median_ns'] / 1e6:.3f} ms "
                  f"ON={on['median_ns'] / 1e6:.3f} ms "
                  f"overhead={record['median_overhead_percent']:+.2f}%",
                  file=sys.stderr)
            continue
        for _ in range(args.warmup):
            warmup = invoke(binary, path, args.mode, args.profile,
                            args.trace_only, overrides)
            if warmup["exit"] != 0:
                raise RuntimeError(f"warmup failed: {label} exit={warmup['exit']}")
        runs = [invoke(binary, path, args.mode, args.profile, args.trace_only,
                       overrides)
                for _ in range(args.repeat)]
        signatures = {semantic_signature(run) for run in runs}
        if any(run["exit"] != 0 for run in runs) or len(signatures) != 1:
            failed = True
        for key in args.required_counter:
            if any(key not in run["counters"] for run in runs):
                raise RuntimeError(f"required counter missing: {label}: {key}")
        record = {
            "path": str(path),
            "sha256": sha256(path),
            "size": path.stat().st_size,
            "wall": summary([run["wall_ns"] for run in runs]),
            "exit_codes": [run["exit"] for run in runs],
            "stdout_sha256": [run["stdout_sha256"] for run in runs],
        }
        if args.profile:
            record["profile_runs"] = runs
            record["counter_medians"] = median_maps(runs, "counters")
            record["promotion_medians"] = median_maps(runs, "promotion")
        if args.profile or args.trace_only:
            record["phase_medians"] = median_maps(runs, "phases")
        payload["workloads"][label] = record
        wall = record["wall"]
        print(f"{label}: median={wall['median_ns'] / 1e6:.3f} ms "
              f"mean={wall['mean_ns'] / 1e6:.3f} ms "
              f"range={wall['min_ns'] / 1e6:.3f}-"
              f"{wall['max_ns'] / 1e6:.3f} ms", file=sys.stderr)

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(payload, indent=2) + "\n",
                           encoding="utf-8")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
