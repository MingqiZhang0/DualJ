#!/usr/bin/env python3
# DualJ DLR Reader content generator (v0.2 snapshot format).
#
# Markdown = authority/source under source/docs; this script only
# regenerates the Reader's display/index blob assets/content.js from
# that source. It implements the EXACT v0.2 snapshot rendering
# contract (headings + ids, GFM-ish tables with alignment styles,
# fenced code blocks with copy toolbar, unordered/ordered lists,
# inline code/bold/links rewritten to reader routes, searchText and
# nav projection). The Reader architecture (index.html + app.js) is
# unchanged.

import html as htmlmod
import json
import os
import re
import sys

from grammar_contract_qa import check_contract

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOCS = os.path.join(ROOT, "source", "docs")
OUT = os.path.join(ROOT, "assets", "content.js")

NAV = [
    {"title": "Overview", "items": ["README.md"]},
    {
        "title": "Language Reference",
        "items": ["language-reference/README.md"],
        "groups": [
            {"title": "Foundations", "items": [
                "language-reference/foundations/README.md",
                "language-reference/foundations/status-and-scope.md",
                "language-reference/foundations/notation.md",
                "language-reference/foundations/lexical-structure.md"]},
            {"title": "Types", "items": [
                "language-reference/types/README.md",
                "language-reference/types/literals.md",
                "language-reference/types/builtin-types.md",
                "language-reference/types/exact-classification.md",
                "language-reference/types/string.md",
                "language-reference/types/structs.md"]},
            {"title": "Values", "items": [
                "language-reference/values/README.md",
                "language-reference/values/names-and-scopes.md",
                "language-reference/values/bindings-and-assignment.md",
                "language-reference/values/ownership-and-lifetime.md",
                "language-reference/values/typestate-observation.md"]},
            {"title": "Expressions", "items": [
                "language-reference/expressions/README.md",
                "language-reference/expressions/expressions.md",
                "language-reference/expressions/operators.md",
                "language-reference/expressions/quantity-symbols.md"]},
            {"title": "Functions", "items": [
                "language-reference/functions/README.md",
                "language-reference/functions/functions-and-calls.md",
                "language-reference/functions/result-alternatives.md",
                "language-reference/functions/parameters-and-consuming.md"]},
            {"title": "Statements", "items": [
                "language-reference/statements/README.md",
                "language-reference/statements/conditional-statements.md",
                "language-reference/statements/iteration-statements.md",
                "language-reference/statements/return-statements.md",
                "language-reference/statements/discard-statements.md"]},
            {"title": "Appendices", "items": [
                "language-reference/appendices/syntax-index.md",
                "language-reference/appendices/grammar-summary.md",
                "language-reference/appendices/reserved-and-deferred-syntax.md",
                "language-reference/appendices/glossary.md"]},
        ],
    },
    {"title": "Standard Environment", "items": [
        "standard-environment/README.md",
        "standard-environment/output.md"]},
    {"title": "Tool Reference", "items": [
        "tool-reference/README.md",
        "tool-reference/dualj-cli.md"]},
]


def slug(text):
    value = re.sub(r"[`*_]", "", text)
    value = re.sub(r"[^\w\s-]", "", value, flags=re.UNICODE)
    value = value.lower().strip()
    return re.sub(r"[\s-]+", "-", value)


