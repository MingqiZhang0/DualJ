# DUALJ F7-3I3R — Shared Ephemeral Validation Scratch Architecture

Gate: F7-3I3R (research-only). Branch `feat/dualj-0.0.3`.
Production implementation edits: **0 files**. This document is the only
repository output.

Evidence labels: **PROVEN** (read from source, file cited / verified this
gate), **MEASURED** (F7-3I2 terminal-backed data), **INFERENCE**,
**HYPOTHESIS**, **UNKNOWN**.

---

## 1. Executive conclusion

**GO — Option A (independent validators + shared ephemeral scratch
object), with honest modest expectations.**

One ephemeral, read-only, non-authoritative scratch bundle per
prospective-world validation can carry exactly three derived orderings:

1. `valueIndex`: every ValueRecord keyed by ValueInstanceId, sorted by
   identity — serves QV3-01 (uniqueness) and QV3-04 (internal uniqueness
   gate + typeOf lookups);
2. `parentIndex`: every aggregate record keyed by (parentId,
   originalInputIndex), sorted lexicographically — serves QV3-02
   conjunct 1 (parent uniqueness) and QV3-03 (first-match-preserving
   child→record lookup);
3. `childOwnerIndex`: every child edge keyed by (childId, ownerIndex),
   sorted by childId — serves QV3-02 conjunct 3 (single owner) and
   conjunct 4 (owner-graph coloring).

Every one of the nine GO criteria (section 23) is satisfied with source
proofs; no NO-GO condition triggers. Expected Full-KG saving is real but
modest: **plausibly 25–35 ms of the 590 ms check (~4–6%)**, i.e. ~10–13%
of the 274.5 ms QV01..05 family. The win is pure constant-factor
deduplication of sort/index construction; no predicate, interface, or
proof boundary changes. If the implementation gate measures materially
less than the lower bound (~15 ms Full-KG), stop optimizing this lane.

## 2. Git truth

**PROVEN** (rescue directory `~/dev/tmp/dualj-f7-3i3r-20260826-105400/`):

- Starting HEAD `55e14876c788088547a13e113c9c21317c0cc84d` (F7-3I2),
  branch `feat/dualj-0.0.3` — matches expected.
- Tracked tree clean at start (0-byte `diff.txt` / `diff-cached.txt`).
- 94 protected untracked WIP files archived read-only
  (`untracked-wip.tar.gz`) with SHA-256 checksums
  (`untracked-sha256.txt`); untouched throughout.
- Forbidden commands used: zero.

## 3. Current I1 scratch inventory

Read from source this gate (not inferred from counters):

| Validator | File | Scratch | Element | Size | Sort key | Tie-break | Dup handling | Lookups | Lifetime |
|---|---|---|---|---|---|---|---|---|---|
| QV3-01 | `SemanticState.h:194-210` | `std::vector<ValueInstanceId> identities` | 8 B id | V | id | — | adjacent_find after sort | none | function-local |
| QV3-02 c1 | `AggregateValueSemantics.h:140-151` | `std::vector<ValueInstanceId> parents` | 8 B id | M | id | — | adjacent_find | none | function-local |
| QV3-02 c3/c4 | `:173-189` | `std::vector<ChildOwnerEntry{child, ownerIndex}>` | 16 B | E | child id | none needed (unique after c3) | adjacent equal child | M lower_bounds (owner relation build) | function-local |
| QV3-02 c4 | `:191-230` | `owner` (M×8 B), `state` (M×1 B), `path` | indices | M | — | — | — | — | function-local |
| QV3-03 | `:248-298` | `std::vector<ParentIndexEntry{parent, inputIndex}>` | 16 B | M | (parent, inputIndex) | inputIndex | n/a (total over malformed) | E lower_bounds | function-local |
| QV3-04 | `:354-372` | `std::vector<const ValueRecord*> byIdentity` | 8 B ptr | V | record->value | — | adjacent equal (internal gate, before any lookup) | M+E lower_bounds | function-local |
| QV3-05 | `:319-330` | `std::vector<ValueInstanceId> children` | 8 B id | C | id | — | adjacent_find | none | function-local |

