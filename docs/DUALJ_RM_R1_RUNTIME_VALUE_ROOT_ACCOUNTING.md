# DualJ RM-R1 — Runtime Value Root Accounting

> **Historical record (RM-R4, 2026-09-01):** this document is preserved as
> the campaign's shadow-accounting verification record. Statements that no
> production reclamation exists, that the store retains execution history,
> and the `DUALJ_RM_R1_ROOT_ACCOUNTING` CLI hook describe the state at
> RM-R1 time: RM-R2 implemented live-store reclamation, and RM-R4 removed
> the environment hook (the C++ shadow seam remains test-only). Measured
> evidence below remains valid for its era. See
> `DUALJ_RUNTIME_MEMORY_CAMPAIGN_CLOSURE.md`.

Status: RM-R1 verification gate complete; no RuntimeValueStore reclamation is
enabled by this work.

## 1. Exact starting repository state

The following state was recorded before RM-R1 edits:

```text
pwd
/home/mingqi-zhang/dev/projects/DualJ

git branch --show-current
feat/dualj-0.0.3

git rev-parse HEAD
2e8dd825440850554e9de11f3576798562e50fea
```

The expected RM-R0 work was deliberately dirty and protected:

```text
 M include/DualJ/Runtime/ReferenceRuntimeValue.h
 M lib/DualJ/Runtime/ReferenceRuntimeValue.cpp
 M lib/DualJ/Tool/DualJToolDriver.cpp
 M unittests/DualJ/Runtime/ReferenceRuntimeValueTest.cpp
?? docs/DUALJ_RM_R0_RUNTIME_VALUE_RETENTION_AND_RECLAMATION_RESEARCH.md
```

Other protected untracked WIP was present: `1`, the F7.3 and HPC-R0 research
documents, the complete untracked `examples/` population (including benchmark
scripts, measurement directories, heaptrack output, and scientific programs).
No untracked file was deleted, staged, or modified. In particular, no file
under `examples/` was touched.

`git diff --check` passed at the start. No reset, clean, stash, push, or 26x8
execution was performed.

**PROVEN:** starting and ending Git commit identity are the same. RM-R0 and
RM-R1 remain uncommitted working-tree research.

## 2. Accepted RM-R0 evidence

RM-R1 accepts the RM-R0 result rather than rediscovering it:

```text
10x12 total_minted          20,709,562
10x12 retained_entries      20,709,562
10x12 retained_scalars      20,709,451
10x12 released_tombstones   111
10x12 aggregate edges       0
10x12 entry slot capacity   3,530
peak RSS                    approximately 3.1 GiB
```

The production store has one monotonic ID issuer and one
`std::map<uint64_t, StoredValue>`. It retains one entry per successful mint
until store teardown. Therefore memory and map height follow historical `N`,
not live/addressable `L`:

```text
retained StoredValue memory  O(N)
mint                         O(log N)
lookup                       O(log N)
```

**PROVEN:** no RM-R1 code erases a `RuntimeValueStore::StoredValue`, changes
`nextId_`, changes Copy/Move selection, or uses root counts to drive execution.

## 3. Corrected gate boundary

RM-R0 wording was corrected in place:

```text
RM-R1 = shadow root/edge accounting and verification only
RM-R2 = actual live-store erasure, recursive tree retirement, and history split
```

The RM-R0 verification bookkeeping was also clarified. Ten custom
Release/backend-ON targets produced eleven result lines because
`check-dualj-reference-execution` intentionally runs two executables.

The old sentence that assigned live-entry erasure to RM-R1 now assigns it to
RM-R2. RM-R1 does not claim an `O(L)` production store.

## 4. Root-kind model

The shadow model distinguishes four facts which must not be collapsed into one
semantic reference count.

| Kind | Concrete carriers | Meaning | May justify semantic owner death? |
|---|---|---|---:|
| owning carrier root | evaluator-owned `ExecValue`, `PresentOwned` slot, result staging | one top-level owner of one ValueInstance tree | yes, only by atomic transfer or final release |
| aggregate strong edge | parent ValueInstance -> child ValueInstance | exclusive v0 parent ownership | parent release retires the whole shadow tree |
| borrow/access pin | source read, `PresentBorrowed` parameter, bounded type access | addressability during a valid access interval | **no** |
| cleanup pin | active cleanup-ledger duty | payload must remain addressable until duty retirement | **no**; separate semantic authority |

