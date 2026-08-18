# DualJ STEP236-AFRESH-R — Argument Observation Freshness / Nested-Call Authority Revalidation

Status: RESEARCH ONLY. No production code and no test was changed by
this document. The reviewer decides the hardening gate from this
report.

```text
DualJ PARAM-BOUNDARY-SURFACE-R: RESEARCH COMPLETE — SURFACE FREEZE PLAN READY
DualJ STEP236-AFRESH-R: RESEARCH COMPLETE — FRESHNESS HARDENING PLAN READY
```

## 0. Problem statement (confirmed)

Step-236 evaluates arguments left-to-right, records observations, and
only afterwards validates the transfer/alias set and commits parameter
relationships. A later argument expression may execute a nested call
that changes the ownership/capability state of a ValueInstance observed
by an earlier outer argument. The current kernel validates against the
OLD observation without proving the observation's authority is still
valid in the final post-argument caller state. This is a generic
callable correctness problem, confirmed by code audit below (§3).

## 1. Scope: freshness for ALL authority-bearing observations

Accepted. The missing concept is **ArgumentObservationFreshness** —
not merely ConsumeSourceBindingFreshness. Read, Mutate and Consume
observations all carry authority derived from caller state at
evaluation time, and all of it can be invalidated by later argument
expressions:

- `outer(read x, inner(consuming x))` — the outer Read relationship
  was never established before inner consumed x;
- `outer(mutating x, inner(consuming x))` — the outer Mutate ceiling
  is stale;
- `outer(consuming x, inner(consuming x))` — double-transfer hazard.

The S4-era provisional name `StaleConsumedArgument` is too narrow and
is NOT frozen (§21).

## 2. Audit of the observation records

`EvaluatedCallArgument` (CallableInvocation.h): type, value
(IdentityState), lifetimeRoot, optional sourceBinding, ownership
(Owned/Borrowed/Unknown), ownsCleanupResponsibility, temporary,
capabilityValidity, span, authoritativeSemantics (S4).

Flow observation source (SourceControlFlowAnalysis.cpp:1009-1016):
built from the per-child `Value` structs captured AT EACH ARGUMENT'S
ANALYSIS POINT — value, lifetimeRoot, ownership, ownsCleanup,
temporary, capabilityValidity are all evaluation-time facts.

Concrete evaluator observation source (SourceResultProducer.cpp:
3786-3812): built AFTER all argument expressions complete, but from
the captured `TypedValue`s — value/lifetimeRoot (eval-time),
sourceBinding (eval-time id), ownership (eval-time TypedValue
ownership), while `ownsCleanupResponsibility` IS re-derived from the
current frame.cleanup registry (post-eval, line 3806-3807) and
`named`/`temporary` are computed post-eval. Critically, the evaluator
hardcodes `CallCapabilityValidity::Valid` for every observation
(line 3808) — capability freshness is never even attempted.

Both consumers build `callerState` AFTER all argument expressions
(evaluator 3772-3785; flow 994-1008): per-binding type, init,
identity, lifetimeRoot, ownership, ownsCleanup, capabilityValidity —
i.e. the complete post-argument truth is ALREADY AVAILABLE to the
kernel. The kernel simply never joins the two fact sets.

Evaluation-time vs boundary-time classification:

| fact | true at eval time | must still be true at boundary time |
|---|---|---|
| SemanticType | static | static (type check) |
| value (exact V) | yes | yes — identity must be current (rebind/consume ⇒ stale) |
| lifetimeRoot | yes | yes — root must not be retired/consumed |
| sourceBinding | yes (id) | id stable; its CURRENT identity/init/capability must match |
| ownership (Owned/Borrowed) | yes | yes — must still hold |
| ownsCleanupResponsibility | evaluator: post-eval; flow: eval-time | for Consume of cleanup types: must still hold |
| capabilityValidity | eval-time (evaluator: hardcoded Valid) | MUST be re-derived post-eval |
| authoritativeSemantics | static | static |

## 3. Phase A / Phase B audit

applyCanonicalCallSite (CallableInvocation.cpp:27-217), check by check:

```text
observations (eval-time facts)  ──┐
callerState  (post-eval facts)  ──┤
                                 ▼
[A1] contract well-formedness        static           fresh
[A2] arity                           static           fresh
[A3] type equality per argument      static           fresh
[A4] capability validity (obs)       EVAL-TIME        STALE INPUT
[A5] value != None (obs)             EVAL-TIME        STALE INPUT
[A6] parameterRelations record       obs value/root   STALE INPUT
[A7] Consume slot list               contract         fresh
[A8] alias transfer set              obs lifetimeRoot STALE INPUT
[A9] Consume: ownership Owned        obs ownership    STALE INPUT
[A10] Consume: value != None         obs value        STALE INPUT
[A11] Consume: cleanup authority     obs ownsCleanup  MIXED (evaluator post-eval; flow eval-time)
[A12] Consume: root == value         obs root/value   STALE INPUT
[A13] result relation substitution   obs lifetimeRoot STALE INPUT
[A14] capability retentions          obs lifetimeRoot STALE INPUT
                                     callerState used only as the Phase-B BASE
[B]  Phase-B commit (postCallerState/transfers/alias expiry) — no further validation
```

Every check that reads observation-time facts without consulting the
post-argument caller state is a stale input: A4, A5, A6, A8, A9, A10,
A11(flow), A12, A13, A14. The callerState is used exclusively as the
Phase-B base — never as a validation source.

## 4. Production reachability

The hole is API-REACHABLE today through every typed contract seam that
supplies `BoundaryOwnership::OwnershipTransferred`:

- `analyzeDualJSourceProgram(source, authorities, declaredContracts)`
  — declared canonical contracts reach formation and both analyzers;
