# RM-R0 — Runtime Value Retention and Reclamation Architecture Research

> **Historical record (RM-R4, 2026-09-01):** this document is preserved as
> the campaign's original retention research. Its descriptions of the
> pre-RM-R2 representation (execution-wide historical StoredValue
> retention, payload tombstones) describe a store that no longer exists:
> RM-R2 replaced it with live-store reclamation (O(L) retained
> population, no tombstones). Measured pre-RM-R2 evidence below remains
> valid as historical measurement, not as current behavior. See
> `DUALJ_RUNTIME_MEMORY_CAMPAIGN_CLOSURE.md`.

Status: **COMPLETE (research gate)**  
Date: 2026-09-01  
Verdict: **HOLD** on reclamation implementation  
Selected next gate: **RM-R1 — Runtime Value Root Accounting**

This is runtime scalability and host-lifetime research. It does not reopen F7
and does not change DualJ language semantics, ValueInstance identity,
TypeSemantics, ownership, cleanup, or observable program behavior.

## 0. Evidence vocabulary

- **PROVEN** — follows directly from current source or an executed certificate.
- **MEASURED** — observed in a named run with the named binary.
- **INFERRED** — follows from proven facts but was not directly instrumented.
- **NOT PROVEN** — no safe reclamation decision may depend on it yet.

## 1. Exact starting state

The required commands were run before any edit:

```text
pwd
/home/mingqi-zhang/dev/projects/DualJ

git branch --show-current
feat/dualj-0.0.3

git rev-parse HEAD
2e8dd825440850554e9de11f3576798562e50fea
```

The exact starting `git status --short` was:

```text
?? 1
?? docs/DUALJ_F7_3_RESEARCH_CONSTITUTION.md
?? docs/DUALJ_HPC_R0_BULK_DATA_EFFECTS_REPRESENTATION_MACHINE_EXECUTION_CONSTITUTION.md
?? examples/.dualj-reduction-20x20-fixed/
?? examples/.dualj-reduction-20x20/
?? examples/.dualj-scaling/
?? examples/dualj_reduction_benchmark_20x20.py
?? examples/dualj_reduction_benchmark_20x20_fixed.py
?? examples/dualj_scaling_benchmark.py
?? examples/exact_vs_newton_sqrt2.duj
?? examples/fdtd_2d_tez_dielectric_scattering_scalar24x24.duj
?? examples/float64_euler_decay.duj
?? examples/float64_logistic_map.duj
?? examples/float64_newton_sqrt2.duj
?? examples/fput_beta_nonlinear_chain_32.duj
?? examples/fullkg_probe_6x4.duj
?? examples/function_composition.duj
?? examples/gray_scott_2d_neumann_scalar24x24.duj
?? examples/gross_pitaevskii_2d_optical_lattice_scalar16x16.duj
?? examples/heaptrack.dualj.13956.zst
?? examples/heat_equation_2d_neumann_scalar24x24.duj
?? examples/heat_equation_2d_neumann_scalar24x24_zero_step.duj
?? examples/heat_equation_2d_scalar8x8.duj
?? examples/interpolation_showcase.duj
?? examples/lennard_jones_md_2d_periodic_16_particles_fixed.duj
?? examples/lorenz_rk4.duj
?? examples/lorenz_sensitivity.duj
?? examples/mandelbrot_ascii.duj
?? examples/nested_loop_coordinates.duj
?? examples/powers_of_two.duj
?? examples/print_vs_println.duj
?? examples/schwarzschild_equatorial_spinor_gpp_rabi_10x12.duj
?? examples/schwarzschild_full_kg_smoke_10x6.duj
?? examples/schwarzschild_full_kg_two_component_hartree_rabi_26x8.duj
?? examples/schwarzschild_lapse_nr_spinor_hartree_rabi_10x12.duj
?? examples/spinor_gpe_2d_rabi_optical_lattice_scalar12x12.duj
?? examples/spinor_gross_pitaevskii_poisson_rabi_2d_10x10.duj
?? examples/triangular_numbers.duj
?? examples/wave_equation_1d_scalar32.duj
```

All of those untracked paths are pre-existing protected WIP. None was edited,
deleted, staged, or added. In particular, no file under `examples/` was
modified. No clean/reset operation was performed.

The starting commit was the historical known HEAD, but this was established by
measurement rather than assumption. Its log subject is:

```text
F7-8R2: derive aggregate validation from world witness
```

### Compiler identity before resource measurement

The required explicit build-tree compiler was used:

