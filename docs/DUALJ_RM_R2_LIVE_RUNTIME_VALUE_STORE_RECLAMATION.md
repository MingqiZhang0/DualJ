# DUALJ RM-R2 — Live RuntimeValueStore Reclamation

> **Addendum (RM-R4, 2026-09-01):** the `DUALJ_RM_R1_ROOT_ACCOUNTING`
> environment hook referenced below was REMOVED in RM-R4 with campaign
> closure; the C++ shadow seam (`ReferenceExecutionControls::
> rootAccountingEnabled` / `rootAccountingObserver`) remains test-only.
> All other content is current. See
> `DUALJ_RUNTIME_MEMORY_CAMPAIGN_CLOSURE.md`.

Status: FINAL
Date: 2026-09-01
Campaign: Runtime Memory (RM-R0 retention research -> RM-R1 shadow root
accounting -> RM-R2 live-store reclamation)

Evidence classes: PROVEN / MEASURED / INFERRED / NOT PROVEN.

## 1. Starting checkpoint and dirty state

- Branch: `feat/dualj-0.0.3`
- HEAD before the RM-R1 checkpoint commit:
  `2e8dd825440850554e9de11f3576798562e50fea`
- RM-R1 checkpoint commit (local, never pushed):
  `de643606086988ad95450182f65eb41f4a1532ac`
  ("RM-R1: prove runtime value root accounting")
- The RM-R1 checkpoint staged exactly the RM-R0/RM-R1 files (9 modified +
  5 new). No `examples/` file, no pre-existing untracked WIP, and no `git
  add -A`/`git add .` was used. `git diff --check` passed before the
  commit. The two core certificates passed immediately before the commit:

```text
RUNTIME_VALUE_ROOT_ACCOUNTING_PASS assertions=37
REFERENCE_RUNTIME_VALUE_PASS assertions=55
REFERENCE_EXECUTION_PASS assertions=508
```

- Pre-RM-R2 verification of the dirty state confirmed: no production
  `values_.erase` anywhere in the RM-R0/RM-R1 diff, and no protected
  `examples/` modification.

## 2. Central change

Production `RuntimeValueStore` changes from

```text
values_ = every RuntimeValueInstance ever minted
```

to

```text
values_ = currently addressable live RuntimeValueInstances
          + narrowly bounded in-flight unpublished transaction state
```

The container stays `std::map` (no container optimization in this gate).
Dead map nodes themselves leave the production store; this is not a
payload-clearing tombstone scheme. The pre-RM-R2 tombstone machinery
(`releaseDynamicPayload`, `releaseExactRealPayload`, `payloadReleased`,
the `std::monostate` payload state, `releasedTombstones`) is removed
entirely; erasure of the live entry subsumes payload finalization.

## 3. Production reclamation authority

All production store deletion passes through ONE auditable boundary on
`RuntimeValueStore` (`include/DualJ/Runtime/ReferenceRuntimeValue.h`,
`lib/DualJ/Runtime/ReferenceRuntimeValue.cpp`):

- `transitionOwnership(value, from, to)` — carrier publication
  (Unpublished -> Evaluator/Slot/Staging) and atomic carrier transfer.
  A Move is an ownership transfer of the SAME identity; store membership
  is uninterrupted (never erase + re-mint). Any other shape fails closed.
- `retireOwnedTree(value, expectedOwner)` — validates existence (unknown
  / already-retired fails closed on double retirement), validates the
  expected carrier ownership, recursively retires the exclusive aggregate
  child tree in deterministic post-order (children before parent), and
  erases the production entry. The public authority accepts only carrier
  roots; unpublished transaction state dies through the rollback
  authority, aggregate children only through their parent. `nextId_` is
  untouched; retired ids are never reused; further lookup of the id
  fails. For exact reals, erasure drops only THIS identity's
  `shared_ptr` reference; a shared immutable payload survives through
  other live fresh identities.
- `rollbackUnpublishedAfter(checkpoint)` — transactional rollback of an
  unpublished mint prefix. Erases every UNPUBLISHED tree above the
  checkpoint recursively; published carrier-owned values above the
  checkpoint (e.g. a propagated outcome minted by a nested call) belong
  to other live flows and are never rolled back. `nextId_` stays
  advanced. `copyValue` is itself transactional: a failed recursive Copy
  rolls back its production prefix internally before returning
  `std::nullopt`.

No `values_.erase` exists outside these three functions. The executor
never erases directly.

### Root-to-reclamation mapping (consuming the RM-R1-proven transitions)

