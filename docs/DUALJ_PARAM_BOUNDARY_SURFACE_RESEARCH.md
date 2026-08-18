# DualJ PARAM-BOUNDARY-SURFACE-R — Parameter Boundary / Ownership / Caller-Intent Surface Research

Status: DEEP LANGUAGE-DESIGN + REPOSITORY AUDIT ONLY. No production code
and no test was changed by this document. The reviewer decides the
surface freeze gate from this report.

```text
Struct v0 Closure S4: PASS / FROZEN
DualJ PARAM-BOUNDARY-SURFACE-R: RESEARCH COMPLETE — SURFACE FREEZE PLAN READY
```

## 1. Repository authority audit

Verified against production code (no inference from docs):

- **BoundaryOwnership** (`PublicContract.h:36-39`): `CallerRetains` /
  `OwnershipTransferred` — "changing between these two states changes
  caller-visible ownership semantics in either direction and is breaking
  by default" (`classifyBoundaryOwnershipCompatibility`,
  `PublicContract.h:106-113`: any change = Breaking).
- **AccessPermission** (`PublicContract.h:44-47`): Read / Mutate, with
  the explicit law "Mutation does not imply exclusivity or no-alias".
  Compatibility is directional and asymmetric: Mutate→Read Compatible,
  Read→Mutate Breaking (`PublicContract.h:115-127`).
- **ShapePermission / StoragePermission / IoPermission / PanicPermission /
  CallableCompletion / NumericContract**: separate public axes, each with
  its own compatibility classifier — the orthogonal contract is real,
  not aspirational.
- **FunctionParameterEntryDisposition::{Borrow,Consume}**
  (`FunctionSemantics.h:54-58`): "Function entry semantics are
  independent of assignment semantics" — the axiom A authority.
- **ParameterContract** = parameter index + BoundaryOwnership +
  retainedAccess (present exactly for CallerRetains) + shape + storage.
  Consume deliberately has NO retained access axis (verified in
  formation, `SourceCallableContractFormation.cpp:588-605`).
- **Result contract**: ResultOwnership{Owned,Borrowed} ×
  ResultRelation{SemanticallyIndependent, SameValueInstanceAsParameter,
  ViewOfParameter, Unspecified} + LifetimeDependency + completion
  envelope.
- **Consume is declaration-only, never inferred**: the formation's
  declaration evidence hardcodes Borrow for every ordinary parameter
  (`SourceCallableContractFormation.cpp:253-298`); body evidence can
  NEVER upgrade a parameter to OwnershipTransferred — a Step-236-family
  body contradiction makes the record Invalid
  (`SourceCallableContractFormation.cpp:361-402`), and a body that
  tries to move a retained parameter out fails closed without any
  Consume upgrade. (Frozen S4: no inference from type/name/body —
  axiom D.)
- **Access is inferred for private bodies**: body-driven positive
  mutation evidence + complete coverage → Read/Mutate/Unknown
  (`ParameterAccessAnalysis.h`, `SourceCallableContractFormation.cpp:
  547-605`); a declared contract turns the inferred fact into a
  VALIDATED ceiling (`checkConformance`). So: AccessPermission is an
  inferred-body-evidence axis with optional declared ceilings;
  BoundaryOwnership is a declaration-evidence axis, period.
- **Recursive callables require an explicit provisional contract**
  (`RecursiveContractRequired`, `SourceCallableContractFormation.cpp:
  352-359`) — a recursive consuming function therefore needs the
  declared surface, exactly like it already needs declared parameter
  types.
- **No overload authority exists**: call resolution is by resolved
  CallableSymbolId with ONE formed canonical contract per symbol
  (SourceCanonicalCallableAuthority / FormationFlowAuthority /
  resolveFormed). Ownership/access modifiers can therefore never become
  dispatch selectors today — there is no dispatch dimension to collide
  with (§24).
- **Caller world facts**: Step-236 applies through
  `applyCanonicalCallSite` (validate arity/types/capability/alias
  transfer set/cleanup → atomic Phase-B commit); argument expression
  effects commit left-to-right BEFORE the boundary; the boundary
  transition is one structured transaction over authority facts
  (Step-236 §10/§17, S4-certified).
- **Lexer/token model**: a closed keyword set (dedicated
  KwFunction/KwStruct/… token kinds, `SourceSyntax.cpp:126-139`) —
  every current keyword is globally reserved. A new modifier need NOT
  follow this model: the parser's parameter slot
  (`SourceSyntax.cpp:595-623`: Identifier|QuantitySymbolCandidate,
  optional `:` type) and call-argument slot parse structurally, so a
  contextual identifier modifier is feasible with two-token lookahead
  and no lexer change (§38).
- **AST precedent for per-argument records**: `SourceSyntaxNode::
  initializers` already parallels `children` for NominalConstruction
  (`SourceSyntax.h:211-214`) — the exact precedent a parallel
  call-argument intent vector needs (§37).
- **Named-vs-ephemeral authority already exists**: the evaluator
  computes `named` from binding evidence (`SourceResultProducer.cpp`,
  S4 §11 audit) — the temporary rule's authority is semantic
  provenance, never syntax category.

### LATENT HAZARD FOUND (pre-existing, must be closed by the surface gate)

`applyCanonicalCallSite` validates each Consume argument against the
ARGUMENT OBSERVATION captured during argument evaluation
(`CallableInvocation.cpp:47-121`) but never re-checks the argument's
`sourceBinding` against the POST-evaluation callerState. A nested call
inside a later argument expression can consume the same V (only
reachable through host-injected Consume contracts today — there is no
source spelling), leaving argument 1's observation stale
(Owned/Valid/ownsCleanup against an already-moved binding). The outer
boundary would then re-transfer an already-consumed V. This is the
§16 adversary. The surface freeze plan below makes the revalidation
law an explicit prerequisite (a generic kernel hardening — not a
surface-specific mechanism).

## 2. Frozen semantic baseline (axioms restated as code-backed facts)

A. Parameter passing != assignment (FunctionSemantics.h + Step-236 §11).
B. Move-semantic argument does NOT auto-Move/Consume (Step-236 §12;
   S4-PARAM-CONSUME-SPELLING-01).