```text
/home/mingqi-zhang/dev/projects/DualJ/build-release-f73i1/bin/dualj
dualj 0.0.2
ELF BuildID[sha1]=af09eb061ea0a8e145457e12b6c86f8e88d48f0b
SHA-256=5a0045284c9e90b5d66d9b50543f7cce9964c921b176668bfa87ae936adbde94
```

The build is Release with `DUALJ_EXACT_ALGEBRAIC_BACKEND=ON`.

## 2. Reproduced and retained problem evidence

### 2.1 Baseline real-workload reproduction

Command:

```text
/usr/bin/time -v \
  /home/mingqi-zhang/dev/projects/DualJ/build-release-f73i1/bin/dualj \
  etu=s run \
  examples/schwarzschild_lapse_nr_spinor_hartree_rabi_10x12.duj
```

Result:

```text
execution Normal
execution time: 22.906 s
total run time: 25.956 s
wall clock (/usr/bin/time): 26.42 s
maximum resident set size: 3,169,772 KiB = 3,095.48 MiB
exit status: 0
```

**MEASURED:** the real 10x12 scientific program reproduced the approximately
3.1-GiB peak while completing normally. The scientific snapshots printed by
the run were retained in the command output. No automated byte-for-byte output
diff was performed in RM-R0 because no reclamation prototype was implemented.

### 2.2 Established evidence accepted as input

The mission supplied the following evidence; RM-R0 did not spend resources
rediscovering it:

- sampled RSS is monotonic/near-linear, from 36.6 MiB near startup to
  approximately 3,099.7 MiB at completion;
- `RssFile` stays near 7 MiB, so growth is overwhelmingly anonymous;
- a bounded heaptrack sample attributes approximately 1,018,000 allocations
  and 122.16 MB peak consumption to `std::_Rb_tree` insertion of
  `RuntimeValueStore::StoredValue` through `mintScalar` and binary execution;
- the 26x8 Full-KG workload previously reached approximately 5,963,768 KiB
  anonymous RSS and triggered global OOM.

The dangerous 26x8 workload was **not run**.

## 3. Current RuntimeValueStore architecture

### 3.1 Physical representation

**PROVEN:** `RuntimeValueStore` owns one monotonically increasing
`nextId_` and one `std::map<uint64_t, StoredValue> values_`. Every mint path
increments `nextId_`, inserts one map node, and never erases it.

`StoredValue` contains immutable `SemanticType` and one of:

- embedded scalar payload;
- shared immutable aggregate payload containing child IDs;
- shared immutable String payload;
- embedded TypeInfo payload;
- shared immutable exact-real payload;
- `monostate`, used as a released tombstone.

Scalars and TypeInfo have no payload-release path. Aggregate/String release
and exact-real release replace the payload with `monostate` but retain the map
node, ID, type, and released state. Store destruction is the only operation
that removes map nodes.

### 3.2 Identity issuance is not historical lookup

The minimum fact required to prevent ID reuse is `nextId_`. The following are
separate questions:

| Concern | Minimum information after death |
|---|---|
| A. identity issuance history | high-water `nextId_`; no dead map entry |
| B. live ValueInstance lookup | full `StoredValue` while live only |
| C. payload/storage ownership | payload reference while a live identity/edge needs it |
| D. source cleanup obligation | active ledger record until semantic retirement |
| E. aggregate reachability | parent-to-child edge while parent is live |
| F. staged result reachability | staging carrier/root until caller adoption/discharge |
| G. borrowed/view reachability | active borrow carrier or structurally guaranteed owner |
| H. trace/debug history | event-carried evidence; optional history, never production authority |
| I. test-only introspection | explicit debug/test history or migrated API |
| J. semantic authority | none after the ValueInstance is dead |

**PROVEN:** no source-visible operation observes runtime ID numbering, host
addresses, map membership, allocation, or tombstones.

## 4. RuntimeValueInstanceId carrier census

The focused audit covered:

```text
include/DualJ/Runtime/ReferenceRuntimeValue.h
lib/DualJ/Runtime/ReferenceRuntimeValue.cpp
include/DualJ/Runtime/ReferenceExecutor.h
lib/DualJ/Runtime/ReferenceExecutor.cpp
include/DualJ/Runtime/ReferenceExecutionContext.h
lib/DualJ/Runtime/ReferenceExecutionContext.cpp
include/DualJ/Runtime/ReferenceProgramPreparation.h
lib/DualJ/Runtime/ReferenceProgramPreparation.cpp
include/DualJ/Runtime/ReferencePresentation.h
lib/DualJ/Runtime/ReferencePresentation.cpp
include/DualJ/Runtime/ExactValueConstruction.h
lib/DualJ/Runtime/ExactValueConstruction.cpp
focused Runtime unit tests and the historical Step-240/Step-241 runtime docs
```

