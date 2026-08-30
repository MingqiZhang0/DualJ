#!/usr/bin/env python3
"""Generate deterministic F7-8R0 contract-result attribution controls.

The frame ladder separates frame size from loop count: every program has one
representative while loop and N persistent scalar bindings. It is compiler
research input only, not a language-conformance or numerical benchmark.
"""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path


def frame_program(size: int) -> str:
    lines = [
        "# PERFORMANCE_DIAGNOSTIC_ONLY: F7-8R0 contract-result frame ladder",
        "function main() -> Unit",
    ]
    for index in range(size):
        lines.append(f"    Float64 p{index} = {index}.0")
    lines.extend([
        "    Float64 total = 0.0",
        "    Int64 k = 0",
        "    while k < 3",
        "        total = total + 1.0",
        "        k = k + 1",
        "    end",
        "    total = total + p0",
        "end",
        "",
    ])
    return "\n".join(lines)


def sha256_text(text: str) -> str:
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--sizes", type=int, nargs="+",
                        default=(100, 200, 400, 800))
    args = parser.parse_args()
    if any(size < 1 for size in args.sizes):
        parser.error("sizes must be positive")

    args.output.mkdir(parents=True, exist_ok=True)
    manifest = {
        "schema": "dualj-f7-8r0-contract-result-frame-ladder-v1",
        "workloads": [],
    }
    for size in args.sizes:
        text = frame_program(size)
        path = args.output / f"contract_result_frame_n{size}.duj"
        path.write_text(text, encoding="utf-8")
        manifest["workloads"].append({
            "size": size,
            "path": str(path.resolve()),
            "sha256": sha256_text(text),
            "persistent_scalar_bindings": size + 2,
            "loop_count": 1,
            "branch_count": 0,
            "explicit_return_count": 0,
        })
    (args.output / "manifest.json").write_text(
        json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
