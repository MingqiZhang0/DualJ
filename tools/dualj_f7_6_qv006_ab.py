#!/usr/bin/env python3
"""Interleaved REFERENCE/VALIDATED benchmark for F7-6R2."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import re
import statistics
import subprocess
import sys
import time


DETAIL = re.compile(r"^DUALJ_PERF_DETAIL ([a-z0-9_]+)=([0-9]+)$")


def invoke(binary: Path, workload: Path, mode: str, detail: bool) -> dict:
    env = os.environ.copy()
    if mode == "default":
        env.pop("DUALJ_FLOW_VALIDATION", None)
    else:
        env["DUALJ_FLOW_VALIDATION"] = mode
    env.pop("DUALJ_FLOW_VALIDATION_FORCE_UNKNOWN", None)
    env.pop("DUALJ_QV006_RESEARCH", None)
    if detail:
        env["DUALJ_PERF_DETAIL"] = "1"
    else:
        env.pop("DUALJ_PERF_DETAIL", None)
    start = time.perf_counter_ns()
    completed = subprocess.run(
        [str(binary), "check", str(workload)], env=env,
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
    )
    elapsed = time.perf_counter_ns() - start
    counters: dict[str, int] = {}
    if detail:
        for line in completed.stderr.decode(errors="replace").splitlines():
            match = DETAIL.match(line)
            if match:
                counters[match.group(1)] = int(match.group(2))
    return {
        "wall_ns": elapsed,
        "exit": completed.returncode,
        "stdout_sha256": __import__("hashlib").sha256(completed.stdout).hexdigest(),
        "stderr_sha256": __import__("hashlib").sha256(completed.stderr).hexdigest(),
        "counters": counters,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--dualj", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--warmup", type=int, default=1)
    parser.add_argument("--repeat", type=int, default=3)
    parser.add_argument("--candidate-mode", choices=("validated", "default"),
                        default="validated")
    parser.add_argument("workloads", nargs="+", help="label=path")
    args = parser.parse_args()
    parsed = []
    for item in args.workloads:
        label, separator, raw_path = item.partition("=")
        if not separator:
            parser.error(f"workload must be label=path: {item}")
        path = Path(raw_path)
        if not path.is_file():
            parser.error(f"workload not found: {path}")
        parsed.append((label, path))

    results: dict[str, object] = {}
    failed = False
    modes = ("reference", args.candidate_mode)
    for label, path in parsed:
        for _ in range(args.warmup):
            for mode in modes:
                invoke(args.dualj, path, mode, False)
        samples = {mode: [] for mode in modes}
        semantic = None
        for iteration in range(args.repeat):
            order = modes if iteration % 2 == 0 else tuple(reversed(modes))
            for mode in order:
                run = invoke(args.dualj, path, mode, False)
                samples[mode].append(run["wall_ns"])
                signature = (run["exit"], run["stdout_sha256"], run["stderr_sha256"])
                if semantic is None:
                    semantic = signature
                elif signature != semantic:
                    failed = True
        detail = {mode: invoke(args.dualj, path, mode, True)["counters"]
                  for mode in modes}
        record = {
            "path": str(path),
            "samples_ns": samples,
            "median_ns": {mode: int(statistics.median(samples[mode]))
                          for mode in modes},
            "mean_ns": {mode: int(statistics.mean(samples[mode]))
                        for mode in modes},
            "min_ns": {mode: min(samples[mode]) for mode in modes},
            "max_ns": {mode: max(samples[mode]) for mode in modes},
            "detail": detail,
            "output_equivalent": not failed,
        }
        results[label] = record
        print(f"{label}: reference={record['median_ns']['reference']/1e6:.3f} ms "
              f"{args.candidate_mode}="
              f"{record['median_ns'][args.candidate_mode]/1e6:.3f} ms",
              file=sys.stderr)

    payload = {
        "schema": ("dualj-f7-6r3-qv006-default-ab-v1"
                   if args.candidate_mode == "default"
                   else "dualj-f7-6r2-qv006-ab-v1"),
        "warmup": args.warmup,
        "repeat": args.repeat,
        "candidate_mode": args.candidate_mode,
        "results": results,
    }
    args.output.write_text(json.dumps(payload, indent=2) + "\n",
                           encoding="utf-8")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