Targeted searches found no `RuntimeValueInstanceId` carrier in
`ReferenceProgramPreparation.cpp`; preparation carries semantic types,
ownership plans, slots, result-transfer facts, and aggregate field indices,
not runtime identities.

| Carrier / consumer | What it holds or requires | Can outlive | Historical lookup after death? |
|---|---|---|---|
| `RuntimeValueStore::values_` key | ID plus type/payload | execution | Current implementation says yes; correctness does not |
| `ExecValue::id` | evaluator value plus `sourceSlot` borrow marker | expression; sometimes statement/result propagation/call | No |
| `StepOutcome::value` | `ExecValue` across structured control | statement, loop edge, early return, callable boundary | No |
| `ReferenceRuntimeSlot::value` | owned or borrowed frame carrier | expression, statement, overwrite, loop iteration; until slot/frame retirement | No |
| `ReferenceFrame::staging.value` | transferred/copy result carrier | callee cleanup and handoff to caller | No |
| `RuntimeAggregateValue::children` | strong parent-to-child ownership edges in production v0 | expression, statement, overwrite, loop, frame, staging, while parent lives | No after parent death |
| `ReferenceCleanupLedger::Obligation::value` | semantic cleanup duty identity | moves, overwrites, calls; until retirement; retired history bounded to 256 | No unbounded lookup; active duty must remain valid |
| call `vector<ExecValue> arguments` | evaluated argument temporaries/borrow aliases | later argument evaluation and complete callee call | No |
| construction `vector<RuntimeValueInstanceId> children` | not-yet-published parent ownership inputs | field evaluation until parent mint | No |
| field traversal `current` | borrowed child traversal cursor | one field-read expression | No |
| exact construction result `.instance` | newly minted temporary identity | construction/fork commit until evaluator adoption | No |
| presentation API parameter | ID requiring type and payload | print/interpolation call only | No |
| `ReferenceTraceEvent::{value,a,b}` | raw integer copies of IDs/carriers | returned trace can outlive engine/execution | Trace is self-contained; no store lookup is used |
| observer callbacks | const store/ledger views; tests may copy IDs | callback; tests can retain copied raw IDs across runs | Test-only requirement only |
| test vectors such as `committedIds` | raw IDs derived from trace | can outlive one execution and be reused against deterministic next execution | Test-only |

Lifetime classification by boundary:

- Expression: evaluator temporaries and borrow aliases.
- Statement: `StepOutcome`, slots, and aggregate trees can cross it.
- Assignment overwrite: the old destination ends only after RHS evaluation and
  a successful transactional commit; propagated failure preserves it.
- Loop iteration: ordinary loop locals are discharged on normal/continue/break
  edges; non-local slots survive; return delegates to frame teardown.
- Frame: owned slots end, borrowed slots cease borrowing, staged result survives.
- Aggregate parent: children survive exactly as long as the parent ownership
  edge, unless an independent fresh Copy exists.
- Result staging: the staged ID survives callee local retirement.
- Cleanup retirement: the payload must survive through cleanup; source cleanup
  history does not require the production value entry afterwards.
- Execution: only trace/test/debug artifacts and the current execution-wide
  store retention survive this far. Language correctness does not require it.

## 5. Live-root model

| Candidate root | Addressable entry? | ID? | Type? | Payload? | Lookup after death? |
|---|---:|---:|---:|---:|---:|
| PresentOwned slot | yes | yes | yes | yes | no |
| PresentBorrowed slot | yes during borrow | yes | normally validated statically, but runtime operations may query | yes | no |
| evaluation-owned `ExecValue` | yes | yes | yes | yes | no |
| read `ExecValue` with `sourceSlot` | source slot is the owner/root | yes | as required | as required | no |
| staged material result | yes | yes | yes | yes | no |
| active aggregate child edge | yes | yes | child type/payload | yes | no |
| active cleanup obligation | must not outlive an addressable value; safe accounting should hold a root until retirement | yes | cleanup policy is prepared, but cleanup payload may be needed | cleanup-bearing payload | no after retirement |
| call argument vector | yes for evaluation-owned temps; borrow alias for reads | yes | as required | yes | no |
| exact shared payload reference | payload lifetime only; it is not ValueInstance identity | no additional ID | type remains per live identity | shared immutable payload | no |
| trace event | no | copied raw ID | not currently | not currently | no |
| host/final inspector | not a production root | optional copied ID | only for tests | only for tests | optional history only |