The RM-R1 executor transition sites are the SAME sites; the engine
wrappers now perform the production transition unconditionally and the
shadow transition when verification is enabled:

| Executor site | Production transition |
|---|---|
| publish evaluator/slot/staging root | `transitionOwnership(Unpublished -> carrier)` |
| Move / Consume carrier transfer (evaluator<->slot<->staging, self) | `transitionOwnership(from -> to)`, SAME id |
| temporary discharge, slot retirement/overwrite, frame teardown, result consumption | cleanup duty/pin first (below), then `retireOwnedTree` |
| construct/Copy partial failure | `rollbackUnpublishedAfter(storeCheckpoint)` |

Shadow verification runs FIRST inside `releaseOwner`: it proves no active
borrow pin or cleanup pin exists on the value or any descendant before
the last strong owner ends. Only then does production erase. When shadow
accounting is disabled (default), the same proven call sites drive
production reclamation; the shadow tracker is never required semantic
authority for normal execution.

## 4. Aggregate exclusive-tree enforcement (RM-R1 handoff item)

`mintAggregate` now enforces the production tree invariant at the
live-store mutation boundary, fail-closed with `std::nullopt` and zero
mutation on violation:

- every child must exist in the store;
- child != parent (self edge rejected);
- child occurs exactly once (duplicate rejection);
- child has no existing aggregate parent (its ownership state is not
  `AggregateChild`);
- child is currently transferable: `Unpublished` transaction state or an
  evaluation-owned (`Evaluator`) temporary — the two forms the prepared
  executor actually adopts;
- a freshly minted parent id plus these facts structurally excludes
  cycles.

Successful adoption atomically re-roots every child as `AggregateChild`
of the new parent. No general tracing GC is implemented; shared aggregate
child ids fail closed instead of being silently allowed.

## 5. Reclamation sequence

Cleanup-free scalar/aggregate/exact temporary:

```text
final strong owner/use ends (releaseOwner site)
  -> shadow: no borrow pin, no cleanup pin, no parent edge (when enabled)
  -> retireOwnedTree: children post-order, then the entry itself
```

Aggregate parent: final owner ends -> recursive exclusive child
retirement (children before parent) -> parent erased.

Cleanup-bearing value (String v0):

```text
semantic cleanup duty retired exactly once (ledger)
  -> cleanup pin retired
  -> trace Cleanup event
  -> owning root ends (releaseOwner)
  -> retireOwnedTree erases the entry; the dynamic payload is finalized
     by the erasure
```

Cleanup is never attempted after erasure. A second consumption of the
same identity fails closed (`typeOf` lookup fails / double retirement
returns false -> EngineFault).

## 6. Copy / Move proof obligations

- Copy: fresh identity (recursive for aggregates), materialized while the
  source is still live. The RM-R1-corrected self-assignment order is
  preserved: materialize fresh Copy -> end source borrow -> retire old
  destination -> publish fresh Copy. Erasure of the old entry cannot
  affect the fresh result (regression coverage below).
- Move: SAME `RuntimeValueInstanceId`, `transitionOwnership` carrier
  change only; store membership uninterrupted. Covered for
  evaluator->slot, slot->slot, slot->staging, evaluator->staging,
  staging->evaluator, and self-transfer.
- ID issuance: `nextId_` monotonic, never moves backwards, retired ids
  never reused. Runtime numbering remains non-source-observable.

## 7. Exact-real shared payloads

Exact Copy mints a fresh identity sharing the immutable payload object.
Retiring one identity erases only its store entry (one `shared_ptr`
reference); the payload survives while another live fresh identity refers
to it, and is finalized exactly once with the last live reference. The
Rational/Irrational TypeSemantics are unchanged.

## 8. Debug/history split

Production carries only the live store plus two monotonic counters
(`totalMintedIdentities()`, `highWaterRetainedStoreEntries` in
`populationSnapshot()`). There is no production O(N) history.

Test migrations (RM-R1 section 12 plan):

| Former evidence | Migration |
|---|---|
| `retainedIdentityCount()` for total minted (StringStorageLifetime K/P) | `totalMintedIdentities()` (monotonic issuance); final retained == 0 is the new reclamation certificate |
| `payloadReleased(deadId)` tombstone laws (ExactValueRuntime, StringStorageLifetime J) | retirement authority directly: entry erased, `contains == false`, double retirement fails closed, id not reused |
| `payloadReleased(committedIds)` (ExactClassDomain D4-1 phase 2) | `!contains(id)` against the same run's BindingEstablished trace |
| `releaseDynamicPayload` no-presentation case (ReferencePresentation) | `retireOwnedTree` erasure; presentation fails closed on erased identity |
| finalInspector / hostCallObserver historical checks | unchanged hooks; they now observe the live store (empty at normal completion) |
| deterministic trace-ID replay | unchanged; ids remain monotonic |

