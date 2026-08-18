# DualJ Struct Phase 5B.1 — Nominal Construction Source Front-End / Semantic Entry

Implementation record.

Status: IMPLEMENTED, UNCOMMITTED, awaiting independent audit.

```text
Struct Phase 5A:
    PASS / FROZEN

Phase 5B-R:
    PASS / CLOSED

Phase 5B Syntax Gate:
    PASS / FROZEN

Phase 5B:
    CODE GO — Phase 5B.1 implemented (this record)
```

Scope: the frozen nominal-construction SOURCE SEMANTICS front-end.
Evaluation/execution of RHS categories, publication, and the
binding-source evaluator bridge remain Phase 5B.2 (the frozen
prototype's reusable fusion logic is quarantined for re-hosting).

## 1. Surface grammar added

Frozen spelling, implemented in the parser:

```text
NominalConstruction ::= Name '(' FieldInitializer (',' FieldInitializer)* ')'
FieldInitializer     ::= fieldName '=' Expression
```

- The named-clause form is detected STRUCTURALLY in call position: an
  identifier immediately followed by '=' inside the parentheses (two-
  token lookahead). '=' remains statement-level only; NO general
  assignment-expression change was made (stop condition A avoided).
- Zero-clause S() keeps parsing as the existing Call node and is
  disambiguated semantically (below).
- Malformed clauses (missing name, missing '=') produce the new
  ExpectedFieldInitializer diagnostic with deterministic recovery.

## 2. AST representation

- New SourceSyntaxKind::NominalConstruction.
- SourceSyntaxNode gains SourceFieldInitializerSyntax (name + nameSpan)
  entries, parallel to children: children[i] is the RHS expression of
  initializers[i]. Field designators are SOURCE SPELLINGS at the
  parser layer; FieldId identity is established semantically.
- Zero-clause S() remains a Call node at the surface (the frozen
  layering: surface sharing + semantic disambiguation).

## 3. Lexical resolution

New visit case: NominalConstruction children are visited as ordinary
Expressions (initializer RHS identifiers resolve exactly like call
arguments). The HEAD is NOT recorded as a callable use — it is a type
name, resolved by the construction semantic layer against the program
type context (the frozen layering: the semantic layer owns head
resolution; no new lexical use kind was needed for this slice).

## 4. Semantic/HIR representation

New production layer: SourceNominalConstruction.h/.cpp.

```text
SourceNominalConstructionResolution
    constructions: [ SourceNominalConstructionExpr ]   // source order
    diagnostics:   [ SourceConstructionDiagnostic ]    // program-level

SourceNominalConstructionExpr
    syntax        // NominalConstruction node, or the disambiguated
                  // zero-clause Call node
    target        // resolved finalized descriptor (null on failure)
    zeroFieldForm // S() form
    valid         // target + completeness + order + shape
    clauses       // [ (FieldId, spelling, nameSpan, initializerIndex) ]
    diagnostics   // per-expression failures
```

The resolver is a PURE function of (parse result, lexical result,
program type context): no evaluator, no mint, no registry, no
activation, no caller-supplied authority coordinates. Construction
failure therefore structurally precedes any evaluation (atomicity).

## 5. S(a = x) resolution

Clause shape forces construction (frozen §16.2): the head must
resolve to a FINALIZED nominal of this program via
SourceProgramTypeContext; a coexisting callable does NOT turn the
clause form into a call; missing/non-finalized nominal fails closed
(UnknownNominalHead). Capitalization plays no role. Foreign
same-spelling nominals are rejected implicitly (per-program context).

## 6. S() resolution

Frozen §16.3 implemented verbatim: lexical CallCallee resolution AND
nominal lookup. Exactly one -> that interpretation (callable -> Call,
nominal -> zero-field construction); both -> deterministic
AmbiguousHead diagnostic (no silent precedence); neither -> not a
construction (the ordinary call path owns the unresolved head). The
nominal/callable coexistence itself remains legal (expression-
resolution-scoped rule, per the frozen gate).

## 7. Field-name -> FieldId derivation

Per clause, the designator spelling is matched against the target
descriptor's SourceNominalFieldSchema entries (declaration order);
the resolved clause carries the authoritative FieldId. Spelling is
retained for diagnostics only; semantic identity is FieldId. Unknown
-> UnknownField; repeated -> DuplicateField; written position !=
declaration index -> OutOfOrderField; unwritten declared field ->
MissingField. Zero-clause construction of a NON-zero-field nominal
reports MissingField per missing field. All decided without
evaluating any RHS.

## 8. Completeness / declaration-order validation

Exactly the frozen rules: every field exactly once, declaration
order, validated before ANY evaluation (pure resolution).
MalformedClauses covers parser-recovery divergence
(initializers.size() != children.size()).

## 9. RHS expression grammar

RHS is an ordinary expression: identifier, literal, call, binary, and
nested construction all parse (tested). NO freeze of RHS to
Identifier-only. Evaluator-side category support (binding-source
first; literal/temporary/nested/staged/function-result deferred with
explicit diagnostics) remains a Phase 5B.2 concern — never a parser
error.

## 10. Copy / Move

The frozen two-layer rule is untouched: the field's TypeSemantics
decides the required operation; the current source-place authority
decides legality. Construction syntax chooses neither. This front-end
only establishes WHAT is constructed; the 5A kernel chain is invoked
by Phase 5B.2.

## 11. Zero-field certificate

E() with E a zero-field finalized nominal: valid construction, zero
clauses, zero RHS evaluation, zero activation, zero child values. No
fake field synthesized.

## 12. Old 5B prototype quarantine status

- The plan-driven entry executeStructConstruction is DEMOTED to
  dualj::source::detail with an explicit QUARANTINE notice in the
  header: internal/test-only prototype machinery, not a production
  construction API.
- The 166 prototype assertions keep passing against the detail entry
  (recompiled unchanged semantically); the public-name firewalls in
  that test now prove the PUBLIC name no longer exists at
  dualj::source scope.
- Reusable pieces (prepareFrame, Frame/flow fusion, consistency
  checks, concrete identity fusion, provenance derivation, kernel
  bridge, evaluator-owned mint) remain inside SourceResultProducer /
  the detail entry for Phase 5B.2 re-hosting.

## 13. API / firewall evidence

- P5B1-AUTH-01: no external targetType input (concept false).
- P5B1-AUTH-02: no external FieldId input (concept false).
- P5B1-AUTH-03: no statement-position plan input (concept false).
- The resolver takes exactly (parse result, lexical result, program
  type context).

## 14. Atomicity evidence

The resolver performs no evaluator call, no mint, no activation, no
source mutation by construction (pure function; no Frame, no mint
parameter). Front-end invalidity for unknown/duplicate/missing/
reordered fields, ambiguous S(), and missing nominals is therefore
structurally pre-evaluation; the tests assert the resolution outcomes
without any evaluator present.

## 15. Tests

New: unittests/DualJ/Source/Phase5B1NominalConstructionFrontendTest.cpp
(74 assertions): P5B1-SYNTAX-01..04 (+ nested), P5B1-TYPE-01/02,
P5B1-FIELD-01..04, P5B1-ORDER-01/02, P5B1-CALL-01..05,
P5B1-ZERO-01, P5B1-AUTH-01..03.

## 16. Frozen 5A / gate compliance

- No Phase 5A file or semantic was modified.
- No '=' assignment-expression generalization (stop condition A).
- No namespace-model redesign; the ambiguity rule is expression-
  resolution-scoped (stop condition B).
- No descriptor identity change (stop condition C).
- RHS reuses the existing expression parser (stop condition D).
- Declaration-order law preserved exactly (stop condition E).

## 17. Files changed

- include/DualJ/Source/SourceSyntax.h — NominalConstruction kind,
  ExpectedFieldInitializer diagnostic kind, SourceFieldInitializerSyntax.
- lib/DualJ/Source/SourceSyntax.cpp — named-clause grammar.
- lib/DualJ/Source/SourceLexicalResolution.cpp — construction children
  visited as expressions.
- lib/DualJ/Source/SourceControlFlowAnalysis.cpp — NominalConstruction
  fails closed (unavailable) until 5B.2 flow integration.
- include/DualJ/Source/SourceNominalConstruction.h (NEW) +
  lib/DualJ/Source/SourceNominalConstruction.cpp (NEW) — the semantic
  front-end.
- lib/DualJ/Source/CMakeLists.txt — new source registration.
- include/DualJ/Source/SourceStructConstructionIntegration.h +
  lib/DualJ/Source/SourceResultProducer.cpp — prototype quarantine
  (detail namespace, notice).
- unittests/DualJ/Source/Phase5B1NominalConstructionFrontendTest.cpp
  (NEW) + unittests/CMakeLists.txt.
- unittests/DualJ/Source/Phase5BStructConstructionIntegrationTest.cpp —
  quarantine re-proof comments + public-name firewalls.
- This record.

## 18. Regression

See the final execution record in this round's report: Phase 5A
authority, Phase 5A activation, quarantined prototype, P5B1
front-end, all build check targets, build-linux.

## 19. Status

```text
Phase 5B.1:
    COMPLETE / READY FOR INDEPENDENT AUDIT

Struct Phase 5A remains:
    PASS / FROZEN

Phase 5B Syntax Gate remains:
    PASS / FROZEN
```

---

## Phase 5B.1-A — Zero-Clause Downstream Authority Closure

Status: targeted fix implemented in response to the audit verdict
(HOLD — ZERO-CLAUSE CONSTRUCTION NOT YET AUTHORITATIVE DOWNSTREAM).

### 1. Actual production analysis ordering

```text
parse
  -> lexical resolution
  -> nominal/type formation (owns the type context)
  -> nominal-construction resolution   (NEW: computed from the same
                                        lineage, once)
  -> control-flow analysis             (consumes the resolution)
  -> result producer                   (consumes the resolution)
```

The construction resolution was previously NOT invoked by any lib
production path (a separately callable analysis only). It is now part
of the authoritative pipeline: SourceCallableContractFormation (the
path that owns the type context) computes it once and passes it to
analyzeDualJSourceResults, which forwards it to the flow analysis and
the result Analyzer. The quarantined prototype computes it for its own
lineage as well.

### 2. The one shared classification

SourceNominalConstructionResolution gains:

```text
SourceCallLikeClassification ::=
    OrdinaryOrUnresolvedCall | ZeroFieldConstruction | Ambiguous

classifyCallLike(node)   // the single authority for Call-shaped nodes
ambiguousCalls           // span-independent Ambiguous lookup
```

Both the flow analyzer (analyzeCall) and the result Analyzer
(analyzeCall) consume this classification; neither re-derives the
frozen S() rule. New fail-closed diagnostics:

- flow: SourceControlFlowDiagnosticKind::ConstructionEvaluationUnavailable
  and AmbiguousCallConstructionHead (completeness Unavailable — NO
  call resolution, NO argument effects, NO call result);
- result: SourceDiagnosticKind::ConstructionEvaluationUnavailable
  (SemanticAnalysisUnavailable in program readiness) and
  AmbiguousCallConstructionHead (SourceInvalid in program readiness).

### 3. Zero-clause full-pipeline results (P5B1A-ZERO-01..04)

- nominal-only S(): classified ZeroFieldConstruction; flow/result fail
  closed as construction-unavailable; NO stale UnknownCallable
  anywhere (the lexical layer never published one either).
- callable-only S(): ordinary Call; behavior unchanged (internal
  contract resolves cleanly; zero construction diagnostics).
- callable + nominal S(): AmbiguousHead dominates — no call
  capability/result production, no construction evaluation, no
  unknown-callable; the ambiguity diagnostic is authoritative.
- neither: existing unresolved-call behavior (UnknownCallable)
  unchanged; unknown zero-arg calls are never turned into construction
  errors.

### 4. Nonzero-form regression + identifier certificate

S(a = x) remains shape-forced construction even with a coexisting
callable (flow fail-closed); scientific-style field spelling x_1
(the frozen lexer's identifier category: [alpha/_][alnum/_]*) resolves
as a designator to the authoritative FieldId. Every legal field
spelling tokenizes as SourceTokenKind::Identifier (struct declaration
field names and construction designators share the same token path);
quantity-symbol escapes are a distinct token category and are not
legal field spellings; no Unicode rules are invented.

### 5. Prototype quarantine completeness

ALL plan types (SourceStructConstructionIntent,
SourceStructConstructionFailureKind, SourceStructConstructionFieldOutcome,
SourceStructConstructionOutcome) moved into dualj::source::detail along
with executeStructConstruction; the header carries the quarantine
notice; the 166 prototype tests keep passing against the detail entry
with public-name firewalls re-proving no public production entry
exists. Nothing plan-shaped remains at the public production
namespace scope.

### 6. Files changed (5B.1-A)

- include/DualJ/Source/SourceNominalConstruction.h + lib/...cpp —
  classification API + ambiguous set.
- include/DualJ/Source/SourceControlFlowAnalysis.h + lib/...cpp —
  resolution input + fail-closed call gate + 2 flow diagnostic kinds.
- include/DualJ/Source/SourceResultProducer.h + lib/...cpp —
  resolution input + call gate + 2 result diagnostic kinds + import
  mapping + prototype lineage wiring.
- lib/DualJ/Source/SourceCallableContractFormation.cpp — pipeline
  wiring (compute once, pass down).
- lib/DualJ/Source/SourceProgramReadiness.cpp — exhaustive
  classification switches updated (ExpectedFieldInitializer,
  AmbiguousCallConstructionHead -> SourceInvalid;
  ConstructionEvaluationUnavailable -> SemanticAnalysisUnavailable).
- include/DualJ/Source/SourceStructConstructionIntegration.h — plan
  types quarantined into detail.
- unittests/DualJ/Source/Phase5B1AZeroClauseAuthorityTest.cpp (NEW,
  48 assertions) + unittests/CMakeLists.txt.
- This record.

### 7. Regression (5B.1-A)

See the final execution record in this round's report: Phase 5A
authority, Phase 5A activation, quarantined prototype, P5B1 front-end,
P5B1A authority, all build check targets, build-linux.

### 8. Status after 5B.1-A

```text
Phase 5B.1:
    COMPLETE / READY FOR INDEPENDENT FREEZE AUDIT

Struct Phase 5A remains:
    PASS / FROZEN

Phase 5B Syntax Gate remains:
    PASS / FROZEN
```