**PROVEN:** active aggregate edges are roots even when no slot directly names a
child. **PROVEN:** `sourceSlot` distinguishes a binding read from an
evaluation-owned temporary at several existing discharge sites. **PROVEN:**
the current code has no central registry/count for all evaluator temporaries,
slot roots, staging roots, borrows, and aggregate edges.

The sound live set is the transitive closure of active carrier roots through
aggregate child edges. Cleanup obligations are a separate authority, but a
sound implementation must ensure their referenced value remains addressable
until the cleanup retirement completes.

## 6. Death-point matrix

`CONDITIONAL` means reclamation is allowed only after the named ownership
condition is checked. `UNKNOWN` points are implementation gaps and are not
authorized reclamation sites.

| Death point | Status | Finding |
|---|---|---|
| evaluation temporary after its consumer | **CONDITIONAL** | **PROVEN DEAD** only when `sourceSlot` is absent and it was not adopted/staged |
| intermediate statement tail | **CONDITIONAL** | `consumeEvaluationTemporary` correctly preserves binding reads; owned temp dies |
| explicit discarded result | **CONDITIONAL** | current call uses `consumeTemporaryOutcome` directly; a future erase must not erase a source-slot read |
| ordinary unary operand | **CONDITIONAL / unaccounted** | evaluation-owned operand dies; binding read remains; ordinary path does not discharge it |
| ordinary binary lhs/rhs after result mint | **CONDITIONAL / unaccounted** | owned operands die; binding reads remain; ordinary path does not discharge them |
| binary lhs when rhs propagates a result | **CONDITIONAL / unaccounted** | owned lhs is abandoned while execution may continue through propagation |
| `if` / `while` condition after Bool read | **CONDITIONAL / unaccounted** | computed condition dies; source-slot condition remains live |
| print/approx/interpolation argument/hole | **CONDITIONAL, handled** | code explicitly discharges evaluation-owned values and preserves reads |
| field-read base after fresh terminal Copy | **CONDITIONAL / unaccounted** | temporary aggregate base dies recursively; slot base remains live |
| aggregate construction successful | **STILL LIVE** | field values become child edges owned by live parent |
| aggregate construction later field propagates | **UNKNOWN without ownership accounting** | earlier field temporaries in the local child vector are abandoned before parent publication |
| earlier call arguments when a later argument propagates | **CONDITIONAL, handled** | earlier evaluation-owned arguments are discharged; reads remain |
| borrowed evaluation temporary after call returns | **PROVEN DEAD, handled** | arguments vector keeps it through call; it is discharged after borrow ends |
| statement-discarded result | **CONDITIONAL** | owned result dies; binding read does not |
| assignment/reinitialization old destination | **PROVEN DEAD on successful non-self commit** | RHS evaluated first; propagation leaves destination live; Move self-assignment preserves SAME ID |
| compound assignment old destination | **PROVEN DEAD on commit** | RHS propagation preserves destination; RHS temp accounting remains incomplete |
| increment/decrement old destination | **PROVEN DEAD on replacement** | new scalar is minted after reading old payload |
| loop-local normal back edge | **PROVEN DEAD** | `dischargeLoopLocals` retires present loop-local slots |
| continue edge | **PROVEN DEAD** | same explicit discharge before next condition |
| matching break edge | **PROVEN DEAD** | same explicit discharge before loop exit |
| early return from loop/body | **STILL LIVE until staging/frame teardown** | no loop discharge; frame teardown is the authority |
| owned frame slot at teardown | **PROVEN DEAD**, except moved/staged values already vacated or copied | current function releases exact/String but retains scalar/aggregate entries |
| borrowed frame slot at teardown | **borrow ends; ValueInstance may remain live elsewhere** | caller slot or argument temp is the owner/root |
| function parameter teardown | **same as owned/borrowed frame slots** | ownership form is prepared and explicit |
| staged Copy result | **STILL LIVE** | fresh result identity survives callee slot teardown |
| staged Move/Consume result | **STILL LIVE** | SAME identity; source carrier is vacated before teardown |
| caller adoption/discard of staged result | **CONDITIONAL** | adoption transfers root; discard ends it |
| aggregate parent death | **CONDITIONAL / needs child-edge accounting** | all exclusively owned descendants die recursively; never erase a child first |
| aggregate Copy | **source and copy both live** | fresh parent and recursively fresh children; partial-copy failure needs rollback ownership |
| String final-owner cleanup | **PROVEN DEAD after ledger retirement** | cleanup first, dynamic payload release second; no production tombstone is semantically required |
| exact-real temporary/slot death | **PROVEN at existing explicit points** | store shared reference may be dropped; another fresh identity may share payload |
| classification-domain reassignment | **PROVEN DEAD only after absorbable commit** | rejected/propagated outcome preserves old destination |
| failed construction/copy/commit before publication | **UNKNOWN for partially minted children** | validated production avoids several failures, but store API does not provide transactional rollback |
| `EngineFault` / budget exception unwind | **PROVEN host reclamation at whole-engine destruction; per-value retirement NOT PROVEN** | no normal execution continues; source cleanup behavior must not be invented |
| host callback throws | **whole-engine unwind** | translated to EngineFault; temporary/ledger per-value closeout is not a reusable normal death point |