Top-level direct owner kinds are explicitly split into:

```text
Evaluator
Slot
Staging
```

Borrow kinds are explicitly split into:

```text
SourceRead
BorrowedSlot
TemporaryAccess
```

### 4.1 Core invariants

**PROVEN by implementation and adversarial tests:**

1. A live top-level ValueInstance has exactly one direct owning root.
2. A child behind an aggregate edge has one parent and no direct owner root.
3. A borrow can begin only on an already addressable value.
4. A direct owner cannot be released while any descendant has a borrow or
   cleanup pin.
5. A cleanup pin can be established once, transferred without changing its
   count, and retired once.
6. Active cleanup-pin count must equal active cleanup-ledger duty count at
   every census point.
7. Aggregate traversal from all owner roots must visit every live record
   exactly once. A second visit detects sharing or a cycle.
8. Normal execution can finish only with zero owner roots, borrow pins,
   cleanup pins, aggregate edges, addressable values, and unpublished orphans.

`current_rooted_value_instances` counts direct-rooted top-level values.
`transitive_addressable_value_instances` is the complete closure of those
roots through aggregate edges. Neither counter is a language value.

## 5. Mint and publication model

Every observed successful mint enters the shadow state machine before an
executor carrier can publish it:

```text
MintedUnpublished
  -> Live(Evaluator | Slot | Staging)
  -> atomic owner transfer(s)
  -> shadow retirement

MintedUnpublished child
  -> PendingAggregateEdge(parent)
  -> Live when the parent is published

MintedUnpublished partial result
  -> explicit shadow rollback record
  -> shadow retirement (production store entry remains retained)
```

`RuntimeValueStoreResearchObserver::valueMinted` is called after each store
insertion for scalar, aggregate, String, TypeInfo, exact-real, and exact-real
Copy mint paths. Recursive scalar/aggregate Copy reaches the same mint paths.

**PROVEN:** the observer cannot mutate or query execution policy. When
verification is disabled, the store holds a null observer and no shadow
tracker exists.

**PROVEN:** `total_minted` from the observer must equal the store population's
monotonic total at a snapshot. A successful mint that is neither published nor
rolled back remains an orphan and prevents a normal closed certificate.

### 5.1 Partial failure

`copyUnpublished` takes a mint checkpoint before recursive Copy. If Copy
fails after minting a prefix, the prefix is recorded by
`partial_failure_values` and retired from shadow state. Actual store entries
remain untouched in RM-R1.

Aggregate construction takes the same checkpoint. If a later field propagates
a result, earlier evaluator-owned fields are released and any unpublished
field Copies are recorded as partial rollback.

**PROVEN:** a source-level aggregate construction with a copied first field and
a propagated second-field error closes with one recorded partial value and no
final orphan. A low-level adversarial recursive Copy also mints one prefix,
fails on a released later child, records it, and closes consistently.

## 6. Runtime carrier and transition census

The focused census re-audited `ReferenceRuntimeValue`, `ReferenceExecutor`,
`ReferenceExecutionContext`, preparation, presentation, exact construction,
aggregate representation, trace, observers, and focused tests. Preparation
carries semantic plans, not runtime IDs.

