# Step 235 — Control-Flow Abstract State / Join Algebra Constitution

> **Historical research record — Historical Syntax Epoch: pre-0.0.1.**
> Code examples in this document may use pre-0.0.1 surface syntax (for
> example colon-typed `name : Type` declarations or the `result`-era
> handler spelling) and are **not** current executable DualJ authority.
> The current 0.0.1 language surface is defined by the DLR under
> `language-reference/source/docs/`.

Status: research complete; candidate source-semantic constitution

Decision: `STEP_235_CONTROL_FLOW_ABSTRACT_STATE_JOIN_ALGEBRA_GO`

This document defines the source-semantic laws needed to analyze initialization,
Move, current-value provenance, abrupt control, and loop-carried state. It does
not implement a parser, CFG, SSA, phi, fixed-point engine, solver, runtime,
CCIR, backend, new syntax, representation semantics, or physics structure.

The recommended v0 is a branch-sensitive, non-relational, finite-height
analysis keyed only by already-resolved `BindingId`. Its binding core is the
existing constrained product of `InitState` and `IdentityState`; diagnostic
absence causes are a bounded side fact. Normal continuation and abrupt effects
are separate outputs. No join creates a `BindingId` or `ValueInstanceId`.

## 1. Status, scope, and repository reality

Research began from:

```text
pwd          /home/mingqi-zhang/dev/projects/DualJ
repo root    /home/mingqi-zhang/dev/projects/DualJ
branch       feat/duj-dialect-bootstrap
starting HEAD ef5a97df21c5f96d2d5873a68bf4cda99a6e0759
```

The preceding commits were `ef5a97d run quantity certificates in source
aggregate` and `32cdd1a produce quantity symbol source authority`. The worktree
contained six pre-existing untracked user documents:

```text
docs/DUALJ_CONSERVATIVE_DUAL_LANE_REPRESENTATION_SEMANTICS_RESEARCH.md
docs/DUALJ_MANY_BODY_SYSTEMS_RESEARCH.md
docs/DUALJ_MATHEMATICAL_PHYSICAL_SYMBOL_IDENTIFIER_AND_RENDERING_CONSTITUTION.md
docs/DUALJ_PHYSICS_STRUCTURAL_LAYER_LATTICE_DOMAIN_FIELD_HILBERT_RESEARCH.md
docs/DUALJ_ULTIMATE_PRODUCT_BLUEPRINT_V1_1.md
docs/DUALJ_ULTIMATE_PRODUCT_BLUEPRINT_V1_2.md
```

They were treated as read-only user material and were not edited, staged, or
committed. Repository searches found no `AGENTS.md`.

The current tracked tree contains no standalone DUJ-0001, DUJ-0003, Step-230,
or EBNF document. That is a traceability limitation, not permission to invent
their contents. The authority was reconstructed from the latest Blueprint
v1.2 authority statement and DUJ-0003 baseline, the Step 230 production
kernels, the complete relevant sections of Steps 231–234, the source parser,
and their implementation certificates. This absence is YELLOW; no conflicting
rule was found.

Entry baselines were green:

| Target | Result | Recorded marker/counts |
|---|---|---|
| `check-dualj-quantity-symbols` | PASS | `QUANTITY_SYMBOL_TESTS_PASS assertions=4068 catalog_entries=41 fixtures=4 catalog_generated_cases=205 invalid_command_cases=88 malformed_run_cases=40 suffix_malformed_cases=24 generated_lexical_certificates=384 large_source_occurrences=1000` |
| `check-dualj-lexical-resolution` | PASS | `SOURCE_LEXICAL_RESOLUTION_TESTS_PASS assertions=1114 fixtures=3 formal_law_certificates=64` |
| `check-dualj-source-results` | PASS | syntax cases 12; lexical assertions 1114; quantity assertions 4068; `SOURCE_RESULT_PRODUCER_TESTS_PASS assertions=296 fixtures=10 branch_join_certificates=25 iteration_authority_cases=4 loop_lexical_scope_cases=11 assignment_transfer_cases=7 type_resolution_cases=6 lexical_integration_cases=12` |
| `check-dualj-semantics` | PASS | aggregate marker `RESULT_PROJECTION_INTEGRATION_PASS` |

## 2. Authority hierarchy and inventory

The applicable hierarchy is:

1. DUJ-0001 frozen constitutional core, as identified by the Blueprint;
2. DUJ-0003 normative/frozen-candidate ownership, assignment, and dataflow
   rules, represented by the Blueprint and canonical kernels;
3. current Blueprint v1.2;
4. current structural source grammar implemented by `SourceSyntax`;
5. frozen Step 230 result kernels and Step 231 result/tail constitution;
6. frozen Step 232 source-result architecture and loop checkpoint boundary;
7. frozen Step 233 lexical constitution and its implementation record;
8. frozen Step 234 quantity-only amendment and Step 234-B implementation;
9. this Step 235 constitution;
10. implementation artifacts and future lowering choices.

Authority inventory:

| Status | Rules |
|---|---|
| FROZEN | `BindingId`, `ValueInstanceId`, `StorageObjectId`, `CleanupScopeId`, `StagingId`, and `LexicalScopeId` are distinct; Copy creates a value; Move preserves value identity and invalidates the source; type decides assignment mode; canonical assignment owns overwrite/reinitialization; result staging precedes cleanup; `Unit`, `NormalTail`, `ExplicitReturn`, and control bottom are distinct. |
| FROZEN | Step 231 tail destinations, implicit missing-else Unit value path, abrupt-arm exclusion from local value joins, ordinary-loop Unit, unit `break`, non-value `continue`, discard normal-value transform, same-frame return/discard discipline, and nested callable frame isolation. |
| FROZEN | Step 233 nearest sequential lookup, callable roots, arm/body child scopes, no Sequence scope, implicit-first-binding only on total lookup failure, typed declarations as current-scope declarations, duplicates despite unreachability, branch-local non-escape, and capture unavailable. |
| FROZEN | Blueprint/DUJ-0003 `InitState {U,I,M}` and `IdentityState {None,Exact,Choice,Unknown}`, conservative join, no identity created by merge, stable fixed points, and static Copy transfer to abstract Unknown. |
| FROZEN | Step 234 quantity VARIABLE names use ordinary Step 233 `BindingId`; ELEMENT/ITERATION execution is unavailable; `\\pi` and `\\hbar` have no builtin meaning. |
| IMPLEMENTATION ARTIFACT | `SourceResultProducer::Frame`, synthetic temporary `BindingId` carriers, `nonStraightLineDepth`, `AssignmentControlFlowUnsupported`, loop state checkpoint/restore, vector-backed maps, and exact diagnostic English. These may migrate but cannot become language rules. |
| YELLOW | Exact future representation of control targets, diagnostic witnesses, cleanup guards, and source-flow result records; naming of `Choice`/`Unknown`; proof strength for nontermination. |
| DEFERRED | Complete iterator effects, consuming/mutating call effects, capture storage, structured error algebra, ELEMENT/ITERATION execution, interprocedural recursion/effects, Match, partial-field Move, and predicate/relational refinement. |

