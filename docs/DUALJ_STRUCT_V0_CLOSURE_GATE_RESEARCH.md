# DualJ Struct v0 Closure Gate — Remaining Source Surface / Ordinary Expression Integration / Final v0 Boundary

Status: RESEARCH + REPOSITORY AUDIT ONLY. No production code, test, or
frozen-semantics change was made by this document. The independent
reviewer decides the implementation boundary from this report.

## 0. Repository starting state

Working tree carries the accepted, uncommitted Struct work: Phase 5A
(395 + 216 assertions), 5B Syntax Gate, 5B.1 (74), 5B.1-A (64), 5B.2
staged construction (114), 5B.2-R publication (244) + R1 closure (384
total), plus the quarantined 166-assertion plan prototype. All suites
green at audit time (formation 2393, readiness 667, flow 1856, result
307, invocation 1342, quantity 4068, lexical 1114, syntax 20, type
context 161, type universe 122, Phase 3A/3B/3C/4/4A, MLIR adapter).
This round changed nothing.

## 1. Current frozen Struct capability (exact)

Nominal declaration/formation; field identity/schema/order; named-field
construction syntax S(a = exprA, b = exprB) with every-field-exactly-once
and declaration-order rules; S() disambiguation; real source resolution;
actual-RHS-node authority; flow/frame current-value fusion; Struct
Copy/Move; construction failure cleanup; deferred parent identity;
finalization barrier; CompleteUnpublished; atomic publication;
destinationless owned temporary (synthetic non-lexical BindingId
adapter); conditional parent cleanup; RHS-before-destination assignment;
aggregate Move same-V; aggregate Copy fresh identity; zero-field
publication; tail + explicit-return nominal results through Step 230;
production callable-formation construction/type-context threading;
finalization-failure reverse cleanup. Field RHS domain: Binding-source
identifiers ONLY; builtin-typed fields only (nominal-typed field sources
defer).

## 2. Ordinary expression pipeline (verified in production code)

One evaluator (Analyzer::analyzeNode) produces Effect + TypedValue list.
Registration: registerOwnedValue mints value + ValueRecord + localRoot
provenance + conditional CleanupObligation (synthetic BindingId carrier).
Temporaries are ordinary TypedValues; the synthetic BindingId never
enters frame.bindings (representation firewall, Step-233 debt).

Expression-class matrix (verified behavior):

| class | TypedValue | exact V | ownership | cleanup | temp lifetime | assign RHS | fn result | field RHS |
|---|---|---|---|---|---|---|---|---|
| identifier (named) | yes (typedValueForBinding) | yes | Owned (Borrowed only for retained params) | via binding obligation | binding scope | yes | yes | YES (Binding lane) |
| literal | yes (registerOwnedValue, Copy) | yes | Owned | none (scalars) | expression boundary, no obligation | yes | yes | NO (gate) |
| binary | yes (registerOwnedValue, Copy; Int64/Float64 arith + comparisons only) | yes | Owned | none | expression boundary | yes | yes | NO (gate) |
| call result | yes (Owned registerOwnedValue / Borrowed+root / pass-through Move) | yes (owned) | known | Move builtins: synthetic-carrier obligation; abrupt-route discharge exists | argument/call boundary | yes | yes | NO (gate) |
| nested construction | yes (publication, R1) | yes (parent V) | Owned | conditional (exactly one iff requiresCleanup) | statement/result boundary, discharged once | yes | yes | NO (gate + nominal-field deferral) |
| function result temporary | = registerOwnedValue temporaries | yes | Owned | as call result | Step-230 staging | yes | yes | NO (gate) |
| borrowed value | yes (Borrowed + lifetimeSource) | yes | Borrowed | none owned | caller root | copy-only paths | Borrowed results only | Copy fields only (identifier); call-borrowed NO (gate) |
| owned value | yes | yes | Owned | binding or temp carrier | as carrier | yes | yes | binding yes / temp NO (gate) |
| Unit | yes (unitValue, no V) | none | Owned | none | — | no (Mvm-only) | yes | type-mismatch (would fail closed) |
| divergent | no (Effect.diverges) | none | n/a | n/a | — | unassigned (rhs not normal-reachable) | ProvenDivergence exit | must abort + frozen cleanup (lane design) |