| Transition | Before | After | ID law / proof |
|---|---|---|---|
| scalar/String/TypeInfo/exact literal or result mint | none | unpublished -> Evaluator | fresh ID; String then establishes cleanup pin |
| binding read | Slot owner | Slot owner + SourceRead pin | same ID; no ownership |
| unary result | operand Eval/read | fresh result Eval; operand released/unpinned | Copy/Move semantics unaffected |
| ordinary binary result | lhs/rhs Eval/read | fresh result Eval; both inputs released/unpinned | no abandoned lhs if rhs propagates |
| exact binary result/fork | lhs/rhs Eval/read | fresh exact result Eval; inputs released/unpinned | exact payload sharing is not identity sharing |
| `if`/`while` condition | condition Eval/read | condition released/unpinned before branch/back edge | Bool copied before release |
| print/interpolation/approx | argument/hole Eval/read | observed then released/unpinned | host access is bounded |
| declaration/reinitialization from evaluation | Eval | Slot | atomic owner transfer, same ID |
| Copy assignment from read | Slot + SourceRead | fresh unpublished Copy -> Slot; source stays Slot | source copied and unpinned before overwrite |
| Move assignment from read | source Slot + SourceRead | destination Slot | atomic Slot->Slot, same ID |
| Move self-assignment | Slot + SourceRead | same Slot | pin ends; atomic Slot->Slot certificate |
| compound assignment | destination Slot + rhs Eval/read | old roots end; fresh scalar Slot | RHS use ends before destination retirement |
| increment/decrement | old Slot | fresh scalar Slot | old root retires at replacement |
| statement discard/tail discharge | Eval/read | released/unpinned | source read is never treated as owner |
| loop normal/continue/break | body temp and loop-local Slots | body temp released; loop-local roots retired | bounded by per-iteration live set |
| early return | Eval/read or Slot-backed value | Staging | Copy fresh or Move atomic, before frame teardown |
| call CallerRetains read | SourceRead pin | BorrowedSlot pin | borrow transfer only; caller Slot remains owner |
| call CallerRetains evaluation | Evaluator + BorrowedSlot pin | Evaluator after frame; then release | borrow never owns |
| call OwnershipTransferred read | source Slot + SourceRead | callee Slot | atomic Slot->Slot, same ID |
| call OwnershipTransferred evaluation | Evaluator | callee Slot | atomic Evaluator->Slot, same ID |
| Copy result staging | Eval/read source | fresh Staging root | source remains or is discharged independently |
| Move result staging | Eval/read or Slot | Staging | atomic transfer, same ID |
| caller result adoption | Staging | Evaluator | atomic transfer, no zero-root interval |
| frame teardown owned slot | Slot | released shadow tree | cleanup pin must retire first when present |
| frame teardown borrowed slot | BorrowedSlot pin | pin ends | owner is outside frame |
| aggregate construction | evaluator/unpublished children | pending child edges -> parent Eval | child IDs unchanged; parent fresh |
| terminal field read | parent Eval/read | fresh recursive Copy Eval; base use ends | no child ownership alias escapes |
| aggregate recursive Copy | source tree rooted | independently rooted fresh tree | every destination node fresh |
| EngineFault/budget/cancel | arbitrary active shadow state | whole-execution shadow close | not source cleanup; store still tears down normally |

### 6.1 Lifetime reach

| Carrier | Longest relevant reach |
|---|---|
| `ExecValue` | expression, statement propagation, call arguments, or return staging |
| `StepOutcome` | structured statement/loop/early return boundary |
| owned runtime slot | overwrite, loop iteration for loop-local, or frame teardown |
| borrowed runtime slot | one call activation |
| staging slot | callee teardown through caller adoption/discard |
| aggregate edge | exactly while its parent tree is live |
| cleanup duty/pin | establishment through exactly-once retirement |
| trace event | execution result/history, but no store lookup |
| final/host inspector copy | test callback only |

## 7. Move law certificate

A Move is implemented in shadow accounting as one transition:

```text
transferOwner(value, fromKind, toKind)
```

It validates one live top-level owner of the expected kind, zero active borrow
pins, and unchanged `RuntimeValueInstanceId`. It changes the owner-kind bucket
without decrementing total owners or addressable values. There is no transient
zero that RM-R2 could misread as death.

Covered transfers include evaluator-to-slot, slot-to-slot, slot-to-staging,
evaluator-to-staging, staging-to-evaluator, and explicit self-transfer.

**PROVEN:** the low-level certificate performs three atomic transfers on one
ID and then closes. Executor trace tests continue to prove SAME identity for
Move/Consume and staged Move. The 10x12 run recorded 1,888,346 atomic owner
transfers with no invariant error.

## 8. Copy law certificate

Copy preserves the source root and produces a fresh unpublished destination.
The destination is then published to its real carrier kind. Aggregate Copy
recursively observes fresh children, turns them into pending edges, and
publishes the fresh parent tree.

**PROVEN:** the aggregate certificate has two simultaneously live trees:

```text
2 direct roots
6 aggregate edges
8 transitive addressable ValueInstances
```

Every copied parent and child ID differs from its source counterpart. Releasing
one tree leaves the other independent.

### 8.1 Copy self-assignment discovery

RM-R1 initially detected a real retention-dependent ordering bug in
`value = value` for Copy-semantic aggregates: the destination/source slot was
retired before `RuntimeValueStore::copyValue` used the historical entry.

The executor now materializes the fresh Copy while the source borrow is valid,
ends the borrow, retires the old destination, and publishes the already-fresh
Copy at the same commit point. No host effect is reordered, trace freshness is
preserved, and Runtime IDs remain non-semantic.

