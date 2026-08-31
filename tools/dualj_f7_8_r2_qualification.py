#!/usr/bin/env python3
"""Reproducible F7-8R2 same-binary qualification collector.

The driver strips inherited ``DUALJ_*`` controls, runs one process at a time,
records binary/workload identity, and keeps semantic stderr separate from
optional performance records.  REFERENCE remains the explicit oracle; no
result is normalized beyond removing diagnostic instrumentation lines.
"""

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
import time


DETAIL = re.compile(r"^DUALJ_PERF_DETAIL ([a-z0-9_]+)=([0-9]+)$")
PROMOTION = re.compile(r"^DUALJ_F7_R2B summary (.*)$")
INSTRUMENTATION_PREFIXES = (
    b"DUALJ_PERF_DETAIL ", b"DUALJ_PERF ", b"DUALJ_F7_R2B ")


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def clean_environment() -> dict[str, str]:
    return {key: value for key, value in os.environ.items()
            if not key.startswith("DUALJ_")}


def parse_promotion(line: str) -> dict[str, int | str]:
    result: dict[str, int | str] = {}
    for item in line.split():
        key, separator, value = item.partition("=")
        if not separator:
            continue
        try:
            result[key] = int(value)
        except ValueError:
            result[key] = value
    return result


def semantic_stderr(stderr: bytes) -> bytes:
    return b"\n".join(
        line for line in stderr.splitlines()
        if not line.startswith(INSTRUMENTATION_PREFIXES)) + (
            b"\n" if stderr.endswith(b"\n") and any(
                not line.startswith(INSTRUMENTATION_PREFIXES)
                for line in stderr.splitlines()) else b"")


def invoke(binary: Path, workload: Path, mode: str, *, detail: bool = False,
           overrides: dict[str, str] | None = None) -> dict:
    env = clean_environment()
    env["DUALJ_QV011_MODE"] = mode
    if detail:
        env["DUALJ_PERF_DETAIL"] = "1"
        env["DUALJ_ARTIFACT_PROMOTION_REPORT"] = "stderr"
    if overrides:
        env.update(overrides)
    start = time.perf_counter_ns()
    completed = subprocess.run(
        [str(binary), "check", str(workload)], env=env,
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False)
    elapsed = time.perf_counter_ns() - start
    counters: dict[str, int] = {}
    promotion: dict[str, int | str] = {}
    for line in completed.stderr.decode(errors="replace").splitlines():
        if match := DETAIL.match(line):
            counters[match.group(1)] = int(match.group(2))
        elif match := PROMOTION.match(line):
            promotion = parse_promotion(match.group(1))
    semantic = semantic_stderr(completed.stderr)
    return {
        "mode": mode,
        "detail": detail,
        "wall_ns": elapsed,
        "exit": completed.returncode,
        "stdout_sha256": sha256_bytes(completed.stdout),
        "stderr_sha256": sha256_bytes(completed.stderr),
        "semantic_stderr_sha256": sha256_bytes(semantic),
        "stdout_bytes": len(completed.stdout),
        "semantic_stderr_bytes": len(semantic),
        "counters": counters,
        "promotion": promotion,
    }


def signature(run: dict) -> tuple[int, str, str]:
    return (run["exit"], run["stdout_sha256"],
            run["semantic_stderr_sha256"])


def identity(repo: Path, binary: Path) -> dict:
    stat = binary.stat()
    git = lambda *args: subprocess.run(
        ["git", *args], cwd=repo, check=True, capture_output=True,
        text=True).stdout.strip()
    return {
        "head": git("rev-parse", "HEAD"),
        "branch": git("branch", "--show-current"),
        "binary": str(binary),
        "binary_sha256": sha256_file(binary),
        "binary_size": stat.st_size,
        "binary_mtime_ns": stat.st_mtime_ns,
    }


def workload_identity(path: Path) -> dict:
    return {"path": str(path), "sha256": sha256_file(path),
            "size": path.stat().st_size}


def parse_workloads(items: list[str]) -> list[tuple[str, Path]]:
    result = []
    for item in items:
        label, separator, raw_path = item.partition("=")
        if not separator:
            raise ValueError(f"workload must be label=path: {item}")
        path = Path(raw_path).resolve()
        if not path.is_file():
            raise ValueError(f"missing workload: {path}")
        result.append((label, path))
    return result


