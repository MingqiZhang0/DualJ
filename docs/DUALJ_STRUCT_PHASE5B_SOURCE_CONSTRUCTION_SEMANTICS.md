# DualJ Struct Phase 5B Syntax Gate — Struct Source Construction Semantics Constitution

> **Historical research record — Historical Syntax Epoch: pre-0.0.1.**
> Code examples in this document may use pre-0.0.1 surface syntax (for
> example colon-typed `name : Type` declarations or the `result`-era
> handler spelling) and are **not** current executable DualJ authority.
> The current 0.0.1 language surface is defined by the DLR under
> `language-reference/source/docs/`.

Status: RESEARCH ONLY. No production code changed by this document.

```text
Struct Phase 5A:
    PASS / FROZEN

Phase 5B-R:
    PASS / CLOSED

Phase 5B:
    HOLD — SOURCE CONSTRUCTION SEMANTICS NOT FROZEN

Phase 5B Syntax Gate:
    RESEARCH GO (this constitution)
```

## 1. Authority / precedence table

Every rule below is classified by the DualJ authority hierarchy
(DUJ-0001 frozen constitutional core > latest normative/frozen-candidate
DUJ-0003 + scoped amendments > Product North Star v1.2 > formal
syntax/EBNF > research drafts / roadmap examples > prototype code).

| # | Document / section | Status | Rule relevant to construction |
|---|---|---|---|
| 1 | DUJ-0001 (external normative; referenced by blueprint v1.2 §1.1) | FROZEN constitutional core | .duj source is the application semantic authority; execution/planning inputs cannot invent application semantics. |
| 2 | DUJ-0003 baseline as summarized in blueprint v1.2 §11 | NORMATIVE / frozen-candidate core | Identity layers; Move preserves ValueInstance, Copy creates fresh; ordinary assignment mode is TYPE-DECIDED (Float64/Int64/Bool -> Copy; VectorFloat64 -> Move); no runtime/policy factors may decide assignment semantics. |
| 3 | Blueprint v1.2 §10 "当前未冻结的 Surface Syntax" | NORMATIVE product doc, explicit non-freeze | "struct 最终语法" (struct final syntax) is listed as UNFROZEN surface syntax — spelling deliberately not frozen. |
| 4 | Blueprint v1.2 §11.3 | NORMATIVE (DUJ-0003) | Copy/Move per field follows the frozen TypeSemantics table; construction must use existing value/type semantics, no source-controlled copy=/move= modifiers. |
| 5 | Struct roadmap §2.1 (v0 允许) | ROADMAP CANDIDATE (architecture doc) | v0 includes "complete construction", "named-field formation", "initializer source order", "staged construction", "failure cleanup", "whole-value publication"; v0 DEFERS "default field initializer" (§2.2). |
| 6 | Struct roadmap §33 / §34 | ROADMAP CANDIDATE (illustrative) | Construction = evaluate initializers -> stage -> validate -> publish once; named initializers evaluate in SOURCE-WRITTEN order, no declaration-order reordering; example S(a = f(), b = g(), c = h()). ILLUSTRATIVE — the roadmap is not a frozen grammar. |
| 7 | Struct construction/failure research §1 | RESEARCH, but the §6 law was CHECKPOINT-FROZEN by the Phase 5A freeze audit (commit 81e4653) | Surface constructor syntax (S(...), S{...}, named/positional) EXPLICITLY NOT DECIDED here. |
| 8 | Struct construction/failure research §6 (frozen via 5A freeze) | FROZEN LAW (checkpointed) | "Field initialization proceeds in source declaration order (= SourceNominalTypeDescriptor::fields vector order), strictly interleaved per field: evaluate RHS, then activate, before the next field's RHS is evaluated." |
| 9 | Phase 5A implementation record (frozen) | FROZEN | Embodied laws: source declaration order evaluate -> activate; single auditable activation point; authoritativeNextField derives the next field at ordinal = activations.size() from the declaration-order schema; no parent identity during Constructing; reverse exactly-once failure cleanup; external side-effect non-rollback; Consume non-resurrection. |
| 10 | SourceProgramTypeContext.h:36-39 (frozen header) | FROZEN CODE | Descriptor fields vector order = source declaration order; "deterministic schema metadata (diagnostics, future initializer mapping)"; SourceNominalFieldSchema { FieldId id; string name; SourceSpan nameSpan; SemanticType type } — field-name -> FieldId resolution exists; duplicate field names fail formation (FormationState::Invalid). |
| 11 | SourceSyntax.h / SourceSyntax.cpp (frozen parser) | FROZEN CODE | No construction expression kind; probe-verified: S(a = 1.0, b = 2.0) fails to parse; type references exist only in declaration positions; call callees resolve lexically to callable symbols, and a LocalBinding in call position yields the NotCallable diagnostic. |
| 12 | Current 5B prototype code | PROTOTYPE (quarantined) | No authority. |