class Renderer:
    def __init__(self, doc_id):
        self.doc_id = doc_id
        self.headings = []
        self.search_parts = []

    def inline(self, text):
        # Render the small inline-Markdown subset supported by the Reader
        # without ever re-escaping generated HTML.  Source text is escaped
        # at the point where it becomes literal text; generated tags are
        # emitted only by this parser.
        out = []
        i = 0
        length = len(text)

        while i < length:
            # Inline code has the highest priority.  Markdown inside a code
            # span is literal.
            if text[i] == "`":
                end = text.find("`", i + 1)
                if end != -1:
                    out.append("<code>" + htmlmod.escape(text[i + 1:end]) +
                               "</code>")
                    i = end + 1
                    continue

            # Strong emphasis.  The contents may themselves contain the
            # supported inline constructs.
            if text.startswith("**", i):
                end = text.find("**", i + 2)
                if end != -1:
                    out.append("<strong>" +
                               self.inline(text[i + 2:end]) +
                               "</strong>")
                    i = end + 2
                    continue

            # Markdown links.  Link labels use the same inline renderer so
            # forms such as [Parameters and `consuming`](...) work.
            if text[i] == "[":
                label_end = text.find("](", i + 1)
                if label_end != -1:
                    target_end = text.find(")", label_end + 2)
                    if target_end != -1:
                        label = text[i + 1:label_end]
                        target = text[label_end + 2:target_end]
                        rendered_label = self.inline(label)

                        if target.startswith("#"):
                            href = ("#doc=" + self.doc_id + "&anchor=" +
                                    target[1:])
                            out.append(
                                '<a href="' + htmlmod.escape(href, quote=True) +
                                '" data-reader-link="1">' + rendered_label +
                                "</a>")
                        elif target.startswith(("http://", "https://")):
                            out.append(
                                '<a href="' +
                                htmlmod.escape(target, quote=True) + '">' +
                                rendered_label + "</a>")
                        else:
                            anchor = ""
                            if "#" in target:
                                target, anchor = target.split("#", 1)
                            base = os.path.dirname(self.doc_id)
                            resolved = os.path.normpath(
                                os.path.join(base, target))
                            href = "#doc=" + resolved.replace(os.sep, "/")
                            if anchor:
                                href += "&anchor=" + anchor
                            out.append(
                                '<a href="' +
                                htmlmod.escape(href, quote=True) +
                                '" data-reader-link="1">' + rendered_label +
                                "</a>")

                        i = target_end + 1
                        continue

            # Emit ordinary source text as one escaped chunk.  Stop before
            # the next token opener so the cases above can handle it.
            next_positions = [p for p in (
                text.find("`", i + 1),
                text.find("**", i + 1),
                text.find("[", i + 1),
            ) if p != -1]
            end = min(next_positions) if next_positions else length
            if end <= i:
                end = i + 1
            out.append(htmlmod.escape(text[i:end]))
            i = end

        return "".join(out)

    def plain(self, text):
        # Plain-text projection for searchText: strip markup, keep
        # link labels.
        text = re.sub(r"`([^`]+)`", r"\1", text)
        text = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", text)
        text = re.sub(r"\*\*([^*]+)\*\*", r"\1", text)
        return text

    def paragraph(self, lines):
        text = " ".join(lines)
        self.search_parts.append(self.plain(text))
        return "<p>" + self.inline(text) + "</p>"

    def heading(self, level, text):
        ident = slug(text)
        self.headings.append({"level": level, "text": text, "id": ident})

        self.search_parts.append(self.plain(text))
        return ("<h%d id=\"%s\">" % (level, ident) + self.inline(text) +
                "</h%d>" % level)

    def table(self, lines):
        def split_row(line):
            return [cell.strip() for cell in line.strip().strip("|").split("|")]
        header = split_row(lines[0])
        aligns = []
        for marker in split_row(lines[1]):
            if marker.startswith(":") and marker.endswith(":"):
                aligns.append("center")
            elif marker.startswith(":"):
                aligns.append("left")
            elif marker.endswith(":"):
                aligns.append("right")
            else:
                aligns.append("")

        def cell_style(index):
            if index < len(aligns) and aligns[index]:
                return ' style="text-align:%s"' % aligns[index]
            return ""

        def render_cells(cells, tag):
            out = []
            for i, cell in enumerate(cells):
                self.search_parts.append(self.plain(cell))
                out.append("  <" + tag + cell_style(i) + ">" +
                           self.inline(cell) + "</" + tag + ">")
            return "\n".join(out)

        rows = [render_cells(header, "th")]
        for line in lines[2:]:
            rows.append(render_cells(split_row(line), "td"))
        return ("<table>\n<thead>\n<tr>\n" + rows[0] +
                "\n</tr>\n</thead>\n<tbody>\n" +
                "\n".join("<tr>\n" + row + "\n</tr>" for row in rows[1:]) +
                "\n</tbody>\n</table>")

    def fence(self, lang, lines):
        code = htmlmod.escape("\n".join(lines))
        return ('<div class="code-block" data-lang="' + lang + '">' +
                '<div class="code-toolbar"><span>' + lang +
                "</span><button type=\"button\" class=\"copy-code\">Copy</button>"
                "</div><pre><code class=\"language-" + lang + "\">" + code +
                "</code></pre></div>")

    def list_block(self, lines, ordered):
        tag = "ol" if ordered else "ul"
        items = []
        for line in lines:
            if ordered:
                content = re.sub(r"^\d+\.\s+", "", line)
            else:
                content = re.sub(r"^-\s+", "", line)
            self.search_parts.append(self.plain(content))
            items.append("<li>" + self.inline(content) + "</li>")
        return "<%s>\n%s\n</%s>" % (tag, "\n".join(items), tag)

    def render(self, body):
        lines = body.split("\n")

        blocks = []
        current = []
        in_fence = False
        fence_lang = ""
        for line in lines:
            if in_fence:
                if line.startswith("```"):
                    blocks.append(("fence", fence_lang, current))
                    current = []
                    in_fence = False
                else:
                    current.append(line)
                continue
            if line.startswith("```"):
                if current:
                    blocks.append(("text", current))
                    current = []
                fence_lang = line[3:].strip() or "text"
                in_fence = True
                continue
            if line.strip() == "":
                if current:
                    blocks.append(("text", current))
                    current = []
                continue
            current.append(line)
        if current:
            blocks.append(("text", current))

        html = []
        for block in blocks:
            if block[0] == "fence":
                html.append(self.fence(block[1], block[2]))
                continue
            group = block[1]
            if all(l.startswith("|") for l in group) and len(group) >= 2 and \
                    all(re.match(r"^\|?\s*:?-{3,}:?\s*(\|\s*:?-{3,}:?\s*)*\|?$",
                                 l) for l in [group[1]]):
                html.append(self.table(group))
                continue
            if len(group) == 1:
                line = group[0]
                m = re.match(r"^(#{1,4})\s+(.*)$", line)
                if m:
                    html.append(self.heading(len(m.group(1)), m.group(2)))
                    continue
                if line.startswith("- "):
                    html.append(self.list_block(group, False))
                    continue
                if re.match(r"^\d+\.\s", line):
                    html.append(self.list_block(group, True))
                    continue
                html.append(self.paragraph(group))
                continue
            if group[0].startswith("- "):
                html.append(self.list_block(group, False))
                continue
            if re.match(r"^\d+\.\s", group[0]):
                html.append(self.list_block(group, True))
                continue
            html.append(self.paragraph(group))
        return "\n".join(html)


