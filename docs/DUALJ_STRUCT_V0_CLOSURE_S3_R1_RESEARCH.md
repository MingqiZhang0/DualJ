# DualJ Struct v0 Closure S3-R1 — Generic SemanticallyIndependent Call-Result Instantiation

Status: RESEARCH ONLY. No production code or test changed. The reviewer
decides the S3 implementation gate from this report.

## 1. Corrected ontology

Three distinct operations (verified against production code):

- Copy(existing concrete value): frozen copyAggregateValue / builtin Copy
  kernels — source graph must exist; Move aggregates are frozen-illlegal
  to Copy.
- Move(existing concrete value): frozen whole-aggregate Move — SAME V,
  carrier rehoming, only across an EXISTING value boundary.
- Instantiate(SemanticallyIndependent callable result): fresh caller
  semantic value minted per call site from the result's static shape —
  NOT a Copy of any callee witness, NOT a Move of any existing value.

S3-R conflated Instantiate with Copy; that conflation produced the false
"Move nominal requires interprocedural execution" conclusion.

## 2. Builtin Move precedent (verified in code)

registerOwnedValue mints a FRESH ValueInstance per call site
(newBinding/newValue), pushes localRoot provenance and a conditional
CleanupObligation, and is never connected to the callee's analysis
frame. The Analyzer's functions_ table is used only at
analyzeRoots/analyzeSingle boundaries — no call site ever reads the
callee's frame. Therefore: same-callee-V is NOT a public
callable-boundary invariant; the invariant is a FRESH caller semantic V
per call site, even for Move-semantic builtins. Move across an existing
value boundary (assignment) is SAME-V; instantiation of a summarized
handle is fresh — two different laws, both already frozen.

## 3. Move nominal re-evaluation

The sequence contract -> instantiate fresh caller aggregate V2 (with its
own graph + exactly-one external obligation iff requiresCleanup) ->
ordinary assignment Move (destination = SAME V2, carrier rehomed)
violates NO frozen constitution:

- fresh Move-aggregate minting is exactly what 5B.2-R publication does
  (new parent + children + parent-anchored child obligations + external
  obligation) — frozen precedent;
- no Copy of a Move aggregate occurs (instantiation is not Copy);
- no aliasing with the callee's representative V1 (fresh caller mints);
- the frozen whole-aggregate Move law holds at the assignment boundary;
- exactly one caller-side external responsibility (registerOwnedValue's
  builtin precedent generalized).

Conclusion: nominal Move results are NOT blocked on interprocedural
execution.

## 4. Callee analysis witness ontology

Result observation concreteValue / finalAggregateGraph / result
provenance are representative ANALYSIS WITNESSES (A), not reusable
runtime value prototypes (B). They certify that the callable produces a
coherent nominal result of its declared result type; they are never
reused as caller values and their ValueInstanceIds never cross the call
boundary.

## 5. copyAggregateValue is NOT result instantiation

Rejected as the S3 mechanism. Instantiation is a distinct operation:
for a nominal type it mints a fresh parent + recursively fresh
payload-less leaves, forms the graph with the frozen formAggregateValue
primitive, and creates the static cleanup structure. No Copy of any
aggregate occurs.

## 6-7. Result shape certificate + schema firewall

A static result-instantiation plan for a nominal type contains: nominal
SemanticType, FieldId topology, child SemanticTypes (recursive by-value
structure), static TypeSemantics, static cleanup requirements. Derived
from the SourceProgramTypeContext (authoritative schema +
typeSemantics — the same derivation every Struct kernel already uses),
with the callable contract's resultType as the existential evidence
that the callee produces a result of exactly that shape (authority
separation preserved: TypeUniverse defines the legal shape; callee
handle analysis/contract certifies production of it). No concrete
ValueInstanceIds, no BindingIds, no storage, no payloads, no dynamic
cleanup carriers — the schema firewall is intact: minting fresh
payload-less leaves of the declared field types is value
INSTANTIATION, not schema-driven fabrication of particular values (v0
values carry no payloads anywhere).

## 8. Generic operation