This matrix is the reason a scalar-only erase patch is unsound: ordinary
evaluation currently relies on map retention to tolerate missing ownership
transitions at several paths.

## 7. Aggregate child lifetime

### 7.1 Production v0 shape

**PROVEN:** production-prepared aggregate ownership is tree-shaped:

1. preparation rejects by-value recursive struct cycles;
2. runtime-supported structs contain only supported scalars or recursively
   supported structs;
3. every supported struct is Copy with `requiresCleanup == false`;
4. a binding-read construction field is deep-copied before insertion;
5. an evaluation-owned field value transfers into exactly one new parent;
6. `copyValueRecursive` creates fresh child identities and then a fresh parent;
7. terminal field reads create a fresh Copy; they do not expose a child as a
   separately owned alias;
8. String and exact-real struct fields are currently rejected.

Thus a live parent keeps every descendant addressable, and parent retirement
can recursively retire its unique child tree. General tracing GC is not
required by current production semantics.

### 7.2 Enforcement gap

**PROVEN:** the public low-level `mintAggregate(type, children)` method does
not validate child existence, uniqueness, exclusive parentage, or acyclicity.
Test/embedding code can therefore fabricate shapes that production
preparation never produces. A structured recursive eraser must either:

- close/validate aggregate minting so the production tree invariant is an
  enforced runtime invariant; or
- use child-edge counts robust to sharing and reject cycles fail-closed.

This enforcement gap prevents RM-R0 from declaring an unconditional recursive
erase safe.

## 8. Trace, tombstone, and introspection audit

| Facility | Classification | Finding |
|---|---|---|
| `retainedIdentityCount` | **TEST-ONLY / historical documentation assumption** | tests assert intentional growth; not source-visible |
| `payloadReleased` | **TEST-ONLY / debug certificate** | used to prove String/exact release and double-release behavior |
| `contains` | **RUNTIME CORRECTNESS for live copy guard; TEST-ONLY historically** | live lookup needed; dead lookup not |
| `typeOf` | **RUNTIME CORRECTNESS / semantic observation for live values** | presentation, result typing, and typestate query live values; historical type lookup appears only in tests |
| trace events carrying IDs | **DEBUG/TRACE / TEST-ONLY** | events copy raw IDs and tests inspect them directly; trace code never resolves them through the store |
| `hostCallObserver` | **TEST-ONLY** | current tests sample store/ledger population; production controls omit it |
| `finalInspector` | **TEST-ONLY** | tests inspect post-cleanup state and historical release; production controls omit it |
| `ReferenceCleanupLedger` retired entries | **RUNTIME invariant aid, bounded history** | already separates active authority from at most 256 retired tombstones |
| historical “tombstone forever” text | **HISTORICAL DOCUMENTATION ASSUMPTION** | justified trace references, but trace does not perform lookup |

The historical records are not uniform requirements. Step 241 documents an
implementation choice that a lightweight tombstone survives forever, while
the earlier runtime-model constitution explicitly calls trivial Copy identity
proof-preservingly erasable and proposes inline trivial payloads. Neither text
makes dead production-store lookup observable DualJ semantics. Current source
and consumers, not the historical representation choice, control this gate.

The distinction is exact:

```text
ID must never be reused       => keep nextId_ monotonic
dead ID queryable forever     => optional history policy, not implied
```

Recommended migration:

- production `RuntimeValueStore` contains live addressable entries only;
- trace carries any evidence it needs directly (ID, event kind, carrier and,
  only if a certificate needs it, a copied semantic type/release fact);
