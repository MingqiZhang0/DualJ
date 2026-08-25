#!/usr/bin/env python3
# DualJ DLR example conformance sweep (0.0.1).
#
# Extracts every ```duj fenced block from language-reference/source/docs
# and runs an explicitly selected REAL dualj binary on each
# isolated example. Expected validity is declared per block via
# EXPECTATIONS (keyed by "<page-id>#<block-index>", 1-based); any block
# not listed is expected Valid. Reports binary identity and
# total / passed / failed. There is no implicit build-linux fallback.

import argparse
import hashlib
import os
import re
import subprocess
import sys
import tempfile

from grammar_contract_qa import check_contract

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOCS = os.path.join(ROOT, "source", "docs")

# "invalid" = expected check failure (exit 4); "valid" = expected exit 0;
# "fragment" = intentionally non-self-contained doc fragment (skipped).
# Keys are "<page-id>#<global 1-based duj-block index>"; adding or removing
# a fenced duj block on ANY page shifts the global indices of later pages.
EXPECTATIONS = {
    # Call fragments: the callable declarations live in the preceding blocks.
    "language-reference/functions/functions-and-calls.md#7": "fragment",
    "language-reference/functions/parameters-and-consuming.md#11": "fragment",
    # Construction fragment: the enclosing Pair declaration lives in the
    # preceding block of the same page.
    "language-reference/types/structs.md#33": "fragment",
}


def _sha256(path):
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--dualj", required=True,
        help="explicit dualj executable used for every conformance check")
    args = parser.parse_args(argv)

    dualj = os.path.realpath(args.dualj)
    if not os.path.isfile(dualj):
        parser.error("--dualj is not a regular file: %s" % dualj)
    if not os.access(dualj, os.X_OK):
        parser.error("--dualj is not executable: %s" % dualj)

    print("DUALJ_BINARY=%s" % dualj)
    print("DUALJ_SHA256=%s" % _sha256(dualj))

    grammar_path, grammar_contracts, grammar_failures = check_contract(DOCS)
    print("GRAMMAR_CONTRACT_SOURCE=%s" % os.path.realpath(grammar_path))
    print("GRAMMAR_CONTRACT_QA contracts=%d failures=%d" %
          (grammar_contracts, len(grammar_failures)))
    for failure in grammar_failures:
        print("GRAMMAR_CONTRACT_FAIL:", failure)
    if grammar_failures:
        return 1

    blocks = []
    for base, dirs, files in os.walk(DOCS):
        dirs.sort()
        for name in sorted(files):
            if not name.endswith(".md"):
                continue
            path = os.path.join(base, name)
            page = os.path.relpath(path, DOCS).replace(os.sep, "/")
            lines = open(path, encoding="utf-8").read().split("\n")
            in_fence = False
            fence_lang = None
            buf = []
            for idx, line in enumerate(lines):
                if in_fence:
                    if line.startswith("```"):
                        if fence_lang == "duj" and buf:
                            blocks.append((page, idx + 1, "\n".join(buf)))
                        buf = []
                        in_fence = False
                    else:
                        buf.append(line)
                    continue
                if line.startswith("```duj"):
                    in_fence = True
                    fence_lang = "duj"
                    continue
                if line.startswith("```"):
                    fence_lang = line[3:].strip()
                    in_fence = True
    print("duj blocks found:", len(blocks))
    passed = 0
    failed = 0
    skipped = 0
    executable = 0
    executed = 0
    execution_failed = 0
    failures = []
    with tempfile.TemporaryDirectory() as tmp:
        for index, (page, line, source) in enumerate(blocks, 1):
            key = "%s#%d" % (page, index)
            expectation = EXPECTATIONS.get(key, "valid")
            if expectation == "fragment":
                skipped += 1
                continue
            expect_valid = expectation == "valid"
            path = os.path.join(tmp, "case.duj")
            with open(path, "w", encoding="utf-8") as handle:
                handle.write(source + "\n")
            result = subprocess.run([dualj, "check", path],
                                    capture_output=True, text=True)
            ok = (result.returncode == 0) == expect_valid
            if ok:
                passed += 1
            else:
                failed += 1
                failures.append((key, line, expect_valid, result.returncode,
                                 result.stderr.strip()[:400]))
                continue
            if expect_valid and re.search(r"(?m)^function main\(", source):
                executable += 1
                run = subprocess.run([dualj, "run", path],
                                     capture_output=True, text=True)
                if run.returncode == 0:
                    executed += 1
                else:
                    execution_failed += 1
                    failures.append((key + " [run]", line, True,
                                     run.returncode,
                                     run.stderr.strip()[:400]))
    print("total:", len(blocks), "passed:", passed, "failed:", failed,
          "skipped-fragments:", skipped)
    print("executable:", executable, "run-passed:", executed,
          "run-failed:", execution_failed)
    for key, line, expect_valid, code, stderr in failures:
        print(("FAIL %s (markdown line %d, expected %s, got exit %d): %s" %
               (key, line, "valid" if expect_valid else "invalid", code,
                stderr.replace("\n", " | "))))
    return 1 if failed or execution_failed else 0


if __name__ == "__main__":
    sys.exit(main())
