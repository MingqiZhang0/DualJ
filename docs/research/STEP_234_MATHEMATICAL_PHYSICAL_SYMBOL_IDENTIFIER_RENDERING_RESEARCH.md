# Step 234 — Mathematical / Physical Symbol Identifier & Rendering Constitution

Status: research complete; candidate normative constitution

Decision: `STEP_234_MATHEMATICAL_SYMBOL_IDENTIFIER_RENDERING_GO`

This document extends the frozen Step 233 lexical-scope and binding-resolution
authority. It does not implement a lexer, parser, source producer, editor,
renderer, place model, iteration execution model, CFG, SSA, backend change, or
public-contract change.

The central result is:

> DualJ resolves exact source semantics before mathematical presentation.
> `psi` and `\\psi` are different names. `\\psi_{0}` is an independent
> mathematical variable, `\\psi_[0]` is an element reference through the base
> binding `\\psi`, and `\\psi_(0)` is an iteration reference through that base.
> The three mathematical occurrences may deliberately render as the same
> `ψ₀`, so every rendered `\\` occurrence carries an explicit semantic-kind
> label. Rendered equality is never semantic equality.

## 1. Repository audit

The required repository-reality audit was run before design work:

    repository          /home/mingqi-zhang/dev/projects/DualJ
    branch              feat/duj-dialect-bootstrap
    campaign-start HEAD f7805cd3ba9f20d99fcbca1656af20aed3906091
    tracking status     ahead of origin by 11 commits

`git diff --check` was clean. No `AGENTS.md` exists in the repository. The
source, semantic, test, research, hidden `.agents`, and hidden `.codex` trees
were searched with `rg`; no additional repository-specific instruction was
found.

The worktree contained these pre-existing untracked user documents:

    docs/DUALJ_MANY_BODY_SYSTEMS_RESEARCH.md
    docs/DUALJ_MATHEMATICAL_PHYSICAL_SYMBOL_IDENTIFIER_AND_RENDERING_CONSTITUTION.md
    docs/DUALJ_ULTIMATE_PRODUCT_BLUEPRINT_V1_1.md
    docs/DUALJ_ULTIMATE_PRODUCT_BLUEPRINT_V1_2.md

During the research the user renamed the former
`DUALJ_ULTIMATE_PRODUCT_BLUEPRINT_V1_1(1)(1).md` file to
`DUALJ_ULTIMATE_PRODUCT_BLUEPRINT_V1_2.md`; repository reality above records
the resulting name. This research did not modify, rename, stage, or commit any
of those user files. The mathematical-symbol constitution was read as a
user-authored design note consistent with the authority in the Step 234
mission; this report does not replace or edit that file.

The required baselines passed without test changes:

    cmake --build build --target check-dualj-lexical-resolution -j2
    SOURCE_LEXICAL_RESOLUTION_TESTS_PASS
      assertions=1114 fixtures=3 formal_law_certificates=64

    cmake --build build --target check-dualj-source-results -j2
    SOURCE_SYNTAX_TESTS_PASS cases=12
    SOURCE_LEXICAL_RESOLUTION_TESTS_PASS
      assertions=1114 fixtures=3 formal_law_certificates=64
    SOURCE_RESULT_PRODUCER_TESTS_PASS
      assertions=296 fixtures=10 branch_join_certificates=25
      iteration_authority_cases=4 loop_lexical_scope_cases=11
      assignment_transfer_cases=7 type_resolution_cases=6
      lexical_integration_cases=12

    cmake --build build --target check-dualj-semantics -j2
    RESULT_PROJECTION_INTEGRATION_PASS

## 2. Frozen user authority

The following are inputs to this research, not alternatives considered here:

1. A single `\` remains operator syntax, canonically `x = A \ b` for linear
   left division / solving `A*x = b`.
2. A double `\\` introduces mathematical or physical symbol syntax.
3. Ordinary and mathematical names are distinct: `psi != \\psi`.
4. The mechanism is general and may not be hard-coded to `psi` or lowercase
   Greek.
5. `\\psi_{0}` and `\\psi_{1}` are independent variables with distinct
   `BindingId` values.
6. `\\psi_[0]` is an element reference of base `\\psi` and does not receive a
   fresh lexical binding.
7. `\\psi_(0)` is an iteration reference of base `\\psi`, not an array index
   and not the independent variable `\\psi_{0}`.
8. `\\psi_{0}`, `\\psi_[0]`, and `\\psi_(0)` render with identical
   mathematical content `ψ₀`.
9. Every rendered `\\` occurrence shows an explicit semantic kind, such as
   `[VARIABLE]`, `[ELEMENT]`, or `[ITERATION]`; color is insufficient.
10. Semantic kind is not value/data type.
11. Source semantics and lexical resolution precede presentation.
12. Source spelling remains authoritative and recoverable.
13. The editor renderer is not a compiler dependency.

Step 234 may extend Step 233 but may not revise nearest sequential lookup,
`BindingId` authority, assignment introduction, scope/shadow rules,
`BindingId != ValueInstanceId`, `LexicalScopeId != CleanupScopeId`, Copy/Move
authority, lifetime/cleanup authority, or the public-contract firewall.

## 3. Existing lexer and parser audit

### 3.1 Current implementation facts

`SourceSyntax.h` and `SourceSyntax.cpp` were read completely.

The current token set includes ordinary identifiers, numbers, keywords,
parentheses, comma, colon, semicolon, arrow, assignment, arithmetic slash, and
several comparison operators. It has no token for:

- single backslash;
- double-backslash mathematical commands;
- square brackets;
- braces;
- a mathematical suffix;
- string, raw-string, doc-comment, or index-access syntax.

The current lexer:

- skips spaces, tabs, and carriage returns;
- emits newlines;
- consumes `#` through the end of the line before token recognition;
- recognizes ASCII ordinary identifiers with
  `[A-Za-z_][A-Za-z0-9_]*` behavior;
- emits each unrecognized byte as `Unknown` plus `UnknownCharacter`.

Consequently, current `A \ b` produces an unknown-character diagnostic at the
backslash. Current `\\psi` produces two unknown backslashes followed by an
ordinary `psi` token. This is repository evidence of missing syntax, not a
conflict between the proposed forms.

The parser presently accepts only an ordinary `Identifier` as:

- function name;
- parameter name;
- `for` binder;
- identifier expression;
- call callee;
- typed declaration target;
- plain assignment target.

`SourceSyntaxNode::text` stores one string spelling. There is no structural
`IndexAccess` or `Place` node in production. Step 231 freezes that indexing and
mutation expressions normally produce `Unit`, but no source indexing grammar
or element-place producer currently implements that rule.

### 3.2 Safe extension strategy

The current lexer can be extended safely with exact longest-match handling:

1. inspect a backslash run before the generic unknown-character path;
2. recognize exactly two adjacent backslashes followed immediately by a
   valid command-name start as `MathematicalSymbolCommand`;
3. recognize exactly one backslash as `LeftDivide`;
4. diagnose every other backslash run as one malformed token/run;
5. never reinterpret a malformed run as a sequence of valid operators or
   identifiers.

The parser, not the renderer and not the lexical resolver, then owns the
mutually exclusive tight suffix productions. Brackets/braces and the
underscore need structural tokens, but no lexer mode is required for v0.
Token-span adjacency is sufficient to enforce the no-whitespace rule.

### 3.3 Required byte-sequence audit