**PROVEN:** the prior transition fails the borrow/owner invariant. The corrected
transition passes aggregate self-Copy, output, and trace tests in backend ON and
OFF builds.

## 9. Borrow proof

Borrow pins are not included in `current_owner_roots` or
`current_rooted_value_instances`. They can only attach to a value already
reachable from an owner or aggregate edge.

The source-read carrier begins `SourceRead`. A CallerRetains call transfers
that pin to `BorrowedSlot`; it does not add an owner. An evaluation temporary
passed CallerRetains keeps its evaluator owner and adds a bounded
`BorrowedSlot` pin. Frame teardown ends only that pin; the evaluator owner is
released afterward.

**PROVEN:** attempting to release the last owner while a borrow is active
causes a sticky verification failure. Owner transfer also rejects an active
borrow, forcing the call/assignment/staging code to end or transfer the borrow
first.

**MEASURED:** 10x12 borrow-pin high water is 3 while total minted exceeds
20.7 million. Final borrow pins are zero.

## 10. Aggregate-edge proof

Production preparation still proves the v0 tree discipline: recursive
by-value types are rejected; construction copies binding fields; evaluator
fields transfer once; recursive Copy creates fresh descendants; terminal field
reads return Copies; cleanup-bearing/exact aggregate fields are not supported.

RM-R1 chose the second permitted enforcement direction: explicit edge
accounting detects invalid low-level shapes in verification mode.

Before accepting an aggregate child edge, shadow accounting requires:

- child exists in active shadow state;
- child is not the new parent;
- the child appears once in the parent;
- the child is either unpublished/exclusive or has exactly one evaluator root;
- no active borrow or cleanup pin exists on a transferred child;
- the child has no existing parent.

Graph census checks edge reciprocity and visits every live node exactly once.
Thus sharing and cycles fail closed in explicit verification.

**PROVEN:** nested source aggregates and recursive Copy pass. A low-level
attempt to parent a Slot-owned child is rejected as illegal sharing/exclusive
ownership violation. Parent retirement removes only shadow edges and records;
the production store remains unchanged.

**NOT PROVEN for RM-R2:** the low-level production API itself is still open
when verification is disabled. RM-R2 must either close aggregate construction
authority or make equivalent edge validation part of the live-store mutation
boundary. General tracing GC is not justified.

## 11. Cleanup ordering proof

The cleanup ledger remains the sole semantic cleanup authority. Shadow cleanup
pins mirror addressability only; they do not create duties and are never
derived from root counts.

The certified sequence is:

```text
owning value is addressable
  -> ledger establishes duty
  -> shadow cleanup pin establishes
  -> owner/pin transfer keeps SAME duty and SAME ID
  -> ledger retires duty exactly once
  -> shadow cleanup pin retires
  -> dynamic payload releases
  -> owning root releases
```

**PROVEN:** cleanup-pin census equals active ledger duties at snapshots.
Releasing a root before cleanup-pin retirement fails. String tests preserve
exactly-once cleanup and empty final ledger. Exact-real release remains host
payload reclamation, not source cleanup.

Whole-engine exception/budget/cancellation close is deliberately different:
it clears shadow lifetime records because the engine/store domain is ending;
it does not synthesize source cleanup events.

## 12. Trace and history separation

`ReferenceTraceEvent` contains event kind and copied integer identities plus
carrier/symbol evidence. No trace consumer performs later
`RuntimeValueStore` lookup. Trace is therefore not a production root.

| Facility | Classification | RM-R1 treatment |
|---|---|---|
| `retainedIdentityCount` | test-only historical store population | unchanged |
| `payloadReleased` | test/debug cleanup certificate | unchanged |
| `contains` | live correctness plus historical tests | unchanged |
| `typeOf` | live runtime correctness; historical tests are test-only | unchanged |
| trace IDs | self-contained debug evidence | never rooted |
| `hostCallObserver` | test-only live inspection | unchanged |
| `finalInspector` | test-only historical inspection | unchanged |

RM-R2 migration must split:

```text
production live store: addressable StoredValues only
optional debug/test history: copied evidence explicitly requested by controls
```

ID non-reuse requires only monotonic `nextId_`; it does not require dead entry
lookup. RM-R1 does not silently redefine any historical API.

## 13. Shadow-accounting implementation

