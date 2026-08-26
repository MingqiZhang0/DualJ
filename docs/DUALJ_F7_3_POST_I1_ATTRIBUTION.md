# DUALJ F7-3I2 — Post-I1 Aggregate Instantiation Re-Attribution

Gate: F7-3I2 (attribution/measurement only). Branch `feat/dualj-0.0.3`.
**No optimization was performed.** The only production changes are opt-in
instrumentation; the only other change is this document.

Evidence labels: **PROVEN** (read from source / byte-verified),
**MEASURED** (terminal-backed benchmark data), **INFERENCE** (derived from
measured facts), **HYPOTHESIS** (plausible, unproven), **UNKNOWN**.

---

## 1. Git truth

**PROVEN** (recorded in rescue directory
`~/dev/tmp/dualj-f7-3i2-20260826-101617/`; SHA-256 checksums of every
untracked file in `untracked-sha256.txt`, tar archive
`untracked-wip.tar.gz`):

- Starting HEAD: `a933543aaf6961180d11a3bbd08053af1b3cfef4`
  (F7-3I1), branch `feat/dualj-0.0.3` — matches the expected start.
- Tracked tree clean at start (`diff.txt`, `diff-cached.txt` are 0-byte).
- 94 untracked files, all pre-existing protected WIP; none added,
  modified, moved, renamed, formatted, deleted, or committed. The
  untracked set after all work is byte-identical to the start set
  (diff of sorted lists: empty) and every checksum still verifies.
- One worktree only.
- Forbidden commands used: **zero**.

## 2. Frozen I1 result (input, not re-derived)

From F7-3I1 (commit `a933543`): QV3-01..QV3-05 replaced with
exact-equivalent O(S log S)-class implementations; QV3-06..QV3-10 and
everything else untouched. Differential oracle: 50 hand-written worlds,
12,000 deterministic generated worlds, 72,000 predicate comparisons,
0 mismatches. Full-KG (`examples/fullkg_probe_6x4.duj`, Release):
18.83 s frozen pre-I1 baseline → 0.80 s wall / 0.67 s user post-I1
(≈23.5×). Post-I1 flat ladder exponent ≈ 1.95.

**I1 correctness was not re-opened.** The equivalence oracle was re-run
after this gate's instrumentation and still passes with identical counts
(section 13).

## 3. Instrumentation design

**Existing infrastructure census (PROVEN):** `include/DualJ/Tool/PerfDetail.h`
(F7-2) provides `PerfDetail::enabled()` (opt-in via `DUALJ_PERF_DETAIL`,
non-empty and not `"0"`), an enabled-guarded RAII `Timer`, and
process-wide `static inline std::uint64_t` counters emitted by
`emitSummary()` (called from `lib/DualJ/Tool/DualJToolDriver.cpp:266`).
All F7-2 counters (`contractFlowNs`, `resultCallResultNs`, lexical
counters, …) are still wired and active. `DUALJ_PERF_TRACE` /
`PerfTrace.h` also still exist. **No new tracing system was created**;
the F7-2 `PerfDetail` class was extended.

**New counters/timers (all in `PerfDetail`, all opt-in):**

- Region timers: `aggregate_instantiation_total_ns`,
  `aggregate_prepare_ns`, `aggregate_prospective_copy_ns`,
  `aggregate_qv01_ns` … `aggregate_qv06_ns`, `aggregate_commit_ns`.
- Second-level prepare timers: `aggregate_schema_derive_ns`,
  `aggregate_formation_ns`, `aggregate_freshness_value_ns`,
  `aggregate_freshness_graph_ns`.
- Work counters: instantiation calls, minted identities, per-view copy
  volumes (values / graph records / child edges / cleanup obligations),
  per-validator sort volumes and lookup counts, freshness call/examined
  counts, minted/emitted dedup scan lengths.
- New helpers: `PerfDetail::count(counter, n)` (no-op when disabled) and
  `PerfDetail::timeBool(accumulator, fn)` — times a boolean predicate,
  evaluating the callable exactly once and only when invoked.