| Source bytes | Current result | Candidate v0 result |
|---|---|---|
| `\` | unknown character | `LeftDivide` token; expression parser later requires operands |
| `\\` | two unknown characters | malformed/incomplete mathematical introducer |
| `A \ b` | unknown `\` | binary left-division expression |
| `\\psi` | two unknowns + ordinary `psi` | mathematical command `psi` |
| `\\psi_{0}` | unknowns and punctuation | independent mathematical variable |
| `\\psi_[0]` | unknowns and punctuation | mathematical element reference |
| `\\psi_(0)` | unknowns and ordinary call-like pieces | mathematical iteration reference |
| `\` at line end | unknown | left-division token followed by missing-RHS diagnostic; not continuation |
| `\\ psi` | unknowns + ordinary `psi` | invalid incomplete introducer; never an alias for `\\psi` |
| `\\\psi` | three unknowns + `psi` | one invalid backslash-run diagnostic |
| `\\\\psi` | four unknowns + `psi` | one invalid backslash-run diagnostic |
| `x = A \ \\psi` | multiple unknowns | left division with mathematical-variable RHS |

This longest-match rule prevents both a single `\` from stealing the first byte
of `\\psi` and a malformed longer run from being split into apparently valid
constructs.

### 3.4 Comments and future literals

In the existing `#` line-comment state, `\\psi` is comment text and creates no
mathematical occurrence. Production has no strings, raw strings, block
comments, or doc comments today. Any future literal/comment mode must consume
its contents before mathematical-command recognition; `\\psi` inside those
regions is text unless that future literal grammar explicitly defines an
interpolation submode. Step 234 does not invent such interpolation.

## 4. Step 233 compatibility audit

The Step 233 research and implementation records and all three Source
components were read completely. The frozen pipeline is:

    source text
        -> structural SourceSyntax
        -> SourceLexicalResolutionResult
             identifier/callee/assignment target -> declaration/BindingId
        -> BindingId-keyed SourceResultProducer state
        -> canonical ownership/result authorities

`SourceLexicalResolutionResult`, not a spelling map and not
`SourceResultProducer`, is the binding-resolution authority. Its scopes,
declarations, resolutions, and callable-symbol IDs are deterministic
side-table facts over syntax.

The current resolver's
`unordered_map<std::string, LexicalDeclarationId>` is explicitly documented as
a per-scope spelling index after uniqueness is established. It does not
allocate `BindingId`, decide traversal order, or serve as semantic identity.
The Step 233 implementation also removed the result producer's former
name-keyed semantic state. Therefore replacing that private lookup key with a
tagged structured key is an additive migration, not a rejection of Step 233.

Required compatibility results:

- `\\psi` enters the same parameter/explicit/implicit declaration machinery as
  an ordinary variable, but under a mathematical name key.
- `\\psi_{0}` enters that machinery under a different mathematical name key
  and receives its own `BindingId`.
- `\\psi_[0]` resolves only the base key for `\\psi`, then constructs an
  element projection/place candidate. It does not invoke implicit-first-binding
  on the complete occurrence.
- `\\psi_(0)` resolves only the base key for `\\psi`, then constructs an
  iteration-reference fact. Its storage, history, and execution meaning remain
  deferred.
- Every downstream value read or assignment continues to consume the
  `BindingId` or base `BindingId` produced by lexical resolution.

No path may pass presentation spelling or a rendered glyph to the Step 233
lookup.

### 4.1 Public-contract, policy, and backend firewalls

Mathematical source spelling is local source identity and presentation
metadata. It does not change function result ownership, parameter access,
lifetime, cleanup, numeric contract, or any other caller-visible CCIR fact.
Step 234 needs no public schema or serialization version change.

`.policy` cannot change ordinary-versus-mathematical name distinction,
identity-subscript equality, VARIABLE/ELEMENT/ITERATION classification, base
lookup, kind-label presence, or source recovery. Editor badge styling is an
editor preference, not execution policy, and therefore also does not belong in
`.policy`.

MLIR/LLVM/backend/runtime layers consume already-resolved values, places,
types, and operations. They do not consume LaTeX commands, rendered glyphs, or
kind badges. A future debug-information bridge may retain source spelling and
spans as nonsemantic debug metadata; that exception grants no backend lookup
or language authority.

## 5. Terminology

The recommended occurrence-axis term is `MathematicalSymbolUseKind`, with
exact conceptual values:

    VARIABLE
    ELEMENT
    ITERATION

This term is narrow enough not to collide with `SourceSyntaxKind`,
`SourceLexicalUseKind`, declaration kind, value type, ownership, or loop
iteration authority.

Definitions:

- mathematical symbol command: the tight source prefix `\\` plus a validated,
  case-sensitive catalog command, such as `\\psi`;
- mathematical name: a declaration-capable independent name consisting of a
  command and an optional identity subscript;
- identity subscript: the `_{...}` portion that participates in independent
  binding identity;
- mathematical element reference: `_[...]` applied to a base mathematical
  name, producing an element projection/place candidate;
- mathematical iteration reference: `_(...)` applied to a base mathematical
  name, producing an iteration-coordinate reference;
- presentation descriptor: renderer-neutral post-classification data for an
  editor; it is not syntax or identity authority;
- value type: `Int64`, `State`, `Complex<Float64>`, and similar data/type facts,
  independent of `MathematicalSymbolUseKind`.

“Reference kind type” and “symbol type” are rejected terminology because they
confuse the occurrence axis with the value/type axis.

`MathematicalIterationReference` is also distinct from the existing
`SourceIterationAuthority`. The latter answers what element a `for` loop
receives from an iterable. The former is the new `_(...)` source category.

## 6. Lexical grammar candidates

### 6.1 Candidate 1: flattened raw strings

Store `"\\\\psi_{0}"`, `"\\\\psi_[0]"`, and `"\\\\psi_(0)"` as strings and
switch on suffix text in later layers.

This preserves bytes but makes declaration versus projection a convention in
every consumer, encourages whole-spelling lookup, and makes the current string
map look authoritative. It is rejected.

### 6.2 Candidate 2: arbitrary LaTeX command grammar

Accept `\\` followed by any TeX control word and let a renderer or package
decide whether it is a symbol.

This makes installed rendering libraries affect language validity, admits
operators such as `\\sum` as variables, prevents stable headless behavior, and
imports an open-ended macro language. It is rejected.

### 6.3 Candidate 3: structured grammar plus a fixed versioned catalog

Recognize a general command shape, validate it against a frontend-owned
classification registry, parse one of three mutually exclusive suffix forms,
and create structured source nodes. This is the recommended v0 design.

Candidate v0 grammar, shown as source bytes:

    ascii-letter       ::= "A"..."Z" | "a"..."z"
    digit              ::= "0"..."9"
    nonzero-digit      ::= "1"..."9"
    decimal-label      ::= "0" | nonzero-digit digit*
    command-name       ::= ascii-letter+
    double-backslash   ::= U+005C U+005C
    math-command       ::= double-backslash command-name
    identity-suffix    ::= "_{" decimal-label "}"
    element-suffix     ::= "_[" decimal-label "]"
    iteration-suffix   ::= "_(" decimal-label ")"

    math-variable      ::= math-command identity-suffix?
    math-element       ::= math-command element-suffix
    math-iteration     ::= math-command iteration-suffix

All bytes from the first backslash through the suffix closer, when present,
must be contiguous. The grammar permits at most one suffix and does not permit
an identity subscript followed by element/iteration syntax in v0.

Leading zeroes are rejected except for the single label `0`. Thus `_{00}` does
not create an unresolved canonicalization question. Signs, whitespace,
operators, nested braces, symbolic labels, and expressions are outside v0.