- `formSourceCallableContracts(..., declaredContracts, ...)`
  (CallableContractFormationTest's Consume chains use it);
- `SourceCanonicalCallableAuthority::resolveInternal` over
  `canonicalInternalCallables` (typed host-injected internal spans);
- external canonical declarations (`SourceCanonicalCallableDeclaration`
  with canonical contracts, incl. Consume parameters);
- `applyCanonicalCallSite` itself is a public API driven directly by
  tests.

It is unreachable only from PURE .duj source (no Consume spelling).
Therefore: the RED is real and reachable through production typed
APIs — not hypothetical, not test-only.

## 5. Core freshness law

Before establishing the OUTER call boundary, every earlier argument
observation must still possess the authority required by its resolved
parameter contract. This is a property of semantic AUTHORITY, not
payload equality: a later Mutate may legally change contents while
preserving identity and authority (§19). Freshness concerns, as
applicable per axis: identity currency, liveness of the capability,
ownership authority, read/mutate capability, cleanup authority,
capability retirement, and provenance/root validity.

## 6. Read freshness

- `outer(read x, inner(consuming x))` → REJECT. The call-bounded Read
  relationship is established at the OUTER boundary; inner's boundary
  completed BEFORE that, consuming x. The outer observation's
  authority (x current, capability valid) no longer holds in the
  post-argument caller state (x Uninitialized, capabilityValidity
  expired by inner's Phase B) — the freshness predicate detects it.
- `outer(read b, inner(mutating a))`, a,b = SAME V → LEGAL. Inner
  retained ownership; a/b still denote the SAME V (mutation changes
  contents, never identity); b's post-eval capabilityValidity is
  Valid; the outer Read relationship denotes V and observes its
  latest logical contents. Proven from the frozen laws: Mutate is a
  retained-ownership ceiling; ValueInstance identity is unchanged by
  mutation.

## 7. Mutate freshness

- `outer(mutating x, inner(consuming x))` → REJECT: stale Mutate
  authority (the capability the ceiling governs no longer exists).
- `outer(mutating x, inner(mutating x))` → LEGAL: caller retains
  ownership throughout; the earlier Mutate capability remains valid;
  Mutate never implies Exclusive/NoAlias, so two mutating
  relationships over one retained V (inner's completed, outer's
  established at the boundary) are both lawful ceilings.

## 8. Consume freshness

`outer(consuming x, inner(consuming x))`: inner's boundary may
consume x (it validates against the then-current state — correct);
the outer boundary MUST reject (the outer observation's ownership/
cleanup/capability facts are stale); the outer call transfers NOTHING;
no duplicate cleanup owner arises (inner deactivated the caller
obligation exactly once; outer transfers zero); the rejection causes
zero caller mutation (freshness validation is Phase A — §22).

## 9. Same-outer-boundary alias vs nested-boundary alias (theorem)

THEOREM (sequencing distinction). Two parameter relationships
established by ONE atomic boundary may lawfully share a ValueInstance
subject to the boundary's own validation laws (alias/lifetime); two
boundaries NEVER share authority, and the later boundary may only
consume authority the earlier one left intact.

- `outer(consuming a, b)` with a,b = SAME V, slots Consume+Read:
  BOTH relationships are established in ONE atomic boundary after one
  validation — legal subject to the existing lifetime checks. Frozen.
- `outer(b, inner(consuming a))`, a,b = SAME V: inner's boundary
  COMPLETED before the outer boundary. The outer Read observation of
  b is stale (inner's Phase B expired b's capability as an alias of
  the consumed root). Reject.

The distinction is boundary-completion order, never a change to the
frozen one-boundary alias law (§10).

## 10. C/C same-V at one boundary

Preserved exactly: `outer(consuming a, consuming b)`, a,b = SAME V →
the whole-transfer-set alias check rejects before any Phase-B mutation
(S4-CALL-ATOMIC-01 certified zero state change). Freshness hardening
adds an earlier per-observation stage; it changes nothing about the
transfer-set atomicity.

## 11. Source-binding check may be insufficient

Correct — binding currentness is necessary but not sufficient, and
liveness of V is NOT authority freshness:

- aliases: a different BindingId may hold authority over the same V;
  only the OBSERVATION'S authority source matters;
- borrowed SameValue: authority derives from the mirrored argument;
- ViewOf: root validity only, never an exact identity;
- caller-retained capabilities: capability retirement (Expired or
  MaybeExpiredConsumedRoot) is the fact, not merely init state;
- owned temporaries: no user sourceBinding — freshness is structural
  (unreachable from later arguments) plus carrier/obligation facts
  (§16);
- synthetic nonlexical carriers: binding entries that are never
  lexical — freshness must treat them as temporaries;
- pass-through owned results: a V may be LIVE under a NEW carrier
  while the OLD capability is dead (§12);
- capability retirement after Consume: post-eval capabilityValidity
  captures it for every aliasing binding.

Therefore the freshness predicate must check BOTH ValueInstance
identity currency AND authority/capability currency, per authority
source.

## 12. Nested pass-through does not resurrect

`outer(x, y = inner(consuming x))` where inner returns Owned +
SameValueInstanceAs(consumed parameter): SAME V is live under y's new
handle carrier. The old outer observation is rooted in x — x is
Uninitialized/moved in the post-eval caller state. The predicate
rejects the outer Read of x. The new owner y does NOT retroactively
validate the earlier stale observation. Proof: the existing
non-resurrection law — provenance is never sticky across a rebind/
move; a moved-from binding grants no authority even while its former
V lives elsewhere; nothing in the freshness law consults liveness of
V, only authority of the observation's own sources.

## 13. Order asymmetry (major sequencing certificate)

A. `outer(consuming x, inner(read x))` → LEGAL: the outer Consume is
   deferred (not committed during argument evaluation); inner's Read
   executes while x is still caller-owned; at the outer boundary the
   freshness predicate revalidates x (current, Owned, capability
   Valid) and commits.
B. `outer(read x, inner(consuming x))` → REJECT: inner consumed x
   before the outer Read relationship was established.

No artificial symmetry: the asymmetry follows directly from deferred
outer Consume + immediate inner effects. Certificate
STEP236-FRESH-CONSUME-READ-01 / READ-CONSUME-01.

## 14. Mutation asymmetry

- `outer(consuming x, inner(mutating x))` → LEGAL: inner mutates V
  and retains ownership; the outer Consume transfers the SAME current
  V (latest contents — transfer is identity-based, not content-based).
- `outer(mutating x, inner(consuming x))` → REJECT: stale Mutate
  capability.

## 15. Divergence

`outer(consuming x, diverge())`: the boundary never runs; x remains
caller-owned; earlier argument-expression effects remain. The
freshness stage executes only when the boundary is reached (it is
inside Phase A), so it can never create rollback semantics.

## 16. Temporaries

`outer(make_state(), nested(...))` with a Consume slot 0: the S3
instantiation's synthetic carrier binding owns the temporary V with an
active obligation (iff requiresCleanup). Freshness is structural and
provable WITHOUT user state: later argument expressions cannot name
the synthetic carrier (it is nonlexical), so no nested boundary can
reach the temporary's V between evaluation and outer commit. The
predicate therefore requires only: carrier entry exists in post-eval
callerState, init Initialized; ownership Owned; and for
cleanup-requiring Consume the caller re-derives ownsCleanup from the
current cleanup registry at observation-build time (the evaluator
already does exactly this; the flow's eval-time ownsCleanup is
equally sound here because the temp is unreachable). No user
sourceBinding is required.

## 17. Borrowed / view observations

- Borrowed + SameValueInstanceAs(V): the observation's authority
  derives from the mirrored argument's source binding(s); if a later
  nested call consumes the root, the authority source's post-eval
  capabilityValidity is expired → stale → reject.
- ViewOf(Vroot): freshness = root validity only; identity is NEVER
  fabricated (S1-R1: ViewOf root != exact result identity); a
  retired/rebound root makes the view stale → reject with the
  BorrowedRootInvalidated reason.

## 18. Currentness vs generation / epoch

Evaluated options:
A. compare sourceBinding current ValueInstance only — insufficient
   (misses capability retirement, cleanup loss, alias expiry — §11);
B. compare ValueInstance + cleanup ownership — closer, but misses
   capability/capabilityValidity and alias retirement;
C. introduce a capability/currentness generation witness — new
   ontology, REJECTED (not required);
D. validate through an authoritative Place/Capability registry — no
   such registry exists at the kernel level, REJECTED;
E. reuse the existing post-evaluation callerState + capabilityValidity
   + cleanup facts, with one minimal observation-record extension —
   **RECOMMENDED**.

Smallest generic proof mechanism (E): the kernel already receives the
complete post-argument callerState; capabilityValidity already
propagates alias retirement through inner-call Phase B; the cleanup
registry already re-derivable post-eval. The ONLY missing fact is
the observation's AUTHORITY-SOURCE chain for non-source-bound
observations (field reads, borrowed call results): a minimal
`authoritySources` extension — caller BindingIds whose currentness
the observation's authority depends on, each with its evaluation-time
exact identity where the concrete world has one.

## 19. No content snapshot semantics

Freshness NEVER means contents unchanged since argument evaluation.
`outer(read x, inner(mutating x))` stays legal while
ownership/capability is intact. An argument observation denotes a
logical ValueInstance/capability — not a frozen payload snapshot.

## 20. Flow / concrete parity

One canonical freshness stage inside applyCanonicalCallSite (or a
generic helper immediately below it in CallableInvocation.cpp),
consumed identically by SourceControlFlowAnalysis and the concrete
evaluator. The LAW is one; only the provable facts differ by world:
the concrete world enforces exact identity currency; the abstract
flow world (unknown identities) enforces init + ownership +
capabilityValidity and accepts unprovable identity (matching the
existing abstract/concrete split from S2-R1/S3). No flow-only or
evaluator-only freshness law exists.

## 21. Diagnostic taxonomy

ONE new diagnostic concept with a reason axis (final English later):

```text
ArgumentAuthorityExpired
    ConsumedByLaterArgument    — a later argument expression transferred ownership
    CapabilityRetired          — capabilityValidity expired (alias of a consumed root)
    IdentityChanged            — the authority source was rebound to another value
    CleanupAuthorityLost       — required unique cleanup responsibility no longer held
    BorrowedRootInvalidated    — borrowed/view root retired or rebound
```

Distinct from existing kinds: OwnershipTransferUnavailable (never
held authority), UseAfterConsume (post-call use), AliasConsumeConflict
(same-boundary transfer-set violation). The provisional name
`StaleConsumedArgument` is retired as too narrow.

## 22. Failure atomicity

A freshness failure occurs in Phase A: zero outer parameter
consumption, zero outer cleanup transfer, zero outer caller-state
mutation, zero result instantiation for the outer call. Earlier
argument-expression effects (including committed nested boundaries)
remain — Step-236 transaction atomicity, never expression rollback.

## 23. Required nested matrix

SAME V (a later argument's nested call acts on the same V observed by
the earlier outer slot):

| outer slot | nested effect | freshness valid? | outer call valid? | caller owner at outer boundary | cleanup owner | outer Phase-B effect |
|---|---|---|---|---|---|---|
| Read | Read | yes | yes | caller | caller | establish Read relationship |
| Read | Mutate | yes | yes | caller (contents may differ) | caller | establish Read relationship (latest contents) |
| Read | Consume | NO | reject | — (inner owns) | inner | none |
| Mutate | Read | yes | yes | caller | caller | establish Mutate ceiling |
| Mutate | Mutate | yes | yes | caller | caller | establish Mutate ceiling (no exclusivity) |
| Mutate | Consume | NO | reject | — (inner owns) | inner | none |
| Consume | Read | yes | yes (deferred outer Consume) | caller until boundary | caller until boundary | outer Consume commits |
| Consume | Mutate | yes | yes (deferred outer Consume) | caller until boundary | caller until boundary | outer Consume commits (SAME V, latest contents) |
| Consume | Consume | NO (inner committed first) | reject | — (inner owns) | inner | none (no second transfer) |

DISTINCT V: every cell fresh/valid — the nested effect cannot touch
the outer observation's authority.

## 24. Alias-binding matrix

| relationship | freshness mechanism | result |
|---|---|---|
| same BindingId (direct) | post-eval init + identity + capabilityValidity of that binding | exact |
| different BindingIds, SAME V | inner Phase B already marks the alias binding's capabilityValidity Expired/MaybeExpired → post-eval fact consulted | exact |
| ViewOf same root | root binding liveness via authoritySources; identity never fabricated | exact (S1-R1) |
| SameValue borrowed relation | authoritySources = producer argument's source binding(s), identity-compared | exact |
| independent V | no shared authority → trivially fresh | trivially valid |

Freshness reasons about semantic authority, never spelling equality.

## 25. Required dirty-work traces

Conventions: V=exact ValueInstance; Bc=caller binding; obl=external
cleanup obligation; Cap=capabilityValidity.

1. `outer(read x, inner(consuming x))`
   eval: outer slot0 observation {value=V(x), root=V(x), src=x,
   Cap=Valid, Read authority}. inner applies: x init=Uninit, Cap
   (alias expiry), obl=0. Outer Phase A freshness: x not current /
   Cap!=Valid → ArgumentAuthorityExpired{ConsumedByLaterArgument}.
   Phase B: none. Final: x moved by INNER only.

2. `outer(consuming x, inner(read x))`
   eval: outer slot0 observation {Owned, V(x), obl=1}. inner Read
   completes, x unchanged (init=Init, Cap=Valid, obl=1). Freshness:
   current ✓ Owned ✓ cleanup ✓ → Phase B: x Uninit, obl=0, transfer
   recorded exactly once. Legal.

3. `outer(mutating x, inner(consuming x))`
   inner consumes x → x Uninit, Cap expired. Outer Mutate freshness:
   authority source x not current → reject; zero Phase-B effect.

4. `outer(consuming x, inner(mutating x))`
   inner mutates (retains): x Init, Cap=Valid, obl=1, same V. Outer
   Consume freshness passes; commits; transfers SAME V with latest
   contents; obl=0; exactly one transfer.

5. `outer(consuming a, read b)`, a,b = SAME V, one boundary
   observations: slot0 {Owned, V, src=a}; slot1 {Read, V, src=b}.
   ONE Phase A over both: alias transfer set = {slot0} only (slot1
   not Consume) → no conflict; lifetime checks for borrowed-result
   relations apply. Commit: a Uninit, obl=0; b current; Read
   relationship on V established. Legal (frozen).

6. `outer(read b, inner(consuming a))`, a,b = SAME V
   inner's Phase B expires b's Cap (alias of consumed root; b Uninit
   only if b==a, else Cap=Expired). Outer Read freshness on b: Cap
   != Valid → reject. Distinguishes from case 5 by boundary order
   only (§9 theorem).

7. `outer(consuming x, inner(consuming x))`
   inner commits first (x Uninit, obl=0, Cap expired). Outer Consume
   freshness: ownership/cleanup/capability stale → reject; outer
   transfers nothing; no second deactivation; no state mutation from
   the rejected outer boundary.

8. `outer(temp_owned(), inner(...))`
   temp observation {Owned, Vt, src=synthetic-carrier, temporary}.
   No later argument can name the carrier → Vt unreachable from
   inner. Freshness: carrier current + Owned + (cleanup types) obl
   active at boundary → passes. Commit transfers Vt; caller
   discharges the temp exactly once (existing temp law).

9. nested Consume returns SAME V under new owner
   `outer(x, y = inner(consuming x))` — inner: x Uninit, obl=0;
   handle Owned+SameValue(V) re-establishes caller obl under y's
   carrier; y Init with V. Outer slot0 observation rooted in x: x
   Uninit → reject (non-resurrection, §12). V liveness under y is
   irrelevant to the old observation.

## 26. Required architecture decision

ONE generic freshness-validation stage at the top of
applyCanonicalCallSite's per-argument validation (Phase A), computed
by a helper immediately below the kernel (inside CallableInvocation.
cpp), over two fact sets the kernel already owns or minimally
extends:

1. the post-evaluation callerState (already passed by both
   consumers) — per-binding init, identity, ownership,
   ownsCleanup, capabilityValidity;
2. a minimal observation extension: `authoritySources` — the caller
   BindingIds whose currentness the observation's authority depends
   on, each with its evaluation-time exact identity where the
   concrete world has one (identifier arguments: the binding; field
   reads: the base binding; borrowed call results: the producer
   arguments' source bindings; owned temporaries: the synthetic
   carrier; empty for fresh independent ephemerals).

Per-axis predicate (parameterized by the resolved parameter's
required authority):
- Consume: source current (init Initialized), identity still equals
  the observation's V (concrete world), ownership Owned, capability
  Valid, and for cleanup-requiring types ownsCleanup still true
  (re-derived post-eval by the caller);
- Read/Mutate: every authoritySource current + capability Valid +
  identity still equal to the evaluation-time identity (concrete
  world); mutation of contents is irrelevant (§19);
- Borrowed: authoritySources validated as Read; ViewOf: root
  validity only, no identity fabrication;
- temporaries: carrier current + Owned; structurally unreachable
  from later arguments (§16).

Handles Read/Mutate/Consume, source-bound arguments, aliases,
temporaries and borrowed relations with NO parameter-surface syntax
knowledge, NO Struct-specific handling, NO payload snapshotting, NO
global rollback, NO backend/policy facts, NO new ontology (the
capabilityValidity machinery and callerState are existing facts).

## 27. PARAM-SURFACE dependency

The PARAM-BOUNDARY-SURFACE freeze plan is unchanged; this law is its
explicit prerequisite. The surface candidate remains: declaration
`consuming x:T`, named-owner caller marker `f(consuming x)` as
deferred CallBoundaryIntent. No contradiction found — the freshness
law is exactly the mechanism that makes a deferred caller marker
sound, and the surface gate's implementation must land this kernel
hardening first (or in the same change).

## 28. Future test certificates (planning only)

- STEP236-FRESH-READ-CONSUME-01 — outer Read of x + inner Consume of
  x rejects; zero outer effect; inner's consumption stands.
- STEP236-FRESH-MUTATE-CONSUME-01 — outer Mutate stale after inner
  Consume; rejects atomically.
- STEP236-FRESH-CONSUME-CONSUME-01 — outer Consume never double-
  transfers; exactly one consumption; no duplicate cleanup owner.
- STEP236-FRESH-CONSUME-READ-01 — order asymmetry: deferred outer
  Consume + inner Read is legal and commits at the boundary.
- STEP236-FRESH-CONSUME-MUTATE-01 — inner Mutate (retained) then
  outer Consume of the SAME current V is legal.
- STEP236-FRESH-READ-MUTATE-01 — nested Mutate preserves outer Read
  freshness; latest contents observable; identity unchanged.
- STEP236-FRESH-ALIAS-01 — different BindingIds, SAME V: alias
  retirement propagates through capabilityValidity; outer stale
  relationship rejects.
- STEP236-FRESH-PASSTHROUGH-01 — SAME V under a new result carrier
  does NOT revive an earlier stale observation (non-resurrection).
- STEP236-FRESH-TEMP-01 — fresh owned temporary into a Consume slot
  validates structurally without a user sourceBinding.
- STEP236-FRESH-VIEW-01 — ViewOf root retirement invalidates the
  observation; root never promoted to exact identity (S1-R1).
- STEP236-FRESH-ATOMIC-01 — every freshness rejection changes ZERO
  caller state; earlier argument-expression effects remain.
- STEP236-FRESH-FLOW-PARITY-01 — flow and concrete evaluator apply
  the identical kernel-level freshness stage; abstract worlds enforce
  init/ownership/capability with unprovable identity.

## 29. Stop conditions

None triggered: no argument-evaluation-order change; no early outer
Consume commit; no rollback of argument-expression effects; frozen
one-boundary alias legality unchanged; Mutate never becomes
Exclusive; no exact view identity fabrication; no payload copying;
no Struct-specific rules; no parameter-surface syntax; no
policy/backend authority.

## 30. Final status

DualJ STEP236-AFRESH-R:
    RESEARCH COMPLETE — FRESHNESS HARDENING PLAN READY

Do not implement. Do not begin PARAM surface implementation.
Do not begin Struct S5. Do not commit/push/reset/rebase/stash.