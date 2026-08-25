# F7 fine-grained hotspot attribution (DualJ 0.0.2)

Status: F7-2 HOTSPOT ATTRIBUTION. Companion to
`DUALJ_F7_FRONTEND_SCALABILITY_BASELINE.md` (F7-0) and
`DUALJ_F7_PHASE_ATTRIBUTION.md` (F7-1). This document breaks the two
~10-second Full-KG black boxes (contract_formation, result_production)
into measurable components and names the proven fine-grained hotspot.

NO PERFORMANCE FIX HAS BEEN IMPLEMENTED. F7-2 only measures, counts, and
localizes. F7-3 has NOT started.

## 1. Starting point and methodology

- Starting commit: `1986c93` (F7-1: attribute frontend check phase costs).
- Primary configuration: Release exact-backend ON (same build tree family
  as F7-0/F7-1, gcc 15.2.0, Ninja, FLINT 3.6.0, LLVM 22.1.6).
- Instrumentation: opt-in counters via `DUALJ_PERF_DETAIL=1` (see F7-1
  doc section 2 for `DUALJ_PERF_TRACE`; F7-2 adds a SEPARATE detail
  level so coarse phase timing and fine-grained counters stay distinct).
- Linux `perf` is NOT available on this host (`perf_event_paranoid=4`,
  no supported events); all evidence below is counter/timer based. Kernel
  settings were not modified.
- Structural reductions are generated diagnostic programs labelled
  `PERFORMANCE_DIAGNOSTIC_ONLY`; they are source-valid but NOT physically
  meaningful, and are never presented as physics equivalents.

## 2. Instrumentation design (F7-2)

New header `include/DualJ/Tool/PerfDetail.h`: process-wide `std::uint64_t`
counters and per-phase wall-clock accumulators (monotonic
`steady_clock`), incremented only when `DUALJ_PERF_DETAIL` is non-empty
and not `"0"`. One summary emission per check:
`DUALJ_PERF_DETAIL <name>=<value>` records plus compact per-function
records (`component=contract|result function=<id> ...`). No per-node
stderr, no heap, no locks. Counters added:

- contract formation: `contract_functions`, `contract_flow_ns`,
  `contract_result_ns`;
- result production: `result_function_calls`, `result_node_visits`,
  `result_field_accesses`, `result_field_path_segments`,
  `result_field_world_examined`, `result_provenance_derives`,
  `result_provenance_examined`, `result_identifier_reads`,
  `result_call_sites`, `result_snapshot_calls`,
  `result_snapshot_examined`, `result_call_ns` (+ args/resolve/observe/
  kernel/result segment timers), `result_assign_ns`,
  `result_assign_retire_ns`;
- whole-program scans: `lexical_decl_scan_*`, `prepare_frame_scan_*`,
  `import_diag_scan_examined`;
- lexical linear lookups: `lexical_find_{scope,declaration,binding,
  callable,mathematical}_{calls,examined}`.

Modified production files: `lib/DualJ/Tool/DualJToolDriver.cpp`,
`lib/DualJ/Source/SourceCallableContractFormation.cpp`,
`lib/DualJ/Source/SourceResultProducer.cpp`,
`lib/DualJ/Source/SourceLexicalResolution.cpp` (4 files, +123/-19 at the
time of the main matrix; later extended to +~160/-40 with the segment
timers). All edits are guarded insertions; no algorithm, container,
traversal order, or semantic behavior changed.

## 3. Instrumentation overhead

Release ON, median of runs (detail disabled vs enabled):

- Full-KG 6x4 check: 20.12 s (off) vs 19.49 s (on) — within run-to-run
  noise; the counters do not measurably perturb the 19-second workload.
- heat 24x24 check (user time, 5 reps): 0.06 s (off) vs 0.06 s (on).

Overhead is below the 5% target and treated as noise.

## 4. Default-mode unchanged proof

Byte-compare between the F7-1 binary (built from `1986c93`, identical
flags) and the F7-2 instrumented binary, both `DUALJ_PERF_TRACE` and
`DUALJ_PERF_DETAIL` unset:

- `dualj check` on powers_of_two, typestate_observation_and_narrowing,
  an invalid source, a missing file, heat 24x24, and Full-KG 6x4:
  stdout, stderr, exit code BYTE-IDENTICAL.
- `dualj run` on heat 8x8: identical except the inherent wall-dependent
  `execution time:` line; stderr and exit code byte-identical.