`RuntimeValueRootAccounting` is created only when
`ReferenceExecutionControls::rootAccountingEnabled` is true. Its active map
contains live and not-yet-published shadow records only. Shadow retirement may
erase a shadow record; it never calls store erase or releases a production
payload.

Reported counters are:

```text
total_minted                 retained_store_entries
current_owner_roots          current_evaluator_roots
current_slot_owner_roots     current_staging_roots
current_borrow_pins          current_cleanup_pins
current_aggregate_edges      current_rooted_value_instances
transitive_addressable_value_instances
current_orphan_minted_values active_cleanup_duties
high_water_owner_roots       high_water_borrow_pins
high_water_aggregate_edges   high_water_addressable_values
atomic_owner_transfers       partial_failure_values
unwind_retired_values        transition_count
```

Incremental counters are checked against a full shadow graph census at
observer points and normal completion.

The RM-R0 environment hook was not promoted to a permanent contract. It was
replaced for this gate by `DUALJ_RM_R1_ROOT_ACCOUNTING=1`, clearly marked
RESEARCH-ONLY in the tool. The supported test seam is C++
`ReferenceExecutionControls`; the environment hook should be removed before a
production freeze or replaced by an intentional diagnostic interface.

### 13.1 Complexity of the shadow model

Let `L` be currently addressable values plus a bounded unpublished prefix.

```text
shadow records           O(L)
owner/borrow transitions expected O(1) unordered-map access
full verification census O(L + edges), only at explicit snapshots
production store         still O(N), unchanged
```

This is not a promise about the future store container or lookup complexity.

## 14. Test certificates

### 14.1 Direct accounting tests

`RuntimeValueRootAccountingTest` covers:

- atomic Move across evaluator, slot, and staging;
- source-read to borrowed-slot pin transfer;
- nested aggregate construction and recursive fresh Copy;
- independent source/copy tree roots;
- String cleanup-pin ordering;
- owner release under active borrow rejection;
- illegal aggregate ownership rejection;
- unpublished orphan detection and partial rollback;
- partial recursive Copy after a deliberately invalid low-level payload
  release;
- normal and whole-execution close.

Latest result:

```text
RUNTIME_VALUE_ROOT_ACCOUNTING_PASS assertions=37
```

### 14.2 Executor certificates

The reference-execution helper runs its major Copy/Move/String/aggregate/control
tests with root accounting enabled. A dedicated stress program covers nested
unary/binary expressions, computed `if`/`while` conditions, assignment
overwrite, loop locals, staging, trace enabled/disabled, and budget unwind.

For 32 versus 4,096 bounded iterations, total minted grows by more than 100x
while owner/addressable high water is identical and below 16. The standalone
4,096 program measured:

```text
total_minted                  40,960
retained_entries              40,960
high_water_owner_roots        6
high_water_borrow_pins        3
high_water_addressable_values 6
final_addressable_values      0
final_orphans                 0
consistent                    1
```

The same executor certificate includes source-level partial aggregate
construction: a copied first field is rolled back when the second field
propagates an error alternative.

Latest core result:

```text
REFERENCE_RUNTIME_VALUE_PASS assertions=55
REFERENCE_EXECUTION_PASS assertions=508
```

### 14.3 Focused backend-ON matrix

All invoked targets passed:

```text
RUNTIME_VALUE_ROOT_ACCOUNTING_PASS assertions=32 (later focused rerun: 37)
REFERENCE_RUNTIME_VALUE_PASS assertions=55
REFERENCE_EXECUTION_PASS assertions=503 (later focused rerun: 508)
Result Alternatives v0: 199 assertions, 0 failures
LOOP_LOCAL_LIFETIME_EXECUTION_PASS assertions=64
STRING_STORAGE_LIFETIME_PASS assertions=120
REFERENCE_PRESENTATION_PASS assertions=100 failures=0
INTERPOLATION_EXECUTION_PASS assertions=85 failures=0
PRINT_EXECUTION_PASS assertions=87 failures=0
EXACT_VALUE_RUNTIME_PASS assertions=47062 failures=0
EXACT_CLASS_DOMAIN_EXECUTION_PASS assertions=95
TYPE_OBSERVATION_EXECUTION_TESTS_PASS assertions=43 failures=0
```