- test/debug controls may request a separate history structure;
- that history may be bounded, or deliberately O(N) only when explicitly
  enabled;
- existing APIs must be renamed/split rather than silently changing the
  meaning of `retainedIdentityCount` or `payloadReleased`.

The ExactClassDomain test that replays deterministic committed IDs and asks
`payloadReleased` at final inspection can instead certify cleanup/reclamation
from self-contained events, or enable explicit debug history. It is not a
language-semantic requirement.

## 9. Cleanup versus reclamation

**PROVEN:** `requiresCleanup` is projected from TypeSemantics and is the only
authority for source/runtime cleanup obligations. It is not a host-memory
reachability oracle.

Correct ordering for cleanup-bearing values is:

```text
last semantic owner reached
  -> perform/retire the cleanup obligation exactly once
  -> emit cleanup evidence if enabled
  -> remove the carrier/root
  -> reclaim host payload and live-store entry when no liveness edge remains
```

Cleanup-free scalar/aggregate/exact identities still require host reclamation.
Conversely, retaining a debug tombstone does not mean a cleanup obligation is
active. The cleanup ledger already demonstrates a bounded architecture:
active duties plus a 256-entry retired diagnostic window, while trace history
is separate.

## 10. Complexity model: N versus L

Let:

- `N` = all ValueInstances ever minted in the execution;
- `L` = currently live/addressable ValueInstances, including aggregate
  descendants.

### 10.1 Current architecture

| Operation/resource | Current bound |
|---|---:|
| retained `StoredValue` memory | `O(N)` |
| mint/map insertion | `O(log N)` |
| lookup / `contains` / `typeOf` / payload access | `O(log N)` |
| payload release to tombstone | `O(log N)`; node remains |
| aggregate Copy of `K` nodes | `O(K log N)` plus recursion |
| `liveStringPayloadCount` / RM-R0 population scan | `O(N)` |
| trace when enabled | `O(E)` events, independently of store |
| trace when disabled | zero event growth |

The cleanup ledger is not the dominant structure: active operations scan
`O(A + min(retired,256))`, where `A` is active obligations.

### 10.2 Recommended target model

Retain the current map initially, but let it contain only live values:

| Operation/resource | Target bound |
|---|---:|
| production `StoredValue` memory | `O(L)` |
| mint/map insertion | `O(log L)` |
| live lookup | `O(log L)` |
| recursive tree retirement of `K` descendants | `O(K log L)` with current map |
| monotonic issuance | `O(1)` state, independent of `N` entries |
| optional debug history | bounded, or explicit `O(N)` only when requested |

RM-R0 does not promise O(1) lookup and does not recommend a container rewrite.

## 11. Population instrumentation and measurement

RM-R0 added a read-only `RuntimeValueStorePopulation` snapshot. It counts
physical store entries by payload alternative, tombstones, aggregate edges,
and `nextId_ - 1`. It is explicitly non-semantic and is never consumed by
execution. The CLI installs a final inspector and prints the snapshot only
when:

```text
DUALJ_RM_R0_POPULATION_REPORT=1
```

Default production behavior is unchanged.

Instrumented compiler identity for the first population run:

```text
ELF BuildID[sha1]=ba8ad4382480256e76bab5a5e2120a4863c77bac
SHA-256=253c056490beea8b5991f0a50a799f4cbc5dfe75518ddf9c01970ec9ca22543a
```

The second instrumented build adds only entry-slot-capacity reporting:

```text
ELF BuildID[sha1]=5a69e666c892babbce4321f727c3ccc06e64f221
SHA-256=0caf2e056386d43bcfc4705d324a19b95ab40c750a3390dafe83143a574acb3a
```

### 11.1 Real workload population

Both instrumented 10x12 runs produced exactly:

```text
total_minted=20,709,562
retained_entries=20,709,562
retained_scalars=20,709,451
retained_aggregates=0
retained_strings=0
retained_type_info=0
retained_exact=0
released_tombstones=111
aggregate_child_edges=0
entry_slot_capacity=3,530
```

**MEASURED:** `retained_entries == total_minted` exactly. 99.99946% of
retained entries are scalar payload entries. The 111 remaining entries are
released tombstones.

**PROVEN:** the source has one callable (`main`) and the prepared entry has a
fixed 3,530-slot capacity. It contains no runtime aggregate in this run.

**INFERRED from proven structure:** during execution, slot roots are bounded by
3,530 and evaluator temporaries are bounded by the finite prepared expression
nesting/control stack, not by loop iteration count. Yet 20.7 million entries
remain. The retained population is therefore execution history, not the live
root closure.