- `DUALJ_PERF_DETAIL=0` and empty behave like unset (byte-identical).

## 5. Per-function attribution (Full-KG, Release ON)

Contract-phase per-function records (the `component=contract` records):

| function | body nodes | flow_ns | result_ns |
|---:|---:|---:|---:|
| 1-10 (helpers) | 10-126 | 41-217 µs | 45-460 µs |
| 11 (main) | 15565 | 41.4 ms | **10990 ms** |

**main() alone is 99.98% of the per-function result-analysis cost.** Its
15,565 nodes cost ~707 µs/node versus ~1 µs/node in the 3040-line heat
workload — a structural, not size, pathology.

## 6. Result production internal breakdown (Full-KG, Release ON)

Segment timers inside `Analyzer::analyzeCall` (sum over both result
runs; contract_result_ns covers one run):

| segment | time (both runs) | share |
|---|---:|---:|
| arguments | 31.2 ms | 0.3% |
| callee resolution | 2.4 ms | 0.0% |
| observations/caller state | 1.5 ms | 0.0% |
| call-site kernel | 1.5 ms | 0.0% |
| **post-kernel result section** | **18.48 s** | **~98% of one run** |

The post-kernel section is `recordAppliedCallEffect` (cheap) plus
`instantiateOwnedResult`. Only nominal-aggregate results enter the
aggregate branch of `instantiateOwnedResult`; scalar results take the
O(1)-ish `registerOwnedValue` path. The scalar/aggregate contrast inside
the SAME section is decisive:

| variant (400 call sites) | result-section time per call |
|---|---|
| scalar-returning calls | ~0.5 µs |
| Cell-aggregate-returning calls | ~2.7 ms |

## 7. PROVEN hotspot: aggregate call-result instantiation validates
quadratic well-formedness over full registry copies

`instantiateOwnedResult` -> `dualj::source::instantiateAggregateResultValue`
(`include/DualJ/Source/SourceResultInstantiation.h`) performs, for EVERY
call site whose result is an owned nominal aggregate:

1. full copies of `frame.values` (V), `frame.aggregateGraph` (M), and
   `frame.aggregateChildCleanup` (C) into `valuesView`/`graphView`/
   `childView` — O(V+M+C) element copies per call;
2. six validations over the copies, including
   `isValueRegistryWellFormed` (**O(V²)** nested scan,
   `include/DualJ/Semantics/SemanticState.h`) and
   `isAggregateRegistryWellFormed` (**O(M²)** nested scans,
   `include/DualJ/Semantics/AggregateValueSemantics.h`), plus
   `isAggregateRegistryTypeCoherent`, `isAggregateValueRegistryCoherent`
   (O(V*M)), child-cleanup well-formedness, and
   `isAggregateRegistryAuthoritativelyConsistent` (per-record schema
   re-derivation with allocations).

V, M, and C grow linearly with the number of aggregate-returning call
sites. Per-call cost is therefore O(state²), and the total is **O(n³)**
in the number of aggregate call sites. Every aggregate call site pays it
TWICE (once in the contract-formation per-function result analysis and
once in the production result analysis).

Measured confirmation (Release ON):

- `cell_abstract_100/200/400` (n aggregate calls inside structured
  control): 12.3 / 87.6 / 578.7 ms — x46.2 for x4 sites ≈ **n^2.8**,
  consistent with the O(n³) model.
- Scalar-returning equivalents: 0.27 / 0.46 / 0.81 ms — linear.
- Full-KG main (863 aggregate-returning call sites, larger state):
  ~9.4-11.0 s per result-analysis run; two runs ≈ the whole ~19 s check.

Classification: **PROVEN** (structural reduction ladder + segment timers
+ source-level quadratic validation loops + scalar/aggregate contrast).

## 8. Contract formation internal breakdown

Contract formation (9.7 s Full-KG) is NOT an independent pathology: its
time is the per-function result analysis it runs internally
(`analyzeDualJSourceFunctionResultImpl` per function, 10.99 s of the
11.0 s phase), which is the SAME Analyzer walk measured in section 6.
Its own flow analysis sub-cost is 42.5 ms. Contract formation therefore
carries ~half of the duplicated analysis of section 7.

## 9. Lookup scan counts (Full-KG, Release ON, both runs)

