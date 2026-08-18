# DualJ Struct v0 Closure S3 — Generic SemanticallyIndependent Call-Result Instantiation

Implementation record. Status: IMPLEMENTED, UNCOMMITTED, awaiting
independent audit.

```text
Struct v0 Closure S3-R1:
    PASS / FROZEN

Struct v0 Closure S3:
    CODE GO — implemented (this record)
```

## 1. Generic instantiation kernel

New header include/DualJ/Source/SourceResultInstantiation.h provides
ONE production authority:

    instantiateAggregateResultValue(context, valueRegistry,
        aggregateRegistry, childObligations, type, mint)
        -> optional<SourceResultInstantiationDelta>

It instantiates a FRESH caller-side aggregate value from the static
handle shape: recursively fresh leaves, fresh parent, the frozen
formAggregateValue primitive for every level, one ValueRecord per fresh
identity (global dedup across recursion), parent-anchored child
obligations, and a full prospective-world validation
(well-formedness / type coherence / ValueRecord coherence /
child-cleanup uniqueness / authoritative schema consistency) before
any delta is returned. All-or-none: on any failure (unknown type,
non-nominal, mint collision, duplicate mint, incoherent result) the
optional is empty and nothing was published. No callee witness id, no
Copy, no Move, no naked parent.

## 2. Caller path wiring

analyzeCall's Owned+SemanticallyIndependent branch now calls the new
Analyzer::instantiateOwnedResult:

- builtin: delegates to registerOwnedValue — byte-identical behavior,
  identity, cleanup, provenance, diagnostics (S3-CALL-BUILTIN-PARITY-01);
- nominal: runs the kernel, commits the delta as one block, mints the
  synthetic temporary carrier, creates the external obligation iff the
  authoritative TypeSemantics requires cleanup, records LocalRoot
  provenance for every fresh identity (never CopyOf/MoveOf the callee
  representative), and returns the ordinary owned TypedValue.

registerOwnedValue itself now fails closed for nominal types (diagnostic
+ Unknown transfer, no mint) — the naked-parent hazard is unreachable
from every production caller.

## 3. Identity laws

Copy nominal call (p = make(...)): callee V1 != staged V2; V2 ids never
cross the boundary; caller instantiation V3 fresh; assignment Copy
destination V4 fresh; V3 != V4 (S3-CALL-COPY-01 / IDENTITY-01).
Move nominal call (s = make_state()): caller instantiation V2 fresh;
ordinary assignment Move keeps the SAME V2 with the graph untouched and
exactly one external obligation rehomed to the destination
(S3-CALL-MOVE-01 / IDENTITY-01 / NOCOPY-01). No interprocedural
evaluator is involved.

## 4. Composition

p = make(1.0, 2.0); x = p.x works through call -> instantiation ->
ordinary assignment -> S2 field read (S3-CALL-FIELD-01). Nested and
zero-field aggregates instantiate recursively (S3-CALL-NESTED-01 /
ZERO-01). Two call sites produce disjoint complete graphs
(S3-CALL-GRAPH-DISJOINT-01). SameValue/ViewOf borrowed builtin
behavior is unchanged (S3-CALL-RELATION-01). Instantiation atomicity is
certified with injected mint collisions at the kernel level
(S3-CALL-ATOMIC-01). The naked-parent firewall is certified across all
caller bindings (S3-CALL-FIREWALL-01) and by the registerOwnedValue
fail-closed guard.

## 5. Tests

unittests/DualJ/Source/StructV0ClosureS3Test.cpp: 93 assertions
(check-dualj-struct-v0-s3) covering the full S3 certificate matrix
through the production formation pipeline (analyzeDualJSourceProgram).
