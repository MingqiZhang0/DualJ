# DualJ Struct v0 Closure S5 — Final Authority / Reachability Closure

Implementation record. Status: IMPLEMENTED, UNCOMMITTED.

```text
Struct v0 Closure S4:      PASS / FROZEN
STEP236-AFRESH:            PASS / FROZEN
PARAM-BOUNDARY-SURFACE:    PASS / FROZEN

Struct v0 Closure S5:      CODE GO — implemented (this record)
```

## 1. Scope

S5 was a closure audit, not a feature round. No new Struct capability
was added. The round delivered:

1. four independent authority audits (construction/publication engine,
   Copy/Move/cleanup, TypeSemantics/spelling/FieldId, diagnostics /
   adapter debt / dead APIs / test migration) — all GREEN with two
   AMBER findings and one RED finding (below);
2. retirement of the plan-driven construction prototype;
3. one genuine RED correctness fix (the abstract-lane Copy/Move
   authority duplication);
4. the whole-chain closure certificates + fail-closed matrix
   (check-dualj-struct-v0-s5, 182 assertions);
5. the consolidated authority document
   (docs/DUALJ_STRUCT_V0_AUTHORITY_AND_CLOSURE.md).

## 2. Prototype retirement (section 3, 5, 25)

DELETED:

- `Analyzer::activateConstructionField` + `Analyzer::executeConstruction`
  (the plan-driven construction walk) and the `detail::executeStructConstruction`
  wrapper in lib/DualJ/Source/SourceResultProducer.cpp (~330 lines);
- the prototype outcome/failure-kind records
  (SourceStructConstructionOutcome / FieldOutcome / FailureKind) and the
  prototype API declaration;
- unittests/DualJ/Source/Phase5BStructConstructionIntegrationTest.cpp
  (166 assertions) and its CMake target
  (check-dualj-phase5b-struct-construction-integration).

KEPT (as a compile-time firewall marker only):
`detail::SourceStructConstructionIntent` in
SourceStructConstructionIntegration.h, because the Phase 5B.2 suites
use the TYPE in the P5B2-FIREWALL concepts proving no production
publication API accepts a plan-shaped input. The header now carries a
retirement notice; it is not an API.

There is now exactly ONE semantic construction engine
(`Analyzer::evaluateConstruction` over the frozen
SourceNominalConstruction resolution) and exactly ONE publication
engine (`publishAggregateConstruction`).

## 3. RED fix: abstract-lane Copy/Move authority consolidation (section 8)

Audit found the abstract-flow identifier lane
(SourceResultProducer.cpp, `analyzeIdentifierRead` abstract branch)
inferred TransferKind from a hardcoded builtin table
(`type == VectorFloat64 ? Move : Copy`). An Owned read of a
Move-mode NOMINAL in a structured-control function was misclassified
as Copy: the Step-230 tail observation recorded CarrierTransfer::Copy
against the frozen Move law (and the misclassification would surface
as ResultTransferUnavailable on the cleanup-requiring Copy branch).
The same program behaved correctly without structured control — a
reachability bug.

Fix: the lane now derives the transfer from the authoritative
`TypeSemantics` (shared program type context, intrinsic fallback) —
the same law the concrete lane (`typedValueForBinding`) applies;
unavailable semantics fail closed as Unknown. Builtin behavior is
byte-identical (the intrinsic table has exactly one Move builtin:
VectorFloat64). Certified by S5-RED-FIX-01: an Owned Move-nominal tail
in a function with structured control keeps CarrierTransfer::Move and
the caller chain (S3 instantiation + assignment Move + field read)
works end to end.

## 4. Whole-chain certificates + fail-closed matrix (sections 22, 23)

New suite unittests/DualJ/Source/StructV0ClosureS5Test.cpp
(check-dualj-struct-v0-s5, 182 assertions):

- S5-CHAIN-A-01: construction -> publication -> S3 instantiation ->
  assignment Copy -> field read in one chain, with the explicit
  `-> Position` annotation; identity and provenance laws asserted on
  both the callee and caller worlds.
- S5-CHAIN-B-01: nominal parameter witness + `consuming` surface +
  AFRESH + Step-236 + caller invalidation; zero-obligation Consume for
  the cleanup-free Copy nominal; parameterRoot-only witness provenance.
- S5-CHAIN-C-01: EvaluationOwned ephemeral transfers with no marker;
  the marker has no grammar form over a non-name argument.
- S5-CHAIN-D-01: Owned SAME-V pass-through — SAME V (single aggregate
  record + boundary actualRoot evidence), NEW authority, exactly-one
  cleanup rehome, non-resurrection (ArgumentAuthorityExpired for the
  old observation).
- S5-DISCARD-01: the missing-acknowledgement law discards the already
  VALID Step-236 candidate; the caller-visible world is byte-unchanged
  (section 18 certificate).