**Short-circuit preservation (PROVEN by construction):** the production
chain `!qv01 || !qv02 || …` was rewritten as
`bool valid = timeBool(qv01); if (valid) valid = timeBool(qv02); …`.
A validator is evaluated iff all earlier validators accepted — identical
to the `&&` chain. Malformed worlds that fail early skip later
validators in both instrumented and uninstrumented builds.

**Instrumentation points (PROVEN):**

- `include/DualJ/Source/SourceResultInstantiation.h` —
  `instantiateAggregateResultValue`: total (RAII scope), prepare (the
  `detail::instantiateAggregate` call), prospective copy (the three view
  constructions), qv01..qv06 (one `timeBool` each), work counters.
  `detail::instantiateAggregate`: schema-derive timer, formation timer,
  per-mint freshness `timeBool`s (value + graph) preserving the original
  `!A || !B` short-circuit, minted/emitted dedup scan-length counters.
- `lib/DualJ/Source/SourceResultProducer.cpp` — `instantiateOwnedResult`:
  commit timer around the values-insert / graph-append /
  child-cleanup-append / provenance-dedup block only.
- `include/DualJ/Tool/PerfDetail.h` — counters, helpers, `emitSummary`
  records.

No semantic statement was touched. `isFreshValueInstanceId`,
`isFreshInAggregateGraph`, the validators, `formAggregateValue`, schema
derivation, the transaction boundary, and diagnostics are byte-identical
to I1. Disabled cost: one predictable branch per region; no clock reads,
no output.

**Counter semantics notes:**

- Freshness "examined" counts are exact on the success path: a fresh
  identity is never present, so every scan runs to completion. (Failure
  paths abort the whole instantiation and do not occur in the benchmark
  worlds.)
- `aggregate_emitted_dedup_examined` is a scan-length upper bound: the
  nested-identity second occurrence exits the dedup loop early.
- `aggregate_qv06_fields_compared` assumes the success path (every child
  edge compared positionally), which holds for all benchmark worlds.
- QV3-07 graph-freshness examines records *and* children; the counter
  records the record count. Children examined ≈ calls × E_old (E_old
  derivable from the copy counters: `aggregate_child_edges_copied`
  ÷ calls − new edges per call). **INFERENCE** for the children part.

## 4. Tracing-overhead validation (MEASURED)

Same Release binary (`build-release-f73i1`, `CMAKE_BUILD_TYPE=Release`,
`DUALJ_EXACT_ALGEBRAIC_BACKEND=ON`, gcc 15.2.0, Ninja; the I1 tree,
rebuilt in place with instrumentation), identical command shape, 6
interleaved A/B pairs each (off,on,off,on,…):

| workload | trace OFF median wall | trace ON median wall | overhead |
|---|---|---|---|
| Cell ladder n=800 | 1.81 s | 1.82 s | **+0.6 %** |
| Full-KG 6x4 | 0.59 s | 0.60 s | **+1.7 %** |

Both below the 5 % trust threshold. A prior non-interleaved batch
comparison showed a spurious +11.8 % at n=800; interleaving proved that
to be batch drift, not instrumentation (within-batch spread 1.75–2.15 s
exceeds any instrumentation effect). Theoretical cross-check: ~29k
`steady_clock` read pairs per n=800 run ≈ 1 ms ≈ 0.05 %. **MEASURED +
INFERENCE: instrumentation does not distort the attribution.**

Trace-off output stability (PROVEN): 6 representative programs
(`check` powers_of_two / invalid / fullkg_probe_6x4 / cell_calls_100,
`run` struct_rectangle / first) — stdout, stderr, and exit codes
byte-identical to the pre-instrumentation I1 binary, except the
`run` cases' inherent wall-clock `execution time:` line (known
wall-dependent since F7-2). Baselines archived in the rescue directory
under `traceoff-baseline/`.

## 5. Benchmark workload definitions

