# DualJ Struct Phase 5B-R — Source Construction Semantic Entry Research

Status: RESEARCH ONLY. No production code changed by this round.

Verdict:

```text
Struct Phase 5A:
    PASS / FROZEN

Phase 5B:
    HOLD — SOURCE CONSTRUCTION SEMANTICS NOT FROZEN
```

## 1. Existing source-construction syntax found?

NO frozen source construction syntax exists anywhere in the
repository's authoritative materials. Candidate illustrative forms
exist, but every authority that addresses the question explicitly
DEFERS the surface syntax.

## 2. Authoritative documents searched

- docs/DUALJ_STRUCT_ARCHITECTURE_AND_PRODUCTION_ROADMAP.md (the Struct
  North Star + phase roadmap) — read in full for construction.
- docs/DUALJ_STRUCT_CONSTRUCTION_FAILURE_RESEARCH.md (the frozen
  Phase 5A law source, checkpoint commit 81e4653) — read in full for
  syntax and order laws.
- docs/DUALJ_ULTIMATE_PRODUCT_BLUEPRINT_V1_2.md and V1_1.md (product
  North Star) — searched for struct/construction/surface syntax.
- DUJ-0001 / DUJ-0003 references: not present as files in this
  repository; they are external normative documents referenced by the
  blueprints. The blueprint's DUJ-0003 baseline section (§11) covers
  identity/Move/Copy/assignment-mode only — no construction surface
  syntax.
- docs/research/ (result discipline, result producer,
  lexical resolution, control flow, callable invocation, contract
  formation, program closure, reference execution value model) —
  searched for construction/aggregate/initializer syntax: none defines
  a construction expression form; STEP_232 explicitly lists what the
  source slice does NOT have.
- docs/DUALJ_STRUCT_PHASE3C_FIELD_READ_RESEARCH.md,
  DUALJ_STRUCT_PHASE4_AGGREGATE_OWNERSHIP_RESEARCH.md,
  DUALJ_STRUCT_PHASE4A_AGGREGATE_EVIDENCE_COUPLING.md — searched:
  no surface construction syntax.
- docs/DUALJ_STRUCT_PHASE5A_CONSTRUCTION_ACTIVATION_IMPLEMENTATION.md —
  the 5A record defers "a future nested constructor result" but never
  adjudicates any construction spelling, AST shape, or grammar.
- The frozen parser itself: include/DualJ/Source/SourceSyntax.h +
  lib/DualJ/Source/SourceSyntax.cpp — SourceSyntaxKind has NO
  construction/initializer kind (verified by reading the enum), and a
  probe confirmed the parser REJECTS the roadmap's illustrative form
  (see §3).

## 3. Exact current SourceSyntax gap

- SourceSyntaxKind (include/DualJ/Source/SourceSyntax.h:143-167)
  contains NO aggregate-construction expression kind and NO
  field-initializer kind. There is no AST node that represents "this
  source expression constructs a nominal struct value" and no child
  relation that represents "this expression initializes field f".