Step 235 may define which predecessor facts survive a structured join, the
precision order, environment projection, normal/abrupt separation, loop
equations, use requirements, and interfaces to existing authorities. It may
not change lexical identity, assignment/Copy/Move, type compatibility,
ownership transfer, cleanup discharge, result inference/staging, syntax, or
backend representation. A discovered conflict with those facts would be RED;
none was found.

## 3. Non-goals and firewalls

- No CFG, SSA, phi, MIR, solver, fixed-point implementation, runtime, CCIR, or
  backend work is authorized.
- No new surface forms (`let`, `match`, `try`, `defer`, `goto`, labeled break,
  loop expressions, break values, union types) are introduced.
- No Rust-style field partial Move exists in v0. A binding value is available
  or unavailable as a whole under current MVM authority.
- No effect system or interprocedural recursion fixed point is invented.
- No RepresentationInstance, certificate, TT/QTT, materialization, Bravais
  structure, or Physics Structural Layer concept participates.
- The subsystem is named Control-Flow Abstract State / Join Algebra, never the
  ambiguous subsystem name “Lattice.”

## 4. Existing implementation inventory

The relevant implementation was read directly, including `SemanticTypes.h`,
`SemanticState.h`, `DataflowState.h`, `DataflowTransfer.h`, `DataflowBridge.h`,
cleanup/result headers, `SourceSyntax`, `SourceLexicalResolution`, and
`SourceResultProducer`.

| Fact | Owner authority | Current representation | Path-sensitive now? | Join needed? | Step 235 may define? | Deferred? |
|---|---|---|---:|---:|---:|---:|
| binding identity/type | lexical + type | `BindingId`, `MvmTypeKind` | identity structural | no type join | domain law only | richer types |
| initialized | semantic/dataflow | `InitState` U/I/M | semantic CFG yes; source no | yes | yes | no |
| current value identity | value/dataflow | `IdentityState` None/Exact/Choice/Unknown | semantic CFG yes | yes | yes, not allocation | richer provenance |
| moved-from reason | assignment/diagnostic | `UninitializedDiagnosticFact`, `lastMovedValue` | straight line | bounded cause join | interface/summary | final wording |
| Copy/Move transition | assignment | canonical `SemanticState`; abstract `DataflowTransfer` | straight line/abstract | transfer, not redefinition | no | wider type set |
| parameter origin | parameter/ownership | `borrowedParameter` in source frame | straight line | yes after rebind | routing law only | general value categories |
| value/type/storage registry | semantic value | `ValueRecord` | straight line | must not union unboundedly | no | future representation |
| cleanup responsibility | cleanup | `CleanupObligation`, carrier, scope, active | straight line | authority-specific | interface only | guarded lowering |
| cleanup domain | cleanup | static scope/domain tables, explicitly outside binding lattice | structural | no core join | no | mapping realization |
| lifetime provenance | lifetime | exact `ValueInstanceId` registry | straight line | result-specific | interface only | abstract lifetime join |
| result staging | Step 230 | `OwnedResultStagingState` | per exit | explicit exits aggregate later | no | none here |
| normal/abrupt result | Step 231/232 | `Effect` normal facts, exits, diverges, break/continue | structured path summary | yes, separate axes | yes | structured `?` payload |
| reachability | source result | `normalReachable` bool | structured | bottom needed | yes | stronger proof |
| branch assignment | source result | `AssignmentControlFlowUnsupported` | no | yes | constitution only | production next gate |
| loop state | source result | checkpoint and restore one possible body | no fixed point | yes | equations only | production next gate |
| unsupported/unknown | many authorities | typed diagnostics/outcomes | n/a | never permission | separation law | features listed above |

Existing `DataflowState` already validates same-domain environment joins,
subsumption, a maximum of three strict weakenings per binding, and fixed-point
convergence. Existing MLIR dataflow is an implementation artifact consuming
this domain; it is not source-semantic authority and does not authorize Step
235 to construct CFG or phi. Source result production still rejects branch and
loop assignment and therefore does not yet satisfy this constitution.

The current implemented grammar, reconstructed from the complete parser rather
than a nonexistent standalone EBNF, is relevantly:

```text
program       ::= separator* statement* EOF
statement     ::= function | if | return | discard | for | while
                | break | continue | declaration | assignment | expression
function      ::= "function" ordinary-name "(" parameters? ")"
                  ("->" type-name)? separator sequence "end"
if            ::= "if" expression separator sequence
                  ("else" separator sequence)? "end"
for           ::= "for" declaration-capable-name "in" expression
                  separator sequence "end"
while         ::= "while" expression separator sequence "end"
declaration   ::= declaration-capable-name ":" type-name
                  ("=" expression)?
assignment    ::= assignment-target "=" expression
expression    ::= primary (binary-operator primary)*
separator     ::= newline | ";"
```

Quantity VARIABLE names extend declaration-capable names; quantity ELEMENT and
ITERATION forms are syntactic assignment targets but execution-unavailable.
Current `if` is parsed only as a statement/construct, not as an expression
primary, although Step 231 already defines demanded-if result semantics. That
is a YELLOW parser-placement gap for a later authorized syntax gate, not a
reason for Step 235 to add syntax or alter the branch law.

## 5. Terminology and ownership of facts

`Incoming environment` is a reachable mapping for the bindings visible at a
semantic program point before a transfer.

`Normal successor state` is either `NoNormalFlow` or a reachable abstract
environment that reaches the construct's local continuation.

`Abrupt effect summary` is a separate finite summary of returns, loop-targeted
break/continue edges, proved divergence/nonreturning paths, and future
structured propagation. It is not a normal environment.

`Per-binding abstract fact` is the constrained initialization/provenance fact
for one resolved `BindingId`, with its fixed type. Diagnostic cause/witness
metadata may attach without changing permission.

`Abstract environment` maps each `BindingId` in the join point's lexical
visible set to exactly one per-binding fact. Function symbols are not members.

Authority partition:

| Authority | Owns |
|---|---|
| lexical | visible identities, declaration legality, scopes, target resolution |
| semantic value/assignment | actual Copy/Move, new/preserved value identity, overwrite, reinitialization |
| control-flow | normal reachability, join topology, state precision loss, loop equations |
| ownership | whether a current path owns, borrows, consumes, or transfers a value |
| cleanup | active obligations, carrier/domain, guarded discharge/rehome |
| result | tail/return evidence, ownership/relation/lifetime, staging |