- **Flat aggregate ladder** (n = 100, 200, 400, 800): the F7-3I1
  reconstructed generator (`gen_ladder.py`), archived with the exact
  workloads in the rescue directory (`dualj-f73i1-bench/`). One
  `struct Cell { Float64 a, b, c, d }`, one `makeCell(Float64) -> Cell`,
  `main` performs n aggregate-returning call sites and accumulates all
  results. **PERFORMANCE_DIAGNOSTIC_ONLY, not physics.**
- **Full-KG**: the tracked `examples/fullkg_probe_6x4.duj` (863
  aggregate-returning call sites per F7-2; 748 measured instantiation
  invocations, see section 9).
- Nested-aggregate ladder: **not run** — the flat ladder + Full-KG
  already give decisive per-component attribution; the nested worst case
  belonged to the old QV3-02d walk, which I1 removed.
- Protocol: Release, 1 warmup + 3 measured runs per rung, medians
  reported; GNU time 0.01 s wall granularity (user time used where
  sub-0.1 s).

**F7-2/I1 comparability caveat (explicit):** the frozen F7-2 Cell-ladder
numbers came from a generator that is no longer tracked; the I1/I2
ladder uses the reconstructed four-Float64 Cell workload, and some
frozen F7-2 figures were internal phase timings rather than wall/user of
the same metric. The strict evidence is therefore (a) scaling behavior
~n^2.8–3 pre-I1 vs ~n^1.95 post-I1 on the reconstructed family, and
(b) the SAME tracked Full-KG source: 18.83 s → 0.80 s. The Cell-400
5963 ms → 0.50 s contrast is **not** a strict A/B measurement.

## 6. Flat-ladder raw timings (MEASURED; trace OFF; `dualj check`)

| n | wall runs (s) | user runs (s) | median user |
|---|---|---|---|
| 100 | 0.10 / 0.10 / 0.10 | 0.02 / 0.03 / 0.03 | 0.030 |
| 200 | 0.20 / 0.20 / 0.20 | 0.11 / 0.11 / 0.11 | 0.110 |
| 400 | 0.50 / 0.50 / 0.50 | 0.48 / 0.48 / 0.46 | 0.480 |
| 800 | 1.90 / 1.90 / 1.90 | 1.85 / 1.84 / 1.83 | 1.840 |

Identical to the I1 ladder within noise (same generator, same machine) —
instrumentation-off behavior unchanged. Log-log exponent (user,
n=100..800): **1.99**. (50-rung below timer resolution, not re-used.)

## 7. Full-KG raw timings (MEASURED; trace OFF)

3 runs: wall 0.70 / 0.70 / 0.60 s, user 0.62 / 0.59 / 0.58 s
(bench harness, includes wrapper overhead); interleaved pure-shape
median wall 0.59 s. Consistent with I1's 0.80 s wall measurement
(different harness shape); the trace-off behavior is unchanged.

## 8. Per-component attribution (MEASURED; trace ON, median of 3, ms)

| component | n=100 | n=200 | n=400 | n=800 | Full-KG |
|---|---|---|---|---|---|
| total (inside instantiateAggregateResultValue) | 15.27 | 58.87 | 228.65 | 961.99 | 378.95 |
| prepare (recursive delta construction) | 0.83 | 2.43 | 8.46 | 39.02 | 35.44 |
| prospective copy (QV3-10) | 1.37 | 4.51 | 16.76 | 72.42 | 32.28 |
| qv01 | 0.69 | 2.70 | 10.84 | 47.70 | 30.17 |
| qv02 | 2.05 | 8.17 | 32.32 | 131.76 | 41.84 |
| qv03 | 2.14 | 9.76 | 40.79 | 176.67 | 43.05 |
| qv04 | 6.40 | 25.23 | 95.86 | 391.14 | 159.43 |
| qv05 | 0.01 | 0.02 | 0.03 | 0.07 | 0.03 |
| qv06 | 1.27 | 5.07 | 19.59 | 89.77 | 30.72 |
| commit (caller-side) | 0.38 | 1.40 | 5.50 | 24.25 | 21.58 |
| residual (total − above, excl. commit) | 0.52 | 0.97 | 3.99 | 13.45 | 5.99 |

