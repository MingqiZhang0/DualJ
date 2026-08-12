# Step 233 — Lexical Scope / Binding Resolution Producer Implementation

Status: production implementation complete

Authority: `STEP_233_LEXICAL_SCOPE_BINDING_RESOLUTION_RESEARCH.md` at research
commit `81608d9a667ef2446c557962d2f67529c8dd03d3` remains frozen. This document
records the production architecture; it does not revise the constitution.

## Architecture

The implemented path is:

    source text
        -> lexer / parser
        -> structural SourceSyntax
        -> SourceLexicalResolutionResult
             scopes and parent/callable-boundary edges
             declarations and introduction ordinals
             existing semantics::BindingId for runtime bindings
             separate callable-symbol identities
             identifier and call-callee resolutions
             assignment-target resolutions
             nearest-shadow links
             capture candidates and lexical diagnostics
        -> SourceResultProducer
             BindingId-keyed semantic state adapter
        -> SemanticState assignment / ownership authority
        -> Step-230 function-result authority

`SourceLexicalResolutionResult` is an immutable side table over the parsed
syntax. `SourceSyntaxNode` remains syntax-only. The parser records declaration
shape, spelling, and exact name spans, including the frozen `x: T` and
`x: T = initializer` forms, but allocates no lexical or semantic identity.

`LexicalScopeId`, `LexicalDeclarationId`, `LexicalCallableId`, and
`CallableSymbolId` are distinct strong types. Runtime declarations reuse the
existing `semantics::BindingId`; no second incompatible binding identity was
introduced. Compile-time certificates prove that `LexicalScopeId` is neither
`BindingId` nor `CleanupScopeId`, and that `BindingId` is not
`ValueInstanceId`.

## Scope and declaration production

One program environment is used only to model sequential local-function and
top-level declaration-before-use facts. Every function creates a fresh
callable root. Parameters and body-root locals are declared in that same root.
The current syntax creates child scopes for each then arm, each else arm, for
bodies, while bodies, and block-form discard. A `Sequence` never creates a
scope by itself.

Each declaration record retains its name, kind, source span, lexical scope,
callable owner, deterministic introduction ordinal, optional `BindingId` or
callable symbol, nearest shadowed declaration, assignability, and validity.
Duplicate declaration attempts retain a structural declaration record but are
marked invalid and receive no second usable binding/symbol identity.

The declaration kinds implemented by v0 are Parameter, ImplicitVariable,
ExplicitVariable, LoopBinder, and FunctionSymbol. No pattern, import, module,
type, destructuring, or match syntax was invented.

Lookup walks the explicit parent tree. A per-scope `unordered_map` is used only
as a spelling-to-declaration index after same-scope uniqueness is established;
it is not scope identity, declaration order, allocation authority, or an
iterated semantic output. All IDs and output vectors are allocated in source
traversal order, so the resolution graph is deterministic.

## Frozen resolution rules implemented

- Identifier and function lookup is nearest and sequential. Later declarations
  never repair earlier unresolved uses.
- A plain assignment resolves its RHS first, then the nearest visible target.
  A local assignable declaration receives the assignment; a callable symbol is
  an invalid target; a runtime binding across a callable boundary becomes a
  capture candidate; only total lookup failure creates an implicit binding in
  the current scope.
- `x: T = initializer` resolves the initializer before introducing `x`.
  Explicit declarations always introduce in the current scope, diagnose a
  same-scope collision, and otherwise record the nearest shadow relationship.
- For iterables are resolved before a fresh binder is introduced in the body
  scope. Loop binders may shadow outer declarations. Body assignment to the
  binder resolves the binder, not a collection element.
- Then and else scopes are siblings. Same-spelling first bindings have distinct
  IDs and never merge. Assignments in both arms resolve the same enclosing
  declaration when one exists.
- Function symbols are nonassignable. A function is declared at its statement
  point before its body is visited, which permits direct self-recursion without
  pre-hoisting later functions or enabling a mutual-recursion group.
