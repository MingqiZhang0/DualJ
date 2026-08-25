# DUALJ F7-3R0 — QV-010 Semantic Predicate & Complexity Decomposition

Gate: F7-3R0 (research-only). Branch `feat/dualj-0.0.3`.
Production code modified: **0 files**. This document is the only repository output.

Evidence labels used throughout: **PROVEN** (read directly from source, file:line
cited), **STRONG EVIDENCE** (multiple consistent source facts), **INFERENCE**
(derived from proven facts), **HYPOTHESIS** (plausible, unproven), **UNKNOWN**.

---

## 1. Executive conclusion

QV-010 is **primarily case 1: an unnecessarily quadratic implementation of
cheaper exact predicates**, with one sub-check (validator 6, authority
consistency) that is a per-record local check wrapped in an O(M) re-derivation
loop, and one sub-check (acyclicity) that is structurally global but still
computable in near-linear time by standard functional-graph cycle detection.

Concretely (**PROVEN**, sections 3–7):

- All six whole-world validators in `instantiateAggregateResultValue`
  (`include/DualJ/Source/SourceResultInstantiation.h:189-194`) are **pure
  boolean predicates**: they return `bool`, allocate nothing (except
  validator 6's schema temporaries), produce no diagnostics, and have no
  observable first-failure precedence (any failure maps to the same single
  generic diagnostic at the caller).
- Every quadratic/cross-product check inside them is a **uniqueness**,
  **membership**, or **relation-join** predicate over strongly-ordered
  identities (`ValueInstanceId` is a `StrongId` with `operator<=>`,
  `include/DualJ/Semantics/SemanticTypes.h:134-148`). Each is exactly
  computable in O(N log N) by sort+adjacent or binary-search algorithms
  **with zero new representation assumptions and zero semantic change**.
- The authoritative Analyzer world already maintains a sorted identity side
  index (`IndexedValueRegistry::identities_`,
  `include/DualJ/Semantics/SemanticState.h:122-192`), but the prospective
  validation path discards it: it converts the registry to a plain span,
  deep-copies it into a `std::vector`, and runs the O(V²) span overload
  (**PROVEN**, `SourceResultInstantiation.h:177-195`).

Recommended first F7-3 implementation boundary (section 17):
**Candidate A — exact-equivalent fast-full validator** (keep the full
prospective-world proof, compute the same six predicates in
O(S log S) instead of O(S²)). Predicted: per-call cost O(S²) → O(S log S),
total over n aggregate results O(n³) → O(n² log n); Full-KG QV-010 share
~18.5 s → plausibly well under 1 s (Fermi cross-check in section 15).
Candidate B (index/summary assist, e.g. per-type schema memo for validator 6)
is an optional refinement; Candidate C (certified delta) is explicitly
deferred — it is unnecessary if A lands and carries a far higher proof burden.

---

## 2. Git truth / starting state

**PROVEN** (recorded in rescue directory
`~/dev/tmp/dualj-f7-3r0-20260825-224135/`, SHA-256 checksums in
`SHA256SUMS.txt` there):

- `git rev-parse HEAD` = `77b3d621195871e30d34ff1d76b02181d51bc376`
  (= tag `v0.0.2`, = `main`), matching the expected 0.0.3 starting ancestry.
- `git branch --show-current` = `feat/dualj-0.0.3`, up to date with origin.
- `git diff` and `git diff --cached` were **empty** (both archived as 0-byte
  files): no tracked modifications at start.
- Untracked files: 38 entries including `docs/DUALJ_F7_3_RESEARCH_CONSTITUTION.md`
  and the protected WIP benchmark/physics examples under `examples/`. All
  archived read-only into `untracked-files.tar` in the rescue directory
  (60,989,440 bytes, sha256
  `7bf18d53c052280391d04b42e9aa924dfb8ac99c7dc3aa44f3af5b7f90b45bd9`).
  None were added, moved, renamed, formatted, or deleted.
- One worktree only (`git worktree list --porcelain`).

---

## 3. Exact QV-010 call graph

### 3.1 Entry chain (PROVEN)

```
Analyzer::analyzeCall                       lib/DualJ/Source/SourceResultProducer.cpp:5236-5795
  └─ post-kernel result section             :5644-5794   (F7-2: ~98% of one run)
       └─ Analyzer::instantiateOwnedResult  :826-884     (callsite :5732,
            │                                            per Owned+SemanticallyIndependent result)
            ├─ nominal: dualj::source::instantiateAggregateResultValue
            │             include/DualJ/Source/SourceResultInstantiation.h:150-201
            │             (callsite :841-844)
            └─ builtin: registerOwnedValue  :778-815     (cheap, O(1) amortized)
```

Second entry: `Analyzer::registerParameter` (`SourceResultProducer.cpp:900-986`,
callsite `:922-925`) uses the same `instantiateAggregateResultValue` per
nominal-typed parameter, once per `prepareFrame` (`:1358`) per
`analyzeFunction` run (**PROVEN**).

Frequency (**PROVEN**): each function body is analyzed **exactly twice** —
once by contract formation (`formSourceCallableContracts` →
`ContractFormer::formContract` → `analyzeDualJSourceFunctionResultImpl`,
`lib/DualJ/Source/SourceCallableContractFormation.cpp:524`) and once by result
production (`analyzeDualJSourceResults` → `Analyzer::analyzeRoots`,
`SourceResultProducer.cpp:5924-5960`). Each record is formed exactly once
(state guard `SourceCallableContractFormation.cpp:475-477`); there is no
convergence loop. So `instantiateAggregateResultValue` executes **2× per
aggregate-returning source call site** and **2× per nominal parameter**
(once per run each). This matches frozen F7-2 evidence (§8/§10 there) and is
a constant factor, not the F7-3R0 target.

### 3.2 Inside `instantiateAggregateResultValue` (PROVEN, `SourceResultInstantiation.h:150-201`)

Phase 1 — recursive instantiation `detail::instantiateAggregate` (`:62-139`):
per fresh identity minted (a = total fresh identities for this result tree):

| Step | Helper | File:line | Cost per mint |
|------|--------|-----------|---------------|
| schema derivation | `deriveAuthoritativeAggregateSchema` | `SourceAggregateSemantics.h:60-80` (called at `SourceResultInstantiation.h:75`, once per recursion level) | O(T + k·T) + 1 heap allocation (T = program nominal types, k = fields) |
| parent freshness | `isFreshValueInstanceId` (span overload) | `SemanticState.h:214-223` (called at `:80`) | O(V) linear scan |
| parent freshness | `detail::isFreshInAggregateGraph` | `AggregateValueSemantics.h:362-374` (called at `:81`) | O(M + E) scan |
| minted-set check | inline loop | `SourceResultInstantiation.h:83-86` | O(a) linear |
| child freshness | same two helpers | called at `:101-103` | O(V + M + E) per child mint |
| formation gate | `source::formAggregateValue` → `detail::formAggregateValue` | `SourceAggregateSemantics.h:116-127`; `AggregateValueSemantics.h:303-341` (called at `:114`) | O(k²) dense-ordinal/uniqueness checks + 1 schema re-derivation O(T + k·T) + allocation |
| ValueRecord dedup | `emitValueRecord` lambda | `SourceResultInstantiation.h:121-130` | O(a) linear per emit → O(a²) per call |

Phase 2 — prospective world construction (`:177-188`): three whole-world
deep copies `valuesView` (V records), `graphView` (M records **+ E child
entries, one `std::vector` allocation per record**), `childView`
(C obligations). Cost O(V + E + C) copies, O(M + 3) allocations.

Phase 3 — the six whole-world validators (`:189-194`), short-circuit `&&`:

| # | Validator | File:line |
|---|-----------|-----------|
| QV3-01 | `isValueRegistryWellFormed(valuesView)` | `SemanticState.h:194-205` |
| QV3-02 | `isAggregateRegistryWellFormed(graphView)` | `AggregateValueSemantics.h:122-165` |
| QV3-03 | `isAggregateRegistryTypeCoherent(graphView)` | `AggregateValueSemantics.h:191-211` |
| QV3-04 | `isAggregateValueRegistryCoherent(valuesView, graphView)` | `AggregateValueSemantics.h:244-268` |
| QV3-05 | `isAggregateChildCleanupRegistryWellFormed(childView)` | `AggregateValueSemantics.h:213-221` |
| QV3-06 | `isAggregateRegistryAuthoritativelyConsistent(context, graphView)` | `SourceAggregateSemantics.h:88-110` |

On failure: `std::nullopt`; the caller emits one generic diagnostic
("aggregate call-result instantiation rejected state",
`SourceResultProducer.cpp:846-849`) and publishes nothing. On success the
delta is committed atomically (`:852-868`) via
`IndexedValueRegistry::insert(end, …)` (index-merged append,
`SemanticState.h:166-170`) plus vector appends, plus a provenance dedup loop
O(a·P) (`:858-868`).

### 3.3 Validation closure beyond the entry (census, PROVEN)

The same validators are reused by every aggregate-lane kernel — construction
(`AggregateConstructionSemantics.h:285-289, 403-408`), publication
(`AggregatePublicationSemantics.h:115-120, 177-181, 263-268, 322-326`),
whole Copy/Move/retire (`AggregateValueSemantics.h:436-438, 530-535,
667-672`), source-layer wrappers (`SourceAggregateSemantics.h:143, 166, 191`;
`SourceAggregatePublication.h:55-58, 91-98`; `SourceAggregateConstruction.h:259,
320-321, 473, 503, 602`), and builtin result staging
(`OwnedFunctionResultStaging.h:207-208`). Any F7-3 fast-full implementation
of the six predicates therefore accelerates the entire aggregate lane, not
only call results — but F7-3R0 scopes the *target* to QV-010 only.

Overload dispatch fact (**PROVEN**): `Frame.values` is an
`IndexedValueRegistry` (`SourceResultProducer.cpp:378`) with an implicit
`operator std::span<const ValueRecord>()` (`SemanticState.h:180-182`).
Every QV-010-path consumer takes spans, so the O(N)/O(N²) span overloads
fire even though the owner maintains a sorted side index. The O(1)/O(log N)
overloads (`SemanticState.h:207-212, 225-229`) are reached **only** by the
templated scalar-assignment kernels instantiated from
`applyCanonicalAssignment` / `installIterationBinding`
(`SourceResultProducer.cpp:3714, 3728, 3749, 3763, 3780, 3795, 4556`).

---

## 4. Exact validation inventory

Notation: V = value records, M = aggregate records, E = total child edges
(= Σ children per record), k = fields per aggregate (E = M·k̄), C = child
cleanup obligations, T = program nominal types, a = fresh identities minted
per instantiation, P = provenance entries.

| ID | Function | File | Predicate role | Inputs | Current complexity | Observable? |
|----|----------|------|----------------|--------|--------------------|-------------|
| QV3-01 | `isValueRegistryWellFormed(span<ValueRecord>)` | `include/DualJ/Semantics/SemanticState.h:194-205` | value-identity uniqueness | V | **O(V²)** nested i/j loop | pure bool |
| QV3-02a | `isAggregateRegistryWellFormed` — parent uniqueness | `include/DualJ/Semantics/AggregateValueSemantics.h:125-129` | parent-identity uniqueness | M | O(M²) | pure bool |
| QV3-02b | same — per-record checks | `:130-136` | child≠parent; FieldId uniqueness; child-value uniqueness within record | M, k | O(M·k²) | pure bool |
| QV3-02c | same — single-owner check | `:137-143` | no child value appears in two records | M, E | **O(M·k·E) = O(E²)** per full scan (E per child) | pure bool |
| QV3-02d | same — acyclicity walk | `:147-163` | owner functional graph is acyclic | M, E | **O(M²·E)** worst case (M starts × ≤M+1 steps × O(E) owner scan); O(M·E) on root-only worlds | pure bool |
| QV3-03 | `isAggregateRegistryTypeCoherent` | `:191-211` | root types nominal; nominal child ⇔ record exists with matching type; builtin child ⇏ is a parent | M, E | **O(M·k·M) = O(M·E)** via linear `findAggregateRecord` (`:171-179`) per child | pure bool |
| QV3-04 | `isAggregateValueRegistryCoherent` | `:244-268` | every parent/child value has exactly one ValueRecord with matching type | V, M, E | re-runs QV3-01 O(V²) **plus** O((M+E)·V) linear `typeOf` per parent/child | pure bool |
| QV3-05 | `isAggregateChildCleanupRegistryWellFormed` | `:213-221` | child-cleanup uniqueness by child identity | C | **O(C²)** | pure bool |
| QV3-06 | `isAggregateRegistryAuthoritativelyConsistent` | `include/DualJ/Source/SourceAggregateSemantics.h:88-110` | every record's carriers == authoritative schema of its own type (count, FieldIds in order, types, semantics) | M, E, context | O(M) × `deriveAuthoritativeAggregateSchema` (`:60-80`): O(T) descriptor scan + **1 vector allocation per record** + per-field `typeSemantics` O(T) (linear `TypeUniverse::findInstance`, `include/DualJ/Semantics/TypeUniverse.h:229-238`) → **O(M·k·T)** + M allocations | pure bool |
| QV3-07 | mint freshness ×2 (`isFreshValueInstanceId` span + `isFreshInAggregateGraph`) | `SemanticState.h:214-223`; `AggregateValueSemantics.h:362-374`; called `SourceResultInstantiation.h:80-81, 101-103` | minted identity ∉ values, ∉ graph | V, M, E per mint | O(V + M + E) per mint → **O(a·(V+E))** per call | pure bool |
| QV3-08 | minted/emitted dedup loops | `SourceResultInstantiation.h:83-86, 105-107, 121-130` | no duplicate mint; one ValueRecord per identity | a | O(a²) per call | pure bool |
| QV3-09 | `detail::formAggregateValue` gates | `AggregateValueSemantics.h:303-341` | nominal type; dense ordinals 0..n-1; unique FieldIds/ordinals/owner; child count == schema; children unique, ≠ parent | k | O(k²) per recursion level (+schema re-derivation O(T+k·T) via the L1 wrapper) | pure bool |
| QV3-10 | prospective copies | `SourceResultInstantiation.h:177-188` | (not a predicate — the prospective-world construction) | V, M, E, C | O(V+E+C) copies, O(M+3) allocations | n/a |

All ten are called **once per aggregate instantiation** (QV3-07/08/09 are
per-mint/per-level inside the same single call). None mutate the input
registries; none produce diagnostics; the only allocation among the
validators is QV3-06's per-record schema vector (and QV3-09's schema inside
formation). **PROVEN** by full-body reads of every function listed.

