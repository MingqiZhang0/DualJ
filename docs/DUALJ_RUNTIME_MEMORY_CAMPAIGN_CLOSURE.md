# DualJ Runtime Memory Campaign — Closure

Status: **COMPLETE + FROZEN**
Date: 2026-09-01
Gates: RM-R0 -> RM-R1 -> RM-R2 -> RM-R3 -> RM-R4 (this closure)

Evidence classes: PROVEN / MEASURED / INFERRED.

## 1. Campaign summary

### RM-R0 — discovery (research)

**PROVEN/MEASURED:** the production `RuntimeValueStore` retained every
`RuntimeValueInstance` ever minted for the whole execution — execution-wide
historical retention `O(N)` in total minted values. On the 10x12 scientific
workload: `total_minted = 20,709,562`, `retained = 20,709,562`, max RSS
~3.1 GiB. The formerly-OOM 26x8 workload was censored by the OOM killer at
~5,963,768 KiB anon RSS and still growing.

### RM-R1 — bounded live set (shadow verification)

**PROVEN:** the true addressable live set is bounded and fully explained by
a small root model: direct owning roots (Evaluator / Slot / Staging),
exclusive aggregate parent->child edges, borrow pins, and cleanup pins —
all distinct (`borrow != ownership`, `cleanup != ownership`,
`cleanup != reclamation`, `aggregate edge != top-level owner`). Shadow
accounting measured 10x12: high-water addressable values 3,535 vs 20.7M
minted (`N/L ~= 5,858`); a 4,096-iteration bounded loop held a live high
water of 6 with zero final roots/edges/pins/orphans. Normal execution
closes with zero roots/edges/pins/orphans.

### RM-R2 — live-store reclamation (implementation)

**PROVEN/MEASURED:** production storage changed from "every value ever
minted" to "currently addressable live values + bounded unpublished
transaction state", through one auditable retirement authority
(`transitionOwnership` / `retireOwnedTree` / `rollbackUnpublishedAfter` —
the only production deletion paths). Exclusive-tree aggregate ownership is
enforced at the `mintAggregate` mutation boundary. Copy = fresh identity;
Move/Consume = SAME identity with uninterrupted store membership; IDs are
monotonic and never reused; transactional rollback removes partial
mint prefixes; cleanup order is preserved (duty -> pin -> trace -> owner
end -> erasure); exact-real shared payloads survive through remaining
live identities. The tombstone representation was removed entirely. The
container stayed `std::map`; no container optimization was performed.

### RM-R3 — resource-controlled 26x8 validation

**MEASURED:** the formerly-OOM 26x8 workload now completes fully
(execution Normal, twice: inside the Stage-B window and the dedicated
Stage-C run under a 1 GiB per-process RLIMIT_AS cap derived from the
observed plateau).

### RM-R4 — cleanup and freeze (this gate)

- `DUALJ_RM_R1_ROOT_ACCOUNTING` environment hook: **REMOVED** (undocumented
  research CLI surface; campaign measurements complete). The tool driver
  no longer contains any RM reporting.
- `ReferenceExecutionControls::rootAccountingEnabled` /
  `rootAccountingObserver` and `RuntimeValueRootAccounting` /
  `RuntimeValueStoreResearchObserver`: **KEPT, TEST-ONLY**. They are the
  lifetime-verification certificates' evidence source (borrow/pin
  validation before every production retirement; retained ==
  addressable + unpublished census cross-check). Removing them would
  materially weaken the certificates. They are C++-only, default-off,
  never semantic authority, never source-visible, and production
  correctness never depends on them.
- Population/test introspection (`totalMintedIdentities`,
  `retainedIdentityCount`, `liveStringPayloadCount`,
  `populationSnapshot`, `highWaterRetainedStoreEntries`): **KEPT,
  TEST-ONLY** — the bounded-population certificates' evidence. No
  production `O(N)` history exists anywhere.
- Documentation hygiene: obsolete "payload tombstone" wording corrected
  in `ReferencePresentation.{h,cpp}` and its test; RM-R0/RM-R1 research
  documents marked as historical records with superseded-representation
  notes; RM-R2/RM-R3 documents carry the RM-R4 hook-removal addendum.

## 2. Before/after evidence

### 10x12 (schwarzschild_lapse_nr_spinor_hartree_rabi_10x12)

| | pre-RM-R2 | post-RM-R2 | class |
|---|---:|---:|---|
| total minted | 20,709,562 | 20,709,562 | MEASURED |
| retained high water | 20,709,562 | 3,535 | MEASURED |
| final retained | 20,709,562 | 0 | MEASURED |
| max RSS | ~3,174,136 KiB (~3.1 GiB) | ~585,896 KiB (~572 MiB) | MEASURED |
| execution time (hot) | ~21.8-33.4 s | 4.247 / 4.402 / 4.585 s | MEASURED |
| scientific output | — | byte-identical (SHA-256 match) | MEASURED |

### 26x8 (schwarzschild_full_kg_two_component_hartree_rabi_26x8)

| | pre-RM-R2 (censored) | RM-R3 | class |
|---|---:|---:|---|
| outcome | OOM-killed (~step 180+) | execution Normal (full 225 steps) | MEASURED |
| anon RSS | ~5,963,768 KiB, growing | RssAnon plateau 290,572 KiB | MEASURED |
| max RSS | (censored) | 298,200 KiB | MEASURED |
| total minted | (censored) | 185,336,265 | MEASURED |
| retained high water | grew with history | 15,874 (addressable 15,866) | MEASURED |
| final retained | — | 0 | MEASURED |
| accounting | — | orphans 0, consistent 1 | MEASURED |
| step-180 checkpoints | Q_total 4.227489860498462, Q drift -1.306e-8, E drift -3.795e-6, Hartree residual 2.645e-6 | exact match to recorded precision; run continues to Normal completion | MEASURED |

**INFERRED:** post-reclamation RSS plateaus (10x12 ~572 MiB, 26x8 ~292
MiB) are the workloads' true live working sets plus allocator high-water
pages; the store census proves the value population itself is bounded.
The plateau composition was not decomposed further — not needed for the
correctness conclusion.

## 3. What this campaign did NOT do

- No container/data-structure optimization. `RuntimeValueStore` still
  uses `std::map`; the memory defect was lifetime architecture, not
  container choice. Any future container work belongs to a separate
  runtime-performance campaign.
- No language-semantics change: Copy/Move/cleanup/borrow/aggregate
  ownership laws are untouched from their frozen definitions.
- No performance claims beyond the measurements above; the 26x8 has no
  valid pre-RM-R2 completed baseline (censored), so no 26x8 speedup is
  claimed.

## 4. Freeze rule

The Runtime Memory correctness campaign is **COMPLETE + FROZEN**.

Reopen only for:

- a correctness regression;
- new language/runtime lifetime semantics;
- a new workload demonstrating materially different retention behavior.

Do not reopen merely to optimize `std::map` or chase small constant
factors.

## 5. Commit record (all local, never pushed)

```text
de643606086988ad95450182f65eb41f4a1532ac  RM-R1: prove runtime value root accounting
11734ea3fd067e0cf3952203ef95c3647510363f  RM-R2: reclaim dead runtime values
4fa8807e097d712e27d4769bc21576fa972d8027  RM-R3: validate bounded 26x8 runtime resources
(this commit)                               RM-R4: close runtime memory campaign
```

Gate documents: `DUALJ_RM_R0_*.md` (historical), `DUALJ_RM_R1_*.md`
(historical), `DUALJ_RM_R2_*.md`, `DUALJ_RM_R3_*.md`, and this closure.
