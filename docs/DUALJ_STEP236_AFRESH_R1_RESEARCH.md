# DualJ STEP236-AFRESH-R1 — Result-Semantics-Derived Argument Authority Freshness

Status: RESEARCH ONLY. No production code and no test was changed by
this document. The reviewer decides the freshness-witness gate from
this report.

```text
DualJ STEP236-AFRESH-R:  RESEARCH COMPLETE — FRESHNESS HARDENING PLAN READY
DualJ STEP236-AFRESH-R1: RESEARCH COMPLETE — FRESHNESS WITNESS READY
```

## 0. Independent audit correction — ACCEPTED

The AFRESH-R `authoritySources<BindingId>` representation is WITHDRAWN.
Accepting the counterexample: `outer(obj.copyField, inner(consuming
obj))` — S2's Copy-terminal field read produces a FRESH independent
value during evaluation; consuming obj later must NOT invalidate it.
A syntax-derived rule (FieldAccess → base binding) would wrongly
reject it, while the Move-terminal borrow of the same syntax shape
must be invalidated. Freshness dependencies must therefore derive
from PRODUCED VALUE / CAPABILITY SEMANTICS, never AST syntax category.

## 1. Core research question — restated

For an already-evaluated outer argument: what exact semantic authority
allows its produced TypedValue/capability to remain usable when the
outer Step-236 boundary is finally established? The answer is stated
purely in semantic terms — ownership, relation, exact identity where
legitimate, lifetime/provenance, source binding, owning/staging
carrier, capability validity — never in source-syntax terms.

## 2. TypedValue sufficiency audit (post S1/S2/S3/S4)

Current fields: type, ownership (Owned/Borrowed), relation
(SemanticallyIndependent / SameValueInstanceAs(V) / ViewOf(V)),
lifetimeSource, transfer (Copy/Move/Borrow/Unit/Unknown),
sourceBinding, sourceValue, span. Provenance/cleanup facts live in
the Frame registries (values, cleanup, aggregateGraph, provenance).

Verified production constructions per lane (concrete evaluator):

| lane | ownership | relation | lifetimeSource | sourceBinding | sourceValue |
|---|---|---|---|---|---|
| literal / binary / construction temp / S3 instantiated result | Owned | Independent | nullopt | synthetic carrier | fresh V |
| identifier read, owned local/parameter (typedValueForBinding) | Owned | Independent (misleading label) | nullopt | NAMED binding | binding's current V |
| identifier read, caller-retained parameter | Borrowed | SameValue(V) | V | NAMED binding | V |
| Copy-terminal field read (S2 owned extraction) | Owned | Independent | nullopt | synthetic carrier | fresh V |
| Move-terminal field read (S2 borrowed observation) | Borrowed | SameValue(childV) | childV | nullopt | childV |
| borrowed call result (S1-R1) | Borrowed | SameValue(V)/ViewOf(root) | root | nullopt | nullopt |
| Owned Independent call result (S3) | Owned | Independent | nullopt | synthetic carrier | fresh V |
| Owned pass-through call result (SameValue) | Owned | SameValue(V) | nullopt | new carrier | V |

Conclusion: the SEMANTIC CLASS of every argument is already encoded —
EXCEPT the authority fact for the two borrowed lanes (Move-terminal
field borrow; borrowed call result), whose authority binding/root is
not carried in the TypedValue at all (sourceBinding == nullopt).

## 3. Existing authority registries

| registry | authority owned | freshness-usable? | duplication risk |
|---|---|---|---|
| ValueLifetimeProvenance (parameterRoot/LocalRoot/Derived) | value provenance/roots | partially — identifies WHERE values came from, not WHICH binding authorizes the capability | reuse for witness PRODUCTION only |
| cleanup obligations / carriers | unique cleanup responsibility | yes — post-eval ownsCleanup re-derivable (evaluator already does) | none |
| SourceBinding current identity/init | binding-level currentness | yes — the DirectSource continuity check | none |
| CallCapabilityValidity | capability retirement (alias expiry after Consume) | yes — the post-eval retirement fact | none |
| ResultRelation + LifetimeDependency | relation semantics at the PRODUCER call | yes — the authority chain source for borrowed call results (folded transitively at result-production time) | none |
| PlaceAuthority / field-read realization (frozen S2) | read semantics (Copy extraction vs Borrowed observation) | yes — the CLASSIFICATION authority | none |
| staging/temporary ownership | temporary carrier responsibility | yes — the IndependentOwner continuity fact | none |

