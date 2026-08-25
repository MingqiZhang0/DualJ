#!/usr/bin/env python3
"""DualJ linear-search candidate discovery (F7 audit, READ-ONLY).

Scans first-party source directories for CANDIDATES of linear-search /
repeated-scan algorithms. This tool only DISCOVERS; every candidate must
be manually inspected and confirmed before entering the census. It never
modifies any file.

Categories reported:
  1. standard algorithms: std::find / find_if / ranges::find / any_of /
     all_of / none_of over runtime-sized collections;
  2. lookup-shaped definitions: find* / lookup* / locate* / resolve* /
     contains* / has* / indexOf* / *ById / *ByName;
  3. hand-written loops whose bodies compare against a key and then
     return or break (heuristic, may include ordinary traversal);
  4. loops iterating common semantic collections (bindings,
     declarations, callables, functions, fields, scopes, frames, values,
     cleanup, provenance, contracts, alternatives, points, diagnostics,
     candidates, dependencies, obligations, retentions, records, entries,
     pages, roots).

Usage:
    tools/dualj_linear_search_audit.py [--root PATH] [--out FILE]
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

SOURCE_ROOTS = ("include/DualJ", "lib/DualJ", "tools",
                "standalone-opt", "standalone-translate", "standalone-plugin")

ALGO_PATTERN = re.compile(
    r"\b(std::(find|find_if|find_if_not|any_of|all_of|none_of|"
    r"lower_bound|upper_bound|binary_search|equal_range)|"
    r"llvm::(find|find_if|any_of|all_of|none_of)|"
    r"ranges::(find|find_if|any_of|all_of|none_of))\b")

LOOKUP_NAME_PATTERN = re.compile(
    r"\b\w*\s*(?:find|lookup|locate|resolve|contains|has|indexOf)\w*\s*"
    r"\(|(?:find|lookup|locate|resolve|indexOf)\w*(?:ById|ByName)\w*\s*\(")

COLLECTION_LOOP_PATTERN = re.compile(
    r"for\s*\([^)]*(?:bindings|declarations|callables|functions|fields|"
    r"scopes|frames|values|cleanup|provenance|contracts|alternatives|"
    r"points|diagnostics|candidates|dependencies|obligations|retentions|"
    r"records|entries|pages|roots|segments|clauses|normals|exits|"
    r"callEffects|aggregateGraph|aggregateChildCleanup)[^)]*\)")

KEY_RETURN_PATTERN = re.compile(
    r"^\s*(?:return\s+&?\*?\w+;|return\s+\w+;|break;|continue;)$")

CALL_PATTERN = re.compile(r"\b\w+(?:ById|ByName)\w*\s*\(")

IGNORE_PATHS = ("CMakeFiles", "build-", ".git")


def classify_loops(lines: list[str], start_index: int, file_label: str):
    """Heuristic: a for-loop whose nearby body compares and returns/breaks."""
    depth = 0
    for i in range(start_index, min(start_index + 40, len(lines))):
        line = lines[i]
        if not line.strip() or line.strip().startswith("//"):
            continue
        if "for" in line and "(" in line:
            depth += 1
            continue
        if line.lstrip().startswith("}"):
            depth -= 1
            if depth <= 0:
                break
            continue
        if depth > 0 and re.search(r"==\s*[\w.)]+|!=\s*nullptr", line):
            nxt = lines[i + 1] if i + 1 < len(lines) else ""
            if KEY_RETURN_PATTERN.match(nxt) or KEY_RETURN_PATTERN.match(line):
                return True
    return False


def scan(path: Path) -> list[dict]:
    results = []
    try:
        lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    except OSError:
        return results
    label = str(path)
    for i, line in enumerate(lines):
        if ALGO_PATTERN.search(line):
            results.append({"file": label, "line": i + 1, "kind": "std-algo",
                            "text": line.strip()[:120]})
        if LOOKUP_NAME_PATTERN.search(line) and "(" in line:
            # definition-shaped only (starts at indentation with return type)
            if re.match(r"^\s{0,8}(?:\[\[nodiscard\]\]\s*)?"
                        r"(?:inline\s+)?(?:static\s+)?(?:const\s+)?(?:auto|bool|"
                        r"void|int|std::\w+|semantics::\w+|Source\w+|"
                        r"const\s+\w+\s*\*?)\s*\w*$", line.split("(")[0]):
                results.append({"file": label, "line": i + 1,
                                "kind": "lookup-def",
                                "text": line.strip()[:120]})
        if CALL_PATTERN.search(line) and "(" in line and "=" not in line:
            results.append({"file": label, "line": i + 1, "kind": "byid-call",
                            "text": line.strip()[:120]})
        if line.lstrip().startswith("for") and COLLECTION_LOOP_PATTERN.search(line):
            if classify_loops(lines, i, label):
                results.append({"file": label, "line": i + 1,
                                "kind": "key-scan-loop",
                                "text": line.strip()[:120]})
    return results


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=Path("."))
    parser.add_argument("--out", type=Path)
    args = parser.parse_args(argv)
    files = []
    for root_name in SOURCE_ROOTS:
        root = args.root / root_name
        if not root.is_dir():
            continue
        files += sorted(root.rglob("*.h")) + sorted(root.rglob("*.cpp"))
    results = []
    for path in files:
        if any(part in IGNORE_PATHS for part in path.parts):
            continue
        results += scan(path)
    payload = {"root": str(args.root), "files_scanned": len(files),
               "candidates": results}
    text = json.dumps(payload, indent=1)
    if args.out:
        args.out.write_text(text, encoding="utf-8")
        print(f"wrote {args.out}: {len(files)} files, "
              f"{len(results)} candidates", file=sys.stderr)
    else:
        sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
