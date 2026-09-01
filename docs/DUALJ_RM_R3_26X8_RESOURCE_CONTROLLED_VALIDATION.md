# DUALJ RM-R3 — 26x8 Resource-Controlled Validation

> **Addendum (RM-R4, 2026-09-01):** the `DUALJ_RM_R1_ROOT_ACCOUNTING`
> environment hook used for the measurements below was REMOVED in RM-R4
> with campaign closure; the C++ shadow seam remains test-only. The
> measured evidence is unaffected. See
> `DUALJ_RUNTIME_MEMORY_CAMPAIGN_CLOSURE.md`.

Status: FINAL
Date: 2026-09-01
Campaign: Runtime Memory (RM-R0 -> RM-R1 -> RM-R2 -> RM-R3)

Evidence classes: PROVEN / MEASURED / INFERRED / NOT PROVEN.

RM-R3 is a validation gate. No runtime, store, accounting, or research-hook
code was modified. The only artifact is this document.

## 1. Starting state

- Branch: `feat/dualj-0.0.3`
- RM-R1 checkpoint commit: `de643606086988ad95450182f65eb41f4a1532ac` (present)
- RM-R2 commit (starting HEAD):
  `11734ea3fd067e0cf3952203ef95c3647510363f` ("RM-R2: reclaim dead runtime values")
- `git diff --check`: PASS. Tracked working tree clean. `examples/`
  untouched (only pre-existing untracked WIP listed; never staged,
  modified, or deleted). No push at any point.

Pre-gate verification reruns (backend ON, `build-gate-g-on`):

```text
RUNTIME_VALUE_ROOT_ACCOUNTING_PASS assertions=110
REFERENCE_RUNTIME_VALUE_PASS assertions=15075
REFERENCE_EXECUTION_PASS assertions=528
```

## 2. Binary identity

Exact Release/backend-ON build-tree binary used for every 26x8 run:

```text
/home/mingqi-zhang/dev/projects/DualJ/build-release-f73i1/bin/dualj
SHA-256  79d60c8bb8f305aec20ac65402b699f2c158d5f4a059f0eaae7eff1c903345a6
Build ID 3e5db009d785f6a2fe131ecc8ab0d0a1e8029e51
```

Built from the RM-R2 commit; unchanged during this gate.

## 3. Host state and resource-cap mechanism

Host memory at gate start (MEASURED, `/proc/meminfo`):

```text
MemTotal      7,553,632 KiB
MemAvailable  4,359,824 KiB
SwapTotal    16,777,208 KiB (SwapFree 14,615,528 KiB)
```

Cap facility selection (MEASURED):