## 3. RHS-unification feasibility (the central question) — FEASIBLE

Every accepted RHS form already ends as ONE ordinary TypedValue with
exact sourceValue + synthetic carrier (temporaries) or a named binding
(identifiers). The field kernels consume SourceBindingFlowFact +
SourceRootProvenance. A single generic adapter can therefore close the
gap:

    evaluate RHS via analyzeNode (one evaluator)
        -> exactly one TypedValue normal (multiple branch values fail
           closed; divergence aborts into the frozen failure path)
        -> adapter: TypedValue -> fused SourceBindingFlowFact
           (core = {sourceBinding, *type.mvmType, Initialized,
           exact(sourceValue)}; ownership = Owned/Borrowed;
           provenance = SourceLocalRootProvenance for evaluator-owned
           temporaries, existing deriveProvenance for named bindings,
           SourceCallerRetainedProvenance{Read} for borrowed call
           results)
        -> frozen deriveRootPlaceAuthority (verified: local root +
           Owned -> read+moveOut; Borrowed -> read only)
        -> frozen 5A Copy/Move kernels (unchanged)
        -> activation + publication (frozen, unchanged)

Reuses: analyzeNode, TypedValue, deriveRootPlaceAuthority, the 5A
kernels, the Frame aggregate graph, the synthetic-carrier rehome loop
(the existing rehome code matches obligations carried by
value.sourceBinding — identical for temporaries), publication. NO new
temporary ontology, NO second evaluator, NO category-specific lanes, NO
Struct-specific result engine. The flow's analyzeConstruction clause
model generalizes the same way: analyze(rhs) for any node kind, use
rhsEffect.value (sourceBinding present -> binding transition; absent
temporary -> consume value; Move field requires Owned).

Category-specific evaluators (evaluateLiteralStructField etc.) are
therefore NOT needed and are rejected by this audit.

## 4–9. Per-category findings

- Literal RHS: literal evaluation already mints an ordinary semantic
  value (ValueRecord + localRoot provenance), Owned TypedValue, exact V,
  Copy transfer, cleanup-free. Field activation would be ordinary Copy.
  Zero Struct-specific semantics needed. BLOCKED ONLY by the clause
  gate. Class: REQUIRED (PRACTICAL) — trivially generic.
- Binary RHS: authorized Int64/Float64 arithmetic + comparisons already
  produce Owned Copy TypedValues with exact V. Missing: only the clause
  gate. Nothing numeric changes. Class: REQUIRED (PRACTICAL).
- Call-result RHS: Owned call results (Copy scalars, Move vectors) carry
  exact V + conditional synthetic-carrier obligation; the 5A Move kernel
  rehomes any carrier to the construction StagingId
  (ensureActiveCleanupOwnedByStaging is carrier-agnostic). Borrowed call
  results: Copy fields only (read authority). Divergent calls: abort
  into the frozen failure cleanup. No new temporary category. Class:
  REQUIRED (PRACTICAL).
- Nested construction RHS: Inner(...) publishes an ordinary Struct value
  (parent V + graph record + conditional obligation). Outer's field
  activation needs ONLY (a) the generic lane and (b) the REAL frame
  aggregate graph view instead of the current empty span. The frozen 5A
  activation kernel already validates nominal children against their
  aggregate record; the failure walk already retires nominal children's
  subtrees exactly once (retireAggregateSubtree); Phase 4 Copy recurses
  and Move preserves identity. Failure of Outer after Inner succeeded is
  covered by the converged R1 cleanup. The expected semantic model
  (Inner publishes an ordinary value; Outer consumes it) is exactly what
  the architecture already implements at kernel level. Class: REQUIRED
  (PRACTICAL; the strongest evidence the generic convergence is the
  right architecture).