- S5-MATRIX-*: missing field, duplicate field, unknown field, wrong
  field order (resolution-owned, evaluator never publishes), invalid
  RHS (AssignmentTypeMismatch), use-after-move (moved-from root read),
  stale aggregate root (whole Move then read through the old root),
  borrowed field to Consume (OwnershipTransferUnavailable, no
  missing-marker hint), unexpected acknowledgement, stale AFRESH
  argument, same-V double Consume (AliasConsumeConflict, zero outer
  transfer), malformed-graph firewall (nested failure retires the
  inner subtree; no Outer record; world well-formed).
- S5-RED-FIX-01 (section 3 above).

## 5. Files changed

- lib/DualJ/Source/SourceResultProducer.cpp — prototype machinery
  deleted; abstract identifier lane consolidated onto the
  authoritative TypeSemantics (RED fix).
- include/DualJ/Source/SourceStructConstructionIntegration.h —
  reduced to the firewall-marker type + retirement notice.
- unittests/DualJ/Source/StructV0ClosureS5Test.cpp — new (182
  assertions).
- unittests/CMakeLists.txt — S5 target added; prototype target
  removed.
- unittests/DualJ/Source/Phase5BStructConstructionIntegrationTest.cpp
  — deleted (166 prototype assertions retired with the engine).
- unittests/r1_addition.tmp — stray scratch file deleted (its content
  is already certified by StructV0ClosureS2Test fieldPlaceBindingFirewall).
- docs/DUALJ_STRUCT_V0_AUTHORITY_AND_CLOSURE.md — new consolidated
  authority document.
- docs/DUALJ_STRUCT_V0_CLOSURE_S5_IMPLEMENTATION.md — this record.

## 6. Audit findings disposition

- RED: abstract-lane hardcoded Copy/Move table — FIXED (section 3).
- AMBER (documented, not a second authority): the flow solver's
  abstract Move-source predicate mirrors the evaluator's concrete
  root-authority proof; the concrete world is always gated by the
  evaluator kernels (S1/S2 design; flow parity certified).
- YELLOW (frozen convention, not a defect): the flow and the evaluator
  each emit their own diagnostics for shared kernel failures; the
  readiness layer disposes them and the frozen suites assert both
  worlds. Section 20's "no duplicate diagnostics" is satisfied at the
  per-layer canonical-kind level (FieldProjectionUnavailable is
  flow-owned and the evaluator never re-emits it; construction
  invalidity is resolution-owned and surfaced once).
- `ConstructionEvaluationUnavailable` is a RETIRED sentinel, never
  emitted: the 5B.1-A suite asserts its NON-emission
  (P5B1A-ZERO-01: `!hasFlowDiagnostic`/`!hasResultDiagnostic`) and the
  5B.2 suites assert `== 0` — the zero-clause S() lane now produces a
  supported construction execution record with no stale diagnostic. The
  member survives in both enums only as that negative canary.

## 7. Stop conditions

None triggered: no new Struct feature, no field mutation, no field
MoveOut, no methods, no general consume expression, no generics, no
ABI/layout, no second construction/publication engine, no Copy/Move
inference from size/target/policy/cleanup, no Consume-implies-cleanup
assumption, no git commit/push/reset/rebase/stash.

## 8. Exact S5 regression (clean build)

Discipline: `ninja clean` -> default `ninja` (52 targets, rc=0) ->
explicit rebuild of EVERY EXCLUDE_FROM_ALL check target -> fresh-binary
sweep. All suites ran from the freshly rebuilt binaries; rc=0
everywhere.

| suite | result |
|---|---|
| Struct v0 Closure S5 (new) | STRUCT_V0_S5_PASS assertions=182 |
| PARAM-SURFACE | 181 (frozen) |
| STEP236-AFRESH | 78 (frozen) |
| S4 | 170 (frozen) |
| S3 | 93 (frozen) |
| S2 | 264 (frozen) |
| S1 | 332 (frozen) |
| callable-invocation | 1342 + stress (frozen) |
| source-control-flow | 1856 (frozen) |
| source-results | 307 (frozen) |
| callable-contract-formation | 2393 (frozen) |
| source-program-readiness | 667 (frozen) |
| phase5b2-publication | 384 (frozen) |
| phase5b2-real-source-construction | 124 (frozen) |
| phase5b1 / 5b1-a | 74 / 64 (frozen) |
| Phase5A activation / authority | 216 / 395 (frozen) |
| Phase4 / Phase4A | 226 / 132 (frozen) |
| Phase3A / 3B / 3C | 84 / 69 / 80 (frozen) |
| syntax / lexical / quantity | 20 / 1114 / 4068 (frozen) |
| type context / type universe | 161 / 122 (frozen) |
| DataflowTransfer / MLIR adapter / ContractProjection / ResultProjection / semantics runtime | rc=0 (frozen) |
| check-standalone (lit) | 10 passed, 1 unsupported, rc=0 (frozen) |

Prototype suite (5B integration, 166 assertions): RETIRED with the
plan-driven engine (S5 section 2) — the only intentional count change,
explained above.

## 9. Final status

Struct v0 Closure S5:
    PASS — STRUCT V0 READY FOR FINAL FREEZE

The global Struct v0 freeze declaration is the next gate's action, not
this round's. Do not begin Step 240 or Step 241. Do not commit/push/
reset/rebase/stash.
