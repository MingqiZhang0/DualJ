# Step 234-B — Quantity Symbol Source Producer v0 Implementation

Status: production implementation and adversarial hardening complete

Authority: the frozen Step 233 lexical-scope constitution and
`STEP_234_MATHEMATICAL_PHYSICAL_SYMBOL_IDENTIFIER_RENDERING_RESEARCH.md`
remain normative. This document records the implementation. It does not add
language semantics.

## Architecture

The implementation adds one source-frontend catalog and extends the existing
syntax, lexical-resolution, and result-production path. It does not create a
parallel mathematical resolver.

`include/DualJ/Source/QuantitySymbol.h` and
`lib/DualJ/Source/QuantitySymbol.cpp` own:

- the stable `QuantitySymbolId` enumeration;
- the one 41-entry v0 `QuantitySymbolCatalog` table;
- exact command and renderer-neutral presentation-command identities;
- non-overflowing `DecimalQuantityLabel` source digits;
- `QuantityName`;
- `MathematicalSymbolUseKind`;
- tagged, hashable `LexicalNameKey`.

`SourceSyntax` owns candidate recognition, catalog validation, tight suffix
grammar, exact source spans, and the structured VARIABLE/ELEMENT/ITERATION
syntax facts. `SourceLexicalResolution` owns declaration and base-binding
resolution. `SourceResultProducer` consumes those facts by `BindingId` and
places ELEMENT/ITERATION at narrow unavailable execution boundaries.

The catalog is a versioned source-language table. It is not a renderer table,
plugin, policy setting, TeX installation, or builtin-value registry.

## Candidate recognition and parser placement

The lexer examines a complete backslash run before generic punctuation:

- one backslash becomes `LeftDivide`;
- exactly two backslashes become one `QuantitySymbolCandidate` and consume the
  longest immediately following ASCII-letter command;
- three or more backslashes plus immediately following ASCII letters become
  one `MalformedBackslashRun` token and diagnostic;
- a two-backslash candidate with no command receives
  `MissingQuantityCommand`.

This prevents a single operator token from stealing a byte from `\\psi`, and
prevents malformed longer runs from hiding a valid operator/candidate suffix.
The current `#` lexer state consumes comment text before this recognition.

The parser validates the complete candidate against `QuantitySymbolCatalog`
and only then constructs valid quantity syntax. This placement is source-level
language validation: renderers, resolvers, and result analysis never decide
whether a command is legal. The parser consumes structured suffix tokens once;
later layers do not reparse `text`.

The supported tight forms are:

    \\symbol
    \\symbol_{decimal}
    \\symbol_[decimal]
    \\symbol_(decimal)

The decimal representation is retained as canonical source digits. Leading
zeroes other than `0`, signs, decimal points, symbolic labels, expressions,
whitespace, comments, and newlines inside an occurrence are rejected. Keeping
digits instead of converting to an integer avoids overflow and avoids
inventing a semantic upper bound.

Invalid candidates remain error syntax with coherent diagnostics and spans.
They receive no valid quantity structure, use kind, lexical key, declaration,
binding, shadow/capture relation, or presentation descriptor.

## Catalog

The table contains the exact frozen family:

    alpha beta gamma delta epsilon varepsilon zeta eta theta vartheta
    iota kappa varkappa lambda mu nu xi pi rho varrho sigma varsigma tau
    upsilon phi varphi chi psi omega

    Gamma Delta Theta Lambda Xi Pi Sigma Upsilon Phi Psi Omega

    hbar

IDs follow declared table order and are not derived from hashes, addresses,
locale, or renderer availability. Compile-time checks prove nonempty ASCII
source commands, nonempty presentation identities, unique IDs, and unique
exact spellings. Tests prove all entries round-trip through both lookup paths.

`pi` and `hbar` are ordinary legal quantity names. No value, readonly state,
unit, dimension, rank, or physics role is attached. `Sigma` is legal while
`sum` is not. Operator, function, and formatting spellings such as `cdot`,
`times`, `sum`, `int`, `partial`, `nabla`, `sin`, `cos`, `sqrt`, and `frac`
are absent.

## Syntax structures

`SourceQuantityOccurrenceSyntax` stores:

    QuantitySymbolId
    optional DecimalQuantityLabel
    MathematicalSymbolUseKind

`SourceSyntaxKind` distinguishes:

- `MathematicalVariable`, declaration-capable and optionally identity-labeled;
- `MathematicalElementReference`, with an unsubscripted base plus selector;
- `MathematicalIterationReference`, with an unsubscripted base plus label.

Parameters and loop binders retain the same validated `QuantityName` structure.
Function declaration names intentionally accept no quantity name and receive
`QuantityFunctionDeclarationUnsupported`.

Source spans cover the exact occurrence. Source recovery uses the original
buffer slice. It never reconstructs executable source from presentation.

## Tagged lexical identity

The Step 233 scope index is now:

    unordered_map<LexicalNameKey, LexicalDeclarationId,
                  LexicalNameKeyHash>

`LexicalNameKey` is either exact ordinary spelling or a `QuantityName` holding
`QuantitySymbolId` and an optional identity label. The raw/debug spelling is
still retained on declaration and resolution records, but all lookup,
duplicate checking, shadowing, assignment targeting, and capture detection use
the tagged key.

Consequently:

    OrdinaryName("psi") != QuantityName(psi, none)
    QuantityName(psi, 0) != QuantityName(psi, 1)

ELEMENT and ITERATION lookup always uses `QuantityName(symbol, none)`.
Selectors never enter the base key. No renderer command or glyph enters the
resolver.

## Step 233 integration

Quantity VARIABLE names use the unchanged Step 233 introduction operations:

- parameters allocate normal parameter `BindingId` values;
- explicit typed declarations allocate normal explicit-variable `BindingId`
  values after resolving their initializer;
- plain assignment resolves a visible binding first and otherwise introduces
  one implicit binding in the current scope;
- loop binders allocate normal loop-binder `BindingId` values after iterable
  resolution;
- same-scope duplicates are invalid;
- explicit child declarations and binders may shadow with fresh IDs;
- plain child assignment targets the visible outer ID;
- nested-callable references retain the exact outer binding as a capture
  candidate and diagnose unavailable capture semantics.

No `QuantityBindingId` exists. Lexical production allocates no value, storage,
cleanup, or staging identity.

ELEMENT and ITERATION records carry their base declaration and base
`BindingId`. Neither is declaration-capable and neither calls implicit-first-
binding. Missing bases receive `UnknownQuantityBaseBinding`.

## SourceResultProducer integration

`SourceResultProducer` continues to call the lexical resolver once over the
same parsed tree. It does not scan quantity spellings or own a catalog.

VARIABLE reads and assignments use the existing identifier and assignment
paths. The destination is the lexical `BindingId`; scalar Copy and aggregate
Move continue through the canonical `SemanticState` assignment kernels.
Parameter passing, discard/result discipline, result staging, cleanup, and
lifetime remain unchanged.

ELEMENT reads and assignment targets first require an exact base-binding fact.
With a base they receive `ElementReferenceSemanticsUnavailable` or
`ElementAssignmentSemanticsUnavailable`. Without a base they retain only the
unknown-base diagnostic. No place, projection value, mutation, or binding is
fabricated.

ITERATION reads and assignment targets analogously receive
`IterationReferenceSemanticsUnavailable` or
`IterationAssignmentSemanticsUnavailable` after base resolution. No history,
SSA version, snapshot, storage, or execution meaning is fabricated.

## Presentation facts

Every valid quantity occurrence produces one
`MathematicalPresentationDescriptor` in deterministic source order. It stores:

    MathematicalOccurrenceId
    QuantitySymbolId
    optional presentation decimal label
    MathematicalSymbolUseKind
    exact SourceSpan and source spelling
    optional independent BindingId
    optional base BindingId

For `\\psi_{0}`, `\\psi_[0]`, and `\\psi_(0)`, the mathematical payload is
the same symbol plus label `0`, but use kinds are VARIABLE, ELEMENT, and
ITERATION. Only VARIABLE can own an independent binding. ELEMENT and ITERATION
carry the base binding. Invalid candidates produce no descriptor.

`presentationCommand` is a renderer-neutral catalog identity such as `\psi`,
`\Gamma`, `\pi`, or `\hbar`. It is output metadata only. There is no
presentation-to-resolution edge and no renderer library dependency.

This preserves two future operations:

- CopyAsSource: slice the original buffer with `SourceSpan`;
- CopyRenderedMath: use the descriptor through a future editor adapter.

They are intentionally different operations. Rename and find-references can
use independent binding IDs and base-binding IDs without reversing a glyph.

## Diagnostics and recovery