Per QV-010 call today: 6 scratch vectors allocated/filled/sorted by
QV01..05 (QV06 keeps its own schema temporaries, out of scope).

## 4. Exact overlap map

**PROVEN** from the bodies above:

- **V-side**: QV3-01 sorts all V identities; QV3-04 sorts all V records
  by the same identity. Same domain, same total order. TRUE overlap.
- **M-side**: QV3-02 conjunct 1 sorts all M parent ids; QV3-03 sorts all
  M (parentId, inputIndex) entries. Same domain; QV3-03's key is a
  refinement (adds the tie-break). TRUE overlap.
- **E-side**: only QV3-02 uses the child→owner relation (single-owner
  check + owner-walk coloring). QV3-03's per-child query is
  "child.value AS A PARENT identity" — it consults the parent relation,
  not the child-owner relation. **No E-side sharing exists; the two
  relations are logically distinct and must not be merged.**
- **C-side (cleanup)**: only QV3-05. No overlap.
- QV3-06: no identity sorting at all (schema re-derivation). No overlap.

## 5. Value-side shared index

Minimum information analysis (**PROVEN** by control-flow read):

- **(A) QV3-01 from the shared index**: uniqueness of V identities ⟺ no
  equal-adjacent pair in the identity-sorted index (totality of the
  StrongId ordering). The QV3-04-style entry vector computes the same
  predicate. YES.
- **(B) QV3-04 duplicate first-match**: the production body rejects
  duplicate identities in its internal gate (adjacent-equal scan)
  **before any typeOf lookup executes** (`AggregateValueSemantics.h`
  — the duplicate loop runs to completion before the aggregate loop
  starts). The reference does the same via its internal QV3-01 re-run.
  On duplicate-containing spans both reject before any lookup, so
  first-match tie order is **unobservable**; equal-key tie-break is not
  needed. PROVEN.
- **(C) originalInputIndex on the value side**: unnecessary by (B).
  Omitting it keeps entries narrow. No useful information lost.
- **(D) one sorted vector for uniqueness + typeOf**: yes — adjacent
  scan for the gate, lower_bound for typeOf, single sort.
- **(E) minimal entry**: `pair<ValueInstanceId, const ValueRecord*>`
  (16 B) suffices; equivalently (id, span index). Pointer form avoids
  re-indexing and matches QV3-04's current access pattern.