The RM-R1 shadow accounting remains available
(`ReferenceExecutionControls::rootAccountingEnabled`) and now
cross-checks at every observation point that retained production entries
== shadow addressable + unpublished census (whole-engine unwind teardown
excepted — a different mechanism). The `DUALJ_RM_R1_ROOT_ACCOUNTING=1`
CLI hook remains an undocumented RESEARCH-ONLY diagnostic while the
campaign is active; normal correctness never depends on it. It must be
removed or frozen before any production CLI freeze.

## 9. Exception / cancellation

Whole-engine unwind (EngineFault, budget exhaustion, host cancellation)
destroys the entire store through the engine destructor — unchanged.
Reclamation bookkeeping cannot double-retire during unwind because
retirement happens only in normal-flow call sites; the shadow
`closeExecutionUnwind` marks the unwind boundary so the retained/addressable
census cross-check is not misapplied to a store whose own destructor is
about to run. Both mechanisms are pinned by the budget-exhaustion
certificate in `ReferenceExecutionTest`.

## 10. Test matrix results

**MEASURED.** All builds are Debug unless noted; the timing/RSS runs use
the Release tree (`build-release-f73i1`, backend ON).

Backend ON (`build-gate-g-on`): all 68 unittest executables PASS,
including the required matrix:

```text
RUNTIME_VALUE_ROOT_ACCOUNTING_PASS assertions=110
REFERENCE_RUNTIME_VALUE_PASS assertions=15075
REFERENCE_EXECUTION_PASS assertions=528
Result Alternatives v0: 199 assertions, 0 failures
LOOP_LOCAL_LIFETIME_EXECUTION_PASS assertions=64
STRING_STORAGE_LIFETIME_PASS assertions=125
REFERENCE_PRESENTATION_PASS assertions=101 failures=0
INTERPOLATION_EXECUTION_PASS assertions=85 failures=0
PRINT_EXECUTION_PASS assertions=87 failures=0
TYPE_OBSERVATION_EXECUTION_TESTS_PASS assertions=43 failures=0
WHILE_INITIALIZER_EXECUTION_PASS assertions=10
APPROXIMATION_EXECUTION_PASS assertions=41 failures=0
OCCUPIED_SLOT_GUARD_PASS assertions=7
EXACT_EXECUTION_PASS assertions=91 failures=0
EXACT_VALUE_RUNTIME_PASS assertions=47069 failures=0
EXACT_CLASS_DOMAIN_EXECUTION_PASS assertions=95
Struct v0 closure S1-S5: PASS (within the 68-executable matrix)
ReadinessCapabilityProvenance / ReadinessPremiseIntegrity: PASS
```

Backend OFF (`build-gate-g-off`): all 62 unittest executables PASS.

Reclamation-specific coverage added in this gate (all PASS):

- scalar temporary retirement and 5000-cycle bounded churn (store level);
- unary/binary chain, condition temporary, assignment overwrite,
  frame/loop-local teardown, staged/discarded result, nested aggregate
  recursive retirement, aggregate fresh Copy, Copy/Move self-assignment,
  while initializer (execution level, `liveStoreReclamationCertificates`
  and the existing frozen suites driven with root accounting enabled);
- borrow safety: shadow validation runs before every production
  retirement; a borrow under retirement fails verification
  (adversarial certificate);
- cleanup order: ledger duty -> cleanup pin -> trace -> owner end ->
  erasure (StringStorageLifetime, cleanupOrderingCertificate);
- partial aggregate rollback and partial recursive Copy rollback leave
  zero production prefix entries (execution level + store level);
- exact shared payload across multiple fresh identities: retiring one
  identity drops only its reference; last reference finalizes exactly
  once (ExactValueRuntime);
- debug/history enabled/disabled: every ReferenceExecution suite runs
  with `rootAccountingEnabled = true`; the CLI default runs with it
  disabled (10x12 default runs below);
- double retirement fails closed; lookup after reclamation fails;
  `nextId_` never reuses retired ids (store level);
- retained/addressable census cross-check at every shadow observation
  point.

`git diff --check`: PASS.