Refinement of the frozen census (**PROVEN**, not a contradiction): the
census/F7-2 list QV-002 as "O(M²)". Exact derivation gives
O(M² + M·k² + E² + M²·E) worst case; on flat worlds (no nested aggregates,
chains absent) the acyclicity walk degrades to O(M·E) and the single-owner
scan dominates at O(E²) — still consistent with the measured ~n³ total, but
nested-aggregate worlds make a *single* validation O(M²·E) = O(S³), which
would raise the total toward O(n⁴). The E² and M²·E terms matter for the
benchmark design (section 18 must include nested-aggregate ladders).

---

## 5. Logical registry semantics

**PROVEN** from definitions and the mutation census (section 8.3):

| Registry | Physical type | Logical object | Order semantic? | Duplicates semantic? | Key/index |
|----------|---------------|----------------|-----------------|----------------------|-----------|
| `Frame.values` (`SourceResultProducer.cpp:378`) | `IndexedValueRegistry` = `vector<ValueRecord> records_` + sorted `vector<ValueInstanceId> identities_` | **Set** of ValueRecords, keyed by ValueInstanceId (a partial map id→(type, storage)) | **No** — `records_` is publication order; class comment: "Records remain in their canonical publication order … without imposing an ordering semantic" (`SemanticState.h:116-121`) | Illegal (uniqueness is THE predicate; enforced incrementally by `tryPushBack`/`tryAppend`, `abort` on violation) | Key = ValueInstanceId; **authoritative sorted side index `identities_`** (representation invariant by construction) |
| `Frame.aggregateGraph` (`:386`) | `std::vector<AggregateValueRecord>` | **Partial map** parent-id → record (parent unique per QV3-02a); per record, children form an **ordered sequence keyed by FieldOrdinal** | Registry order: **No** (append-only publication order). **Children order: YES** — QV3-06 compares carriers positionally against declaration-order schema | Parent duplicates illegal; child-value duplicates illegal globally (single owner) | Key = parent ValueInstanceId; **no side index** (`findAggregateRecord` is a linear scan) |
| `Frame.aggregateChildCleanup` (`:387`) | `std::vector<AggregateChildCleanupObligation>` | **Partial map** child-id → (parent-id, active); a cleanup ledger anchored to parent value identity | No | Child duplicates illegal (QV3-05) | Key = child ValueInstanceId; no index |
| `Frame.cleanup` (`:379`) | `std::vector<CleanupObligation>` | **Partial map** value → (scope, carrier, active) — external cleanup ledger | No | Value duplicates illegal (`isCleanupRegistryWellFormed`, `SemanticState.h:398-409`) | Key = ValueInstanceId; no index |
| `Frame.provenance` (`:388`) | `std::vector<ValueLifetimeProvenance>` | **Event history / set** keyed by value (dedup-by-value on some append paths, e.g. `:858-868`) | Append order is event order but no validator consults it | Deduped by value on the instantiate path | Key ≈ value; no index |
| `minted` / `emitted` (instantiation locals) | `std::vector<ValueInstanceId>` | **Sets** (uniqueness witnesses) | No | Illegal (checked) | none (linear scans) |
| `TypeUniverse::instances_` (`TypeUniverse.h:244`) | `std::vector<NominalInstanceRecord>` | **Partial map** NominalTypeInstanceId → (declaration, TypeSemantics?) | No | Illegal (interning scan before insert, `:102-117`) | Key = instance id; **no index — linear scans** (`findInstance:229-238`, `canonicalInstance`) |
| `SourceProgramTypeContext::descriptors_` (`SourceProgramTypeContext.h:202`) | `std::vector<SourceNominalTypeDescriptor>` + `std::map<std::string, size_t> declarationsByName_` | **Set** of nominal descriptors keyed by declaration/instance; name map is the index | Field order inside a descriptor: **YES** (declaration order is schema order) | Illegal by formation diagnostics | By-name: `std::map` O(log n); by-instance: **linear scan** (`findAuthoritativeNominalDescriptor`, `SourceAggregateSemantics.h:42-54`) |