- `systemd-run --scope -p MemoryMax=...` was attempted first and FAILED
  in this environment ("Failed to start transient scope unit: Connection
  timed out"); no cgroup v2 delegation is usable here.
- Selected mechanism: `prlimit --as=<bytes>` (RLIMIT_AS, per-process
  virtual-address-space cap) around the `dualj` process, plus a
  `timeout -s TERM` wall-time bound. This never relies on swap
  exhaustion or the global OOM killer; exceeding the cap fails
  allocation inside the process (distinguishable from SIGKILL/OOM).
- Wall windows and VmRSS/VmSize/RssAnon/RssFile sampling at 1 Hz from
  `/proc/<pid>/status`. Stage B/C program stdout was unbuffered
  (`stdbuf -o0`) so scientific checkpoints stream and survive SIGTERM.

All captures live under `/tmp/rm_r3/` (outside the protected tree).

## 4. Stage A — 60 s controlled run

Command shape: `timeout 60 prlimit --as=3221225472 (3 GiB)
DUALJ_RM_R1_ROOT_ACCOUNTING=1 dualj run ...26x8.duj`.

Outcome: **wall-timeout at 60 s** (wrapper exit 124; not a fault, not a
cap hit — VmSize never approached the 3 GiB cap). Program stdout was
block-buffered in this stage, so population/scientific data come from
Stage B/C (MEASURED below).

RSS trajectory (KiB, compact):

```text
t=0    VmRSS 11,052   RssAnon 5,052    VmSize 28,228
t=1    VmRSS 202,780  RssAnon 195,820  VmSize 234,268
t=7    VmRSS 244,700  RssAnon 237,740  VmSize 287,272
t=24   VmRSS 273,836  RssAnon 266,876  VmSize 316,664
t=29   VmRSS 242,332  RssAnon 235,372  VmSize 269,736  (sawtooth reclaim)
t=54-59 VmRSS 297,856 (flat, delta 0)  VmSize 325,036
```

MEASURED: warmup rise, sawtooth reclaim dip (~31 MiB returned at t=29),
then a flat plateau. No sustained near-linear growth.

## 5. Stage B — 180 s window (completed the full workload)

Same shape, 180 s window, 3 GiB cap, unbuffered stdout.

**Outcome: execution Normal — the FULL 26x8 workload completed inside
the window (wall ~133 s), wrapper exit 0.** This already constitutes a
full capped completion; Stage C below re-runs it under the
plateau-derived cap policy with precise timing.

Population report (MEASURED):

```text
total_minted                   185,336,265
retained_entries (final)       0
high_water_retained_entries    15,874
high_water_addressable_values  15,866
high_water_owner_roots         2,554
high_water_borrow_pins         16
high_water_aggregate_edges     13,328
atomic_owner_transfers         13,380,613
partial_failure_values         0
orphan_minted                  0
consistent                     1
execution time                 84.628 s
total run time                 131.880 s
```

- Q(A): total_minted grows to 185.3M while retained/addressable stay
  bounded — YES (MEASURED).
- Q(C): retained high water (15,874) vs addressable high water (15,866):
  difference 8 entries — the bounded in-flight unpublished transaction
  frontier justified by the RM-R2 census rule (retained == addressable +
  unpublished at every observation point; consistent=1).
- Q(E): orphan_minted == 0, consistent == 1 — YES.

RSS trajectory (132 samples, 1 Hz; MEASURED):

```text
t=0    VmRSS 13,744   RssAnon 7,380    VmSize 33,176
t=1    VmRSS 217,996  RssAnon 210,604  VmSize 246,896
t=6    VmRSS 241,736  RssAnon 234,344  VmSize 282,024
t=15   VmRSS 260,936  RssAnon 253,544  VmSize 306,100
t=30   VmRSS 247,512  RssAnon 240,120  VmSize 278,964  (sawtooth reclaim)
t=45   VmRSS 273,816  RssAnon 266,424  VmSize 305,220
t=60   VmRSS 298,280  RssAnon 290,572  VmSize 325,372
t=75   VmRSS 298,280 (flat)
t=90   VmRSS 298,280 (flat)
t=105  VmRSS 298,280 (flat)
t=120  VmRSS 298,280 (flat)
t=131/132 (exit) VmRSS 298,280
```

MEASURED: for the final 73 consecutive samples (t=60s -> exit) VmRSS is
EXACTLY constant at 298,280 KiB (delta 0) and VmSize constant at
325,372 KiB. This is a bounded working-set plateau with zero measured
slope after warmup — not slowed historical growth.

## 6. Stage C — full run under plateau-derived cap

Cap policy (documented before the run):

```text
observed plateau (Stage B)   298,280 KiB VmRSS / 325,372 KiB VmSize
selected cap                 1 GiB RLIMIT_AS (1,073,741,824 bytes)
safety factor                ~3.4x plateau VmRSS / ~3.2x plateau VmSize
```

One full execution (no concurrent 26x8 jobs), 600 s wall backstop that
was never approached.

**Outcome: execution Normal (MEASURED).**

```text
execution time (Reference)     89.415 s
total run time                 135.735 s
wall                           2:15.80
user                           135.47 s
system                         0.23 s
max RSS (time -v)              298,200 KiB
sampled max VmRSS              298,276 KiB (at t=57s, then flat)
total_minted                   185,336,265   (identical to Stage B)
retained_entries (final)       0
final addressable values       0
final roots/pins/edges         0
high_water_retained_entries    15,874
high_water_addressable_values  15,866
high_water_owner_roots         2,554
high_water_borrow_pins         16
high_water_aggregate_edges     13,328
atomic_owner_transfers         13,380,613   (identical to Stage B)
partial_failure_values         0
orphan_minted                  0
consistent                     1
```

The 1 GiB cap was never stressed: VmSize plateaued at ~318 MiB (~3.2x
headroom).

## 7. Scientific sanity

MEASURED. Stage B and Stage C scientific outputs (program stdout
excluding the tool timing lines) are byte-identical:

```text
SHA-256 bd61e8b549b45932c4eeadd07c75c9b6bd915f0047eda2001f2b0d530390a8a5
(both runs)
```

Eight checkpoints (steps 0, 30, 60, 90, 120, 150, 180, 210; maxStep=225
with the final steps completing the Normal termination). Overlapping
comparison against the historical censored pre-RM-R2 transcript values
(recorded in the campaign brief):

| quantity @ step 180 | old censored run | RM-R3 Stage C |
|---|---|---|
| Q_total | 4.227489860498462 | 4.227489860498462 |
| relative Q drift | -1.306e-8 | -1.3061672498091019e-08 |
| relative energy drift | ~-3.795e-6 | -3.795342660656597e-06 |
| max Hartree residual | ~2.645e-6 | 2.645402106444129e-06 |

MEASURED: step-180 values match the old transcript to its full recorded
precision (Q_total exactly). The evolution then continues cleanly past
the old OOM cutoff to Normal completion (step 210: Q_total
4.227489851303705, Q drift -1.52e-8, energy drift -4.09e-6).

## 8. Comparison with old OOM behavior

| | pre-RM-R2 (censored) | RM-R3 (Stage C) |
|---|---|---|
| outcome | OOM-killed mid-run (~step 180+) | execution Normal, full 225 steps |
| anon RSS | ~5,963,768 KiB and growing | RssAnon plateau 290,572 KiB |
| trajectory | ~monotonic historical growth | warmup -> sawtooth reclaim -> flat plateau (0 delta for final 73 s) |
| retained store | grew with mint history | high water 15,874; final 0 |
| total minted | unknown (censored) | 185,336,265, fully accounted |

MEASURED: memory no longer scales with minted history on this workload.
Per-mint average historical retention would have implied
~185.3M/20.7M ~= 9x the 10x12 historical footprint (~3.1 GiB), i.e. the
multiple-GiB growth that previously OOMed; the reclaimed store instead
peaked at 15,874 live entries (~292 MiB total process RSS).

## 9. Performance (secondary)

MEASURED Stage C: Reference execution 89.415 s, total run 135.735 s,
wall 135.8 s, user 135.47 s, system 0.23 s, max RSS 298,200 KiB.

No speed claim is made: the only pre-RM-R2 26x8 attempt was censored by
OOM, so no valid comparable completed baseline exists. Descriptive
scaling only: 26x8 mints ~9.0x 10x12's total (185.3M vs 20.7M) with a
~4.5x live high water (15,874 vs 3,535) and completes at ~292 MiB
vs ~572 MiB 10x12 plateau — plateau size tracks workload state
(8 real dynamical fields per cell, aggregate-heavy), not mint history.

## 10. Stop conditions audit

None triggered in any stage: no historical retained growth, no
unexplained live-set growth, no sustained linear RSS growth, orphans 0,
consistent 1, no accounting invariant failure, no EngineFault, no
invalid output, and the cap was never approached. The global OOM killer
was never involved.

## 11. Remaining risks

- The ~292 MiB plateau is the workload's true live working set (frame
  state, aggregates, exact payloads) plus allocator high-water pages;
  it was not decomposed further (NOT PROVEN which non-store components
  dominate; the store census bounds the value population itself).