**Pre-existing, unrelated:** the `check-standalone-dualj` lit suite fails
in this environment with a lit configuration error
(`'NoneType' object has no attribute 'use_lit_shell'`) identically on the
pre-RM-R2 build tree (`build-gate-g-off`, untouched by this gate). It is
an environment/lit-config issue, not an RM-R2 regression; no `test/`
file was modified.

## 11. Bounded-loop population certificate

**MEASURED** (Release, backend ON, `DUALJ_RM_R1_ROOT_ACCOUNTING=1` CLI
diagnostic):

| Iterations | total_minted | retained high water | live high water | final retained |
|---:|---:|---:|---:|---:|
| 4,096 | 45,055 | 5 | 5 | 0 |
| 40,960 (10x) | 450,559 | 5 | 5 | 0 |

`consistent=1`, `orphan_minted=0` in both runs. Mint history scales with
iteration count; the retained production high water is constant.
Unit-level equivalents (32 vs 4,096 iterations, and the struct/aggregate
churn program at 4 vs 4,096 rounds) show identical high waters and empty
final stores inside `ReferenceExecutionTest`.

## 12. 10x12 real scientific certificate

**MEASURED** on `examples/schwarzschild_lapse_nr_spinor_hartree_rabi_10x12.duj`
(read/executed only; never modified). 26x8 was NOT run.

Pre-RM-R2 (RM-R1 checkpoint binary built from `de64360`, Release,
backend ON, default mode):

```text
max RSS        3,174,136 KiB (3,099.74 MiB)
user time      22.20 s   wall 23.88 s
```

Post-RM-R2 accounting run (`DUALJ_RM_R1_ROOT_ACCOUNTING=1`):

```text
total_minted                   20,709,562   (identical to pre-RM-R2)
retained_entries (final)       0
high_water_retained_entries    3,535
high_water_addressable_values  3,535
high_water_owner_roots         3,535
high_water_borrow_pins         3
high_water_aggregate_edges     0
atomic_owner_transfers         1,888,346
partial_failure_values         0
orphan_minted                  0
consistent                     1
max RSS                        586,572 KiB
wall                           9.06 s
```

**MEASURED:** the retained production high water (3,535) equals the
RM-R1-proven addressable live high water exactly. The store population
tracks `O(L)`; mint history is unchanged at ~20.7 million. The peak is
the prepared frame working set (slot capacity 3,530 plus a small
evaluator-temporary frontier); the unpublished transaction frontier
never raised retained above the addressable high water at any shadow
observation point.

## 13. RSS trajectory

**MEASURED** (post-RM-R2 run 3, `/proc/<pid>/status` VmRSS at 1 Hz,
KiB):

```text
t+0s    26,304
t+1s    404,972
t+2s    585,896
t+3s    585,900
t+4s    585,900
t+5s    585,904
t+6s    585,904  (process exit; time(1) max RSS 585,896)
```

Pre-RM-R2 RSS grew monotonically with mint history to ~3.1 GiB.
Post-RM-R2 rises once to a bounded plateau (~572 MiB) and stays flat
(±8 KiB) for the rest of execution. **INFERRED:** the ~572 MiB plateau
is the live working set (frame slots, exact payloads, allocator
high-water pages) — it is not a live-value leak; the store census proves
the retained population itself is bounded at 3,535 entries. The residual
plateau size was not decomposed further in this gate (NOT PROVEN which
non-store structures dominate it).

Max-RSS reduction: 3,174,136 -> 585,896 KiB (**MEASURED** ~5.4x,
-81.5%).

## 14. Timing evidence

**MEASURED.** Three repeated post-RM-R2 default-mode runs (Release,
backend ON) versus the pre-RM-R2 checkpoint binary on the same machine:

| Run | execution time | total run time | wall | max RSS (KiB) |
|---|---:|---:|---:|---:|
| pre (checkpoint binary) | 22.20 s user | — | 23.88 s | 3,174,136 |
| RM-R1 doc default 1/2 | 33.435 s / 21.821 s | 34.846 s / 23.314 s | 35.05 s / 23.53 s | 3,173,948 / 3,174,152 |
| post 1 | 4.247 s | 5.553 s | 5.65 s | 586,000 |
| post 2 | 4.402 s | 5.773 s | 5.87 s | 586,100 |
| post 3 | 4.585 s | 6.072 s | 6.17 s | 585,896 |

**MEASURED:** execution time improved ~4.8-5.2x against the fastest
pre-RM-R2 measurement (21.821 s) and ~7.9x against the slowest
(33.435 s). **INFERRED** attribution, only to the extent the
measurements justify: `std::map` operations are now `O(log L)` over a
few thousand live entries instead of `O(log N)` over 20.7M historical
entries, and ~20.7M dead map-node allocations are never performed. The
container is unchanged (`std::map`); no container optimization was done.

