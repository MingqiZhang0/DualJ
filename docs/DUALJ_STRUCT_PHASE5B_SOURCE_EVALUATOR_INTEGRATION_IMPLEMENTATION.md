# DualJ Struct Phase 5B — Source-Evaluator Integration / Current Source Authority Closure

Implementation record.

Status: IMPLEMENTED, UNCOMMITTED, awaiting independent audit.

```text
Phase 5A.3-D:
    PASS / CLOSED

Struct Phase 5A:
    PASS / FROZEN

Phase 5B:
    CODE GO — implementation in progress (this record)
```

Scope: Binding-source aggregate field initialization integration ONLY.
No finalization/publication, no parent identity, no destination binding,
no nested constructor architecture, no temporary universe, no partial
Move, no field MoveOut, no layout/ABI, no Step 240.

## 1. Frozen 5A contract honored

The Phase 5A preconditioned semantic kernels
(dualj::source::detail::copy…/move…NextAggregateFieldKernel) are
invoked UNCHANGED. Copy requires Read only (never MoveOut/Owned);
Move requires Read + MoveOut; freshness, exact child identity,
cleanup carrier transfer, failure atomicity, reverse cleanup,
Uninitialized/MovedFrom encodings, and the no-caller-coordinate rules
are all preserved. No frozen 5A file was modified for semantics;
SourceAggregateConstruction.h is untouched by this phase.

## 2. Evaluator-owned authority chain

The existing SourceResultProducer evaluator (Step 232) is the single
semantic authority and was EXTENDED, not duplicated:

```text
executeStructConstruction(source, authorities, typeContext, intent, contract)
  -> builds ONE lineage internally:
       parseDualJSource -> resolveSourceSyntaxLexically
       -> analyzeSourceControlFlow(..., declared contract)  (flow facts)
  -> Analyzer (existing) runs the existing Frame-based traversal
  -> at each planned field position the evaluator is ALREADY at the
     initializer statement; the integration derives EVERY coordinate:
       lexicalResolution(statement)      -> source BindingId
       findFlowPoint(statement.span,
                     statement.kind)     -> current SourceFlowPoint
       before.environment[BindingId]     -> current SourceBindingFlowFact
       Frame Binding.fact.identity       -> concrete current ValueInstanceId
  -> consistency validation
  -> fused fact (abstract authority + concrete Frame identity)
  -> Phase 5A detail Copy/Move kernel
  -> atomic delta application into the Frame
```

No caller can supply a SourceBindingFlowFact, a flow result, a syntax
node, a BindingId, a ValueInstanceId, or a provenance: the production
entry takes SEMANTIC INTENTION only.

## 3. Lexical source derivation

The initializer statement at each plan position is the evaluator's own
current node; the source BindingId comes from the canonical lexical
resolution of THAT node (SourceLexicalUseKind::Identifier,
LocalBinding only). A caller cannot name a binding; the RHS syntax
denotes it. Wrong-binding substitution has no API expression.

## 4. Current-point derivation

flowFactBefore(statement, binding, frame) — the frozen exact
(span, syntaxKind) point lookup — runs inside the integration at the
statement the evaluator is actually processing. The plan position IS
the activation point; there is no node/point parameter anywhere.

## 5. Analysis-lineage relationship

The production entry owns its lineage by construction: parse, lexical
resolution, and control-flow analysis are all produced inside the same
call from the same source text, and the evaluator Frame is built from
exactly those artifacts (coupled via LexicalCallableId). There is no
flow/lexical/frame parameter on the entry, so cross-analysis mixing
has no API expression (compile-time firewalls P5B-FIREWALL-01..05).
ProgramAnalysisInstanceId (analysis-lineage token) is not needed here:
the entry's single-lineage construction is the coupling, and the token
cannot identify a program point anyway (5A.3-C audit).

## 6. Concrete runtime identity fusion

The abstract flow fact carries the authority dimensions (binding,
type, init, ownership); the concrete current ValueInstanceId comes
from the existing Frame binding (Binding.fact.identity.exactValue())
ONLY — never from the flow fact, never from the caller, never from a
registry search, never from "first matching type". The fused fact is
constructed internally: flow fact with core.identity replaced by the
Frame's exact value. Consistency is validated first: flow type ==
frame type, flow Initialized, frame binding present, frame identity
exact, value present in the authoritative world (frame.values), RHS
resolves to this binding, current point belongs to this node.

## 7. Copy path

Local readable bindings (P5B-COPY-01), Borrowed readable bindings
under the frozen default Read (P5B-COPY-02), caller-retained Read
(P5B-COPY-03) and caller-retained Mutate (P5B-COPY-04) all succeed
into the frozen Copy kernel: source stays Initialized with the SAME
concrete ValueInstance (P5B-COPY-05), a fresh child is minted by the
evaluator's own mint (constructionValueMints == 1), and the field
activates exactly once.

## 8. Move path

A legal transferable current binding (local, Owned) succeeds into the
frozen Move kernel (P5B-MOVE-01): the EXACT same runtime
ValueInstance becomes the installed child (P5B-MOVE-02), the source
frame entry transitions to Uninitialized/MovedFrom with
lastMovedValue recorded, the cleanup obligation is rehomed to the
construction staging, and the construction mints nothing. Borrowed
and caller-retained Read/Mutate sources reject at the kernel's
moveOut gate (P5B-DISC-01/02) with zero mints and the source frame
entry untouched.

## 9. Failure atomicity

Every validation runs BEFORE any mint/mutation. Every rejection leaves
the construction state, the world (frame.values), the cleanup
obligations, and the runtime source entry unchanged, with
constructionValueMints == 0 (poison evidence) — P5B-ATOMIC-01.

## 10. Deferred non-Binding RHS

Literal, call, binary, and quantity statements at a field position fail
closed with an explicit NonBindingRhsDeferred outcome — there is NO
bare-ValueInstanceId fallback. Nominal-typed field sources are deferred
(AggregateGraphUnavailable: the evaluator frame has no aggregate
graph registry yet).

## 11. Explicitly out of scope (later phases)

Final aggregate publication, parent ValueInstance final mint, parent
ValueRecord publication, destination binding initialization,
FinalizationBarrier, nested constructor architecture, expression
temporaries, staged owned results, partial Move, field MoveOut,
custom destructors / copy-move hooks, layout/ABI/repr, policy, GPU,
STRUCT-F, Step 240, parser redesign.

## 12. Files changed

- include/DualJ/Source/SourceStructConstructionIntegration.h (NEW):
  intent/outcome types + executeStructConstruction declaration.
- lib/DualJ/Source/SourceResultProducer.cpp: shared prepareFrame
  extraction (behavior-preserving), construction-mode members of the
  existing Analyzer, public production entry.
- unittests/DualJ/Source/Phase5BStructConstructionIntegrationTest.cpp
  (NEW): mandatory P5B matrix (166 assertions).
- unittests/CMakeLists.txt: 5B test target registration.
- This record.

## 13. Regression

See the final execution record in this round's report: Phase 5A
authority 395, Phase 5A activation 216, Phase 5B integration 166, all
20 build check targets, build-linux 5A + 5B.

## 14. Status

```text
Phase 5A.3-D:
    PASS / CLOSED

Struct Phase 5A:
    PASS / FROZEN

Phase 5B:
    implementation in progress — not self-declared frozen
    COMPLETE / READY FOR INDEPENDENT AUDIT
```
