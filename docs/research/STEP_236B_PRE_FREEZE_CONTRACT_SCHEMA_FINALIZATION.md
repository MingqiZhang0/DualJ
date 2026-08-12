# Step 236-B Pre-Freeze Contract Schema Finalization

## 1. Status

- Starting HEAD: `1304a0983fb0a3437b4677da4db258c1cfcba258`
- Starting branch: `feat/duj-dialect-bootstrap`
- Work kind: finalization of Step 236 Production after the independent
  schema/serialization/fingerprint audit
- Predecessor audit verdict: `STEP_236_SCHEMA_AUDIT_YELLOW`

This finalization does not change Step 236 callable semantics. It closes the
schema-lifecycle, completion-evidence, and tag-domain YELLOWs left by the
audit, and completes the Step 236 repository commit.

## 2. Starting repository state

At entry, the Step 236 production change existed only in the working tree:

- HEAD `1304a09` ("align Step 236 quantity spelling with Step 234");
- empty index: `git diff --cached --name-only` was empty;
- 10 modified tracked files plus 5 new Step 236 files (15 intended files);
- six user-owned untracked documents, untouched by this finalization;
- no partial staging, no `.plist` artifacts.

## 3. Why the schema audit was YELLOW

The audit proved that one semantically unchanged pre-Step-236 contract
serializes differently before and after Step 236:

- old canonical encoding: 63 bytes;
- new canonical encoding: 64 bytes;
- the difference is exactly one byte: the `CallableCompletion::NormalOnly`
  tag inserted before the fixed `0xee` terminator;
- `schemaVersion` bytes and encoding-version bytes are unchanged;
- fingerprint = canonical bytes, so the semantic-equivalent contract's
  fingerprint changed across the Step 236 boundary.

The audit also proved that no persisted consumer, no deserializer, no cache
key, no package metadata consumer, no cross-revision stable fingerprint
promise, and no explicit V0 freeze authority exists in the repository, and
that the frozen Step 236 research constitution itself listed "completion's
final CCIR representation and fingerprint schema migration" as an open
YELLOW item.

## 4. Why no schema bump is required now

Because nothing persisted or external observes Contract Core V0 bytes, and no
freeze gate ever promised byte stability, evolving the V0 encoding during
pre-freeze development breaks no existing artifact. A schema or encoding
version bump would buy nothing today and would be re-bumped at the first
real freeze anyway. This follows the predecessor audit's frozen verdict and
is not re-argued here.

## 5. Schema vs encoding distinction

The existing dual-version structure is retained unchanged:

- `CanonicalPublicContractSchemaV0` — semantic fields/invariants;
- `CanonicalContractCoreEncodingVersionV0` — deterministic byte
  representation.

Both version identifiers are serialized into the canonical byte prefix
(after the `DUJCCIR0` magic) and therefore participate in canonical identity.
A compile-time certificate in `PublicContractTest.cpp` pins this prefix
layout.

## 6. Pre-freeze policy

Contract Core V0 schema and canonical byte encoding are currently pre-freeze
development interfaces. Their V0 identifiers do not yet promise
cross-compiler-revision byte stability. The first explicit Contract Core V0
freeze gate establishes the golden canonical bytes and fingerprints. After
that freeze, semantic-field changes require a schema-version bump and
deterministic-byte-layout changes require an encoding-version bump.

During pre-freeze, evolution is permitted only while all of the following
hold:

- no persisted consumer exists;
- no stable external artifact contract exists;
- no prior explicit freeze exists;
- the change passes the corresponding semantic gate audit.

Every semantic field-set change and every physical canonical-encoding change
must be recorded explicitly (implementation record or finalization
document). Silent change is prohibited.

## 7. First freeze policy

The **Contract Core V0 First Freeze Gate** is defined as the event at which
the project first formally declares the Contract Core v0 semantic field set,
well-formedness rules, compatibility relation, and canonical encoding
stable. It may be a future dedicated step; it is intentionally not numbered
here. That gate must establish, atomically:

1. the exact schema definition;
2. the exact encoding definition;
3. exact-byte golden certificates;
4. exact fingerprint golden certificates;
5. the schema-version compatibility rule;
6. the encoding-version compatibility rule;
7. a first-freeze commit / gate marker.

Minimum golden contracts at that gate: `NormalOnly`, `MayDiverge`, and
`AlwaysDiverges` completions, each with exact canonical bytes and exact
canonical fingerprint, and at least one contract each covering: no
parameters/Unit result, one Read parameter, an owned independent result, a
borrowed relation, and a Consume same-value result.

## 8. Post-freeze bump rules

After the first freeze:

- semantic fields/invariants change ⇒ schema-version bump;
- deterministic byte-layout change ⇒ encoding-version bump;
- if both change, each version is bumped according to its own meaning;
- keeping a frozen version identifier while changing its canonical
  representation is prohibited.

## 9. Completion evidence hardening

Before this finalization, `CanonicalFunctionContractView::completion` had a
default member initializer `= CallableCompletion::NormalOnly`, and
`ProjectedCanonicalFunctionContract::view()` silently produced `NormalOnly`
without any completion evidence.

`NormalOnly` is not "unknown". It is the proven promise that normal
completion is reachable and divergence is excluded. Unknown evidence must
never manufacture that promise.

The hardening:

- `CanonicalFunctionContractView::completion` no longer has a default member
  initializer; every construction of a complete canonical view must supply
  an explicit proven value.
- `FunctionContractProjectionInputView` gains
  `AnalysisFact<CallableCompletion> completion`.
- `ContractProjectionKnowledgeGapKind::Completion` is the final
  deterministic knowledge gap; unknown completion evidence makes projection
  knowledge-incomplete instead of NormalOnly.
- `projectInferredCanonicalFunctionContract` carries the proven completion
  into `ProjectedCanonicalFunctionContract`, whose `view()` now passes it
  explicitly.
- `FunctionBoundaryAccessAnalysis` and the numeric-mode composition layer
  honestly report completion as unknown; they carry no completion evidence.
- `FunctionResultProjectionBridge` derives completion from the authoritative
  upstream `FunctionCompletionAnalysis` through the single canonical
  `projectCallableCompletion` authority. Incomplete or conflicting evidence
  stays unknown; divergence-only functions remain `NotRepresentable` in this
  result-bearing projection layer.
- `CallableCompletion` deliberately has no `Unknown` enumerator: "unknown"
  belongs to the incomplete/unavailable evidence layer, not to the canonical
  semantic value.

## 10. Construction-site audit

All `CanonicalFunctionContractView` aggregate construction sites were
enumerated and audited:

- production: `CanonicalCallableContract::publicView()` (explicit
  `completion_`) and `ProjectedCanonicalFunctionContract::view()` (explicit
  proven completion after this finalization);
- tests: 45 fixture sites now state `CallableCompletion::NormalOnly`
  explicitly instead of relying on the removed default.

All `FunctionContractProjectionInputView` construction sites were likewise
made explicit: production adapters carry either evidence-derived completion
(result-projection bridge) or an honest unknown fact (boundary-access,
numeric-mode composition).

## 11. Tag-domain cleanup

The audit found `CallableCompletion` wire tags `0xb1/0xb2/0xb3` colliding
with the `InvocationPhase` domain `0xb1/0xb2`. The positional encoding made
this harmless today, but pre-freeze is the cheapest time to fix domain
separation. `canonicalTag(CallableCompletion)` is reallocated to the unused
`0xe_` domain:

- `NormalOnly` → `0xe1`
- `MayDiverge` → `0xe2`
- `AlwaysDiverges` → `0xe3`

(`0xee` remains the reserved encoding terminator and is not used as a tag.)