Step 235 is an orchestrating control-flow authority, not a God State. It joins
its core facts and routes predecessor-specific attachments to their owners.

## 6. Lexical identity firewall

Let `Visible(J)` be the set of assignable runtime `BindingId` values visible
at join point `J`, supplied by Step 233. The environment domain is exactly
`Visible(J)`. It is never a union of spellings.

For every normal predecessor `p`, projection `project_J(E_p)`:

1. retains facts for every `b in Visible(J)`;
2. drops child-only binding visibility only after its scope-exit obligations
   have been handed to cleanup/lifetime authority;
3. never renames or synthesizes a binding;
4. treats a missing fact for a visible `BindingId` as incomplete/internal
   analysis, not as `Uninitialized`;
5. rejects a type disagreement for one `BindingId` as an invariant/type error.

Consequently:

```duj
if flag
    x = 1
else
    x = 2
end
use(x)
```

has two sibling-local binding IDs and no post-if `x`. In contrast:

```duj
x: Int64
if flag
    x = 1
else
    x = 2
end
use(x)
```

has one enclosing `BindingId` in both predecessor environments. Control-flow
analysis cannot synthesize lexical identity. This is a hard No-Go.

## 7. Recommended v0 per-binding model

For a fixed `BindingId b` with fixed type `T`, the semantic core is:

```text
BindingFlowFact(b) = (T, InitState, IdentityState)
```

with these well-formed combinations:

| Init | None | Exact(V) | Choice | Unknown |
|---|---:|---:|---:|---:|
| Uninitialized | legal | illegal | illegal | illegal |
| Initialized | illegal | legal | legal | legal |
| MaybeInitialized | illegal | legal | legal | legal |

`IdentityState` describes provenance only on paths where a current value is
present. This conditional interpretation explains why joining U/None with
I/Exact(V) gives M/Exact(V): the binding is maybe present, and every present
path has V.

An optional bounded diagnostic attachment is:

```text
AbsentCauseSummary subset-of {NeverInitialized, MovedFrom}
```

It summarizes absent paths and carries bounded representative spans/reasons.
It does not alter legality. Initialized has no absent cause; Uninitialized has
at least one; MaybeInitialized may carry one or both. This preserves useful
Move diagnostics without multiplying semantic states.

The selected precision order is “more precise is less than less precise.” For
initialization and for non-None present-path provenance:

```text
Uninitialized <= MaybeInitialized
Initialized   <= MaybeInitialized

Exact(V) <= Choice <= Unknown
Exact(W) <= Choice <= Unknown
```

Different `Exact` identities are incomparable. `None` is not independently
ordered below non-None provenance by production subsumption; it marks no
present path. `joinIdentityStates` treats it as neutral only inside the coupled
product, where `InitState` records whether absence is possible. The
least-upper-bound claim therefore applies to the constrained per-binding
product, not to a detached provenance lattice. In that product,
`MaybeInitialized + Unknown` is top. `Unknown` is an analysis abstraction,
never permission. Invalid program/unsupported feature is outside the carrier
and is not top.

## 8. Initialization algebra

Abbreviations: U = Uninitialized, I = Initialized, M = MaybeInitialized.

| `joinInit` | U | I | M |
|---|---:|---:|---:|
| U | U | M | M |
| I | M | I | M |
| M | M | M | M |

This is the least upper bound under the order above. A read, Move source,
mutation requiring a value, or result transfer requires I. U produces a
definite-use diagnostic; M produces a possible-use diagnostic. Merely
producing M at a join is not an error if the binding is never used.

Case laws:

- one branch initializes an enclosing U binding: U join I = M; later use is
  rejected, with no default/zero initialization;
- both normal branches initialize: I join I = I; later use is allowed subject
  to provenance/ownership requirements;
- a returning or diverging arm has no normal predecessor and therefore does
  not contribute U to the local continuation;
- lexical structural checks still visit unreachable syntax; reachability does
  not legalize duplicate declarations.

## 9. Move/live algebra

Move availability is not an independent enum parallel to initialization.
Under frozen assignment semantics, Moved means “the binding is currently
Uninitialized because its former current `ValueInstance` was transferred.”

| User-facing concept | Core fact | Diagnostic attachment |
|---|---|---|
| never initialized | U/None | NeverInitialized |
| live/available | I/non-None | empty |
| moved | U/None | MovedFrom |
| possibly moved | M/non-None | includes MovedFrom |
| possibly never initialized | M/non-None | includes NeverInitialized |
| possibly absent for either reason | M/non-None | both bits |

The permission join is therefore the initialization table. Cause bits join by
bounded set union on absent paths. `Live join Moved` is M and cannot be used as
definitely live. `Moved join Moved` remains U; differing moved witnesses affect
diagnostics, not permission. Reinitialization uses the canonical assignment
kernel and returns the binding to I.

For the projection restricted to bindings known to have once been initialized,
the exhaustive Move/live permission table is:

| join | Live | Moved | MaybeMoved |
|---|---:|---:|---:|
| Live | Live | MaybeMoved | MaybeMoved |
| Moved | MaybeMoved | Moved | MaybeMoved |
| MaybeMoved | MaybeMoved | MaybeMoved | MaybeMoved |

This is an explanatory projection: Moved maps to U/None with a moved cause and
MaybeMoved maps to M with that cause. It is not a second state authority. The
complete bounded cause-summary union is:

| union | empty | Never | Moved | Never+Moved |
|---|---:|---:|---:|---:|
| empty | empty | Never | Moved | Never+Moved |
| Never | Never | Never | Never+Moved | Never+Moved |
| Moved | Moved | Never+Moved | Moved | Never+Moved |
| Never+Moved | Never+Moved | Never+Moved | Never+Moved | Never+Moved |

Cause/witness accumulation must not drive permission solver stability. If it
is co-iterated, its two-bit height remains finite; preferably it is reduced
after permission convergence from stable predecessor summaries.

No field-partial Move, “partially moved” aggregate, or Rust-like place tree is
authorized. A future aggregate/place constitution would be a separate gate.

## 10. ValueInstance provenance

Recommended meaning:

| State | Meaning on present paths |
|---|---|
| None | no present path, hence no current value provenance |
| Exact(V) | every present predecessor carries the same semantic V |
| Choice | at least two statically distinguished possible current values, collapsed without retaining an ID set |
| Unknown | at least one present value is generative/opaque or provenance precision is otherwise unavailable |

Truth table (`E1` and `E2` are distinct exact IDs):