**NOT PROVEN / deliberately deferred:** an exact high-water count for all
simultaneously active evaluator temporaries, borrows, staging roots, and
aggregate edges. Obtaining and enforcing that number is the selected RM-R1
gate rather than a fact guessed by RM-R0.

### 11.2 Resource repetitions

| Binary/run | Outcome | Execution | Total | Wall | Max RSS |
|---|---|---:|---:|---:|---:|
| original baseline | Normal | 22.906 s | 25.956 s | 26.42 s | 3,169,772 KiB |
| instrumented population 1 | Normal | 19.371 s | 20.428 s | 20.60 s | 3,174,112 KiB |
| instrumented population 2 | Normal | 20.987 s | 22.183 s | 22.39 s | 3,174,092 KiB |

The two instrumented peak RSS values differ by only 20 KiB. The approximate
whole-process ratio is 157 bytes of RSS per retained identity at this scale;
this is not asserted as `sizeof(StoredValue)` or allocator-node size.

No performance conclusion is drawn from the timing spread: the first run had
12,182 major faults under initial memory pressure, the later run had warm
filesystem state, and no reclamation implementation exists to compare.

## 12. Candidate architectures

| Candidate | Evaluation |
|---|---|
| A. erase dead store entries; monotonic `nextId_` | **Required target behavior, but HOLD until roots/death are accounted.** Erase alone is not an architecture. |
| B. compact tombstones separate from live values | Useful only for explicit test/debug history; not needed for production non-reuse. |
| C. bounded debug/history side structure | **Recommended.** Mirrors the cleanup ledger precedent and removes test history from production liveness. |
| D. reference/root counting | **Recommended gate.** Counts carrier roots and aggregate edges; current v0 has no production cycles. |
| E. structured recursive aggregate reclamation | **Required component after ownership proof.** Sound for enforced production trees. |
| F. generation/arena live storage | Rejected for RM-R1: whole-execution arenas remain `O(N)`; iteration/frame arenas cannot be chosen safely until escape/root facts exist. |
| G. dense identity-indexed storage | Rejected as first step: monotonic IDs plus holes still retain `O(N)` index space or require another indirection/generation design. |
| H. full tracing GC | Rejected for current v0: no production aggregate cycles or shared child identities require it; it adds unnecessary global tracing and pause machinery. |

## 13. Rejected fixes and why

- **Scalar-only erase:** misses aggregate descendants, staging, borrows,
  propagation paths, and cleanup ordering.
- **Erase from `consumeTemporaryOutcome` unconditionally:** a discarded/read
  `ExecValue` can name a still-live source slot.
- **Erase at lexical binding end only:** ValueInstance lifetime crosses moves,
  staging, borrows, and aggregate ownership.
- **Treat `requiresCleanup == false` as dead:** cleanup authority says nothing
  about liveness.
- **Keep all compact tombstones forever:** bounds payload size but still stores
  `O(N)` map nodes and preserves `O(log N)` operations for a test-only history.
- **Rely on `shared_ptr` payload counts alone:** exact payload sharing is not
  ValueInstance liveness; scalars are embedded and aggregate edges are IDs.
- **Immediate general GC:** production ownership is acyclic and structured;
  current evidence does not justify it.
- **Change map to vector/unordered_map:** changes constants, not `O(N)`
  retention, and is outside the first lifetime gate.
- **Reuse IDs:** violates the frozen no-reuse requirement and is unnecessary.

## 14. Minimum sound architecture recommendation

The minimum sound production architecture is:

1. keep a monotonic, never-reused `nextId_` independent of store membership;
2. keep full `StoredValue` entries only for addressable live ValueInstances;
3. introduce explicit non-semantic ownership/root accounting for:
   evaluation-owned temporaries, owned slots, borrowed slots, call argument
   temporaries, staging, and aggregate child edges;
4. make Move transfer a root/owner token without changing ID; make Copy mint a
   fresh identity/tree;
5. make aggregate child edges strong and recursively retire the child tree
   only after the parent edge dies; enforce or validate the tree invariant;
6. keep an active cleanup obligation rooted/addressable until semantic cleanup
   retirement, then allow host reclamation; never derive cleanup from root
   counts;
7. erase the live-store entry when the last addressability edge is removed;
8. store trace evidence directly in trace events and move historical
   introspection to an explicit debug/test history policy;
