# DualJ Struct Phase 4A — Aggregate Evidence Coupling Hardening

Bounded adversarial patch record. This round fixes exactly three
independently reviewed Phase 4 blockers (P4-A type↔schema coupling,
P4-B type↔TypeSemantics coupling, P4-C nested graph type coherence)
without changing the frozen aggregate ownership model. NOT committed;
left as an uncommitted diff for independent review.

## Research Note (gate record, written before any code edit)

**R1 — Where the authoritative nominal field schema lives.**
`SourceProgramTypeContext` owns one `TypeUniverse` and the
`SourceNominalTypeDescriptor` vector of the ONE compiled program
(`SourceProgramTypeContext.h:66-74,98-194`). Each finalized descriptor
carries `instance` (canonical `NominalTypeInstanceId`) and `fields`:
the resolved `SourceNominalFieldSchema{id: FieldId, name, type:
SemanticType}` in declaration order. This is the single authoritative
schema source; no second registry exists or is created.

**R2 — Existing read APIs are sufficient.** For a `SemanticType`:
scan `nominalTypes()` for `descriptor.instance == *type.asNominal()`
with `state == Finalized` (read-only enumeration over already-existing
authoritative data — NOT the forbidden probe-until-failure hack);
the descriptor gives the complete field set/count, canonical FieldIds,
and field SemanticTypes; `typeSemantics(fieldType)`
(`SourceProgramTypeContext.h:144-147`) gives authoritative field
TypeSemantics. No frozen/core file needs modification.

**R3 — What `projectType` proves and cannot prove.** It proves a
FieldPath is valid for a root type (per-segment owner/ordinal/builtin
gates) and resolves the terminal type. It CANNOT prove field-set
completeness (missing fields project fine), and cannot bind a detached
caller-supplied schema to a type. It is not a schema authority.

**R4 — Proving schema ∈ type, not self-consistency.** Compare against
the authoritative descriptor: identical field count, identical FieldIds
in order, identical field SemanticTypes, identical field TypeSemantics
(from `typeSemantics`). Structural self-consistency checks (dense
ordinals, unique fields) remain necessary but are demoted to what they
are: internal consistency, never authority.

**R5 — The sole TypeSemantics authority.** The unified query
`SourceProgramTypeContext::typeSemantics` → `TypeUniverse::typeSemantics`:
builtin intrinsically, nominal via the finalized committed derivation.
Unknown/foreign/unfinalized → `nullopt`, never a guess.

**R6 — Eliminating detached `aggregateSemantics`.** Two structural
moves: (a) the raw Semantics kernels lose the `TypeSemantics` parameter
entirely and instead take a `semanticsOf(SemanticType) -> optional<
TypeSemantics>` resolver, which they apply to the type stored in the
aggregate record — semantics becomes a function OF the type authority,
not a second free assertion; (b) the production Source path passes only
the authoritative context query as that resolver and exposes NO
semantics parameter at all.

**R7 — Raw helper trust boundary.** The pure kernels remain as L0
theorems over already-verified evidence, moved into
`namespace dualj::semantics::detail` and documented PREVALIDATED. Their
evidence inputs (registries, schema, resolver) are trusted; every
production path must enter through the L1 Source boundary.

**R8 — No fake "Verified" proof object.** This round introduces NO
constructible evidence struct. The L1 API simply has no schema/semantics
parameters: it derives both inside the function body from the
`SourceProgramTypeContext`. There is nothing for a caller to forge —
the coupling is achieved by removing the forged inputs, not by wrapping
them.

**R9 — Registry validator partition.**
- Identity: unique parent values, unique child values per record,
  unique FieldIds per record.
- Topology: single owner per child value globally, no self-child,
  acyclic (owner-chain step bound).
- Semantic type coherence (NEW, separately named
  `isAggregateRegistryTypeCoherent`): every record type is nominal;
  every nominal-typed child has a record whose type equals the carrier
  type; no builtin-typed child is a record parent.
`isAggregateRegistryWellFormed` keeps its identity/topology meaning;
kernels require BOTH predicates.

**R10 — Nominal child must have a record: YES.** Frozen model: one
aggregate logical value = one parent V + one child V per field; a
nominal-typed child IS an aggregate logical value, so a missing record
is an incoherent graph. Enforced (fail closed).