- Nominal-typed fields: TypeUniverse formation ✓ (two-phase, by-value
  cycle detection); field TypeSemantics resolution ✓ (dependency-order
  finalization); aggregate graph representation ✓; recursive Copy ✓
  (copyAggregateSubtree); Move identity ✓; recursive cleanup ✓;
  nominal child TypedValue production ✓ (publication). The ONLY missing
  piece is source RHS value-flow integration — semantic layers are
  complete. Class: REQUIRED (PRACTICAL); NOT "unsupported semantics".

## 10. Field read — RED

Phase 3A field identity/projection (84 assertions), 3B Place authority
(69), 3C field-read semantics (80) and SourceFieldRead.h
(deriveFieldReadSemantics: place -> authority + terminal field type +
pure read semantics) all exist and are frozen. BUT: `p.x` has NO syntax
kind (SourceSyntaxKind has no member access), the parser has no dot
production, and flow/result producer have no field-read integration. A
Struct that can be constructed but whose fields cannot be inspected is
not usable v0. Class: RED — implementable as an ordinary source slice
over the existing frozen 3A/3B/3C machinery; no semantic redesign.

## 11. Field mutation — POST-V0 / DEPENDENCY

`p.x = value` requires general place mutation: exclusivity, aliasing,
child replacement, overwritten-child cleanup, projection mutation
authority. The language's place-mutation subsystem is unfinished
(quantity element/iteration assignment is fail-closed with
ElementAssignmentSemanticsUnavailable — generic). A Struct-only mutation
engine would invent Struct-only Place semantics (STOP condition C).
Class: POST-V0, BLOCKED BY GENERAL PLACE-MUTATION.

## 12. Nominal parameters — POST-V0 for closure, FULL-V0 candidate

