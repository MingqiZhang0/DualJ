# DualJ DLR-1 — Language Reference Information Architecture

Applies to: **DualJ 0.0.1**

Status: **FROZEN INFORMATION ARCHITECTURE**

DLR-0 input: `DUALJ_DLR0_PUBLIC_LANGUAGE_SURFACE_INVENTORY.md`

---

## 1. Mission

DLR-1 defines the information architecture of the DualJ Language Reference (DLR).

It answers:

- What documents belong to the DualJ Language Reference?
- What does each document own?
- What must remain outside the language reference?
- How are language validity and Reference Engine capability shown without conflating them?
- How are language rules cross-linked without duplicating normative content?
- How can the Markdown remain readable today while supporting a future DualJ-specific reader?

DLR-1 does **not** add or change `.duj` syntax, resolve unresolved semantic questions, write final reference prose, document `.policy`/`.target` syntax, or promote implementation detail into language promises.

The DLR is a programmer-facing projection of already-established language semantics. It does not outrank the frozen semantic authorities from which it is derived.

---

## 2. Reference model

```text
DualJ documentation
│
├── DualJ Language Reference
│      .duj
│      WHAT programs mean
│
├── DualJ Standard Environment
│      host-provided source-visible facilities
│
├── DualJ Tool Reference
│      dualj check / run / help / version
│
├── future DualJ Policy Reference
│      .policy
│      HOW execution is requested
│
└── future DualJ Target Reference
       .target
       MACHINE FACTS
```

Constitutional separation:

```text
.duj      = WHAT
.policy   = HOW
.target   = MACHINE FACTS
```

---

## 3. Information-architecture lessons adopted

DLR-1 uses a hybrid architecture rather than copying one language.

- **C#**: navigable topic-oriented reference; language reference distinct from deeper specification material.
- **Python**: syntax and core semantics belong in the language reference; built-ins/tools live elsewhere.
- **Rust**: explicit “what this reference is not” boundaries, version-specific references, and a Syntax Index.
- **Swift**: medium-grained backbone of lexical structure, types, expressions, statements, declarations, and grammar.
- **Go**: explicit notation, version applicability, and a clean language-rule vs implementation-restriction distinction.

DualJ adds first-class sections for ownership, bindings, String, Struct, and quantity symbols.

---

## 4. Granularity decision

DLR 0.0.1 uses **medium-grained pages**.

It must be neither one giant reference file nor one page per keyword/operator. Each page owns a coherent concept, remains useful in isolation, and can grow without forcing URL/path churn.

---

## 5. Frozen document tree

```text
docs/
│
├── language-reference/
│   ├── README.md
│   │
│   ├── foundations/
│   │   ├── README.md
│   │   ├── status-and-scope.md
│   │   ├── notation.md
│   │   └── lexical-structure.md
│   │
│   ├── types/
│   │   ├── README.md
│   │   ├── literals.md
│   │   ├── builtin-types.md
│   │   ├── string.md
│   │   └── structs.md
│   │
│   ├── values/
│   │   ├── README.md
│   │   ├── names-and-scopes.md
│   │   ├── bindings-and-assignment.md
│   │   └── ownership-and-lifetime.md
│   │
│   ├── expressions/
│   │   ├── README.md
│   │   ├── expressions.md
│   │   ├── operators.md
│   │   └── quantity-symbols.md
│   │
│   ├── functions/
│   │   ├── README.md
│   │   ├── functions-and-calls.md
│   │   └── parameters-and-consuming.md
│   │
│   ├── statements/
│   │   ├── README.md
│   │   ├── conditional-statements.md
│   │   ├── iteration-statements.md
│   │   ├── return-statements.md
│   │   └── discard-statements.md
│   │
│   └── appendices/
│       ├── syntax-index.md
│       ├── grammar-summary.md
│       ├── reserved-and-deferred-syntax.md
│       └── glossary.md
│
├── standard-environment/
│   ├── README.md
│   └── output.md
│
└── tool-reference/
    ├── README.md
    └── dualj-cli.md
```

No `.policy` or `.target` reference tree is created for 0.0.1.

---

## 6. Root landing page

`language-reference/README.md` owns only the title/version, short DLR definition, navigation map, links to Standard Environment and Tool Reference, “not a tutorial” boundary, scope link, and Syntax Index entry point.

It must not become a duplicate mini-specification.

---

## 7. Foundations ownership

### `status-and-scope.md`
Canonical owner of version applicability, what the DLR defines/does not define, the language-vs-Reference-Engine two-dimension model, documentation-layer separation, implementation-detail exclusion, version policy, and handling of reference gaps.

### `notation.md`
Canonical owner of grammar/metavariable notation and the conventions needed to read syntax descriptions.

