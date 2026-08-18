# DualJ STEP236-AFRESH — Semantic Argument-Authority Freshness Hardening

Implementation record. Status: IMPLEMENTED, UNCOMMITTED, awaiting
independent audit.

```text
DualJ STEP236-AFRESH-R1: PASS / FROZEN (authority-continuity amendment applied)
DualJ STEP236-AFRESH:    CODE GO — implemented (this record)
```

## 1. Witness representation chosen

`ArgumentAuthorityWitness` (CallableInvocation.h) — a discriminated
semantic value with exactly four shapes:

- `EvaluationOwned` — evaluation produced an owned result whose
  CURRENT ownership authority belongs to the evaluation result
  itself. The ValueInstance may be FRESH or PRE-EXISTING (the
  critical authority-ID amendment: an Owned SAME-V pass-through
  handle carries the SAME V under a NEW current ownership
  authority).
- `DirectSource {sourceBinding, expectedIdentity?}` — the result
  still denotes authority supplied by a caller source/current
  binding; `expectedIdentity` is concrete-world-only.
- `BorrowedCapability {rootAuthority, borrowedRoot?}` — non-owning;
  validity depends on the recursively witnessed lifetime/capability
  root authority.
- `UnwitnessedBorrow` — the fail-closed fallback for a borrowed
  observation whose root authority was never recorded.

## 2. Proof artifact, not authority

The witness is produced atomically by the SAME semantic operation
that produces the observation; it is never public contract data,
never CCIR/serialized/ABI/policy/backend data, never a provenance
graph, and never AST-derived. It grants no capability (§16 of the
gate): a fresh `BorrowedCapability` may satisfy Read but can never
satisfy Consume — the existing ownership gates decide sufficiency
after freshness succeeds. The kernel's fallback derives a witness
from the OBSERVATION'S OWN semantic facts (owned+sourceBinding ⇒
direct source; owned−sourceBinding ⇒ evaluation-owned;
borrowed+sourceBinding ⇒ borrowed root; borrowed without any
recorded authority ⇒ fail closed) — a derivation from the
observation, never from AST shape.

## 3. Exact production sites (post-implementation audit)

Concrete evaluator (SourceResultProducer.cpp):
- `typedValueForBinding` — identifier reads: owned ⇒ DirectSource
  (never an independent value merely because AssignmentMode is
  Copy); caller-retained parameter reads ⇒ BorrowedCapability
  rooted in the parameter binding.
- `registerOwnedValue` / `instantiateOwnedResult` (S3) —
  EvaluationOwned.
- field access: Copy-terminal extraction ⇒ EvaluationOwned (the
  base binding is NOT its authority — frozen S2 realization);
  Move-terminal borrow ⇒ BorrowedCapability rooted in the base
  binding with the evaluation-time parent identity.
- call results: Owned Independent (S3) and Owned SAME-V
  pass-through ⇒ EvaluationOwned (pass-through = SAME V, NEW
  authority); Borrowed SameValue/ViewOf ⇒ BorrowedCapability with
  the producer argument's own witness FOLDED transitively from the
  producer application's relation facts (never a manual BindingId
  list).
- construction publication, literals, binaries, temporaries ⇒
  EvaluationOwned (via registerOwnedValue/fallback).

Abstract flow (SourceControlFlowAnalysis.cpp):
- identifier reads: Owned ⇒ DirectSource (no fabricated identities);
  Borrowed/Unknown ⇒ BorrowedCapability rooted in the binding.
- field access: Copy terminal ⇒ EvaluationOwned; Move terminal ⇒
  BorrowedCapability rooted in the base binding (abstract — no
  child identity).
- call results: Owned ⇒ EvaluationOwned (fresh instantiation OR
  SAME-V pass-through); Borrowed ⇒ folded producer-argument
  witness.

No AST fallback exists anywhere; every lane's witness is a function
of its result semantics.

## 4. DirectSource law

Validation (kernel-side, against the POST-evaluation callerState):
the source binding exists, is Initialized, its capabilityValidity is
Valid, and (concrete world) its current identity still equals the
evaluation-time identity. Later retained Mutate keeps the source
fresh (contents may differ — §19); later Consume, identity
replacement, or capability retirement stales it. The abstract world
enforces init + capability continuity and never fabricates
identities.

## 5. Evaluation-owned law

The produced owner stays valid until transferred/staged/retired; no
caller state can invalidate it between evaluation and the outer
boundary (later argument expressions cannot name it). The witness
carries no caller-state dependency — including for the SAME-V
pass-through, which is validated against its NEW result authority
and never against the old consumed source. The law never mentions
synthetic BindingIds; carriers are implementation adapters.

## 6. BorrowedCapability law

Freshness is the recursive continuity of the lifetime/capability
root's own authority. ViewOf roots are never promoted to exact
identities (S1-R1). A nested Consume of the root stales the borrow;
a retained Mutate of the root does not.

## 7. Pass-through SAME-V law + non-resurrection

`pass_state(consuming x)` with Owned+SameValueInstanceAs(0):
identity chain caller V == callee V == result V, authority chain
caller → callee → result. The result's witness is EvaluationOwned —
consumable by a later Consume slot. An OLD observation of x remains
stale even while SAME V lives under the new owner: witness
continuity, never "does V still exist somewhere" (certified).