Consequence: every registry the six validators scan is logically a
**set/map keyed by a strongly-ordered identity**. None of the quadratic
predicates is order-sensitive in its input. This is what makes
order/index-reduction exact rather than approximate. (**PROVEN** for the
container facts; the logical reading is the direct statement of the
validators' own comments and loops.)

---

## 6. Predicate normal forms

Each entry: the **semantic predicate** (what is proved) vs the **current
algorithm** (how it is computed today). Derived from the implementation
bodies; **PROVEN**.

- **QV3-01** — Predicate: `∀ x,y ∈ V: x ≠ y ⇒ id(x) ≠ id(y)`.
  Algorithm: nested i/j loops O(V²).
- **QV3-02a** — Predicate: `∀ r,s ∈ A: r ≠ s ⇒ parent(r) ≠ parent(s)`.
  Algorithm: nested loop O(M²).
- **QV3-02b** — Predicate: `∀ r ∈ A: (∀ c ∈ children(r): value(c) ≠ parent(r))
  ∧ (∀ c,d ∈ children(r): c ≠ d ⇒ field(c) ≠ field(d) ∧ value(c) ≠ value(d))`.
  Algorithm: per-record nested loops O(k²).
- **QV3-02c** — Predicate (single owner): `∀ c ∈ E: |{ r ∈ A : c ∈ children(r) }| = 1`.
  Algorithm: for each child, scan all other records' children O(E) → O(E²).
- **QV3-02d** — Predicate (acyclicity): the owner relation
  `owner(v) = the r with v ∈ children(r)` (functional once 02a/02c hold)
  has no cycle reachable from any record. Current specification is
  operational: "walking owner links from any start terminates within
  size() steps". Algorithm: M restarts × (≤M+1) steps × O(E) scan = O(M²·E).
- **QV3-03** — Predicate: `∀ r ∈ A: nominal(type(r))` ∧
  `∀ r ∈ A, ∀ c ∈ children(r): nominal(type(c)) ⇒
    (∃! r' ∈ A: parent(r') = value(c) ∧ type(r') = type(c))` ∧
  `¬nominal(type(c)) ⇒ ¬∃ r' ∈ A: parent(r') = value(c)`.
  Algorithm: linear `findAggregateRecord` per child O(M) → O(M·E).
- **QV3-04** — Predicate: QV3-01(V) ∧
  `∀ r ∈ A: typeOf_V(parent(r)) = type(r)` ∧
  `∀ c ∈ children(r): typeOf_V(value(c)) = type(c)`, where
  `typeOf_V(v)` is the unique record's type (existence+uniqueness implied
  by QV3-01 plus the found-check).
  Algorithm: re-run O(V²) uniqueness + linear scan per lookup → O((M+E)·V).