### `lexical-structure.md`
Canonical owner of source text/bytes relevant to language behavior, whitespace, comments, identifiers, keywords, contextual spellings, punctuation, separators, String lexing, backslash runs, and lexical quantity spelling.

---

## 8. Types ownership

### `literals.md`
Canonical owner of the five literal families and literal-to-semantic-type mapping. Detailed String escape/UTF-8 lexing stays in lexical structure.

### `builtin-types.md`
Canonical owner of Int64, Float64, Bool, VectorFloat64, and Unit inventory/status. It summarizes Copy/Move and links to the operator matrix rather than duplicating it.

### `string.md`
Canonical owner of immutable UTF-8 String semantics, Move behavior, fresh literal value identity, and unavailable String operations. It links to lexical rules, general ownership, and Standard Environment output.

### `structs.md`
Canonical owner of Struct declarations, nominal formation, fields, construction, field access, Copy/Move classification, passing/returning, and explicitly unavailable field mutation/MoveOut/method features.

---

## 9. Values, names, bindings, and ownership

### `names-and-scopes.md`
Canonical owner of names, declaration-before-use, namespaces actually exposed in 0.0.1, shadowing, duplicate-name rules, programmer-visible scopes, and nested-function/capture status.

### `bindings-and-assignment.md`
Canonical owner of typed declaration, uninitialized bindings, implicit first binding by `x = e`, assignment, overwrite, reinitialization, fixed binding type, and the lexical-state vs flow/ownership-state distinction.

### `ownership-and-lifetime.md`
Canonical owner of binding/value/value-instance concepts, Copy, Move, current value, moved-from state, reinitialization, borrow, consuming transfer, use-after-move/use-after-consume invalidity, and observable lifetime/cleanup responsibility.

Runtime ledgers, carriers, IDs, and C++ representation are excluded.

---

## 10. Expressions

### `expressions.md`
Canonical owner of the expression taxonomy: non-Unit literal, Unit literal, identifier read, call, nominal construction, field access, grouping, binary operation, quantity occurrence.

### `operators.md`
The **only canonical owner** of binary operator inventory, precedence, associativity, operand type legality, result types, and language-vs-engine operator matrix.