Reconciliation: residual is 1.4–3.4 % of total at every rung —
prepare + copy + qv01..06 + commit + small residual ≈ total, as required.

Shares of aggregate-internal total at n=800 (Full-KG): qv04 40.7 %
(42.1 %), qv03 18.4 % (11.4 %), qv02 13.7 % (11.0 %), qv06 9.3 %
(8.1 %), copy 7.5 % (8.5 %), qv01 5.0 % (8.0 %), prepare 4.1 % (9.4 %),
qv05 ≈ 0 %, residual 1.4 % (1.6 %).

Share of total `dualj check` user time: aggregate instantiation
(internal total + commit) ≈ 53.6 % at n=800 (986 ms of 1840 ms) and
≈ 68 % on Full-KG (401 ms of ~590 ms). The remainder is work outside
`instantiateAggregateResultValue` (double contract/result analysis,
flow analysis, scalar lanes — candidate H), **not measured further in
this gate**.

Second-level prepare breakdown (MEASURED, ms):

| sub-component | n=100 | n=200 | n=400 | n=800 | Full-KG |
|---|---|---|---|---|---|
| freshness value scans (QV3-07) | 0.23 | 0.78 | 3.07 | 15.25 | 19.21 |
| freshness graph scans (QV3-07) | 0.28 | 1.01 | 3.80 | 19.80 | 13.24 |
| formation gate (QV3-09) | 0.05 | 0.12 | 0.29 | 0.80 | 0.57 |
| schema derivation (QV3-09) | 0.02 | 0.04 | 0.09 | 0.26 | 0.14 |
| prepare residual (mint, dedup, pushes) | 0.25 | 0.47 | 1.22 | 2.90 | 2.27 |

Within prepare, QV3-07 freshness is ~90 % at n=800; QV3-08 dedup and
QV3-09 formation/schema are negligible (counter volumes confirm:
16,000 dedup examinations vs 35.2M value-registry freshness
examinations at n=800).

## 9. Work counters (MEASURED, median of 3)

| counter | n=100 | n=200 | n=400 | n=800 | Full-KG |
|---|---|---|---|---|---|
| instantiation calls | 200 | 400 | 800 | 1600 | 748 |
| minted identities | 1000 | 2000 | 4000 | 8000 | 6732 |
| value records copied | 110,100 | 440,200 | 1,760,400 | 7,040,800 | 4,247,508 |
| graph records copied | 20,000 | 80,000 | 320,000 | 1,280,000 | 257,140 |
| child edges copied | 80,000 | 320,000 | 1,280,000 | 5,120,000 | 2,057,120 |
| cleanup obligations copied | 0 | 0 | 0 | 0 | 0 |
| qv01 ids sorted | 110,100 | 440,200 | 1,760,400 | 7,040,800 | 4,247,508 |
| qv02 parents sorted | 20,000 | 80,000 | 320,000 | 1,280,000 | 257,140 |
| qv02 child edges sorted | 80,000 | 320,000 | 1,280,000 | 5,120,000 | 2,057,120 |
| qv03 index entries / lookups | 20,000 / 80,000 | 80,000 / 320,000 | 320,000 / 1,280,000 | 1,280,000 / 5,120,000 | 257,140 / 2,057,120 |
| qv04 index entries / lookups | 110,100 / 100,000 | 440,200 / 400,000 | 1,760,400 / 1,600,000 | 7,040,800 / 6,400,000 | 4,247,508 / 2,314,260 |
| qv06 records / fields | 20,000 / 80,000 | 80,000 / 320,000 | 320,000 / 1,280,000 | 1,280,000 / 5,120,000 | 257,140 / 2,057,120 |
| freshness value calls / examined | 1000 / 545,500 | 2000 / 2,191,000 | 4000 / 8,782,000 | 8000 / 35,164,000 | 6732 / 38,166,984 |
| freshness graph calls / records examined | 1000 / 99,000 | 2000 / 398,000 | 4000 / 1,596,000 | 8000 / 6,392,000 | 6732 / 2,307,528 |
| minted / emitted dedup examined | 2000 / 2000 | 4000 / 4000 | 8000 / 8000 | 16,000 / 16,000 | 26,928 / 26,928 |