### 6.4 V0 vocabulary strategy

V0 uses a fixed, versioned, compiler-frontend catalog, not a renderer provider,
plugin, project policy, or arbitrary TeX installation. A registry entry owns:

    exact case-sensitive command spelling
    stable MathematicalSymbolId
    language classification
    renderer-neutral presentation symbol ID

The v0 `MathematicalIdentifier` class contains the classic Greek identifier
commands needed to prove a general mechanism:

    alpha beta gamma delta epsilon varepsilon zeta eta theta vartheta
    iota kappa varkappa lambda mu nu xi rho varrho sigma varsigma tau
    upsilon phi varphi chi psi omega

    Gamma Delta Theta Lambda Xi Pi Sigma Upsilon Phi Psi Omega

This is a family table, not special cases in the parser or resolver. It covers
the mission corpus, including `\\rho`, `\\Gamma`, `\\Sigma`, `\\omega`,
`\\lambda`, `\\psi`, and case variants.

`pi` is deliberately not in the identifier class until the constant/builtin
question is decided. `sum`, `int`, `partial`, `nabla`, `cdot`, and `times` are
non-identifier reserved/operator entries or unsupported commands in v0. The
catalog may grow only through a language-versioned decision that classifies
each new command. V0 does not freeze the complete LaTeX command universe.

## 7. Semantic ontology

The minimum conceptual source/semantic structures are:

    MathematicalName {
        symbol: MathematicalSymbolId
        identitySubscript: optional DecimalIdentityLabel
    }

    MathematicalVariableOccurrence {
        name: MathematicalName
        sourceSpan
        rawSourceSlice
    }

    MathematicalElementReference {
        base: MathematicalName // unsubscripted in v0
        selector: IntegerLiteralSelector
        sourceSpan
        rawSourceSlice
    }

    MathematicalIterationReference {
        base: MathematicalName // unsubscripted in v0
        selector: DecimalIterationLabel
        sourceSpan
        rawSourceSlice
    }

These are conceptual shapes, not frozen C++ names or a request to store
semantic decisions in `SourceSyntaxNode`. Structural syntax retains command,
suffix category, payload, spans, and raw source correspondence. The semantic
side table adds `MathematicalSymbolUseKind` and binding/base-binding
resolution.

An independent binding, an element/place projection, and an iteration
reference are three ontology classes. Sharing a glyph, command, selector, or
value type does not merge them.

## 8. VARIABLE semantics

`\\psi` and `\\psi_{0}` are declaration-capable mathematical names. They may
appear wherever v0 accepts a parameter or variable name:

    function evolve_state(\\psi: State, dt: Float64)
        \\psi
    end

    \\psi = expression
    \\psi: State
    \\psi_{0}: State = initial_state()

Subject to the existing type grammar, they follow Step 233 exactly:

- a parameter introduces a parameter `BindingId` in the callable root;
- an explicit typed declaration introduces a fresh current-scope `BindingId`;
- plain assignment first resolves the nearest visible mathematical name and
  otherwise introduces an implicit mathematical binding in the current scope;
- the RHS/initializer resolves before introduction;
- a same-scope duplicate is invalid;
- an explicit child declaration may shadow an outer identical mathematical
  name;
- `psi` does not shadow `\\psi` because their keys are unequal.

The identity subscript is part of the name:

    BindingId(\\psi_{0}) != BindingId(\\psi_{1})

Neither is an element of `\\psi`. Assignment to either is ordinary binding
assignment and continues to use canonical Copy/Move and value-state authority.

V0 does not allow mathematical commands as function declaration names. This
keeps the required occurrence-kind vocabulary closed to
VARIABLE/ELEMENT/ITERATION and avoids silently adding a FUNCTION badge or a
mathematical-callable namespace. `function \\psi(...)` is a targeted
unsupported-syntax diagnostic in v0; a later callable-symbol constitution may
add it without changing mathematical variable identity. Passing a
mathematical variable to an ordinary callable, as in `evolve(\\psi)`, is fully
allowed.

## 9. ELEMENT semantics

`\\psi_[0]` parses as a reference whose base mathematical name is `\\psi` and
whose selector is integer literal `0`. It is never a declaration name and
never a spelling passed to `ResolveAssignmentTarget`.

Lexical processing is:

    parse MathematicalElementReference(base=MathName(psi), selector=0)
        -> resolve base MathName(psi) through Step 233
        -> require a runtime BindingId
        -> emit element-reference fact carrying base BindingId and selector

If the base is absent, the result is an unknown-base diagnostic. Merely using
or assigning `\\psi_[0]` cannot implicitly declare `\\psi`.

On a read, the structure is a value projection candidate. On an assignment
target:

    \\psi_[0] = value

it is an element/place mutation candidate and the assignment expression
produces `Unit` if authorized, following Step 231. It does not rebind the base
`BindingId` and does not allocate a `BindingId` for the element spelling.

The repository currently has no source `IndexAccess`/`Place` producer or
mutation kernel for this syntax. Step 234 therefore freezes only the interface:

    resolved base BindingId
    selector syntax/value
    read versus assignment-target context
    element/projection occurrence kind
    source span

Until a place/index authority exists, production analysis must diagnose a
specific element projection/mutation semantics-unavailable result. It must not
fall back to implicit binding or ordinary assignment.

Why `_[...]` rather than `[...]`: the underscore explicitly requests
mathematical subscript presentation while the brackets classify an element
selector. It makes the source distinction from identity `_{...}` and future
ordinary indexing visible. Downstream element semantics should reuse the same
future `IndexAccess`/`Place` authority as `A[i]`; `_[...]` contributes
mathematical presentation metadata, not a second mutation model.
`\\psi[0]` is not a v0 alias and remains deferred/invalid.

V0 permits only a nonnegative canonical decimal literal selector. `_[i]`,
`_[i + 1]`, `_[1:N]`, multi-index, and nested projection are deferred.

## 10. ITERATION semantics boundary

`\\psi_(0)` parses as `MathematicalIterationReference` with base `\\psi` and a
decimal iteration label `0`. The frozen facts are:

- its use kind is ITERATION;
- it differs from VARIABLE and ELEMENT;
- it is not an array index;
- it resolves the base `\\psi` binding;
- its selector is preserved separately;
- it may render as the same `ψ₀` as the other categories;
- it is not a declaration name;
- it never creates an implicit binding for either the occurrence or its base.

V0 treats `0` as a syntactic iteration label, not a runtime expression, call
argument, SSA version, array index, or automatically retained history slot.
`\\psi_(n)` and all symbolic/expression selectors are invalid in v0 and
deferred.

The following remain deliberately unfrozen:

- whether an iteration reference is assignable;
- whether versions are written declaratively or generated automatically;
- storage and history retention;
- lifetime and cleanup;
- whether it corresponds to SSA, a logical generation, temporal state, solver
  iteration, or another version coordinate;
- loop interaction;
- dynamic versus compile-time materialization.

Accordingly, `\\psi_(0) = value` may be parsed as an iteration-target shape for
precise diagnostics, but v0 semantic production rejects it with
`IterationReferenceAssignmentSemanticsUnavailable`. `\\psi_(0): State` is not
a declaration. Rvalue iteration references similarly retain a resolved base
fact and report execution semantics unavailable.

This deferment does not block source structure. The syntax is unambiguous, its
base lookup is complete, and every future ontology listed above must consume
the already-classified iteration reference rather than reinterpret parentheses
as a call or index.

## 11. Name-key design