def summarize(runs: list[dict]) -> dict:
    samples = [run["wall_ns"] for run in runs]
    return {"samples_ns": samples, "median_ns": int(statistics.median(samples)),
            "mean_ns": statistics.mean(samples), "min_ns": min(samples),
            "max_ns": max(samples)}


def fit_log_log(points: list[tuple[int, float]]) -> dict:
    xs = [math.log(float(x)) for x, _ in points]
    ys = [math.log(float(y)) for _, y in points]
    mean_x = statistics.mean(xs)
    mean_y = statistics.mean(ys)
    denominator = sum((x - mean_x) ** 2 for x in xs)
    slope = sum((x - mean_x) * (y - mean_y)
                for x, y in zip(xs, ys)) / denominator
    intercept = mean_y - slope * mean_x
    predicted = [intercept + slope * x for x in xs]
    residual = sum((y - p) ** 2 for y, p in zip(ys, predicted))
    total = sum((y - mean_y) ** 2 for y in ys)
    return {"slope": slope, "r_squared": 1.0 - residual / total}


CORPUS = {
    "empty_frame": """function main() -> Unit
end
""",
    "scalar_only": """function scalar(Float64 x) -> Float64
  Float64 y = x
  return y
end
""",
    "aggregate_state_machine": """struct Inner
  Float64 x
end

struct Outer
  Inner inner
  Float64 y
end

function make(Float64 x) -> Inner
  Inner(x = x)
end

function exercise(Float64 x, Bool cond) -> Inner
  a = make(x)
  b = a
  o = Outer(inner = b, y = x)
  c = o.inner
  d = c
  if cond
    b = c
  else
    b = a
  end
  while cond
    b = d
    break
  end
  return c
end
""",
    "abrupt_cleanup": """struct Box
  Float64 x
end

function abrupt(Float64 x, Bool cond) -> Box
  a = Box(x = x)
  if cond
    return a
  end
  b = a
  return b
end
""",
    "malformed_missing_else": """function broken(Bool cond) -> Float64
  if cond
    return 1.0
  end
end
""",
}


def write_corpus(directory: Path) -> list[tuple[str, Path]]:
    directory.mkdir(parents=True, exist_ok=True)
    result = []
    for label, source in CORPUS.items():
        path = directory / f"{label}.duj"
        path.write_text(source, encoding="utf-8")
        result.append((label, path.resolve()))
    return result


def run_corpus(binary: Path, directory: Path) -> dict:
    cases = {}
    mismatches = 0
    for label, path in write_corpus(directory):
        runs = [invoke(binary, path, mode)
                for mode in ("reference", "validated", "verify")]
        exact = len({signature(run) for run in runs}) == 1
        mismatches += int(not exact)
        cases[label] = {"workload": workload_identity(path), "runs": runs,
                        "exact": exact}
    return {"cases": cases, "mismatches": mismatches}


def run_ab(binary: Path, workloads: list[tuple[str, Path]], repeat: int,
           overrides: dict[str, str] | None = None) -> dict:
    result = {}
    for label, path in workloads:
        invoke(binary, path, "reference", overrides=overrides)
        invoke(binary, path, "validated", overrides=overrides)
        by_mode = {"reference": [], "validated": []}
        for index in range(repeat):
            order = ("reference", "validated") if index % 2 == 0 else (
                "validated", "reference")
            for mode in order:
                by_mode[mode].append(invoke(binary, path, mode,
                                            overrides=overrides))
        signatures = {signature(run) for runs in by_mode.values()
                      for run in runs}
        result[label] = {
            "workload": workload_identity(path),
            "runs": by_mode,
            "summary": {mode: summarize(runs)
                        for mode, runs in by_mode.items()},
            "semantic_exact": len(signatures) == 1,
        }
    return result


def run_profiles(binary: Path, workloads: list[tuple[str, Path]],
                 modes: list[str], overrides: dict[str, str] | None = None
                 ) -> dict:
    result = {}
    for label, path in workloads:
        runs = {mode: invoke(binary, path, mode, detail=True,
                             overrides=overrides) for mode in modes}
        result[label] = {"workload": workload_identity(path), "runs": runs,
                         "semantic_exact": len(
                             {signature(run) for run in runs.values()}) == 1}
    return result