**Recommendation**: shared `valueIndex` =
`std::vector<ValueIndexEntry{ValueInstanceId id; const ValueRecord*
record;}>`, sorted by `id` only, built once from the prospective
valuesView. QV3-01 consumes the adjacent scan; QV3-04 consumes the
adjacent scan (its own internal gate, evaluated by QV3-04's own body)
plus lookups.

Note the honest asymmetry (**MEASURED**, I2): QV3-04 (159.4 ms Full-KG)
is ~5× QV3-01 (30.2 ms) over the same V volume — its cost is the
pointer-wide sort plus 2.31M dereferencing lower_bounds, not the id
sort. Sharing removes QV3-01's separate 8-byte fill+sort; it does **not**
dent QV3-04's lookup pass.

## 6. Aggregate-parent shared index

Shared `parentIndex` =
`std::vector<ParentIndexEntry{ValueInstanceId parent; std::size_t
inputIndex;}>` sorted by `(parent, inputIndex)` — exactly the entry
QV3-03 already builds internally today.

- **QV3-02 conjunct 1**: parent uniqueness ⟺ no equal-adjacent `parent`
  in the index. The inputIndex tie-break does not affect detection
  (equal-parent pairs are adjacent regardless of secondary order).
  PROVEN.
- **QV3-03 lookup**: `lower_bound(parent)` lands on the first entry of
  the equal-key range; secondary order by inputIndex makes that the
  smallest original input index — the exact record the reference linear
  scan returns on duplicate-parent malformed spans. PROVEN (this is the
  I1 production invariant, pinned by
  `qv03/duplicate-parent-first-match-{accepts,rejects}`).

Both consumers read the same structure; neither requires the other to
have passed. PROVEN.

## 7. Child-owner relation

`childOwnerIndex` =
`std::vector<ChildOwnerEntry{ValueInstanceId child; std::size_t
ownerIndex;}>` sorted by `child`. Sole consumer: QV3-02 (conjunct 3
adjacent-equal single-owner check; conjunct 4 owner-relation build via M
lower_bounds + three-state coloring). It exists in the bundle because
the hot path always runs QV3-02 when QV3-01 passed — moving its
construction into the bundle is neutral in cost and keeps all sort work
in one place. No other validator may consume it: no other predicate
ranges over the child→owner relation (section 4). PROVEN.

## 8. QV3-01 semantics with shared scratch

Scratch-aware QV3-01 = adjacent-equal scan over `valueIndex`. Identical
predicate, identical accept/reject on every span (the index is total
over arbitrary input: it is just a filled + sorted vector). The scratch
carries no uniqueness claim; the scan IS the predicate. PROVEN.

## 9. QV3-02 semantics with shared scratch

Scratch-aware QV3-02 = conjunct 1 adjacent scan over `parentIndex` +
unchanged per-record O(k²) conjunct 2 (no scratch) + conjunct 3 adjacent
scan over `childOwnerIndex` + conjunct 4 owner-build/coloring using
`childOwnerIndex`. Every conjunct is still established by QV3-02's own
body in its own order before being relied upon (c4's functional-owner
argument still follows from c1–c3 passing inside QV3-02). No
cross-validator assumption. PROVEN.

## 10. QV3-03 first-match semantics

Covered by section 6: the (parent, inputIndex) lexicographic order
reproduces reference linear first-match on duplicate-parent malformed
spans; both input orders are pinned by existing I1 test cases and remain
oracle-checked. QV3-03 does not assume QV3-02 passed: on a
duplicate-parent world the shared index still contains both duplicates
(scratch construction never rejects), and lower_bound returns the
first-input-order one — exactly the reference behavior. PROVEN.

## 11. QV3-04 uniqueness + lookup semantics

The internal uniqueness gate stays **inside QV3-04's scratch-aware
body**: the adjacent-equal scan over `valueIndex` is evaluated by
QV3-04 itself, before its own lookups. This satisfies the F7-3I3R law —
the scratch says "here are the value records sorted by identity", never
"identities are unique". On malformed duplicate-value spans the gate
rejects before any lookup, so first-match tie order is unobservable
(section 5B). No reliance on any external QV3-01 call. PROVEN.

## 12. QV3-05 decision

**Leave QV3-05 standalone.** MEASURED cost is at the noise floor
(0.03–0.08 ms on every I2 rung; C=0 in both benchmark families). Adding
a cleanup-child vector to the bundle would add an allocation to every
hot-path call to serve a validator that costs nothing here, purely for
symmetry. Its 6-line body stays as-is.

## 13. QV3-06 exclusion

QV3-06 relates records to the authoritative schema authority — a
different relation (descriptor/schema space, not identity ordering). No
schema caching, memoization, or pointer smuggling into the bundle. It
remains a separate, unchanged validator. PROVEN scope boundary.

## 14. Scratch lifetime / staleness

**PROVEN** control flow in `instantiateAggregateResultValue`
(`SourceResultInstantiation.h`): the prospective views
(valuesView/graphView/childView) are constructed once, after which
**no mutation of any view occurs** — the six validators take const
spans, and the delta commit happens in the caller after the function
returns. A scratch bundle built immediately after the views and
destroyed at scope end cannot go stale: staleness is impossible by
construction, not by discipline.

Lifetime law for the future implementation: stack-local to one
prospective-world validation; no Frame/Analyzer member, no global/static
cache, no generation counter, no cross-call reuse. The bundle stores
pointers/indices into the views whose lifetime strictly contains it.

## 15. Malformed-world safety

Scratch construction is: fill three vectors from arbitrary spans, sort
them. Total over the entire representable input domain — no unchecked
dereference, no invariant assumption, no rejection path. Sorting raw
pointers/ids of live view elements is UB-free regardless of content.
Duplicate ids, cycles, bogus types: all just data to the builder.
PROVEN by the construction's shape (identical in kind to what every I1
validator already does internally).

## 16. Short-circuit implications