The lexical key must be a tagged structured value:

    LexicalNameKey =
        OrdinaryName(exact ordinary spelling)
      | MathematicalName(
            MathematicalSymbolId,
            optional DecimalIdentityLabel)

Required examples:

    key(psi)
      = OrdinaryName("psi")

    key(\\psi)
      = MathematicalName(SymbolId::psi, none)

    key(\\psi_{0})
      = MathematicalName(SymbolId::psi, DecimalIdentityLabel(0))

    key(\\psi_{1})
      = MathematicalName(SymbolId::psi, DecimalIdentityLabel(1))

The key comes from validated source structure. It is neither rendered Unicode,
LaTeX output, nor a raw whole-occurrence string. Raw spelling and source span
remain separate records for source copying and diagnostics.

Because v0 has no command aliases, catalog interning does not normalize
different source commands together. Case remains in the symbol ID.
`SymbolId::psi != SymbolId::Psi`.

An implementation may hash/serialize this variant for a per-scope index, but
the typed equality above is authority. It is valid to replace
`unordered_map<std::string, LexicalDeclarationId>` with
`unordered_map<LexicalNameKey, LexicalDeclarationId>` or an interned typed-key
equivalent. It is invalid to keep a display string such as `"ψ₀"` as the key.

`\\psi_[0]` and `\\psi_(0)` do not have independent declaration keys. Both
perform base lookup with:

    MathematicalName(SymbolId::psi, none)

The element or iteration selector remains in its reference structure and does
not participate in base-binding lookup.

## 12. BindingId interaction

The Step 233 relation becomes:

    LexicalNameKey
        -> LexicalDeclarationId
        -> optional BindingId or CallableSymbolId

For v0 mathematical variable names:

- parameter, explicit variable, implicit variable, and loop binder positions
  may allocate ordinary Step 233 `BindingId` values;
- mathematical spelling does not create a new kind of binding ID;
- binding identity is allocated per declaration, never derived from symbol ID
  or subscript;
- shadowing creates a fresh `BindingId` only under existing Step 233 rules;
- reassignment preserves the resolved `BindingId`.

For element and iteration references:

    occurrence -> base LexicalDeclarationId -> base BindingId
               + retained reference selector/kind

There is no “element BindingId” or “iteration BindingId” in Step 234.
Downstream place/version authorities may create their own strongly typed IDs
if later required; they may not counterfeit a lexical declaration ID.

`BindingId` remains distinct from `ValueInstanceId`, `StorageObjectId`,
`CleanupScopeId`, `StagingId`, a view, a place, and a presentation occurrence.
Reassignment, mutation, projection, and version selection therefore cannot be
made equivalent by name shape.

## 13. Place and index integration

The expected future composition is:

    MathematicalElementReference
        base lexical resolution -> BindingId
        base binding state       -> ValueInstance/type evidence
        selector                 -> index-expression evidence
        place authority          -> optional Place/projection fact
        read context             -> value access
        assignment context       -> mutation

Step 234 does not assert that every base type is indexable, every index is in
range, every projected value is mutable, or every view can outlive its base.
Those belong to type, place, mutation, ownership, and lifetime authorities.

For `\\psi_[0] = value` the lexical resolver resolves the base, not a target
name. The place authority later decides target legality. A valid mutation
changes the storage/value reachable through the base according to its
authority; it does not rebind `BindingId(\\psi)` unless a separate language
operation explicitly says so.

This interface is compatible with the frozen distinctions:

    Binding
    ValueInstance
    StorageObject
    View/dependent projection
    Place
    mutation

It does not invent a conflicting identity model.

## 14. Rendering pipeline

The mandatory one-way architecture is:

    raw SourceBuffer
        -> lexer tokens with exact spans
        -> structured SourceSyntax
        -> mathematical occurrence classification
        -> SourceLexicalResolutionResult
             independent BindingId or base BindingId
        -> semantic/presentation projection
        -> renderer-neutral MathematicalPresentation
        -> editor LaTeX/typographic adapter
        -> rendered glyph plus explicit kind label

The presentation input must come from the post-classification frontend side
table, not from reparsing text in the editor and not from parser shape alone.
Parser syntax is sufficient to know delimiters, but the semantic side table is
the single place that can provide classification, valid catalog entry,
binding/base-binding relation, and diagnostics consistently.

A conceptual descriptor may contain:

    occurrence identity
    MathematicalSymbolId / presentation-symbol ID
    mathematical subscript presentation atoms
    MathematicalSymbolUseKind
    source span and raw-source correspondence
    optional resolved BindingId
    optional resolved base BindingId

Exact struct names and ABI are deferred. The descriptor is compiler-internal
or language-server data, not public CCIR. The editor maps the presentation
symbol ID to `\psi` or another renderer input. The compiler does not link
KaTeX, MathJax, TeX, or another rendering engine.

Forbidden architectures include:

    source -> Unicode/LaTeX -> spelling lookup
    source -> editor parser -> compiler identity
    presentation string -> SourceLexicalResolutionResult
    glyph equality -> rename/reference equivalence

The compiler, CLI, tests, and CI remain complete without any editor.

## 15. Many-to-one rendering law

Define:

    Parse  : SourceOccurrence -> SemanticSymbolStructure
    Resolve: SemanticSymbolStructure -> ResolutionFact
    Present: SemanticOccurrenceFact -> MathematicalPresentation
    Render : MathematicalPresentation -> VisibleMathematics

For the required corpus:

    Render(Present(\\psi_{0})) = ψ₀
    Render(Present(\\psi_[0])) = ψ₀
    Render(Present(\\psi_(0))) = ψ₀

while:

    Parse(\\psi_{0}) != Parse(\\psi_[0])
    Parse(\\psi_{0}) != Parse(\\psi_(0))
    Parse(\\psi_[0]) != Parse(\\psi_(0))

Therefore `Render` is intentionally non-injective. No inverse from glyphs to
source or semantics exists. In particular:

    Resolve(Render(x))

is undefined as a compiler-correctness operation.

The kind badge does not make rendering injective for the compiler; it makes
the human-facing view semantically readable. Source recovery still uses source
metadata, not OCR or reverse LaTeX generation.

## 16. Editor semantic-kind requirement

Every supported mathematical-symbol occurrence displays its kind immediately
after the rendered mathematical portion:

    ψ₀ [VARIABLE]
    ψ₀ [ELEMENT]
    ψ₀ [ITERATION]

This applies to declarations, assignment targets, parameter occurrences,
reads, arguments, diagnostics, and other code occurrences. The badge is
occurrence classification, not value type:

    ψ₀ [ELEMENT]    Complex<Float64>

The exact badge/chip typography is editor design. The following are semantic
requirements:

- the text label is present in rendered-code mode;
- it is not conveyed only by color, font, or glyph;
- it is associated with the occurrence's source span;
- invalid/unresolved occurrences still expose the parsed kind where possible,
  plus the diagnostic;
- plain-text and accessibility fallbacks preserve the label.

Suggested fallbacks include:

    ψ₀ <ELEMENT>

or:

    \\psi_[0] [ELEMENT]

A screen reader should announce symbol, subscript, kind, and optionally type,
without relying on visual styling.

## 17. Copy, refactor, diagnostics, and formatter behavior

### 17.1 Source recovery and copy

`Copy as source` copies the exact source-buffer slice for the occurrence, or a
formatter-authorized source spelling derived from the structured syntax:

    copy-source(ψ₀ [ELEMENT])   -> \\psi_[0]
    copy-source(ψ₀ [VARIABLE])  -> \\psi_{0}
    copy-source(ψ₀ [ITERATION]) -> \\psi_(0)