No parallel lifetime/provenance system is created: every witness fact
is a projection of one of these existing authorities.

## 4. Required semantic classes — partition proven sufficient

Every evaluated argument classifies, purely from existing result
semantics, into exactly one of:

A. **IndependentOwner** — evaluation produced an independent owned V
   (fresh identity + own carrier/obligation): literal, binary,
   construction temp, S3 instantiated result, Copy-terminal field
   extraction, owned pass-through result.
B. **DirectSourceAuthority** — the argument still denotes an existing
   caller source binding's current value: identifier reads (owned
   local/parameter), caller-retained parameter reads (borrowed form).
C. **BorrowedCapability** — nonowning; valid only while its lifetime/
   capability root stays valid: Move-terminal field borrows, borrowed
   SameValue/ViewOf call results.

Sufficiency proof: the partition is complete by construction (the
three ownership/relation shapes of TypedValue exhaust the production
lanes — §2 table), and each class has a single continuity law (§5,
§9, §10). The partition is closed under the required trace matrix
(§27). No fourth class is needed for v0; a future element-reference/
view lane would add BorrowedCapability instances, not a new class.

## 5. Independent owner law

Once evaluation has produced a fresh Vresult with its own caller-side
ownership/staging responsibility, later mutation/consumption of the
ORIGINAL source does NOT stale Vresult. Freshness checks Vresult's OWN
continuity: the owning carrier still current (Initialized), ownership
still Owned, and — for cleanup-requiring values — its own obligation
still active at the boundary. NO base/source BindingIds are attached
merely for provenance aesthetics.

## 6. Copy field counterexample — FULL trace

`outer(obj.x, inner(consuming obj))`, x Copy-semantic (frozen S2):
1. eval arg1: deriveFieldReadSemantics → OwnedCopyExtraction → fresh
   Vxcopy, localRoot provenance, synthetic carrier, zero obligations
   (Copy ⇒ cleanup-free). Class: IndependentOwner{Vxcopy, carrier}.
2. eval arg2: inner's boundary consumes obj: obj Uninitialized, its
   obligation deactivated, aliases expired. Vxcopy untouched — no
   relation to obj exists in the produced value's semantics.
3. outer freshness: IndependentOwner continuity — carrier current,
   Owned, no cleanup required → FRESH. Outer boundary proceeds.
Required result confirmed. Any architecture rejecting this is invalid.

## 7. Move field contrast — FULL trace

`outer(obj.state, inner(consuming obj))`, state Move-terminal (S2):
1. eval arg1: BorrowedObservation — Borrowed + SameValueInstanceAs
   (childV), lifetimeSource childV, NO MoveOut, NO synthetic owner.
   Class: BorrowedCapability{root=childV, authority=obj's binding,
   expectedParent=parentV} — the authority fact exists at this
   production point and only here.
2. eval arg2: inner consumes obj → obj Uninitialized, capability
   retired for aliases; the aggregate (incl. childV) leaves caller
   ownership.
3. outer freshness: BorrowedCapability continuity — authority binding
   obj no longer current → STALE → ArgumentAuthorityExpired.
Same syntax category (FieldAccess), opposite verdict — proven. This
is the exact proof that syntax-derived authority sources are
forbidden; the class comes from the FROZEN FieldReadRealization law,
not from the AST node kind.

## 8. Direct identifier Copy-type contrast

