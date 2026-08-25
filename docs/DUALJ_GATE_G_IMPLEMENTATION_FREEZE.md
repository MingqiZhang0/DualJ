# Gate G implementation freeze (DualJ 0.0.2)

Status: FROZEN (G0-G8 complete). This is the G8 closeout record: the Gate G
implementation, validation, and performance adjudication are frozen as one
semantic unit. The language and compiler law lives in
`DUALJ_GATE_G_TYPESTATE_OBSERVATION_AND_FLOW_REFINEMENT.md`; this document
records how that law was implemented, verified, and performance-adjudicated,
and where authority was deliberately kept out of Gate G.

## 1. Gate-by-gate commit map

| Gate | Commit | Content |
|------|--------|---------|
| G0 | `329cc57` | freeze typestate observation and narrowing semantics (the law document only) |
| G1 | `ee9e128` | add typestate type and istype observation (TypeInfo, TypePattern, dedicated observation/predicate syntax, preparation and executor observation paths, presentation) |
| G2 | `a476e50` | model exact classification flow possibilities (compact `ExactClassPossibilities` mask in dataflow facts, well-formedness, join/subsumption) |
| G3 | `975fafc` | narrow typestate across direct if guards (canonical gamma/alpha refinement) |
| G4 | `4d67e19` | complete branch residual typestate refinement (elseif residuals, unreachable-edge law) |
| G5 | `39477f9` | apply narrowing to reads and assignment transfer (singleton ordinary reads, assignment invalidation) |
| G6 | `f46dd84` | close typestate narrowing over loop fixed points (while-guard refinement, break/continue joins) |
| G7 | `e4d9032` | prove typestate narrowing interoperability (classification protocol, prepared/runtime matrix) |
| G8 | this commit | freeze closeout: documentation, example, validation record, performance adjudication |

## 2. Implementation authority map

Frozen in the law document section 14 and not repeated here. The
authority-relevant summary:

- **Syntax**: dedicated `x.type()` / `x.istype(P)` nodes with contextual
  static TypePattern grammar; no general receiver or TypeExpr grammar.
- **Semantics**: one new header (`Semantics/TypeObservation.h`) owns observed
  type descriptors, pattern resolution/matching, mask well-formedness,
  gamma/alpha refinement, join, and subsumption; both source lanes consume it.
- **Flow**: `DataflowBindingFact` carries the dynamic mask (absorbed into
  existing padding — measured layout unchanged, see section 5);
  `FlowStateArena` compact facts carry the mask in existing padding with the
  page budget `static_assert(sizeof(DynamicFlowFact) <= 40)` unchanged.
- **Result production**: observation uses `ObserveTypeState`, never
  `ReadValue`; narrowed ordinary reads consult flow facts; `handle` remains
  declared-domain protocol authority.
- **Runtime**: the executor observes `ReferenceRuntimeSlot::Empty` or
  `RuntimeValueStore::typeOf`; TypeInfo is a compiler-owned descriptor, never
  a fake payload.
- **Readiness**: the Gate D whole-callable exact-payload firewall is
  unchanged; backend OFF stays honestly `UnsupportedRuntimeType`.

## 3. Load-bearing law checklist

Every load-bearing Gate G law is satisfied and pinned by tests:

- declared domain `D(x)` is permanent binding metadata;
- U remains `Empty` and has no `RuntimeValueInstance`;
- the present class remains `RuntimeValueStore::typeOf`-authoritative with no
  parallel Q/I tag;
- Unclarified is an observation family, not a value, payload, result
  alternative, or Optional/null state;
- `Unclarified` and `Unclarified<>` are equivalent open-family patterns;
- `Unclarified<D>` exact-matches the canonical declared domain D only;
- `type()` observes typestate without ordinary value-read authority and works
  on Empty;
- `istype()` takes a statically resolved TypePattern, never a runtime value;
- narrowing changes compiler knowledge only and never assignment authority;
- assignment continues to consult permanent `D(x)` and invalidates stale
  narrowing;
- `InitState::{Uninitialized,Initialized,MaybeInitialized}` remains the single
  authoritative initialization lattice;
- refinement is canonical finite-set intersection/difference (`not Rational`
  is never `Irrational`);
- singleton narrowed ordinary reads project Rational/Irrational values;
- `{Q,I}` continues through the existing Gate D classification-result
  alternative authority;
- `handle` remains declared-domain based;
- loop post-state joins condition-false exit with break exits; continue,
  break, and return behavior stays sound;
- lexical re-entry starts a fresh Empty slot and cannot inherit stale
  narrowing;
- no general union, Optional/null semantics, generic TypeExpr, method system,
  or unrestricted reflection was introduced;
- backend readiness remains honest;
- F7 remains separate (see section 6).

## 4. Validation record

### 4.1 Inherited G8 validation evidence (previous Codex session)

Recorded here as inherited evidence; not rerun in this closeout:

- Backend ON: all 58 available `check-dualj-*` targets passed.
- Backend OFF: all 52 available `check-dualj-*` targets passed.
- Dedicated type observation tests passed.
- Full lit after building the missing test tools: backend ON 56 passed /
  4 unsupported; backend OFF 53 passed / 7 unsupported.