Cross-checks: calls = 2n (the known double analysis) on the ladder;
minted = 5 per call on the ladder (1 parent + 4 Float64 children),
9 per call on Full-KG (KGCell: parent + 8 fields); cleanup obligations
are 0 everywhere in these workloads (VectorFloat64-free), which is why
qv05 is at the noise floor. Full-KG instantiation calls (748) vs F7-2's
"863 aggregate call sites": different counting — 748 is the measured
number of `instantiateAggregateResultValue` invocations (aggregate
results that actually instantiate; F7-2's 863 counted source-level
aggregate-typed call sites). **MEASURED**, not a contradiction.

## 10. Per-component scaling exponents (MEASURED; log-log, n=100..800)

| component | exponent |
|---|---|
| total check (trace off) | 1.99 |
| aggregate total | 1.99 |
| prepare | 1.85 |
| freshness value / graph | 2.02 / 2.04 |
| prospective copy | 1.91 |
| qv01 | 2.03 |
| qv02 | 2.00 |
| qv03 | 2.12 |
| qv04 | 1.97 |
| qv05 | 1.06 (noise floor: ≤ 0.07 ms — exponent meaningless) |
| qv06 | 2.04 |
| commit | 2.00 |
| schema derive / formation | 1.18 / 1.29 (Θ(n) family, as expected) |

Every material component sits in the n²-family (the n² log n of the
validators is indistinguishable from n² over one decade). **No cubic or
super-quadratic term remains anywhere in the decomposition.**

## 11. Remaining cost model (INFERENCE from MEASURED)

Post-I1 per-call cost at world size S_i ~ i:

- qv01..05: Θ(S_i log S_i) each, with **constants dominated by
  independent scratch construction**: qv01 sorts V plain ids; qv04 sorts
  V record pointers and then binary-searches M+E lookups; qv02 sorts
  M parents + E (child,owner) pairs; qv03 sorts M (parent,index) pairs
  + E lookups. qv04 is the most expensive because it re-sorts the
  largest registry (V ≫ M) as a pointer array and adds the lookup pass.
- QV3-07 freshness: Θ(a·S_i) full scans per call (a ≈ 5–9 mints).
- QV3-10 copy: Θ(S_i) copies + Θ(M_i) allocations.
- QV3-06: Θ(M_i·k·T) with per-record schema vectors — small constants at
  this family's k,T.
- commit: Θ(a·P_i) provenance dedup (P_i ~ provenance size).

All are Θ(n²) (validators Θ(n² log n)) in aggregate — measured
exponents 1.85–2.12 confirm.

## 12. Next-target decision

**Largest remaining component (MEASURED):** QV3-04 — 391 ms at n=800
(40.7 % of aggregate-internal total; 21 % of whole `check`), 159 ms on
Full-KG. As a class, **the fast validators QV3-01..05 together are
747 ms of 962 ms (77.6 %) at n=800**, and their cost is dominated by
*repeatedly re-sorting the same prospective world into independent
scratch structures* (qv01 and qv04 each sort all V identities; qv02 and
qv03 each sort all M parents; qv02's child→owner sort overlaps qv03's
lookups).

**Fastest-growing component:** no component breaks away — all material
exponents are 1.85–2.12 (n²-family). Nominally qv03 is steepest (2.12)
but within fit noise of qv04 (1.97); the n² log n vs n² distinction is
not resolvable at this scale. **MEASURED with that caveat.**

**Absolute significance:** qv04 = 391 ms at n=800 and 159 ms of a 0.59 s
Full-KG check. Material in relative terms; in absolute terms Full-KG is
already sub-second.