C. Consume = explicit function-boundary ownership transfer.
D. Never inferred (formation evidence above).
E. All argument expressions evaluate normally first; complete call
   application known; alias/transfer set validated; THEN one atomic
   boundary transition (kernel: validation loops at
   CallableInvocation.cpp:47-121 precede ALL mutation; S4-CALL-ATOMIC-01
   certified zero-state-change on rejection).
F. SAME ValueInstance transfers; caller ownership ends; caller binding
   moved/uninitialized; unique cleanup responsibility transfers. No
   Copy, no clone, no replacement V (kernel Phase B mutates only
   binding facts + obligation flags; S4-PARAM-CONSUME-01 certified).
G. Conditional Consume: not a v0 category.
H. Read/Mutate/Ownership/Shape/Storage/Lifetime/Escape orthogonal
   (PublicContract.h).
I. Mutate != Exclusive != NoAlias (PublicContract.h:43).
J. BoundaryOwnership is public contract information (canonical
   contract carries it).
K/L. Both ownership directions are breaking
   (classifyBoundaryOwnershipCompatibility).

## 3. Canonical contract mapping

| canonical fact | current authority owner | explicit source spelling today? | inferred today? | typed-API only? | public-contract stable? | candidate future source representation |
|---|---|---|---|---|---|---|
| SemanticType (parameter) | shared type context + signature | YES (`x: T`) | no | no | yes | unchanged |
| BoundaryOwnership | declared/formed contract | NO (Borrow default only) | never | host injection only | yes | **`consuming x: T`** |
| retained AccessPermission | formation body evidence + declared ceiling | no | private bodies: yes | ceilings via declared contract | yes | deferred (access-surface gate) |
| ShapePermission | formation body evidence + ceiling | no | yes | ceilings via contract | yes | deferred |
| StoragePermission | formation body evidence + ceiling | no | yes | ceilings via contract | yes | deferred |
| LifetimeDependency | result analysis + projection | no | yes | via contract | yes | deferred |
| CapabilityRetention | applied-call evidence + projection | no | yes | via contract | yes | deferred |
| ResultOwnership/Relation/transfer | Step-230 observation + projection | no | yes | via contract | yes | deferred |
| CallableCompletion | completion analysis | no | yes | via contract | yes | deferred |

No second semantic model is created: the surface is a projection that
lowers immediately into these canonical facts (§4).

## 4. Source-surface projection principle

ACCEPTED, with the required discipline: source syntax is an ergonomic
projection of the orthogonal canonical contract; the source modifier
enum is NEVER a parallel semantic authority. The compiler lowers the
modifier into the canonical contract at signature resolution
(seedDeclarationEvidence / prepareFrame — the same single route as
parameter types) and the caller marker into the Step-236 argument
facts; nothing downstream may consult a spelling.

## 5. Declaration-side candidates

| candidate | readability (Julia-style) | parser ambiguity | contextual-keyword feasibility | semantic precision | noalias confusion | Copy/Move collision | verdict |
|---|---|---|---|---|---|---|---|
| A. `consuming x:T` | high — participial, reads as boundary property | none (slot rule) | yes (Identifier + lookahead) | high — boundary intent, not action | none | none | **RECOMMENDED** |
| B. `consume x:T` | medium | none | yes | conflates intent with action; MUST stay free for the VALUE-CONSUME-SURFACE-R expression `consume x` | none | none | REJECT (gate collision, §10) |
| C. `sink x:T` | low (jargon) | none | yes | high | none | none | REJECT (Hylo-specific noun; opaque to scientists) |
| D. `owned x:T` | medium | none | yes | WRONG — suggests Exclusive/Unique/NoAlias/distinct storage (PublicContract.h:43 explicitly denies) | **hard veto** | none | REJECT (§7) |
| E. `take x:T` | medium | none | yes | ambiguous with the ordinary verb "take" in scientific code and identifiers | none | none | REJECT (identifier collision) |
| F. function-level contract syntax only | low for the common case | — | — | complete but heavyweight | — | — | defer as the future ADVANCED surface, not the common case |
| G. compact modifier + advanced contract surface later | high | — | — | — | — | — | **RECOMMENDED architecture (§28-C)** |

`consuming` selection reasoning: it is the participle form — a
boundary property ("a consuming parameter") — while `consume` is the
imperative action reserved for the future destructive value expression
(VALUE-CONSUME-SURFACE-R). Swift SE-0377 already uses `consuming` for
the same declaration-side fact, giving a credible prior art anchor,
but the selection here is driven by the DualJ-internal collision
matrix, not by Swift.

## 6. `move` firewall

REJECTED (`move x:T` / `f(move x)`). DualJ already has a frozen
distinct semantic notion: Move(existing concrete value) — the
whole-value transition over an EXISTING value boundary with SAME-V
identity (S2/S3). Parameter Consume is a call-boundary ownership
transfer with a different sequencing point and different authorities.
Sharing the spelling would produce three confusions: (a) "is the value
moved before or at the boundary?" (sequencing ambiguity), (b) "does
Move's carrier-rehoming law apply?" (kernel ambiguity), (c) C++-user
baggage (rvalue-references are NOT DualJ Consume). Diagnostics must
keep "moved at call boundary by Consume" distinguishable from
"moved by assignment" (§40).

## 7. `owned` firewall

REJECTED. `owned x:T` would import Rust/Mojo/C++-adjacent
connotations of uniqueness/exclusivity/noalias/distinct storage.
DualJ's ownership law denies all of them: Mutate != Exclusive !=
NoAlias (PublicContract.h:43); ownership transfer preserves SAME V
(axiom F). `owned` cannot be rehabilitated by documentation — the
connotation is load-bearing in every ecosystem a DualJ user already
knows.

## 8. Caller-side question