- Tracked corpus: 138 entries classified.
- Backend-OFF same-configuration comparison against the Gate D 137-entry
  baseline: 0 shared-entry classification differences, 0 normalized
  runnable-output differences, 0 timeout/crash differences.
- Backend-OFF corpus classification: 55 runnable, 28 valid-not-executable,
  55 intentional-negative.
- Stale-syntax QA: 219 current-facing files, 16 historical markers,
  0 failures.

### 4.2 Independently rerun G8 validation (this closeout)

Rerun against the G8 working tree with both existing Debug build trees
(`build-gate-g-on`, `build-gate-g-off`):

- Focused unittest targets — backend ON: `check-dualj-type-observation`,
  `check-dualj-exact-class-domain-execution`, `check-dualj-source-control-flow`,
  `check-dualj-semantics`, `check-dualj-source-syntax`,
  `check-dualj-mlir-dataflow` — all passed.
- Focused unittest targets — backend OFF: `check-dualj-type-observation`,
  `check-dualj-source-control-flow`, `check-dualj-semantics`,
  `check-dualj-source-syntax`, `check-dualj-mlir-dataflow` — all passed.
- Focused lit: `cli-type-observation.mlir` (ON),
  `cli-type-observation-not-executable.mlir` (OFF),
  `cli-exact-class-domain-execution.mlir` (ON) — all passed.
- User-facing example `examples/typestate_observation_and_narrowing.duj`:
  backend ON check OK and run executes normally
  (`Unclarified<Rational,Irrational>`, `true`, `Rational: 2`,
  `Irrational: sqrt(2)`, execution Normal);
  backend OFF check OK and run is honestly not executable
  (`UnsupportedRuntimeType`, exit 5).
- `git diff --check` clean at commit time.

## 5. Performance adjudication (G8)

Controlled same-configuration A/B, pre-Gate-G `5dd541a` versus Gate G7
`e4d9032`, built outside the canonical worktree from `git archive` snapshots
with identical configuration: Debug, Ninja, gcc 15.2.0, C++20,
`DUALJ_EXACT_ALGEBRAIC_BACKEND=ON` (FLINT 3.6.0), LLVM/MLIR 22.1.6, identical
flags. Workloads byte-identical across both binaries (sha256 verified):
Full-KG 6x4 probe (1925 lines) and the existing controlled scaling family
`heat_zero_step_scalar_{8,12,16,20}x{8,12,16,20}.duj`.

Measured (`/usr/bin/time -v`, alternating reps):

- heat 8x8/12x12/16x16/20x20 `dualj check`, 3 reps each: wall and user time
  identical between pre-G and G7 at every size
  (0.10s / 0.10-0.20s / 0.20s / 0.30s wall).
- Full-KG 6x4 `dualj check` at the 30 s probe bound, 2 reps each: BOTH
  versions exit 124 (timeout), RSS 26.4-26.8 MiB (pre-G) vs
  27.7-29.3 MiB (G7).
- Full-KG 6x4 at a 90 s bound, 2 reps each: BOTH versions still exit 124,
  user time 89.96-89.97 s (pre-G) vs 89.11-89.97 s (G7), RSS
  28.6 MiB (pre-G) vs 31.1 MiB (G7).

Representation deltas measured with a compiled layout probe under the same
flags: `DataflowBindingFact` 72 bytes and `SourceBindingFlowFact` 232 bytes
in BOTH snapshots; the arena compact fact replica is 40 bytes with and
without the Gate G mask byte — the mask occupies existing padding, and the
`<= 40` page-budget assertion is unchanged.

Adjudication:

- **No material Gate G regression is proven.** Completing workloads show
  identical wall/user time; the Full-KG timeout exists identically in the
  pre-Gate-G binary of the same configuration and is therefore the
  pre-existing F7 source/frontend scalability anomaly, not a Gate G
  regression. The earlier historical 18.11 s Full-KG measurement was taken
  with a different build/host state and does not transfer to the current
  Debug backend-ON configuration.
- G7 shows a small repeatable RSS delta (+2-9% scaling with workload size)
  with zero time cost and no scaling data structure added; it is below any
  material-regression threshold and was not optimized away.
- **No production code was changed during G8 closeout.** The TypeInfo /
  prepared-expression resident representation was NOT shrunk; the
  production-code change budget remains zero because no Gate G regression
  was proven.

## 6. F7 remains separate

Full-KG 6x4 exceeding the bounded timeout in BOTH the pre-Gate-G and Gate G7
builds of this configuration is recorded as the existing F7 source/frontend
scalability anomaly. Gate G does not redesign `FlowStateArena`, the
persistent page directory, the fixed-point engine, or the frontend pipeline.
F7 keeps its own campaign.

## 7. Executable example

`examples/typestate_observation_and_narrowing.duj` demonstrates the frozen
surface: Empty observation (`x.type()`, `x.istype(Unclarified)`), assignment
to `sqrt(4)` with `Rational` narrowing and a singleton ordinary read,
assignment to `sqrt(2)` with `Irrational` narrowing and a singleton ordinary
read. It checks under both backends, executes normally under backend ON, and
remains honestly not executable under backend OFF.