**R11 — Builtin child as record parent: NO.** A record parent is an
aggregate value; a builtin-typed carrier claiming the same
ValueInstanceId contradicts the aggregate definition. Enforced
(reject). (This also follows from R9's record-type-nominal rule plus
type equality, but the direct check is kept explicit.)

**R12 — No frozen core file modified.** Confirmed: all authority comes
from existing read APIs (`nominalTypes`, `typeSemantics`, descriptor
fields). Changes are confined to `AggregateValueSemantics.h` (Phase 4's
own file), a new Source seam header, tests, `unittests/CMakeLists.txt`,
and this doc.

```text
RESEARCH GATE: PASS
```

## Design

### L0 — `dualj::semantics::detail` (prevalidated pure helpers)

`AggregateValueSemantics.h` keeps the frozen ownership model and record
types public; the four kernels move into `namespace detail`:

- `formAggregateValue(schema, type, parent, children)` — unchanged
  semantics (evidence-based formation primitive; construction itself
  remains unauthorized).
- `copyAggregateValue(registry, semanticsOf, sourceParent, freshParent,
  mint)` — derives the aggregate's TypeSemantics by applying
  `semanticsOf` to the SOURCE RECORD's stored type; Move → nullopt.
- `moveAggregateValue(values, cleanup, registry, source, destination,
  semanticsOf)` — derives TypeSemantics from the aggregate record's
  type; additionally requires `record.type == source.type` (binding ↔
  record type coherence); Copy → nullopt.
- `retireAggregateCleanup(cleanup, childObligations, registry, parent,
  carrier, semanticsOf)` — derives requiresCleanup from the record's
  type.

All kernels now require `isAggregateRegistryWellFormed` (identity/
topology) AND `isAggregateRegistryTypeCoherent` (semantic coherence) —
an incoherent graph cannot pass Copy, Move, or retirement.

### L1 — `dualj::source` production authority boundary (new)

`include/DualJ/Source/SourceAggregateSemantics.h`:

- `deriveAuthoritativeAggregateSchema(context, type)` — resolves the
  finalized descriptor for `type` and builds the field schema from
  descriptor fields + `context.typeSemantics` per field; any gap →
  nullopt.
- `isAggregateRegistryAuthoritativelyConsistent(context, registry)` —
  every record's carriers equal the authoritative schema of the
  record's type (count, FieldId, field type, field semantics, in
  order). This is the graph-vs-authority check: records formed outside
  the boundary with forged field types or forged field semantics are
  rejected here even when the L0 graph is internally coherent.
- Production operations with NO schema/semantics inputs:
  - `formAggregateValue(context, type, parent, children)`
  - `copyAggregateValue(context, registry, sourceParent, freshParent,
    mint)`
  - `moveAggregateValue(context, values, cleanup, registry, source,
    destination)`
  - `retireAggregateCleanup(context, cleanup, childObligations,
    registry, parent, carrier)`

Each derives schema and/or TypeSemantics from the context inside the
function body, verifies registry authoritative consistency first, and
delegates to the L0 detail helpers. The "three independent assertions"
pattern (caller says type / caller says fields / caller says mode) is
inexpressible on this path.

## Adversarial coverage mapping

- P4-A1 empty-schema forgery → L1 formation has no schema input; zero
  children for a 2-field type fails the authoritative count check.