- Probe-verified: parsing the roadmap's illustrative named-field form

      function f()
        S(a = 1.0, b = 2.0)
      end

  yields parse failure (4 diagnostics: "expected ')' after call
  arguments", "expected source expression" x3) and a mangled
  statement stream (Error nodes interleaved). The frozen v0 grammar
  cannot parse any construction call today.
- Consequences: the evaluator (SourceResultProducer) can never
  encounter a construction expression, because the parser can never
  produce one. Phase 5B's evaluator integration therefore had no
  source-level object to integrate against.

## 4. Does SourceStructConstructionIntent contain application
semantics?

YES. The intent's fieldInitializerPositions tells the evaluator which
ordinary source statements are to be reinterpreted as aggregate field
initializers — a statement-to-field mapping that exists nowhere in the
.duj source. That is out-of-band application semantics: an external
plan format acting as a second application language. The report
cannot call this "semantic intention"; it is caller-selected
construction semantics, exactly what the constitution forbids
(planning/execution inputs must not invent which expressions form a
struct value).

## 5. Classification of the plan fields

- functionName — CONSTITUTIONAL: an external API may select which
  program/function to analyze. Acceptable in principle (currently
  coupled inside the rejected plan container).
- targetType — OUT-OF-BAND: the constructed nominal type must be
  named by the construction expression itself and resolved through
  the authoritative program type context; a caller must not supply
  it.
- staging — OUT-OF-BAND: the construction staging identity must be
  evaluator-owned (minted by the evaluator for the construction
  domain); a caller must not supply it.
- fieldInitializerPositions — OUT-OF-BAND and INVALID: caller-decided
  statement-to-field mapping. Must not remain any kind of production
  API.

## 6. Classification of the current 5B implementation pieces

A. Generally reusable evaluator infrastructure:
   - The behavior-preserving prepareFrame extraction in
     SourceResultProducer.cpp (shared Frame setup) — reusable
     regardless of syntax.
   - The construction-mode walk's reuse of the existing Analyzer /
     Frame / flowFactBefore machinery — reusable.

B. Valid future construction integration logic (reusable once the
   source semantic gate exists):
   - deriveProvenance (lexical declaration kind + the function's own
     contract -> positively discriminated root provenance) —
     authority derived from authoritative evidence.
   - Concrete identity fusion (abstract flow fact + Frame
     Binding.fact.identity exact value) and the consistency checks
     (binding identity, flow type == frame type, flow Initialized,
     frame binding present, frame identity exact, value in the
     authoritative world, RHS resolves to this binding, current
     point belongs to this node).
   - Copy/Move kernel invocation with atomic delta application (Copy:
     append createdValues; Move: rehome cleanup obligation, source
     frame transition to Uninitialized/MovedFrom with lastMovedValue).
   - The evaluator-owned poison/counting mint.
   - The P5B mandatory test matrix logic (COPY/MOVE/DISC/AUTH/ATOMIC)
     — valid as kernel-integration tests once the plan input is
     replaced by source-derived construction semantics.

C. Test-only / prototype logic:
   - The SourceStructConstructionIntent plan container and the
     position-driven walk — prototype scaffolding only.

D. Invalid out-of-band semantic authority (must not remain a
   production API):
   - executeStructConstruction in its current signature (dominated by
     the plan: targetType + staging + fieldInitializerPositions).

## 7. Which pieces must not remain production APIs

SourceStructConstructionIntent and executeStructConstruction as they
stand today. No caller-facing entry may accept a statement-position
plan, a caller target type, or a caller staging id for construction.
The reusable B-pieces should be re-hosted, in a later implementation
round, inside an evaluator path driven by REAL construction syntax
(whatever spelling the gate freezes).

## 8. Minimum source semantic / AST representation required

Before any Phase 5B implementation can resume, the following must be
adjudicated and frozen:

1. The .duj source form that creates a nominal struct value.
   Candidate already in the roadmap §34 (named-field):

       S(a = f(), b = g(), c = h())

   spelling NOT frozen (blueprint v1.2 §10: "struct 最终语法" is
   listed under currently-unfrozen surface syntax).
2. Target nominal type: the type name in construction position,
   resolved through the authoritative program type context (never a
   caller argument).
3. AST: a new SourceSyntaxKind for the whole construction expression
   carrying the nominal type name and an ordered list of
   (field name, initializer expression) children; each initializer is
   an ordinary expression node (identifiers inside it resolve through
   the existing lexical machinery).
4. Field order: RECONCILIATION REQUIRED. The frozen Phase 5A law
   (construction-failure research §6, checkpointed) is: "Field
   initialization proceeds in source declaration order ... strictly
   interleaved per field: evaluate RHS, then activate, before the
   next field's RHS is evaluated." The roadmap §34 says named field
   initializers evaluate in SOURCE-WRITTEN order and must not be
   reordered by declaration order. The gate must adjudicate:
   either v0 construction requires initializers written in
   declaration order (making the two orders coincide), or one of the
   two laws is amended — an open, named conflict, not silently
   resolvable here.
5. Positional vs named: roadmap §2.1 lists "named-field formation"
   for v0; the illustrative syntax is named. No positional form is
   documented. The gate must confirm named-only for v0.
6. Copy vs Move per initializer: the frozen field TypeSemantics
   decide the lane (Copy field -> Read-only source observation; Move
   field -> Read + MoveOut). Binding-source vs non-Binding RHS
   classification (literal / temporary / nested constructor /
   staged result) remains the already-deferred RHS-category gate;
   the syntax gate must fix at least the binding-source subset.
7. Whole-construction node: one SourceSyntaxKind (none exists today).
8. Per-initializer child relation: (field name, expression) pairs in
   source order (none exists today).
9. Lexical resolution inside initializers: existing
   SourceLexicalUseKind::Identifier machinery applies unchanged;
   NEW: field-name resolution (name -> FieldId) against the
   authoritative schema, with duplicate/missing/unknown field names
   failing closed (no such machinery exists today).
10. Result typing: the construction expression's type IS the named
    nominal (the target); the evaluator's result machinery must type
    it from the construction node (no such node exists today).
11. Major grammar decision open: YES — no parser production, no
    SourceSyntaxKind, no AST fields exist; the frozen parser rejects
    the candidate form today (probe-verified); the spelling itself is
    explicitly unfrozen (blueprint v1.2 §10; failure-research §1
    "surface constructor syntax ... explicitly not decided here").

## 9. New research gate required?

YES. Proposed gate:

    Struct Source Construction Semantics
    (DUALJ_STRUCT_PHASE5B_SYNTAX_GATE)

Scope (research only, then adjudication):
  - freeze the v0 construction surface spelling (named-field
    candidate from roadmap §34, or another form if adjudicated);
  - define the construction SourceSyntaxKind + AST child shape;
  - adjudicate the evaluation-order conflict (roadmap §34
    source-written vs frozen declaration-order law, §8.4 above);
  - define field-name -> FieldId resolution and fail-closed rules;
  - fix the binding-source initializer classification and the
    Copy/Move lane selection for source construction;
  - bound the non-Binding RHS categories as deferred with explicit
    diagnostics (no bare-id fallback).

## 10. Whether any parser/EBNF decision is still open

YES — all of them. No EBNF for construction exists; the parser cannot
parse the candidate form; the spelling is explicitly listed as
unfrozen surface syntax; and the order-law reconciliation of §8.4 is
an open semantic conflict between two authoritative documents.

## 11. Was Phase 5B premature? (roadmap dependency check)

Partially yes, with a named dependency gap:
- The Struct roadmap's Phase 5 ("Complete Construction") lists
  "named staged formation" as an item, but the roadmap contains NO
  dedicated syntax adjudication gate and no syntax freeze anywhere.
- The construction-failure research explicitly deferred surface
  constructor syntax; the blueprint v1.2 explicitly lists struct
  final syntax as unfrozen.
- The 5A record deferred nested-constructor RESULTS but never named
  or closed the syntax question.
- Therefore the missing gate is: a source construction SYNTAX and
  AST adjudication, which no phase list names explicitly. Phase 5B as
  "source-evaluator integration" was reached before that gate. The
  dependency gap is real and should be recorded in the roadmap as a
  new explicit gate between Phase 5A (frozen kernels) and Phase 5B
  (evaluator integration).

## 12. Current 5B test reinterpretation (166 assertions)

Do NOT discard the tests; reclassify them. They currently prove
approximately:

    given an externally supplied construction plan, the evaluator can
    fuse the current Frame identity + the current flow authority,
    run the consistency checks, and invoke the frozen Phase 5A
    Copy/Move kernels correctly (positive matrix, discriminators,
    atomicity, poison mint).

They do NOT prove that .duj struct construction is integrated — no
source construction semantics exist. The tests remain valid as
kernel-integration prototype evidence and must be re-hosted against
real construction syntax when the gate completes.

## 13. Files modified in this research round

Docs only; no production code changed:
- docs/DUALJ_STRUCT_PHASE5B_R_SOURCE_CONSTRUCTION_SEMANTICS_RESEARCH.md
  (this record, NEW).

No parser, AST, lexical, evaluator, or 5A file was touched. The
current 5B code remains exactly as the audit found it (classification
above; deletion/rewrite deferred per instruction).

## 14. git status (unchanged by this round except this doc)

The 5B code files (SourceStructConstructionIntegration.h,
SourceResultProducer.cpp 5B sections, Phase5B test, CMake
registration, 5B implementation doc) remain in the working tree,
uncommitted, as before this research round.

## 15. Final verdict

```text
Phase 5B:
    HOLD — SOURCE CONSTRUCTION SEMANTICS NOT FROZEN
```