`outer(x, inner(consuming x))`, x:Int64 — ordinary argument passing
is NOT assignment: the identifier evaluation produced NO fresh copy
(typedValueForBinding points sourceValue at x's current V; the
relation label 'SemanticallyIndependent' is a misleading historical
label, NOT a freshness class — classification keys on the NAMED
source binding, never on relation kind and never on AssignmentMode).
Class: DirectSourceAuthority{x, expectedV}. Inner consumes x → x
Uninitialized → outer observation STALE. Int64's Copy assignment
semantics are irrelevant: AssignmentMode is not a freshness
authority.

`outer(x + 0, inner(consuming x))`: the binary produced a fresh
independent V (registerOwnedValue) → IndependentOwner → inner's
Consume of x does not stale it → FRESH. The contrast is proven.

## 9. Direct source authority law

For `outer(x, ...)` where evaluation created no independent value,
freshness requires the original source to still authorize the
observed logical V: binding Initialized/current; post-eval identity
still equals the observed V (rebind ⇒ IdentityChanged ⇒ stale);
ownership category still sufficient (Consume slot ⇒ Owned);
capability validity intact; cleanup responsibility still held when
the transfer requires it. Payload/content equality is NEVER required.

## 10. Borrowed capability law

For Borrowed+SameValueInstanceAs(V) and ViewOf(root): freshness
depends on the authoritative lifetime/capability root remaining
valid. S1-R1 preserved: ViewOf(root) never implies exact result
identity — freshness never fabricates Vview and never promotes the
root to an exact value. If the root capability expires after a
nested Consume, the prior borrow is stale.

## 11. Borrowed call result — derivation, not a manual list