| `joinIdentity` | None | E1 | E2 | Choice | Unknown |
|---|---:|---:|---:|---:|---:|
| None | None | E1 | E2 | Choice | Unknown |
| E1 | E1 | E1 | Choice | Choice | Unknown |
| E2 | E2 | Choice | E2 | Choice | Unknown |
| Choice | Choice | Choice | Choice | Choice | Unknown |
| Unknown | Unknown | Unknown | Unknown | Unknown | Unknown |

`Choice` is not `OneOf` storage and does not promise that the compiler retained
the members. `Unknown` is strictly less precise. Copy at an abstract static
transfer produces I/Unknown because runtime Copy creates a fresh semantic
value but solver revisits may not allocate fresh semantic IDs. Move preserves
the source's Exact/Choice/Unknown provenance.

Three provenance candidates were attacked:

| Candidate | Soundness | Precision | Height | Cost/diagnostics | Verdict |
|---|---|---|---|---|---|
| unbounded `OneOf<ValueInstanceId>` | sound | high | unbounded in loops | high, unstable witness sets | reject v0 |
| Exact / collapsed Choice / Unknown | sound | sufficient for definite availability and same-value proof | at most Exact→Choice→Unknown | low, deterministic | RECOMMENDED; matches DUJ-0003 |
| assignment-site symbolic provenance graph | sound if carefully defined | higher | finite sites but cyclic summaries needed | medium/high; future CFG-friendly | future precision gate |

Example:

```duj
x = 1
if flag
    x = 2
else
    x = 3
end
use(x)
```

`BindingId(x)` is unchanged. The two new Copy values are distinct. Post-join
is I/Choice, not a new `ValueInstanceId`. With an abstract Copy transfer it may
be I/Unknown; both are safe, and neither asserts value equality.

The same source expression in both arms still creates distinct Copy values:

```duj
a = 1
x: Int64
if flag
    x = a
else
    x = a
end
```

Post-join x is I/Choice (or conservatively I/Unknown at an abstract transfer),
never Exact(a) and never a fake merged value.

## 11. Abstract flow join is not SSA phi

`BindingId x has predecessor-dependent current provenance` is a source
semantic fact. It does not allocate an SSA version, phi instruction, basic
block, machine value, CCIR entity, or LLVM PHI. Future CFG/SSA may consume the
fact and choose phi or another lowering. SSA cannot define the source law.

Join allocates no `ValueInstanceId`. Any future proposal that requires such an
allocation is a RED conflict until value authority explicitly authorizes it.

## 12. Environment and control-flow join

Let `Flow_J = NoNormalFlow | Reachable(Environment_J)`. For fixed join point J:

```text
NoNormalFlow join X = X
Reachable(E1) join Reachable(E2)
    = Reachable(pointwiseJoin(project_J(E1), project_J(E2)))
```

The pointwise join is over `BindingId` in deterministic lexical/declaration
order, not hash iteration order. It requires equal domains and fixed types.

`NoNormalFlow` is environment-level control bottom. It means no execution from
that predecessor reaches this local continuation. It is not a value, not
`MvmTypeKind`, not runtime Never, and not the Step-230 `Diverges` observation.
Proved divergence may cause a predecessor to yield `NoNormalFlow` while also
adding divergence to the abrupt summary.

There is no single generic analysis Top that turns unsupported or invalid work
into permission. Incomplete authority and diagnostics travel separately.

Malformed/error syntax follows the current producer strategy: lexical and
structural diagnostics still run where recovery supplies structure, but an
error subtree yields incomplete analysis and no invented normal state, Unit,
binding, value, or permission. Step 235 introduces no parser recovery model.

## 13. Normal versus abrupt flows

Conceptually every construct produces:

```text
ControlFlowEffect = {
    normal: NoNormalFlow | Reachable(Environment),
    abrupt: AbruptEffectSummary,
    structuralPresence: result-discipline/declaration facts,
    completeness: Complete | Incomplete
}
```

Abrupt summary categories and current status:

| Effect | Status | Destination | In normal join? |
|---|---|---|---:|
| explicit return | frozen | nearest callable/result authority | no |
| break | frozen unit loop transfer | resolved loop exit | no; yes in loop exit join |
| continue | frozen | resolved loop backedge | no; yes in head equation |
| proved panic/nonreturning call | frozen conceptual divergence | divergence summary | no |
| Diverges | frozen control observation | callable completion summary | no |
| structured `?` propagation | category frozen, error algebra deferred | propagation-capable callable | no |

Return paths stage their actual result before their path-local cleanup and are
aggregated by Step 230. They do not wait for, or receive, a fake joined return
value. Both-arm returns produce `NoNormalFlow` after the if while preserving two
explicit-return observations.

## 14. Branch laws

For a total if from environment `S`:

```text
then = AnalyzeArm(thenSyntax, S)
else = AnalyzeArm(elseSyntax, S)
post.normal = then.normal join else.normal
post.abrupt = union(then.abrupt, else.abrupt, condition.abrupt)
```

Both arms start from the same incoming snapshot. Analysis order cannot alter
semantic state.

For missing else:

```text
post.normal = then.normal join Reachable(S)
```

The implicit false path preserves incoming environment state. Its expression
value is Unit under Step 231; environment join and branch-result value join are
different operations.

A diverging/returning arm contributes `NoNormalFlow` locally and therefore is
the identity for the surviving normal state. If both arms are abrupt, post
normal is `NoNormalFlow`.

Value-producing if uses Step 231/230 result facts:

```duj
x = if flag
    1
else
    2
end
```

Branch expression value compatibility is checked first; the enclosing
assignment then performs one canonical assignment. This is not the same join
as merging mutable environments and must not share an untyped universal
`join()` API. The example is the Step-231 constitutional form; the current
parser cannot yet place `if` as an assignment RHS, and Step 235 does not change
that grammar.

## 15. Shadowing, scope exit, and unreachable syntax

```duj
x = 1
if flag
    x: Int64 = 2
else
    x = 3
end
```

Let outer x be B1 and child shadow be B2. Then predecessor facts for B1 are:

```text
then: incoming(B1)       // B2 is separate and exits
else: assigned(B1)
```

Only B1 is joined. B2 receives predecessor-local cleanup if it owns a resource,
then leaves visibility. Equal source spelling has no effect.

Unreachable statements are still visited by lexical/result structural passes.
They cannot update reachable normal state or revive `NoNormalFlow`:

```duj
return 1
x: Int64 = 2
x: Int64 = 3
```

The duplicate remains illegal, while neither declaration produces runtime
value/cleanup state.

## 16. Loop semantic equations

Step 235 freezes equations, not an engine. For outer-visible environment E and
body transfer B, define the loop-head sequence:

```text
H0 = E
H(n+1) = E join Back(B(Hn))
H* = least stable Hn
```