9. retain `std::map` for the first reclamation gate so lifetime correctness is
   measured independently of container choice.

An implementation may realize accounting with move-only owner tokens plus
scoped borrow guards, or with explicit root/edge counts. RM-R1 must select and
prove one mechanism. Raw hand-written calls at a subset of death sites are not
sufficient.

## 15. Exact next implementation gate

Selected gate: **RM-R1 — Runtime Value Root Accounting**.

RM-R1 completion criteria:

1. enumerate and instrument every root/edge transition without erasing entries;
2. assert balanced root acquisition/release for temporaries, slots, borrows,
   staging, calls, early returns, break/continue, and exception propagation;
3. enforce or fail-closed validate aggregate child ownership and transactional
   copy/construction rollback;
4. prove cleanup-bearing values stay addressable through cleanup retirement;
5. report total minted, current roots, transitive live values, aggregate edges,
   active duties, and high-water live population on bounded tests and 10x12;
6. preserve self-contained trace evidence and define the explicit migration of
   `retainedIdentityCount` / `payloadReleased` historical tests;
7. select **RM-R2 — Live RuntimeValueStore Reclamation** if and only if those
   shadow-accounting certificates pass; RM-R1 itself must not erase entries or
   recursively reclaim aggregate payloads;
8. leave pre/post reclamation output, status, identity, cleanup,
   backend-OFF/ON, repeated time, RSS, and population differentials to RM-R2.

## 16. Risks and unresolved questions

- **NOT PROVEN:** exact peak evaluator-temporary root count for the scientific
  workload. RM-R1 must measure it.
- **NOT PROVEN:** whether move-only owner tokens or numeric root counts yield
  the smaller auditable change; both can satisfy current semantics.
- Low-level aggregate minting does not enforce the production tree law.
- Partial recursive Copy and partial aggregate construction need transactional
  rollback before erasure can be fail-closed without orphans.
- Ordinary unary/binary/condition/field-base temporary retirement is not
  centralized today.
- EngineFault/budget unwind destroys the whole store, but a future continuing
  error protocol must not inherit assumptions from whole-engine teardown.
- Trace memory itself is `O(E)` when explicitly enabled. This is acceptable
  debug cost but must remain disabled by default and separate from live store.
- `finalInspector` historically observes tombstones. Its API/history policy
  must be migrated explicitly, not silently redefined.
- The current `RuntimeValueStore` comment says the store is immutable after
  population and owns every value for execution. That historical representation
  statement must be revised only when RM-R2 implements live-entry erasure;
  RM-R1 is shadow accounting only and frozen language laws remain unchanged.

## 17. Verdict

**RM-R0 verdict: HOLD.**

Do not implement reclamation by guessed erase sites. The root cause is proven:
monotonic identity issuance was implemented as execution-wide `StoredValue`
retention, producing `O(N)` map population and approximately 3.1 GiB RSS for
20.7 million mostly scalar historical entries. The minimum required state
after a dead ValueInstance is normally only monotonic issuance history plus
explicit optional debug evidence; it is not a production map entry.

Proceed only to **RM-R1 — Runtime Value Root Accounting**. Once root/edge
balance, aggregate ownership, cleanup ordering, and history separation are
certified, the production store can be bounded by `L` without changing
semantic identity.

## 18. Verification record

### Release/backend-ON focused targets

Ten custom targets were invoked and all passed. Eleven result lines follow
because `check-dualj-reference-execution` intentionally runs both the low-level
RuntimeValueStore executable and the reference-execution executable. This
corrects the apparent 10-target/11-result bookkeeping mismatch:

```text
REFERENCE_RUNTIME_VALUE_PASS assertions=55
REFERENCE_EXECUTION_PASS assertions=472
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

### Debug/backend-OFF focused targets

All passed:

```text
REFERENCE_RUNTIME_VALUE_PASS assertions=55
REFERENCE_EXECUTION_PASS assertions=472
Result Alternatives v0: 199 assertions, 0 failures
LOOP_LOCAL_LIFETIME_EXECUTION_PASS assertions=64
STRING_STORAGE_LIFETIME_PASS assertions=120
REFERENCE_PRESENTATION_PASS assertions=74 failures=0
INTERPOLATION_EXECUTION_PASS assertions=76 failures=0
PRINT_EXECUTION_PASS assertions=75 failures=0
TYPE_OBSERVATION_EXECUTION_TESTS_PASS assertions=37 failures=0
```

`git diff --check` passed after instrumentation edits. No reclamation behavior
was implemented, no commit was created, and no push was performed.