`outer(borrow_same(x), inner(consuming x))`: the borrowed result's
authority chain is already encoded in the PRODUCER call's own
records — its ResultRelation (SameValueInstanceAsParameter(0)) and
the producer application's parameterRelations (actualValue/
actualRoot). The witness folds this transitively AT RESULT-
PRODUCTION TIME: BorrowedCapability{root=V, authority = the producer
argument's own witness (here: DirectSource{x, expectedV})}. No
separate manually-maintained BindingId list exists; the fact is a
derived projection of the producer application's authoritative
relation facts, and it cannot drift because it is produced by the
same operation that produced the result TypedValue, from the same
records.

## 12. Owned independent call result — contrast

`outer(make_from(x), inner(consuming x))` with make_from returning
Owned + SemanticallyIndependent: S3 instantiates a FRESH caller Vresult
with its own carrier/obligation. Class: IndependentOwner. Later
Consume of x does NOT invalidate Vresult → FRESH. Same CallExpression
syntax, different result semantics, different freshness — the witness
class is produced from the S3 result law, never from the Call node.

## 13. Pass-through non-resurrection

`outer(x, inner_pass(consuming x))` with inner_pass returning Owned +
SameValueInstanceAs(consumed parameter): SAME V may remain live under
the new result owner. The earlier observation is DirectSource{x} — x
is Uninitialized post-eval → STALE. Freshness checks AUTHORITY
CONTINUITY of the observation's own source, never mere existence of
V somewhere (§21): the non-resurrection law forbids the new owner
from retroactively validating the old observation.

## 14. Temporary law — no synthetic-BindingId constitutionalism

For `outer(make_state(), later_arg)`: the argument is
IndependentOwner; its freshness is the SEMANTIC fact that its own
staging/ownership responsibility remains caller-held until the outer
boundary commit. The synthetic carrier BindingId is implementation,
not language law: the law reads "the produced value's own obligation
is still active and its ownership still caller-side at the
boundary", which the kernel validates through the post-eval caller
world (the carrier lookup is the existing implementation mechanism).
Later arguments cannot reach the unnamed temporary at all, so the
continuity holds unless the value's own life ended.

## 15. Authority sources — derived only where needed

The single new fact (the witness) is a DERIVED projection from
authoritative semantics, produced once at result-production time by
the same semantic operation that produced the TypedValue, from the
same records (FieldReadRealization classification; producer
application parameterRelations/result relation; binding currentness).
Drift prevention: (i) one production site per lane; (ii) the witness
is validated against the post-eval caller world by the SAME kernel
stage that consumes the observation — a witness contradicting the
world fails closed; (iii) no consumer may edit or cache the witness
(transient per call).

## 16. No AST-based freshness

Explicitly rejected: Identifier→binding, FieldAccess→base binding,
Call→producer arguments as RULES. The semantic classes derive from
handle semantics (Owned vs Borrowed, fresh vs existing identity,
relation kind); any AST-shaped shortcut is permitted only as an
implementation detail proven equivalent to the semantic
classification — and the witness production is the only place such
shape knowledge legitimately lives.

## 17. Same-boundary alias preservation — reconfirmed

`outer(consuming a, b)` with a,b aliasing SAME V stays legal for
Consume+Read/Mutate subject to the frozen lifetime rules: the
freshness stage runs before Phase B and inspects ONLY effects that
ALREADY happened during argument evaluation (the post-eval caller
world). The pending boundary's own Consume of slot a is not yet
committed, so b's witness validation sees b current → fresh; the
frozen alias/lifetime checks then run unchanged; Phase B commits
atomically. Freshness never invalidates a currently-valid alias
merely because another slot of the SAME pending boundary will
consume it.

## 18. Order asymmetry — reproven

A. `outer(consuming x, inner(read x))` — inner Read completes while x
   is caller-owned; outer Consume witness (DirectSource{x}) validates
   current at the boundary → VALID.
B. `outer(read x, inner(consuming x))` — x Uninitialized post-eval →
   DirectSource continuity broken → STALE/REJECT.
C. `outer(consuming x, inner(mutating x))` — inner retains ownership;
   identity continuous → VALID (transfer of SAME V, latest contents).
D. `outer(mutating x, inner(consuming x))` — capability gone →
   STALE/REJECT.
(All subject to no other lifetime/alias violation.)

## 19. Content mutation is not staleness

`outer(read x, inner(mutating x))`: caller still owns SAME V; logical
contents may differ from evaluation time; the Read observation
remains fresh (identity/authority continuity, §9). No payload
version, mutation epoch, or content hash exists in the freshness
requirement.

## 20. Cleanup authority

For a pending Consume argument, freshness requires the caller to
still hold whatever cleanup responsibility the transfer requires —
the post-eval obligation state, iff the authoritative TypeSemantics
requires cleanup. For cleanup-free types, absence of an obligation is
normal and never an error. "Consume ⇒ requiresCleanup" is NOT
encoded. Read/Mutate arguments transfer no cleanup.

## 21. Value live != capability live — frozen

A V can remain live because another owner received it while the old
observation's capability is dead (§13). ValueInstance existence — and
even same ValueInstance identity — is insufficient for freshness.
Only authority continuity of the observation's own class suffices.

## 22. Is new persistent data needed? — decision order applied

1. existing TypedValue + post-eval caller world: SUFFICIENT for the
   IndependentOwner and DirectSource classes (classes derivable from
   ownership/relation/sourceBinding-namedness + callerState);
2. existing provenance/relation/cleanup registries: supply the
   witness FACTS but cannot reconstruct the borrowed-capability
   authority at boundary time (see proof below);
3. transient boundary-time derivation: INSUFFICIENT — proven: (a) the
   abstract flow world has no aggregate graph and no concrete child
   identities to walk; (b) even in the concrete world the walk is
   non-unique (multiple bindings may have referenced the root;
   history/lastMovedValue is not authority — the non-resurrection law
   forbids treating it as such);
4. therefore ONE narrowly typed witness is mathematically required —
   but ONLY for the BorrowedCapability class, and it is a SINGLE
   discriminated field, never a vector/set stored on every argument.

## 23. The witness (conceptual API)

```text
ArgumentAuthorityWitness ::=
    IndependentOwnerWitness { value: exact V (concrete) }
  | DirectSourceWitness     { binding: BindingId, expectedValue: V (concrete) }
  | BorrowedCapabilityWitness { root: V-or-root, authority: nested ArgumentAuthorityWitness, expectedParent: V (concrete, field borrows) }
```

Produced from semantic result authority, never from syntax:
- IndependentOwnerWitness — the producing operation minted a fresh
  value (S3 law, OwnedCopyExtraction law, literal/binary temp law);
- DirectSourceWitness — the producing operation denoted a caller
  binding's current value (identifier-read semantics);
- BorrowedCapabilityWitness — the frozen realization/projection law
  classifies the read as borrowed and names the root; the authority
  is the producer argument's own witness folded transitively at
  result-production time (borrowed call results) or the field-read
  base binding (field borrows).

Exact API/names are not prescribed; the discriminated shape is the
load-bearing property. IndependentOwner and DirectSource witnesses
are trivially derivable from existing facts and could be
reconstructed by the kernel — only BorrowedCapabilityWitness carries
information the TypedValue lacks.

## 24. Flow / concrete parity

One canonical semantic operation (the witness validator inside/
immediately below applyCanonicalCallSite) consumes both worlds:
- concrete world: witnesses carry exact V/parent identities;
  validation proves exact identity continuity + capability +
  ownership + cleanup;
- abstract flow world: identities are unknown/absent; witnesses
  carry the authority BINDING (known in flow — the base binding for
  field borrows, the producer argument's source binding for borrowed
  results) and NO fabricated child/value IDs; validation proves
  init + ownership + capabilityValidity continuity and accepts
  unprovable identity (conservative for Read/Mutate; Consume keeps
  its existing stricter gates).
The flow never fabricates concrete child/value IDs for freshness.

## 25. Diagnostic model

One broad category ArgumentAuthorityExpired (or equivalent), with
reason axis: source consumed; capability retired; identity replaced;
cleanup ownership lost; borrowed root invalidated. User-facing text
names the SEMANTIC cause, never the witness implementation kind.
Existing kinds (OwnershipTransferUnavailable, UseAfterConsume,
AliasConsumeConflict) keep their meanings; the provisional name
StaleConsumedArgument remains retired.

## 26. Required matrix

Columns: class; exact-V required?; source binding required?; lifetime
root required?; cleanup authority required?; later source Consume
stales it?; later source Mutate stales it?; current implementation
info sufficient?; missing proof data.

| row | class | exact V? | src bind? | root? | cleanup? | later Consume stales | later Mutate stales | info sufficient? | missing data |
|---|---|---|---|---|---|---|---|---|---|
| direct identifier Read | DirectSource | yes (concrete) | yes | own identity | no | YES | no (identity continuous) | yes | — |
| direct identifier Consume | DirectSource | yes | yes | own identity | iff requiresCleanup | YES | no | yes | — |
| binary independent result | IndependentOwner | own fresh V | no (own carrier) | no | own (none here) | NO | NO | yes | — |
| terminal Copy field result | IndependentOwner | own fresh V | no (own carrier) | no | own (none) | NO | NO | yes | — |
| terminal Move field borrow | BorrowedCapability | yes (concrete child V) | authority = base binding | childV | no | YES | no | NO | authority binding + expected parent |
| borrowed SameValue call result | BorrowedCapability | yes (concrete) | authority = producer arg witness (folded) | V | no | YES | no | NO | folded authority |
| ViewOf call result | BorrowedCapability | NEVER (S1-R1) | authority folded | root | no | YES | no | NO | folded authority |
| Owned Independent call result | IndependentOwner | own fresh V | no (own carrier) | no | own iff requiresCleanup | NO | NO | yes | — |
| owned temporary | IndependentOwner | own V | own carrier (impl.) | no | own iff requiresCleanup | NO | NO | yes | — |
| pass-through SAME-V new owner | IndependentOwner (as argument) | own V | own carrier | no | own | NO | NO | yes | — |

(Row 10 as the OLD observation: DirectSource{x} — see trace 7.)

## 27. Required dirty-work traces

1. `outer(obj.copyField, inner(consuming obj))` — eval: Copy
   extraction → IndependentOwner{Vxcopy, carrier}. inner: obj
   Uninit. Freshness: carrier current, Owned, no cleanup → FRESH.
   Phase B: slot-0 relationship established. VERDICT: valid.
2. `outer(obj.moveField, inner(consuming obj))` — eval: Borrowed
   observation → BorrowedCapability{childV, obj, parentV}. inner:
   obj Uninit, capability retired. Freshness: authority not current
   → STALE. VERDICT: reject, zero mutation.
3. `outer(x:Int64, inner(consuming x))` — eval: identifier read,
   NO copy → DirectSource{x, V}. inner: x Uninit. Freshness: not
   current → STALE. VERDICT: reject (Copy semantics irrelevant).
4. `outer(x + 0, inner(consuming x))` — eval: fresh Vb →
   IndependentOwner. inner: x Uninit. Freshness: Vb's own carrier
   current → FRESH. VERDICT: valid.
5. `outer(borrow_same(x), inner(consuming x))` — eval: borrowed
   result → BorrowedCapability{V, authority=DirectSource{x}}.
   inner: x Uninit. Freshness: folded authority not current →
   STALE. VERDICT: reject.
6. `outer(make_from(x), inner(consuming x))` — eval: S3 instantiated
   Vr → IndependentOwner. inner: x Uninit. Freshness: Vr's own
   continuity → FRESH. VERDICT: valid.
7. `outer(x, inner_pass(consuming x))` — eval: DirectSource{x, V}.
   inner: x Uninit; result re-owns SAME V under new carrier; V live
   elsewhere. Freshness: x's authority continuity broken → STALE
   (non-resurrection). VERDICT: reject.
8. `outer(consuming a, b)`, a,b SAME V, one boundary — both
   witnesses validate against PRE-boundary state (both current) →
   fresh; frozen alias/lifetime checks run; Phase B commits both
   relationships atomically. VERDICT: legal.
9. owned temporary across later argument evaluation —
   IndependentOwner{Vt}; later args cannot name the carrier; own
   obligation still active at boundary → FRESH; Phase B transfers
   Vt; caller discharges exactly once. VERDICT: valid.
10. `outer(read x, inner(mutating x))` — DirectSource{x, V}; inner
    retains ownership, identity continuous (contents changed) →
    FRESH; Read relationship denotes SAME V, latest contents.
    VERDICT: valid.

## 28. Required architecture decision

**C — one new typed semantic witness is required.**

- A (existing data sufficient) is DISPROVEN: the TypedValue carries
  no authority fact for the two borrowed lanes (Move-terminal field
  borrow, borrowed call result) — lanes 5-7 of the matrix; the
  authority binding is not reconstructible from any registry.
- B (transient boundary-time derived request) is DISPROVEN: the
  authority fact exists only at production time — (i) the abstract
  flow world has no graph/identities to re-derive it; (ii) concrete
  post-eval reconstruction is non-unique and would treat history as
  authority (non-resurrection violation).
- D (HOLD) is not reached: the provenance/capability model expresses
  the continuity law; only the per-observation record is missing.
- The witness is a SINGLE discriminated variant (not a vector, not a
  BindingId set), produced from result semantics at result-production
  time, validated by the canonical kernel stage against the post-eval
  caller world.

## 29. Implementation gate

The chosen architecture handles BOTH required families:
- independent materialized results (IndependentOwner: Copy field,
  binary, S3 results, temporaries, pass-through results) — no source
  coupling, own continuity;
- source/lifetime-dependent observations (DirectSource,
  BorrowedCapability) — authority continuity validated against the
  post-eval world.
Without: AST-derived freshness, stale-authority resurrection, any
synthetic-BindingId language law, Copy/Move inference as freshness,
payload snapshots, a parallel provenance graph, or Struct-specific
handling (field borrows use the frozen FieldReadRealization law).
Gate: implementation may begin.

## 30. Final status

DualJ STEP236-AFRESH-R1:
    RESEARCH COMPLETE — FRESHNESS WITNESS READY

Do not implement. Do not begin PARAM surface implementation.
Do not begin Struct S5. Do not commit/push/reset/rebase/stash.