`Back` joins normal body fallthrough and every `continue` targeted at this
loop. It excludes `break`, return, structured propagation, and divergence.
Body-local bindings and the for binder are projected out before the backedge;
only outer-visible `BindingId` facts participate.

For while:

```text
post = ConditionFalseExit(H*) join join(all break states targeted here)
```

For for, normal iterator exhaustion replaces the condition-false exit. The
entry/zero-iteration path is always represented unless a separately frozen
authority proves at least one iteration; v0 assumes no such proof. Current
ELEMENT/ITERATION notation grants none.

Return inside a loop leaves the callable and enters result summary only.
Continue enters the backedge. Break enters loop exit. An unknown-termination
loop is not proved divergence. `while true` receives no automatic infinite-loop
authority merely from syntax.

### Loop attacks

```duj
x: Int64
while cond
    x = 1
end
use(x)
```

Zero iteration gives U; an iteration gives I; post is M and use is rejected.

```duj
v = make_vector()
while cond
    consume(v)
end
```

Given existing/future Consume authority, first body transfer makes the
backedge v moved. Head becomes `Live join Moved = MaybeInitialized`; analysis
of the next iteration rejects consume and may diagnose
LoopCarriedMovedValue. Examining only post-loop state would miss this error.

```duj
v = make_vector()
while cond
    consume(v)
    v = make_vector()
end
```

The backedge is definitely live. The loop is availability-legal; current value
provenance becomes Choice/Unknown. Zero iteration remains included at exit.

The core has finite height: a binding can strictly weaken at most three times
in the existing representative order. A fixed finite visible domain therefore
converges without widening. Provenance ID cardinality never grows because
multiple exact identities collapse to Choice and generative Copy becomes
Unknown.

## 17. Type, mutation, parameter, and call boundaries

Type is fixed by `BindingId`/type authority. Join requires equality and never
constructs a `ControlFlowUnionType`.

Binding reassignment `A = ...` differs from mutation (`A .= ...`, `A[i] = ...`,
or an authorized mutating call). Reassignment updates current value provenance;
mutation does not automatically create a `ValueInstance`. Unimplemented
mutation stays unavailable.

Parameter reassignment targets the callee-local parameter `BindingId`:

```duj
function f(x: VectorFloat64, flag: Bool)
    if flag
        x = make_vector()
    end
    use(x)
end
```

The current value may be the caller-retained borrowed value or a new local
owned value. Identity provenance becomes path-dependent. This is not caller
binding mutation. Ownership authority must join/retain its own disposition
attachment; if it cannot prove a uniform operation after the join, the
operation is conservatively unavailable. `Unknown` never grants Move or
cleanup authority.

Calls use existing parameter/effect authority. Complete consume/mutate effects
are unavailable today, so Step 235 specifies how such edges compose but does
not invent their catalog. Analysis remains intraprocedural; direct recursion
resolution does not trigger an interprocedural fixed point.

## 18. Correlation and v0 path-sensitivity decision

RECOMMENDED V0 is branch-sensitive but non-relational:

- analyze each structured predecessor separately;
- join independently per `BindingId` at continuation;
- retain no predicate, symbolic condition, or cross-binding relation;
- do not use SMT or predicate refinement.

Example:

```duj
a = make_vector()
b: VectorFloat64
if flag
    b = a
end
```

The true path has a moved and b initialized; the false path has a live and b
uninitialized. Post-join independently records a maybe moved and b maybe
initialized, losing “a is live iff b is absent.” This is sound.

A legal program that tests the same flag again may be rejected:

```duj
if flag
    use(b)
else
    use(a)
end
```

Predicate correlation could prove the uses safe, but v0 rejects them because
each input fact is maybe. This false positive is an explicit acceptable v0
limitation: the domain is finite, deterministic, explainable, and sufficient
for common definite-assignment code. A future predicate/relational gate may
refine it without changing lexical identity or core safety.

## 19. Cleanup and result interfaces

Decision: Step 235 does not own cleanup state. It supplies normal/abrupt edge
partition, current availability/provenance, scope-exit events, and predecessor
identity to cleanup authority. Cleanup retains obligation carrier/domain and
must lower path-conditionally where facts differ.

For two branches assigning owned vectors to enclosing x, post x is definitely
initialized with path-dependent provenance. Exactly the runtime path's value
is cleaned. Join must neither create one fake cleanup value nor schedule both
predecessor values for unconditional cleanup.

For Live/Moved join, cleanup cannot unconditionally destroy the moved-away
value. A later cleanup layer needs either predecessor-local cleanup actions or
a guarded obligation summary. The concrete representation is YELLOW, but the
semantic rule is frozen: exactly one active responsibility for the actual
owned value, never double cleanup, never cleanup after transfer.

Replacement of old x occurs within canonical assignment on each path; join
only reports x's post-assignment fact. Branch-local owned values are cleaned on
their own scope exits without merging their bindings.

Step 230 result authority remains separate. Each returning path derives and
stages its actual value before local cleanup, then emits its result observation.
Normal environment join never fabricates a merged return value. Normal tails
consume only a definitely available post-state value and then use existing
result transfer/lifetime authority.

Discard preserves environment effects:

```duj
x: Int64
discard
    x = 1
    9
end
use(x)
```

On normal completion x is initialized; only the block's outward value becomes
Unit. Abrupt effects escape. Discard does not roll back assignments or cleanup.

## 20. Diagnostics and finite witnesses

Join produces facts; operations diagnose requirements. M or path-dependent
provenance is not itself erroneous when unused. Candidate semantic categories
include PossiblyUninitializedUse, PossiblyMovedUse, and
LoopCarriedMovedValue; final spelling is not frozen.

Diagnostics remain separated:

| Kind | Owner |
|---|---|
| lexical duplicate/unknown/capture | lexical authority |
| possibly uninitialized/moved use | control-flow + assignment cause |
| invalid Move/borrow/consume | ownership/assignment |
| cleanup discharge/rehome failure | cleanup |
| result conflict/staging/lifetime | Step 230 result |
| unavailable feature | owning semantic gate |

Finite witness strategies:

1. bounded representatives: retain at most one present and one absent/move
   source span plus the join span; good messages, fixed memory;
2. abstract reason tags: retain `NeverInitialized`, `MovedFrom`, `LoopBackedge`,
   `BranchJoin`; cheapest and deterministic but less precise;
3. predecessor IDs delegated to a future CFG: semantic state stores no paths,
   diagnostics query edge provenance later; highest integration cost.

Recommended v0 combines (1) with (2), selected deterministically by earliest
source order and reason priority. Witness choice may be source-order dependent;
the semantic state and verdict may not be. All witness collections are bounded.