It never copies only `ψ₀` and never substitutes another equal presentation.
`Copy rendered mathematics` is a distinct optional command and may produce
`\psi_{0}` or Unicode. It is not executable source copy.

### 17.2 Rename and navigation

Rename operates on resolved declaration identity:

- renaming independent `\\psi_{0}` follows only its `BindingId` references;
- it does not rename `\\psi_[0]` or `\\psi_(0)`;
- renaming base `\\psi` updates its ordinary variable uses and the base
  components of element/iteration references resolved to that `BindingId`;
- renaming ordinary `psi` never renames `\\psi`;
- glyph similarity or presentation equality is ignored.

Go-to-definition from ELEMENT or ITERATION goes to the resolved base
declaration and identifies the occurrence kind. Find-references can expose base
references grouped by VARIABLE/ELEMENT/ITERATION without merging independent
subscript bindings.

### 17.3 Hover, diagnostics, and debug dumps

Hover and diagnostics retain:

    rendered math
    MathematicalSymbolUseKind
    exact source spelling
    source span
    independent BindingId or base BindingId when available
    selector/identity label
    value type when known

A sufficient conceptual diagnostic is:

    ψ₀ [ELEMENT]
    source: \\psi_[0]
    base binding: ...

A message containing only “error in ψ₀” is insufficient when visually equal
occurrences coexist. Underlines map to the raw source span even when the editor
draws a virtual mathematical surface.

Debug dumps must use a lossless form such as:

    kind=ELEMENT source="\\psi_[0]" base-name=Math(psi)
    selector=0 base-binding=7 span=...

### 17.4 Semantic highlighting, search, cursor, and Git

Semantic token classes may distinguish mathematical variable, element, and
iteration occurrences, but color never replaces the textual kind.

Cursor/selection maps the rendered occurrence and badge to the original source
range. Focus may temporarily reveal raw source, but may not mutate it merely by
entering rendered mode.

Text search continues to search source bytes. A semantic search may additionally
search `MathematicalSymbolId`, kind, or binding. Search over rendered `ψ₀` may
return all visible matches only if results retain their distinct source/kind
metadata.

Git diffs operate on `.duj` source. Editor decorations must preserve a stable
mapping from each rendered occurrence to its source hunk so review can reveal
`_{0}` versus `_[0]` versus `_(0)`.

### 17.5 Formatter firewall

The formatter may change ordinary layout but may not use presentation equality
as a rewrite rule. In particular it may not perform:

    \\psi_[0] -> \\psi_{0}
    \\psi_(0) -> \\psi_{0}
    psi       -> \\psi

V0 mathematical occurrences contain no internal whitespace, so formatting
preserves their tight spelling. A source printer operates from semantic syntax
category, never from the rendered LaTeX string.

## 18. Operator firewall

Single `\` and double `\\` are disjoint by exact byte-run recognition:

    x = A \ b
    x = A \ \\psi

The first backslash in `\\psi` may not be consumed as left division. Conversely
`A \ b` may not be treated as an incomplete mathematical command.

The candidate parser gives `LeftDivide` an operator-table entry separate from
`MathematicalSymbolCommand`. Its exact precedence and numerical type authority
belong to the operator/numerics gate; a compatible candidate is the existing
multiplicative precedence family. This open numerical detail does not affect
lexical coexistence.

V0 accepts whitespace around `\` and the formatter should print it. Exact
single-backslash tokenization does not rely on whitespace, so `A\b` can be
diagnosed or accepted later by general operator style without changing the
`\\` longest-match rule.

## 19. Reserved mathematical constructs

Not every TeX-like command is a variable. The source frontend owns a versioned
classification:

    MathematicalIdentifier
    MathematicalOperator
    ReservedMathematicalConstruct
    Unsupported

V0 decisions:

| Command | Classification |
|---|---|
| `\\psi`, `\\Psi`, catalog Greek names | MathematicalIdentifier |
| `\\cdot`, `\\times` | MathematicalOperator / not yet supported as source operator |
| `\\sum`, `\\int` | ReservedMathematicalConstruct / not a variable |
| `\\partial`, `\\nabla` | ReservedMathematicalConstruct pending derivative/operator constitution |
| `\\pi` | Reserved pending builtin-constant decision; not a user variable in v0 |
| unknown command | UnsupportedMathematicalCommand |

The parser recognizes the general command shape, but validation/classification
determines whether a name-capable production is legal. The editor renderer,
installed fonts, LaTeX packages, `.policy`, and backend cannot reclassify it.

Future context-sensitive operator notation may consume entries from the same
language registry, but must not make an operator a declaration-capable name by
renderer accident.

## 20. Whitespace and escaping

V0 mathematical identifier spelling is tight. Direct verdicts:

| Compared forms | V0 relationship |
|---|---|
| `\\psi` vs `\\ psi` | not synonymous; second is invalid |
| `\\psi_{0}` vs `\\psi _{0}` | not synonymous; second is invalid |
| `\\psi_{0}` vs `\\psi_ {0}` | not synonymous; second is invalid |
| `\\psi_[0]` vs `\\psi_ [0]` | not synonymous; second is invalid |
| `\\psi_(0)` vs `\\psi_ (0)` | not synonymous; second is invalid |

No comment or newline may split a mathematical occurrence. Whitespace remains
legal outside it according to ordinary expression grammar.

There is no source escaping layer for mathematical commands in code. Two
backslashes are literal source bytes that introduce the construct. In the
existing `#` comment, the bytes are text. Future string/raw/doc-comment
lexical states shield the sequence and define their own escape rules.

Incomplete delimiter, unknown command, malformed label, illegal whitespace,
and invalid backslash run need distinct source diagnostics and exact spans.

## 21. Unicode-source policy

Raw Unicode mathematical source aliases are not supported in v0:

    ψ = value        // not an alias for \\psi
    ψ₀ = value       // not an alias for any of the three source forms

Because the current ASCII lexer also lacks Unicode identifier rules, these
forms receive unsupported/unknown-source diagnostics rather than silently
entering the ordinary namespace. A later Unicode-source constitution may add
new names or explicit aliases, but it must decide normalization,
confusables, source recovery, operator classification, and whether aliases are
semantic equality. Step 234 grants no alias.

The editor may display Unicode glyphs. Presentation Unicode is not Unicode
source.

## 22. Case sensitivity and canonicalization

Mathematical command names are case-sensitive:

    MathName(psi) != MathName(Psi)
    MathName(gamma) != MathName(Gamma)

No renderer case folding, glyph fallback, font substitution, Unicode
normalization, or spoken-name similarity can change the key.

V0 has no aliases. Future commands such as `epsilon` and `varepsilon` remain
different symbol IDs unless a later language constitution explicitly declares
semantic aliasing. Similar or even identical glyphs do not provide that
authority.

Formal principle:

    VisualEquivalent(a, b) does not imply NameKey(a) = NameKey(b)

## 23. Adversarial corpus

### 23.1 Ordinary versus mathematical

    psi = 1
    \\psi = 2

Two declarations, two `LexicalNameKey` values, and two `BindingId` values.

### 23.2 Independent variables

    \\psi_{0} = initial_state()
    \\psi_{1} = evolved_state()

Two independent mathematical bindings.

### 23.3 VARIABLE, ELEMENT, and ITERATION

    \\psi_{0}
    \\psi_[0]
    \\psi_(0)

Conceptual editor:

    ψ₀ [VARIABLE]
    ψ₀ [ELEMENT]
    ψ₀ [ITERATION]

