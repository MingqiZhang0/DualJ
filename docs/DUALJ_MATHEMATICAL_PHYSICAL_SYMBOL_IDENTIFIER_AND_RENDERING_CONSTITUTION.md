# DualJ Mathematical / Physical Symbol Identifier & Rendering Constitution

**Project:** DualJ  
**Scope:** `.duj` source syntax, lexical identity, semantic classification, editor rendering, diagnostics, tooling  
**Status:** **Authoritative project design note unless superseded by a later explicit DualJ constitution**  
**Purpose:** Preserve the exact rules for mathematical / physical identifiers so they are not accidentally forgotten, simplified, or conflated with ordinary identifiers, indexing, iteration syntax, or operators.

---

## 0. Why this document exists

DualJ is intended to let mathematical and theoretical-physics code remain close to the notation used in papers, derivations, notebooks, and blackboard work **without sacrificing compiler-level semantic precision**.

A central design decision is that mathematical / physical symbols may be written using a double-backslash source form such as:

```duj
\\psi
\\alpha
\\rho
\\Gamma
```

The DualJ editor renders those symbols using LaTeX-style mathematical presentation:

```text
source:    \\psi
render as: \psi
display:   ψ
```

However, **visual mathematical notation is intentionally not sufficient to determine compiler semantics**.

The following three source forms:

```duj
\\psi_{0}
\\psi_[0]
\\psi_(0)
```

must be allowed to render to the **same mathematical appearance**:

```text
ψ₀
ψ₀
ψ₀
```

while representing **three different semantic categories**.

Because the editor intentionally hides these source-level distinctions in the final mathematical rendering, **every rendered `\\` mathematical / physical symbol occurrence must show its semantic kind after the rendered symbol**.

Example:

```text
ψ₀ [VARIABLE]
ψ₀ [ELEMENT]
ψ₀ [ITERATION]
```

The exact badge styling is a UI question. The semantic distinction is not optional.

---

# 1. Single `\` and double `\\` have different jobs

DualJ deliberately preserves the single backslash for operator syntax.

A canonical example is left division / linear solve:

```duj
x = A \ b
```

whose mathematical meaning is:

```text
solve A * x = b
```

Therefore, a single backslash cannot also be used as the general introducer for mathematical identifiers.

The source spelling for mathematical / physical identifiers uses **double backslash**:

```duj
\\psi
```

not:

```duj
\psi
```

The intended lexical separation is:

```text
\       operator-level syntax, including A \ b

\\...   mathematical / physical symbol identifier syntax
```

This separation must not be weakened by later parser convenience.

---

# 2. `psi` and `\\psi` are different variables

Ordinary ASCII identifiers and mathematical identifiers are distinct.

These are not aliases:

```duj
psi
\\psi
```

They are two different identifiers and may correspond to two different `BindingId`s.

For example:

```duj
psi = 1.0
\\psi = initial_state()
```

is legal in principle and must not be normalized into a duplicate declaration merely because both names can be read aloud as “psi”.

The compiler must preserve:

```text
Identifier("psi")
!=
MathematicalIdentifier("\\psi")
```

The editor may display them as:

```text
psi
ψ [VARIABLE]
```

but the renderer must never cause the compiler to merge their identities.

---

# 3. The rule applies to all mathematical and physical symbols

This syntax is **not a special case for `psi`**.

The same principle applies to mathematical and physical symbols generally, subject to the language's operator / reserved-syntax rules.

Examples include:

```duj
\\alpha
\\beta
\\gamma
\\Gamma
\\Delta
\\rho
\\sigma
\\phi
\\Phi
\\psi
\\Psi
\\omega
\\Omega
\\theta
\\lambda
```

and future supported mathematical / physical symbol names.

Examples:

```duj
\\alpha_{0}
\\rho_[0]
\\Gamma_(0)
\\omega_{1}
```

The compiler must classify the construct by its **source grammar and semantic role**, not merely by what glyphs the editor eventually draws.

Operators, delimiters, reserved constructs, and other non-variable mathematical notation remain separate language categories.

---

# 4. Core semantic distinction: VARIABLE vs ELEMENT vs ITERATION

This is the most important rule in the document.

## 4.1 Independent mathematical variable

```duj
\\psi_{0}
```

means an **independent variable**.

The subscript is part of the variable's mathematical identity.

Likewise:

```duj
\\psi_{1}
```

is another independent variable.

Therefore:

```text
\\psi_{0} != \\psi_{1}
```