- **QV3-05** — Predicate: `∀ x,y ∈ C: x ≠ y ⇒ child(x) ≠ child(y)`.
  Algorithm: nested loops O(C²).
- **QV3-06** — Predicate: `∀ r ∈ A: let s = authoritativeSchema(type(r)) in
  |children(r)| = |s| ∧ ∀ i < |s|: field(c_i) = field(s_i) ∧
  type(c_i) = type(s_i) ∧ semantics(c_i) = semantics(s_i)`
  (positional equality against the descriptor's declaration-order schema;
  authoritativeSchema itself = finalized descriptor fields paired with the
  unified typeSemantics query, fail-closed on any gap).
  Algorithm: per record, re-derive the whole schema into a fresh vector
  (O(T) descriptor scan + O(k·T) semantics lookups + allocation), compare
  element-wise → O(M·k·T).
- **QV3-07** — Predicate: `minted_id ∉ ids(V) ∧ minted_id ∉ parents(A) ∧ minted_id ∉ children(A)`.
  Algorithm: two full scans per mint.
- **QV3-08** — Predicate: minted sequence has no duplicates; emitted
  ValueRecords contain each fresh identity exactly once.
  Algorithm: linear membership scans.
- **QV3-09** — Predicate (formation gate): type nominal; schema ordinals
  dense 0..n-1 with unique FieldIds/ordinals/single owner; |children| =
  |schema|; children pairwise distinct and ≠ parent.
  Algorithm: O(k²) pairwise loops.

---

## 7. Current complexity derivation (per single instantiation call)

Let S = V + M + E + C (world size). For the i-th aggregate result in one
frame, S_i grows linearly in i (each call appends a constant number of
records: k+1 values, 1 aggregate record, k edges, ≤k obligations —
**STRONG EVIDENCE** from the commit block `SourceResultProducer.cpp:852-868`
and `formAggregateValue`).

| Term | Cost (flat world) | Worst case (nested/deep chains) |
|------|--------------------|--------------------------------|
| mint freshness (QV3-07+08) | O(a·S) | same |
| formation gates (QV3-09) | O(levels·(k² + k·T)) | same |
| prospective copies (QV3-10) | O(S) + O(M) allocations | same |
| QV3-01 | O(V²) | same |
| QV3-02 | O(M² + E²) | + O(M²·E) acyclicity |
| QV3-03 | O(M·E) | same |
| QV3-04 | O(V² + (M+E)·V) | same |
| QV3-05 | O(C²) | same |
| QV3-06 | O(M·k·T) + M allocations | same |
| **Total per call** | **Θ(S²)** (dominated by V², E², C², cross terms) | **Θ(M²·E) = Θ(S³)** |
| **Total over n results** | **Θ(n³)** (S_i ~ i ⇒ Σ i²) | **Θ(n⁴)** |

This matches the frozen F7-2 measurements (Cell ladder 50→400 calls:
19.7 ms → 5963 ms ≈ n^2.8–3; **PROVEN** as consistency, not re-measured).

Repeated hidden costs recorded (not optimized here): per-record schema vector
allocation in QV3-06 (M allocations/call); deep copy of every record's
children vector in `graphView` (M allocations/call); per-field
`TypeUniverse::typeSemantics` linear scans O(T) (T tiny today);
O(a·P) provenance dedup at commit.

---

## 8. Existing indexes / order guarantees

### 8.1 The value registry IS indexed (PROVEN)

`IndexedValueRegistry` (`SemanticState.h:122-192`):

- `identities_` is **sorted by ValueInstanceId at all times** — maintained
  by `tryPushBack` (`lower_bound` + insert, `:126-134`) and `tryAppend`
  (sort additions + adjacent-dup check + binary-search exclusion + merge,
  `:141-164`). Members are private; the only mutators are these two plus
  whole-object move/copy assignment. **The sortedness of `identities_` is a
  genuine representation invariant (case A of §18 of the gate), established
  and maintained by construction.**
- `records_` is publication order. Its ascending-identity order is **NOT**
  guaranteed: instantiation emits ValueRecords post-order (children before
  parent) while minting is pre-order, so a delta is not internally sorted
  (**PROVEN** from `instantiateAggregate` emit order,
  `SourceResultInstantiation.h:113-133`). Only `identities_` is
  authoritatively sorted.
- Uniqueness is additionally an incremental invariant: `push_back`/`insert`
  `abort()` on duplicate (**PROVEN**, `:136-139, 166-170`) — the class
  comment states the generic span predicate "remains the fail-closed
  authority for unproven external/adversarial spans" (`:120-121`).

### 8.2 But the hot path cannot see the index (PROVEN)

`instantiateAggregateResultValue` takes `std::span<const ValueRecord>`
(`SourceResultInstantiation.h:153-158`); the implicit conversion
(`SemanticState.h:180-182`) strips the index; the validators then run on a
fresh plain vector. So the existing index currently buys the aggregate lane
**nothing**. No new structure is needed for Candidate A, though: sort-based
fast predicates are self-establishing on any input span (section 12).

### 8.3 Mutation census of the Analyzer world (PROVEN; all sites in `SourceResultProducer.cpp`)

- `values`: appends only (`:802, 946, 1708, 2219, 3376, 4565` push_back;
  `:852, 936, 1687, 2043, 2701, 3668` index-merged insert at end);
  whole-registry snapshot/restore via `save/restoreConcreteIterationState`
  (`:420-439`; restore callers `:3263, 3361, 4686`).
- `aggregateGraph`, `aggregateChildCleanup`, `provenance`: **append-only**;
  no erase/pop/clear/sort anywhere; in-place `.active=false` on child
  obligations at `:2117, 2292, 3648`.