The first resolves its independent binding. The latter two resolve the base
`\\psi` and retain distinct reference structures.

### 23.4 Left division and mixed expression

    x = A \ b
    y = A \ \\psi

The operator token and mathematical-command token are disjoint. Numerical
left-division authorization is downstream.

### 23.5 Mathematical parameters and collisions

    function f(\\psi: State)
        evolve(\\psi)
    end

    function g(psi: State, \\psi: State)
        combine(psi, \\psi)
    end

The first parameter is a normal parameter `BindingId` under a mathematical
name. The second function has two legal distinct parameter keys.

### 23.6 Child shadow

    \\psi = initial_state()
    if cond
        \\psi: State = branch_state()
        use(\\psi)
    end
    use(\\psi)

The explicit child declaration shadows only the outer mathematical name and
receives a fresh `BindingId`. It does not shadow ordinary `psi`.

### 23.7 Element assignment

    \\psi_[0] = value

This resolves base `\\psi`, constructs an element/place target, and never
performs implicit first binding. Current execution semantics report a narrow
place/mutation-unavailable diagnostic.

### 23.8 Case and reserved command

    \\psi
    \\Psi
    \\sum

The first two are distinct name keys. The third is rejected as a reserved
mathematical construct, not admitted as a variable.

### 23.9 Scientific forms

    \\rho
    \\rho_{0}
    \\Gamma
    \\Sigma
    \\omega
    \\lambda

All use the same catalog/key machinery. Their domain conventions do not add
grammar or semantics.

## 24. Required semantic decision table

| Source | Parse category | Binding identity | Base binding | Rendered math | Kind badge | Assignable? | Declaration-capable? |
|---|---|---|---|---|---|---|---|
| `psi` | ordinary identifier | own Step 233 `BindingId` when declared | — | `psi` | none | yes, ordinary rules | yes |
| `\\psi` | mathematical variable | own Step 233 `BindingId` when declared | self | `ψ` | VARIABLE | yes, ordinary rules | yes |
| `\\psi_{0}` | mathematical variable with identity label 0 | own independent `BindingId` | self | `ψ₀` | VARIABLE | yes, ordinary rules | yes |
| `\\psi_{1}` | mathematical variable with identity label 1 | own independent `BindingId`, distinct from label 0 | self | `ψ₁` | VARIABLE | yes, ordinary rules | yes |
| `\\psi_[0]` | mathematical element reference | no fresh `BindingId` | resolve `BindingId(\\psi)` | `ψ₀` | ELEMENT | conditionally through future Place authority; unavailable now | no |
| `\\psi_[1]` | mathematical element reference | no fresh `BindingId` | resolve `BindingId(\\psi)` | `ψ₁` | ELEMENT | conditionally through future Place authority; unavailable now | no |
| `\\psi_(0)` | mathematical iteration reference | no fresh `BindingId` | resolve `BindingId(\\psi)` | `ψ₀` | ITERATION | DEFERRED; rejected/unavailable in v0 | no |
| `\\psi_(1)` | mathematical iteration reference | no fresh `BindingId` | resolve `BindingId(\\psi)` | `ψ₁` | ITERATION | DEFERRED; rejected/unavailable in v0 | no |
| `A \ b` | binary left-division expression | ordinary resolution of `A` and `b` | — | source/operator presentation | none | not an assignment target | no |

“Assignable” for ELEMENT is not unconditional permission. It means the syntax
is an assignment-target category whose legality must be proven by type,
place/index, mutation, ownership, and lifetime authorities.

## 25. Formal laws

### Law 1 — ordinary/math distinction

    OrdinaryName("psi") != MathematicalName(SymbolId::psi, none)

### Law 2 — independent identity subscript

    MathematicalName(psi, 0) != MathematicalName(psi, 1)

Distinct legal declarations allocate distinct `BindingId` values.

### Law 3 — projection distinction

    Variable(MathName(psi, 0))
      != Element(MathName(psi, none), 0)

### Law 4 — iteration distinction

    Variable(MathName(psi, 0))
      != Iteration(MathName(psi, none), 0)

### Law 5 — element/iteration distinction

    Element(base, i) != Iteration(base, i)

### Law 6 — rendering is many-to-one

It may hold that:

    Render(a) = Render(b)

while:

    SemanticStructure(a) != SemanticStructure(b)

### Law 7 — rendering cannot feed resolution

No compiler-correctness path may depend on:

    Resolve(Render(x))

### Law 8 — source recoverability

For an unmodified v0 occurrence:

    CopyAsSource(RenderedOccurrenceWithMetadata(x))
      = SourceBuffer.slice(SourceSpan(x))

After formatter-authorized layout changes:

    Parse(CopyAsSource(x)) = Parse(original x)

and the mathematical use kind is unchanged.

### Law 9 — base lookup independence

    BaseLookup(Element(base, selector))   = Lookup(base)
    BaseLookup(Iteration(base, selector)) = Lookup(base)

The selector is not part of either lookup key.

### Law 10 — declaration/projection separation

    AllocatesLexicalBinding(VariableDeclaration(name)) = true
    AllocatesLexicalBinding(Element(base, selector))    = false
    AllocatesLexicalBinding(Iteration(base, selector))  = false

### Law 11 — visual equivalence has no identity force

    VisualEquivalent(a, b)
      does not imply LexicalNameKey(a) = LexicalNameKey(b)
      and does not imply BindingTarget(a) = BindingTarget(b)

### Law 12 — authority direction

    SourceSyntax -> SemanticClassification -> Resolution -> Presentation

is allowed. Every reverse edge from Presentation to Resolution is forbidden.

## 26. Prior art

This comparison uses primary or official documentation. It does not claim
that DualJ's exact triad or badge rule is original.

### Julia