Chain order QV01→QV02→QV03→QV04→QV05→QV06 with short-circuit is
unchanged semantically: scratch-aware validators return the same bools,
so the same chain fires the same way. Two performance-only deltas on
malformed worlds:

- the bundle is built before QV01 runs, so a world failing QV01 pays
  for parentIndex/childOwnerIndex construction it never uses
  (error path only — malformed prospective worlds do not occur in
  healthy compilations; MEASURED benchmark worlds never fail);
- exception behavior: the only new failure mode is allocation of the
  bundle before QV01 instead of inside each validator. `bad_alloc` is
  not part of the compiler's recoverable semantic contract today —
  there is no `catch` of allocation failure anywhere in the driver or
  producer path (PROVEN, grep-verified); the current validators
  allocate already. Observable behavior (bool results, diagnostics,
  exit codes) is unchanged.

## 17. Architecture option A vs B

| criterion | A: shared scratch + scratch-aware detail overloads | B: one `validateAggregateWorld(W)` bundle |
|---|---|---|
| semantic risk | low — each validator body keeps its own conjunct structure | low — same |
| code duplication | 2 paths per predicate (standalone I1 body + scratch-aware body) | same 2 paths (bundle internals + standalone) |
| API surface | +1 detail scratch type, +4 detail overloads; public span APIs unchanged | +1 source-layer function; public span APIs unchanged |
| short-circuit fidelity | exact (caller chains the overloads) | exact (internal chain) |
| fit to other call sites | construction/publication/copy/move/retire paths call DIFFERENT subsets (e.g. `AggregateConstructionSemantics.h:285-289` runs 01+cleanup+02+03+04; `:403-408` adds 05; retireAggregateCleanup runs cleanup+05+02+03+04) — per-validator overloads can serve any subset later | fixed QV-010 chain fits only `instantiateAggregateResultValue`; all other sites keep standalone calls |
| testability | per-validator oracle comparison A/B plus chain comparison C | chain-level only for the bundle |
| reuse elsewhere | optional, per-site adoption | none |
| maintenance | one extra detail header section | one extra function |

**Decision: Option A.** The other production call sites prove the
validator subsets are not uniform (PROVEN, citations above); a fixed
bundle serves only the QV-010 chain, while detail overloads preserve
every option without expanding public API. Placement: scratch type +
scratch-aware overloads in `namespace dualj::semantics::detail` (the
AggregateValueSemantics/SemanticState layer where the predicates live);
the hot path in `SourceResultInstantiation.h` builds the bundle and
chains the overloads.

## 18. Expected savings model

Duplicated work per call (**MEASURED** I2 counters, Full-KG medians):

- V identities filled+sorted twice: 4,247,508 entries by QV3-01 (8 B)
  and 4,247,508 by QV3-04 (8 B pointer). Sharing removes ONE full
  fill+sort of V.
- M parents filled+sorted twice: 257,140 entries by QV3-02 (8 B) and
  257,140 by QV3-03 (16 B). Sharing removes ONE fill+sort of M.
- Not removed: childOwnerIndex sort (2,057,120 entries, single
  consumer), QV3-03's 2,057,120 lookups, QV3-04's 2,314,260 lookups,
  QV3-06, QV3-07, copies, commit.

Savings estimate (Full-KG timers, MEASURED bases):

- Value side: QV3-01 = 30.17 ms ≈ fill+sort+scan of 4.25M 8-byte ids.
  The shared build pays that once with 16-byte entries (~1.2–1.5× the
  8-byte sort). Saving = QV3-01 eliminated minus width penalty:
  **lower bound ≈ 15 ms, plausible ≈ 20–25 ms, ceiling 30.17 ms**.
- Parent side: QV3-03's index build is fill+sort of 257k entries, an
  estimated 10–20% of its 43.05 ms (the bulk is 2.06M lookups).
  **Saving ≈ 4–9 ms.** (INFERENCE from counter volumes; the 257k-entry
  sort is ~16× smaller than the V sort whose fill+sort is 30 ms.)
- Allocation reduction: 6 scratch vectors → 3 per call; secondary.