## 15. Output differential

**MEASURED.** Scientific output (program stdout excluding the
timing/report lines) was captured for the pre-RM-R2 checkpoint binary
and the post-RM-R2 binary (default run and accounting run) and compared
byte-exactly:

```text
SHA-256 790b4e71a1afc0e30d0e4ac57c560c53b357fae827bf09843b5f4371845244f9
identical for pre_10x12.sci, post_10x12_run1.sci, post_10x12_accounting.sci
```

The scientific observable output and the execution result (Normal) are
unchanged. Deterministic regression programs keep passing their exact
output assertions in the unittest matrices (Print/Interpolation/
String/Exact execution suites, deterministic trace replay in
`ReferenceExecutionTest`).

## 16. Remaining risks

- **INFERRED, not decomposed:** the ~572 MiB post-reclamation RSS
  plateau. The store census proves the value population is bounded;
  allocator retention / exact-backend arenas / other structures were
  not profiled in this gate.
- Shadow accounting remains a TEST/RESEARCH-only diagnostic; the
  `DUALJ_RM_R1_ROOT_ACCOUNTING` environment hook must be removed or
  frozen before a production CLI freeze (it is deliberately undocumented
  and correctness never depends on it).
- `retireOwnedTree` recursion depth equals aggregate nesting depth;
  v0 struct nesting is shallow and preparation-bounded. No iterative
  variant was needed (NOT PROVEN for adversarially deep nominal
  nesting, which v0 preparation does not produce).
- The lit suite failure is pre-existing and environmental (section 10).
- The 26x8 workload remains unrun (below).

## 17. 26x8 authorization decision

The known-dangerous 26x8 workload was NOT run during RM-R2, as required.

**MEASURED basis for the decision:** 10x12 mints ~20.7M values with a
live high water of 3,535 and now completes at ~586 MiB max RSS with a
flat trajectory; the reclaimed-store architecture tracks `O(L)` with an
empty final store and a byte-identical scientific result. The 26x8
workload was dangerous because historical retention made memory grow
with minted history (the same defect class RM-R2 eliminates at every
death point). **INFERRED:** the same mechanism bounds 26x8 iff its true
live set fits in memory — its live set was never measured.

**Authorization:** the evidence is strong enough to authorize ONE
separate resource-controlled 26x8 validation gate (dedicated gate, with
`DUALJ_RM_R1_ROOT_ACCOUNTING=1` population observation, RSS sampling,
and a host memory cap), to be executed as its own gate — not as part of
RM-R2.

## 18. Verdict and next gate

**RM-R2 verdict: GO.**

All success metrics are met:

- A. semantics/correctness: all required tests pass backend ON and OFF;
  Copy is fresh; Move is SAME-ID; borrow != ownership; cleanup exactly
  once; aggregate exclusive tree enforced at the mutation boundary; no
  premature retirement (shadow validates pins before every erasure); no
  double retirement (fail-closed); no orphan production entries
  (census cross-check + empty-store invariant at normal completion).
- B. population: bounded-loop retained high water is
  iteration-independent (5 at 4,096 and 40,960 iterations); 10x12
  retained high water (3,535) equals the proven live set rather than
  the 20.7M history; final normal execution retains zero entries.
- C. memory: 10x12 RSS no longer grows monotonically with mint history
  (flat ~572 MiB plateau); peak reduced ~5.4x (3,174,136 -> 585,896
  KiB), MEASURED.
- D. differential: scientific output byte-identical (SHA-256 match);
  execution result unchanged (Normal).
- E. safety: 26x8 not run; protected examples untouched; no push.

**Selected next gate:** RM-R3 — resource-controlled 26x8 validation
(authorized in section 17), followed by a research-hook cleanup gate
(`DUALJ_RM_R1_ROOT_ACCOUNTING` removal/freeze) before any production
CLI freeze. Container optimization (vector/dense table/hash) remains a
separate future runtime-performance gate and was deliberately not mixed
into this correctness gate.

## 19. Commit record

- RM-R1 checkpoint commit: `de643606086988ad95450182f65eb41f4a1532ac`
- RM-R2 commit: the single local commit titled "RM-R2: reclaim dead
  runtime values" that contains this document (see `git log`).
- No push was performed. No protected untracked WIP (including
  `examples/` and the repository-root scratch files) was staged or
  modified.
