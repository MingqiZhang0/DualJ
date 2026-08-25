# F7 phase attribution: where dualj check spends its time (DualJ 0.0.2)

Status: F7-1 PHASE ATTRIBUTION. Companion to
`DUALJ_F7_FRONTEND_SCALABILITY_BASELINE.md` (F7-0). This document records
the real `dualj check` pipeline, the opt-in timing instrumentation added in
F7-1, the measured phase distribution, and the resulting hypothesis ranking.
The F7-2 fine-grained hotspot attribution record is
`DUALJ_F7_FINE_GRAINED_HOTSPOT_ATTRIBUTION.md`.

NO PERFORMANCE FIX HAS BEEN IMPLEMENTED. F7-1 only measures and attributes.

## 1. The actual dualj check pipeline

Traced from source (authoritative), not assumed from documentation:

```
dualj main (tools/dualj/dualj.cpp)
  -> dualj::tool::checkDualJFile            lib/DualJ/Tool/DualJToolDriver.cpp
       [load]        loadDualJSourceFile    lib/DualJ/Tool/LoadedSourceFile.cpp
       analyzeLoadedUnit
         -> analyzeDualJSourceProgramSemantics
            lib/DualJ/Source/SourceProgramReadiness.cpp
            [parse]                    parseDualJSource
            [type_formation]           SourceProgramTypeContext::formNominalTypes
            [lexical_resolution]       resolveSourceSyntaxLexically
            [construction_resolution]  resolveSourceNominalConstructions
            [contract_formation]       formSourceCallableContracts
            analyzeDualJSourceResults  lib/DualJ/Source/SourceResultProducer.cpp
               [control_flow]          analyzeSourceControlFlowImpl
                                       (per-callable dataflow fixed points)
               [result_production]     Analyzer::analyzeRoots
            deriveCompilationUnitCheckStatus + call-edge collection
       renderSourceDiagnostics (invalid units only)
```

The phase names in brackets are the F7-1 timer labels. `total` spans the
whole check driver (after CLI dispatch; process startup and CLI parsing are
excluded), and `load` is timed inside it.

## 2. Instrumentation design (F7-1)

- New header `include/DualJ/Tool/PerfTrace.h`: `dualj::tool::PerfTrace`
  with a once-per-process enabled check and a stack `Scope` timer. The
  clock is only read when tracing is enabled.
- Opt-in: any non-empty `DUALJ_PERF_TRACE` value other than `"0"` enables
  tracing. Records go to STDERR only, machine-readable:
  `DUALJ_PERF phase=<name> ns=<nanoseconds>`.
- Timers are stage-granularity only: nine scopes total, none per node,
  binding, edge, or fixed-point iteration. `std::chrono::steady_clock`
  (monotonic) is used; system clock is never used for durations.
- Default behavior: with the variable absent, no record is emitted and
  stdout/stderr/exit code are byte-for-byte unchanged (proof in section 4).

## 3. Phase timing tables

Method: `DUALJ_PERF_TRACE=1 dualj check <file>`, stderr captured, median of
3 repetitions (Debug Full-KG: bounded 30 s, partial-phase right-censored
evidence — no invented numbers).

### 3.1 Release exact-backend ON (primary)

| Phase | heat 8x8 (400 L) | heat 16x16 (1400 L) | heat 24x24 (3040 L) | looped 8x8 (343 L) | Full-KG 6x4 (1925 L) |
|---|---:|---:|---:|---:|---:|
| load | 0.09 ms (1.5%) | 0.11 ms (0.5%) | 0.17 ms (0.3%) | 0.06 ms (1.5%) | 0.13 ms (0.0%) |
| parse | 1.12 ms (19.3%) | 4.44 ms (19.1%) | 9.42 ms (15.6%) | 0.72 ms (17.5%) | 11.85 ms (0.1%) |
| type_formation | 0.00 ms (0.0%) | 0.00 ms (0.0%) | 0.00 ms (0.0%) | 0.00 ms (0.0%) | 0.01 ms (0.0%) |
| lexical_resolution | 0.54 ms (9.3%) | 2.33 ms (10.0%) | 4.94 ms (8.2%) | 0.35 ms (8.4%) | 7.77 ms (0.0%) |
| construction_resolution | 0.04 ms (0.7%) | 0.27 ms (1.2%) | 0.50 ms (0.8%) | 0.02 ms (0.5%) | 1.31 ms (0.0%) |
| contract_formation | 2.03 ms (34.9%) | 8.17 ms (35.1%) | 22.88 ms (38.0%) | 1.35 ms (32.8%) | **9737.95 ms (49.7%)** |
| control_flow | 1.12 ms (19.2%) | 4.83 ms (20.8%) | 13.72 ms (22.8%) | 0.77 ms (18.6%) | 40.54 ms (0.2%) |
| result_production | 0.55 ms (9.4%) | 2.54 ms (10.9%) | 6.26 ms (10.4%) | 0.31 ms (7.6%) | **9785.91 ms (49.9%)** |
| total | 5.82 ms | 23.26 ms | 60.22 ms | 4.13 ms | 19593.92 ms |

Phase sums match `total` to rounding (Full-KG: 19585 ms vs 19594 ms), so
there is no hidden unattributed gap.

### 3.2 Debug exact-backend ON (comparison)