def parse_document(path, doc_id):
    with open(path, encoding="utf-8") as handle:
        raw = handle.read()
    meta = {}
    body = raw
    if raw.startswith("---"):
        parts = raw.split("---", 2)
        if len(parts) >= 3:
            body = parts[2].lstrip("\n")

            for line in parts[1].strip().split("\n"):
                if ":" not in line:
                    continue
                key, value = line.split(":", 1)
                key = key.strip()
                value = value.strip()
                if key == "surface_ids":
                    value = value.strip("[]")

                    ids = [part.strip().strip('\"\'') for part in value.split(",")]
                    meta[key] = ids
                else:
                    meta[key] = value.strip('\"\'')
    renderer = Renderer(doc_id)
    rendered = renderer.render(body)
    return {
        "id": doc_id,
        "title": meta.get("title", doc_id),
        "meta": meta,
        "headings": renderer.headings,
        "html": rendered,
        "searchText": " ".join(renderer.search_parts),
        "sourcePath": "source/docs/" + doc_id,
    }


def main():
    grammar_path, contracts, failures = check_contract(DOCS)
    print("GRAMMAR_CONTRACT_SOURCE=%s" % os.path.realpath(grammar_path))
    print("GRAMMAR_CONTRACT_QA contracts=%d failures=%d" %
          (contracts, len(failures)))
    if failures:
        for failure in failures:
            print("FAIL:", failure)
        return 1

    ids = ["README.md", "language-reference/README.md"]
    rest = []
    for base in ("language-reference", "standard-environment",
                 "tool-reference"):
        for root, dirs, files in os.walk(os.path.join(DOCS, base)):
            dirs.sort()
            for name in sorted(files):
                if not name.endswith(".md"):
                    continue
                rel = os.path.relpath(os.path.join(root, name), DOCS)
                rel_id = rel.replace(os.sep, "/")
                if rel_id in ids:
                    continue
                rest.append(rel_id)
    ids.extend(sorted(rest))
    docs = []
    for doc_id in ids:
        docs.append(parse_document(os.path.join(DOCS, doc_id), doc_id))
    data = {
        "version": "0.0.3",
        "defaultDoc": "language-reference/README.md",
        "docs": docs,
        "nav": NAV,
    }
    blob = "window.DLR_CONTENT = " + json.dumps(data, ensure_ascii=False)
    with open(OUT, "w", encoding="utf-8") as handle:
        handle.write(blob)
    print("generated %s with %d docs" % (OUT, len(docs)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