## 2. Existing frozen facts

1. Phase 5A semantic kernels are frozen: given an authoritative current
   source fact, Copy requires Read only; Move requires Read + MoveOut;
   freshness, exact child identity, cleanup carrier transfer, failure
   atomicity, real Uninitialized/MovedFrom encodings, SCOPE-D02.
2. Field activation is declaration-ordered at ordinal =
   activations.size() (authoritativeNextField); the syntax gate may NOT
   change this.
3. Construction is staged: no parent ValueInstanceId exists during
   Constructing; the aggregate is not source-visible before success
   (roadmap §33: no half-created Struct observation, no field place
   during construction).
4. Failure semantics: reverse exactly-once cleanup of SUCCESSFUL
   activations; external side effects never roll back; the kernels are
   atomic (any rejection leaves source/world/construction unchanged and
   mints nothing).
5. Assignment mode is type-decided (DUJ-0003 §11.3); no source-level
   copy=/move= control exists or may be introduced by this gate.
6. Default field initializers are DEFERRED (roadmap §2.2; failure
   research) — therefore completeness must be explicit.

## 3. Explicitly unfrozen facts

1. The surface spelling of construction (blueprint v1.2 §10).
2. Any SourceSyntaxKind / AST shape for construction (nothing exists).
3. Any field-initializer child relation (nothing exists).
4. Call-vs-construction disambiguation at the parser level.
5. Type-name resolution in expression position (only callable-symbol
   and local-binding resolution exists today).
6. The exact diagnostic taxonomy for construction failures.

## 4. Order-law conflict analysis

Conflict: frozen law #8 (declaration order, interleaved evaluate ->
activate) vs roadmap candidate #6 (source-written evaluation order,
no declaration-order reordering).

Authority resolution: #8 is checkpoint-frozen (elevated by the Phase 5A
freeze audit above roadmap-candidate status); #6 is a roadmap candidate
whose own example is written IN declaration order. No higher-authority
material (DUJ-0001, DUJ-0003 baseline, blueprint) requires arbitrary
initializer ordering. Therefore the conflict is resolvable by
constraining the surface grammar so that, for every LEGAL v0 program,
source-written order == declaration order; the roadmap rule is then
satisfied vacuously (no reordering ever occurs) and the frozen law
holds verbatim.

Three models examined (per gate instruction):

- MODEL A (write order must match declaration order): compatible with
  the frozen law with ZERO 5A change; named fields still protect
  against positional mistakes; deterministic side effects; simple
  failure frontier. Cost: named syntax cannot reorder fields.
- MODEL B (arbitrary source-written order): would change
  authoritativeNextField semantics — requires a Phase 5A amendment
  (frozen-law conflict; NOT selected; recorded as the amendment path
  if future authority ever demands it).
- MODEL C (evaluate source order, activate declaration order):
  violates the frozen interleaving law (evaluate then IMMEDIATELY
  activate before the next RHS) and changes failure/cleanup
  attribution for produced-but-not-yet-activated values — REJECTED as
  a reconciliation hack.

## 5. Order-law final ruling

RULING: MODEL A for Struct v0.

Frozen for the gate:

1. SOURCE VALIDATION ORDER: initializer clauses are checked against
   the declaration-order schema field-by-field as they are written;
   a clause whose field name does not match the next expected
   declaration-order field is a compile-time formation error
   ("field initializers must appear in declaration order").
