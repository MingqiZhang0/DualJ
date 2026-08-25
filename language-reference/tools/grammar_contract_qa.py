#!/usr/bin/env python3
"""Structural QA for frozen contracts expressed in canonical text grammars.

This checker parses productions from the Grammar Summary's ``text`` fence.  It
deliberately validates grammar structure rather than searching for one expected
line, so formatting changes cannot silently turn a required function result
annotation back into an optional group.
"""

import argparse
import os
import re
import sys


TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)
DEFAULT_DOCS = os.path.join(ROOT, "source", "docs")
GRAMMAR_RELATIVE_PATH = os.path.join(
    "language-reference", "appendices", "grammar-summary.md")
LEXICAL_RELATIVE_PATH = os.path.join(
    "language-reference", "foundations", "lexical-structure.md")
CANONICAL_KEYWORDS = [
    "function", "end", "if", "else", "elseif", "return", "discard",
    "handle", "case", "try", "for", "in", "while", "break", "continue",
    "true", "false", "struct",
]


def _text_fences(markdown):
    fences = []
    current = []
    in_text = False
    for line in markdown.splitlines():
        if line.startswith("```"):
            if in_text:
                fences.append("\n".join(current))
                current = []
                in_text = False
            elif line[3:].strip() == "text":
                in_text = True
            continue
        if in_text:
            current.append(line)
    return fences


def _productions(fences):
    result = {}
    duplicates = []
    current = None
    for fence in fences:
        for line in fence.splitlines():
            match = re.match(r"^([a-z][a-z0-9-]*)\s*:=\s*(.*)$", line)
            if match:
                name = match.group(1)
                if name in result:
                    duplicates.append(name)
                    # A duplicate definition is invalid.  Do not attach its
                    # continuation lines to the first definition or silently
                    # let it replace that definition.
                    current = None
                    continue
                current = name
                result[current] = [match.group(2).strip()]
                continue
            if current and (line.startswith(" ") or line.startswith("\t")):
                stripped = line.strip()
                if stripped:
                    result[current].append(stripped)
                continue
            current = None
    return ({name: " ".join(parts) for name, parts in result.items()},
            duplicates)


def _token_position(expression, token, start):
    if token.startswith('"'):
        return expression.find(token, start)
    match = re.search(r"(?<![a-z0-9-])" + re.escape(token) +
                      r"(?![a-z0-9-])", expression[start:])
    return -1 if match is None else start + match.start()


def _ordered_tokens_hold(expression, tokens):
    position = 0
    for token in tokens:
        position = _token_position(expression, token, position)
        if position < 0:
            return False
        position += len(token)
    return True


def _optional_spans(expression):
    """Return spans made optional by ``[...]`` or a grouped ``(...)?``."""
    stack = []
    spans = []
    pairs = {")": "(", "]": "["}
    for index, char in enumerate(expression):
        if char in "([":
            stack.append((char, index))
            continue
        if char not in pairs:
            continue
        for stack_index in range(len(stack) - 1, -1, -1):
            opener, start = stack[stack_index]
            if opener != pairs[char]:
                continue
            del stack[stack_index:]
            suffix = expression[index + 1:].lstrip()
            if opener == "[" or suffix.startswith("?"):
                spans.append((start, index))
            break
    return spans


def check_contract(docs_root=DEFAULT_DOCS):
    grammar_path = os.path.join(docs_root, GRAMMAR_RELATIVE_PATH)
    failures = []
    try:
        with open(grammar_path, encoding="utf-8") as handle:
            markdown = handle.read()
    except OSError as error:
        return grammar_path, 3, ["cannot read canonical grammar: %s" % error]

    productions, duplicates = _productions(_text_fences(markdown))
    for name in sorted(set(duplicates)):
        failures.append("duplicate production definition: %s" % name)
    expression = productions.get("function-declaration")
    if expression is None:
        failures.append("missing function-declaration production")
        return grammar_path, 3, failures

    expected = [
        '"function"', "name", '"("', "parameter-list?", '")"',
        '"->"', "function-result-contract", "separator", "body", '"end"',
    ]
    if not _ordered_tokens_hold(expression, expected):
        failures.append(
            "function-declaration does not contain the frozen canonical "
            "tokens in order")

    arrow_token = '"->"'
    arrow = expression.find(arrow_token)
    if arrow < 0:
        failures.append("function result arrow is absent")

    result_name = "function-result-contract"
    result_type = _token_position(expression, result_name, max(arrow, 0))
    if arrow < 0 or result_type < arrow:
        failures.append("function result type is not required after the arrow")
    elif (any(start <= arrow <= end or start <= result_type <= end
              for start, end in _optional_spans(expression)) or
          expression[arrow + len(arrow_token):result_type].lstrip().startswith(
              "?") or
          expression[result_type + len(result_name):].lstrip().startswith("?")):
        failures.append("function result annotation is optional")

    handler = productions.get("result-handling-statement")
    if handler is None:
        failures.append("missing result-handling-statement production")
    else:
        handler_tokens = [
            '"handle"', "callable-invocation", "separator", "result-case+",
            '"end"',
        ]
        if not _ordered_tokens_hold(handler, handler_tokens):
            failures.append(
                "result-handling-statement does not use canonical handle syntax")
        if '"result"' in handler:
            failures.append("legacy result handler keyword remains in grammar")

    lexical_path = os.path.join(docs_root, LEXICAL_RELATIVE_PATH)
    try:
        with open(lexical_path, encoding="utf-8") as handle:
            lexical = handle.read()
    except OSError as error:
        failures.append("cannot read lexical keyword catalog: %s" % error)
    else:
        keyword_line = " ".join(CANONICAL_KEYWORDS)
        if keyword_line not in lexical:
            failures.append("canonical eighteen-keyword catalog is absent")
        if "`result` is not a keyword" not in lexical:
            failures.append("ordinary-identifier status of result is absent")

    return grammar_path, 5, failures


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--docs-root", default=DEFAULT_DOCS,
        help="canonical Reader Markdown root (default: %(default)s)")
    args = parser.parse_args(argv)
    docs_root = os.path.realpath(args.docs_root)
    grammar_path, contracts, failures = check_contract(docs_root)
    print("GRAMMAR_CONTRACT_SOURCE=%s" % os.path.realpath(grammar_path))
    print("GRAMMAR_CONTRACT_QA contracts=%d failures=%d" %
          (contracts, len(failures)))
    for failure in failures:
        print("FAIL:", failure)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