Blockers (verified): source type-reference resolution is builtin-only
(resolveSourceSemanticType / flow resolveType — "the only
parameter/result type evidence authority"), so `p: Position` yields
UnresolvedSourceType; Step-236 Consume gates require intrinsic
semantics (nominal -> explicit fail-closed); caller adoption needs the
aggregate-aware bridge; invocation has no TypeUniverse access. The
contract/type containers themselves are nominal-capable. This is a
general type-syntax + invocation-semantics feature, not Struct work.
Product decision: nominal parameter passing is NOT required for a
coherent usable v0 (values can be constructed, read, assigned, returned
from functions); it is the first FULL-V0 extension. Class: DEFERRABLE
(STRONGLY RECOMMENDED next).

## 13. Nominal returns — callee GREEN, caller RED

Callee: inferred nominal results via tail AND explicit return are DONE
and certified (R1: parity + formation contract retains the nominal
handle type). Explicit `-> Position` annotation: blocked by the same
builtin-only type-reference resolver (DEPENDENCY, small). Caller:
zero-argument internal calls to nominal-returning callees RESOLVE today,
but the caller result adapter (registerOwnedValue) is builtin-shaped:
it would mint a bare nominal ValueRecord with NO aggregate record and a
spurious conservative CleanupObligation — consumption then fails closed
downstream (missing aggregate record). The fix is the SAME narrow
aggregate-aware adoption bridge already built for tail/return
(whole-aggregate Copy / same-V Move + obligation rehome). Class:
caller-side nominal result adoption = RED (narrow, generic).

## 14. Struct call arguments — DEPENDENCY

`consume(Position(...))` publishes the temporary correctly; call
resolution then fails closed (nominal argument type vs builtin
parameter types -> UnknownCallable/InvalidCall diagnostics). Blocked
solely by nominal callable signatures. No Struct-specific call rules
may be created. Class: POST-V0 for closure; DEPENDENCY on nominal
signatures + invocation.

## 15. Self-assignment — YELLOW deferred edge case

Current nominal lane fails closed ("aggregate self-assignment is not
yet authorized"). Copy self-assign is expressible with existing kernels
(copyAggregateValue into a fresh parent, retire the old exactly once,
RHS evaluated before destination mutation); Move self-assign is
semantically a no-op or a reject (the frozen builtin precedent uses a
staging shuffle). Generic assignment already owns self-assign for
builtins. Class: acceptable explicit deferred edge case; not incoherent.

## 16. Branch / loop — DEPENDENCY (general CFG)

Binding-carried Structs across loops: GREEN (flow fixed point and joins
are type-generic over SemanticType; loop save/restore includes the
aggregate graph). Struct values inside loop bodies: generic iteration
restore (as for all values). Assignment FROM an if-branch producing two
nominal temporaries: fails closed with the same "assignment requires one
precise source value fact" rule that governs builtins — a GENERAL
control-flow value-join limitation, not Struct-specific. Branch TAILS
with nominal constructions already produce per-branch observations of
one nominal type. Class: DEPENDENCY on general CFG value semantics; no
Struct work.

## 17. Cleanup-requiring aggregates — GREEN (one unreachable corner)

Reachable combinations (VectorFloat64-field nominals M/VV: Move +
requiresCleanup) are fully implemented end-to-end (publication
obligation, Move same-V rehome, tail staging, unused-temp discharge,
failure retirement). Cleanup-requiring COPY nominals are UNREACHABLE in
v0 formation (every cleanup-requiring builtin is Move, so a nominal with
a cleanup-requiring field derives Move, never Copy); the Copy lanes fail
closed where such a type would appear. Semantically implemented but
unreachable — no architecture hole, no work.

## 18. Empty struct — GREEN

`struct Empty end`, `x = Empty()`, tail `Empty()`: all certified
(ZERO-01/02; zero fields, zero child obligations, exact empty graph,
ordinary assignment consumption).

## 19. Ordinary value Copy/Move — GREEN (two certificate gaps)

Verified generic behavior: `a = Position(...)` ✓; `b = a` Copy ✓ and
`b = a` Move ✓ (identifier-source whole-aggregate lanes in
applyCanonicalAssignment); `return a` ✓; `overwrite a` ✓ (whole-aggregate
destination retirement); `discard a` -> generic discardability authority
(conservative authority returns Unknown -> fail-closed; an embedder
authority is a general prerequisite, not Struct work). Aggregate-specific
behavior ends at whole-aggregate Copy/Move/retire kernels; everything
else is generic value flow. Two certificates are missing in the current
suite: identifier-source Move assignment (`b = a`) and aggregate
overwrite (`a = ...; a = ...`) — add in the next implementation slice.

## 20. Closure options

- MINIMAL: binding-RHS only + field read. Coherent but weak: nested
  Structs unconstructible from source (nominal fields deferred), every
  literal must be pre-bound. Not recommended as a standalone milestone.
- PRACTICAL (RECOMMENDED): one generic RHS lane (binding + literal +
  binary + call + nested construction), nominal field sources via the
  real aggregate graph view, field read over frozen 3A/3B/3C, explicit
  nominal type annotations (extend the type-reference resolver with the
  program type context — small, general), zero-arg nominal call-result
  caller adoption (narrow bridge). No new language machinery: one
  evaluator, one TypedValue model, frozen kernels.
- FULL-V0: PRACTICAL + nominal callable signatures end-to-end (parameters
  with ownership/Consume, general call arguments, parameterized caller
  adoption), self-assignment. Touches Step-236 invocation semantics —
  a separate subsystem with its own frozen gates.

Recommendation: PRACTICAL. It delivers the generic convergence (the
gate's central architectural question), makes Struct an ordinary value
type for scientific programs, and defers only the invocation subsystem.

## 21. Dependency graph (from repository inspection)

    arbitrary Struct field RHS
        -> ordinary expression -> authoritative TypedValue  [one generic
           adapter; no new evaluator]
              +-- literals (existing registerOwnedValue)
              +-- binary (existing; authorized scalar ops)
              +-- calls (existing; Step-230 caller adoption already
              |   builtin-complete)
              +-- nested construction (existing publication)
        -> frozen field kernels (Copy/Move) -> frozen activation/publication

    field read
        -> parser field-access syntax (missing)
        -> Phase 3A projection (exists) -> Phase 3B Place authority
           (exists) -> Phase 3C field-read semantics (exists)

    field mutation
        -> general Place/projection/mutation + exclusivity/alias +
           child-overwrite cleanup (UNFINISHED general subsystem)

    nominal parameters / call arguments
        -> nominal callable signatures
              +-- source type-reference resolution (builtin-only today)
              +-- Step-236 invocation ownership/Consume (nominal fail-closed)

    nominal caller result adoption
        -> aggregate-aware adoption bridge (same pattern as tail bridge)

    Struct across branch assignment
        -> general CFG value-join semantics (builtin-frozen limitation)

## 22. Scientific pressure test

MATLAB `s.x = ...` mutation: POST-V0 (place mutation). Julia
`struct Position; x; y; end; Position(x, y)`: named-field construction ✓
(positional syntax intentionally out of scope). Nested scientific state
`SimulationState(grid=..., parameters=..., diagnostics=...)`: requires
the PRACTICAL nested RHS + field read — with PRACTICAL, fully
expressible (grid/parameters/diagnostics as nested nominal fields,
constructed from literals/computations/call results, read back via
field access). Glaring omission otherwise: field read and nested RHS —
both land in PRACTICAL. No DualJ semantics change to imitate
MATLAB/Julia.

## 23. RED / YELLOW / GREEN / DEPENDENCY

RED (v0 cannot honestly freeze without): field read; generic RHS lane
covering at least literal + binary + call + nested construction +
nominal field sources; zero-arg nominal call-result caller adoption.
YELLOW (safe to defer): self-assignment; explicit nominal type
annotations (small); nominal parameters; general call arguments.
GREEN: everything frozen in Phase 5A..5B.2-R1 (declaration, construction
with Binding RHS, Copy/Move, assignment, tail/return, cleanup, zero-field,
publication, failure atomicity, formation threading).
DEPENDENCY (other general subsystem): field mutation; branch-value
assignment; discardability authority; Consume-side invocation.

## 24. Prototype retirement recommendation: B

The plan prototype (166) still uniquely owns (a) construction-mint
poison evidence (constructionValueMints == 0 on every rejection, Move
mints nothing, determinism) — no real-source or kernel test exposes
per-construction mint counts, and (b) the per-failure-kind plan matrix
(TargetNotAuthoritative / FunctionNotFound / MalformedPlan /
TooManyFieldInitializers / ...) at prototype granularity. Everything
else (fusion, current-value authority, zero-mutation atomicity,
CleanupDomain, reverse cleanup) has migrated to real-source (114) or
publication (384) or kernel (Phase 5A) tests. Recommendation B: retain
until one final evidence migration — expose a per-construction
evaluator-mint count on SourceNominalConstructionExecution and migrate
the still-meaningful rejection kinds; then delete prototype + its test.

## 25. Finite Struct-v0 completion checklist (for the independent auditor)

  [ ] every accepted RHS form yields ONE ordinary TypedValue before
      activation (no category evaluators, no second result engine)
  [ ] literal / binary / call-result / nested-construction / Binding
      RHS all activate through the SAME frozen Copy/Move kernels
  [ ] nominal-typed field sources consume a published aggregate graph
      (nested Copy recursive; nested Move same-V; nested failure cleans
      the subtree exactly once)
  [ ] field read p.x: frozen 3A projection + 3B authority + 3C read
      semantics; exact child V; Borrowed result with lifetime root =
      parent V; no mint; moved/uninitialized roots fail closed
  [ ] nominal values assign, copy, move, overwrite, return (tail +
      explicit) — all certified
  [ ] zero-arg nominal call-result caller adoption is aggregate-coherent
      (Copy fresh / Move same-V + exactly-one obligation)
  [ ] cleanup-free = zero obligations; cleanup-requiring = exactly one
      external; unused temporaries discharge once
  [ ] deferred-parent publication + failure atomicity regressions stay
      green
  [ ] post-v0 operations (field mutation, nominal call signatures,
      positional syntax, layout/ABI) fail closed with diagnostics
  [ ] full regression matrix green (all existing suites)

## 26. Future implementation slices (dependency order)

S1: generic construction RHS lane (TypedValue adapter + real graph view
     + nominal field sources) — the gate's central convergence.
S2: field-read source slice (syntax -> resolution -> flow -> evaluator)
     over frozen 3A/3B/3C.
S3: zero-arg nominal call-result caller adoption bridge + explicit
     nominal type annotations (type-reference resolver extension).
S4 (FULL-V0): nominal callable signatures + invocation ownership
     (Consume) + general call arguments + self-assignment.
S5 (post-v0, other subsystem): general place mutation / branch value
     joins / discardability authority.

## 27. Stop-condition check

None triggered: no second evaluator needed (S1 is one adapter over
analyzeNode); no second result engine (adoption reuses the tail
bridge); field mutation NOT absorbed into Struct; nested needs no
identity-law change; parameters deferred (no callable redesign); literal
support changes no numeric semantics; call support changes no Step-230
law; no layout/ABI/storage policy anywhere; no Phase 5A/5B frozen
semantics change; repository evidence CONFIRMS the frozen publication
model (publication is the exact TypedValue producer the generic lane
consumes).

## 28. Planned acceptance tests (planning only; none added this round)

STRUCT-V0-RHS-LITERAL-01: literal field RHS publishes the aggregate with
fresh children, ordinary Copy, sources independent.
STRUCT-V0-RHS-BINARY-01: computed RHS activates fresh children; type
mismatch fails closed with zero mutation.
STRUCT-V0-RHS-CALL-01: Owned call-result RHS (Copy scalar + Move vector)
activates with exact V; Move rehomes the temporary obligation to the
construction StagingId exactly once.
STRUCT-V0-RHS-CALL-02: divergent/abrupt call RHS aborts into the frozen
failure cleanup (prefix retired, CleanedFailed, zero parent delta).
STRUCT-V0-RHS-NESTED-01: Outer(inner = Inner(x = a)) publishes a nested
graph; parent V; child obligations parent-anchored exactly once.
STRUCT-V0-RHS-NESTED-02: nested whole-aggregate Copy recurses (fresh
subtree); nested Move preserves the SAME inner parent V.
STRUCT-V0-RHS-NESTED-03: Outer failure after Inner succeeded retires the
Inner subtree exactly once (no double cleanup).
STRUCT-V0-FIELD-READ-01: p.x yields a Borrowed TypedValue with the exact
child ValueInstance, lifetime root = p's V, no mint, no mutation.
STRUCT-V0-FIELD-READ-02: reading through a moved/uninitialized root and
mutate-only projections fails closed.
STRUCT-V0-PARAM-01 (FULL-V0): nominal Borrow parameter entry; argument
passage keeps the same V; borrowed field reads legal.
STRUCT-V0-PARAM-02 (FULL-V0): Consume nominal parameter transfers
ownership + cleanup exactly once.
STRUCT-V0-RETURN-CALLER-01: zero-arg nominal call result adoption is
aggregate-coherent (Copy fresh / Move same V + one obligation).
STRUCT-V0-RETURN-ANN-01: explicit `-> Position` resolves and the formed
contract retains the nominal result type.