The core UX question — "can a local reader see that x becomes
unavailable afterward without navigating to the declaration?" —
answers YES for DualJ's scientific-audit style: ownership destruction
is locally visible; there is no last-use inference (axiom D), so the
call site is the ONLY place the destruction is visible at all.
Declaration-alone (candidate A) hides destruction; postfix punctuation
(candidate D, Mojo `^`) is unreadable in scientific code AND Mojo's
form is expression-level transfer — the exact sequencing hazard §9
forbids; `consume x` (candidate C) collides with the future
value-consume expression. Therefore: **B** — `f(consuming x)`, a
call-boundary intent marker on the argument slot.

## 9. Caller marker must NOT become an expression-level consume

ACCEPTED as a hard gate item. The marker is `CallBoundaryIntent` —
metadata on the argument SLOT of the Call node — never a
`UnaryConsumeExpression`. Concretely: the marker never schedules
evaluation, never mutates the caller frame, never runs before the
boundary. `f(consuming a, bad())` with `bad()` failing: argument
expressions evaluate left-to-right; the boundary is never reached; a
remains owned; earlier legitimate expression effects remain (the
frozen A/B distinction, S4-ARG-ORDER-01/S4-CALL-ATOMIC-01). The
marker is consumed ONLY inside `applyCanonicalCallSite` validation,
which runs after every argument expression has completed.

## 10. General `consume x` is a different future gate

Confirmed: `y = consume x`, `return consume x`,
`consume object.field` are VALUE-CONSUME-SURFACE-R material
(expression-sequencing semantics). This gate freezes only
call-boundary intent. The `consuming`/`consume` split (participle
modifier vs imperative expression) keeps the two gates
lexically and ontologically disjoint.

## 11. Named owner vs fresh temporary

Best rule — and the repository already has its authority:

- NAMED caller-visible owned source → explicit transfer
  acknowledgement REQUIRED: `submit(consuming x)`.
- FRESH owned ephemeral with no caller binding to preserve (S3
  instantiated result, construction temporary, literal) → direct
  consuming-slot transfer PERMITTED WITHOUT a marker:
  `submit(make_state())`.

Authority: the evaluator's existing `named` computation
(binding-evidence based), NOT syntax category — a parenthesized
expression that happens to be a named identifier is still a named
owner; a call result is an ephemeral even if written in parentheses.
This matches §36 and keeps the marker's purpose narrow: it
acknowledges destruction of caller-visible state; an ephemeral has no
caller-visible state to destroy.

## 12. No last-use inference

FROZEN LAW, restated: `x = make_state(); submit(x); …` — x is
Consume at the boundary ONLY with `submit(consuming x)`. The
compiler MUST NOT silently consume x because it is dead afterward.
Liveness may optimize representation; liveness never creates source
ownership semantics. Consequence for the surface: the marker is the
single source of caller-side Consume evidence (plus the resolved
contract), which is precisely why it must be mandatory for named
owners.

## 13. Copy-semantic values

PROVEN (code-backed): BoundaryOwnership is independent of
AssignmentMode. `n: Int64` passed to an OwnershipTransferred slot
with `f(consuming n)` transfers the SAME semantic ValueInstance; n
becomes moved/unavailable. The kernel's Consume gate consults
ownership + requiresCleanup only — it NEVER branches on assignmentMode
(CallableInvocation.cpp:84-112) — and Phase B marks the source binding
Uninitialized for every consumed argument. NO hidden Copy fallback
exists or is proposed merely because Int64 is cheap/Copy-capable.
(Swift's implicit-copy world and Rust's implicit-Copy-for-Copy-types
are explicitly NOT imported — §48.)

## 14. requiresCleanup independence

Likewise proven: requiresCleanup is independent of BoundaryOwnership.
A consuming slot transfers cleanup responsibility IFF the value
actually requires cleanup (authoritative TypeSemantics); consuming a
cleanup-free value fabricates zero obligations on either side of the
boundary (S4-PARAM-CONSUME-CLEANUP-01). The surface must not encode
"Consume == cleanup type" or "cleanup type == Consume" anywhere in
grammar or diagnostics.

## 15. Alias matrix pressure test

Frozen Step-236 alias law applied to the surface:

- `f(consuming a, b)` with a,b = SAME V: one Consume + one retained
  slot — legal subject to the existing lifetime checks (borrowed
  handle rooted in a consumed value → LifetimeViolation).
- `f(a, consuming b)`, same V: symmetric, legal with the same
  checks.
- `f(consuming a, consuming b)`, same V: AliasConsumeConflict,
  raised during VALIDATION with ZERO ownership state change
  (S4-CALL-ATOMIC-01 certified: q stays Initialized/owned/obligated
  after the rejection).

Because the markers are deferred boundary facts, the C/C rejection
needs no rollback machinery: nothing was committed. This validates the
CallBoundaryIntent design against the alias law.

## 16. Nested-call adversary (mandatory)

`f(consuming x, g(consuming x))`:
1. outer argument 1 evaluates: x observed (Owned, V, obligation).
   OUTER CONSUME NOT COMMITTED.
2. argument 2 evaluates: inner g's Step-236 applies and consumes x —
   x now moved/uninitialized in the caller frame.
3. outer Step-236 validation must NOT trust argument 1's stale
   observation.

