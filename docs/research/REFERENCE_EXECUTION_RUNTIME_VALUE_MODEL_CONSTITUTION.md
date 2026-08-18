# Step 239 — Reference Execution Semantics, Runtime Value Model, and Reference Machine Constitution

> **Historical research record — Historical Syntax Epoch: pre-0.0.1.**
> Code examples in this document may use pre-0.0.1 surface syntax (for
> example colon-typed `name : Type` declarations or the `result`-era
> handler spelling) and are **not** current executable DualJ authority.
> The current 0.0.1 language surface is defined by the DLR under
> `language-reference/source/docs/`.

Status: RESEARCH ONLY. No production code changed by this document.
Scope question: a program that passed DualJ source semantics and holds a
Step 238 `SourceExecutionReadinessCertificate` — how is it actually executed
by an authoritative, deterministic, auditable REFERENCE EXECUTION ENGINE,
with no LLVM / native backend / policy involvement?

## 1. Repository reality

- Working tree `/home/mingqi-zhang/dev/projects/DualJ`, branch
  `feat/duj-dialect-bootstrap`, starting HEAD
  `4aadaac306fe125f51d378924a2d3c68d823387a` ("implement source program
  execution readiness") — matches the expected frozen baseline.
- Six user-owned untracked docs under `docs/` untouched throughout.
- All authority documents read in full: Step 231 (result discipline), 232
  (result producer), 233 (lexical resolution, research + implementation),
  234 (quantity symbols), 235 (control-flow join algebra, research +
  implementation), 236 + 236-B (callable invocation + schema finalization),
  237 (contract formation, research + production), 238 (program closure),
  238-A (entry/validity/termination amendment), 238 production record.
  Step 230 has no tracked document (pre-231 traceability gap, inherited
  YELLOW); its frozen facts are carried by `OwnedFunctionResultStaging.h`,
  `CleanupDomainSemantics.h`, and `FunctionResultLifetimeProvenance.h` as
  cited by Step 231 §A.

## 2. Starting HEAD

`4aadaac306fe125f51d378924a2d3c68d823387a`.

## 3. Baselines before

All eight targets PASS with unchanged counts: readiness 500 assertions /
20 fixtures / 79 classification certificates; formation 2393/7; invocation
1342; lexical 1114; quantity 4068; control-flow 1856; source-results
(syntax 12 + result-producer 307 + invocation); semantics
`RESULT_PROJECTION_INTEGRATION_PASS`.

## 4. Existing execution reality

Verified again at this HEAD: zero executor, interpreter, JIT, evaluator,
runtime library, or source-to-executable lowering in `include/`, `lib/`,
`standalone-*`. The only production execution-capability authority is
`AbsentExecutionCapabilityAuthority` (everything Unavailable — the honest
no-engine answer). `SyntheticExecutionCapabilityAuthority` is TEST ONLY and
is not an engine. Literals remain `std::string` in `SourceSyntaxNode`; no
concrete value payload exists anywhere in `include/DualJ/Semantics/`.

## 5. Existing runtime-value reality

What exists today are *identity tokens and proof artifacts*, not runtime
values: `BindingId`, `ValueInstanceId`, `StorageObjectId`, `StagingId`,
`CleanupScopeId` (`SemanticTypes.h`); `ValueRecord {ValueInstanceId,
MvmTypeKind, optional<StorageObjectId>}` (`SemanticState.h:82`) — identity +
type + optional storage link, zero payload. Canonical assignment kernels
(`SemanticState.h`: `copyAssignIntoUninitialized`,
`moveAssignIntoUninitialized`, overwrite variants) define the exact
state-transition laws the runtime must incarnate. The Step 230 staging
substrate (`OwnedFunctionResultStaging.h`) defines the return handoff
phases. Nothing concrete executes them yet.

## 6. Frozen semantic authority inventory (execution-relevant)

- Assignment mode is type-decided: `Float64/Int64/Bool → Copy`;
  `VectorFloat64 → Move` (`SemanticTypes.h:29-42`).
- Move preserves the `ValueInstanceId`; the source binding becomes
  Uninitialized/None with a `MovedFrom` cause; the destination becomes the
  owner carrier; the single cleanup obligation is rehomed
  (`SemanticState.h:186-258`). Copy creates a fresh `ValueInstanceId`;
  source stays Initialized (`SemanticState.h:125-172`).
- Staging phases (`OwnedFunctionResultStaging.h:20-25`): Staged →
  CalleeLocalsCleaned → BoundaryHandedOff → CallerAdopted. The result's
  cleanup obligation moves onto the staging carrier BEFORE callee-local
  cleanup; local cleanup must find it staging-protected; Move result
  staging preserves `ValueInstanceId` and cleanup authority; Copy staging
  creates a fresh semantic value. Cleanup responsibility axis:
  `NotRequired | CalleeStaging | Boundary | Caller`.
- Calls (Step 236 §10): strictly left-to-right argument evaluation; all
  arguments complete before any Consume transfer; Phase A validation is
  read-only, Phase B commits atomically; no rollback — mutation and
  Consume survive divergence; earlier owned argument temporaries are
  cleaned exactly once on the abrupt path; duplicate Consume of one V is
  `AliasConsumeConflict` before any state change.
- Parameters (Step 236 §12-16): ordinary argument passing is NOT
  assignment — no auto Copy/Move/clone. Read: call-bounded observation of
  the same V, caller unchanged. Mutate: same V writable, never
  exclusive/noalias, caller retains. Consume: at call entry, atomically —
  caller binding moved/uninitialized, obligation transfers, every caller
  alias rooted in V expires (`ExpiredConsumedRoot`); expired aliases never
  revive; a same-V owned return does not rebase them.
- Results (Step 236 §19, Step 231 §K): Owned+SemanticallyIndependent =
  fresh; Owned+SameValue(Pi) only from a consumed Pi (Move, same V);
  Borrowed requires caller-retained provenance (local/consumed/unknown
  roots invalid); no hidden clone or lifetime extension.
- Control flow (Step 235): every read/Move-source/mutation/result-transfer
  was proven definite-Initialized; exactly one guarded cleanup action per
  edge per binding; scope-exit cleanup precedes projection; overwrite
  retirement happens inside canonical assignment per path; loop backedge
  cleanup routes are materialized once; break/continue carry the nearest
  loop target and no value; unselected `if` arm has zero effects; missing
  `else` yields Unit; loops produce Unit on normal completion.
- Result discipline (Step 231): bare `return` IS `return ()`; tail and
  explicit return share one transfer authority (distinct origins only);
  assignment/mutation/loops/declarations yield Unit; discard evaluates the
  operand exactly once, disposes per the discardability authority, yields
  Unit, and swallows no abrupt route; one frame mixes either `return` or
  `discard`, never both; return unwinds to the nearest callable frame
  only; unknown termination never becomes Unit and never becomes
  divergence.
- Lexical (Step 233): runtime locals are keyed by `BindingId` (declaration
  resolution already done; names are debug payload); implicit first-bind
  creates the binding in the current scope on total lookup failure;
  explicit `x : T` creates a real Uninitialized binding; shadowing = fresh
  BindingId; quantity identifiers (`\\psi`, two ASCII backslashes) are
  ordinary bindings with zero runtime distinction; capture is
  `CaptureSemanticsUnavailable` (never in a Valid program); call-before-
  declaration is unresolved (never in a Valid program).
- Contracts (Step 237): every call in a Valid program consumed a Complete
  `CanonicalCallableContract`; Consume has no source spelling (declared
  contract API only); direct recursion requires a provisional declared
  contract (no source spelling); mutual recursion is Unavailable.
- Program layer (Step 238 + 238-A): execution starts only from a Valid
  unit + selected eligible entry (root-level, zero params, explicit Unit
  provenance, Complete contract) + complete reachable closure + per-
  callable engine support, certified by `SourceExecutionReadinessCertificate`.

## 7. Reference engine purpose

Semantic oracle; runnable bootstrap; differential backend oracle; test
oracle; self-host groundwork; debugging/trace; CPU-only deterministic
fallback. Correctness first, but not architecturally disposable: the
Step 240 production engine is intended as the long-term reference backend.

## 8. Semantic-authority firewall

```
.duj source → frozen semantic analysis → validated program
    → Reference Executor → observable execution
```

The reference engine IMPLEMENTS semantics; it never defines them. It must
not: re-parse source, re-resolve names, re-infer contracts, re-check
legality (discardability, initialization, alias rules), choose Copy/Move by
runtime facts, or treat `.policy`/backend attributes as input. Defensive
runtime assertions are engine-fault signals, never a second user-facing
legality authority. REFERENCE mode takes no policy input
(`ReferenceExecutor(source, policy)` is not a semantic execution API) and
no LLVM/MLIR/JIT/GPU involvement.

## 9. Runtime entity model (FROZEN candidate, GREEN)

Six logical entities, deliberately separate:

- **RuntimePayload** — the concrete inhabitant: `()` | `int64` | `binary64`
  | `bool` | (future: element sequences for storage-backed values).
- **RuntimeValueInstance** — the logical value V. Identity-sensitive only
  for Move/storage-backed types; carries type + payload-or-storage link.
- **RuntimeStorageObject** — physical element storage behind a
  storage-backed V. NOT one-to-one with V by constitution (reallocation,
  views, struct fields, and representation lanes all require the
  separation); v0 Vector happens to be 1:1 and that fact must not be
  frozen into the model.
- **RuntimeBindingSlot** — per-`BindingId` frame state: `Empty` (covers
  both never-initialized and moved-from; the MovedFrom distinction is a
  diagnostic fact already settled at analysis) or `Carrier(V, role)`.
- **RuntimeOwnershipCarrier / capability** — the slot's relation to V:
  `Owned` (holds the cleanup obligation) | `BorrowRead` | `BorrowMutate`.
  Capability is a carrier fact, not a storage property.
- **RuntimeCleanupLedger** — the explicit audit structure: per live owned
  V exactly one active obligation keyed by V, naming its carrier
  (frame slot | staging | boundary).

Value presence and cleanup responsibility are distinct runtime facts
(Step 235): a slot can hold V without owning its obligation (borrow), and
a moved-from slot is Empty while V lives on elsewhere.

## 10. Binding runtime model

Locals are frame slots keyed by `BindingId` (never by spelling; an
`unordered_map<string, RuntimeValue>` as variable authority is forbidden).
Slot = `Empty | Carrier`. First assignment establishes the carrier
(implicit first-bind was resolved lexically); explicit `x : T` starts
Empty. Reinitialization after move re-establishes a carrier (legal per
Step 235 R§9). Runtime never sees a use of an Empty slot in a certified
program; hitting one is an engine-fault assertion, not a user diagnostic.

## 11. ValueInstance runtime model

Identity observability audit (the core question): source semantics gives
no identity-comparison operation (`==` is value equality on scalars; no
identity predicate exists). For Copy types (Unit/Int64/Float64/Bool),
every state transition creates a fresh V and the old V is never again
distinguished — identity is **proof-preservingly erasable**. For
Move/storage-backed types (VectorFloat64 today), identity is observable
through: Move source invalidation, alias expiration on Consume, same-V
return, mutation through aliases, and exactly-once cleanup transfer — so
identity must be explicit. Conclusion: dual-track model (§13), not a
uniform heap-object model and not a uniform inline-value model.

## 12. StorageObject runtime model

Storage objects live in a per-run storage table with stable runtime ids.
Host addresses (`std::vector` object address, element pointers) are
implementation details and never identity. Reallocation that preserves V
is representable (replace the storage object behind the same V) even
though v0 has no reallocating operation. Capacity is not a semantic
property: no source rule observes it, so the runtime must not expose it.

## 13. Runtime payload model (representation decision, FROZEN candidate, GREEN)

Hybrid (candidate C of §69 comparison), frozen as the reference model:

- **Trivial Copy values (Unit/Int64/Float64/Bool): inline payload.** No
  runtime identity object, no heap allocation, no ledger entry beyond a
  trivial-cleanup class marker where uniformity demands it. Erasure is
  proof-preserving per §11.
- **Move/storage-backed values (VectorFloat64 and everything future):
  stable logical handle.** A per-run value table maps
  `RuntimeValueInstanceId → {type, storage link, provenance root}`; slots
  and parameters carry handles + capability. Identity stability across
  Move/Consume/return is thereby structural, not pointer luck.
- **Cleanup ledger: separate structure** (§15), never implied by host
  destructors.

Rationale over alternatives: a uniform recursive `std::variant` (A)
collapses identity into payload and cannot express two carriers sharing
one V (Read/Mutate aliases, same-V return) without lies; a uniform
object-table (B) is semantically faithful but forces heap identity on
trivial scalars with zero observable benefit and makes scalar arithmetic
needlessly indirect. The hybrid keeps the semantic entities exact where
they are observable and erases where they are not.

## 14. Ownership carrier

The carrier is what Move/Consume/return/overwrite re-target: `(frame,
BindingId) | staging slot | boundary`. Parameters are carriers too:
BorrowRead/BorrowMutate carriers (caller keeps the obligation) or an Owned
carrier after Consume. A borrow carrier never appears in the ledger.
Capability escalation is structurally prevented: the evaluator executes
analyzed operations against the carrier's role; a Read carrier is never
presented to a mutation path. Because all executed programs are certified,
these are representation disciplines, not dynamic access-control checks.

## 15. Cleanup responsibility

The ledger is the authority of record at runtime: `V → {carrier, active}`.
Rules (from §6): exactly one active obligation per live owned V; zero is a
leak, two is a double-clean, both are engine-invariant failures. Move
re-homes the entry; overwrite retires the old entry after the RHS is
staged and before the new commit; scope exit discharges each live owned
entry on that edge once; return moves the result's entry onto staging
before local cleanup; Consume moves it to the callee carrier; a borrowed
value never has an entry. Scalars may use a trivial-cleanup class (no
physical resource); Vector storage destruction is executed by host code
but only on ledger authority. Debug/test mode should assert: no double
cleanup, no cleanup without responsibility, zero active entries at normal
program termination (OS teardown is never a substitute).

## 16. MVM runtime type inventory

From `MvmTypeKind` + `FunctionResultValueTypeKind` (repo reality, no
invention): **Unit** (outside MvmTypeKind), **Int64**, **Float64**,
**Bool**, **VectorFloat64**. Nothing else exists: no String, no Struct,
no generic `Vector<T>`, no Never (`FunctionSemantics.h:76`: "Divergence /
future Never is not represented here").

## 17. Unit

One semantic inhabitant `()`. Runtime: zero-size tag, no storage, no
identity, trivial cleanup. Producers per Step 231 §D (empty sequence,
assignment, declaration, loop completion, discard, missing-else arm, bare
return, callable declaration in the outer frame). No fake storage
identity; divergence never manufactures Unit.

## 18. Int64

Runtime payload: 64-bit two's-complement integer (host `std::int64_t` as
container). NEW Step 239 candidate numeric rules (new authority, not
retrofitted — verified absent from all prior documents):

- `+`, `-`, `*`: **two's-complement wrapping**, total and deterministic.
  Rationale: the first subset needs integer arithmetic; no fatal channel
  exists to report overflow; wrapping is host-UB-free (implementable via
  unsigned arithmetic), matches the Julia-family expectation, and keeps
  the reference engine a total function over validated programs. Host C++
  signed-overflow UB is never relied on.
- `/`: **excluded from Reference Execution MVM v0** (see §34): integer
  division-by-zero and `INT64_MIN / -1` have no frozen authority and no
  fatal channel to map onto. Preparation rejects Int64 `/` with a typed
  unsupported reason. This is a bounded YELLOW awaiting a numeric-edge
  amendment; it does not block the subset (demos need no integer
  division).
- Comparisons `< <= == !=`: exact mathematical integer comparison and
  equality. Total, deterministic.

## 19. Float64

NEW Step 239 candidate numeric rules (new authority): payload is IEEE-754
binary64, evaluated under the frozen `NumericSemanticMode::Strict` /
`NumericContract::Strict` envelope (inherited, not reinvented):

- `+ - * /`: IEEE-754 binary64 operations, one operation per source
  operation, in source evaluation order. Division by zero yields
  ±Inf/NaN per IEEE (defined, unlike integer division).
- No FMA contraction, no reassociation, no host extended precision
  (x87-style 80-bit) leakage, default round-to-nearest-even; the host
  FPU is configured/used strictly — implementation duty, marked YELLOW
  engineering detail.
- Comparisons: IEEE semantics — NaN is unordered (`==` false, `!=` true,
  `<`/`<=` false on any NaN operand); `-0.0 == 0.0` is true; ±Inf
  compare per IEEE.
- Literal conversion: decimal source spelling → nearest binary64
  (correctly-rounded `strtod`-class conversion), deterministic.
- Cross-host bit-reproducibility is promised only for the same engine
  version on IEEE-conformant hosts under the above rules; no stronger
  claim (§93 of the mission is honored by not overpromising).

## 20. Bool

Payload: `true`/`false`. No implicit numeric conversion anywhere (the
type system already forbids mixing; `if` conditions require Bool exactly).
`==`/`!=`: value equality. `<`/`<=` on Bool: allowed at the type level by
the binary-operator authority, but has no frozen ordering rule — excluded
from Reference Execution MVM v0 (preparation rejects with a typed reason;
bounded YELLOW).

## 21. VectorFloat64

The first storage-backed Move-semantic type — architecturally central,
but **not in Reference Execution MVM v0** (§58): construction exists only
via external declarations (no runtime bindings in v0), element access is
`ElementReferenceSemanticsUnavailable`, there is no builtin vector
arithmetic, and vector comparisons have no frozen value rule. The runtime
MODEL is nevertheless designed Move-first (§9-§15) and pressure-tested
(§26, §60): a Vector V is a value-table entry linked to a storage object
of `double` elements; Move re-carriers V without touching storage; Copy
(when a future explicit copy exists) duplicates payload into a fresh V +
fresh storage, with the standing principle that a fresh logical value is
not an automatic noalias guarantee; aliases share the storage object
under capability; cleanup destroys storage only on ledger authority.

## 22. Copy

Runtime mapping (type-decided, `SemanticTypes.h`): evaluate the source
carrier's payload; produce a fresh payload (trivial) or fresh V + fresh
storage (storage-backed); source carrier unchanged; the destination
gains ownership of the new value. For trivial types this is a plain
payload copy — the fresh-ValueInstance fact is erasable per §11. Copy at
the abstract static transfer yields identity `Unknown` (Step 235 R§10);
concretely the runtime simply holds the new payload.

## 23. Move

Runtime mapping: the destination carrier takes the SAME V handle; the
source slot becomes Empty (MovedFrom already recorded at analysis); the
ledger entry is re-homed to the destination carrier. Payload bytes and
storage object are untouched. For trivial Copy types Move does not exist
— so no trivial-type identity machinery is needed. Sanity model case B/C
verifies: storage identity preserved, obligation transferred,
reinitialization after move legal.

## 24. Assignment / reinitialization

Canonical order (from the frozen kernels and Step 235 R§19): evaluate RHS
completely (staging any produced value) → if the destination currently
owns a value, retire that obligation once (RetireCurrent under the
guard truth table) → commit the new carrier. First-bind into an Empty
slot has no retirement. Self-assignment follows the same kernel (RHS read
under definite-I, then overwrite). Assignment yields Unit (Step 231 §D).
Assignment mode is decided by source type semantics only — never by
runtime size, device, policy, or optimization.

## 25. Mutation

Replacement vs mutation is frozen: `A = expr` is replacement through the
assignment kernel; `A .= expr` mutation syntax **does not exist** (no
token — verified in the lexer/parser). Current MVM has no scalar
in-place mutation operation. The only mutation channel today is Mutate
parameter access on a storage-backed value, and its only element
operations are unavailable — so v0 executes no user mutation at all. The
carrier model (§14) already separates Read/Mutate capability so the
future `.=` does not require redesign.

## 26. Alias model

Legal aliasing is mandatory: Read/Mutate carriers may share one V;
mutation through a Mutate carrier is visible through every alias; no
exclusivity and no noalias anywhere (Step 236 §14). Representation: the
value table + handles makes sharing structural; a `unique_ptr`-style
representation is forbidden precisely because it imposes exclusivity and
would reject valid programs. Consume expires every caller alias rooted in
V (`ExpiredConsumedRoot`); expired aliases never revive, and a same-V
return creates the obligation in the result carrier without rebasing old
aliases (sanity case K). Runtime use of an expired alias cannot occur in
a certified program; representation-wise, alias slots hold no independent
ledger claim, so there is nothing to double-clean.

## 27. Function frame

`RuntimeFrame` (minimal): the executing `CallableSymbolId`; a slot vector
indexed by a preparation-assigned dense slot index derived from
`BindingId` (BindingId → slot index map lives in the prepared callable,
not rebuilt at runtime); the frame's cleanup ledger slice; the caller
continuation (return address in the prepared body); the result staging
slot. No AST metadata, no names, no contract copies in the frame.
Analysis artifacts (`SourceProgramSemanticAnalysis`, contracts,
certificate) are immutable during execution; runtime state is per-run and
independent (multiple sequential or concurrent runs share nothing).

## 28. Parameter establishment

Frozen order (Step 236 §10): caller evaluates all arguments strictly
left-to-right → the complete transfer set is validated (already proven at
analysis; runtime re-validates the concrete transfer set structurally as
an engine assertion) → all parameter carriers established atomically →
callee body executes. A rejected establishment commits nothing (Phase
A/B shape preserved at runtime). In the v0 scalar subset all parameters
are CallerRetains; establishment creates a borrow carrier per parameter.
Consume (no source spelling) and Mutate-on-scalar (no mutation op) cannot
appear in the v0 subset, but the frame machinery implements all three
establishment kinds so Vector/Struct eras need no new frame model.

## 29. Read / Mutate / Consume (runtime behavior)

- **Read**: parameter slot = `Carrier(V, BorrowRead)`. Callee reads the
  same logical V; callee rebinding of the parameter slot is a local slot
  event invisible to the caller (Step 236 parameter-rebind theorem);
  caller slot, ownership, and ledger entry unchanged; after return the
  caller is untouched.
- **Mutate**: `Carrier(V, BorrowMutate)`. Writes go to the same V/storage;
  all aliases observe them; caller retains the obligation. Not exclusive;
  other aliases remain valid.
- **Consume**: at entry (atomically with the whole transfer set): caller
  slot → Empty; caller aliases rooted in V expire; the ledger entry moves
  to the parameter's Owned carrier; V itself is untouched. The transfer
  happens even if the body never uses the parameter. A later parameter
  rebind discharges/transfers/stages the owned value first (Step 236
  §16.8). Whole-set atomicity: any structural validation failure commits
  zero transfers (sanity cases G/H/I).

## 30. Argument evaluation order

Strictly left-to-right, implemented by sequential evaluation in the
prepared body — never delegated to C++ function-argument evaluation or
container iteration order. All argument effects complete before any
Consume establishment (Step 236 §10; sanity case M for the abrupt path).

## 31. Temporaries

An owned argument temporary keeps caller/full-expression cleanup
responsibility until the call completes (then discharged once); a
consumed temporary transfers its obligation to the callee and is never
cleaned by the caller (Step 236 Prod). If argument k diverges (or the
call boundary is otherwise not reached), earlier owned temporaries are
discharged on the abrupt route exactly once (sanity case M). Read/Mutate
temporaries are not transferred.

## 32. Expression execution

Concrete result model: evaluation of an expression either completes
normally — producing a value carrier (trivial payload or V handle) — or
does not complete (an abrupt control signal, §38). Literals produce
trivial payloads. Binding references read the slot carrier. Binary
operators apply the primitive table (§33). Calls go through §39. There is
no if-expression (unparseable today), no unary operators (unparseable),
no `&&`/`||` (no tokens), no `.=` (no token), no index expression with
runtime semantics (quantity `_[n]`/`_(n)` forms are
`ElementReferenceSemanticsUnavailable` — never in a Valid program).

## 33. Primitive operators

Language primitive operations are NOT external callables: no
`ExternalCallableId` is fabricated for `+`. The prepared body carries
typed primitive nodes (`Add Int64`, `CmpLE Float64`, ...) and the
primitive execution table implements them per §18-§20. Support is decided
per operation+type at preparation (§52).

## 34. Numeric edge semantics

| Operation | Normal | Edge | Rule |
|---|---|---|---|
| Int64 `+ - *` | wrapping | overflow | wraps (NEW candidate, §18) |
| Int64 `/` | — | div-by-zero, `INT64_MIN/-1` | EXCLUDED from subset (YELLOW, needs numeric-edge amendment) |
| Float64 `+ - * /` | IEEE | div-by-zero, overflow, 0/0 | IEEE ±Inf/NaN (NEW candidate, §19) |
| Int64 `< <= == !=` | exact | none | total |
| Float64 `< <= == !=` | IEEE | NaN | unordered rules (§19) |
| Bool `== !=` | equality | none | total |
| Bool `< <=` | — | no frozen rule | EXCLUDED (YELLOW) |
| VectorFloat64 any op | — | no construction/element/equality rule | EXCLUDED with the type (§58) |

No host C++ UB is ever a DualJ rule; no "whatever the hardware does".

## 35. `if`

Statement form only (if-expressions are unparseable today — Step 235
YELLOW). Condition evaluated once; must be Bool (proven at analysis).
Exactly one arm executes; the unselected arm has zero runtime effects.
A missing `else` on a value-demanded path was already diagnosed; on
statement paths the false route simply continues. Post-join abstract
facts (`Choice`/`Unknown` provenance) have no runtime incarnation: the
concrete run carries the actual per-path value (Step 235 I§carrier).

## 36. `while`

Per iteration: evaluate the condition (Bool, proven) from the head state;
if false, exit joining all break exits; if true, execute the body. Zero
iterations always possible. Body-fallthrough and continue take the
backedge — including the backedge cleanup route: bindings introduced in
the body scope die at iteration end, their live owned values discharged
exactly once (Step 235 I§loop fixed point). The loop yields Unit on
normal completion (Step 231). `while true` with no exit diverges — the
engine runs it; divergence is not a runtime detectable event (§49).

## 37. `for` / iteration

Excluded from Reference Execution MVM v0. Verified reality: the only
iteration authority is the conservative seam answering `Unknown` for
everything; there is no concrete iteration protocol (no begin/next/end,
no element ownership rule beyond the uncontemplated
`KnownFreshOwnedElement` case, no iterable runtime value). A `for` loop
therefore cannot appear in any Valid program today (its diagnostics are
AnalysisUnavailable-class), so exclusion costs nothing and invents
nothing. No fake Range.

## 38. `break` / `continue`

Control signals targeting the nearest enclosing loop (targets resolved at
analysis; the prepared body carries the structural target, not a runtime
search). They cross inner lexical scopes — discharging each exited
scope's live owned obligations once — and never cross a callable frame.
They carry no value (Step 231). Runtime representation: a typed control
signal (not a C++ exception, though a host exception may be used as an
invisible plumbing mechanism per §85 analysis — it is never a DualJ
semantic event).

## 39. Call (source-defined)

Dispatch by `ResolvedCallableIdentity::Internal(CallableSymbolId)` → the
prepared callable (§52). Never by name. Sequence: evaluate arguments
left-to-right → establish the transfer set atomically → create the frame
→ establish parameter carriers → execute the body → stage the result →
clean the frame → hand the result carrier to the caller continuation →
caller adopts (owned results) or borrows (borrowed results). The
completion envelope (`NormalOnly/MayDiverge/AlwaysDiverges`) is a static
contract fact, not a runtime timeout: a `MayDiverge` callee either
returns normally or never returns.

## 40. Recursion

Runtime recursion is ordinary callable dispatch: the self-call is a
normal frame creation keyed by the same `CallableSymbolId` — no name
special-casing, no provisional-contract awareness (that machinery is
analysis-time only). Real Valid source programs contain no recursion
today (no source spelling for a provisional contract; mutual recursion is
Unavailable), so the subset is recursion-free in practice while the
engine is recursion-capable by construction. A host stack-depth/resource
limit is a host resource class (§49), never a semantic recursion limit.

## 41. Result staging

Concrete staging (incarnating §6): evaluating a `return E` / tail
expression first fully produces the result value (performing any Move —
invalidating the source binding, any Copy — creating the fresh value);
the result's cleanup obligation moves onto the frame's staging carrier;
ONLY THEN does frame-exit cleanup run (the staged value is protected;
moved-from bindings correctly get no discharge); then the boundary
handoff; then caller adoption creates the caller-side obligation. A
callee must never clean its result during local cleanup outside staging.
Tail and explicit return share this single path — there is one staging
implementation, not two.

## 42. Owned return

The caller receives the result carrier plus its obligation (adoption).
The callee's frame cleanup provably did not touch the staged value.
SemanticallyIndependent results are fresh values (Copy or computed);
SameValue(Pi) results return the consumed parameter's same V through the
staging path — identity chain caller V → callee V → result V, no new
ValueInstance (Step 236 §17).

## 43. Borrowed return

A borrowed result crosses as a borrow carrier (Read/Mutate per contract)
rooted in a caller-retained V; NO ledger entry is created or moved. The
runtime representation keeps borrow carriers out of the ledger, so a
borrow cannot accidentally own. The runtime does not police lifetimes —
the program was certified — but the representation makes accidental
ownership structurally impossible. In the v0 scalar subset borrowed
results do not arise (scalars are Copy/Owned; Borrowed scalar results
require caller-retained scalar parameters with a borrowed-result
contract, which private formation does not produce); the machinery is
part of the model for Vector-era contracts.

## 44. Same-V return

Consume-then-return-same-V: the result carrier adopts V and its single
obligation; the caller's pre-call aliases stay expired (sanity case K);
the caller must derive any new alias from the result. Identity is
preserved end-to-end; no rebase, no revival.

## 45. Cleanup order

Frozen order facts (§6): result staging before frame cleanup; scope-exit
discharge before projection; overwrite retirement inside assignment;
backedge routes once per iteration. Order AMONG independent obligations
in one scope: not frozen by any prior authority — and not
source-observable in v0 because cleanup performs no user-visible effect
(pure resource retirement). Reference rule: the prepared callable runs
the analysis-recorded per-edge cleanup action schedule (canonical lexical
declaration order, as emitted by Step 235), giving full determinism
without inventing a semantic order. If cleanup ever gains observable
effects, an explicit order freeze is required first (YELLOW, recorded).

## 46. Scope exit

The prepared body's scope structure mirrors Step 233 lexical scopes
(IfThen/IfElse/WhileBody/ForBody/DiscardBlock/CallableRoot). Exiting a
scope on any route (normal, break, continue, return) discharges the live
owned obligations of bindings introduced in that scope, once each, then
drops the slots. Outer binding state changes made through
outward-resolved assignments survive (Step 233 §18). Lexical scopes and
the frame stack are distinct: return unwinds scopes to the frame
boundary; break/continue unwind to their loop target inside one frame.

## 47. Program entry execution

Input: a `SourceExecutionReadinessCertificate` bound to the same
program-analysis instance as the prepared image (§56). The engine: (1)
validates the provenance binding; (2) locates the prepared callable for
`certificate.entry`; (3) verifies structurally that the prepared callable
is entry-shaped (zero parameters — already eligibility-proven); (4)
creates the entry frame with an empty argument list; (5) executes. No
argument injection (no argc/argv/environment authority exists).

## 48. Program termination

On the entry frame's normal return with a Unit result: the boundary
adopts and immediately discharges the trivial Unit disposition (no
rendering — host display is Step 241 tool behavior), the entry-frame
cleanup drains in semantic order, and the run-wide ledger must read zero
active obligations. Zero → `Normal`. Nonzero → engine invariant failure
(implementation bug, never a user diagnostic). OS teardown is never
consulted.

## 49. Fatal / divergence / host cancellation

Runtime outcome taxonomy (distinct types, never one `RuntimeError`):

- **Source semantic invalidity** — impossible by construction (Step 238
  gate); not a runtime outcome.
- **EngineFault** — implementation failure / violated internal invariant
  (e.g., an Empty slot read, a ledger imbalance). NOT StructuredFatal,
  NOT a user error.
- **ResourceExhaustion** — host limits (stack depth, memory, an optional
  host-side step limit). A host/runtime fact, never a language semantic.
- **StructuredFatal** — the reserved DualJ fatal channel (Step 238-A §7).
  Current source/runtime support: ABSENT. No panic operation exists; this
  research invents none. The outcome type reserves the channel.
- **Divergence** — not an outcome. The execution API returns only upon
  termination; a diverging program simply never returns. There is no
  `Outcome::Diverged` (this is the type-correct reading of Step 238-A §7
  and is adopted).
- **Host cancellation** (user interrupt, test step limit) — a host-layer
  result, neither Diverged nor StructuredFatal.

## 50. External callable boundary

External callables carry canonical contracts but no implementation in v0:
the reference capability authority answers Unavailable for every
`ExternalCallableId` (Step 238 readiness then blocks any reachable
external). Future shape (boundary, not implementation): a
`ReferenceExternalCallableBinding` is a host adapter registered under a
resolved `ExternalCallableId` that must obey the canonical contract
exactly — it cannot decide its own Copy/Move, change result relations,
exceed mutation permissions, or fabricate borrow lifetimes. The contract
is the authority; the binding is a servant. No FFI in Step 240.

## 51. Intrinsic operations

Two disjoint categories: **language primitive operations** (`+ - * /`,
comparisons on supported type pairs) — executed by the primitive table,
no callable boundary, no ExternalCallableId; and **external callables**
(§50) — a real callable boundary with a contract. v0 has no builtin
Vector construction/index intrinsics; Vector construction today is an
external declaration and stays on that side of the boundary.

## 52. Reference preparation architecture (FROZEN candidate, GREEN)

```
SourceProgramSemanticAnalysis  (immutable; has ProgramAnalysisInstanceId)
        │  prepareReferenceProgram()
        ▼
ReferenceProgramPreparation    (immutable; binds the same instance id)
   ├─ per callable: PreparedReferenceCallable | UnsupportedCallable(reason)
   └─ implements SourceExecutionCapabilityAuthority:
        internal symbol  → Supported iff Prepared
        external id      → Unavailable (v0)
        │
        ▼  analyzeProgramExecutionReadiness(analysis, selection, preparation)
SourceExecutionReadinessCertificate  (carries entry + reachable ids + instance id)
        │  executeReferenceProgram(preparation, certificate)
        ▼
ReferenceTermination (Normal(Unit) | StructuredFatal(reserved)
                      | EngineFault | ResourceExhaustion)
```

Preparation derives, per source callable, an immutable **prepared
executable** from the already-analyzed artifacts: the function's syntax
structure, its `BindingId` set (→ dense slot layout), its callees as
`ResolvedCallableIdentity`, typed primitive operations, the static
Copy/Move transfer markers, the per-edge cleanup action schedule recorded
by Step 235, and the result staging points. It validates that every
construct is in the supported subset, yielding per-callable
Prepared-or-Unsupported(typed reason) — so an unreachable unsupported
callable never blocks an entry (matching the Step 238 readiness algebra
exactly; sanity case R).

## 53. Executable representation / HIR decision

Decision: **(B/D) a semantically-annotated executable preparation** — not
raw AST, not MIR.

- Why not raw AST (A): raw `SourceSyntaxNode` carries spellings and spans,
  not `BindingId` slots, resolved callee identities, typed operators, or
  cleanup schedules; interpreting it would force the runtime to re-run
  lexical/type/ownership queries per step — fragile and a second
  semantics (forbidden).
- Why not MIR (C/E): SSA, machine CFGs, pointer lowering, alloca/load/
  store are backend concerns; introducing them here violates
  semantics-first and would make host pointers a source of identity.
- The preparation (D): a small immutable per-callable structure carrying
  exactly the resolved semantic facts §52 lists. It is a lossless
  projection: `BindingId`, `CallableSymbolId`, evaluation order, scope
  boundaries, staging boundaries, transfer modes, and cleanup actions are
  preserved verbatim from the analysis; it infers NOTHING new. Quantity
  spelling is already irrelevant post-resolution. It is not a future
  LLVM IR and shares no pointer concepts with one.

## 54. Execution capability authority integration

`ReferenceProgramPreparation` implements
`SourceExecutionCapabilityAuthority`: `queryExecutionAvailability(
internal s)` = Supported iff `s` prepared; `(external x)` = Unavailable
(v0). Support is precise: a callable whose body uses anything outside the
subset is Unsupported with a typed reason (`UnsupportedRuntimeType`,
`UnsupportedPrimitiveOperation`, `UnsupportedControlForm`,
`UnsupportedIterationProtocol`, `ExternalBindingUnavailable` — exact enum
is Step 240's). Per-callable, non-transitive answers: reachability is
Step 238's job (§120 of the mission).

## 55. Readiness-cycle analysis

Dependency direction is acyclic by construction: (A) semantic analysis →
(B) preparation (reads only A; per-callable representability) → (C)
readiness (reads A + B) → (D) execution (reads B + certificate). Nothing
flows back: preparation never asks readiness; execution never rebuilds
analysis. The `prepare → readiness → execute` sketch in mission §161 is
adopted with the preparation acting as the capability authority. No
`readiness → build engine → readiness` loop exists.

## 56. Certificate/program provenance (Step 238-B required)

Problem (mission §98/§99, real): `SourceExecutionReadinessCertificate`
today carries only `entry` + reachable id vectors; `ExplicitSymbol`
resolution checks only that the id exists in the unit. A certificate
issued for analysis A can be presented alongside a prepared image of
analysis B — `CallableSymbolId{1}` exists in both. Verdict: this is an
execution-safety gap with a SMALL bounded fix, classified RED-severity
for Step 240 start but not a Step 239 blocker:

- **Step 238-B amendment REQUIRED as Step 240 work item #1**: add an
  opaque `ProgramAnalysisInstanceId` (a process-local nonce, e.g. a
  monotonically issued 128-bit token) to `SourceProgramSemanticAnalysis`,
  copied into every certificate issued from it. Program-layer types only
  — Contract Core schema/serialization untouched.
- Preparation binds the same id; `executeReferenceProgram` requires
  `certificate.instanceId == preparation.instanceId`, else EngineFault
  (API misuse, not a user diagnostic).
- The id is a runtime safety guard, NOT a persistent program identity:
  no serialization, no cross-process meaning, no fingerprint claims. A
  persistent content fingerprint is a separate future question (YELLOW).

## 57. Cross-program identity adversary

Program A: `CallableSymbolId{1}`; Program B: `CallableSymbolId{1}`.
A's certificate + B's image: rejected at §56's check (sanity case Q).
Same-analysis re-execution: allowed (fresh runtime state per run).
Two preparations from one analysis: share the instance id, both valid —
acceptable (they are semantically identical artifacts).

## 58. First executable subset — Reference Execution MVM v0 (FROZEN candidate, GREEN)

INCLUDE (all real, parse-legal today): Unit / Int64 / Float64 / Bool
literals; binding reads; implicit first-bind and explicit `x : T`
declarations; Copy assignment; reinitialization after overwrite; binary
`+ - *` on Int64 (wrapping), `+ - * /` on Float64 (IEEE), comparisons
`< <= == !=` on Int64 and Float64, `== !=` on Bool; `if`/`else`
statements; `while`; `break`/`continue`; source-defined function calls
with CallerRetains parameters (including nested capture-free callees);
`return` / bare return / tail expression; `discard` (only
authority-certified discards reach execution); quantity identifiers as
ordinary variables; explicit `-> Unit` zero-arg root entry.

EXCLUDE (with reasons): VectorFloat64 (no construction, no element ops,
no comparison rule — §21); Int64 `/` (§18); Bool `< <=` (§20); external
callables (no runtime bindings — §50); `for` (no iteration protocol —
§37); `\` left-divide (no numeric semantics — never Valid anyway);
quantity element/iteration forms (semantics unavailable); capture
(unavailable); recursion in practice (no source spelling); direct
recursion via declared contracts (API-only; engine-capable, untestable
from source today); `if`-expression and unary minus (unparseable);
`.=`/indexing (no tokens); Consume (no source spelling); Mutate-observable
operations (none exist for scalars); `==` on VectorFloat64 (no rule);
Never (unrepresented); panic/StructuredFatal (absent); I/O, String,
Struct, modules (absent).

Usefulness floor (mission §158): the subset runs real multi-function
numeric programs with branches and loops — demos in §54 of the final
report; it is not an empty-program gate and not a special test dialect
(every construct is a real DualJ legal program).

## 59. Excluded features

See §58's exclusion list; each exclusion is a named gate with a typed
preparation reason, never a silent failure. An excluded-but-reachable
callable makes the entry NotExecutable through ordinary Step 238
readiness; an excluded-unreachable callable costs nothing.

## 60. Struct compatibility pressure test

Required verdict: the model supports a future
```
struct State
    psi: Vector<Float64>
    energy: Float64
end
```
without redesign and without C-layout/class-identity/reference-semantics
freeze: an aggregate value is one `RuntimeValueInstance` whose storage
object has heterogeneous element regions; fields are projection paths
(resolved identities), not raw offsets; structural Move re-carriers the
whole V (frozen: no field-partial Move today); structural Copy
duplicates the aggregate payload into a fresh V; field access yields a
borrow carrier rooted in the aggregate V (the same mechanism as Vector
aliases); cleanup of the aggregate is one ledger entry retiring the
whole storage. Nothing in Binding/ValueInstance/StorageObject needs to
change; nothing in §9-§15 assumes scalar-only payloads. Self-referential
owner+view aggregates remain deferred, and nothing here makes them
impossible later. NO struct syntax or implementation is introduced.

## 61. Self-host pressure

Future compiler-in-DualJ needs records/enums, bytes/text, collections,
maps, files. The foundation extends: new MVM types are new payload
classes behind the same V/S separation; collections are storage-backed
values on the same ledger; text/bytes are storage objects; maps need no
binding-model change. This is a compatibility argument, not a commitment
to design those types now.

## 62. Differential-backend oracle

The reference engine is the semantics-made-executable: a future
LLVM/AUTO backend must agree with it on the observable set (§63) for the
same program, never the reverse. Reference results are the expectation;
backend deviations are backend bugs. The engine's determinism (no hash
iteration, fixed operation order, fixed cleanup schedule) is what makes
it oracle-grade.

## 63. Observable-semantics boundary

Comparable across engines: returned/produced values (including through
the test invocation API), visible mutation effects (when mutation
exists), termination class (Normal / StructuredFatal / nontermination),
numeric results under Strict, and semantic cleanup invariants
(exactly-once, zero-at-termination). NOT comparable (not
source-observable): host addresses, allocation patterns, RuntimeValueInstanceId
numbering, trace event IDs, scheduling/optimization-invisible event
order, storage capacity.

## 64. Feature matrix

| # | Feature | Parse | Semantics | Runtime rule determined? | Reference v0 | Reason |
|---|---|---|---|---|---|---|
| 1 | Unit literal/value | yes | yes | yes (zero-size tag) | IN | §17 |
| 2 | Int64 literal | yes | yes | yes (wrapping arith, NEW rule) | IN | §18 |
| 3 | Float64 literal | yes | yes | yes (IEEE strict, NEW rule) | IN | §19 |
| 4 | Bool literal | yes | yes | yes | IN | §20 |
| 5 | VectorFloat64 type | yes | yes | no construction/element/equality | OUT | §21 |
| 6 | binding read | yes | yes | yes (slot carrier) | IN | §10 |
| 7 | implicit first-bind | yes | yes | yes | IN | §24 |
| 8 | explicit `x : T` | yes | yes | yes (Empty slot) | IN | §10 |
| 9 | Copy assignment | yes | yes | yes (fresh payload) | IN | §22 |
| 10 | Move assignment (Vector) | yes | yes | yes (model) but no Vector values | OUT w/ type | §23 |
| 11 | reinitialization | yes | yes | yes | IN | §24 |
| 12 | overwrite | yes | yes | yes (retire-then-commit) | IN | §24 |
| 13 | `.=` mutation | no token | n/a | n/a | OUT | §25 |
| 14 | `+` | yes | yes | yes (Int64 wrap / Float64 IEEE) | IN | §33 |
| 15 | `-` (binary) | yes | yes | yes | IN | §33 |
| 16 | `*` | yes | yes | yes | IN | §33 |
| 17 | `/` Float64 | yes | yes | yes (IEEE) | IN | §34 |
| 18 | `/` Int64 | yes | yes | no edge authority | OUT | §18 |
| 19 | `\` left-divide | yes | no (always invalid) | no numeric rule | OUT | §44 mission |
| 20 | `< <=` Int64/Float64 | yes | yes | yes | IN | §34 |
| 21 | `== !=` Int64/Float64/Bool | yes | yes | yes | IN | §34 |
| 22 | `< <=` Bool | yes | yes (type-level) | no ordering rule | OUT | §20 |
| 23 | `== !=` VectorFloat64 | yes | yes (type-level) | no value rule | OUT | §21 |
| 24 | unary `-` | no | n/a | n/a | OUT | §32 |
| 25 | `&&`/`||` | no tokens | n/a | n/a | OUT | §32 |
| 26 | `if`/`else` statement | yes | yes | yes (one arm) | IN | §35 |
| 27 | `if` expression | no | (law frozen) | n/a | OUT | §35 |
| 28 | `while` | yes | yes | yes | IN | §36 |
| 29 | `for` | yes | authority=Unknown | no protocol | OUT | §37 |
| 30 | `break`/`continue` | yes | yes | yes (targeted signal) | IN | §38 |
| 31 | function call (internal) | yes | yes | yes (frame + transfer set) | IN | §39 |
| 32 | nested capture-free call | yes | yes | yes | IN | §39 |
| 33 | direct recursion | yes | API-only (provisional) | yes (ordinary dispatch) | engine-ready | §40 |
| 34 | mutual recursion | partial | Unavailable | n/a | OUT | §40 |
| 35 | `return` / bare return | yes | yes | yes (staging) | IN | §41 |
| 36 | tail expression | yes | yes | yes (same staging) | IN | §41 |
| 37 | `discard` | yes | authority-gated | yes (dispose + Unit) | IN | §52 mission |
| 38 | quantity identifier `\\psi` | yes | yes | yes (ordinary binding) | IN | §45 mission |
| 39 | quantity element `_[n]` | yes | Unavailable | no | OUT | §32 |
| 40 | quantity iteration `_(n)` | yes | Unavailable | no | OUT | §32 |
| 41 | external call | yes | yes (contract) | no binding | OUT | §50 |
| 42 | Consume parameter | no spelling | yes (contract) | yes (model) | OUT (unreachable) | §29 |
| 43 | Mutate-observable op | no | yes (contract axis) | yes (model) | OUT (none exist) | §29 |
| 44 | capture | yes | Unavailable | no | OUT | §6 |
| 45 | panic / StructuredFatal | no | channel reserved | reserved only | OUT | §49 |
| 46 | Never | no | unrepresented | no | OUT | §16 |
| 47 | Struct | no | no | pressure-tested only | OUT | §60 |
| 48 | I/O / String / Text | no | no | no | OUT | §95 mission |
| 49 | modules / globals | no | deferred | no | OUT | §147 mission |
| 50 | explicit `-> Unit` entry | yes | yes | yes (§47-§48) | IN | §47 |

## 65. Operator matrix

| # | Operator | Parse | Semantic authority | Runtime rule | v0 |
|---|---|---|---|---|---|
| 1 | `+` Int64 | yes | yes | wrapping add | IN |
| 2 | `+` Float64 | yes | yes | IEEE add | IN |
| 3 | `-` Int64 | yes | yes | wrapping sub | IN |
| 4 | `-` Float64 | yes | yes | IEEE sub | IN |
| 5 | `*` Int64 | yes | yes | wrapping mul | IN |
| 6 | `*` Float64 | yes | yes | IEEE mul | IN |
| 7 | `/` Float64 | yes | yes | IEEE div (Inf/NaN edges) | IN |
| 8 | `/` Int64 | yes | yes | no div-zero authority | OUT |
| 9 | `<` Int64/Float64 | yes | yes | exact/IEEE less | IN |
| 10 | `<=` Int64/Float64 | yes | yes | exact/IEEE less-equal | IN |
| 11 | `==` Int64/Bool | yes | yes | exact equality | IN |
| 12 | `==` Float64 | yes | yes | IEEE equality (NaN false) | IN |
| 13 | `!=` all scalar | yes | yes | negation of `==` | IN |
| 14 | `<`/`<=` Bool | yes | type-level only | no ordering rule | OUT |
| 15 | `==`/`!=` VectorFloat64 | yes | type-level only | no value rule | OUT |
| 16 | `\` any | yes | always InvalidOperandType | none | OUT |
| 17 | unary `-` | no | n/a | none | OUT |
| 18 | `=` assignment | yes | canonical kernels | §24 order | IN |
| 19 | `.=` | no token | n/a | none | OUT |
| 20 | `()` unit | yes | yes | tag | IN |

## 66. Semantic gap map

GREEN (frozen, executable): everything in §58's INCLUDE list; the full
call/transfer/cleanup machinery; staging; entry boundary; preparation
architecture; provenance fix design.

YELLOW (bounded, non-blocking): Int64 `/` edge rule (needs a numeric-edge
amendment — either a total wrapping rule or a fatal channel); Bool
ordering rule; VectorFloat64 construction/element/equality runtime rules
(needs the Vector execution gate); concrete iteration protocol; cleanup
order among independent obligations (unobservable in v0; freeze required
before cleanup gains effects); FPU strictness engineering; persistent
program fingerprint (runtime nonce suffices now); direct-recursion source
spelling; user-facing Consume spelling; CLI observability (Step 241).

RED (checked, none remaining for the subset): integer overflow (RESOLVED
by the §18 new wrapping rule); integer divide-by-zero (RESOLVED by
exclusion); float edge behavior (RESOLVED by the §19 IEEE rule); Vector
execution (RESOLVED by exclusion + Move-ready model); cross-program
certificate misuse (RESOLVED by design — Step 238-B nonce, §56);
readiness/preparation cycle (RESOLVED, acyclic — §55); raw-AST execution
(RESOLVED by §53); cleanup-vs-staging order (already frozen); Struct
foundation (pressure test passes — §60). No RED stands inside Reference
Execution MVM v0.

## 67. Value-transfer sanity certificate

A temporary Python model (`/tmp/step239_sanity.py`, not committed)
implements the entity constitution and exercises: Copy scalar (fresh V,
source intact); Move vector (same V/storage, source emptied, obligation
re-homed); move-then-reinitialize; Read call (shared V, no obligation);
Mutate call (alias-visible mutation, caller retains); Consume call
(emptied caller, transferred obligation, same storage); Consume+Consume
duplicate rejected pre-transfer with zero commit; multi-arg Consume
atomicity (no partial commit); owned return staging surviving frame
cleanup + caller adoption; same-V consume-return with expired aliases
staying expired; borrowed return carrying no obligation; later-argument
divergence cleaning the earlier temporary exactly once; overwrite
retiring old once before commit; branch-scope discharge; program
termination draining to zero; cross-program certificate rejection;
per-callable preparation × reachability (reachable blocks, unreachable
does not). Result: `SANITY_PASS cases=36 transfer_cases=17
cleanup_cases=11 provenance_cases=2 preparation_cases=2`. This is a
finite executable model certificate, not a proof.

## 68. Cleanup sanity certificate

Same model, cleanup ledger invariants asserted per case: normal return
(staged result protected), explicit return and tail (one staging path),
break/continue scope discharge, overwrite retirement, move-source
re-homing, consume-source transfer, returned-owned adoption,
borrow-alias never cleans, abrupt-route temporary discharge, normal
program termination leaves zero active obligations, and the conceptual
fatal path follows the same abrupt-route discipline. Double cleanup and
cleanup-without-responsibility are hard assertion failures in the model.
`cleanup_cases=11` within the §67 certificate.

## 69. Representation alternatives (evaluated)

- **A. Recursive `std::variant` values**: collapses identity into payload;
  cannot represent two carriers sharing one V (Read/Mutate aliases,
  same-V returns) without faking; alias expiration inexpressible.
  Rejected on fidelity.
- **B. Uniform object table**: faithful for everything, but forces heap
  identity on trivial scalars with zero observable benefit; scalar
  arithmetic becomes table traffic; auditability unchanged, performance
  and simplicity worse. Rejected on proportionality (kept as the fallback
  if erasure ever proves unsound).
- **C. Hybrid (adopted)**: inline trivial payloads + value/storage tables
  for identity-sensitive values + separate ledger. Fidelity where
  observable, erasure where not; struct/view/self-host extensible (§60,
  §61). Criteria weighed: semantic fidelity, auditability, performance,
  alias support, cleanup accounting, Struct/View futures, self-host
  extensibility.

## 70. Production blueprint (Step 240)

New module family (names follow repo style; exact names may shift):
- `include/lib/DualJ/Runtime/ReferenceRuntimeValue.h` — payload types,
  `RuntimeValueInstanceId`, storage table, carrier, ledger.
- `include/lib/DualJ/Runtime/ReferenceProgramPreparation.{h,cpp}` —
  `prepareReferenceProgram(const SourceProgramSemanticAnalysis &)`;
  per-callable prepared/unsupported verdicts; implements
  `SourceExecutionCapabilityAuthority`; binds the instance id.
- `include/lib/DualJ/Runtime/ReferencePreparedCallable.h` — the immutable
  executable structure (slot layout from BindingIds, resolved callees,
  typed primitives, transfer markers, cleanup schedule, staging points).
- `include/lib/DualJ/Runtime/ReferenceExecutionContext.{h,cpp}` — per-run
  state: frame stack, value/storage tables, ledger, primitive table,
  `executeReferenceProgram(preparation, certificate)`.
- Test-only: `invokeValidatedCallable` direct-invocation API for scalar
  observability (never a product entry); optional deterministic trace
  events (CallEnter/CallExit/BindingEstablished/Copy/Move/Cleanup/Return).
- Step 238-B amendment FIRST: `ProgramAnalysisInstanceId` nonce on the
  analysis + certificate (program-layer types only).
- Dedicated test target `check-dualj-reference-execution` with real
  `.duj` fixtures executed end-to-end.

## 71. Step 240 scope

Bounded: Reference Execution MVM v0 (§58) end-to-end — preparation,
capability authority, execution context, entry execution, ledger
invariant assertions, real multi-function numeric fixtures with branches
and loops, direct-invocation test API, provenance guard. NOT in Step 240:
Vector execution, externals/FFI, for-loops, fatal channel, loader, CLI,
trace viewer, performance work.

## 72. Revised runnable estimate

Step 239 found no new structural RED inside the subset; the one required
prior change (Step 238-B nonce) is small. Estimate: **Step 240 reference
executor production is feasible in one bounded step**; Step 241 loader +
CLI delivers `dualj run file.duj`. Best 240 (executor runs in-memory
buffers via test harness), likely 241 (CLI-runnable), conservative 242 —
unchanged from Step 238's estimate.

## 73. GREEN

Runtime entity model; dual-track representation with proof-preserving
erasure; ownership carrier model; separate cleanup ledger; Copy/Move
mappings; Read/Mutate/Consume mappings; transfer atomicity; argument
order; assignment/reinit; staging-before-cleanup; cleanup schedule
reuse; entry execution; outcome taxonomy (no Outcome::Diverged);
Int64 wrapping rule (new, marked); Float64 IEEE strict rule (new,
marked); numeric exclusions; executable representation decision; acyclic
preparation architecture; per-callable capability answers; provenance
fix design; first subset with zero internal RED; Struct/self-host
pressure tests pass; observable boundary for differential testing.

## 74. YELLOW

Int64 `/` edge rule; Bool ordering; Vector runtime rules (construction/
element/equality); iteration protocol; independent-obligation cleanup
order (currently unobservable); FPU strictness engineering; persistent
program fingerprint; direct-recursion and Consume source spellings;
discardability production authority (conservative); CLI observability.

## 75. RED

None inside Reference Execution MVM v0. One execution-safety hardening
is REQUIRED before/at Step 240 start: Step 238-B provenance nonce (§56) —
bounded, program-layer-only, no schema impact.

## 76. Baselines after

All eight targets re-run PASS with identical counts (§3 list). Research
touches no production code.

## 77. Files changed

One new file: this document. No `include/`, `lib/`, `unittests/`, or
CMake changes. Temporary sanity model at `/tmp/step239_sanity.py` (not
committed).

## 78. Commit

`document reference execution runtime constitution` — single research
doc staged by exact path; no push.

## 79. Repository safety

No reset/restore/stash/rebase at any point; six user-owned untracked
docs untouched and unstaged; frozen research documents unmodified;
Contract Core V0 remains PRE-FREEZE (no schema proposals here).

## 80. Gate verdict

Every mission §205 GO requirement holds: logical entity model frozen;
Binding/ValueInstance/StorageObject preserved and separated; payload vs
identity separated; ownership carrier and cleanup ledger defined;
Copy/Move/Read/Mutate/Consume mappings defined; transfer atomicity and
argument order defined; assignment/reinit/mutation defined; staging and
cleanup ordering defined; entry boundary and outcome taxonomy defined;
primitives explicit; numeric ambiguity removed from the subset; runtime
never rechecks semantics; executable representation chosen and bounded;
preparation/readiness acyclic; per-callable capability defined;
cross-program provenance addressed (Step 238-B, bounded); first subset
useful and zero-RED; Vector/Move and Struct pressure tests pass;
observable boundary defined; Step 240 architecture bounded; no
production code changed; baselines unchanged.

**Step 239 Research: PASS / FROZEN. Step 240 Reference Executor
Production Gate: OPEN** (first work item: Step 238-B provenance
amendment). NOW SAFE TO IMPLEMENT STEP 240 REFERENCE EXECUTOR.
