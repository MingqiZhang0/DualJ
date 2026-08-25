#!/usr/bin/env python3
"""Reproducible DualJ CLI benchmark runner (F7-0).

Runs ``dualj check|run`` sequentially against given workloads and records
wall/user/system time, max RSS, and exit status into a machine-readable
JSON or CSV artifact. Timed-out runs are encoded as right-censored
(``timed_out: true`` with ``wall_s: null``); a timeout is never reported
as an exact runtime.

The runner never modifies workload files: it only reads them (to record
source bytes/lines) and executes the provided binary against them.

Only Python standard library and GNU ``time``/``timeout`` are required;
both are already used by the repository's existing benchmark scripts.

Usage:
    tools/dualj_bench.py --binary <dualj> --mode check \
        --timeout 120 --warmup 1 --repeat 3 --out results.json \
        workload1.duj workload2.duj ...
"""

from __future__ import annotations

import argparse
import csv
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

# GNU time -f FORMAT: wall, user, system, max RSS (KiB), exit status.
TIME_FORMAT = "%e|%U|%S|%M|%x"
TIMEOUT_EXIT = 124


def run_one(binary: str, mode: str, workload: Path, timeout_s: int) -> dict:
    """Run one bounded measurement; never raises on workload failure."""
    if shutil.which("time") is None:
        sys.exit("error: GNU time not found on PATH")
    workload_bytes = workload.stat().st_size
    workload_lines = sum(1 for _ in workload.open("r", encoding="utf-8"))
    result = {
        "workload": str(workload),
        "source_bytes": workload_bytes,
        "source_lines": workload_lines,
        "exit_code": None,
        "timed_out": False,
        "wall_s": None,
        "user_s": None,
        "sys_s": None,
        "max_rss_kb": None,
        "timeout_s": timeout_s,
    }
    with tempfile.TemporaryDirectory(prefix="dualj-bench-") as tmp:
        time_file = Path(tmp) / "time.txt"
        cmd = [
            "/usr/bin/time", "-o", str(time_file), "-f", TIME_FORMAT,
            "timeout", str(timeout_s),
            binary, mode, str(workload),
        ]
        proc = subprocess.run(
            cmd,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        result["exit_code"] = proc.returncode
        if proc.returncode == TIMEOUT_EXIT:
            result["timed_out"] = True
        try:
            wall, user, sys_, rss, exit_field = (
                time_file.read_text(encoding="utf-8").strip().split("|"))
            if result["exit_code"] is None:
                result["exit_code"] = int(exit_field)
            result["wall_s"] = float(wall)
            result["user_s"] = float(user)
            result["sys_s"] = float(sys_)
            result["max_rss_kb"] = int(rss)
        except (OSError, ValueError):
            # /usr/bin/time could not report; keep fields null but the
            # run is still recorded with its exit code.
            pass
    return result


def emit_json(path: Path, payload: dict) -> None:
    path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")


def emit_csv(path: Path, rows: list[dict]) -> None:
    if not rows:
        return
    fields = [
        "workload", "source_bytes", "source_lines", "run", "warmup",
        "exit_code", "timed_out", "wall_s", "user_s", "sys_s",
        "max_rss_kb", "timeout_s",
    ]
    with path.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=fields, extrasaction="ignore")
        writer.writeheader()
        for row in rows:
            writer.writerow(row)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(
        description="Sequential DualJ CLI benchmark runner (F7-0).")
    parser.add_argument("--binary", required=True,
                        help="path to the dualj executable")
    parser.add_argument("--mode", choices=["check", "run"], default="check",
                        help="dualj subcommand (default: check)")
    parser.add_argument("--timeout", type=int, default=300,
                        help="per-run timeout in seconds (default: 300)")
    parser.add_argument("--warmup", type=int, default=0,
                        help="warmup repetitions per workload (default: 0)")
    parser.add_argument("--repeat", type=int, default=1,
                        help="measured repetitions per workload (default: 1)")
    parser.add_argument("--out", required=True,
                        help="output path (.json or .csv)")
    parser.add_argument("workloads", nargs="+", metavar="WORKLOAD",
                        help=".duj workload files")
    args = parser.parse_args(argv)

    if not Path(args.binary).is_file():
        parser.error(f"binary not found: {args.binary}")
    for workload in args.workloads:
        if not Path(workload).is_file():
            parser.error(f"workload not found: {workload}")

    runs = 0
    total_warmup = len(args.workloads) * args.warmup
    total_measured = len(args.workloads) * args.repeat
    records: list[dict] = []
    for workload in args.workloads:
        for warmup_index in range(args.warmup):
            runs += 1
            print(f"[{runs}/{total_warmup + total_measured}] "
                  f"warmup {workload} ({warmup_index + 1}/{args.warmup})",
                  file=sys.stderr)
            run_one(args.binary, args.mode, Path(workload), args.timeout)
        for repeat_index in range(args.repeat):
            runs += 1
            record = run_one(args.binary, args.mode, Path(workload),
                             args.timeout)
            record["run"] = repeat_index + 1
            record["warmup"] = False
            records.append(record)
            timing = ("timeout" if record["timed_out"]
                      else f"{record['wall_s']:.2f}s")
            print(f"[{runs}/{total_warmup + total_measured}] "
                  f"{workload} ({repeat_index + 1}/{args.repeat}): {timing}",
                  file=sys.stderr)

    payload = {
        "schema": "dualj-bench-v1",
        "binary": os.path.abspath(args.binary),
        "mode": args.mode,
        "timeout_s": args.timeout,
        "warmup_per_workload": args.warmup,
        "repeat_per_workload": args.repeat,
        "records": records,
    }
    out_path = Path(args.out)
    if out_path.suffix == ".csv":
        emit_csv(out_path, records)
    else:
        emit_json(out_path, payload)
    print(f"wrote {out_path} ({len(records)} measured runs)", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