- `cleanup`: append-only + in-place element replacement
  (`replaceCleanupObligation:3401-3409`, `:2075`, `:3338, 5754-5755`,
  `.active=false` at `:2113, 2228, 2288, 3352, 3644, 5210, 5302, 5681, 5694`).
- **No code mutates `AggregateValueRecord::children` after commit**; the
  only `children.push_back` sites are inside pre-commit formation/copy
  kernels (`AggregateValueSemantics.h:333, 418`).
- Uniqueness/ordering consequences: every committed identity is freshly
  minted and larger than all existing ones in the frame (see section 9), so
  `identities_` insertions land at the tail — LM-001's O(V) memmove does
  not fire on this path (**INFERENCE** from monotonic mint + append-only
  commits; LM-001 remains out of scope).

### 8.4 Other pre-existing indexes (census cross-check, PROVEN)

`findNamedBindingById` O(1) side index (`SourceResultProducer.cpp:988-1000`);
`findFlowPoint` binary lookup; `FlowStateArena::find` O(1);
`SourceProgramTypeContext::declarationsByName_` std::map O(log n).
Aggregate side: **no index exists** — `findAggregateRecord`,
`findAggregateChild`, child-cleanup lookup, and `TypeUniverse::findInstance`
are all linear scans.

---

## 9. Mint authority audit (PROVEN unless noted)

- **Owner**: the `Frame`. `newValue(frame) = ValueInstanceId{frame.nextValue++}`
  (`SourceResultProducer.cpp:757-759`); `nextValue` is a `std::uint64_t`
  Frame member initialized to 1 (`:396`). It is **Analyzer-local and
  frame-local** — one mint per function-body analysis run; a fresh `Frame`
  per `analyzeFunction` restarts the counter at 1. Separate frames are
  separate worlds (separate registries), so cross-frame id reuse is
  semantically inert.
- **Monotonicity**: strictly increasing within a frame's lifetime. The
  counter is never decremented and **snapshot/restore deliberately excludes
  it** ("ID counters are intentionally outside this saved registry",
  `:406-409`; `ConcreteIterationState` has no counter member). Loop-iteration
  restore cannot roll the mint back. **PROVEN.**
- **Reuse**: impossible within a frame (single-threaded counter; 20 mint
  sites all go through `newValue`).
- **Failed prospective instantiation consumes identities**: YES — minting
  happens inside `instantiateAggregate` before the freshness/validation
  gates can reject (`SourceResultInstantiation.h:79-108`), and nothing
  rolls the counter back on `std::nullopt`. Gaps in the published id
  sequence are therefore possible; monotonicity is unaffected. **PROVEN.**
- **Prospective transaction vs mint state**: the prospective world copies
  only the three registries; the mint counter is neither copied nor rolled
  back — it lives outside the transaction entirely. **PROVEN.**
- **External observability of numeric identity**: NONE. ValueInstanceId
  numerics are never printed, serialized, or embedded in
  diagnostics/JSON/trace: `PublicContractSerialization.h` contains zero
  occurrences; the public contract resolves internal ids to
  `ContractParameterIndex` (`FunctionResultProjectionBridge.h:214-271`;
  `SourceCallableContractFormation.cpp:60`); producer diagnostics are string
  literals + spans; the runtime trace uses a distinct
  `RuntimeValueInstanceId` tag. **PROVEN** (grep-verified census).
- **Indirect observability**: SameValue/AFRESH relations compare identities
  by **equality only** (defaulted `operator==`,
  `FunctionResultEvidence.h:115-117`); freshness is always proved by
  set-membership, never by comparing against the counter; registry
  publication order is never semantically consulted (validators are
  order-insensitive; QV3-06's positional comparison is *children* order,
  not registry order). **PROVEN.**
- **Tail-insertion hypothesis (gate §14)**: CONFIRMED as **INFERENCE** —
  all committed ids are freshly minted, strictly greater than every
  existing id, and committed by end-append, so `identities_` insertions are
  tail insertions/merges on this path. (Not exploited by any F7-3R0
  recommendation; LM-001 untouched.)

---

## 10. Validator observability audit (PROVEN)

All six QV-010 validators (and QV3-07/08/09):

- are `[[nodiscard]] bool` pure functions of their input spans (plus the
  read-only type context for QV3-06/09);
- mutate nothing (all inputs `std::span<const …>`);
- allocate only in QV3-06 (schema temporaries) — allocation is
  unobservable;
- emit no diagnostics, carry no source spans, have no trace output;
- run under a short-circuit `&&` chain, but the chain's first-failure
  identity is **not observable**: every failure path through
  `instantiateOwnedResult` yields the same single generic
  `ResultTransferUnavailable` diagnostic with a fixed message
  (`SourceResultProducer.cpp:845-849`).

**Equivalence requirement therefore: `old(W) == new(W)` as boolean
functions on ALL input spans W**, including malformed ones — the span
predicates are explicitly the "fail-closed authority for unproven
external/adversarial spans" (`SemanticState.h:120-121`), so an optimized
validator must not assume its input is well-formed. Sort/hash-based exact
algorithms satisfy this trivially (they compute the same mathematical
predicate on arbitrary input); algorithms that presume sorted input would
not.

---

## 11. Malformed-state domain (what each validator can detect)

**PROVEN** from the loop bodies:

| Validator | Detectable malformed classes |
|-----------|------------------------------|
| QV3-01 | duplicate value identity (registry-level) |
| QV3-02a | duplicate aggregate parent identity |
| QV3-02b | child == own parent (1-cycle); duplicate FieldId within a record; duplicate child value within a record |
| QV3-02c | shared child (a value owned by two aggregate records) — the single-owner law |
| QV3-02d | owner-graph cycle of any length ≥ 2 (via chain longer than registry) |
| QV3-03 | non-nominal aggregate root type; nominal-typed child missing its aggregate record; nested declared type ≠ nested record type; builtin-typed child masquerading as an aggregate parent |
| QV3-04 | (re-detects duplicate value identity); missing ValueRecord for a parent; missing ValueRecord for a child; ValueRecord type ≠ carrier type (parent or child) |
| QV3-05 | duplicate child cleanup obligation (same child id) |
| QV3-06 | wrong field count; wrong FieldId at a position (wrong order/wrong field); wrong field type; wrong field semantics; record whose type has no finalized authoritative descriptor |
| QV3-07 | minted identity colliding with an existing value record, aggregate parent, or aggregate child |
| QV3-08 | duplicate mint within one instantiation; duplicate ValueRecord emission |
| QV3-09 | non-nominal formation type; non-dense ordinals; duplicate FieldId/ordinal; multi-owner schema; child count ≠ schema; duplicate children; child == parent |

Cross-registry coverage: QV3-04 is the V↔A join; QV3-03 is the A↔A
self-join; QV3-06 is the A↔authority join. Cleanup-vs-graph consistency
(e.g. "obligation parent matches actual owner") is **not** checked by the
QV-010 suite — it is checked at operation time by `retireAggregateSubtree`
(`AggregateValueSemantics.h:621-656`), outside this closure. **PROVEN.**