def run_scaling(binary: Path, workloads: list[tuple[str, Path]],
                repeat: int) -> dict:
    ab = run_ab(binary, workloads, repeat)
    profiles = run_profiles(binary, workloads, ["reference", "validated"])
    sizes = {label: int(re.search(r"([0-9]+)$", label).group(1))
             for label, _ in workloads}
    wall_fit = {}
    for mode in ("reference", "validated"):
        wall_fit[mode] = fit_log_log([
            (sizes[label], data["summary"][mode]["median_ns"])
            for label, data in ab.items()])
    checks = []
    reference_validator_ns = []
    for label, data in profiles.items():
        size = sizes[label]
        ref = data["runs"]["reference"]["counters"]
        val = data["runs"]["validated"]["counters"]
        checks.append((size, val["qv011_witness_checks"]))
        reference_validator_ns.append((size, sum(ref[key] for key in (
            "qv011_authority_ns", "qv011_topology_ns",
            "qv011_type_coherence_ns", "qv011_value_coherence_ns"))))
    return {"ab": ab, "profiles": profiles, "wall_fit": wall_fit,
            "validated_witness_check_fit": fit_log_log(checks),
            "reference_validator_time_fit": fit_log_log(
                reference_validator_ns)}


def run_overhead(binary: Path, workloads: list[tuple[str, Path]],
                 repeat: int) -> dict:
    result = {}
    for label, path in workloads:
        invoke(binary, path, "validated", detail=False)
        invoke(binary, path, "validated", detail=True)
        by_detail = {"off": [], "on": []}
        for index in range(repeat):
            order = (False, True) if index % 2 == 0 else (True, False)
            for detail in order:
                by_detail["on" if detail else "off"].append(
                    invoke(binary, path, "validated", detail=detail))
        off = summarize(by_detail["off"])
        on = summarize(by_detail["on"])
        result[label] = {"workload": workload_identity(path),
                         "runs": by_detail, "summary": {"off": off, "on": on},
                         "overhead_percent":
                             (on["median_ns"] / off["median_ns"] - 1.0) * 100.0}
    return result


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--repo", type=Path, required=True)
    parser.add_argument("--dualj", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    subparsers = parser.add_subparsers(dest="command", required=True)
    corpus = subparsers.add_parser("corpus")
    corpus.add_argument("--directory", type=Path, required=True)
    for name in ("ab", "profile", "scaling", "overhead"):
        child = subparsers.add_parser(name)
        child.add_argument("workloads", nargs="+")
        if name in ("ab", "scaling", "overhead"):
            child.add_argument("--repeat", type=int, default=7)
        if name == "profile":
            child.add_argument("--modes", nargs="+",
                               default=["reference", "validated", "verify"])
        if name in ("ab", "profile"):
            child.add_argument("--force-unknown", action="store_true")
    args = parser.parse_args()
    repo = args.repo.resolve()
    binary = args.dualj.resolve()
    if not binary.is_file():
        parser.error(f"binary not found: {binary}")
    payload = {"schema": "dualj-f7-8r2-qualification-v1",
               "identity": identity(repo, binary), "command": args.command}
    if args.command == "corpus":
        payload["result"] = run_corpus(binary, args.directory.resolve())
    else:
        try:
            workloads = parse_workloads(args.workloads)
        except ValueError as error:
            parser.error(str(error))
        overrides = ({"DUALJ_QV011_FORCE_UNKNOWN": "1"}
                     if getattr(args, "force_unknown", False) else None)
        if args.command == "ab":
            payload["result"] = run_ab(binary, workloads, args.repeat,
                                       overrides)
        elif args.command == "profile":
            payload["result"] = run_profiles(binary, workloads, args.modes,
                                             overrides)
        elif args.command == "scaling":
            payload["result"] = run_scaling(binary, workloads, args.repeat)
        else:
            payload["result"] = run_overhead(binary, workloads, args.repeat)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(payload, indent=2) + "\n",
                           encoding="utf-8")
    print(f"wrote {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