2. RHS EVALUATION ORDER: declaration order, strictly interleaved —
   evaluate RHS_i, then activate field_i, then evaluate RHS_{i+1}
   (the frozen law, verbatim).
3. FIELD ACTIVATION ORDER: declaration order (frozen
   authoritativeNextField).
4. FAILURE-CLEANUP FRONTIER: the successfully activated prefix, in
   reverse successful activation order (frozen 5A).
5. Out-of-order clauses are rejected at formation/validation time,
   BEFORE any RHS evaluation begins, so no partial evaluation of an
   out-of-order construction can occur.

No Phase 5A amendment is required under this ruling.

## 6. Abstract nominal-construction semantic form

Semantic object (abstract, spelling-independent):

```text
NominalConstructionExpr
    target-type source      : nominal type name in the program type
                              context (semantically resolved, never an
                              external argument)
    initializer clauses     : ordered list, one per declared field
                              (complete, exact, declaration order)
    each clause             : ( field designator: source field NAME
                                  resolved to FieldId,
                                RHS: an ordinary source expression )
```

Invariants:

- clause count == declared field count (zero-field nominal: zero
  clauses);
- field designators are pairwise distinct and cover exactly the
  descriptor's field set;
- after resolution, field identity is the descriptor's FieldId — never
  string identity, never caller-supplied;
- the expression denotes a fresh aggregate ValueInstance of the target
  nominal type, staged while incomplete, not source-visible before
  success.

This semantic form must survive any later spelling adjustment without
meaning change.

## 7. Target-type derivation

Correction of the 5B-R over-strong claim: the constitutional
requirement is that the target nominal type DERIVES FROM .duj SOURCE
SEMANTICS — it is not yet frozen that the construction expression
must name it explicitly.

Evidence and ruling:

- Roadmap §34's candidate form is explicit-headed (S(...)) —
  candidate, not frozen.
- No contextual expected-type propagation for EXPRESSIONS exists
  anywhere in v0: variable declarations require explicit type
  references; only function RESULT expectations have infer/explicit
  machinery (FunctionResultExpectation). Building contextual
  construction would require a new expected-type mechanism with no
  authority today.
- Smallest authority-supported rule: EXPLICIT TYPE HEAD. The head
  name resolves through the authoritative program type context to a
  finalized nominal descriptor (the same domain authority that
  beginAggregateConstruction already enforces).
- Contextual construction (expected-type-supplied target) is DEFERRED
  as a future mechanism; it must not be smuggled in by an external
  targetType argument either way.

RULING: v0 construction is explicitly type-headed; target nominal
resolves via SourceProgramTypeContext; no external targetType input.

## 8. Named / positional ruling

RULING: v0 construction is NAMED-FIELD ONLY.

- Roadmap §2.1 lists "named-field formation" for v0; no positional
  form appears in any authority.
- Positional construction is DEFERRED (it would add an order and
  arity surface with no authority and would weaken the
  declaration-order ruling).

## 9. Missing / duplicate / unknown-field rules

RULING (deterministic, fail-closed, before any RHS evaluation):