- RssFile stayed ~7 MiB (binary/libraries); RLIMIT_AS caps virtual space
  including mappings, which the plateau respected with >3x headroom.
- Only the one authorized 26x8 workload was run; no other large
  workload was validated in this gate.
- The `DUALJ_RM_R1_ROOT_ACCOUNTING` hook remains a RESEARCH-ONLY
  diagnostic; removal/freeze is the separate cleanup gate selected by
  RM-R2.

## 12. Verdict and next gate

**RM-R3 verdict: PASS (preferred condition A).**

- complete 26x8 execution Normal (twice: Stage B inside its window, and
  the dedicated Stage C full run);
- bounded retained/live set (high water 15,874 / 15,866; retained ==
  addressable + bounded unpublished frontier; census consistent);
- bounded RSS (flat 298,280 KiB plateau, zero measured slope after
  warmup; ~19x below the old censored anon-RSS);
- final store empty; final roots/pins/edges zero;
- accounting consistent (consistent=1, orphans 0);
- scientifically plausible output, byte-reproducible across runs and
  matching the old transcript at every overlapping recorded checkpoint.

**26x8 full scientific workload status: COMPLETE — execution Normal,
fully accounted, resource-bounded.**

**Selected next gate:** RM-R4 — research-hook cleanup
(`DUALJ_RM_R1_ROOT_ACCOUNTING` removal or explicit freeze) and final
campaign documentation, per the RM-R2 selected-next-gate record.
Container optimization remains out of scope for the correctness
campaign.

## 13. Commit record

- Starting RM-R2 commit: `11734ea3fd067e0cf3952203ef95c3647510363f`
- RM-R3 commit: the single local commit titled
  "RM-R3: validate bounded 26x8 runtime resources" that contains this
  document (see `git log`). Documentation/validation only — no
  production behavior changed.
- No push. `examples/` and other protected untracked WIP untouched and
  unstaged. Run captures live under `/tmp/rm_r3/` and were not staged.