## 21. Determinism requirements

- Binding and environment order comes from lexical declaration/source order.
- Join state is idempotent, commutative, and associative; then/else processing
  order cannot change it.
- Hash/map iteration order cannot affect IDs, state signatures, diagnostics
  categories, fixed-point outcome, or certificates.
- Exact-ID disagreement collapses deterministically to Choice; it is not stored
  in container iteration order.
- Diagnostic representative selection uses an explicit stable rule.

## 22. Algebraic law audit

For valid same-binding, same-type facts, `join` is a least upper bound under
the stated precision order:

```text
a join a = a
a join b = b join a
(a join b) join c = a join (b join c)
a <= a join b
b <= a join b
if a <= u and b <= u, then a join b <= u
```

At flow level:

```text
NoNormalFlow join a = a
```

Transfers are required to be monotone over states where their preconditions
hold. A required read of U/M produces a diagnostic outcome, not abstract Top.
Copy maps its destination to I/Unknown; Move maps the source to U/None and the
destination to I with the source provenance. These mappings are monotone over
the legal definite-source subdomain. Assignment to a maybe-occupied destination
also emits a conditional-overwrite fact to cleanup authority; ignoring it
would be unsound cleanup, not a reason to weaken permission.

## 23. Finite-model sanity certificate

A temporary, untracked Python enumeration modeled two distinct exact IDs and
the same join/subsumption rules as production. It was not added to the tree.
Results:

```text
valid representative composite states = 9
pair checks                          = 81
triple checks                        = 729
idempotence                          = 9 / 9
commutativity                        = 81 / 81
associativity                        = 729 / 729
upper-bound property                 = 81 / 81
least-upper-bound property           = 81 / 81
representative maximum strict weakenings = 3
flow-bottom identity                 = 10 / 10
```

Tiny loop observations:

```text
move-only            head = MaybeInitialized, stable on second observation
move-then-reinitialize head = Initialized, stable immediately
body initializes U   head = MaybeInitialized, stable on second observation
```

This is an exhaustive finite-domain sanity certificate, not a mechanized proof.
Production already has constexpr law certificates over eight representative
states and fixed-point tests; this independent nine-state enumeration included
both distinct Maybe/Exact representatives.

## 24. Adversarial program matrix

Abbreviations: `Bx` is the enclosing binding; `Tx/Ex` are sibling-local
bindings; U/I/M are initialization facts; E(v)/C/X are Exact/Choice/Unknown;
`BOT` is NoNormalFlow. Each row assumes ordinary frozen type/assignment
authority and lists only normal join facts; abrupt evidence is stated where
present.

| # | Source (raw `.duj` fragment) | Lexical IDs | Predecessors and join | Post-state / verdict | Authority |
|---:|---|---|---|---|---|
| 1 | `x: Int64; if f; x=1; else; x=2; end; use(x)` | one Bx | I/E1 join I/E2 | I/C; legal use | Steps 233, DUJ-0003 |
| 2 | `x: Int64; if f; x=1; end; use(x)` | Bx | I/E1 join U/None | M/E1; possible-uninitialized use | Blueprint, Step 233 |
| 3 | same missing else, no later use | Bx | I/E1 join incoming U | M/E1; legal fact, no eager error | use-site diagnostic law |
| 4 | `x: Int64; if f; return 1; else; x=2; end; use(x)` | Bx | BOT(return) join I/E2 | I/E2; legal; return summarized | Steps 230–231 |
| 5 | replace return with `panic()` nonreturning | Bx | BOT(diverge) join I/E2 | I/E2; legal; divergence summary | Step 231 |
| 6 | both arms `return` | Bx if declared | BOT join BOT | BOT; following statement unreachable; two exits | Steps 230–231 |
| 7 | `x=0; if f; x=1; else; x=2; end` | one Bx | I/E1 join I/E2 | I/C; same binding | Step 233 |
| 8 | each arm first-binds `x` | Tx, Ex | output domain excludes both | no post x; UnknownIdentifier on use | Step 233 |
| 9 | outer `x=1`; then `x:Int64=2`; else `x=3` | Bx, Tx | incoming Bx join changed Bx | I/C or X for Bx; Tx excluded | Step 233 shadow law |
| 10 | both arms `x=a`, Copy Int64 | Bx, Ba | fresh Ex1, Ex2 | x I/C or X; a unchanged | Copy authority |
| 11 | `v=make_vector(); if f; x=v; end; use(v)` | Bv, branch/local or enclosing Bx | v U(moved) join v I | v M; possible-moved use | Move + Step 233 |
| 12 | both arms move same live `v` into enclosing destinations | Bv | each v U/Moved | v U with moved cause; destination rules per IDs | Move authority |
| 13 | one arm moves then reinitializes v; other unchanged | Bv | I/Enew join I/Eold | I/C; legal availability | reinitialization |
| 14 | conditional `b=a` vector | Ba, Bb | (a U,b I) join (a I,b U) | both M; correlation lost | v0 non-relational decision |
| 15 | nested two-level if initializes enclosing x on all normal leaves | Bx | four I leaves | I; provenance C/X | associativity |
| 16 | three-level nested branch with eight leaves | Bx | fold eight I leaves | I; independent of fold order | associativity/determinism |
| 17 | `x:Int64; while c; x=1; end; use(x)` | Bx | zero U plus body I | M; rejected use | zero-iteration law |
| 18 | `x=1; while c; x=2; end; use(x)` | Bx | entry I plus loop values | I/C or X; legal use | loop head/exit |
| 19 | while only initializes U | Bx | U join I | M; no definite assignment | loop law |
| 20 | vector consumed inside while | Bv | entry I, backedge U | head M; loop-carried moved diagnostic | backedge law |
| 21 | consume then reinitialize inside while | Bv | entry I, backedge I | head I/C or X; legal availability | backedge law |
| 22 | branch assigns x then `break` | Bx | zero/condition exit plus break I | usually M unless entry I; break enters exit | control target |
| 23 | assign/move then `continue` | outer IDs | continue state enters Back | checked at next head, not post directly | control target |
| 24 | `return` inside loop | outer IDs | return excluded from head/post | function exit only; staged per path | Steps 230–231 |
| 25 | discard block assigns enclosing x | Bx; block locals separate | normal block state retained | x changed; outward value Unit | discard law |
| 26 | `return 1; x=2` | Bx structural if declared | second transfer starts BOT | no normal state resurrection | reachability |
| 27 | `return 1; x:T=1; x:T=2` | two declaration attempts | flow BOT | duplicate still diagnosed | Step 233 structural law |
| 28 | parameter x conditionally rebound | parameter Bx | old exact/borrowed vs new owned | I/C; callee-local; ownership attachment may be nonuniform | Step 233 + ownership |
| 29 | quantity `\\psi:Int64` one-arm init | normal Bpsi | U join I | M; same diagnostic as x | Step 234 neutrality |
| 30 | direct recursive call | callable symbol, parameter IDs | no interprocedural state join | lexical recursion valid; call execution/effects separate | Step 233 boundary |
| 31 | nested callable modifies/reads outer | fresh frame; capture candidate | no environment merge | CaptureSemanticsUnavailable | Steps 231, 233 |
| 32 | outer x plus `for x in xs` | outer Bx, binder Bi | Bi removed from outer domain | outer Bx preserved/modified only by explicit outer target | Step 233 loop scope |
| 33 | branch explicit `x:T=...` shadows outer x | Bx, Tx | Bx incoming on that arm | Tx never merged; local cleanup per arm | Step 233 |
| 34 | `x=1; if f; x:Int64=x; end` | outer Bx, child Tx | initializer reads Bx before Tx declaration | Bx unchanged; Tx local | Step 233 sequential introduction |
| 35 | owned x replaced in both arms | Bx | each arm retires its old current value then installs new | post I/C; join performs no old cleanup | assignment + cleanup |
| 36 | both branches create local owned a/b | Ba/Bb siblings | each cleans on own scope exit | no output bindings; exactly path-local cleanup | scope/cleanup |
| 37 | `if f; return owned1; else; return owned2; end` | per-path values | BOT/BOT normal | each staged before cleanup; no merged return ID | Step 230 |
| 38 | value-producing if with one returning arm | assignment Bx outside | only producing arm supplies RHS | one normal value; abrupt exit separate | Steps 230–231 |
| 39 | loop binder shadows quantity `\\Sigma` | outer and binder IDs | binder excluded at exit | outer identity/state preserved | Steps 233–234 |
| 40 | `\\pi`/`\\hbar` ordinary branch assignment | normal BindingIds | same U/I/C/X rules | no builtin/readonly exception | Step 234 |