**Decision (exactly one):** **shared fast-validator scratch research**
(Outcome A). Rationale: QV3-01..05 are 77.6 % of aggregate instantiation
and their dominant sub-cost is duplicated whole-world sort/index
construction with overlapping keys — a constant-factor consolidation
problem with zero semantic proof-burden increase *if* designed as
ephemeral per-call scratch (each validator still computes its own
predicate; no persistent index, no delta certification). This is NOT
certified-delta: the full prospective-world proof still runs every call.
QV3-07 freshness (35 ms, 4.1 %) and QV3-10 copy (72 ms, 7.5 %) are
second-tier; QV3-06 (90 ms, 9.3 %) is third. Prospective copy does NOT
dominate, so copy-reduction architecture / certified delta is **not**
indicated at this time (section 19 economics: 72 ms of a 0.96 s
aggregate total at n=800; Full-KG already 0.59 s).

The specific recorded observation for the next gate (do NOT implement
without it): qv01+qv04 sort the same V identities twice per call;
qv02+qv03 sort/overlap the same M parents and E children twice per
call. A per-call scratch bundle could halve the validator family's
constant factor.

## 13. Correctness validation after instrumentation (MEASURED)

- `check-dualj-aggregate-validation-equivalence`: PASS,
  assertions=107, pinned-comparisons=300, random-comparisons=72000,
  0 mismatches — identical to I1.
- Full aggregate/Struct/frontend regression matrix (30 check targets,
  Debug `build-gate-g-on`): all PASS, exit 0 — including
  check-dualj-semantics, type-universe, phase3a/3b/3c, phase4,
  phase4a-evidence, phase5a/5b1/5b1a/5b2, struct-v0-s1..s5,
  argument-freshness, param-surface, type-context, source-results,
  callable-invocation, contract-formation, mutation-sugar, syntax,
  lexical-resolution, control-flow, readiness.
- `check-standalone` (lit): 56 passed / 4 unsupported / 0 failed.
- `git diff --check`: clean.

## 14. Explicit non-actions

No optimization of any kind was performed. Specifically NOT done:
scratch sharing between validators; schema caching or allocation
removal (QV3-06); freshness changes (QV3-07); minted/emitted dedup
changes (QV3-08); formation-gate changes (QV3-09); prospective-copy
reduction (QV3-10); certified-delta or any proof-boundary change;
monotonic-mint exploitation; graph indexes; TypeUniverse changes;
duplicate result-analysis removal; commit optimization; LM-001;
QV-005/006; RS-006; LS-013. The obvious constant-factor observation
(qv01/qv04 double-sort of V; qv02/qv03 double-sort of M/E) is recorded
for the next gate and deliberately left unimplemented.

## 15. Safety / WIP evidence

Rescue directory `~/dev/tmp/dualj-f7-3i2-20260826-101617/` contains the
git-truth snapshot, 0-byte diff proofs, the untracked-file list, a
read-only tar archive and SHA-256 checksums of all 94 protected
untracked files, the archived I1 benchmark generator/workloads
(`dualj-f73i1-bench/`), trace-off baseline outputs
(`traceoff-baseline/`), and all measurement artifacts
(`measurements/`: bench JSONs, per-run trace captures, regression and
lit logs). Protected WIP verification after all work: untracked set
byte-identical to start; all 94 checksums verify. Forbidden commands:
zero. Destructive edits: none. No push.

## 16. Final status

F7-3I2 complete. The post-I1 aggregate-instantiation cost is measured
and decomposed: the exact-equivalent fast validators QV3-01..05 are the
remaining aggregate-side cost (77.6 % of aggregate instantiation at
n=800, all n²-family), led by QV3-04's pointer-index rebuild; QV3-07
freshness dominates the small prepare phase (~90 % of 4 %); QV3-06,
QV3-10, and commit are second-tier single-digit shares; QV3-05 is at the
noise floor; ~46 % of the n=800 check time lies outside aggregate
instantiation entirely. Instrumentation is opt-in, low-overhead
(+0.6 %/+1.7 % interleaved), trace-off byte-stable, and committed for
future profiling. Recommended next gate: shared fast-validator scratch
research (Outcome A) — not started here.