- Crossing a callable boundary to a runtime binding records the exact outer
  declaration and `BindingId` as CaptureCandidate and produces
  CaptureSemanticsUnavailable. This check precedes ordinary assignment
  authorization.
- Structural traversal continues after abrupt statements. Unreachable
  declarations participate in duplicate checking, while SourceResultProducer
  creates no reachable binding value or cleanup state for them.

## SourceResultProducer integration

`analyzeDualJSourceResults` parses once, produces lexical resolution over that
same syntax, exposes the facts on `SourceProgramResultAnalysis`, and passes them
to result analysis. Identifier reads, call-callee precedence, assignment
targets, parameters, explicit declarations, and loop binders consume those
facts. The former `unordered_map<string, Binding>` semantic state was replaced
by BindingId-keyed lookup over binding-state records. Names remain only for
final test/debug snapshots; they no longer decide identity or visibility.

The Step-232 `IterationVariableShadowingUnsupported` diagnostic and rejection
path were retired. Loop checkpoints remain a downstream state-isolation
adapter, but binder identity and visibility now come from lexical resolution.
The frozen assignment, iteration-element, cleanup, lifetime, discardability,
and function-result kernels were not reimplemented.

Branch and loop assignment still receive
`AssignmentControlFlowUnsupported` where the existing producer lacks a state
join. The lexical fact is nevertheless complete and inspectable before that
downstream diagnostic.

## Reachability and authority firewalls

Lexical production allocates no `ValueInstanceId`, `StorageObjectId`,
`CleanupScopeId`, or result staging identity. It performs no Copy, Move,
cleanup, lifetime, iterator expansion, state join, or result transfer.
Lexical scope exit changes visibility only. Existing downstream state
checkpoints and Step-230 staging retain their prior ownership.

No CCIR, policy, MLIR, LLVM, backend, runtime, or public schema file is
referenced or changed by the lexical producer.

The pre-existing result adapter still creates unnamed synthetic `BindingId`
carriers for literal/call values because the frozen straight-line assignment
and staging kernels currently accept `BindingFact` sources. These carrier IDs
are allocated above all lexical binding IDs in a callable analysis, never
appear in lexical declarations or resolutions, and never participate in name
lookup. Replacing this adapter with a distinct temporary-carrier abstraction is
technical debt for the SemanticState boundary; it does not retain string-based
lexical authority or alter Step-233 binding resolution.

## Tests

The dedicated `check-dualj-lexical-resolution` target starts with real source
text and covers three `.duj` fixtures plus generated certificate programs. It
checks first binding, reassignment identity, sequential use-before-declaration,
uninitialized known bindings, duplicates, plain outer assignment, explicit
shadowing and initializer ordering, sibling branch isolation, enclosing branch
destinations, loop-binder shadowing/reassignment, loop-local isolation,
parameter rebinding/collision, direct recursion, no pre-hoisting,
function/local collision, invalid symbol assignment, exact capture targets,
discard-block scope, unreachable duplicates, nested scope priority, shadow
chains, external-callable masking, and deterministic allocation.

The finite-law suite runs 64 generated 2–4-level scope configurations and
checks repeat-run graph determinism, same-scope uniqueness, global binding-ID
freshness, and valid nearest-ancestor shadow links. SourceResult integration
tests separately prove that lexical targets are consumed while canonical
uninitialized, assignment-control-flow, capture, result-discipline, and
function-result diagnostics remain downstream.

## Deliberately deferred

The implementation does not add CFG, SSA, branch state joins, loop fixed
points, MaybeInitialized joins, ownership joins across control flow, closure
capture ownership/storage, mutual-recursion groups, module/global/import
resolution, top-level hoisting, a full iterator protocol, borrowed/consuming
iteration elements, Match syntax, Result/`?`, break-with-value,
value-producing ordinary loops, runtime execution, backend lowering, or policy
integration.

After this step, identifier-to-`BindingId` and identifier-to-callable-symbol
facts are SourceLexicalResolutionResult authority. Later CFG, SSA, ownership,
and frontend layers must consume those facts rather than re-resolve spellings.