## 25. Quantity-symbol neutrality regression matrix

| Ordinary law | Quantity equivalents | Result |
|---|---|---|
| one-arm initialization | `x`, `\\psi`, `\\Sigma`, `\\pi`, `\\hbar` typed then conditionally assigned | all become M and reject definite use |
| both-arm initialization | same five names | all become I; provenance C/X |
| one-arm Move | `x` and `\\psi: VectorFloat64` | both become possibly moved |
| while zero iterations | all five legal names | entry is included identically |
| explicit child shadow | `x:T` and `\\Sigma:T` in an arm | fresh child `BindingId`, excluded after arm |
| branch-local first binding | ordinary and quantity spelling | no escape or spelling merge |
| cleanup-sensitive replacement | ordinary x and quantity `\\psi` | canonical assignment per path, same cleanup interface |

Quantity syntax changes only `LexicalNameKey -> BindingId` resolution. No
`QuantityBindingId`, mathematical flow state, or special physical semantics
exists. `\\psi_[0]` and `\\psi_(0)` remain execution-unavailable and do not
enter this matrix as bindings. Left divide numerical semantics is unrelated.

## 26. Alternative domain comparison

| Strategy | Soundness | Expressiveness | Finite height/convergence | Complexity | Diagnostics | CFG compatibility | Verdict |
|---|---|---|---|---|---|---|---|
| A. flat mega-enum (`Uninitialized`, `Moved`, `MaybeMoved`, ...) | possible but fragile | poor cross-product scaling | finite only while cases stay closed | rapidly grows; invalid combinations hidden | superficially direct | awkward | reject |
| B. constrained product: Init × provenance, bounded causes, authority attachments | sound | sufficient v0 | finite strict height; no widening | low/moderate | clear reason sidecars | direct | RECOMMENDED |
| C. relational/predicate state over bindings | sound if implemented fully | highest | requires finite predicate abstraction/widening discipline | very high | precise but complex | possible | defer |

Strategy B deliberately loses cross-binding and predicate correlation. It
retains exact identity only when all present paths agree, which is the useful
proof for Move/lifetime; otherwise it degrades finitely.

## 27. Adversarial attempt to break the recommended model

| Attack | Result | Reason |
|---:|---|---|
| 1. equal-spelling branch locals merge | PASS | output domain is `Visible(J)` by BindingId |
| 2. one return arm pollutes initialization | PASS | BOT is join identity; return summary separate |
| 3. both abrupt arms invent a post environment | PASS | BOT join BOT = BOT |
| 4. same Copy expression preserves identity | PASS | Copy creates distinct/opaque value; C/X |
| 5. Move on one arm remains usable | PASS | I join U = M; definite read rejected |
| 6. moved and never-initialized reasons collide | PASS | same permission state, bounded two-bit cause summary |
| 7. cross-binding correlation proves safety | YELLOW | intentionally lost; documented false-positive rejection |
| 8. nested arm processing order changes state | PASS | commutative/associative LUB; snapshots share input |
| 9. branch-local owned value leaks cleanup | PASS | scope-exit cleanup precedes lexical projection |
| 10. joined owned values double-clean | PASS | cleanup is path authority; no joined semantic value/obligation |
| 11. loop stores unbounded ValueInstance set | PASS | disagreement collapses C; generative Copy becomes X |
| 12. second loop iteration uses moved v | PASS | backedge participates in head before body reanalysis |
| 13. consume then reinitialize is falsely rejected | PASS at semantic law | backedge definitely live; implementation requires consume effect authority |
| 14. `while true` becomes divergence by syntax | PASS | proof required; unknown termination is not divergence |
| 15. unreachable assignment revives flow | PASS | transfer from BOT remains BOT; structural traversal separate |
| 16. unreachable duplicate disappears | PASS | lexical pass ignores flow reachability |
| 17. quantity name gets special join | PASS | resolved ordinary BindingId-keyed domain |
| 18. `\\pi` becomes constant | PASS | Step 234 forbids inferred builtin meaning |
| 19. Choice is treated as SSA phi | PASS | explicit firewall; no SSA/value allocation |
| 20. Unknown authorizes ownership | PASS | unknown != permission; owning authority must prove operation |
| 21. parameter rebind mutates caller | PASS | parameter BindingId is callee-local; origin attachment changes |
| 22. Maybe destination overwrite loses cleanup | YELLOW | core flags maybe occupancy; cleanup lowering must implement guard/edge split |
| 23. break state enters backedge | PASS | target-classified abrupt summaries separate Back and Exit |
| 24. continue state enters loop exit | PASS | continue is Back only |
| 25. structured propagation guessed as return | PASS | category routed separately; payload algebra deferred |

