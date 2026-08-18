#!/usr/bin/env python3
"""Stale surface-syntax QA (TD-09 closure).

DualJ 0.0.1 removed the pre-0.0.1 colon-typed declaration spelling
(``name : Type``) and the ``result``-era handler spelling (``handle`` is
the 0.0.1 keyword; ``result`` is an ordinary identifier). Historical
research documents legitimately keep examples of those eras, but they
must carry an explicit archival marker so no reader mistakes them for
current executable authority.

Rules enforced here:

* CURRENT-FACING files (README.md, language-reference/, examples/,
  test/, unittests/) must contain zero stale surface syntax. Markdown
  files are scanned inside ```duj fences only; ``.duj`` files are
  scanned line by line. Intentional negative fixtures live in
  CURRENT_FACING_ALLOWLIST with a reason.
* HISTORICAL documents (docs/) may contain stale examples, but any file
  matching a stale pattern must carry the archival marker token
  ``Historical Syntax Epoch`` (the banner records the syntax epoch).
"""

import os
import re
import sys

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)

MARKER = "Historical Syntax Epoch"

# A pre-0.0.1 colon-typed declaration / parameter / field spelling, e.g.
# ``x : Int64``, ``function f(x : Int64) -> Int64``, ``consuming s : String``.
COLON_DECL = re.compile(
    r"\b[A-Za-z_][A-Za-z0-9_]*\s*:\s*"
    r"(?:Int64|Float64|Bool|String|Unit|Vector[A-Za-z0-9]*)\b")
# A ``result``-era handler invocation statement, e.g. ``result compute(x)``.
RESULT_HANDLER = re.compile(r"^\s*result\s+[A-Za-z_][A-Za-z0-9_]*\s*\(")

# Intentional negative fixtures pinned by their own lit tests.
CURRENT_FACING_ALLOWLIST = {
    # Negative fixture: proves the colon spelling is rejected (exit 4).
    "test/DualJ/Inputs/type_first_old_syntax.duj",
    # Negative fixture: proves the result-era handler spelling is rejected.
    "test/DualJ/Inputs/old-result-handler-invalid.duj",
}

CURRENT_FACING_FILE_GLOBS = (".duj",)
CURRENT_FACING_MD_ROOTS = ["README.md", "language-reference"]
CURRENT_FACING_CODE_ROOTS = ["examples", "test", "unittests"]
HISTORICAL_ROOTS = ["docs"]


def _stale_lines(lines):
    return [line for line in lines
            if COLON_DECL.search(line) or RESULT_HANDLER.search(line)]


def _duj_fences(lines):
    """Yield only the lines inside ```duj fenced blocks."""
    in_fence = False
    for line in lines:
        if line.startswith("```"):
            if in_fence:
                in_fence = False
            elif line[3:].strip() == "duj":
                in_fence = True
            continue
        if in_fence:
            yield line


def _iter_files(root, suffixes):
    for base, dirs, files in os.walk(os.path.join(ROOT, root)):
        dirs.sort()
        for name in sorted(files):
            if name.endswith(suffixes):
                yield os.path.join(base, name)


def main():
    failures = 0
    current_scanned = 0
    historical_marked = 0

    # Current-facing .duj sources: full line scan.
    for root in CURRENT_FACING_CODE_ROOTS:
        for path in _iter_files(root, CURRENT_FACING_FILE_GLOBS):
            rel = os.path.relpath(path, ROOT).replace(os.sep, "/")
            # errors="replace": intentional negative fixtures may carry
            # invalid UTF-8 (e.g. string_bad_utf8.duj); stale ASCII patterns
            # still match, and mojibake never produces a false positive.
            with open(path, encoding="utf-8", errors="replace") as handle:
                lines = handle.read().splitlines()
            current_scanned += 1
            if rel in CURRENT_FACING_ALLOWLIST:
                continue
            stale = _stale_lines(lines)
            if stale:
                failures += 1
                print("FAIL current-facing stale surface syntax: %s (%d)"
                      % (rel, len(stale)))

    # Current-facing markdown: ```duj fences only.
    for root in CURRENT_FACING_MD_ROOTS:
        full = os.path.join(ROOT, root)
        if os.path.isfile(full):
            candidates = [full]
        else:
            candidates = _iter_files(root, (".md",))
        for path in candidates:
            rel = os.path.relpath(path, ROOT).replace(os.sep, "/")
            with open(path, encoding="utf-8", errors="replace") as handle:
                lines = handle.read().splitlines()
            current_scanned += 1
            stale = _stale_lines(_duj_fences(lines))
            if stale:
                failures += 1
                print("FAIL current-facing stale ```duj example: %s (%d)"
                      % (rel, len(stale)))

    # Historical documents: stale content requires the archival marker.
    for root in HISTORICAL_ROOTS:
        for path in _iter_files(root, (".md",)):
            rel = os.path.relpath(path, ROOT).replace(os.sep, "/")
            with open(path, encoding="utf-8", errors="replace") as handle:
                text = handle.read()
            lines = text.splitlines()
            in_code = False
            code_lines = []
            for line in lines:
                if line.startswith("```"):
                    in_code = not in_code
                    continue
                if in_code:
                    code_lines.append(line)
            if not _stale_lines(code_lines):
                continue
            if MARKER in text:
                historical_marked += 1
            else:
                failures += 1
                print("FAIL historical document lacks '%s' marker: %s"
                      % (MARKER, rel))

    print("STALE_SYNTAX_QA current_scanned=%d historical_marked=%d failures=%d"
          % (current_scanned, historical_marked, failures))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