Conceptually ONE generic instantiateSemanticallyIndependentResult(type,
frame, mint):
- builtin: exactly today's registerOwnedValue (fresh V + localRoot +
  conditional obligation);
- nominal: recursive instantiation per the authoritative schema — fresh
  leaves, formAggregateValue per level, parent + child ValueRecords,
  AggregateValueRecords, parent-anchored child obligations,
  external obligation iff requiresCleanup, localRoot provenance — all
  atomic.
Not Struct-specific: it is the natural generalization of the existing
builtin result instantiation to aggregate-typed results.

## 9. Copy aggregate law

V1 (callee construction temp) != V2 (callee staged result Copy) — V2 is
abstracted away at the contract boundary; V3 = caller instantiation
(FRESH, not a copy of anything); V4 = assignment Copy destination
(frozen Copy law). V2->V3 is INSTANTIATION, not Copy.

## 10. Move aggregate law

V1 (callee representative) discarded at the contract boundary; V2 =
caller instantiation (fresh); assignment Move gives the destination the
SAME V2 with the single external carrier rehomed and the graph
untouched. No Move-value Copy; no representative aliasing.

## 11. Cleanup instantiation

Callee-analysis cleanup witnesses stay callee-local. Caller-side
responsibility is created fresh by the instantiation per the STATIC
handle semantics (builtin precedent: registerOwnedValue). Nominal:
parent-anchored child obligations + exactly one external obligation iff
requiresCleanup; cleanup-free copies create zero obligations.

## 12. Contract boundary

Nothing runtime is added to CanonicalCallableContract. The static shape
is derived from the type context (C); the contract's resultType is the
existential production evidence. Public contract / runtime separation
preserved.

## 13. Relations

SemanticallyIndependent: instantiate fresh. SameValueInstanceAs(root):
reuse the caller's existing V, no instantiation. ViewOf(root): preserve
ViewOf; root is never exact result identity; no fresh Owned fabrication.

## 14. Provenance

Instantiated results are caller-local roots (ValueLifetimeProvenance::
localRoot) — the existing generic kind, exactly as today's builtin call
results. No CopyOf provenance, no new Struct-only provenance.

## 15. Failure atomicity

Instantiation validates everything before exposure and applies deltas
as one block; failure creates zero records/obligations/mutations.

## 16. registerOwnedValue future

It becomes the builtin case of the generic instantiation (or delegates
to it); it never remains a naked nominal aggregate mint path.

## 17. What actually needs the interprocedural evaluator

Dynamic result relations depending on callee execution (SameValue/ViewOf
of callee-computed values), precise payload evaluation, runtime-dependent
topology, escaping borrows, richer effects. Owned SemanticallyIndependent
nominal results (Copy AND Move) do NOT.

## 18. Matrix

case / relation / instantiate? / fresh caller V? / graph / assignment /
cleanup / needs concrete callee execution?

- builtin Copy / Independent / yes (registerOwnedValue) / yes / n/a /
  Copy dest fresh / none / no
- builtin Move / Independent / yes / yes / n/a / Move dest SAME V / one
  caller obligation / no
- nominal Copy / Independent / yes (generic) / yes / fresh recursive
  graph / Copy dest fresh / zero / no
- nominal Move / Independent / yes (generic) / yes / fresh graph +
  anchored obligations / Move dest SAME V / exactly one external / no
- borrowed SameValue / SameValue / no / caller V reused / n/a / n/a /
  caller root / no (S4 params)
- borrowed ViewOf / ViewOf / no / root only / n/a / fail-closed
  identity / caller root / no (S4 params)

## 19. Recommendation

B: generic static result-instantiation certificate —
instantiateSemanticallyIndependentResult, derived from the type context
with the contract resultType as existential evidence, covering builtin
and nominal, Copy and Move, through frozen kernels (formAggregateValue,
publication-shaped obligation structure, existing assignment lanes).
NOT a Copy-only Struct bridge; NOT interprocedural execution.

## 20. Implementation gate

One generic model handles nominal Copy AND nominal Move without copying
a Move value, without reusing callee representative IDs, without naked
nominal records, without schema-as-runtime-value, without a
Struct-specific engine, without Step-230 redesign.