No RED attack survived. YELLOW items are precision/lowering choices behind
frozen conservative interfaces, not semantic contradictions.

## 28. Candidate production architecture (no code in this step)

Candidate A extends `SourceResultProducer` directly. It reuses the current
visitor and result effects, but its mutable `Frame` couples exact values,
cleanup, lifetime, result adaptation, lexical state, and temporary carriers.
Adding branch snapshots and loops there risks a God State and duplicated
`DataflowState` rules. Testing initialization independently is difficult.

Candidate B adds an independent `SourceControlFlowAnalysis` producer after
lexical resolution. It consumes resolved syntax, fixed `BindingId` domains,
type facts, and canonical abstract transfer queries; produces normal entry/exit
facts, targeted abrupt summaries, bounded reasons, and completeness. Existing
`SourceResultProducer` consumes those facts for result evidence and existing
ownership/staging. It can reuse the canonical `DataflowState` algebra without
making MLIR/CFG authority. This is RECOMMENDED.

Candidate C waits for semantic MIR and performs analysis only there. It may be
useful later, but would make source legality depend on a lowering that must
already know scope, abrupt, and result semantics. It is rejected as the first
authority.

Recommended pipeline:

```text
SourceSyntax
    -> SourceLexicalResolution
    -> BindingId-keyed initial semantic facts
    -> SourceControlFlowAnalysis
         normal flow + targeted abrupt summaries
         finite Init/Identity join
         bounded diagnostic reasons
    -> SourceResultProducer / Step-230 adapter
    -> future semantic CFG lowering
```

The first production migration should remove
`AssignmentControlFlowUnsupported` only after equivalent branch and loop
certificates pass. It must not implement CFG, SSA, or phi as a prerequisite to
source rules.

## 29. Future implementation test plan

Required suites:

- exhaustive atomic join tables and all triples, including distinct exact IDs;
- generated same-domain environments in permuted storage order;
- 2–4-level branches with every normal/return/diverge leaf class;
- missing-else incoming-state certificates;
- implicit/explicit/shadow/sibling binding patterns;
- Copy, Move, overwrite, self-assignment, reinitialization, and parameter
  rebind through canonical transfer adapters;
- while/for zero path, backedge, break, continue, return, and nested loops;
- loop-carried moved/reinitialized diagnostics;
- child cleanup and result staging path certificates;
- all 41 quantity symbols under branch/loop/state patterns;
- deterministic signatures over repeated runs and randomized map insertion;
- diagnostic category/witness stability and regression baselines.

A finite generator should cross at least:

```text
entry init:        U / I
transfer:          unchanged / Copy assign / Move out / reinitialize
branch outcome:    normal / return / diverge
else form:         present / implicit
nesting depth:     1 / 2 / 3 / 4
scope shape:       outer target / first local / explicit shadow
name class:        ordinary / quantity
loop edge:         fallthrough / continue / break / return
```

Even a constrained pairwise generator exceeds 600 deterministic branch cases;
the 729 composite join triples, at least 300 loop transfer cases, 384 existing
lexical scope certificates, and quantity cross-product provide a comfortably
thousand-scale gate. Expected invariants are branch-order independence,
same-ID domain, no local escape, no fake value identity, bounded convergence,
unknown-not-permission, and sequential-program conservation.

## 30. Conservativity statement

For source with no branch, loop, or abrupt split, `Reachable(E)` passes through
the same ordered transfers as the current `SourceResultProducer`. Every
assignment delegates to canonical `SemanticState`/abstract transfer authority;
no join occurs; exact current values and existing uninitialized causes remain
unchanged. Therefore the new model is a conservative extension of current
sequential behavior, not a replacement.

## 31. Deferred issues

- relational/predicate-sensitive refinement and recovery of correlated legal
  programs;
- richer assignment-site provenance and CFG predecessor witness queries;
- exact cleanup guard/lowering representation for maybe-owned current values;
- complete consuming/mutating call effects and general parameter categories;
- iterator protocol and for-loop element ownership beyond current authority;
- concrete `ControlTargetId` representation and labeled/future targets;
- structured propagation payload/error algebra;
- capture ownership/storage and nested callable execution;
- Match/pattern flow, partial places/moves, aggregates, union types;
- stronger termination proofs and syntactic infinite-loop recognition;
- interprocedural recursion/effect fixed points;
- ELEMENT/ITERATION execution, left-divide numerics, representation and physics
  research lines.

None may weaken definite initialization, moved-use rejection, lexical identity,
normal/abrupt separation, or no-new-value-on-join.

## 32. RED / YELLOW / GREEN findings

GREEN:

- BindingId-only environment domain and branch-local non-merge;
- constrained Init/Identity product and truth tables;
- more-precise-to-less-precise order and LUB join;
- NoNormalFlow environment bottom;
- normal predecessor filtering and separate abrupt summary;
- missing-else incoming-state law;
- finite Choice/Unknown provenance with no join allocation;
- finite-height loop-head/backedge/exit equations without widening;
- branch-sensitive non-relational v0 and documented false positives;
- cleanup interface option B and per-exit result staging;
- quantity-symbol neutrality and sequential conservativity;
- independent source control-flow producer recommendation.

YELLOW:

- standalone DUJ-0001/DUJ-0003/EBNF/Step-230 documents are absent from the
  tracked checkout, although their implemented/frozen facts are consistent;
- exact C++ names and records for abrupt targets, witnesses, and cleanup guards;
- general call consume/mutate and iterator authority needed to exercise every
  loop example in production;
- future rename/precision distinction between Identity Choice and Unknown;
- predicate-sensitive acceptance and stronger divergence proof.

RED:

- none.

## 33. Gate verdict

All required semantic joins close over the constrained finite domain; Move and
initialization remain compatible with canonical assignment; abrupt paths do
not pollute normal continuation; branch locals cannot merge; loop provenance
cannot grow without bound; cleanup/result authority boundaries remain intact;
the finite model passed all enumerated laws; and no frozen Step 230–234
contradiction was found.

This GO authorizes a later, separately scoped production implementation
mission. It authorizes no implementation in Step 235 and does not begin Step
236.

```text
Step 235 Research:
PASS / GO
```

`STEP_235_CONTROL_FLOW_ABSTRACT_STATE_JOIN_ALGEBRA_GO`

## 34. Exit validation

After the document was complete, all four required baselines passed again with
the same semantic counts and markers as entry: quantity assertions 4068,
lexical assertions 1114 and certificates 64, syntax cases 12, source-result
assertions 296 and branch certificates 25, and the semantics aggregate marker
`RESULT_PROJECTION_INTEGRATION_PASS`. Timing-only quantity performance fields
varied normally. No production source, test, CMake, runtime, CCIR, backend, or
policy file changed.