Required law (freeze-plan prerequisite): before Phase-B commit, for
every consumed argument with a sourceBinding, the POST-evaluation
callerState entry for that binding must still be Initialized with the
same current ValueInstance, Owned authority, and (iff requiresCleanup)
active cleanup responsibility — otherwise fail with a NEW diagnostic
(kind: StaleConsumedArgument, message "argument ownership was
consumed by an earlier argument expression"), transferring nothing.
This closes the pre-existing latent double-transfer hole documented in
§1 and applies identically to `f(consuming x, g(mutating x))` when
the future mutation surface exists (mutation is then legal; the
outer Consume revalidation passes because the binding stays current).

## 17. Divergence adversary

`f(consuming x, diverge())`: the boundary is never reached (the
existing continuation logic returns before applyCanonicalCallSite);
x remains owned; earlier legitimate expression effects remain
observable. The marker participates in no evaluation path, so the
surface preserves this exactly. Certificate PARAM-SURFACE-DIVERGE-01.

## 18. Reinitialization / pass-through adversary

`x = pass(consuming x)` with contract {parameter:
OwnershipTransferred; result: Owned + SameValueInstanceAs(parameter
0)}: LEGAL under the frozen RHS-first assignment law. Identity chain:
caller x → V; boundary: caller binding moved/uninitialized, external
obligation deactivated exactly once; result application re-establishes
the caller obligation for SAME V under the result carrier (the owned
pass-through branch); ordinary assignment into the now-uninitialized x
moves the SAME V back (moveAssignIntoUninitialized) and rehomes the
carrier to x. Net: x current again with its own V; exactly-one
cleanup responsibility throughout; no Copy, no new V.
Certificate PARAM-SURFACE-PASSTHROUGH-01.

## 19. Caller marker / contract mismatch

Rules (contract remains semantic authority; the marker can never
override it):

- marker present + resolved parameter CallerRetains → ERROR
  ("callable does not transfer ownership of this parameter").
- marker absent + parameter OwnershipTransferred + argument is a
  NAMED caller-visible owner → ERROR ("argument ownership is consumed
  at this call boundary; acknowledge with `consuming x`").
- marker present on a fresh ephemeral / literal / independent
  temporary → LEGAL but redundant (no error; optional lint hint) — a
  uniform grammar avoids special-case fragility and keeps the slot
  future-compatible.
- marker present + no ownership authority (borrowed/view/field) →
  ERROR ("no ownership-transfer authority") — acknowledgement never
  creates capability (§35).

## 20. Mutate call-site acknowledgement

RECOMMEND: do NOT require `f(mutating x)` now. Repository fact:
private bodies already INFER Read/Mutate from body evidence and
complete coverage; existing working source relies on that inference.
Mandatory call-site mutation markers would be a breaking expansion of
the entire existing source universe for a fact that is NOT locally
destructive (mutated arguments remain usable afterward — no local
reader needs the marker to understand the code's future). Public/
exported boundaries get explicit access ceilings through declared/
formed contracts (conformance validates body evidence ≤ ceiling).
Mutation acknowledgement belongs to the future access-surface gate,
where the public/private asymmetry can be designed deliberately.

## 21. Access surface vs ownership surface

RECOMMEND **A**: freeze ONLY the ownership surface now
(`CallerRetains` default, explicit `consuming`); leave Read/Mutate
source spelling to a later gate. Reasons: (i) ownership needs local
acknowledgement (destruction is locally visible; last-use inference
is forbidden — the marker is the only evidence); access does not;
(ii) Read/Mutate inference already exists and adding mandatory call
syntax would break existing source (§20); (iii) the grammar is
designed slot-wise (parameter modifier slots; call-argument intent
slots), so a later access modifier composes positionally without a
grammar dead end — the freeze plan reserves the slot structure (§22).

## 22. Shape / storage future composition

Stress result: the proposed grammar composes. Parameter surface:
`consuming x: T` occupies the OWNERSHIP slot only; future access/
shape/storage modifiers occupy their own reserved slots in a fixed
order (e.g. access before ownership, mirroring the canonical axes'
orthogonality). Call surface: `f(consuming x)` occupies the intent
slot; future per-call access acknowledgements would be additional
slots, not re-interpretations of `consuming`. Design rule frozen
here: at most one modifier per axis; modifier order is fixed; unknown
modifiers are parse errors with recovery at the next comma/paren.
No full syntax is designed now.

## 23. Function types / higher-order functions

v0 has no higher-order callable values, so no callable-type syntax is
touched today. Conceptually: `(T) -> R` and `(consuming T) -> R` are
DIFFERENT callable types — a higher-order caller must know whether
invoking the function reads/mutates/consumes its argument (read/
mutate being access ceilings; consume being ownership transfer).
Ownership/access facts participate in callable-type COMPATIBILITY;
callable type identity can never be reduced to nominal input/output
types alone. This gate freezes only the conceptual requirement; the
type syntax is deferred (no dead end: the modifier is a per-slot fact
that lifts into any future type grammar).

## 24. Ownership modifiers must not become dispatch

PRESERVED and easy: DualJ has NO overload authority at all — call
resolution is by resolved CallableSymbolId with one formed contract
per symbol. `f(x:T)` and `f(consuming x:T)` are the SAME symbol with
contradictory contracts → a declaration contradiction (the existing
one-contract-per-symbol model rejects it), never two overloads. If a
future dispatch authority ever exists, its constitution must
explicitly exclude ownership/access markers from selection — the
marker is an acknowledgement of an already-resolved contract, never a
selector.

## 25. Function type != overload key

The apparent tension resolves because the two concepts belong to
different authorities: callable-type COMPATIBILITY (a typing
judgement over the canonical contract — directional, per
classifyBoundaryOwnershipCompatibility) vs overload RESOLUTION (which
selects a callee — nonexistent in v0, and constitutionally forbidden
from reading contract modifiers in any future design). Ownership
information matters to "can this callable value be used where that
one is expected"; it never matters to "which f did the caller mean" —
the caller names one symbol, and the marker only acknowledges what
that symbol's contract already says.

## 26. Public API compatibility

Using the frozen directional constitution
(classifyBoundaryOwnershipCompatibility):

- CallerRetains → Consume: BREAKING. Existing named-owner call sites
  fail to compile with the missing-acknowledgement diagnostic
  (loudly, never silently); the canonical contract fingerprint
  changes.
- Consume → CallerRetains: BREAKING. Existing `consuming` markers
  become mismatches (redundant-marker diagnostic); fingerprint
  changes.
- Read/Mutate changes: Mutate→Read Compatible, Read→Mutate Breaking
  (existing authority, unchanged).
- Parameter RENAME: never a compatibility event (spelling is not
  identity; ContractParameterIndex is — §43).
- ABI: independent — lowering may ignore ownership; the backend never
  creates or changes ownership facts (§44). "ABI compatible" and
  "source semantic contract compatible" remain distinct.
- Semantic versioning: BoundaryOwnership changes bump the breaking
  axis, exactly as they already do for typed contract consumers.

## 27. Public / private / recursive functions

Audit result: `consuming x: T` supplies ONLY BoundaryOwnership
declaration evidence (the same role the type annotation plays for
SemanticType). Access/Shape/Storage stay inferred for private bodies
and validated ceilings for declared contracts. Recursive functions
already require a declared/provisional contract
(RecursiveContractRequired) — a recursive consuming function declares
`consuming` and the existing formation machinery projects it into
the provisional contract exactly as it projects parameter types.
Public/exported functions keep the existing conformance model (formed
canonical contract; host-injected external declarations). One
parameter modifier does NOT pretend to solve every public contract
axis — and it does not need to: those axes already have their
authorities.

## 28. Advanced contract surface possibility

RECOMMEND **C**: ergonomic inline modifiers for the common ownership
fact (`consuming`) + an advanced contract surface for
topology/lifetime/retention/etc. when public APIs genuinely need it
(deferred). Inline-only (A) starves the public-contract axes;
contract-block-only (B) punishes the 95% scientific case. This matches
the repository's existing split: inferred+conformed contracts for
source callables, explicit canonical declarations for external/public
boundaries.

## 29. Generics

`function f<T>(consuming x: T)`: the contract transfers ownership
REGARDLESS of whether T specializes to Copy/Move/cleanup-free/
cleanup-requiring/nominal/handle. Type semantics only decide
operations and cleanup detail — which is already true in the kernel
(the Consume gate consults requiresCleanup, never assignmentMode;
the transfer law is type-agnostic). No generic machinery is designed
here; the axiom is recorded so a future generics gate cannot break it.

## 30. Method / self

Semantic model (not syntax): a consuming receiver is the distinguished
parameter slot 0 with OwnershipTransferred. Dot-call spelling is
DEFERRED, but the chosen grammar composes: a future
`finish(self: consuming State)` or receiver-modifier form occupies
the same per-slot ownership position. The freeze plan's slot design
was checked against this case — no dead end. Local reader visibility
for `state.finish()` consuming the receiver is a real future UX
problem, but it belongs to the methods gate.

## 31. Closure capture firewall

Call-boundary Consume and capture-time ownership transfer occur at
DIFFERENT sequencing points (boundary transition vs capture
formation). `consuming` is NOT automatically capture syntax; the
same vocabulary may be reused later, but the ontology stays distinct
(per-sequencing-point intent records). Deferred.

## 32. FFI

Foreign ABI declarations prove nothing about ownership. Any FFI
Consume fact must enter through a validated bridge into the SAME
CanonicalCallableContract (the existing SourceCanonicalCallable
Declaration seam). No inference from pointer types, const, restrict,
`&&`, LLVM attributes, or backend metadata — ever. The source
surface and the foreign contract surface stay separate.

## 33. Migration compiler

A MATLAB/Julia→DualJ migrator MUST NOT emit `consuming` merely
because a variable appears dead after a call, an object is large, a
move would be faster, or the compiler can prove last use. Default
translation preserves source semantics (plain retained calls).
Performance tooling may SUGGEST a consuming redesign separately, with
the human making the semantic change. (Julia's `!` name convention
is an orthogonal naming-style signal — it may HINT, never decide.)

## 34. Field / subobject arguments

S2 grants NO MoveOut through a field read (frozen). Therefore
`f(consuming o.field)` must FAIL CLOSED (no ownership-transfer
authority), not widen the place law for surface convenience. No field
mutation semantics is invented here. Deferred to any future
place-authority gate.

## 35. Borrowed / view arguments

`f(consuming borrow_same(x))` and `f(consuming view_of(x))`: a
consuming slot requires real ownership-transfer authority. Borrowed
SameValue and ViewOf arguments remain non-owned; the marker is
acknowledgement, NOT capability creation → OwnershipTransferUnavailable,
zero state change. The kernel's existing ownership gate implements
this exactly; the surface adds only the diagnostic wording.

## 36. Owned independent temporaries

`outer(make_state())`: S3 instantiates a fresh caller-side owned
independent result; Step-236 transfers the temporary's ownership
directly; no named caller binding exists to preserve. RECOMMENDED
RULE: marker UNNECESSARY (and semantically empty) for ephemerals —
the acknowledgement exists to make destruction of caller-visible
state legible, and an ephemeral has none. The marker remains LEGAL
but redundant (uniform grammar, no special-case errors). Authority:
the existing named/ephemeral binding evidence (§11).

## 37. Call argument AST design

Minimal shape (no implementation): a per-argument intent record
parallel to the expression, conceptually

```text
SourceCallArgumentSyntax {
    expression        — the existing child expression (unchanged)
    boundaryIntent    — optional { ConsumeAcknowledged, span }
}
```

with the concrete precedent already in the AST: NominalConstruction's
`initializers` vector parallels `children`
(SourceSyntax.h:211-214) — a parallel `argumentIntents` vector on
the Call node is the natural encoding. NO expression kind learns
about parameter ownership; parser, lexical resolution (intents are
not bindings, not resolutions), flow (intents flow as boundary facts,
never as Value mutations), and the evaluator (intents ride the
EvaluatedCallArgument into applyCanonicalCallSite) all stay
surface-thin.

## 38. Contextual keywords

RECOMMEND: contextual modifier — the lexer keeps emitting
Identifier; the parser interprets `consuming` positionally with
two-token lookahead:
- parameter slot: Identifier("consuming") followed by
  (Identifier | QuantitySymbolCandidate) then `:` → modifier +
  name; Identifier("consuming") followed directly by `:` or `,`/`)`
  → a parameter NAMED consuming (no reservation);
- argument slot: Identifier("consuming") followed by an
  expression-start token → intent marker; Identifier("consuming")
  followed by `,`/`)` → an ordinary argument expression.
Scientific identifiers named `consuming` remain legal everywhere
else (fields, variables, quantities). NO new globally reserved
keyword. (Precedent: C# ref/out/in are positionally contextual in
parameter and argument slots.)

## 39. Formatting / parsing / error recovery stress

Cases and rules:
- multiline calls: marker must be on the same logical argument as its
  expression (line breaks between modifier and expression: ALLOWED —
  the slot rule is token-based, not line-based, matching the existing
  call grammar's separator handling);
- nested calls `f(consuming g(x))`: marker binds to the outer
  argument slot containing the call expression g(x);
- comments between modifier and expression: skipped, legal;
- `f(consuming x: T)` in a CALL → error (type annotations are
  declaration-slot syntax);
- duplicate modifiers `f(consuming consuming x)` → error at the
  second modifier with recovery at the next comma;
- modifier without expression `f(consuming)` → identifier argument
  named consuming (never a dangling modifier);
- modifier before parenthesized expression `f(consuming (x))` →
  intent on the parenthesized expression — the named/ephemeral
  authority still resolves by binding evidence (§11);
- Struct construction `S(consuming = …)` → named-field initializer
  named "consuming" (field-position rule never reinterprets it);
- `f(consuming a + b)` → intent on the whole binary expression
  (expression parsing unchanged).
No ordinary expression can be reinterpreted: an intent requires an
identifier in modifier position followed by an expression start, which
is never a valid juxtaposition in v0's expression grammar.

## 40. Diagnostic model

Distinct concepts (final English later):
1. MissingTransferAcknowledgement — named owner passed to an
   OwnershipTransferred slot without `consuming`.
2. RedundantTransferAcknowledgement — `consuming` on a
   CallerRetains slot.
3. AcknowledgedWithoutAuthority — `consuming` on borrowed/view/
   field/no-MoveOut argument.
4. AliasConsumeConflict — same V into two Consume slots (existing;
   zero state change).
5. StaleConsumedArgument — NEW: consumed-argument revalidation failed
   after a nested argument expression consumed the same V (§16).
6. UseAfterConsume / UseAfterMove — post-call uses of the consumed
   binding (existing kinds).
Wording law: boundary transfers say "consumed at call boundary", never
collapsed into "moved" when Consume is the cause; assignment moves keep
saying "moved".

## 41. Fix-its

`submit(state)` resolving uniquely to a consuming parameter with
state a valid named owner → offer inserting `consuming`. NEVER
offer when: alias transfer set invalid; source lacks ownership
authority (borrowed/view/field); callable resolution ambiguous or
unavailable; the argument is an ephemeral (redundant). A reverse
fix-it removes a redundant marker on a CallerRetains slot. Fix-its
are suggestions only; they never change the contract.

## 42. Tooling / LSP

Desirable (correctness never depends on any of it): signature help
renders the ownership contract per slot; hover on the call shows the
caller post-state ("x becomes unavailable after this call"); semantic
highlighting for consuming arguments and post-call dead bindings;
find-references/rename unaffected (spelling is not identity); inlay
hints for ownership optional.

## 43. Documentation rendering

Generated docs render the CANONICAL contract deterministically
(boundary ownership per parameter position). The source modifier is a
projection: renaming x→state must not change ownership semantics or
API compatibility (ContractParameterIndex is the identity — verified:
formation/projection key by position, never by spelling).

## 44. ABI / lowering firewall

A consuming parameter may lower byte-identically to a retained one on
a target — legal. Backends may EXPLOIT proven ownership facts; they
must never create or change them. No source design may depend on the
physical calling convention; no ABI fact participates in the surface
law.

## 45. Simulated / real hardware neutrality

Ownership source rules are identical across CPU/GPU/simulated/
custom-device targets. Policy and target capabilities cannot alter
whether a source argument is consumed; they may only affect lowering
of already-established facts.

## 46. Dirty-work examples

Conventions: V = exact ValueInstance; Bc = caller binding; obl =
external cleanup obligation (active state shown).

A. `f(consuming x, fail())`
   eval arg1: x observed (Owned, V, obl=1). Intent recorded; NOT
   committed. eval arg2: fails (abrupt/diverges) → boundary never
   reached; earlier temporaries discharged (existing route). Final:
   x Initialized/Owned, obl=1. No rollback needed — nothing committed.

B. `f(consuming a, consuming b)`, a,b = SAME V
   validation: two consumes, mayAlias(V,V) → AliasConsumeConflict.
   Final: ZERO change — a,b Initialized/Owned, obl=1, no records
   touched (S4-CALL-ATOMIC-01 behavior).

C. `f(consuming a, b)`, SAME V
   transfer set = {slot0}. Validation: borrowed result rooted in a
   consumed V would violate lifetime — ordinary result laws apply.
   Commit: a moved/uninitialized, obl deactivated exactly once;
   b stays current (retained slot). If b later borrows a's V: the
   existing UseAfterConsume/capabilityValidity law governs.

D. `f(consuming x, g(consuming x))`
   arg1 observation (Owned, V) recorded; inner g applies and commits:
   x moved/uninitialized, obl=0. Outer validation REVALIDATES arg1
   against post-evaluation callerState → x not current →
   StaleConsumedArgument. Final: x moved by the INNER call only;
   outer transfers nothing; no double deactivation; no stale
   authority transfers.

E. `x = pass(consuming x)` (Owned + SameValueInstanceAs(0) result)
   eval RHS: boundary consumes x (x moved, obl=0); result application
   re-establishes obl for SAME V under the result carrier (obl=1,
   carrier=result); assignment into uninitialized x: Move SAME V,
   carrier rehomed to x. Final: x Initialized, V unchanged, obl=1,
   carrier=x. Identity chain: Bc→V→callee→V→result→V→Bc. No Copy, no
   new V (S4-traced kernel path).

F. `consume_slot(make_state())`
   S3 instantiation: fresh owned V, ephemeral carrier, obl=1 iff
   requiresCleanup. Boundary transfers the temporary: no named
   binding to move; obligation deactivated exactly once; callee owns
   V. No marker required; marker legal-but-redundant.

G. `consume_slot(borrow_same(x))`
   argument ownership Borrowed → OwnershipTransferUnavailable
   (acknowledgement cannot create capability). x unchanged, obl
   unchanged.

H. `consume_slot(x.field)`
   S2 Move-terminal read = Borrowed SameValue, no MoveOut → same
   rejection as G. Copy-terminal read = fresh Owned extraction — it IS
   an ephemeral and transfers under rule F (the parent x is NOT
   consumed; the extraction is a fresh value).

I. Copy-semantic Int64 explicitly consumed
   `f(consuming n)`: SAME V transfers; n moved/uninitialized. No
   Copy fallback — assignmentMode is never consulted by the boundary
   (§13). requiresCleanup=false → no obligation facts change.

J. cleanup-requiring nominal aggregate explicitly consumed
   `f(consuming q)`, q: State: boundary consumes q (moved), external
   obl deactivated exactly once, historical aggregate records stay
   registry-live, parent-anchored child metadata unchanged; callee
   carries its own witness obligation iff requiresCleanup. Exactly the
   S4-PARAM-CONSUME-01 trace.

## 47. External language comparison (primary sources)

- **Rust** (doc.rust-lang.org/book, Ownership/Moves; Copy trait):
  by-value arguments move BY DEFAULT; Copy types are implicitly
  copied; no call-site marker; moved-from = static error. DualJ MUST
  NOT import: implicit move-by-default (axiom B), implicit Copy at
  consuming slots (§13/§48), or the inference-free silent-transfer
  UX (no local destruction signal).
- **Swift** (SE-0377, swiftlang/swift-evolution):
  `borrowing`/`consuming` parameter ownership modifiers —
  declaration-side, contextual; caller side implicit; SE-0366
  `consume` is a separate expression operation. DualJ MAY borrow the
  `consuming` vocabulary and the declaration-side grammar idea; MUST
  NOT import Swift's implicit-copy world (a consuming parameter over a
  copyable type does not invalidate the caller in Swift — DualJ's
  SAME-V law does).
- **Mojo** (docs.modular.com/mojo/manual/values/ownership/): value
  ownership with `owned`/`borrowed`/`inout` conventions and the
  call-site transfer marker `^` (documented as a transfer operator;
  its docs issue notes it is not really an operator). DualJ MUST NOT
  copy `^` (expression-level transfer — the §9 hazard — plus
  punctuation unreadable in scientific code) nor the `owned`
  vocabulary (§7).
- **Hylo** (docs.hylo-lang.org): parameter conventions
  `let`/`inout`/`set`/`sink`/`yield`; sink = consuming, caller side
  implicit; `&` marks inout at call sites. DualJ MAY borrow the idea
  of an explicit convention taxonomy; MUST NOT copy `sink` (opaque
  jargon) or implicit call sites for named owners.
- **C#** (learn.microsoft.com/dotnet/csharp/language-reference/
  keywords/method-parameters): `ref`/`out`/`in` required at BOTH
  declaration and call site — the canonical caller-acknowledgement
  precedent, and the precedent for positionally contextual keywords.
  DualJ borrows the dual-site explicitness and the contextual-keyword
  model; C#'s modifiers are aliasing/storage facts, NOT ownership
  transfer — the ontology is different.
- **Julia** (style guide `!` convention; e.g. PowerModels developer
  docs): mutation signalled by NAMING convention, no parameter
  modifiers. DualJ keeps scientific ergonomics as a readability
  target but rejects name-convention semantics (axiom D: function
  NAME never decides ownership).

## 48. Do NOT copy Swift/Mojo semantics blindly

Explicitly rejected imports: Swift's implicit Copy fallback for
consuming parameters (contradicts axiom F's SAME-V law), Mojo's
expression-level `^` transfer (contradicts §9), Rust's
move-by-default (contradicts axiom B), C#'s aliasing vocabulary for
ownership transfer (ontology error), Hylo's `sink` jargon.
Vocabulary inspiration: Swift's `consuming` (declaration-side),
C#'s dual-site explicitness + contextual keywords. No foreign semantic
law is imported.

## 49. Candidate scoring

Declaration candidates (1-5; 5 best):

| candidate | semantic fidelity | sequencing fidelity | local readability | Julia ergonomics | parser simplicity | refactor stability | higher-order compat | public API clarity | method compat | generic compat | migration friendliness | Move/Consume confusion | owned/noalias confusion | verbosity | notes |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| consuming | 5 | 5 | 5 | 5 | 4 | 5 | 5 | 5 | 5 | 5 | 4 | none | none | low | participle = boundary property |
| consume | 3 | 4 | 4 | 4 | 4 | 4 | 4 | 4 | 4 | 4 | 4 | medium | none | low | VETO: collides with future value-consume expression |
| sink | 4 | 5 | 2 | 2 | 4 | 4 | 4 | 3 | 4 | 4 | 2 | none | none | low | jargon |
| owned | 2 | 5 | 4 | 4 | 4 | 4 | 4 | 4 | 4 | 4 | 3 | medium | HIGH | low | VETO: exclusivity/noalias connotation |
| take | 4 | 5 | 3 | 4 | 4 | 4 | 4 | 3 | 4 | 4 | 4 | low | none | low | identifier collision, verb ambiguity |
| move | 1 | 2 | 3 | 3 | 4 | 4 | 4 | 3 | 4 | 4 | 2 | HIGH | medium | low | VETO: frozen Move(value) collision |

Caller candidates:

| candidate | semantic fidelity | sequencing fidelity | local readability | parser simplicity | refactor stability | public API clarity | migration friendliness | risk notes |
|---|---|---|---|---|---|---|---|---|---|
| A declaration-only | 4 | 5 | 1 | 5 | 5 | 4 | 4 | destruction invisible locally |
| B `f(consuming x)` | 5 | 5 | 5 | 4 | 4 | 5 | 3 | **RECOMMENDED** — CallBoundaryIntent |
| C `f(consume x)` | 2 | 2 | 4 | 4 | 3 | 4 | 3 | VETO: expression-form collision, §9 |
| D postfix `^` etc. | 2 | 1 | 2 | 4 | 4 | 3 | 2 | VETO: expression-level transfer semantics; unreadable punctuation |

Hard vetoes (never outvoted by scores): `move` (frozen-operation
collision), `owned` (exclusivity connotation), `consume` in
declaration or caller position (value-consume gate collision),
postfix transfer markers (expression-level transfer = §9 violation).

## 50. Required architectural decision

**B**: declaration explicit + caller explicit for named ownership
destruction.

- Declaration: `consuming x: T` (contextual modifier, ownership
  slot; lowers into BoundaryOwnership::OwnershipTransferred at
  signature resolution).
- Caller: `f(consuming x)` — REQUIRED exactly when the argument is
  a named caller-visible owned current value; unnecessary-but-legal
  for fresh owned ephemerals (§11/§36).
- The caller marker is conceptually **CallBoundaryIntent** — a
  deferred fact on the argument slot, consumed only by Step-236
  validation/commit — never ConsumeExpression.
- The resolved canonical contract remains the semantic authority;
  markers acknowledge or mismatch, never override (§19).

## 51. Required access decision

**A**: this gate freezes ONLY the ownership surface; Read/Mutate
source spelling remains a later gate. (Repository-grounded reasons in
§20-§21: access is already inferred for private bodies; mandatory
call-site mutation acknowledgement would be a breaking expansion of
existing source; ownership uniquely needs local acknowledgement
because destruction is locally visible and last-use inference is
forbidden.)

## 52. Required open-question boundary

READY TO FREEZE NOW:
  1. parameter declaration spelling `consuming x: T` (contextual);
  2. named-owner call-site acknowledgement `f(consuming x)`;
  3. temporary rule (ephemerals transfer without a marker);
  4. sequencing law (deferred boundary intent; A/B distinction);
  5. stale-revalidation kernel law (StaleConsumedArgument);
  6. alias/no-state-change law and the mismatch diagnostic set.

MUST REMAIN OPEN (later gates):
  method receiver spelling; closure capture spelling; general
  `consume x` value expression (VALUE-CONSUME-SURFACE-R);
  Read/Mutate source spelling; shape/storage surface; callable TYPE
  syntax; advanced contract block; FFI surface extensions; generics
  surface.

## 53. Stop conditions

None triggered: parameter passing stays non-assignment; no implicit
Move; no implicit Copy fallback; no Consume before all arguments
evaluate (deferred intent); the caller marker never overrides the
contract (mismatch diagnostics); no ownership marker becomes
dispatch (no overload authority exists); Mutate never implies
Exclusive/NoAlias; no field MoveOut expansion; no general
consume-expression implementation; no policy/backend ownership
authority; callee body paths never decide caller ownership (Consume
stays declaration-explicit; the body cannot upgrade — frozen);
no schema/ABI facts decide source ownership; no method/closure/
generic implementation is required.

## 54. Future test certificates (planning only)

- PARAM-SURFACE-DECL-01 — `consuming x: T` lowers to
  OwnershipTransferred; body move-out is then legal; contract
  projection keeps Consume + no retained access.
- PARAM-SURFACE-CALL-01 — `f(consuming x)` consumes x atomically
  after validation; post-state moved/uninitialized.
- PARAM-SURFACE-NO-AUTOMOVE-01 — plain `f(x)` at a consuming slot
  is a missing-acknowledgement error; Move-semantic types never
  auto-Consume.
- PARAM-SURFACE-NO-COPY-FALLBACK-01 — consuming an Int64 transfers
  SAME V and invalidates the binding; no hidden Copy.
- PARAM-SURFACE-DIVERGE-01 — later diverging argument leaves the
  marked earlier argument owned.
- PARAM-SURFACE-CC-ATOMIC-01 — C/C same-V rejection changes zero
  caller state.
- PARAM-SURFACE-CR-ALIAS-01 — Consume+retained on same V is legal
  under lifetime checks.
- PARAM-SURFACE-NESTED-STALE-01 — `f(consuming x, g(consuming x))`
  → StaleConsumedArgument; exactly one consumption (the inner one).
- PARAM-SURFACE-PASSTHROUGH-01 — `x = pass(consuming x)` completes
  the SAME-V identity chain with exactly-one cleanup.
- PARAM-SURFACE-TEMP-01 — `consume_slot(make_state())` transfers
  the ephemeral directly; marker optional.
- PARAM-SURFACE-BORROW-REJECT-01 — borrowed SameValue/ViewOf
  arguments reject even with the marker.
- PARAM-SURFACE-FIELD-REJECT-01 — Move-terminal field arguments
  reject (no MoveOut); Copy-terminal extraction transfers as an
  ephemeral.
- PARAM-SURFACE-COPYTYPE-CONSUME-01 — Copy-semantic nominal consumed
  with zero obligations, caller binding invalidated.
- PARAM-SURFACE-CLEANUP-01 — cleanup follows requiresCleanup on both
  sides of the boundary.
- PARAM-SURFACE-CONTRACT-MISMATCH-01 — redundant marker on
  CallerRetains and missing marker on OwnershipTransferred both
  diagnose; contract never overridden.
- PARAM-SURFACE-NODISPATCH-01 — two same-name declarations differing
  only in `consuming` are a declaration contradiction, not
  overloads.
- PARAM-SURFACE-FNTYPE-01 — (future) callable-type compatibility
  treats ownership as a contract axis (both directions breaking).
- PARAM-SURFACE-COMPAT-01 — CallerRetains↔Consume changes are
  breaking in both directions; rename changes nothing.
- PARAM-SURFACE-MIGRATION-01 — a migration tool's output never emits
  `consuming` from liveness/size/perf evidence alone.
- PARAM-SURFACE-POLICY-FIREWALL-01 — identical source on any
  target/policy produces identical ownership facts.

## 55. Implementation gate decision

The surface freeze plan has no unresolved prerequisite: the grammar
slot is feasible in the existing recursive-descent parser without a
lexer change or any keyword reservation; the semantic machinery is
the existing canonical contract plus ONE generic kernel law (the
§16 revalidation, closing a pre-existing latent hazard); no stop
condition is triggered. A future PARAM-BOUNDARY-SURFACE
implementation gate may open on this plan.

## 56. Final status

DualJ PARAM-BOUNDARY-SURFACE-R:
    RESEARCH COMPLETE — SURFACE FREEZE PLAN READY

Do NOT implement. Do NOT change parser. Do NOT begin
VALUE-CONSUME-SURFACE-R. Do NOT begin Struct S5. Do NOT self-freeze.
Do NOT commit/push/reset/rebase/stash.