| Phase | heat 16x16 | heat 24x24 | Full-KG 6x4 (bounded 30 s) |
|---|---:|---:|---:|
| load | 0.11 ms (0.1%) | 0.19 ms (0.0%) | 0.19 ms (censored) |
| parse | 18.24 ms (10.1%) | 40.63 ms (9.7%) | 53.83 ms (censored) |
| type_formation | 0.05 ms (0.0%) | 0.04 ms (0.0%) | 0.14 ms (censored) |
| lexical_resolution | 9.94 ms (5.5%) | 25.02 ms (6.0%) | 32.80 ms (censored) |
| construction_resolution | 0.85 ms (0.5%) | 1.87 ms (0.4%) | 3.95 ms (censored) |
| contract_formation | 71.37 ms (39.7%) | 176.89 ms (42.3%) | **no record: still running at 30 s** |
| control_flow | 49.65 ms (27.6%) | 115.82 ms (27.7%) | no record (never reached) |
| result_production | 18.70 ms (10.4%) | 49.28 ms (11.8%) | no record (never reached) |
| total | 179.69 ms | 418.27 ms | no record (killed) |

Debug Full-KG completed load/parse/type formation/lexical resolution/
construction resolution and was killed while `contract_formation` was
still running: Debug contract_formation exceeds 30 s by itself. This is
partial-phase, right-censored evidence.

## 4. Default-mode unchanged proof

Byte-compare between the pre-instrumentation F7-0 binary and the
post-instrumentation F7-1 binary (same Release ON build tree, identical
source except the F7-1 instrumentation), `DUALJ_PERF_TRACE` unset:

- `dualj check` on powers_of_two, typestate_observation_and_narrowing,
  heat_zero_step_scalar_8x8, heat_zero_step_scalar_16x16,
  approx-implicit-rejected (invalid source), a missing file, and
  fullkg_probe_6x4: stdout, stderr, and exit code BYTE-IDENTICAL.
- `DUALJ_PERF_TRACE=0` and `DUALJ_PERF_TRACE=` (empty) behave like unset
  (byte-identical).
- `dualj run` on heat 8x8: stdout identical modulo the inherent
  `execution time:` report line (wall-dependent by nature), stderr and
  exit code byte-identical.
- With `DUALJ_PERF_TRACE=1`: stdout and exit code byte-identical to the
  default run; stderr contains ONLY `DUALJ_PERF phase=... ns=...` records
  (nine per check).

## 5. Measurement methodology

- Primary configuration: Release exact-backend ON (the F7-0 build tree,
  same compiler/flags as the baseline).
- One Debug exact-backend ON comparison.
- Workloads: heat_zero_step_scalar_8x8 / 16x16 / 24x24 (scaling family),
  fullkg_probe_6x4 (the F7 anomaly workload), heat_equation_2d_scalar8x8.
- `DUALJ_PERF_TRACE=1 dualj check <file>` with stderr captured; phases are
  the only records on stderr. Three repetitions, median reported.
- Timed-out runs (Debug Full-KG) produce partial phase output and are
  reported as right-censored evidence; no missing phase is invented.
- Timer overhead is stage-granularity (nine steady-clock reads per check);
  traced totals (heat16: 23.3 ms) sit within noise of untraced user time
  from F7-0 (heat16 Release: 0.02-0.04 s).

## 6. Hypothesis ranking

Ranked against the measured phase distribution (evidence level only; no
patch is proposed anywhere in F7-1):

- **D (frontend analysis duplicated/parallel across control flow and the
  result producer): STRONG SUSPECT.** `result_production` is 49.9% of
  Full-KG check (9.79 s, ~3850x the size-matched unrolled program's
  result phase) while `control_flow` is only 0.2% (40.5 ms). Whatever the
  Analyzer does per callable, its Full-KG cost is the co-dominant phase;
  whether it duplicates flow work is F7-2's question.
- **NEW SUSPECT (not in the original hypothesis list): contract
  formation.** `contract_formation` is 49.7% of Full-KG check (9.74 s,
  ~1190x the size-matched unrolled program's contract phase) and scales
  linearly (34.9-38.0%) in the unrolled family. The hypothesis list did
  not cover it; F7-2 must inspect `formSourceCallableContracts` on
  function-rich programs. Full-KG's defining structural difference is 11
  functions + call contracts vs 2 functions in the heat family.
- **A (BindingId lookup linear over large environments): UNKNOWN, but now
  scoped.** If linear lookup is the shared mechanism inside
  contract_formation and result_production, it would explain both
  dominant phases; phase-level data cannot confirm or refute it.
- **E (nested control constructs causing parent regions to be revisited):
  UNKNOWN, consistent with the profile.** Full-KG has 82 top-level `if`s
  and 7 `while` loops; result_production blow-up is consistent with
  revisitation, but nothing in F7-1 data proves it.
- **C (structured-control fixed points repeatedly reanalysing large
  regions): WEAKENED for Full-KG.** `control_flow` (the fixed-point
  owner) is 0.2% of Full-KG check. It stays a moderate, linearly-scaling
  phase (18.6-27.7%) for the unrolled family.
- **B (flow/environment join copying large environments): WEAKENED for
  Full-KG** for the same reason (joins live in control_flow).
- **F (environment equality/subsumption dominating convergence):
  WEAKENED for Full-KG** (also control_flow). Unclear elsewhere; the
  moderate control_flow share in the unrolled family keeps it open there.

## 7. F7-1 conclusions

- The Full-KG anomaly is NOT in parsing, type formation, lexical
  resolution, construction resolution, or the control-flow fixed point.
- The anomaly is split almost exactly between two phases:
  **contract_formation (49.7%) and result_production (49.9%)**, each
  ~10 s in Release and each 3-4 orders of magnitude more expensive than
  the same phase in a size-matched unrolled program.
- Debug Full-KG does not even finish contract_formation within 30 s.
- The unrolled scaling family shows no dominant pathological phase:
  every phase scales roughly linearly with source size.

NO PERFORMANCE FIX HAS BEEN IMPLEMENTED. F7-2 has NOT started. The
dominant phases are recorded above for a human-selected first
optimization target.