- missing field: compile-time formation error ("field f has no
  initializer");
- duplicate field: compile-time formation error ("field f appears more
  than once");
- unknown field: compile-time formation error ("name is not a field of
  T");
- out-of-order clause: compile-time formation error per §5.1;
- zero-field nominal: zero clauses required (S()); extra clauses are
  unknown-field errors.

All clause-set validation completes BEFORE the first RHS is evaluated
(a single validation phase, preserving the no-partial-evaluation
property).

## 10. Field resolution

- source field name -> FieldId via SourceNominalFieldSchema::name
  match inside the resolved descriptor (the frozen formation schema;
  duplicate names are already impossible in a finalized descriptor —
  formation fails Invalid).
- resolution is against the TARGET nominal's descriptor only; a field
  name from another nominal domain fails closed (wrong-domain).
- FieldId is never caller-supplied and never a string in later phases.

## 11. RHS expression domain

RULING:

- Syntax: the RHS of each clause is an ORDINARY source expression
  (the normal v0 expression grammar). The gate does NOT freeze
  "initializer RHS can only be an identifier".
- Evaluator support (implementation phases): Binding-source RHS is the
  first supported category; literal, expression-temporary, nested
  constructor result, staged owned result, and function-result
  temporary categories remain DEFERRED with explicit diagnostics and
  NO bare-ValueInstanceId fallback (the frozen 5A deferral, unchanged).
- The syntax permits the general expression grammar from day one, so
  no grammar change is needed when later RHS categories are
  implemented.

## 12. Copy / Move derivation — TWO-LAYER RULE (corrected)

RULING (no new authority; uses frozen value/type semantics). The
construction syntax chooses NEITHER "please Copy this" NOR "please
Move this". The semantic path is:

```text
field declaration / TypeSemantics
    -> authoritative AssignmentMode     (which operation the field
                                          REQUIRES)
    -> evaluate actual RHS
    -> derive current source-place authority
    -> check whether the required operation is LEGAL
    -> invoke the frozen Phase 5A kernel
```

Layer 1 — the operation the field requires (frozen, type-decided):

- Copy-mode field: the field requires the Copy operation. Legality:
  source Read == true; MoveOut NOT required; Owned NOT required.
- Move-mode field: the field requires the Move operation. Legality:
  source Read == true AND source MoveOut == true.

Layer 2 — whether that operation is legal for the actual source
(current source-place authority, frozen 5A):

- the same Borrowed readable source can SATISFY a Copy field but
  canNOT satisfy a Move field;
- the evaluated RHS category determines the SOURCE evidence
  (binding-source vs deferred non-binding categories per §11);
- no source syntax modifier (copy= / move= / ref= / ownership=)
  exists or may be introduced, and no modifier may override the
  field's authoritative mode.

## 13. Side-effect / evaluation order (certificate)

Canonical trace under the §5 ruling for

```text
struct S
    a: T
    b: T
end
S(a = sideEffectA(), b = sideEffectB())
```

where both fields are Copy-mode (Move-mode differs only in the
activate step's transfer):

```text
validate clauses (names, completeness, order)   // §9, before evaluation
RHS(a): evaluate sideEffectA() -> produce V_a     (external effects fire HERE)
activate(a): install fresh/copy child for field a (single audit point)
RHS(b): evaluate sideEffectB() -> produce V_b
activate(b): install child for field b
(publication: parent identity — LATER phase, out of gate scope)
```

Conceptual failures (binding-source slice):

- RHS(a) fails: no activation, no produced value survives (kernels are
  atomic; for binding Move the source is untouched on rejection; for
  Copy nothing is minted before success), construction fails, zero
  cleanup, external effects of sideEffectA (if any fired) do NOT
  roll back (frozen non-rollback law).
- activate(a) fails: frozen kernel atomicity — nothing installed,
  nothing minted, source/world unchanged; construction fails; no
  cleanup entries exist for a.
- RHS(b) fails: a is already activated; cleanup frontier = {a},
  reversed = cleanup(a) exactly once (frozen reverse exactly-once).
- activate(b) fails: same frontier {a}; b was never successfully
  activated -> no b cleanup (frozen: cleanup only for successful
  activations).

For future NON-binding RHS categories, the produced-but-not-yet-
activated value's ownership attribution is an open item of that
category's own gate; it is NOT silently resolved here. The frozen 5A
failure semantics remain compatible with the §5 ruling for the
binding-source slice.

## 14. Failure semantics compatibility

RESULT: COMPATIBLE. The §5 ruling (Model A) preserves the frozen
interleaving law, the single-audit-point activation, the reverse
exactly-once successful-prefix cleanup, and non-rollback of external
effects, with NO Phase 5A amendment. The only gate-level addition is
clause-set validation BEFORE any evaluation, which only makes
rejections earlier and cannot weaken any frozen law.

## 15. Surface syntax candidates

Candidate audit (small set, per gate instruction):

CANDIDATE 1: S(a = x, b = y)
- roadmap §34's illustrative form;
- `=` inside parens is unambiguous in v0 (assignment is
  statement-level; no call argument is an assignment expression;
  probe-verified the current parser rejects the form, so no existing
  production can silently change meaning);
- reads Julia-like (named keyword style);
- future keyword-argument compatibility: structurally similar but
  resolved through the TYPE authority, never the call authority;
- nested constructions and multiline formatting compose naturally.

CANDIDATE 2: S(a: x, b: y)
- `:` is v0's type-annotation separator; using it for field-value
  binding creates a reading conflict with `x: T` annotations and
  inside expressions it would collide with any future inline type
  ascription — REJECTED for v0.

CANDIDATE 3: any other Julia-like form already supported or implied:
- none found in the repository's authority materials beyond the
  roadmap example (searched in 5B-R; re-verified).

RECOMMENDED v0 SPELLING: Candidate 1 — S(a = expr, b = expr, ...),
with zero-field form S(). This is a RECOMMENDATION for the freeze
adjudication, not a self-frozen grammar.

## 16. Call-vs-construction disambiguation — SYMBOL NAMESPACE AUDIT

### 16.1 Can nominal and callable names collide?

YES — they legally coexist in the frozen model, and the model is
silent on expression-position resolution. Exact evidence:

- SourceLexicalResolution.cpp:559 — StructDeclaration nodes are
  SKIPPED by lexical resolution; struct names never enter the lexical
  name table.
- Function names live in the lexical name table (visitFunction,
  declareName -> FunctionSymbol) with DuplicateBindingInScope for
  collisions among lexical names only.
- SourceProgramTypeContext.cpp:140-165 — nominal names live in a
  SEPARATE namespace (declarationsByName_) with
  DuplicateNominalTypeName among nominals only.
- NO cross-check exists in either direction.
- Probe-verified (frozen pipeline): the program

      struct S
      end

      function S()
        touch_unit()
      end

  parses completely, produces ZERO lexical diagnostics, registers the
  callable S, and forms the nominal S successfully (formation
  diagnostics empty). Both namespaces legally contain S.

This is CASE B of the gate audit (names CAN collide), and the
cross-namespace expression-position resolution rule is the missing
piece this section now supplies.

### 16.2 Nonzero clause form S(a = x, b = y) — UNAMBIGUOUS IN V0

- v0 has NO named function-call arguments and NO expression-level
  assignment: '=' is statement-level only, and a named clause is not
  a legal call-argument shape (probe-verified: the frozen parser
  rejects the form today).
- Therefore the clause shape itself forces construction; a coexisting
  callable does NOT make the clause form a call (shape wins).
- The head name must still resolve to a finalized nominal of this
  program through SourceProgramTypeContext; otherwise fail closed.
- Capitalization plays no role.
- FUTURE NOTE (not a v0 blocker): if named function arguments later
  reuse this spelling, a future disambiguation rule will be required
  at that time.

### 16.3 Zero-clause form S() — DETERMINISTIC RESOLUTION LAW

Because §16.1 proves the two resolutions are NOT mutually exclusive,
the zero-clause form needs an explicit deterministic rule. RULING:

1. Resolve the head through the frozen lexical/callable path
   (CallCallee resolution).
2. Resolve the head through the program type context (finalized
   nominal of THIS program).
3. EXACTLY ONE resolves -> that interpretation (callable -> Call;
   nominal -> zero-field construction).
4. BOTH resolve -> deterministic AMBIGUITY diagnostic (fail closed;
   NO silent precedence for either namespace). This is consistent
   with the frozen DualJ name-resolution philosophy
   (DuplicateBindingInScope, DuplicateNominalTypeName,
   DuplicateFieldName all fail closed on collision).
5. NEITHER resolves -> fail-closed diagnostic.

Capitalization is NOT part of the rule. A program that needs both a
callable S and a nominal S must rename one of them before S() can be
written unambiguously.

### 16.4 Zero-field construction certificate

For a zero-field struct construction (S() with S resolving to a
zero-field nominal and no callable collision):

- no RHS evaluation occurs;
- no field activation occurs;
- no child field ValueInstance is produced;
- the construction staging begins;
- successful completion may later produce/publish the aggregate
  according to later publication semantics (out of this gate's
  scope).

No fake field may be synthesized merely to distinguish construction
from call.

### 16.5 Spelling freeze outcome

BOTH S(a = x, b = y) and S() can be frozen under ONE coherent v0
construction spelling, with the resolution law of §16.2/§16.3. The
zero-clause form is now covered; no distinct zero-field spelling is
required.

## 17. AST vs HIR layering

Answers to the three separate questions:

1. Parser: YES — the clause form needs a distinct surface grammar
   rule (existing Call cannot carry named clauses). The zero-clause
   form may share the call-like surface node with semantic
   disambiguation. The gate does NOT decide the final
   SourceSyntaxKind name (implementation concern, post-freeze).
2. Lexical resolution: YES — a new use kind is required for the head
   (nominal-type-name-in-expression-position, resolved against the
   program type context) and for field designators (name -> FieldId
   against the target descriptor). Existing identifier resolution
   inside RHS expressions is unchanged.
3. Typed semantic/HIR: YES — a distinct NominalConstruction construct
   exists after name/type resolution, carrying the resolved target
   descriptor and the ordered resolved field clauses; the 5A
   construction machine consumes THAT, never surface spelling.

Consequence: SourceSyntaxKind and the semantic construct must not be
conflated; the 5B-R assumption of "one new syntax kind" is refined
into surface-rule + resolution + HIR layering above.

## 18. Recommended v0 spelling

```duj
struct S
    a: Float64
    b: VectorFloat64
end

function make_s()
    S(a = 1.0, b = make_vector())   // named-field, declaration order
end
```

- zero-field: S();
- field clauses in declaration order (Model A);
- RHS = ordinary expressions (binding-source first; others deferred);
- no source-level copy=/move= modifiers.

## 19. Deferred features

Positional construction; contextual (expected-type) construction;
default field initializers; nested-constructor-result RHS and the
other non-binding RHS categories (literal/temporary/staged/function
result); whole-value publication and parent identity; construction
visibility rules at the evaluator; field replacement; destructuring;
custom copy/move hooks.

## 20. Exact implementation prerequisites

Before parser/AST/evaluator implementation may resume:

1. This constitution is frozen by the independent syntax-gate audit.
2. The order ruling (Model A) is accepted as compatible with frozen
   Phase 5A (no amendment path triggered).
3. The recommended spelling S(a = e, ...) and its zero-field form S()
   are adjudicated, or an alternative spelling is frozen with the
   same semantic model and the same §16 resolution law.
4. The symbol-namespace finding (§16.1) and the zero-clause
   ambiguity rule (§16.3) are accepted — no silent callable/nominal
   precedence.
5. The AST/HIR layering (§17) is accepted (surface rule + new lexical
   use kinds + NominalConstruction HIR).
6. The current 5B prototype quarantine (§12 of the gate prompt)
   stands: SourceStructConstructionIntent / fieldInitializerPositions /
   caller targetType / caller staging / the current
   executeStructConstruction signature are removed or re-hosted; the
   reusable pieces (prepareFrame, Frame/flow fusion, consistency
   checks, identity fusion, provenance derivation, kernel bridge,
   evaluator-owned mint) are carried into the new implementation.
7. The 166 prototype assertions are re-hosted against REAL
   construction syntax (they remain kernel-integration evidence, not
   construction-integration proof).

No production code was changed by this constitution.

---

## Gate self-assessment against the nine labelled pass conditions (A-I)

A. .duj-only application authority: YES (target/field/order all
   source-derived).
B. target type from source semantics: YES (explicit head, §7).
C. field mapping from source syntax: YES (named clauses -> descriptor
   FieldIds, §9/§10).
D. initializer order unambiguous: YES (Model A, §5).
E. order compatible with frozen 5A: YES (no amendment needed, §5/§14).
F. missing/duplicate/unknown deterministic: YES (§9).
G. parser vs semantic constructs not conflated: YES (§17).
H. no unresolved ambiguity with calls/assignment/annotations: YES
   (§16; `:` candidate rejected; `=` clause form unambiguous; zero-
   clause form covered by the explicit both-resolve ambiguity rule of
   §16.3 — no silent precedence).
I. no external statement-position plan needed: YES (construction
   derives entirely from source; the plan format is eliminated from
   the future path).

```text
Phase 5B Syntax Gate:
    PASS / READY FOR FINAL INDEPENDENT FREEZE

Phase 5B remains:
    HOLD
```
