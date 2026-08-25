# DualJ DLR Reader v0.2

A zero-install, offline reader for the frozen DualJ 0.0.2 documentation snapshot.

## Open it

Double-click `index.html` in a graphical file manager, or run:

```bash
xdg-open index.html
```

No local server, Node.js, Electron, account, database, or network connection is required.

## Features

- Frozen DLR-1 navigation hierarchy in a left tree.
- Rendered Markdown with tables and DualJ code blocks.
- Full-text page/heading search (`Ctrl+K`).
- Right-side “On this page” table of contents on wide screens.
- Syntax Index / Glossary / Limitations are normal navigable reference pages.
- The 0.0.2 snapshot includes Function Result Alternatives (`A ? E!`), `try`, exhaustive `handle` statements, result-aware `discard`, direct forwarding, the EO-0 deterministic sequencing rules, persistent exact-classification bindings (`Rational ? Irrational x`), and typestate observation with flow narrowing (`x.type()`, `x.istype(...)`).
- Internal Markdown links resolve inside the reader.
- Dark/light appearance persisted locally.
- Copy button on code blocks.
- Original Markdown snapshot retained under `source/docs/`.
- Tool Reference includes installation, `create`, strict top-level informational arguments, `--where`, the bare-invocation welcome, terse unknown-command diagnostics, `etu=<unit>`, `-log`, exit codes 10 and 11, and diagnostic-hygiene rules.

## Authority model

`source/docs/` is the documentation source snapshot. `assets/content.js` is generated display/index data only. The Reader does not contain an independent language-rule database and must not be treated as semantic authority.

## Rebuild note

This package is a prebuilt v0.2 snapshot and can be used without Python. After editing the canonical Markdown under `source/docs/`, regenerate the display blob with:

```bash
python3 tools/build_content.py
```

The generator implements the exact v0.2 snapshot rendering contract (headings/ids, tables, code blocks, links, search text, navigation) from the Markdown authority; it never edits `index.html` or `assets/app.js`, and it must not be treated as semantic authority.