---

## 12. Exact-equivalent fast-full candidates (RESEARCH ONLY — not implemented)

For every candidate: same predicate, same result on every input (including
malformed), no new representation assumption (each algorithm establishes
its own ordering on its own copy or scan), pure bool, no diagnostics.
`ValueInstanceId` ordering exists (`operator<=>`, `SemanticTypes.h:144`).
All classifications below are **PROVEN** as to feasibility; the algorithms
are standard.

| ID | Classification | Old → New algorithm | Old → New complexity | Equivalence proof sketch | Assumptions |
|----|----------------|---------------------|----------------------|--------------------------|-------------|
| QV3-01 | ORDER-REDUCIBLE (or INDEX-REDUCIBLE where the owner's sorted index is in scope) | nested loop → sort ids copy, adjacent-compare | O(V²) → **O(V log V)** | `∀x≠y: id(x)≠id(y)` ⇔ sorted sequence has no equal adjacent pair (totality of `<=>`); identical accept/reject on every multiset of records | none (sort is self-establishing) |
| QV3-02a | ORDER-REDUCIBLE | sort parent ids, adjacent check | O(M²) → **O(M log M)** | as above | none |
| QV3-02b | LOCAL-PER-RECORD | keep O(k²) (k is the field count of one struct — small and schema-bounded); optionally sort per record | O(M·k²) → O(M·k log k) (or unchanged) | per-record independent predicate | none |
| QV3-02c | ORDER-REDUCIBLE | collect all (child, owner) pairs, sort by child, adjacent check for two distinct owners | O(E²) → **O(E log E)** | multiplicity of each child in the sorted run = owner count; duplicates adjacent after sort | none |
| QV3-02d | INDEX-REDUCIBLE (functional-graph cycle detection) | build child→owner map via one sorted pass, then single three-color DFS/iterative walk over all starts | O(M²·E) → **O(E log E + M)** | once 02a/02c hold, owner is a partial function; "some chain exceeds M steps" ⇔ the functional graph contains a cycle; coloring detects exactly cycles in O(M+E). Must be applied only after 02a-02c pass (same short-circuit shape as today) | none |
| QV3-03 | CROSS-INDEXABLE | sort parent ids once (reuse 02a's sorted array), binary-search per child | O(M·E) → **O(E log M)** | membership+type equality per child is unchanged; only the lookup mechanism changes; missing/wrong-type/masquerade outcomes identical per element, and the predicate is a conjunction of per-element tests | none |
| QV3-04 | CROSS-INDEXABLE (+ reuses QV3-01 result) | uniqueness via sorted ids (as QV3-01); typeOf via binary search in the same sorted array | O(V² + (M+E)·V) → **O(V log V + (M+E) log V)** | the predicate factors as uniqueness ∧ ∀ parent/child lookup-with-type-equality; sorted array answers the same lookups exactly. Note: today QV3-04 re-runs QV3-01 internally; an exact-equivalent fast version must preserve the same standalone behavior for arbitrary callers | none |
| QV3-05 | ORDER-REDUCIBLE | sort by child id, adjacent check | O(C²) → **O(C log C)** | as QV3-01 | none |
| QV3-06 | LOCAL-PER-RECORD (+ SUMMARY-MAINTAINABLE as optional refinement) | keep per-record semantics, but compare **allocation-free**: resolve the descriptor once per record (O(T) scan), walk `descriptor->fields` positionally against `record.children`, calling `typeSemantics` per field only when needed; optional refinement: memoize derived schema per (context, type) — a pure function of immutable-during-analysis inputs | O(M·k·T) + M allocations → **O(M·(T + k·T_field)) with zero allocations**; with per-type memo: O(unique-types·(T+k·T) + M·k) | the predicate is element-wise equality of the record's carriers with the authoritative schema; deriving the schema into a vector vs streaming the same descriptor fields yields identical comparison pairs in identical order (descriptor field order is fixed declaration order) | none for allocation-free streaming; per-type memo requires context immutability during one analysis — **PROVEN**: the context is formed once (`formNominalTypes` one-shot, `SourceProgramTypeContext.h:117-125`) and descriptors never change during analysis |
| QV3-07 | INDEX-REDUCIBLE where caller has the index; otherwise per-mint cost stands | on the prospective path the old-world side is exactly `IndexedValueRegistry::contains` + a graph membership index; a span-only exact version can sort once per call and binary-search per mint | O(a·(V+E)) → **O((V+E) log + a log(V+E))** per call, or O(a log V) with the owner's existing index | freshness is set non-membership; any exact membership structure answers identically | the index-based form needs the indexed owner type at the interface — an interface decision for F7-3, not an assumption about semantics |
| QV3-08 | ORDER-REDUCIBLE | sort the a minted ids, adjacent check; emission dedup likewise | O(a²) → O(a log a) | uniqueness predicate | none |
| QV3-09 | LOCAL-PER-RECORD | unchanged (k tiny); dense-ordinal check can be O(k) via boolean seen-vector | O(k²) → O(k) | ordinals dense 0..n-1 ⇔ every ordinal < n and all distinct | none |

No candidate requires `unordered_map`, new container types, or any change
to the authoritative registries. Every candidate preserves fail-closed
behavior on adversarial spans because each computes the identical
mathematical predicate.

---

## 13. Representation assumptions audit (gate §18)

What each candidate relies on, and where that property is established:

1. **`ValueInstanceId` is totally ordered** — established by
   `StrongId::operator<=>` (`SemanticTypes.h:144`). Representation-level,
   permanent. Needed by every sort-based candidate.
2. **Descriptor field order == schema order == record children order** —
   established by `deriveAuthoritativeAggregateSchema` iterating
   `descriptor->fields` in order (`SourceAggregateSemantics.h:70-78`), by
   formation writing children in schema order
   (`AggregateValueSemantics.h:327-339`), and by QV3-06 itself being the
   positional equality check. Needed only by QV3-06's streaming form —
   and it *is* the predicate, so no new assumption.
3. **Context immutability during analysis** (only for the optional
   per-type schema memo): `formNominalTypes` is one-shot
   (`SourceProgramTypeContext.h:117-125`); no production code mutates
   descriptors after formation. **PROVEN** by the one-shot guard; the memo
   remains optional.
4. **NOT relied upon**: `records_` being sorted (false in general, section
   8.1); publication order having any meaning; mint tail-insertion
   (true but unused); input spans being well-formed (explicitly not
   assumed — section 10).
5. **If a future interface passes `IndexedValueRegistry` instead of spans**
   into the instantiation path, `identities_` sortedness is a
   construction-maintained invariant (section 8.1) — case A, safe to
   exploit. That is an interface choice, not a semantic change.

---

## 14. Prospective copy cost model (QV3-10, quantified)

Per aggregate instantiation i (**PROVEN** from
`SourceResultInstantiation.h:177-188` and the delta commit):

- copied: V_i ValueRecords (trivially copyable) + M_i AggregateValueRecords
  **with deep-copied children vectors** (E_i child entries, M_i separate
  heap allocations) + C_i obligations;
- allocations per call: ≥ M_i + 3 for the views, +1 per recursion level for
  schema derivation, +1 per record for QV3-06 schema temporaries
  → Θ(M_i) allocations;
- copy complexity per call: Θ(S_i); over n calls: **Θ(n²)** element copies
  and **Θ(n²)** small allocations.

Prediction: after a fast-full validator lands, this Θ(n²) copy+allocation
term becomes the dominant remaining QV-010 cost — but at ~10⁻²–10⁻¹ µs per
element it is 2–3 orders of magnitude below the removed Θ(n³) validation
work (Fermi check in section 15). A copy-reduction step (e.g. delta-only
validation or persistent structures) would only be needed if measurements
later show it; it is NOT part of the first implementation.

---

## 15. Cost models

n = number of aggregate-returning instantiations in one frame (Full-KG
main: 863 call sites, **frozen F7-2 evidence**); S_i ≈ s·i world size at
call i; the whole analysis runs twice (contract + production) — a constant
factor 2 omitted below.

### A. CURRENT

T_current(n) = Σ_{i=1..n} [ Θ(a·S_i)  mint freshness
                          + Θ(S_i)    prospective copies
                          + Θ(S_i²)   six validators (flat world) ]
             = **Θ(n³)** (flat), Θ(n⁴) worst case with deep owner chains.

Fermi cross-check (**INFERENCE**): with ~5 fresh values per Cell call,
S_final ≈ 8·10³; dominant per-call term ≈ c·S_i² with c ≈ 3–6 loop bodies;
Σ c·S_i² ≈ c·s²·n³/3 ≈ 4·64·10⁶·863³/3·10⁻⁶… evaluating directly:
n³/3 ≈ 2.1·10⁸ calls-weighted, times s² ≈ 90 record²-units… the measured
~18.5 s over 2 runs implies ~10¹⁰ elementary iterations total, consistent
with Θ(n³) and the F7-2 Cell ladder exponent ≈ 2.8–3. **Model and
measurement agree.**

### B. FAST FULL VALIDATOR (recommended)

Per call: copies Θ(S_i) + validators Θ(S_i log S_i) + mint freshness
Θ(S_i log S_i) (sort-once-per-call form) or Θ(a·log S_i) (index form).

T_fast_full(n) = Σ [ Θ(S_i log S_i) ] = **Θ(n² log n)**,
with the Θ(n²) copy/allocation term as the irreducible floor of the
prospective design.

Predicted Full-KG effect (**INFERENCE**): the Θ(n³) term (~18.5 s of the
~19 s check) collapses to Θ(n² log n) ≈ 10⁷–10⁸ simple operations ≈ tens of
milliseconds, plus Θ(n²) copies ≈ milliseconds. Expected Full-KG check:
dominated by the remaining ~0.1–0.5 s of non-QV-010 work (contract
formation mechanics, flow analysis, scalar lanes) — plausibly **< 1 s**,
meeting the "excellent" target of gate §25. If QV-005/QV-006/RS-006 then
surface as P1, that is valid progress per the gate.

### C. CERTIFIED DELTA (research comparison only)

If Valid(W) is established once and each instantiation proved only a local
Δ (fresh identities + one new record + ≤k obligations against indexed
membership), per-call cost would be Θ(a·log S + k·T) and total
**Θ(n log n)**. Requirements: a mutation-authority audit proving every
mutator preserves Valid (section 8.3 is the starting inventory), certified
transition lemmas for ~10 mutator sites, and a new proof architecture.
**Not recommended now**: Candidate A already removes the P0 with zero
semantic risk; C's marginal gain (n² log n → n log n) does not justify its
proof burden as the *first* step. It remains documented as the fallback if
the Θ(n²) copy floor ever becomes the bottleneck.

---

## 16. Candidate risk matrix

| Criterion | A: exact-equivalent fast-full | B: index/summary-assisted full | C: certified delta |
|-----------|-------------------------------|--------------------------------|--------------------|
| Semantic risk | **Minimal** — same predicates, same prospective world, same fail-closed behavior on adversarial spans | Low — but adds derived state whose coherence must be maintained | **High** — changes the proof boundary; needs transition lemmas for every mutator |
| Implementation scope | 6 validators + mint/freshness helpers in 3 headers; call-shape unchanged | A + new index/summary ownership (who owns the aggregate-graph index?) | repository-wide mutation audit + new architecture |
| Proof burden | per-check sorting/searching equivalence (sketched in section 12) | A + index coherence invariants | full Valid(W)∧Pre(T)⇒Valid(T(W)) for all mutators |
| Expected complexity | Θ(n² log n) | Θ(n² log n), smaller constants (esp. QV3-06) | Θ(n log n) |
| Expected Full-KG leverage | removes ~18.5 s → likely < 1 s total | same, marginally better | same as A in practice (copy floor dominates after A) |
| Oracle quality | **old validators kept as reference oracle** (constitution §1.4): property-test old==new on random + adversarial spans | same | old full validator becomes the transition oracle |
| Maintenance cost | low (self-contained pure functions) | medium | high |

**Ranking: A > B > C.** The preferred candidate is the lowest-risk design
that plausibly eliminates QV-010 as P0 — Candidate A, with B's per-type
schema memo for QV3-06 as the only optional add-on (it is allocation
removal, not a new authority).

---

## 17. Recommended first F7-3 implementation boundary

**FAST FULL VALIDATOR (Candidate A).** Boundary:

1. Rewrite the bodies of the six validators + `isFreshValueInstanceId`-style
   freshness and the dedup loops as exact-equivalent O(N log N) algorithms
   (section 12), keeping signatures, span interfaces, short-circuit shape,
   and fail-closed behavior identical. The old implementations stay
   available (e.g. as `…Reference` helpers) as the test oracle per the
   research constitution §1.4 — do not delete them.
2. Optional, same gate or immediately after: allocation-free streaming
   comparison in QV3-06 (+ optional per-type schema memo).
3. Do NOT change: the prospective-world transaction, the delta commit, any
   registry type, any interface, LM-001, QV-005/006, RS-006, LS-013, the
   double-run structure.
4. Equivalence evidence required before the performance claim: differential
   tests old==new over (a) all existing unittest fixtures, (b) randomized
   well-formed worlds, (c) adversarial/malformed spans per section 11 —
   each malformed class must be rejected by both implementations.
5. Performance evidence per sections 18/24: the cubic term must be shown
   gone by scaling exponents, not by a single timing.

---

## 18. Benchmark design (research only — for the F7-3 implementation gate)

All benchmarks reuse the existing F7-0/F7-2 harness conventions
(`tools/dualj_bench.py`, `examples/.dualj-scaling/` pattern), Release build,
fixed machine, ≥3 runs, report median.

A. **Aggregate result ladder** (exists from F7-2: Cell-return calls 50 /
   100 / 200 / 400; extend to 800 if time budget allows). Fit log-log
   exponent per phase. Success: total exponent ≤ ~2.2 (n² log n signature)
   vs current ≈ 2.8–3.
B. **Marginal one-update benchmark**: generate a program that builds a
   world of size N (N aggregate results) and then performs exactly one
   more aggregate result; measure the isolated per-update cost
   C(N) = T(N+1) − T(N) via paired runs, or via the F7-2 perf-detail
   timers if still available (`resultCallResultNs`). Current expectation:
   C(N) = Θ(N²); after A: Θ(N log N). This directly tests per-update
   asymptotics with the double-run factor divided out.
C. **Delta-size benchmark**: fixed large old world (e.g. N = 400 Cell
   results), vary aggregate arity k ∈ {1, 2, 4, 8, 16, 32} of the *new*
   result. Current: C(N, k) ≈ Θ(N²) independent of k (whole-world
   validation dominates) — after A: Θ(N log N + k log k). This also
   calibrates the QV3-02c E² term (nested-aggregate variants should be
   added here because section 7 shows deep chains raise the *current*
   worst case to Θ(M²·E)).
D. **Unrelated-world benchmark**: same small aggregate update (fixed k)
   against old worlds of size N that share no types with the new result
   (separate struct declarations). Distinguishes fast-full (cost still
   Θ(N log N) — full-world) from any future certified-delta design
   (Θ(k log N)): if a later Candidate-C proposal claims locality, this
   benchmark is the oracle that proves it.
E. **Equivalence harness** (correctness, not timing): differential
   old-vs-new validator runs over the malformed classes of section 11.

No >90 s pathological runs; the 800-rung of ladder A is the only
potentially slow case under the *current* implementation and may be capped.

---

## 19. GO / NO-GO conditions for the F7-3 implementation gate

GO requires ALL of:

1. This inventory accepted as the exact validation set (six validators +
   mint/formation gates, section 4) — the constitution's STOP rule is met.
2. Candidate A implemented with the reference validators preserved as
   oracle; differential equivalence (section 18E) green, including every
   malformed class in section 11.
3. Full-KG check completes with identical diagnostics/output as v0.0.2
   baseline (semantic observability unchanged).
4. Scaling evidence: ladder A exponent ≤ ~2.2 and marginal benchmark B
   consistent with Θ(N log N) — the cubic term demonstrably gone.
5. `git diff --check` clean; no production deletions beyond the superseded
   validator bodies (which must remain as reference/oracle code);
   protected WIP untouched.

NO-GO (stop and return to research) if ANY of:

- a fast predicate cannot be made exact on adversarial spans (would break
  the fail-closed authority role);
- equivalence testing reveals diagnostic/behavior drift on any existing
  test;
- the remaining Θ(n²) copy floor is shown to dominate after A (then open
  the copy-reduction or Candidate-C research explicitly, as a new gate);
- any proposed step requires changing frozen Struct v0 laws, the
  prospective-world transaction, or semantic observability.

---

## 20. Unknowns / unresolved issues

1. **Exact field count k and nesting depth of Full-KG aggregates**
   (affects whether the Θ(M²·E) worst case is reachable in the flagship
   benchmark) — not re-derived here; the benchmark ladder must include a
   nested-aggregate family to cover it. UNKNOWN.
2. **Whether `resultCallResultNs` perf-detail timers remain wired** in the
   current source for benchmark B (they existed in F7-2; their presence in
   this tree was not re-verified line-by-line). UNKNOWN (low risk:
   wall-clock paired runs suffice).
3. **QV3-06 per-type memo ownership** (who holds the memo across calls if
   the optional refinement is taken) — deliberately unresolved; the
   allocation-free streaming form needs no memo. UNKNOWN (optional).
4. **The Θ(n²) copy floor's real constant** (deep children-vector copies +
   Θ(n²) allocations) — predicted negligible, must be confirmed by
   benchmark B/C after A lands. HYPOTHESIS.
5. **Whether any out-of-tree consumer calls the span validators** assuming
   O(N²) behavior (e.g. timing-dependent tests) — no in-tree evidence;
   the C-API surface was census-clean. STRONG EVIDENCE of absence, not
   PROVEN for out-of-tree.

---

## 21. Safety / untouched WIP evidence

- Rescue directory `~/dev/tmp/dualj-f7-3r0-20260825-224135/` contains
  `git-truth.txt` (HEAD, branch, status, worktree, untracked list),
  0-byte `git-diff.txt` / `git-diff-cached.txt` (clean tracked tree at
  start), `untracked-files.tar` (read-only archive of all 38 untracked
  entries), and `SHA256SUMS.txt`.
- Forbidden commands used: **zero** (no reset/clean/restore/stash/rebase/
  amend/push/add -A; files staged individually at commit time).
- Production/source/test implementation files modified: **0**. This
  document is the only repository change.
- Protected untracked WIP (all `examples/` entries,
  `docs/DUALJ_F7_3_RESEARCH_CONSTITUTION.md`): untouched, uncommitted.
- No Full-KG rerun was performed (frozen F7-2 timings used per gate §31);
  no system tuning; no perf counters changed.

---

## 22. Final status

F7-3R0 research: **complete**. The exact QV-010 validation set is
enumerated (section 4), predicates normalized (section 6), complexities
derived from source (section 7), existing indexes/mint/observability
audited (sections 8–10), malformed coverage mapped (section 11),
exact-equivalent fast-full candidates classified with proof sketches
(section 12), cost models and a recommendation produced (sections 15–17),
and the benchmark + GO/NO-GO design fixed (sections 18–19).

**Answer to the central question**: QV-010 is primarily **(1) an
unnecessarily quadratic implementation of cheaper exact predicates** —
with a small mixture element: QV3-02d (acyclicity) is structurally global
but still near-linear by functional-graph cycle detection, and QV3-06 is
local-per-record wrapped in avoidable re-derivation/allocation. Nothing in
the closure is inherently quadratic. The recommended first production
strategy is **FAST FULL VALIDATOR (Candidate A)**: predicted per-call
Θ(S²) → Θ(S log S), total Θ(n³) → Θ(n² log n), Full-KG ~19 s → plausibly
< 1 s, at minimal semantic risk with the old validators retained as the
equivalence oracle.

Next gate (NOT implemented here): **F7-3R1 / F7-3-impl** — implement
Candidate A under the GO/NO-GO conditions of section 19, with the
differential-equivalence harness and the scaling/marginal benchmark matrix
of section 18.