The source diagnostic taxonomy distinguishes malformed backslash runs, missing
commands, invalid catalog members, malformed identity/element/iteration
suffixes, leading zeroes, internal whitespace, symbolic labels, and unsupported
quantity function names. Lexical/result diagnostics separately distinguish
missing valid bases and unavailable ELEMENT/ITERATION execution.

The parser consumes an invalid command candidate and its recognizable suffix
as one error occurrence, then resumes at ordinary statement separators. It is
not a general recovery framework, but an invalid quantity statement does not
prevent subsequent statements in the same function from entering lexical
analysis.

## Tests and generated certificates

`check-dualj-quantity-symbols` is a dedicated raw-source target. It covers:

- all 41 catalog entries in all five forms: base VARIABLE, identity labels 0
  and 1, ELEMENT 0, and ITERATION 0 (205 generated cases);
- catalog uniqueness, forbidden-name absence, exact case behavior, and stable
  presentation mappings;
- a run-length 1–8 backslash matrix crossed with valid, invalid, empty,
  whitespace, and comment-boundary tails (40 cases);
- 88 invalid command/suffix combinations;
- 24 malformed suffix corpus cases plus exact diagnostic taxonomy/span cases;
- four real `.duj` fixtures;
- 384 finite multi-scope lexical certificates spanning six symbols, four
  identity labels, parameter/local introduction, ordinary-name coexistence,
  and two nested shadow/assignment choices;
- ordinary/quantity key and hash laws;
- selector-independent base lookup;
- many-to-one triad presentation;
- exact source slicing;
- raw Unicode/confusable rejection, CRLF, comments, tight whitespace,
  extremely long invalid commands, and very long non-overflowing labels;
- SourceResultProducer Copy/Move, parameters, discard discipline, unavailable
  reference boundaries, and lexical/result BindingId agreement;
- a deterministic 1,000-occurrence large-source two-pass sanity test.

The pre-existing syntax, lexical-resolution, source-result, and semantics
targets remain unchanged and green. No test was removed or weakened.

## Authority firewalls

The source frontend includes no MLIR, LLVM IR, runtime, backend, editor, GUI,
KaTeX, MathJax, or TeX dependency. No CCIR, public contract, `.policy`, backend,
runtime, or semantic type file changed.

The lexical resolver has no string-keyed scope map. Remaining strings on
lexical records and downstream binding snapshots are diagnostics/debug source
spellings. SourceResultProducer binding lookup is by `BindingId`.

Compile-time certificates retain:

    LexicalScopeId != BindingId
    LexicalScopeId != CleanupScopeId
    BindingId != ValueInstanceId
    MathematicalOccurrenceId != BindingId

## Technical debt and precise deferrals

- The parser stores quantity occurrence structure in optional fields on the
  existing compact source nodes rather than introducing a general AST variant.
  The facts remain typed and are not reparsed downstream.
- Error recovery is statement-oriented. Deeply nested malformed delimiters can
  produce an additional ordinary parser diagnostic after the primary precise
  quantity diagnostic.
- The existing result adapter still uses synthetic `BindingId` carriers for
  temporary values, as recorded by Step 233. They never enter lexical lookup.
- `LeftDivide` is structurally parsed at multiplicative precedence, but its
  numerical overload, solve semantics, and backend lowering remain unavailable.
- ELEMENT place/projection/mutation and ITERATION execution/history remain
  unavailable by design.
- Symbolic selectors, raw Unicode aliases, arbitrary TeX, quantity-named
  functions, CFG, SSA, state joins, loop fixed points, closure storage,
  renderer/editor/LSP implementation, and builtin constants remain deferred.

No item above changes the frozen source identity or base-binding facts.

## Implemented data flow

    source bytes
        ↓
    SourceToken / candidate recognition
        ↓
    QuantitySymbolCatalog
        ↓
    SourceSyntax
        ├── VARIABLE
        ├── ELEMENT
        └── ITERATION
        ↓
    SourceLexicalResolutionResult
        ├── LexicalNameKey
        ├── BindingId
        └── base BindingId
        ↓
    SourceResultProducer
        ↓
    existing semantic authorities

Parallel frontend presentation facts have only a forward edge:

    valid occurrence
        ↓
    QuantitySymbolId
    decimal presentation label
    MathematicalSymbolUseKind
    SourceSpan
        ↓
    future editor

There is deliberately no presentation-to-resolution arrow.
