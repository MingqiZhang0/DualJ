# DualJ Numeric Classification Fork v0 (N1) — Research and Implementation Record

Status: implemented (semantic/compiler slice), execution HELD by gate.
Scope tag: N1 vertical slice of the Numeric Semantic Fork mission.
Follow-up: [DUALJ_NUMERIC_CLASSIFICATION_FORK_N1_1_SEMANTIC_CONSOLIDATION_AND_EXACT_ISLAND_RESEARCH.md](DUALJ_NUMERIC_CLASSIFICATION_FORK_N1_1_SEMANTIC_CONSOLIDATION_AND_EXACT_ISLAND_RESEARCH.md)
(Completion vs Classification Contract formalization, classification
evidence model, Copy/no-cleanup provisional ruling, exact-island research).

## 0. Constitutional statements

- **`?` marks a semantic fork, not uncertainty.** A `?` contract is a
  statically authorized boundary around a computation whose semantics admit
  a finite closed set of distinct outcomes. It is not an Optional, not a
  Nullable, not a general union, and never "the compiler does not know".
- **DualJ does not expose general union types.** There is no
  `AlternativeType`, no `SemanticType::Alternative`, and no `A ? B` in any
  TypeExpr position (parameters, struct fields, variable types, generics).
  `SourceResultAlternativeSyntax` is deliberately not a
  `SourceTypeReferenceSyntax` extension. The ordinary value world and the
  unresolved outcome world stay separated: conceptually
  `Γ |- e ↑ Fork{A, B}` (the expression produces an unresolved semantic
  outcome), never `Γ |- e : A ? B`.
- **Numeric Classification Fork v0 is exactly two NORMAL alternatives.**
  No `!`/ERROR role, no three-alternative numeric fork in v0. The shared
  semantic-fork kernel keeps finite alternatives for function completion
  contracts (`A ? B ? C!` stays legal for Completion Forks); the two-branch
  restriction applies only to the numeric classification introduction rule.
- **Mathematical fork validity != runtime classifier availability.**
  `ForkValid` does not imply `ClassifierAvailable`, which does not imply
  `Ready`. v0 has no exact-real runtime representation at all, so every
  reachable use of the classification classes is Valid but NotExecutable.
  `Unknown` is never a third semantic branch: classifier inability is an
  execution-readiness fact, not a mathematical class.
- **Float64 must not serve as exact Irrational representation.** Every
  finite binary floating-point value is a rational number; a host double
  can witness Rational but can never witness Irrational. v0 therefore adds
  no runtime representation for the classification classes rather than
  faking one.

## 1. Shared model: one fork kernel, two introduction rules

```
                Semantic Fork Kernel
                (closed outcome, alternative identity = (payloadType, role),
                 set-like comparison, exact forwarding, handle/case/try/
                 discard elimination, readiness, runtime outcome transport)
                        |
        +---------------+----------------+
        |                                |
 Completion Fork                   Classification Fork  (NEW, v0)
 producer = callable invocation    producer = mathematically non-closed
 (existing, v0.0.1)                numeric operation
```

The unresolved-outcome machinery in `SourceResultProducer`
(`Effect::UnresolvedResult{alternatives, span}` + `declaredProtocol`) was
already producer-kind-agnostic: tail forwarding, `return` forwarding, `try`,
`handle`/`case`, and `discard` pattern-match only the alternative set. The
numeric fork therefore needed **zero changes** in any consumer; only a
second introduction site was added.

## 2. The classification authority

New compiler-owned authority: `include/DualJ/Semantics/NumericClassificationAuthority.h`.

- `Rational` and `Irrational` are new builtin semantic classes
  (`BuiltinTypeKind`), with `builtinTypeSemantics = {Copy, no cleanup}`.
  They are mathematical classes of exact real numbers — not storage, not
  representation, not approximation. (N1.1 ruling: Copy is the genuine
  semantic behavior; the no-cleanup entry is N1 *provisional*, not a
  frozen mathematical property — runtime finalization requirements are
  unresolved until a representation exists. See the N1.1 record §6.)
- `classifyNumericBinaryOperation(op, lhs, rhs)` is the SOLE mint of a
  numeric fork. Source syntax can declare/accept a compiler-authorized
  contract but can never mint mathematical truth.
- Frozen closure table (Q = Rational, I = Irrational):

  | operation      | verdict        | rationale                                        |
  |----------------|----------------|--------------------------------------------------|
  | Q+Q, Q-Q, Q*Q  | Ordinary(Q)    | closed; must never fork                          |
  | I+Q, Q+I, I-Q, Q-I | Ordinary(I) | one irrational addend dominates              |
  | I*Q, Q*I       | Fork{Q, I}     | q=0 gives 0∈Q; q≠0 gives irrational              |
  | I+I, I-I       | Fork{Q, I}     | √2+(1−√2)=1∈Q; √2+√3 irrational                  |
  | I*I            | Fork{Q, I}     | √2·√2=2∈Q; √2·√3 irrational                      |

- Formation conditions, frozen in the header: **Coverage**
  (Range(op) ⊆ A ∪ B), **Disjointness** (Q ∩ I = ∅ → unique active branch;
  a subsuming pair such as Integer ? Rational could never be a
  classification fork), **Genuine fork** (both branches reachable; closed
  rows never fork). All three hold by construction of the closed table and
  are pinned by static_asserts in the authority unit test.
- Division is excluded in v0: divisor partiality is a completion question,
  not a classification question. Comparisons over the classes are likewise
  unauthorized in v0. Mixed operands outside {Q, I} (e.g. Int64 * Rational)
  remain rejected by the pre-existing exact-type law.