They must have different lexical / binding identities.

Conceptually:

```text
\\psi_{0}
    kind: VARIABLE
    mathematical base: psi
    identity subscript: 0
    BindingId: independent

\\psi_{1}
    kind: VARIABLE
    mathematical base: psi
    identity subscript: 1
    BindingId: independent
```

The following are two different variables:

```duj
\\psi_{0} = ...
\\psi_{1} = ...
```

They are **not** element accesses on `\\psi`.

---

## 4.2 Element of a list-like variable

```duj
\\psi_[0]
```

means:

> element `0` of the variable `\\psi`

Likewise:

```duj
\\psi_[1]
```

means:

> element `1` of the variable `\\psi`

These are not independent variables named `\\psi_{0}` and `\\psi_{1}`.

Conceptually:

```text
\\psi_[0]

kind: ELEMENT
base variable: \\psi
element selector: 0
base BindingId: BindingId(\\psi)
```

The source distinction is structural:

```text
_{...}   identity subscript
_[...]   element / list access
```

The compiler must not flatten both into the same identifier string.

---

## 4.3 Iteration reference

```duj
\\psi_(0)
```

means an **iteration form / iteration reference** of the base variable `\\psi`.

Likewise:

```duj
\\psi_(1)
```

is the next distinct iteration form.

Conceptually:

```text
\\psi_(0)

kind: ITERATION
base variable: \\psi
iteration selector: 0
base BindingId: BindingId(\\psi)
```

This is neither:

- an independent variable whose identity subscript is `0`, nor
- a list element access.

The source distinction is:

```text
_{...}   independent mathematical variable identity
_[...]   element access
_(...)   iteration reference
```

---

# 5. The three forms intentionally render exactly the same

The editor must intentionally render:

```duj
\\psi_{0}
\\psi_[0]
\\psi_(0)
```

to the same mathematical appearance.

Canonical visual form:

```text
ψ₀
ψ₀
ψ₀
```

The rendering pipeline may conceptually map them to equivalent LaTeX presentation:

```text
source                  presentation LaTeX

\\psi_{0}               \psi_{0}
\\psi_[0]               \psi_{0}
\\psi_(0)               \psi_{0}
```

The different source delimiters `{}`, `[]`, and `()` are **semantic syntax**, not visual mathematics.

They must therefore disappear from the final mathematical rendering.

---

# 6. Because rendering is many-to-one, the semantic kind must always be shown

Since all three may look identical after rendering, the editor must append a semantic-kind indicator after the rendered symbol.

Required conceptual presentation:

```text
ψ₀ [VARIABLE]
ψ₀ [ELEMENT]
ψ₀ [ITERATION]
```

This requirement applies to **every occurrence of `\\` mathematical / physical symbol syntax in code**, not only declarations.

Examples:

```text
α₁ [VARIABLE]
ρ₀ [ELEMENT]
Γ₂ [ITERATION]
```

The exact visual treatment may later be:

- a compact badge,
- muted inline text,
- a semantic suffix,
- a small chip,
- another equally unambiguous editor treatment.

But it must remain immediately understandable which semantic form the source represents.

The editor must never rely on color alone.

---

# 7. “Kind” is not the same thing as data type

The semantic-kind label must not be confused with the value's type.

For example, an editor may eventually display:

```text
ψ₀ [ELEMENT]    Complex<Float64>
```

Here:

```text
ELEMENT
```

means:

> what kind of mathematical-symbol reference this source occurrence is

while:

```text
Complex<Float64>
```

means:

> the value / data type

These are separate dimensions.

A future compiler or editor model should therefore keep concepts analogous to:

```text
SymbolReferenceKind
ValueType
```

separate.

---

# 8. Source spelling is authoritative; rendering is presentation only

The `.duj` file must preserve the actual source spelling:

```duj
\\psi_{0}
\\psi_[0]
\\psi_(0)
```

The editor must not silently rewrite the source file to:

```text
ψ₀
```

nor normalize all three source forms into:

```duj
\\psi_{0}
```

The correct model is:

```text
source spelling
    ↓
lexer / parser
    ↓
semantic structure
    ↓
editor presentation transform
    ↓
LaTeX renderer
```

not:

```text
source
    ↓
LaTeX renderer
    ↓
compiler tries to guess semantics from displayed text
```

Semantics must be determined **before** visual normalization.

---

# 9. The compiler must never use rendered appearance as identifier identity

This is a hard invariant.

These may render identically:

```duj
\\psi_{0}
\\psi_[0]
\\psi_(0)
```

but the compiler must not treat them as one symbol.

Conceptually:

```text
render(\\psi_{0}) = ψ₀
render(\\psi_[0]) = ψ₀
render(\\psi_(0)) = ψ₀
```

does **not** imply:

```text
semanticIdentity(\\psi_{0})
=
semanticIdentity(\\psi_[0])
=
semanticIdentity(\\psi_(0))
```

In fact they are deliberately different.

The renderer is a **many-to-one presentation map**.

The semantic representation must preserve the pre-render distinctions.

---

# 10. Suggested AST / semantic shape

Exact class names are not frozen here, but the compiler must preserve equivalent structural information.

A useful conceptual model is:

```text
MathematicalVariable
    baseSymbol
    identitySubscript?

MathematicalElementReference
    base
    elementSelector

MathematicalIterationReference
    base
    iterationSelector
```

Example:

```duj
\\psi_{0}
```

should not merely become:

```text
Identifier("psi_0")
```

A better semantic shape is conceptually:

```text
MathematicalVariable
    baseSymbol = psi
    identitySubscript = 0
```

Likewise:

```duj
\\psi_[0]
```

should retain:

```text
MathematicalElementReference
    base = MathematicalVariable(psi)
    elementSelector = 0
```

and:

```duj
\\psi_(0)
```

should retain:

```text
MathematicalIterationReference
    base = MathematicalVariable(psi)
    iterationSelector = 0
```

The exact internal IR spelling can differ.

The structural distinctions cannot.

---

# 11. Binding identity rules

At minimum:

```duj
\\psi_{0}
\\psi_{1}
```

represent distinct independent variable identities.

Therefore:

```text
BindingId(\\psi_{0})
!=
BindingId(\\psi_{1})
```

By contrast:

```duj
\\psi_[0]
```

is an element / place reference derived from the base variable:

```duj
\\psi
```

and must not receive an unrelated independent variable identity merely because its rendered form is `ψ₀`.

Similarly:

```duj
\\psi_(0)
```

is structurally related to the base mathematical variable `\\psi` through iteration semantics.

The exact iteration-storage / SSA / historical-state implementation is not frozen by this document unless already frozen elsewhere.

This document freezes the **source-level distinction and editor requirement**.

---

# 12. Generalized examples

The rule applies uniformly.

## 12.1 Alpha

```duj
\\alpha_{1}
\\alpha_[1]
\\alpha_(1)
```

All may render as:

```text
α₁
```

but the editor must show:

```text
α₁ [VARIABLE]
α₁ [ELEMENT]
α₁ [ITERATION]
```

## 12.2 Density symbol

```duj
\\rho_{0}
\\rho_[0]
\\rho_(0)
```

Render:

```text
ρ₀ [VARIABLE]
ρ₀ [ELEMENT]
ρ₀ [ITERATION]
```

## 12.3 Capital Greek symbol

```duj
\\Gamma_{2}
\\Gamma_[2]
\\Gamma_(2)
```

Render:

```text
Γ₂ [VARIABLE]
Γ₂ [ELEMENT]
Γ₂ [ITERATION]
```

---

# 13. Ordinary identifiers remain ordinary

The mathematical-symbol mechanism must not consume or reinterpret normal identifiers.

These remain ordinary:

```duj
psi
psi0
density
Gamma
iteration
```

while these are mathematical / physical symbol forms:

```duj
\\psi
\\psi_{0}
\\rho
\\Gamma
```

Examples:

```duj
psi = 1
\\psi = state()
```

must remain distinguishable in:

- parsing,
- binding resolution,
- rename,
- go-to-definition,
- find references,
- diagnostics,
- hover,
- semantic highlighting,
- refactoring.

---

# 14. Operator firewall

The mathematical-symbol syntax does not override operator grammar.

The single backslash remains available for the left-division operator:

```duj
x = A \ b
```

This was an explicit reason for using `\\` as the mathematical-symbol introducer.

No future lexer simplification may reinterpret:

```duj
A \ b
```

as a malformed mathematical identifier sequence.

Similarly, future operators / reserved mathematical constructs must remain explicitly classified as operators or language syntax rather than being blindly accepted as `\\` variables.

The exact complete operator table belongs to the operator / grammar constitution, not this document.

---

# 15. Editor rendering pipeline

A recommended conceptual pipeline is:

```text
.duj source text
    ↓
lexing
    ↓
mathematical-symbol parse
    ↓
semantic kind classification
    ├── VARIABLE
    ├── ELEMENT
    └── ITERATION
    ↓
canonical mathematical presentation
    ↓
LaTeX rendering
    ↓
semantic-kind badge appended
```

Example:

```text
source:
    \\psi_[0]

semantic parse:
    ELEMENT(base = \\psi, selector = 0)

presentation LaTeX:
    \psi_{0}

visual:
    ψ₀ [ELEMENT]
```

The renderer does not decide `ELEMENT`.

The parser / semantic layer does.

---

# 16. Editor must provide raw-source recoverability

Because multiple source forms intentionally render identically, the user must always be able to recover the exact source spelling.

At minimum one or more of the following should exist:

- hover showing raw source spelling,
- cursor/focus mode exposing raw token text,
- copy-as-source,
- raw-source view,
- inspector panel,
- semantic tooltip.

For example:

```text
ψ₀ [ELEMENT]

source spelling:
\\psi_[0]
```

This is especially important for:

- debugging,
- code review,
- Git correspondence,
- accessibility,
- refactoring,
- teaching,
- diagnosing parser behavior.

Exact UX is not frozen here.

Raw-source recoverability is required in principle.

---

# 17. Copy / paste rules

Copying source code should preserve the real `.duj` spelling.

Copying:

```text
ψ₀ [ELEMENT]
```

from code as source should yield:

```duj
\\psi_[0]
```

not:

```duj
\\psi_{0}
```

and not merely:

```text
ψ₀
```

A separate “copy rendered mathematics” feature may copy LaTeX or Unicode presentation if desired, but that must be distinct from copying executable source.

---

# 18. Diagnostics

Diagnostics concerning these symbols should preserve both:

1. rendered mathematical appearance, and
2. exact source-semantic classification.

For example:

```text
ψ₀ [ELEMENT]
source: \\psi_[0]
```

or equivalent.

A diagnostic must not say only:

```text
error in ψ₀
```

when there are multiple visually identical `ψ₀` occurrences with different semantics.

Useful diagnostic metadata includes:

```text
source spelling
semantic kind
base mathematical symbol
selector / identity subscript
BindingId or base BindingId when available
source span
```

---

# 19. Rename / refactoring behavior

Refactoring must operate on semantic identity, not rendered glyph appearance.

Renaming:

```duj
\\psi_{0}
```

must not accidentally rename:

```duj
\\psi_[0]
```

or:

```duj
\\psi_(0)
```

merely because all three display as `ψ₀`.

Likewise renaming:

```duj
psi
```

must not rename:

```duj
\\psi
```

Semantic tooling must use compiler identities and reference kinds.

---

# 20. Semantic highlighting

Because rendered mathematical appearance can be identical, semantic highlighting may reinforce—but must not replace—the explicit kind indicator.

Possible internal classes:

```text
math-variable
math-element
math-iteration
```

However:

> color alone is insufficient.

The user explicitly requires the type / kind to be shown after the rendered variable.

Therefore the badge / label is normative; color is optional assistance.

---

# 21. Interaction with indexing and mutation

The source form:

```duj
\\psi_[0]
```

denotes an element / place relationship to `\\psi`.

Therefore an assignment such as:

```duj
\\psi_[0] = value
```

belongs conceptually to element / place mutation semantics, not to declaration of a new independent variable `\\psi_{0}`.

By contrast:

```duj
\\psi_{0} = value
```

targets the independent variable `\\psi_{0}`.

The rendered mathematical text may be identical, but compiler semantics must remain distinct.

---

# 22. Interaction with iteration

The form:

```duj
\\psi_(0)
```

must remain explicitly classified as an iteration form.

It must not be lowered merely as an array index.

It must not be normalized into the independent variable:

```duj
\\psi_{0}
```

The full execution semantics of iteration versions may be specified by another DualJ constitution.

This document requires that the parser, semantic model, editor, and tooling preserve the distinction.

---

# 23. Mathematical rendering is not arbitrary LaTeX execution

The goal is mathematical notation, not arbitrary LaTeX programmability inside source identifiers.

The editor should render supported mathematical / physical symbol syntax through a controlled mathematical presentation layer.

Future grammar work must explicitly decide:

- the allowed mathematical symbol vocabulary,
- allowed identity-subscript syntax,
- allowed selector syntax,
- composite symbols,
- accents / hats / bars / arrows,
- superscripts,
- tensors / multi-indices,
- reserved operators,
- ambiguous constructs.