It preserves:
- Int64 `/`: language-valid, Reference Engine NotExec.
- Bool `< <=`: language-valid, NotExec.
- nominal `== != < <=`: language-valid, NotExec.
- VectorFloat64 `== != < <=`: language-valid, NotExec.
- VectorFloat64 arithmetic: SourceInvalid.
- String binary operators: SourceInvalid.
- `\` LeftDivide: recognized token, no authorized operator semantics.

General binary operand evaluation order is not stated as a language guarantee until its authority gap is resolved.

### `quantity-symbols.md`
Canonical owner of the 41-command catalog, defined quantity-variable forms, and recognized-but-unestablished element/iteration forms.

---

## 11. Functions

### `functions-and-calls.md`
Canonical owner of function declarations, names, required result annotations, parameter-list syntax, tail-result conformance, calls, arity/type matching, nested functions, declaration-before-use, and recursion status.

`main` entry selection is Tool Reference, not language semantics.

### `parameters-and-consuming.md`
Canonical owner of default Borrow parameters, `consuming` parameter modifier, call-site acknowledgement, ownership transfer at entry, Copy values under consuming transfer, invalid consume-from-borrow, and call-argument evaluation order.

The frozen rule “function arguments are evaluated left-to-right” belongs here.

---

## 12. Statements

### `conditional-statements.md`
Canonical owner of `if` / `else` / `end`, Bool conditions, branch scope, and conditional tail behavior only as needed.

### `iteration-statements.md`
Canonical owner of both while forms, initializer-once, condition-per-iteration, continue/break targets, loop scope, and loop-carried ownership constraints.

It also states that `for`/`in` are grammar-recognized/reserved while usable for-loop semantics are not part of DualJ 0.0.1.

### `return-statements.md`
Canonical owner of `return expr`, bare return, and abrupt function return. DLR-0 C-9 remains an authoring caution; DLR-1 does not invent a rule for the unresolved loop-specific non-Unit return question.

### `discard-statements.md`
Canonical owner of `discard expr`, `discard ... end`, syntactic placement, discardability gate, normal Unit completion, and mixed-return/discard constraints. It preserves the C-1 closeout without implying all discard payloads are legal.

---

## 13. Appendices

### `syntax-index.md`
Required from 0.0.1. Maps keywords, contextual spellings, punctuation, operators, and common source forms to exactly one canonical owner page. It is navigational, not normative duplication.

### `grammar-summary.md`
Compact grammar derived from actual 0.0.1 source grammar. It may show recognized deferred syntax, but must annotate/link its semantic status. It does not independently create semantics.

### `reserved-and-deferred-syntax.md`
Canonical owner of observable but not-established 0.0.1 surfaces: for-loop semantics, quantity element/iteration semantics, recursion availability, general `consume x` absence, field mutation/MoveOut, methods/receivers, generics, modules/imports, and parser-recognized tokens with no language semantics. It is not a roadmap.

### `glossary.md`
Canonical short definitions of programmer-facing terminology. No internal implementation class names.

---

## 14. Standard Environment

`docs/standard-environment/` is a sibling, not part of core grammar.

`output.md` owns:

```text
println(String) -> Unit
println_int(Int64) -> Unit
```

including read-only/caller-retains behavior, stdout effect, newline behavior, and non-consuming semantics.

No `print statement` exists in the language grammar.

---

## 15. Tool Reference

`docs/tool-reference/dualj-cli.md` owns:

- `dualj check`;
- `dualj run`;
- `dualj --help` / `-h`;
- `dualj --version`;
- file-loading conventions;
- default root `main` selection;
- Reference Engine readiness;
- exit codes;
- status lines;
- adaptive execution timing;
- CLI execution-control limitations.

None become `.duj` language rules.

---

## 16. Canonical-owner rule

Every normative/public rule has exactly one canonical owner page. Other pages may link or give a one-sentence contextual summary, but must not maintain competing authoritative tables.

| Rule | Canonical owner |
|---|---|
| Identifier/keyword/token rules | `foundations/lexical-structure.md` |
| Literal semantics | `types/literals.md` |
| Type inventory | `types/builtin-types.md` |
| String semantics | `types/string.md` |
| Struct semantics | `types/structs.md` |
| Names/scopes | `values/names-and-scopes.md` |
| First binding / assignment / reinit | `values/bindings-and-assignment.md` |
| Copy / Move / borrow / lifetime | `values/ownership-and-lifetime.md` |
| Operator legality + precedence | `expressions/operators.md` |
| Quantity semantics | `expressions/quantity-symbols.md` |
| Function declaration/call/result | `functions/functions-and-calls.md` |
| `consuming` boundary semantics | `functions/parameters-and-consuming.md` |
| Call-argument order | `functions/parameters-and-consuming.md` |
| `while` | `statements/iteration-statements.md` |
| `return` | `statements/return-statements.md` |
| `discard` | `statements/discard-statements.md` |
| `println*` | `standard-environment/output.md` |
| `main` entry policy | `tool-reference/dualj-cli.md` |
| exit codes/timing | `tool-reference/dualj-cli.md` |

This rule directly prevents the table drift exposed during DLR-0.

---

## 17. Language status vs Reference Engine status

DLR never uses one ambiguous “supported” flag.

Language vocabulary:

```text
Defined
Invalid
Not-0.0.1
```

Reference Engine vocabulary:

```text
Executable
NotExec
Mixed
N/A
```

The key invariant is:

```text
valid DualJ
    !=
executable by the 0.0.1 Reference Engine
```

These availability states never redefine the language semantics.

---

## 18. Version policy

DLR 0.0.1 documents DualJ 0.0.1 only.

1. No preview/future syntax in normative 0.0.1 pages.
2. Already-observable reserved/deferred syntax may be documented as such.
3. Roadmap features are not DLR content.
4. File names contain no version numbers.
5. Version selection belongs to release/tag/site versioning.
6. Every page carries `Applies to: DualJ 0.0.1` or equivalent metadata.
7. Future “introduced in” / “changed in” metadata may be added later.

---

## 19. Markdown policy and future DLR Reader compatibility

DLR source remains readable in ordinary Markdown.

0.0.1 uses:
- standard Markdown;
- `duj` fenced code blocks;
- ordinary headings/tables/links;
- optional minimal YAML front matter.

No custom DLR markup directives are introduced in DLR-1.

Recommended front matter:

```yaml
---
title: Iteration Statements
applies_to: "0.0.1"
document_kind: language-reference
surface_ids:
  - L24
  - L25
  - L26
---
```

A future DLR Reader may interpret front matter, headings, `duj` fences, links, status blocks, and syntax-index entries, but plain Markdown remains usable.

Future DLR-MD extensions require a separate design phase.

---

## 20. Page authoring template

```text
# Feature name

Applies to: DualJ 0.0.1

Summary

Syntax

Validity / static semantics

Behavior / execution semantics

Ownership and lifetime
    only when relevant

Examples

Invalid or unavailable forms
    only when useful

Language vs Reference Engine availability
    where the layers differ or are Mixed