## 8. Copy/Move field contrast

`outer(m.copyField, inner(consuming m))` FRESH (independent
extraction) vs `outer(m.moveField, inner(consuming m))` STALE
(borrow dies with the root) — same FieldAccess syntax, opposite
verdicts, decided by the frozen S2 realization law (certified).

## 9. x vs x+0 contrast

`outer(n, inner(consuming n))` with n:Int64 STALE — the identifier
read is DirectSource, never an independent value merely because
Int64's AssignmentMode is Copy; `outer(n + 0, inner(consuming n))`
FRESH — the binary owns its evaluation authority (certified).

## 10. Nested-order asymmetry

Certified: `outer(consuming x, inner_read(x))` valid (deferred outer
Consume; x still current at the boundary); `outer(consuming x,
inner_mutate(x))` valid (retained mutation, identity continuous);
`outer(x, inner_consume(x))` and `outer(mutating-observation-of-x,
inner_consume(x))` reject as stale (certified).

## 11. Cleanup

Freshness never encodes Consume ⇒ requiresCleanup. The Consume
cleanup gate (requiresCleanup ⇒ unique active responsibility) is
unchanged and runs AFTER freshness; the evaluator re-derives
ownsCleanup post-evaluation, and a stale argument fails freshness
before its (possibly stale) cleanup fact can be consulted.

## 12. Flow / concrete parity

One canonical freshness stage inside `applyCanonicalCallSite`
(validateAuthorityContinuity + deriveFallbackWitness), consumed
identically by both worlds. Concrete proves exact identity
continuity; abstract proves init/ownership/capability continuity
with no fabricated IDs. STEP236-FRESH-FLOW-PARITY-01 asserts both
worlds emit the same verdict for the same program.

## 13. Failure atomicity

The freshness stage runs in Phase A, immediately after the existing
per-argument capability gate and BEFORE parameterRelations recording
and Phase B: a freshness failure produces zero outer Consume
transfer, zero cleanup transfer, zero caller-state mutation, zero
handle instantiation. Already-evaluated argument-expression effects
(including committed nested boundaries) remain — no rollback. The
existing diagnostic ordering is preserved (type mismatch,
UseAfterConsume, AliasConsumeConflict all fire before/independently
of the freshness verdict — CC-ATOMIC-01 certifies C/C rejects with
the frozen alias diagnostic, not an expiry).

## 14. Exact test / regression results (clean build)

New suite (unittests/DualJ/Source/ArgumentFreshnessTest.cpp,
check-dualj-argument-freshness):
STEP236_AFRESH_PASS assertions=78, covering all 15 certificates:
DIRECT-CONSUME-01, DIRECT-MUTATE-01, COPYFIELD-01, MOVEFIELD-01,
COPYTYPE-01, BINARY-01, BORROWED-CALL-01, INDEPENDENT-CALL-01,
PASSTHROUGH-01, NONRESURRECT-01, SAMEBOUNDARY-01, CC-ATOMIC-01,
TEMP-01, DIVERGE-01, FLOW-PARITY-01, plus kernel-level witness
certificates A-E.

Regression (full `ninja clean` + rebuild, rc=0 everywhere):
S4 170, S3 93, S2 264, S1 332, invocation 1342 (+stress), flow
1856, result 307, formation 2393, readiness 667, publication 384,
DataflowTransfer (DualJSemanticsTests, silent-pass), MLIR adapter
rc=0, ContractProjection rc=0, and all remaining suites at their
frozen counts.

One pre-existing formation gap was CLOSED as a prerequisite:
`seedDeclarationEvidence` now carries a declared contract's
boundary ownership into the formation signature entry disposition
(mirroring prepareFrame exactly), making the frozen Step-231
ConsumedParameterSource lane (Owned SAME-V pass-through result)
reachable through the projection. The frozen undeclared default
remains Borrow; nothing is inferred. The formation regression suite
passes byte-identically (2393).

## 15. Remaining deferred scope

- The freshness stage validates authority continuity for every
  argument of every call — it does not change any boundary law,
  and it needs no parameter-surface syntax.
- No parameter surface, no `consuming` spelling, no value-consume
  expression, no Struct-S5 work was touched.
- The diagnostic kind `ArgumentAuthorityExpired` (source + flow
  layers, readiness SourceInvalid, formation ContractViolation
  group) is the one broad semantic concept with reason text
  distinguishing consumed/retired/replaced/unwitnessed causes.

## Stop conditions

None triggered: no AST-derived freshness (witnesses derive from
handle semantics), no BindingId dependency vectors (single
discriminated witness), no fresh-ValueInstance requirement for
owned pass-through (SAME V + new authority), no synthetic-BindingId
language law, no payload snapshots, no mutation epochs, no parallel
provenance graph, no parameter-surface syntax, no Struct-specific
freshness, no argument-evaluation-order change, no early outer
Consume, no expression rollback, no SameValue/ViewOf weakening, no
S2 field-law or S3 result-law change.

## Final status

DualJ STEP236-AFRESH:
    IMPLEMENTED — READY FOR INDEPENDENT AUDIT

Do not self-declare PASS/FROZEN. Do not begin PARAM surface
implementation. Do not begin Struct S5.
Do not commit/push/reset/rebase/stash.