- P4-A2 foreign-schema forgery → inexpressible at L1; a forged record
  (type B, A's carriers) is rejected by authoritative consistency.
- P4-A3 wrong field type → authoritative consistency rejects.
- P4-A4 forged field semantics → authoritative consistency rejects.
- P4-A5 missing/extra/foreign fields → count/identity mismatch rejects.
- P4-B1..B4 → no semantics input exists at L1; Copy/Move/cleanup mode
  is derived from the record's type through the context; forged modes
  are inexpressible, and mismatched registries (fake or missing
  obligations) fail closed at L0.
- P4-C1 nested type mismatch → `isAggregateRegistryTypeCoherent`.
- P4-C2 nominal child missing record → same validator (fail closed).
- P4-C3 builtin child as record parent → same validator.
- P4-C4 non-nominal record root type → same validator.
- P4-C5..C7 → all three L0 kernels require coherence.

## Results

- `Phase4AggregateOwnershipTest.cpp` (L0, updated to resolver API +
  coherence tests C01-C07): **127 assertions** PASS (was 108).
- `Phase4AggregateEvidenceTest.cpp` (L1, new: A01-A07, B01-B06, C08,
  foreign-domain injection): **80 assertions** PASS.
- Unit binaries: **21/21 PASS** in `build-linux` and `build`
  (20 previous + 1 new). Phase 3B (69) and Phase 3C (80) baselines
  unchanged.
- lit (`check-standalone`): 11 discovered / 10 passed / 1 unsupported
  (baseline preserved).
- Hygiene: `git diff --check` PASS; no trailing whitespace/tabs, no
  merge markers, no secrets in changed files; phase-leakage scan clean
  (single hit is the pre-existing `movedValue` member name — a value
  identity field, not partial-move state).
- Frozen/core files untouched: SourceProgramTypeContext, TypeUniverse,
  SemanticTypes, Place, Phase 3B/3C headers and tests — all unmodified.
- Working tree left UNCOMMITTED for independent review.

---

## P4-D — ValueInstance / ValueRecord Type Coherence

Research note for the final Phase 4A blocker (written before any code
edit; verdicts cite existing kernels).

### Research answers

**R1 — ValueRecord's role.** `ValueRecord { value, type, storage }`
(`SemanticState.h:82-89`) is the semantic state's type fact for one
ValueInstance: identity + type + optional storage, nothing else.
`isValueRegistryWellFormed` (`SemanticState.h:91-102`) guarantees at
most one record per `ValueInstanceId` (R12: uniqueness already exists;
reuse it — the new invariant needed is EXISTENCE + type agreement for
aggregate members, not a redesign).

**R2 — Publication timing.** Existing kernels publish the ValueRecord
atomically with value creation: `copyAssignIntoUninitialized` returns
`createdValue = ValueRecord{freshValue, type, nullopt}`
(`SemanticState.h:174-187`); `initializeFreshValueIntoUninitializedBinding`
returns the `createdValue` record in the same result (`:844-906`);
`moveBindingIdentityIntoUninitialized` mints NOTHING (identity
transfer, `:200-266`); result staging Copy mode mints a fresh
`resultValue` record (`OwnedFunctionResultStaging.h:272-300`). So in
existing architecture a semantically published ValueInstance has
exactly one ValueRecord, created by the same kernel delta that creates
the value.

**R3 — What formAggregateValue is.** A PRE-PUBLICATION structural graph
fragment: it populates the aggregate data structure that the future
Construction phase will publish. It is not a runtime-valid aggregate
state and, after this fix, no runtime operation accepts a merely
structural fragment.

**R4 — What whole Copy produces.** A runtime operation on a
runtime-valid source; its output must therefore be publishable as
runtime-valid: fresh identities need ValueRecord deltas (see R10).

**R5 — Copy elsewhere emits ValueRecord deltas: YES** (R2 citations).

**R6 — Pure predicate suffices: YES.** `valueRegistry ×
aggregateRegistry` consistency requires no construction machinery.

**R7 — Runtime-valid aggregate.** Every parent, child, and nested
descendant ValueInstance has exactly one ValueRecord, and
`ValueRecord.type` agrees with the graph's type claim at that identity.

**R8 — The frozen distinction.**
`graph-structural validity` (formation output) ≠ `runtime aggregate
validity` (value-record-coherent state). No new state machine: the
boundary is which operations require the coherence predicate.

**R9 — Operations requiring runtime validity.** Copy, Move, and cleanup
retirement. Formation remains structural. Field Read (Phase 3C) does
not consume runtime aggregate records — it is a classification; the
identity seam (`findAggregateChild`) operates on states already
admitted by these operations. Phase 3C is NOT modified; the seam is
documented here for later integration.

**R10 — Copy must emit ValueRecord deltas: YES.** This is exactly the
existing Copy law (R2/R5), not construction: a delta of
`ValueRecord{freshId, type, nullopt}` per fresh parent/child, types
taken from the authoritative graph carriers (already source-verified at
L1). No payload/storage allocation, no constructor, no rollback.

**R11 — No frozen file touched: YES.** Confined to
`AggregateValueSemantics.h`, `SourceAggregateSemantics.h`, tests, this
doc.

### The law

Semantic-state coherence (distinct from source authority — two wrong
statements agreeing is not authority, and the P4-A check stays):

```
isAggregateValueRegistryCoherent(valueRegistry, aggregateRegistry):
    isValueRegistryWellFormed(valueRegistry)                (reuse)
    AND for every aggregate record:
        exactly one ValueRecord for record.value exists
        AND valueRecord.type == record.type                 (parent)
        AND for every child:
            exactly one ValueRecord for child.value exists
            AND valueRecord.type == child.type              (child)
```

Nested three-way agreement (carrier type / nested record type /
ValueRecord type) follows transitively: carrier↔record is P4-C,
carrier↔ValueRecord is this predicate.

Runtime operations (Copy / Move / retire) require it; Move mints no
records (same identities, same records, new carrier only); Copy emits
`createdValues` deltas for every fresh identity; formation stays
structural. StorageObject remains irrelevant: the predicate reads only
`value` and `type`.

```text
P4-D RESEARCH GATE: PASS
```

### P4-D implementation record

- New L0 validator `isAggregateValueRegistryCoherent(valueRegistry,
  aggregateRegistry)` in `AggregateValueSemantics.h`: reuses
  `isValueRegistryWellFormed` (uniqueness), adds existence + type
  agreement for every parent/child/descendant. Never consults storage.
- `detail::copyAggregateValue` / `detail::moveAggregateValue` /
  `detail::retireAggregateCleanup` now require it (Copy and retirement
  gained the `valueRegistry` parameter; Move already had it).
  `detail::formAggregateValue` stays a pre-publication structural
  primitive — explicitly documented.
- `AggregateCopyResult.createdValues`: one
  `ValueRecord{freshId, type, nullopt}` delta per fresh identity,
  matching the existing `copyAssignIntoUninitialized` createdValue
  convention. Move mints no records (identities and records preserved;
  only the external carrier changes).
- L1 wrappers threaded the `valueRegistry` parameter through; the
  authority checks (P4-A schema, P4-B semantics derivation) are
  unchanged and still run first.
- Adversarial coverage D01–D13 added to
  `Phase4AggregateEvidenceTest.cpp` (child/parent/nested mismatch,
  storage independence, Move/Copy/retire rejection, missing
  parent/child records, correct-complete acceptance, fresh-Copy
  publication law with composed-state coherence).

### P4-D results

- `Phase4AggregateOwnershipTest.cpp`: **131 assertions** PASS
  (127 → 131; fresh-Copy createdValues law at L0).
- `Phase4AggregateEvidenceTest.cpp`: **132 assertions** PASS
  (80 → 132; D01–D13 + updated call sites).
- Unit binaries: **21/21 PASS** in `build-linux` and `build`.
- lit: 11 discovered / 10 passed / 1 unsupported (baseline preserved).
- Frozen/core files untouched: SourceProgramTypeContext, TypeUniverse,
  SemanticTypes, Place, Phase 3A/3B/3C.
- Working tree left UNCOMMITTED for independent review.

---

## P4-E — Global Fresh ValueInstance Identity

Research verdict from direct inspection of the current uncommitted
code (post-P4-D):

**R1 — freshParent freshness: ALREADY GLOBAL.**
`detail::copyAggregateValue` rejects when
`!isFreshInAggregateGraph(aggregateRegistry, freshParent) ||
!isFreshValueInstanceId(valueRegistry, freshParent)`
(AggregateValueSemantics.h:452-453). The full published ValueRegistry
is consulted, not merely the aggregate graph.

**R2 — recursive child mint freshness: ALREADY GLOBAL.** The recursive
helper receives `valueRegistry` and rejects when
`!isFreshInAggregateGraph(registry, freshChild) ||
!isFreshValueInstanceId(valueRegistry, freshChild)`
(:397-398), followed by the this-Copy minted-set check (:400-406).

**R3 — valueRegistry reaches the recursive helper: YES** (P4-D added
the parameter end-to-end).

**R4/R5 — existing helper reused.** `isFreshValueInstanceId`
(`SemanticState.h:104-113`) is the pre-existing ValueRegistry freshness
law; `isValueRegistryWellFormed` remains the uniqueness invariant. No
new freshness definition invented.

**R6 — existing Copy law matches.** `copyAssignIntoUninitialized`
requires `isFreshValueInstanceId(valueRegistry, freshValue)`
(`SemanticState.h:171`). The aggregate Copy applies the same law per
fresh identity.

**R7 — values outside any aggregate graph exist: YES.** Ordinary
scalar/builtin values have ValueRecords with no aggregate record (every
existing builtin Copy/initialization kernel creates exactly such
records). This is precisely the E1/E2 collision class.

**R8 — prior coverage gap: confirmed.** D13 proved the success path and
composed-state coherence with unused IDs; no explicit test collided
against an unrelated published ValueRecord. E01/E02 (and E03–E12)
close that coverage gap as regressions — no production change needed.

**R9 — no frozen file touched: YES.**

**Atomicity.** The Copy result (records, createdValues, obligations)
and the minted set are function-local until the final return; any
collision returns std::nullopt and discards the partial result. No
partial publication is observable; no rollback machinery exists or is
needed.

**Mint callback remains an untrusted proposal source** — the kernel
validates every proposed identity against all three collision
namespaces: published ValueRegistry, aggregate graph, and this-Copy
minted set.

```text
P4-E RESEARCH GATE: PASS
    (already closed by the P4-D implementation;
     closed by proof + adversarial regressions, no production rewrite)
```

### P4-E regression record

- No production code change: inspection proved the P4-D implementation
  already validates every proposed identity against the full published
  ValueRegistry (`isFreshValueInstanceId`), the aggregate graph, and
  the this-Copy minted set.
- New adversarial regressions E01–E12 in
  `Phase4AggregateOwnershipTest.cpp`: unrelated-ValueRecord collision
  (freshParent and minted child), nested descendant collision with
  atomic rejection, duplicate mint, mint==freshParent,
  freshParent==sourceParent, mint==existing child, globally-fresh
  success with unrelated values present, composed-registry
  well-formedness and coherence, storage irrelevance, Move unaffected.
- `Phase4AggregateOwnershipTest.cpp`: **149 assertions** PASS
  (131 → 149).
- `Phase4AggregateEvidenceTest.cpp`: 132 assertions PASS (unchanged).
- Unit binaries: **21/21 PASS** in both trees; lit 11/10/1 preserved.

---

## Final Test-Harness Hardening

1. **Issue found (TEST-HARNESS-01):** `CopyCollisionFixture` performed
   an unchecked `formed->record` dereference of
   `std::optional<FormedAggregateValue>` inside a constructor
   initializer lambda. If formation ever returned `nullopt` (e.g. after
   a future regression), the test harness would crash (UB /
   bad_optional_access) instead of reporting a located failure.
2. **Not a production semantic failure.** Production headers
   (`AggregateValueSemantics.h`, `SourceAggregateSemantics.h`) are
   byte-identical before and after this slice (sha256 verified).
3. **Fix:** the fixture was replaced by a plain data struct
   `CopyCollisionState` plus a fail-safe factory
   `makeCopyCollisionState(const Fixture&) ->
   std::optional<CopyCollisionState>` that returns `std::nullopt`
   before any dereference; every caller guards with
   `if (!expect(state.has_value())) return false;`.
4. **Targeted optional-safety sweep** of both Phase 4 test files
   converted every remaining `expect(x.has_value()); x->...`
   anti-pattern into a control-flow guard, including nested-optionals
   (`moved->transferredExternalCleanup`, `retired->...`) and three
   sites found only by the sweep (`emptySchemaForgeryRejected`'s
   `schema`, and two nested deref sites). E01–E12 and D01–D13 coverage
   preserved; no assertion deleted or weakened.
5. Post-sweep state: every optional dereference in both Phase 4 test
   files is dominated by an `if (!expect(...)) return false;` guard in
   the same function. Verified by manual inspection of every remaining
   `expect(.*has_value` site.

Results: ownership test **158 assertions** (149 → 158, guards add
expects), evidence test **132 assertions** (unchanged; 1:1
conversions), 21/21 both trees, lit 11/10/1.
