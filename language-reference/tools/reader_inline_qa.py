#!/usr/bin/env python3
"""Offline Reader renderer and generated-snapshot regression checks."""

import json
import os
import sys
from build_content import NAV, Renderer

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)
DOCS = os.path.join(ROOT, "source", "docs")

CASES = [
    (
        "Applies to: **DualJ 0.0.3**",
        'Applies to: <strong>DualJ 0.0.3</strong>',
    ),
    (
        "The semantics of `.duj` source.",
        'The semantics of <code>.duj</code> source.',
    ),
    (
        "See [Status and Scope](foundations/status-and-scope.md).",
        'See <a href="#doc=language-reference/foundations/status-and-scope.md" '
        'data-reader-link="1">Status and Scope</a>.',
    ),
    (
        "[Parameters and `consuming`](functions/parameters-and-consuming.md)",
        '<a href="#doc=language-reference/functions/parameters-and-consuming.md" '
        'data-reader-link="1">Parameters and <code>consuming</code></a>',
    ),
    (
        "literal <tag> & data",
        "literal &lt;tag&gt; &amp; data",
    ),
]


def main():
    renderer = Renderer("language-reference/README.md")
    failures = 0
    for source, expected in CASES:
        actual = renderer.inline(source)
        if actual != expected:
            failures += 1
            print("FAIL source:", source)
            print(" expected:", expected)
            print(" actual:  ", actual)

    sources = []
    for base, dirs, files in os.walk(DOCS):
        dirs.sort()
        for name in sorted(files):
            if name.endswith(".md"):
                sources.append(os.path.join(base, name))

    content_path = os.path.join(ROOT, "assets", "content.js")
    with open(content_path, encoding="utf-8") as handle:
        content = handle.read()
    prefix = "window.DLR_CONTENT = "
    if not content.startswith(prefix):
        failures += 1
        print("FAIL generated Reader blob wrapper")
        generated = {"docs": [], "nav": []}
    else:
        payload = content[len(prefix):].strip()
        if payload.endswith(";"):
            payload = payload[:-1]
        generated = json.loads(payload)

    def nav_count(entries):
        total = 0
        for entry in entries:
            total += len(entry.get("items", []))
            total += nav_count(entry.get("groups", []))
        return total

    def nav_items(entries):
        items = []
        for entry in entries:
            items.extend(entry.get("items", []))
            items.extend(nav_items(entry.get("groups", [])))
        return items

    # TD-06 closure: the ONE authoritative page count is the source
    # navigation manifest (NAV in build_content.py). No literal count lives
    # in this checker; adding a page means adding its source file and its
    # NAV entry, and every generated/derived artifact is compared against
    # that authority here.
    authority = nav_items(NAV)
    source_ids = [
        os.path.relpath(path, DOCS).replace(os.sep, "/") for path in sources
    ]

    checks = [
        (len(authority) == len(set(authority)),
         "navigation authority lists a page more than once"),
        (set(source_ids) == set(authority),
         "source pages on disk differ from the navigation authority"),
        (len(generated.get("docs", [])) == len(authority),
         "generated page count differs from navigation authority"),
        ({doc.get("id") for doc in generated.get("docs", [])} ==
         set(authority),
         "generated page set differs from navigation authority"),
        (nav_count(generated.get("nav", [])) == len(authority),
         "generated navigation count differs from navigation authority"),
        ('result-handling-statement := &quot;handle&quot;' in content,
         "generated grammar lacks handle statement"),
        ('<code>result</code> is not a keyword' in content,
         "generated Reader lacks ordinary-result identifier rule"),
        ('result-handling-statement := &quot;result&quot;' not in content,
         "generated Reader retains legacy result handler grammar"),
    ]
    for ok, message in checks:
        if not ok:
            failures += 1
            print("FAIL", message)

    manifest = json.load(open(os.path.join(ROOT, "READER_BUILD_MANIFEST.json"),
                              encoding="utf-8"))
    if manifest.get("pages") != len(authority) or \
            manifest.get("navigation_entries") != len(authority):
        failures += 1
        print("FAIL Reader manifest count differs from navigation authority")

    print(f"READER_QA inline_cases={len(CASES)} pages={len(authority)} "
          f"nav={nav_count(generated.get('nav', []))} failures={failures}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