Until then, these must not be guessed by a renderer.

The compiler remains the semantic authority.

---

# 24. Required invariants

The following invariants are mandatory.

## Invariant 1 — single backslash remains operator-capable

```duj
A \ b
```

must remain valid operator syntax under the linear-solve constitution.

## Invariant 2 — double backslash introduces mathematical / physical symbol syntax

```duj
\\psi
```

is not equivalent to:

```duj
psi
```

## Invariant 3 — identity-subscript variables are independent variables

```duj
\\psi_{0}
\\psi_{1}
```

are different variable identities.

## Invariant 4 — element syntax is not variable identity syntax

```duj
\\psi_[0]
```

is an element of `\\psi`, not the independent variable `\\psi_{0}`.

## Invariant 5 — iteration syntax is not variable identity syntax

```duj
\\psi_(0)
```

is an iteration reference, not the independent variable `\\psi_{0}`.

## Invariant 6 — element syntax is not iteration syntax

```duj
\\psi_[0]
!=
\\psi_(0)
```

semantically.

## Invariant 7 — all three may render identically

```duj
\\psi_{0}
\\psi_[0]
\\psi_(0)
```

may all render as:

```text
ψ₀
```

## Invariant 8 — identical rendering never implies identical semantics

Renderer output is not identifier identity.

## Invariant 9 — every rendered `\\` occurrence shows semantic kind

Conceptually:

```text
ψ₀ [VARIABLE]
ψ₀ [ELEMENT]
ψ₀ [ITERATION]
```

## Invariant 10 — source spelling remains recoverable

The user must be able to determine whether a rendered `ψ₀` came from:

```duj
\\psi_{0}
```

or:

```duj
\\psi_[0]
```

or:

```duj
\\psi_(0)
```

---

# 25. Mandatory adversarial tests

A future lexer / parser / editor implementation should include at least the following tests.

## Test A — ordinary vs mathematical identifier

Source:

```duj
psi = 1
\\psi = 2
```

Required:

```text
two distinct identifiers
two distinct bindings
```

## Test B — independent subscript variables

Source:

```duj
\\psi_{0} = ...
\\psi_{1} = ...
```

Required:

```text
different bindings
```

Rendered:

```text
ψ₀ [VARIABLE]
ψ₁ [VARIABLE]
```

## Test C — variable vs element

Source:

```duj
\\psi_{0}
\\psi_[0]
```

Required:

```text
different semantics
```

Rendered mathematical portion:

```text
ψ₀
ψ₀
```

Required kind indicators:

```text
[VARIABLE]
[ELEMENT]
```

## Test D — variable vs iteration

Source:

```duj
\\psi_{0}
\\psi_(0)
```

Required:

```text
different semantics
```

Rendered mathematical portion:

```text
ψ₀
ψ₀
```

Required kind indicators:

```text
[VARIABLE]
[ITERATION]
```

## Test E — element vs iteration

Source:

```duj
\\psi_[0]
\\psi_(0)
```

Required:

```text
different semantics
```

Rendered mathematical portion:

```text
ψ₀
ψ₀
```

Required:

```text
[ELEMENT]
[ITERATION]
```

## Test F — all three together

Source:

```duj
\\psi_{0}
\\psi_[0]
\\psi_(0)
```

Required editor view:

```text
ψ₀ [VARIABLE]
ψ₀ [ELEMENT]
ψ₀ [ITERATION]
```

Required compiler result:

```text
three different semantic structures
```

## Test G — left division survives

Source:

```duj
x = A \ b
```

Required:

```text
\ parsed as left-division operator
```

It must not interact with `\\` mathematical-symbol lexing.

## Test H — generalized symbol

Source:

```duj
\\rho_{0}
\\rho_[0]
\\rho_(0)
```

Required rendering:

```text
ρ₀ [VARIABLE]
ρ₀ [ELEMENT]
ρ₀ [ITERATION]
```

This proves the rule is not hard-coded to `psi`.

---

# 26. Required editor behavior

The DualJ editor must eventually support all of the following:

1. Recognize `\\` mathematical / physical symbol source forms.
2. Render the mathematical portion using LaTeX-style typography.
3. Keep `.duj` source spelling authoritative.
4. Render `\\psi` as LaTeX `\psi` → `ψ`.
5. Render identity subscripts mathematically.
6. Render element selectors into the same mathematical subscript appearance.
7. Render iteration selectors into the same mathematical subscript appearance.
8. Show the semantic kind after every rendered mathematical / physical symbol occurrence.
9. Preserve exact source spelling on copy-as-source.
10. Provide a way to inspect raw source spelling.
11. Keep editor semantics synchronized with compiler semantic classification.
12. Never infer semantic kind from the final rendered glyph alone.