Julia's official
[Unicode input table](https://docs.julialang.org/en/v1/manual/unicode-input/)
documents editor/REPL tab completion from LaTeX-like abbreviations to Unicode
characters. Its
[variable-name manual](https://docs.julialang.org/en/v1/manual/variables/)
allows broad Unicode names, parses operators specially, and specifies some
identifier normalizations. Its
[punctuation reference](https://docs.julialang.org/en/v1/base/punctuation/)
defines `\` as left division commonly used for matrix equations.

The useful lesson is that mathematical input assistance and operator grammar
need an explicit lexical boundary. DualJ deliberately differs: `\\psi` remains
authoritative source rather than an input-method abbreviation rewritten to
Unicode, and DualJ v0 performs no visual Unicode alias normalization.

### Isabelle

The official
[Isabelle theory-symbol documentation](https://isabelle.in.tum.de/dist/library/Doc/Isar_Ref/Symbols.html)
uses an ASCII source representation for named non-ASCII symbols and explicitly
leaves presentation to front-end tools. This supports a source/presentation
firewall, though Isabelle's syntax and identity rules are not imported into
DualJ.

### Lean

The official Lean reference for
[syntax and source information](https://lean-lang.org/doc/reference/latest/Notations-and-Macros/Defining-New-Syntax/)
describes identifier syntax with both a raw source substring and a parsed name,
and source metadata used for reconstruction, hover, messages, and interactive
features. This is useful evidence for retaining raw source correspondence
alongside structured names instead of asking a pretty-printer to recover
source.

### Wolfram Language notebooks

Wolfram's official
[InterpretationBox documentation](https://reference.wolfram.com/language/ref/InterpretationBox.html)
separates displayed boxes from the expression used for interpretation and
documents distinct clipboard behaviors. Its
[textual input/output documentation](https://reference.wolfram.com/language/tutorial/TextualInputAndOutput.html.en)
also warns that editing displayed boxes may break their interpretation and
distinguishes raw boxes from their meaning.

This is strong prior art for carrying hidden semantic/source metadata with
typeset presentation. DualJ avoids making editable boxes a compiler input:
the `.duj` source buffer and semantic facts remain authority, with rendering as
a view.

### Typst

The official [Typst math documentation](https://typst.app/docs/reference/math/)
distinguishes code and math syntax and maps named symbols to mathematical
presentation. It illustrates why symbol catalogs and math-specific attachment
syntax must be classified rather than treated as arbitrary text. DualJ does
not adopt Typst's math mode or its meaning for symbol names.

### Lean, Agda, and Unicode theorem-prover practice

Lean's
[source-file reference](https://lean-lang.org/doc/reference/latest/Source-Files-and-Modules/)
and Agda's
[lexical-structure documentation](https://agda.readthedocs.io/en/v2.5.2/language/lexical-structure.html)
show that Unicode identifiers, reserved tokens, and whitespace boundaries
require a language-specific lexical constitution. Their permissive Unicode
choices are evidence against casually inheriting a character class, not a
reason to allow raw Unicode aliases in DualJ v0.

### Language Server Protocol

The official
[Language Server Protocol overview](https://microsoft.github.io/language-server-protocol/)
identifies hover, go-to-definition, and find-references as language-server
features. DualJ should expose these from `BindingId` and occurrence facts.
Protocol transport does not decide semantic identity or rendering.

## 27. Scientific corpus

### 27.1 Quantum state

    function evolve_state(\\psi: State, dt: Float64)
        evolve(\\psi, dt)
    end

    \\psi_{0}: State = initial_state()
    \\psi = \\psi_{0}

    for step in steps
        \\psi = evolve_state(\\psi, dt)
    end

The parameter, independent initial state, and evolving local all use ordinary
Step 233 binding rules. This example intentionally does not use
`\\psi_(step)` because symbolic selectors and iteration assignment are not
frozen.

### 27.2 Density matrix and Green-function names

    \\rho: DensityMatrix = initial_density()
    \\rho_{0}: DensityMatrix = reference_density()
    \\Gamma: Vertex = vertex()
    \\Sigma: SelfEnergy = self_energy()

The physics words do not alter identity. `\\rho` and `\\rho_{0}` are separate
bindings; `\\Gamma` and `\\Sigma` are catalog identifiers rather than operator
commands.

### 27.3 Frequency, coupling, and labels

    \\omega: Frequency = drive_frequency()
    \\lambda: Coupling = coupling()

Momentum labels, tensor indices, spin arrows, `\\rho_{\uparrow}`, and
`\\Gamma_{ij}` remain useful future pressure tests. They do not justify
accepting symbolic or arbitrary TeX subscript payloads in v0.

### 27.4 Triad stress

    observe(\\psi_{0})
    observe(\\psi_[0])
    observe(\\psi_(0))

All can present `ψ₀`, but only the first has its own mathematical-name
`BindingId`. The second needs an index/place projection from the base. The
third needs future iteration-reference execution semantics from the base.

## 28. Compiler and editor corpus

Compiler-facing certificates for a future implementation must prove:

- `psi` and `\\psi` produce unequal name keys and can coexist in one scope;
- `\\psi_{0}` and `\\psi_{1}` receive different `BindingId` values;
- repeated `\\psi_{0}` uses resolve one declaration under Step 233;
- mathematical parameters are parameter declarations;
- `function f(psi, \\psi)` has no collision;
- child explicit mathematical declarations follow the frozen shadow rule;
- ELEMENT and ITERATION resolve the exact base declaration;
- projection/reference uses never create declarations;
- unresolved bases do not become implicit locals;
- single and double backslash tokenization is deterministic;
- callable lookup and assignment-target lookup never receive rendered text;
- `BindingId` remains unequal to `ValueInstanceId` and scope IDs;
- debug order and graph allocation remain deterministic.

Editor-facing certificates/mock facts must prove:

- the triad produces equal mathematical payload and unequal kind labels;
- source spans map each display occurrence back to exact bytes;
- source copy round-trips every category;
- rendered-math copy is a different command;
- rename of independent `\\psi_{0}` excludes element/iteration occurrences;
- rename of base `\\psi` can include base components resolved to that binding;
- hover and diagnostics expose source, kind, span, and binding/base binding;
- semantic highlighting never replaces the label;
- terminal and screen-reader fallbacks retain kind;
- formatting and Git/source diff retain delimiter category.

## 29. Deferred issues

The following are explicit deferrals and do not change the v0 parse or identity
facts:

- complete iteration execution ontology, assignment, history, lifetime,
  storage, SSA/version relations, and loop interaction;
- symbolic iteration labels such as `_(n)`;
- element selectors `_[i]`, expressions, slices, multi-index, and range syntax;
- implementation of ordinary `A[i]`, `IndexAccess`, `Place`, and mutation;
- symbolic/multi-token identity subscripts such as `_{i}`, `_{ij}`,
  `_{n+1}`, and `_{\uparrow}`;
- nested/composed identity plus projection forms;
- arbitrary LaTeX, TeX macros, packages, accents, superscripts, tensors,
  bra-ket syntax, and derivatives;
- raw Unicode source and explicit alias/normalization policy;
- `\\pi` as builtin constant, reserved symbol, or ordinary identifier;
- mathematical function declaration names and the additional occurrence kind
  they would require;
- exact left-division precedence, overload/type rules, and backend lowering;
- generic type syntax such as `Vector<Complex<Float64>>`;
- final renderer library and exact badge UI;
- editor protocol/serialization format;
- module/import/global mathematical-name behavior;
- CFG, SSA, branch joins, loop fixed points, and capture execution.

The typed declaration boundary is nevertheless unambiguous:

    \\psi: VectorFloat64
    \\psi_{0}: State

The colon follows a completed mathematical name. A future generic type parser
owns angle brackets after the colon and cannot be confused with the tight
`_{...}` identity suffix. Current type resolution may reject `State` or generic
spellings; that is not a mathematical-name ambiguity.

## 30. Candidate v0 constitution

The following clauses are ready to freeze:

1. A single `\` is `LeftDivide` operator syntax; exactly two backslashes
   followed immediately by a command name introduce mathematical-symbol
   syntax.
2. Longest match recognizes the two-backslash introducer before a single
   backslash. Invalid longer runs are diagnosed as malformed runs.
3. Mathematical occurrences are tight; whitespace may not split command or
   suffix.
4. Comments shield their contents. Future literal/comment modes must do the
   same unless an explicit interpolation grammar says otherwise.
5. V0 validates case-sensitive commands through a fixed, versioned,
   frontend-owned classification catalog.
6. The v0 identifier catalog is the listed Greek family; all LaTeX commands
   are not identifiers.
7. Operators/reserved constructs and unknown commands cannot enter name
   lookup as variables.
8. Raw Unicode glyphs are not source aliases in v0.
9. V0 identity, element, and iteration payloads are canonical nonnegative
   decimal labels with no leading zeroes except `0`.
10. `_{n}` is part of an independent mathematical variable name.
11. `_[n]` is an element reference to an unsubscripted base mathematical
    variable.
12. `_(n)` is an iteration reference to an unsubscripted base mathematical
    variable, not a call or index.
13. `MathematicalSymbolUseKind` is the occurrence axis
    VARIABLE/ELEMENT/ITERATION and is separate from value type.
14. `LexicalNameKey` is tagged Ordinary versus Mathematical. Mathematical
    keys contain catalog symbol ID plus optional identity label.
15. Presentation spelling and glyphs never participate in key equality.
16. Mathematical variables may be parameters, ordinary local bindings,
    explicit typed declarations, and plain-assignment implicit first bindings.
17. Mathematical variable declarations allocate the existing Step 233
    `BindingId`; no mathematical binding-ID type is introduced.
18. `psi` and `\\psi` may coexist and are not shadows of one another.
19. `\\psi_{0}` and `\\psi_{1}` are independent declarations/keys.
20. ELEMENT and ITERATION allocate no lexical declaration or `BindingId`.
21. ELEMENT and ITERATION resolve the base mathematical name to its Step 233
    declaration/`BindingId` and retain selectors separately.
22. Selector values do not participate in base-binding lookup.
23. ELEMENT is not declaration-capable. Assignment is a future place/mutation
    target and is rejected as semantics-unavailable until that authority.
24. ITERATION is not declaration-capable. Read and assignment execution are
    rejected as semantics-unavailable until its ontology is frozen.
25. Mathematical function declaration names are unsupported in v0; passing a
    mathematical variable to an ordinary callable is supported.
26. `SourceLexicalResolutionResult` remains identifier/base-to-binding
    authority. SourceResultProducer and later layers consume those facts.
27. Rendering occurs only after syntax classification and resolution.
28. VARIABLE/ELEMENT/ITERATION with the same command/label deliberately have
    equal mathematical presentation.
29. Every rendered `\\` occurrence displays its semantic kind in text, not
    color alone.
30. Copy-as-source, diagnostics, hover, navigation, rename, formatting, and
    debug dumps retain exact source/kind/binding correspondence.
31. The renderer is editor-only and optional for CLI/headless compilation.
32. Mathematical spelling and presentation do not enter public CCIR, policy,
    backend semantics, MLIR, LLVM, or runtime identity.

## 31. Implementation prerequisites

If a later review opens the narrow `Mathematical Symbol Source Producer v0`
gate, its prerequisites are:

1. Add exact `LeftDivide`/`MathematicalSymbolCommand` longest-match
   tokenization and malformed-run diagnostics.
2. Add punctuation and structured syntax needed for the three tight suffix
   forms without adding arbitrary TeX.
3. Add the fixed frontend-owned symbol registry and classification
   diagnostics.
4. Represent raw source spans plus structured mathematical command/suffix
   syntax.
5. Introduce a tagged, hashable `LexicalNameKey` and migrate only the
   resolver's per-scope index and name records that require it.
6. Extend parameter, explicit declaration, implicit assignment, identifier,
   and loop-binder name positions for mathematical VARIABLE names.
7. Add ELEMENT/ITERATION reference nodes and base-resolution facts; neither
   may call implicit-first-binding.
8. Emit narrow unavailable diagnostics at the place/iteration execution
   boundary instead of inventing semantics.
9. Produce occurrence-kind and renderer-neutral presentation facts after
   semantic classification/resolution.
10. Prove source-span/raw-spelling recovery and Step 233 binding identity with
    focused source tests and finite/adversarial certificates.
11. Preserve all existing source-result and semantics baselines.

That gate may include lexer tokenization, structural SourceSyntax, structured
name keys, Step 233 lexical integration, semantic occurrence facts,
renderer-neutral presentation descriptors, and tests.

It may not implement an editor GUI, choose/link a LaTeX engine, execute full
iteration history, implement arbitrary element mutation, admit arbitrary
LaTeX, add symbolic algebra, add CFG/SSA, change CCIR, add policy settings, or
lower source spellings to a backend.

No production file or test is changed by this research step.

## 32. GO/HOLD verdict and direct A–T answers

### Direct verdicts

| Item | Verdict |
|---|---|
| A. Is `psi` semantically distinct from `\\psi`? | YES. Tagged ordinary and mathematical keys are unequal. |
| B. Does single `\` remain operator syntax? | YES. It is the left-division token. |
| C. Does `\\` introduce mathematical/physical symbol syntax? | YES, when followed tightly by a catalog command. |
| D. Are `\\psi_{0}` and `\\psi_{1}` independent variables? | YES. Their name keys and declaration `BindingId` values are distinct. |
| E. Is `\\psi_[0]` an independent `BindingId`? | NO. It resolves base `BindingId(\\psi)` and retains an element selector. |
| F. Is `\\psi_(0)` an array index? | NO. It is an iteration reference. |
| G. Can VARIABLE/ELEMENT/ITERATION render identically? | YES; this is required. |
| H. Must the editor show semantic kind after rendered `\\` occurrences? | YES, with a textual/accessibility-equivalent label. |
| I. Does rendered equality imply semantic equality? | NO, never. |
| J. Can a mathematical identifier be a parameter name? | YES. It receives a normal Step 233 parameter `BindingId`. |
| K. Can a mathematical identifier be an ordinary local binding? | YES. Explicit and implicit local rules are unchanged. |
| L. Can `\\psi_[0]` appear as a declaration LHS? | NO. It is a projection/reference, not a name. |
| M. Can `\\psi_(0)` appear as a declaration LHS? | NO in v0. Future iteration assignment/declaration ontology is deferred; v0 never declares it. |
| N. What is the lexical key for `\\psi`? | `MathematicalName(SymbolId::psi, none)`, tagged separately from ordinary names. |
| O. What is the lexical key for `\\psi_{0}`? | `MathematicalName(SymbolId::psi, DecimalIdentityLabel(0))`. |
| P. Does the element selector participate in lexical declaration lookup? | NO. Lookup uses only the base mathematical name. |
| Q. Does the iteration selector participate in base-binding lookup? | NO. It remains in the iteration-reference fact. |
| R. Are raw Unicode symbols source aliases in v0? | NO. They are unsupported and grant no alias. |
| S. Are all LaTeX commands valid variable symbols? | NO. A frontend-owned catalog classifies identifiers, operators, reserved constructs, and unsupported commands. |
| T. Where is the operator/reserved-symbol boundary owned? | By the versioned DualJ source-language/frontend symbol registry and grammar, never by renderer, editor, policy, or backend. |

### Gate analysis

No HOLD condition is present:

- exact longest match cleanly separates `\` and `\\`;
- mutually exclusive tight delimiters distinguish VARIABLE, ELEMENT, and
  ITERATION without requiring the renderer;
- the current parser lacks these nodes but admits an additive structural
  extension;
- the current `std::string` scope index is documented as replaceable lookup
  machinery, while `BindingId` and resolution side tables remain authority;
- a decimal-only v0 subscript/selector grammar is unambiguous;
- a fixed classified catalog closes the operator/reserved boundary without
  importing arbitrary LaTeX;
- iteration syntax and base relation can be frozen while read/assignment
  execution remains explicitly unavailable;
- source spans/raw slices plus occurrence metadata make copy and tooling
  recoverable despite many-to-one rendering;
- mathematical parameters, locals, typed declarations, assignment, and
  shadowing compose directly with Step 233;
- no renderer-to-resolver backedge, public schema change, policy change, or
  backend dependency is needed.

The unresolved element execution and iteration-history questions are behind
typed conservative interfaces. They cannot change whether an occurrence is a
VARIABLE, ELEMENT, or ITERATION; cannot change the independent name key; and
cannot authorize a fresh binding for a projection/reference. They therefore do
not block the narrow source-producer gate.

The research verdict is:

    STEP_234_MATHEMATICAL_SYMBOL_IDENTIFIER_RENDERING_GO