**Full-KG plausible total: ≈ 25–35 ms** of the 274.5 ms QV01..05 family
(≈ 9–13% of the family) → check ≈ 0.59 s → ≈ 0.555–0.565 s
(**≈ 4–6% of total check**). n=800 ladder: QV3-01 removal ≈ 40–48 ms of
1840 ms check (~2.2–2.6%). These are estimates from fill/sort volumes,
not summed timer values; the shared build's wider entries partially
offset the removed sort.

## 19. Amdahl ceiling

Even perfect deduplication removes only the duplicated sorts.
Full-KG ceiling: 590 − (30.17 + ~8) ≈ **552 ms** (max ~6.4% of check).
Everything else remains: QV3-04's sort (as the shared build) + its
2.31M lookups (159 ms class), QV3-02's childOwner sort + coloring,
QV3-03's lookups, QV3-06 (~31 ms), QV3-07 (~32 ms), copies (~32 ms),
commit (~22 ms), and the ~32% of check time outside aggregate
instantiation. Any claim beyond ~6% Full-KG from this architecture is
unrealistic. **MEASURED inputs, INFERENCE projection.**

## 20. Existing IndexedValueRegistry opportunity (secondary)

R0 proved `IndexedValueRegistry::identities_` is sorted by construction
(`SemanticState.h`). A merge-based prospective value index (old sorted
index + sorted delta, O(V + a log a) instead of O(V log V)) would need
id→record mapping in sorted order — but `identities_` is parallel to
`records_` only as a SET; it carries no record position, so building
(id → record) still requires either a sort of records_ or an enhanced
side index storing (id, recordIndex). Exploiting it therefore requires
(a) an `IndexedValueRegistry` representation extension and (b) passing
the indexed type (not a stripped span) into
`instantiateAggregateResultValue` — an interface change to the
prospective path. **Assessment: real but strictly second-order; higher
proof/representation burden than self-establishing scratch. Record as a
possible follow-up only if Option A's measured win justifies continuing
this lane. Do not bundle it into the scratch gate.** HYPOTHESIS on
benefit size; PROVEN on the representation gap.

## 21. Delta identities / monotonic mint (context note)

R0 proved frame-local minting is strictly increasing; I1 verified the
`minted` vector is therefore sorted by construction, while
`createdValues` is emitted post-order (unsorted). A hot-path-only
scratch builder COULD sort just the a delta ids and merge — but this is
knowledge about the hot path's own delta, never about arbitrary spans.
Per the gate law, standalone validators must remain self-establishing;
any monotonicity exploitation belongs exclusively to the hot-path
builder and requires the section-20 interface work. Recorded as
context for that secondary candidate; not part of the recommended gate.

## 22. Oracle/test design (for the implementation gate)

Extend `AggregateValidationEquivalenceTest.cpp` with a THIRD evaluation
path:

- (A) standalone fast validator == reference (existing, unchanged);
- (B) scratch-aware detail overload == reference, per validator, on
  every pinned + generated world (scratch built from the same world);
- (C) chain-level: the scratch-aware short-circuit chain result ==
  reference chain result on every world (catches any
  early-build/eager-scratch divergence).

Existing coverage is kept: 50 pinned worlds (including the QV3-03
duplicate-parent first-match pair, cycles, scrambled orders), 12,000
fixed-seed generated worlds, 72,000 predicate comparisons; the scratch
path adds its own comparisons over the same worlds. The frozen
reference implementations remain untouched and algorithmically
independent.

## 23. Benchmark design (for the implementation gate)

Reuse the F7-3I2 `DUALJ_PERF_DETAIL` infrastructure: add
`aggregate_scratch_build_ns` (and per-validator scratch-aware timers on
the hot path). Success accounting, exactly:

    old:    qv01 + qv02 + qv03 + qv04 + qv05            (standalone)
    new:    scratch_build + qv01' + qv02' + qv03' + qv04' + qv05

Build cost is never hidden. Benchmarks: flat Cell ladder
(100/200/400/800) + Full-KG, Release, 1 warmup + 3 runs, medians;
interleaved trace on/off A/B to re-verify < 5% instrumentation overhead
(I2 methodology). Acceptance signal: new ≤ old − 15 ms on Full-KG
aggregate family AND no exponent regression on the ladder.