---

# 27. Compiler/editor authority boundary

The compiler decides:

```text
what source construct this is
what symbol it refers to
whether it is VARIABLE / ELEMENT / ITERATION
what BindingId / base BindingId is involved
```

The editor decides:

```text
how to render the mathematical glyphs
how the semantic-kind badge looks
how raw source is revealed
```

The editor must consume compiler-equivalent semantic facts.

The editor must not create an independent competing interpretation of the syntax.

---

# 28. Why the badges are necessary

Normally an editor tries to make syntax visually clearer.

Here DualJ intentionally does something unusual:

```text
different source syntax
    ↓
same mathematical rendering
```

This is desirable because theoretical / mathematical code should visually resemble the mathematics.

But it creates an unavoidable ambiguity:

```text
ψ₀
```

alone cannot tell the user whether it is:

```text
independent variable
element
iteration
```

Therefore:

> **The semantic-kind indicator is the compensating mechanism that makes mathematically beautiful rendering compatible with compiler-precise semantics.**

This is not decorative metadata.

It is part of the usability contract of the rendered-code mode.

---

# 29. Design principle

The central rule can be stated as:

> **DualJ source spelling preserves semantic distinctions; the editor may intentionally erase those syntactic distinctions in mathematical rendering; therefore every rendered mathematical / physical symbol must expose its semantic kind explicitly.**

Or more compactly:

```text
source is precise
rendering is mathematical
kind labels restore semantic readability
```

---

# 30. Examples to keep forever

These examples should be retained in future language and editor tests.

```duj
psi = 1
\\psi = initial_state()

\\psi_{0} = initial_state()
\\psi_{1} = evolved_state()

value = \\psi_[0]
previous = \\psi_(0)

x = A \ b
```

Conceptual editor rendering:

```text
psi

ψ       [VARIABLE]

ψ₀      [VARIABLE]
ψ₁      [VARIABLE]

ψ₀      [ELEMENT]
ψ₀      [ITERATION]

x = A \ b
```

The visually identical `ψ₀` forms are intentional.

Their semantics are not identical.

---

# 31. Things this document does NOT freeze

This document deliberately does not fully specify:

- the complete list of supported LaTeX mathematical symbols;
- every possible subscript expression;
- whether element selectors accept arbitrary expressions or only a defined subset;
- the complete iteration-history execution model;
- superscript semantics;
- tensor-index notation;
- accents such as hats, bars, arrows, and tildes;
- bra-ket syntax;
- derivative operator syntax;
- integral / summation operators;
- Unicode source aliases;
- exact badge colors, typography, spacing, or animation;
- exact internal C++ / DualJ class names;
- exact editor rendering library.

Those require separate research.

They may not violate the invariants in this document.

---

# 32. Non-negotiable summary

The rules that must not be forgotten again are:

1. Single `\` must remain available for operators such as `A \ b`.
2. Mathematical / physical identifiers therefore use double backslash `\\`.
3. `psi` and `\\psi` are different variables.
4. The principle applies to mathematical / physical symbols generally, not only `psi`.
5. `\\psi_{0}` and `\\psi_{1}` are different independent variables.
6. `\\psi_[0]` and `\\psi_[1]` are elements of the base variable `\\psi`.
7. `\\psi_(0)` and `\\psi_(1)` are iteration forms of the base variable `\\psi`.
8. `\\psi_{0}`, `\\psi_[0]`, and `\\psi_(0)` are semantically different.
9. All three are intentionally allowed to render exactly the same as `ψ₀`.
10. The editor must therefore display the semantic kind after every rendered `\\` mathematical / physical symbol occurrence.
11. The kind indicator is separate from the value/data type.
12. The source spelling remains authoritative and recoverable.
13. The compiler must never derive semantic identity from rendered appearance.
14. Refactoring and binding resolution must use semantic identity, not glyph similarity.
15. The editor is a mathematical presentation layer over precise source semantics, not the semantic authority.

---

# 33. One-line memory anchor

> **In DualJ, `\\` introduces mathematically rendered source symbols; `{}` means independent variable identity, `[]` means element, `()` means iteration; all may render identically, so every rendered symbol must show its semantic kind, while single `\` remains available for operators such as `A \ b`.**