Related reference
```

Rules:
- programmer-facing explanation first;
- no exact diagnostic English as language contract;
- no production C++ class names in normal prose;
- invalid examples explain the semantic reason;
- examples use real 0.0.1 syntax;
- later authoring should validate examples with the real toolchain.

---

## 21. Deferred/unresolved semantics policy

Three cases:

### Defined
Write reference prose.

### Not-0.0.1
Document only if the syntax/token is observable or its absence materially helps users.

### Authority gap / not yet referenceable
Do not infer a language promise from implementation.

DLR-0 examples carried forward:
- general binary operand evaluation order;
- precise non-Unit `return <expr>` behavior inside loop bodies (C-9).

DLR-1 does not resolve them.

---

## 22. DLR-0 to DLR-1 mapping

| DLR-0 surface | Canonical destination |
|---|---|
| L1–L5 | Foundations / Lexical Structure |
| L6–L10 | Types / Literals |
| L11a–L11c | Expressions / Quantity Symbols + Deferred appendix |
| L12–L15 | Expressions / Operators + Expressions overview |
| L16–L20 | Functions |
| L21–L22 | Bindings and Assignment |
| L23 | Conditional Statements |
| L24–L26 | Iteration Statements + Deferred appendix |
| L27 | Discard Statements |
| L28–L30 | Structs |
| L31 | Ownership and Lifetime |
| L32 | Built-in Types + String |
| L33 | Tool Reference / `dualj` CLI |
| SE1–SE2 | Standard Environment / Output |
| T1–T3 | Tool Reference / `dualj` CLI |

No DLR-0 public surface is left without a destination.

---

## 23. Default human navigation order

```text
1.  Status and Scope
2.  Notation
3.  Lexical Structure
4.  Literals
5.  Built-in Types
6.  String
7.  Structs
8.  Names and Scopes
9.  Bindings and Assignment
10. Ownership and Lifetime
11. Expressions
12. Operators
13. Quantity Symbols
14. Functions and Calls
15. Parameters and Consuming
16. Conditional Statements
17. Iteration Statements
18. Return Statements
19. Discard Statements
20. Syntax Index
21. Grammar Summary
22. Reserved and Deferred Syntax
23. Glossary
```

This is reference navigation, not a teaching curriculum.

---

## 24. Internal traceability

Programmer-facing DLR pages should not be cluttered with Step/Gate history.

Traceability is retained by:
- front-matter `surface_ids`;
- frozen DLR-0 IDs;
- internal authority documents.

A later internal traceability matrix may map:

```text
DLR page/heading
    ->
DLR-0 surface ID
    ->
frozen semantic authority
    ->
regression certificate
```

That matrix is not normal programmer navigation.

---

## 25. Freeze criteria for authored DLR pages

A page can freeze only if:

1. normative statements are authority-backed;
2. implementation-only facts are not promoted to language semantics;
3. language vs Reference Engine status is separated;
4. canonical-owner rules are respected;
5. valid examples pass `dualj check`;
6. runnable examples pass `dualj run` when marked executable;
7. invalid examples are actually rejected;
8. Not-0.0.1 forms are not presented as usable;
9. Standard Environment and Tool semantics stay outside core language prose;
10. DLR-0 authority gaps are not silently guessed.

---

## 26. DLR-2 authoring order

```text
Phase A
    status-and-scope
    notation
    lexical-structure

Phase B
    literals
    builtin-types
    string
    structs

Phase C
    names-and-scopes
    bindings-and-assignment
    ownership-and-lifetime

Phase D
    expressions
    operators
    quantity-symbols

Phase E
    functions-and-calls
    parameters-and-consuming

Phase F
    conditional-statements
    iteration-statements
    return-statements
    discard-statements

Phase G
    syntax-index
    grammar-summary
    reserved-and-deferred-syntax
    glossary

Sibling documentation
    Standard Environment / Output
    Tool Reference / dualj CLI
```

DLR-2 must not reopen DLR-0 discovery unless authoring reveals a genuine contradiction.

---

## 27. Final verdict

```text
DualJ DLR-1 INFORMATION ARCHITECTURE:
    PASS / FROZEN

DLR root:
    docs/language-reference/

Reference model:
    medium-grained multi-page hierarchy

Core separations:
    Language / Standard Environment / Tool / Policy / Target

Canonical-owner rule:
    FROZEN

Language-vs-Reference-Engine two-dimension model:
    FROZEN

Syntax Index:
    REQUIRED

Grammar Summary:
    REQUIRED

Markdown compatibility:
    ordinary Markdown first
    custom DLR-MD deferred

Version target:
    DualJ 0.0.1 only

DLR-0 surface destination coverage:
    COMPLETE

NEXT:
    DLR-2 — CORE REFERENCE AUTHORING
```