## 24. GO / NO-GO criteria evaluation

| criterion | verdict | evidence |
|---|---|---|
| A. scratch buildable from arbitrary malformed spans | YES | section 15 (PROVEN) |
| B. derived data only, no validity assumptions | YES | sections 5/8–11: entries are (id, index/pointer) arrangements; every predicate is evaluated by its own validator body (PROVEN) |
| C. QV01..04 reproduce reference predicates exactly | YES | sections 8–11 (PROVEN) |
| D. QV3-03 first-match preserved | YES | (parent, inputIndex) order; I1-pinned test pair (PROVEN) |
| E. QV3-04 duplicate rejection internal | YES | gate scan inside QV3-04 body before lookups (PROVEN) |
| F. no mutation between scratch build and validation end | YES | section 14 (PROVEN control flow) |
| G. standalone validator APIs unchanged | YES | Option A adds detail overloads only (PROVEN design) |
| H. savings material | YES, modest | ~9–13% of the QV01..05 family, ~4–6% of Full-KG check (MEASURED-based estimate) |
| I. no persistent cache/index | YES | stack-local per call (design law, section 14) |

No NO-GO condition (section 30 of the gate) triggers. **GO.**

Honest framing: the saving is a modest constant-factor win on an
already sub-second Full-KG. The justification is that the proof burden
is near zero (the I0/I1 oracle machinery covers it) and the change is
small and reversible — not that it transforms the runtime.

## 25. Recommended implementation boundary (next gate — NOT this one)

1. Add `detail::AggregateWorldValidationScratch` (working name) in the
   semantics layer: `valueIndex` (V entries), `parentIndex` (M
   entries), `childOwnerIndex` (E entries); one builder from
   (valuesView, graphView) spans; eager, total, deterministic.
2. Add four scratch-aware detail overloads
   (`isValueRegistryWellFormed`, `isAggregateRegistryWellFormed`,
   `isAggregateRegistryTypeCoherent`, `isAggregateValueRegistryCoherent`
   — scratch-taking forms) that keep each predicate's own conjunct
   structure and internal gates. QV3-05 stays standalone; QV3-06
   untouched.
3. `instantiateAggregateResultValue`: build the bundle after the
   prospective copies; chain the overloads with the identical
   short-circuit. Standalone I1 validators remain for all other call
   sites and tests.
4. Extend the equivalence oracle per section 22 (paths A/B/C); all
   existing cases kept.
5. Extend PerfDetail with `aggregate_scratch_build_ns`; benchmark per
   section 23; verify trace-off byte stability and < 5% overhead.
6. Commit only if oracle + regression matrix + lit are green and the
   measured Full-KG family saving ≥ the 15 ms lower bound; otherwise
   report and stop this lane.

## 26. Explicit non-actions

No scratch sharing implemented; no validator algorithm changed; no
interface changed; no caching/memoization; no QV3-05/QV3-06/QV3-07 work;
no certified delta; no IndexedValueRegistry signature propagation; no
monotonic-mint exploitation; no benchmark or instrumentation changes;
no production file touched. Research document only.

## 27. Safety/WIP evidence

Rescue `~/dev/tmp/dualj-f7-3i3r-20260826-105400/` holds the git-truth
snapshot, 0-byte start diffs, the untracked list, and the read-only WIP
archive + SHA-256 checksums (94 files). No protected file was read for
modification, moved, or committed. Forbidden commands: zero. No builds
were required (research-only; I2 counters already provided the cost
model). No push.

## 28. Final status

F7-3I3R complete. **GO for Option A**: an ephemeral, read-only,
non-authoritative three-index scratch bundle (value / parent /
child-owner), stack-local to one prospective-world validation, consumed
by scratch-aware detail overloads that preserve every independent
predicate, QV3-03 first-match, QV3-04's internal gate, chain
short-circuit, and all standalone validator contracts. Expected Full-KG
saving ≈ 25–35 ms (plausible), 38 ms ceiling; modest, material, and
near-zero semantic risk. Next gate: the section-25 implementation
boundary — not started here.