Broader backend-ON regression targets also passed: exact execution (91),
approximation execution (41), while initializer (10), readiness capability
provenance (73), readiness premise integrity (22), and Struct v0 S1–S5
(369/270/93/170/222 assertions).

### 14.4 Focused backend-OFF matrix

All invoked targets passed:

```text
RUNTIME_VALUE_ROOT_ACCOUNTING_PASS assertions=32
REFERENCE_RUNTIME_VALUE_PASS assertions=55
REFERENCE_EXECUTION_PASS assertions=503
Result Alternatives v0: 199 assertions, 0 failures
LOOP_LOCAL_LIFETIME_EXECUTION_PASS assertions=64
STRING_STORAGE_LIFETIME_PASS assertions=120
REFERENCE_PRESENTATION_PASS assertions=74 failures=0
INTERPOLATION_EXECUTION_PASS assertions=76 failures=0
PRINT_EXECUTION_PASS assertions=75 failures=0
TYPE_OBSERVATION_EXECUTION_TESTS_PASS assertions=37 failures=0
```

The corresponding broader backend-OFF approximation (29), while initializer
(10), readiness (72/22), and Struct v0 S1–S5 targets also passed. A final
focused backend-OFF rerun is recorded in the closing verification section.

## 15. Real 10x12 population and resource evidence

The repeated-run build-tree binary identity was:

```text
/home/mingqi-zhang/dev/projects/DualJ/build-release-f73i1/bin/dualj
SHA-256  473b54c5d82c9c0636e17f39f8462d207229d3df5be16ac37edd4af7bdf85617
Build ID f724b2885037eb969436a463fbf973d14b129c97
```

After the final partial-Copy rollback certificate was added and the executable
was rebuilt, its identity was re-verified and the shadow workload was rerun:

```text
SHA-256  bc4fa8d9f749cc2f9e2137cac5b47bae454d38ab864c6216399165f26fbf0ec8
Build ID c62d9d1f04d0b070fc0864391273185adda5e9c9
```

The protected source example was read/executed only; it was not modified.

Two default and two shadow runs completed normally. Scientific output was
identical across compared runs; only timing lines differed.

| Mode | execution time | total run time | wall | max RSS |
|---|---:|---:|---:|---:|
| default 1 | 33.435 s | 34.846 s | 35.05 s | 3,173,948 KiB (3,099.56 MiB) |
| default 2 | 21.821 s | 23.314 s | 23.53 s | 3,174,152 KiB (3,099.76 MiB) |
| shadow 1 | 37.432 s | 40.483 s | 40.70 s | 3,174,568 KiB (3,100.16 MiB) |
| shadow 2 | 37.848 s | 39.067 s | 39.26 s | 3,174,784 KiB (3,100.38 MiB) |
| final shadow | 38.068 s | 39.253 s | 39.44 s | 3,174,568 KiB (3,100.16 MiB) |

The first default timing is an environmental outlier relative to both the
second run and accepted historical range. These runs are an accounting-cost
record, not a benchmark conclusion or speed claim.

Both shadow runs reported exactly:

```text
total_minted                   20,709,562
retained_entries               20,709,562
high_water_owner_roots         3,535
high_water_borrow_pins         3
high_water_aggregate_edges     0
high_water_addressable_values  3,535
atomic_owner_transfers         1,888,346
partial_failure_values         0
final owner roots              0
final borrow pins              0
final cleanup pins             0
final aggregate edges          0
final addressable values       0
final orphan minted values     0
consistent                     1
```

**MEASURED:** historical store population is about 5,858 times the maximum
addressable population (`20,709,562 / 3,535`). The live set does not grow with
iteration history.

**MEASURED:** RSS is intentionally unchanged at approximately 3.1 GiB because
RM-R1 does not reclaim store entries. The shadow structure adds less than one
MiB at the measured peak; this is consistent with `O(L)` shadow state.

## 16. Remaining unknowns and RM-R2 risks

### PROVEN

- Every normally completing value in the exercised Reference execution paths
  is explained by one owner root or one aggregate edge.
- Every exercised transition balances at normal close.
- Move has no zero-root interval and preserves identity.
- Copy is fresh and aggregate Copy is recursively fresh.
- Borrow never contributes semantic ownership.
- Cleanup addressability precedes cleanup retirement and owner release.
- Trace does not root store values.
- The 10x12 live high water is bounded by its working set, not historical N.

### INFERRED

- With the current v0 tree invariant enforced at the live-store boundary,
  structured recursive retirement is sufficient; full tracing GC is not
  required.