A compile-time certificate in `PublicContractTest.cpp` enumerates all 34
serialized enum tags across all 15 domains and statically asserts global
uniqueness. Semantic compatibility law is unchanged by tag reallocation.

## 12. Serializer certificates

Compile-time certificates added in `PublicContractTest.cpp`:

- schema version and encoding version both participate in the canonical
  byte prefix;
- serialization is deterministic (same contract serialized twice is
  byte-identical);
- completion is the final semantic byte before the `0xee` terminator;
- `NormalOnly` vs `MayDiverge` change canonical bytes;
- global canonical-tag uniqueness (section 11).

No exact-byte golden is introduced: that would freeze the encoding while
declaring it pre-freeze. Golden certificates are deferred to the first
freeze gate (section 7).

## 13. Step 236 implementation record correction

`STEP_236_CALLABLE_INVOCATION_ARGUMENT_EFFECT_PRODUCTION_IMPLEMENTATION.md`
previously ended with an unqualified "PASS / FROZEN" gate verdict and dropped
the frozen constitution's schema-migration YELLOW from its limitations list.
It is corrected to state: Step 236 callable semantics are PASS / FROZEN;
Contract Core V0 schema/encoding remain PRE-FREEZE; the schema-migration
YELLOW is closed by this finalization's explicit pre-freeze policy.

## 14. Callable semantics unchanged

No callable semantics were redesigned: Consume atomicity, alias expiry,
argument order, temporary cleanup, actual-root substitution, Step 230
staging authority, the recursion rule, and internal/external
canonicalization are untouched. Phase A validation still precedes Phase B
caller transition; unknown roots are still never assumed distinct.

## 15. Tests

Baselines before edits (independently re-run): all six check targets passed,
including `check-dualj-callable-invocation` with 1342 assertions.

New certificates:

- completion projection evidence cases (ContractProjectionTest):
  complete NormalOnly/MayDiverge/AlwaysDiverges evidence projects the
  matching canonical completion; unknown completion evidence yields the
  `Completion` knowledge gap and no canonical contract;
- completion evidence flow (FunctionResultProjectionBridgeTest): complete
  upstream analysis publishes NormalOnly/MayDiverge; incomplete evidence is
  KnowledgeIncomplete; AllDiverging stays NotRepresentable;
- readiness gap ordering (ContractProjectionReadinessTest): `Completion` is
  the final deterministic gap;
- serializer/tag certificates: section 12 (compile-time static
  certificates, not executable counts).

## 16. Static analysis

Clang static analyzer results over the production translation units touched
by this finalization are recorded in the final handoff report; the target
is zero findings, and no analyzer `.plist` artifact is committed.

## 17. Repository/staging audit

The staged set contains exactly the Step 236 production files plus the
Step 236-B finalization files. The six user-owned untracked documents remain
untracked and unstaged. No `.plist` files exist. Full command transcripts
and post-commit state are in the final handoff report.

## 18. Commit

Single final commit on `feat/duj-dialect-bootstrap`; no push, no amend of
earlier commits.

## 19. Remaining YELLOWs

- final user-facing Consume declaration syntax remains unspecified;
- local calls require a complete canonical/provisional contract; automatic
  private call-graph inference is not implemented;
- direct recursion without a provisional contract is unavailable;
- mutual recursion/SCC inference, richer aggregate multi-root views,
  general effects, FFI, and backend call lowering remain deferred;
- `PublicContractExplain` does not yet render the completion axis; this is
  diagnostic-surface work deferred alongside diagnostic wording, and does
  not affect canonical semantics, serialization, or compatibility;
- Contract Core V0 schema/encoding remain PRE-FREEZE until the first
  freeze gate defined in section 7 establishes golden certificates.

## 20. Gate verdict

Step 236 Production: PASS / FROZEN.

Contract Core V0 schema/encoding: PRE-FREEZE.

Step 237: OPEN FOR RESEARCH.