## 3. Integration points (minimal diff)

- Flow lane: `lib/DualJ/Source/SourceControlFlowAnalysis.cpp` `analyzeBinary`
  consults the authority before the ordinary exact-type law when either
  operand is a classification class. Fork → `Effect.resultAlternatives`
  (two NORMAL alternatives), value absent — exactly the shape a
  nontrivial-contract call produces.
- Producer lane: `lib/DualJ/Source/SourceResultProducer.cpp` `analyzeBinary`
  mirrors the `analyzeCall` nontrivial block verbatim: `normalReachable`,
  `unresolved`, `declaredProtocol = unresolved`, and
  `UnresolvedResultAlternatives` + `incomplete` when not demanded.
- No new diagnostic kinds. Every rejection reuses an existing kind, so the
  readiness classification tables are untouched.

Consequences that fall out of the existing machinery unchanged:

- Direct tail/`return` forwarding requires per-alternative exact
  (payloadType, role) membership in the enclosing contract.
- `handle multiply(a, b)` at the caller works with the existing
  handle/case elimination, because at the caller boundary the producer is
  again a callable invocation (the parser's Call-only `handle` gate is
  satisfied by construction of the N1 slice).
- `try` on a genuine two-NORMAL fork is rejected
  (`TryRequiresOneNormalAlternative`): a real fork cannot collapse.
- The unresolved fork is rejected in every ordinary value context:
  declaration initializer, assignment RHS, binary operand, call argument,
  compound assignment. Expected types validate compatibility but can never
  filter or narrow the real alternative set.

## 4. Engine-semantics finding (recorded, not a deviation smuggled in)

The mission's draft negative tests assumed "declared-but-unevidenced
alternative ⇒ Invalid". The v0.0.1 engine deliberately tolerates this for
Completion Forks: `function f(Bool b) -> Int64 ? String!` with body `42`
is `check OK` — the declared contract is the caller-visible authority and
body evidence need not cover every declared alternative. This patch
preserves that uniform semantics (changing it would alter existing
Completion Fork behavior, which is frozen). What the numeric authority
guarantees instead:

- a **closed** operation never produces fork evidence (Q*Q is always an
  ordinary Q; `addQ` forms a trivial single-NORMAL contract);
- a fork body can only forward into a contract that declares **exact**
  (payloadType, role) targets for both branches;
- the declared contract is never narrower than the real fork — the
  expected type can never delete a genuine alternative.

Tightening "declared-but-unevidenced NORMAL alternative" into a hard error
for classification contracts is a distinct contract-completeness policy
question and is DEFERRED (it must be settled uniformly for both fork
kinds).

## 5. Execution gate (HOLD, by design)

`supportedSemanticsOf` (`lib/DualJ/Runtime/ReferenceProgramPreparation.cpp`)
returns `std::nullopt` for both classification classes — the
`VectorFloat64` precedent. Consequences:

- `dualj check` on a program using the classes: **Valid**.
- A reachable callable touching the classes (e.g. an uninitialized
  `Irrational x` declaration inside `main`, which is source-expressible
  and Valid) fails preparation with `UnsupportedRuntimeType`; readiness
  reports `ReachableExecutionBindingMissing`; `dualj run` exits 5 with
  "valid source, but reference engine cannot execute this entry".
- Unreachable classification-class callables do not block readiness:
  `examples/numeric_classification_fork.duj` runs `main` to
  `execution Normal` while `multiply`/`caller` stay unexecuted.

No `RuntimeScalarKind` entries were added; the executor was only hardened
to fault closed if such a value ever arrived. This is the mission's
option B: real semantics, honest NotExecutable — never a Float64 fake.

## 6. What v0 deliberately does NOT do

- No persistent local outcome binding (`Irrational ? Rational z = x * y`)
  — N3 is a separate research gate (BindingId/slot-lifetime/loop re-entry
  audit required; the ResultCase binder slot re-entry hazard documented in
  the runtime guard is the warning).
- No `!`/ERROR in numeric forks; no three-alternative numeric forks.
- No division or comparison classification.
- No general refinement types, no theorem prover, no dependent types.
- No value-fact narrowing (e.g. proving `q ≠ 0` to collapse
  `q * x -> Irrational`); the authority is the extension point.
- No exact-real runtime island (rational pairs / algebraic certificates) —
  the precondition for lifting the execution HOLD.
- The D3-D / D4-x known-bug labels referenced by the mission do not exist
  in this repository (grep-verified); their in-tree equivalents
  (ResultCase binder slot re-entry hard fault, binderless cleanup-before-
  body, evaluation-temporary lifetime law) were left untouched.

## 7. Verification

- `unittests/DualJ/Semantics/NumericClassificationAuthorityTest.cpp`:
  44 static_asserts + runtime guard — full closure table, closed rows
  never fork, frozen presentation order, unauthorized combos rejected.
- `unittests/DualJ/Source/NumericClassificationForkV0Test.cpp`:
  58 assertions — positive forwarding (tail and `return`), order
  independence, closed-row ordinary results, mixed-add dominance, handler
  integration, readiness gate at preparation and program level, and the
  full negative matrix (ordinary contexts, `try`, ERROR-role forwarding,
  missing forwarding target, handler case diagnostics, TypeExpr
  structural rejection).
- `test/DualJ/cli-numeric-classification-fork-v0.mlir` + 4 input programs:
  check/run behavior, the NotExecutable gate, and the three source-level
  rejections.
- `examples/numeric_classification_fork.duj` passes
  `tools/stale_surface_syntax_qa.py`.
- Full regression: `check-standalone` + all `check-dualj-*` targets green,
  including the pre-existing uncommitted work streams in the tree.