| helper | calls | elements examined | structure |
|---|---:|---:|---|
| lexical findDeclarationForBinding | 4578 | 1258368 | linear |
| lexicalDeclarationAt (Analyzer) | 860 | 194288 | linear |
| prepareFrame declarations scan | 22 | 9702 | linear |
| lexical findCallable | 317 | 1702 | linear |
| lexical findDeclaration | 284 | 5796 | linear |
| field-access inWorld values scan | 3824 | 9379304 | linear |
| snapshot cleanups | 22 | 141754 | linear |

All of these are linear and collectively account for only tens of
milliseconds — NOT the pathology. The frame binding lookup
(`findNamedBindingById`), flow-point lookup (`findFlowPoint`), and flow
fact lookup (`FlowStateArena::find`) are all O(1)/O(log n) and were
explicitly verified.

## 10. Traversal / revisit evidence

- Full-KG per run: 15,565 body-node visits in main; total node visits
  32,026 across two runs and 22 `analyzeFunction` calls (11 functions ×
  2 runs). Result analysis of each function body runs exactly twice
  (contract phase + production phase) — a documented duplication
  (STRONG EVIDENCE of duplicated frontend analysis, hypothesis D), but
  the *pathological multiplier* is the O(n³) instantiation of section 7,
  not the 2x duplication itself.
- No call-graph convergence loop exists in contract formation: each
  record is formed exactly once (`run()` iterates records once;
  recursive demand re-enters `formContract` per callee, still one
  formation per record). WEAKENED for Full-KG.
- Structured-control fixed points (`control_flow`) = 40.5 ms. WEAKENED
  for Full-KG (consistent with F7-1).
- Field accesses: 1912 per run in Full-KG vs 0 in the heat family; their
  linear container scans (9.4M iterations) cost tens of milliseconds.
  STRONG EVIDENCE they are NOT the main cost, contrary to an early
  working hypothesis.

## 11. Structural reduction ladder (Release ON, contract_result_ns)

| variant | structural delta | time |
|---|---|---|
| fields_100 -> fields_2000 | 800 -> 16000 field reads | 0.62 -> 24.0 ms (linear-ish) |
| functions_5 -> functions_50 | 5 -> 50 functions | 0.27 -> 1.35 ms (linear) |
| calls_50 -> calls_400 (scalar return) | 50 -> 400 call sites | 0.25 -> 1.07 ms (linear) |
| calls_50 -> calls_400 (Cell return) | 50 -> 400 aggregate call sites | 19.7 -> 5963 ms (**~n^3**) |
| cell_abstract_100 -> 400 | same inside a while (abstract flow mode) | 12.3 -> 578.7 ms (**~n^2.8**) |

One-variable-at-a-time transitions isolate the multiplier to
**aggregate-returning call sites**; adding structured control (abstract
flow mode) keeps the same pathology while making per-assignment costs
constant (assignments become flow-fact checks), further isolating the
call-result instantiation.

## 12. Hypothesis verdicts

- Repeated whole-program scan: WEAKENED (measured scans are linear and
  small, section 9).
- Repeated whole-function scan: STRONG EVIDENCE only as the 2x
  duplication; not the dominant multiplier.
- Linear lookup inside traversal: WEAKENED (all hot lookups are indexed
  or binary; linear ones are off the hot path).
- Call-graph convergence: WEAKENED (one formation per record; flow
  fixed points 40 ms).
- Duplicate source traversal (flow vs result producer): STRONG EVIDENCE
  of a 2x structural duplication; contributes a constant factor.
- Frame/binding scans: WEAKENED (O(1) side index).
- Flow snapshot querying: WEAKENED (binary/O(1)).
- Nested-region revisits: UNKNOWN but not needed to explain the data.
- **Aggregate call-result instantiation quadratic validation: PROVEN
  (section 7) — the dominant fine-grained hotspot.**

## 13. F7-2 conclusions

1. The ~19 s Full-KG check is PROVEN to be dominated by per-call-site
   aggregate result instantiation: full registry copies + quadratic
   well-formedness validation, O(state²) per call, O(n³) overall in
   aggregate-returning call sites, executed twice (contract formation +
   production result analysis).
2. Full-KG's 863 aggregate call sites vs the heat family's 0 explains
   the three-order-of-magnitude structural pathology.
3. contract_formation is NOT a separate pathology — it hosts one of the
   two runs of the same per-function result analysis.
4. All other hypotheses (linear lookups, fixed points, convergence,
   joins) are weakened or reduced to constant factors.

NO PERFORMANCE FIX HAS BEEN IMPLEMENTED. F7-3 has NOT started. The
hotspot and its exact mechanism are recorded above for human selection
of the first optimization.