- Keeping the existing ordered map initially is the smallest RM-R2 change.
  Actual live-store bounds would become `O(L)` and operations `O(log L)`.

### NOT PROVEN / deferred to RM-R2

- No production store entry has yet been erased; actual `O(L)` store memory
  and RSS reduction are not proven.
- The optional debug/history representation and migration of historical
  introspection APIs are not implemented.
- Low-level aggregate construction must become closed or equivalently
  validated when reclamation is active, not only in shadow verification.
- Actual recursive partial-Copy rollback must remove production prefix entries
  transactionally; RM-R1 only identifies them.
- RM-R2 must preserve whole-engine exception teardown without inventing source
  cleanup events.
- The dangerous 26x8 workload was not run and is not claimed fixed.

## 17. RM-R1 verdict and selected next gate

**RM-R1 verdict: GO.**

The success criterion is met in shadow mode:

- all normally live ValueInstances have an owner-root/aggregate-edge reason;
- transitions close without missing/double release;
- bounded loops show bounded live high water;
- aggregate descendants remain addressable through parent edges;
- Move is atomic and SAME-ID;
- Copy is fresh and independently rooted;
- borrow is not ownership;
- cleanup ordering is separate and balanced;
- observable source behavior is unchanged;
- no reclamation is enabled.

Exactly one next gate is selected:

**RM-R2 — Live RuntimeValueStore Reclamation.**

RM-R2 may consume this accounting model to erase dead live-store entries,
recursively retire exclusive aggregate trees, separate optional history, prove
retained entries `O(L)`, and run controlled RSS/time differentials. It must not
change semantic identity, Copy/Move, ownership, cleanup, trace, or presentation
laws.

## 18. Closing safety and verification record

At document drafting time:

- HEAD remained `2e8dd825440850554e9de11f3576798562e50fea`;
- no commit was created;
- no push was performed;
- no protected untracked WIP was modified or staged;
- the 26x8 workload was not run;
- `git diff --check` passed after implementation edits.

Final Release/backend-ON focused rerun:

```text
RUNTIME_VALUE_ROOT_ACCOUNTING_PASS assertions=37
REFERENCE_RUNTIME_VALUE_PASS assertions=55
REFERENCE_EXECUTION_PASS assertions=508
Result Alternatives v0: 199 assertions, 0 failures
LOOP_LOCAL_LIFETIME_EXECUTION_PASS assertions=64
STRING_STORAGE_LIFETIME_PASS assertions=120
REFERENCE_PRESENTATION_PASS assertions=100 failures=0
INTERPOLATION_EXECUTION_PASS assertions=85 failures=0
PRINT_EXECUTION_PASS assertions=87 failures=0
EXACT_VALUE_RUNTIME_PASS assertions=47062 failures=0
EXACT_CLASS_DOMAIN_EXECUTION_PASS assertions=95
TYPE_OBSERVATION_EXECUTION_TESTS_PASS assertions=43 failures=0
```

Final backend-OFF focused rerun:

```text
RUNTIME_VALUE_ROOT_ACCOUNTING_PASS assertions=37
REFERENCE_RUNTIME_VALUE_PASS assertions=55
REFERENCE_EXECUTION_PASS assertions=508
Result Alternatives v0: 199 assertions, 0 failures
LOOP_LOCAL_LIFETIME_EXECUTION_PASS assertions=64
STRING_STORAGE_LIFETIME_PASS assertions=120
REFERENCE_PRESENTATION_PASS assertions=74 failures=0
INTERPOLATION_EXECUTION_PASS assertions=76 failures=0
PRINT_EXECUTION_PASS assertions=75 failures=0
TYPE_OBSERVATION_EXECUTION_TESTS_PASS assertions=37 failures=0
```

Final repository audit:

```text
pwd       /home/mingqi-zhang/dev/projects/DualJ
branch    feat/dualj-0.0.3
HEAD      2e8dd825440850554e9de11f3576798562e50fea
binary    d09dc9482051a357535887a80b60fcf7cfb0f1e600ff20f87cc0c1134cada421
Build ID  5cb7eb16138fc721e78148b4ac0bcb81c091c3a2
```

Final `git diff --check` passed. A targeted source search found no
`RuntimeValueStore`/`values_` erase operation. Shadow-record erasure is the
only erasure introduced by RM-R1.
