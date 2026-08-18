# DualJ Struct v0 Closure S4-R — Nominal Parameters + Call-Argument Integration

Status: RESEARCH ONLY. No production code and no test was changed by this
document. The reviewer decides the S4 implementation gate from this report.

```text
Struct v0 Closure S1: PASS / FROZEN
Struct v0 Closure S2: PASS / FROZEN
Struct v0 Closure S3: PASS / FROZEN  (incl. S3-R1 instantiation law)
Struct v0 Closure S4-R: RESEARCH COMPLETE — IMPLEMENTATION PLAN READY
```

## 0. Frozen context preserved

- `.duj` is semantic authority.
- Binding != ValueInstance != StorageObject != View.
- Copy(existing value) / Move(existing value) / Instantiate(callable result)
  remain three distinct operations (S3-R1).
- S3 caller result instantiation (fresh caller V per call site for Owned +
  SemanticallyIndependent) is untouched.
- Ordinary parameter passing is NOT ordinary assignment (Step-236 §11:
  assignment-like alternative A is REJECTED; parameter-rebind theorem;
  Bp[i] != Bc).

## 1. Verdict summary

The existing generic callable machinery is type-agnostic on every
parameter/call-argument axis except four source-layer sites that query
builtin-only semantics or resolve builtin-only type spellings. Nominal
parameter support is therefore ONE type-resolution route + ONE
TypeSemantics threading + the existing generic parameter-passing law —
no Struct-specific parameter engine, no parameter-as-assignment
shortcut, no concrete callee execution. Both the nominal Copy lane
(`norm_like(p: Position)`) and the nominal Move lane
(`consume(s: State)` / `consume(q)`) are supportable through the
same generic path; the S4 implementation gate (§22) PASSES.

## 2. Audit: current type resolution

The spelling -> SemanticType step has THREE builtin-only resolvers,
plus the nominal-capable one inside nominal formation:

| site | file:line | used for |
|---|---|---|
| `resolveSemanticType` | lib/DualJ/Source/SourceResultProducer.cpp:401 | parameter annotation (:1079 result, :1099 parameter), typed variable annotation (:3237) |
| `resolveSourceSemanticType` (thin delegate) | lib/DualJ/Source/SourceResultProducer.cpp:3980 | contract formation `seedDeclarationEvidence` (SourceCallableContractFormation.cpp:267,284) |
| `resolveType` (flow) | lib/DualJ/Source/SourceControlFlowAnalysis.cpp:118 | flow function entry (parameter bindings, :285) — silently skips the binding on failure, no diagnostic |
| field spelling (nominal-capable precedent) | lib/DualJ/Source/SourceProgramTypeContext.cpp:199-208 | nominal formation: builtin table OR `findNominalType` |

Layer ownership: `SourceProgramTypeContext` is the production owner of
ONE `TypeUniverse` + the nominal namespace + `typeSemantics()`
(include/DualJ/Source/SourceProgramTypeContext.h:76-147). The pipeline
creates it once (`analyzeDualJSourceProgram`,
SourceCallableContractFormation.cpp:1086-1087) and hands the SAME
pointer to contract formation, flow analysis, and result analysis.
Every call site of the three builtin-only resolvers already has the
context in scope (ContractFormer::typeContext_, FunctionAnalyzer::
typeContext_, Analyzer::typeContext_).

Everything downstream of the spelling step is ALREADY nominal-capable,
verified in code:

- `FunctionParameterSemantic.type` is `SemanticType`
  (FunctionSemantics.h:60-68) — nominal-ready;
  `isFunctionParameterSemanticWellFormed` accepts nominals
  (FunctionSemantics.h:209-229).
- `CanonicalCallableContract.parameterTypes()/resultType()` are
  `FunctionResultValueType` over `SemanticType` — nominal-ready;
  well-formedness has no builtin gate (CanonicalCallableContract.h:103-135).
- Contract assembly copies signature parameter types verbatim
  (SourceCallableContractFormation.cpp:788-791, 884-885).
- Callable lookup compares exact `FunctionResultValueType` equality
  (`resolveCanonicalDeclaration` SourceResultProducer.cpp:44-58,
  `resolveFormed` SourceCallableContractFormation.cpp:300-317).
- Invocation type check compares exact equality
  (CallableInvocation.cpp:50).
- `checkFunctionResultExpectation` is equality-based, nominal-safe
  (FunctionResultTypeChecking.h).

Therefore "explicit -> Position can now be enabled generically": YES —
the expectation path (prepareFrame :1078-1088, seedDeclarationEvidence
:283-294), the body-vs-expectation check, contract conformance
(:1007 resultType equality), and S3 caller instantiation all compose
once the spelling resolves. The ONLY blocker is the builtin-only
spelling table. No Struct-return-annotation special case is needed;
inferred and explicit nominal returns form identical result semantics.

### ONE authoritative type-resolution route (recommended)

Add ONE shared spelling resolver owned by the source layer next to the
type context — builtin spelling table OR `findNominalType(spelling)`
requiring the descriptor to be `Finalized` (unfinalized/foreign
nominals grant no permission, mirroring `findField`'s finalized rule
and formation's own field resolution). Route all three builtin-only
sites through it. Do NOT add a second nominal resolver anywhere.

## 3. Audit: parameter semantics end-to-end

Traced for builtin parameters (the frozen authority nominal parameters
must reuse):

1. declaration: `prepareFrame` resolves the annotation, classifies
   entry disposition from the declared contract — Consume iff
   `boundaryOwnership == OwnershipTransferred`, else Borrow
   (SourceResultProducer.cpp:1090-1133). Entry dispositions are
   declaration semantics, never inferred from the body (Step-236 §16:
   never from assignment mode/type/name/body).
2. contract: `seedDeclarationEvidence` (Borrow for every ordinary
   parameter; Consume only via the explicit declared contract) ->
   `FunctionSignatureSemantic` -> `assembleTypedContract` parameter
   types + `ParameterContract{boundaryOwnership, retainedAccess,
   shape, storage}` (SourceCallableContractFormation.cpp:253-298,
   781-864).
3. callee-side parameter model: `registerParameter` mints a fresh
   parameterRoot ValueRecord per parameter (SourceResultProducer.cpp:
   845-879) — the callee-world parameter identity; Consume installs the
   body-owned cleanup obligation (intrinsicTypeSemantics, builtin-only —
   site 5 below); the Borrow adapter classifies scalar set as
   Copy-readable and everything else caller-retained (site 6 below).
   Flow entry mirrors it: Consume -> Owned, else Borrowed
   (SourceControlFlowAnalysis.cpp:275-299).
4. invocation: `applyCanonicalCallSite` (CallableInvocation.cpp) —
   validate arity/types/capability/alias transfer set, then commit the
   Consume transition atomically (Phase B). The ONLY type-semantics
   dependency is the Consume cleanup gate at :91-108 (site 4 below).
5. caller post-state: evaluator (SourceResultProducer.cpp:3790-3825)
   and flow (SourceControlFlowAnalysis.cpp:1038-1060) apply
   `postCallerState` (moved-from, capabilityValidity), deactivate the
   transferred external cleanup obligation exactly once, and discharge
   non-consumed temporary obligations.

The exact existing authority for parameter passing is
`applyCanonicalCallSite` + the caller-side commit loops — the
Step-236 frozen transition. It is type-agnostic except site 4.

## 4. Parameter passing != assignment — proof

- Step-236 §11-12 (frozen constitution): alternative A
  "apply the type's assignment Copy/Move to every argument" is REJECTED;
  ordinary parameters establish call-bounded relations to the existing
  V; "call-boundary observation is not itself Copy".
- `transferDataflowAssignment` (DataflowTransfer.h) mutates a
  DataflowEnvironment: destination identity = source identity (Move) or
  fresh (Copy), source moved-from, per S2-R1 parameterized by
  TypeSemantics. Using it for `parameter = argument` would: (a) mark
  the CALLER binding moved-from for every Move-semantic argument
  (ordinary reads would destroy q), (b) mint/transfer identities at the
  boundary (violating Bp[i] != Bc and the no-fresh-instance-at-boundary
  rule), (c) conflate caller/callee binding layers, (d) perform no
  alias/lifetime/transfer-set validation and no retention handling.
  The constitution records exactly this rejection.
- The existing generic parameter-passing operation IS
  `applyCanonicalCallSite` (snapshot -> validate -> atomic commit),
  consumed by both flow and evaluator. No new generic prerequisite is
  missing: it needs only authoritative TypeSemantics at one gate
  (S2-R1's frozen pattern: caller supplies semantics, kernel stays
  generic).

No `StructParameterTransfer`, `NominalArgumentAssignment`, or
`StructCallArgumentEngine` is created.

## 5. Nominal TypeSemantics audit

Production sites that ask `intrinsicTypeSemantics` (or equivalent
builtin-only semantics) on the parameter/call-argument path:

| # | site | role | S4 action |
|---|---|---|---|
| 1 | CallableInvocation.cpp:91-108 | Consume cleanup gate — nominal fails closed "Consume requires known type cleanup semantics" | supply authoritative TypeSemantics into `applyCanonicalCallSite` (S2-R1 pattern: per-argument optional<TypeSemantics> or resolver parameter); kernel unchanged otherwise |
| 2 | SourceResultProducer.cpp:856-868 | `registerParameter` Consume obligation | use `authoritativeTypeSemantics` (already exists, :734-742) |
| 3 | SourceResultProducer.cpp:870-879 | Borrow value-category adapter (scalar whitelist) | replace with the general value-category rule (§6/§7) via `authoritativeTypeSemantics` |
| 4 | SourceControlFlowAnalysis.cpp:16-38 | cleanup-guard classification (nominal cleanup bindings get no guard) | context-aware query |
| 5 | SourceControlFlowAnalysis.cpp:1663-1672 | flow environment well-formedness — nominal bindings are INVALID -> joins unavailable | context-aware query |
| 6 | SourceResultProducer.cpp:1015-1023 | abstract-binding snapshot cleanup fallback (snapshot fidelity only) | context-aware query (optional, non-gating) |
| frozen, DO NOT TOUCH | SemanticState.h kernels; DataflowTransfer.h:126-141 legacy overload; OwnedFunctionResultStaging.h (Step-230 kernels) | builtin-only by design; nominal lanes already route around them (S2-R1 parameterized core; S3 nominal staging adapter at SourceResultProducer.cpp:2392-2503) | none |

The SAME program type context used by formation/flow/S3
(`SourceProgramTypeContext::typeSemantics`, delegated to the
TypeUniverse) is the single authority for builtin + finalized nominal
TypeSemantics. No nominal Copy/Move rules are duplicated: assignmentMode
and requiresCleanup are derived once at finalization and queried
everywhere.

## 6. Copy nominal argument — caller law

`function f(p: Position) ... f(a)` with a = Position(x=..., y=...):

- Contract: `CallerRetains` + retainedAccess `Read` (the frozen
  Borrow declaration semantics — body evidence may only narrow to Read).
- `applyCanonicalCallSite`: exact type identity check; capability
  validity check; NO Consume entry -> `postCallerState` unchanged for
  a; no MoveOut required; no alias expiration; no cleanup transfer.
- Caller aggregate graph: untouched (the argument lane performs no
  aggregate traversal at all — the application records only identity
  facts).
- Argument must be readable/current: enforced before the boundary by
  the ordinary identifier/field-read authorities (classifyBindingUse,
  flow init gate, capabilityValidity) — already generic.
- No concrete callee ValueInstance is required at the call site (Model
  B confirmed: contract + caller facts only).
- Caller source remains valid; `a` stays Initialized/Owned with its
  cleanup carrier.

Answer to the §6 question: the CALLER summary needs only "Copy
parameter consumes a readable value semantically" (CallerRetains+Read).
INDEPENDENTLY, callee-side function analysis forms an abstract
parameter identity in its own frame — `registerParameter`'s
parameterRoot V (existing generic mechanism for every builtin
parameter). For nominal types that witness must be schema-shaped
(parent + child ValueRecords + AggregateValueRecords + parent-anchored
child obligations) so the concrete evaluator's body field reads
(analyzeFieldAccess :1504-1564 requires the real graph) and result
staging run — the generic extension of the existing parameter identity
mint via the S3 instantiation primitive parameterized with
parameterRoot provenance and the parameter binding as carrier. It is
analysis-witness data only: contract formation drops identity/graph
exactly as it drops builtin witnesses. Caller and callee worlds stay
separate.

Value-category model (replaces the frozen narrow adapter, whose comment
explicitly reserves this replacement): Borrow + Copy-and-cleanup-free
-> owned readable witness (scalar-equivalent: borrowedParameter unset,
body may Copy freely, tail = Owned+Independent Copy per the scalar
precedent); Borrow + Move-or-cleanup -> caller-retained
(VectorFloat64-equivalent: borrowedParameter set, Read only, rebinds
and Move-out fail closed through the obligation-less frozen kernels —
S2-R1 law). Flow entry keeps Consume->Owned / Borrow->Borrowed
unchanged.

## 7. Move nominal argument — caller law

`consume(q)` for q = State(...) (Move-category nominal), Consume
contract (`OwnershipTransferred` — the explicit frozen contract
category; Step-236 §16: never inferred, spelling unfrozen; S4 invents
no surface syntax and uses the same declared-contract mechanism as
builtin Consume tests):

- q must be current/Initialized and readable: identifier-read authority
  (anti-stale fusion, classifyBindingUse, flow init) — generic.
- MoveOut authority: argument ownership must be `Owned` with a
  definite value/root (CallableInvocation.cpp:84-90, 113-120) — the
  generic owned-current law; for cleanup-requiring types (every Move
  nominal today: a Move field implies VectorFloat64 => requiresCleanup)
  the unique active cleanup responsibility under q's carrier is
  required (:96-107) — the one gate S4 unblocks via authoritative
  semantics.
- Consumed: q becomes Uninitialized/MovedFrom with lastMovedValue;
  capabilityValidity expiration for aliasing borrows; all committed in
  the frozen atomic Phase B after the FULL transfer-set validation
  (alias-consume conflicts included).
- Aggregate graph: untouched at the call site — ownership/cleanup
  leaves q's carrier via the caller's external obligation deactivation
  (evaluator :3805-3812); historical records and parent-anchored child
  obligations stay registry-live (S2 READ-WHOLEMOVE-01 law: history is
  never deleted to represent moved-from).
- No Copy of the Move aggregate occurs anywhere in the argument lane.

This is the existing builtin Move parameter behavior verbatim; the only
nominal difference is the TypeSemantics source at gate #1/#2/#3.

## 8. Cleanup and carrier law

For a cleanup-requiring Move nominal argument, the caller-side summary
is EFFECT-ONLY, verified in code:

- `CallOwnershipTransfer{parameter, value = caller V, sourceBinding =
  caller's own binding or synthetic temporary carrier,
  sourceWasTemporary, cleanupResponsibilityTransferred}` — no callee
  BindingId is fabricated anywhere in `CallSiteApplication`.
- The caller deactivates its active external CleanupObligation for V
  exactly once (evaluator :3805-3812; flow emits TransferCurrent).
- Parent-anchored child obligations remain historical caller records,
  actionable only through a parent external carrier — the callee's own
  responsibility is its own analysis-world witness structure. The two
  registries never share a carrier, so exactly-once holds across the
  boundary (same separation S3-R1 §11 froze for results).
- The Consume transition is "one structured transaction over authority
  facts" (Step-236 §17) — validation precedes any commitment, so a
  failed validation transfers nothing.

## 9. Nominal argument graph law

- Copy parameter: caller graph unchanged.
- Move parameter: caller binding loses current identity/ownership per
  the frozen move semantics; the aggregate registry is NOT modified
  (no record deletion, no re-anchoring) — matching existing
  moved-from conventions (S2 READ-WHOLEMOVE-01).
- There is NO child-by-child call logic to add: the argument lane
  never opens the aggregate graph. Graph coherence is owned by the
  value-producing authorities (construction, assignment, S3
  instantiation), which already validate prospective worlds
  all-or-none.

## 10. Field-read arguments

- `f(a.x)` flows through the ordinary TypedValue lane (S1/S2 generic
  expression law — frozen): Copy terminal -> Owned fresh extraction
  (fresh child V, Owned+Independent, synthetic carrier) -> any
  CallerRetains parameter accepts it; Consume accepts the owned
  temporary under the same gate as builtins.
- Move terminal -> Borrowed SameValueInstanceAs(childV), no MoveOut
  (S2 frozen) -> Consume fails closed at
  CallableInvocation.cpp:86-90 (`ownership != Owned`) in BOTH flow
  and evaluator; CallerRetains Read accepts the borrow.
- No field MoveOut is invented in S4. Builtin and nominal terminals
  behave identically.

## 11. Nominal return annotations

`function make(...) -> Position` closes through the SAME shared
resolver: expectation = explicitType(nominal); body observation type
checked by exact equality; formation conformance compares resultType
equality; the contract carries the nominal resultType; call sites run
the frozen S3 instantiation. Identical result semantics to the inferred
nominal return. No special case.

## 12. Borrowed nominal results

The relation machinery is provenance-driven and nominal-safe, verified
in FunctionResultProjectionBridge.h:99-368 and adaptResult
(SourceResultProducer.cpp:2284-2382):

- Borrowed tail of a caller-retained parameter ->
  SameValueInstanceAs(parameter) (CallerRetainedParameter outcome) —
  representable for nominal aggregates once the parameter lane exists.
  Caller substitution (CallableInvocation.cpp:123-149) sets resultRoot
  = arguments[i].lifetimeRoot — the caller's EXACT aggregate parent V;
  the evaluator borrowed branch emits TypedValue{Borrowed,
  sameValueInstanceAs(root), lifetimeSource = root, sourceValue =
  nullopt}; the caller's graph is reused untouched. S1-R1 firewall:
  relation.source is the exact identity ONLY for SameValue; ViewOf
  never becomes exact.
- Owned Move-tail of a Consume parameter ->
  SameValueInstanceAs(parameter) (ConsumedParameterSource outcome,
  Step-231 rule) — also representable; caller substitution reuses the
  caller V; the evaluator rehomes the caller's external obligation for
  that V to the result carrier (:3852-3870).
- ViewOf(parameter) -> ViewOfParameter (CallerRetainedParameter only):
  representable by the projection; today no body producer emits a
  nominal ViewOf TypedValue (borrowed call results carry sourceValue ==
  nullopt; S1-R1 BORROW-VIEW-03), so it stays DEFERRED — no Vview is
  fabricated and the root is never the exact result identity.
- Copy-category parameter tail follows the scalar precedent: owned
  Copy witness -> Owned+SemanticallyIndependent Copy result (fresh),
  NOT SameValue — the frozen Copy law.

## 13. S3 interaction

S3 (Owned + SemanticallyIndependent -> caller result instantiation) is
untouched. `make_from(p: Position)` = argument lane (Borrow+Read,
caller unchanged) + independent result lane (construction publishes,
adaptResult stages, contract carries nominal resultType, caller
instantiateOwnedResult) — separate boundaries in analyzeCall
(:3829-3884). Argument facts never participate in result graph
construction except through the already-frozen relation/application
semantics.

## 14. Relation substitution laws (nominal arguments)

- SemanticallyIndependent: resultRoot = nullopt -> S3 instantiation
  (builtin registerOwnedValue / nominal fresh graph). No argument
  interaction.
- SameValueInstanceAs(argument i): resultRoot =
  arguments[i].lifetimeRoot (exact caller aggregate parent V for
  nominals). Owned -> carrier rehome of the caller's active obligation
  for V; Borrowed -> lifetimeSource = root, sourceValue = nullopt
  (S1-R1). Borrowed result rooted in a consumed argument ->
  LifetimeViolation (:137-149).
- ViewOf(argument i): resultRoot = lifetimeRoot ONLY — relation/lifetime
  root, never exact identity; borrowed-only; no fresh V, no Vview.
- Code assumes no builtin ValueInstance shape: substitution touches
  IdentityState only. No nominal-specific relation engine exists or is
  needed.

## 15. Invalid / adversarial matrix (all fail closed via generic authorities)

| case | authority | outcome |
|---|---|---|
| nominal type mismatch | resolveCanonicalDeclaration/resolveFormed exact parameterTypes equality; applyCanonicalCallSite :50 | InvalidCall / CallArgumentMismatch |
| builtin vs nominal mismatch | same exact equality | InvalidCall |
| two nominals, same field shape | SemanticType domain-scoped identity equality (TypeUniverseTest certifies) | mismatch — structural equality never substitutes |
| uninitialized nominal argument | identifier/flow init gates before the boundary; kernel value==None gate | UseOfUninitializedBinding / incomplete |
| moved-from nominal argument | classifyBindingUse + absentCauses | UseAfterMove |
| stale caller identity | S1 anti-stale fusion (flowFactBefore) + capabilityValidity | UseAfterConsume / fail |
| Copy nominal from Borrowed readable source | CallerRetains+Read accepts borrowed current values | legal (frozen) |
| Move nominal from Borrowed source | Consume ownership gate :84-90 | OwnershipTransferUnavailable |
| Move nominal field-read argument | S2 BorrowedObservation (no MoveOut) -> same gate | OwnershipTransferUnavailable |
| missing nominal descriptor | shared resolver (findNominalType miss) | UnresolvedSourceType |
| malformed aggregate graph | no argument-side traversal exists; producing authorities validate all-or-none | fail closed at producers |
| caller nominal parent without AggregateValueRecord | unreachable via production lanes (S3 registerOwnedValue firewall + instantiation always forms the graph) | unreachable |
| failed validation then destination/result activity | applyCanonicalCallSite returns no application before ANY mutation; analyzers return before commit; frozen S1 assignment order | zero partial state |

## 16. Call atomicity / argument order

Frozen Step-236 §10, verified in both analyzers: arguments evaluate
strictly left-to-right from the preceding child's normal state
(evaluator :3629-3638; flow :929-946). ALL argument expressions finish
before the outer boundary; the Consume transition validates the
complete transfer set (types, capabilities, alias conflicts, cleanup
authority) and only then commits Phase B atomically. Therefore: if
argument 2 fails VALIDATION, argument 1 (Move or not) is NOT consumed;
if argument 2's EXPRESSION diverges/abrupts, the boundary is never
reached and nothing is consumed (earlier owned temporaries are
discharged on the abrupt route :3639-3651). Nested-call effects inside
argument expressions commit during evaluation — sequential, not
transactional across the whole call statement (the constitution's
explicit rule). Nominal arguments inherit this exactly; S4 invents no
stronger atomicity.

## 17. Abstract flow vs concrete value world

Flow: nominal parameters add type + ownership + InitState + abstract
identity only — no child ValueInstanceIds, no graph, no cleanup
carriers (the flow entry minting is forbidden: valueInstanceAllocations
== 0, :339-341). Concrete evaluator: the caller Frame owns the real
graph; the callee-side parameter witness (§6) lives ONLY in the callee's
own analysis Frame — the existing concrete value world of that analysis,
exactly like today's builtin parameterRoot mints. Result-producer/
invocation paths already observe this split (S2/S3).

## 18. Type context threading

The SAME `SourceProgramTypeContext` already reaches: callable
formation (ContractFormer::typeContext_), flow (FunctionAnalyzer::
typeContext_), invocation — via the S2-R1 pattern (authoritative
TypeSemantics supplied INTO applyCanonicalCallSite; no context
parameter inside the frozen kernel), result producer (Analyzer::
typeContext_), and S3 instantiation. The three spelling resolvers are
free functions sitting in TUs where the context is in scope — they
gain a context parameter; no ad-hoc per-layer or per-call construction;
no null/default construction-aware path is added (existing
fail-closed null-guards stay).

## 19. Authority graph

```text
source parameter annotation
    -> SemanticType resolution            OWNER type identity: SourceProgramTypeContext
                                          (TypeUniverse + nominal namespace); ONE shared resolver
    -> callable parameter contract        OWNER TypeSemantics: SourceProgramTypeContext::typeSemantics
       (FunctionParameterSemantic ->
        CanonicalCallableContract)        contract formation (assembly is nominal-ready already)
    -> call argument expression           OWNER concrete caller ValueInstance + aggregate graph:
       TypedValue / flow fact             caller evaluator Frame (values/aggregateGraph); graph-free
                                          argument lane
    -> parameter-passing authority        OWNER argument legality + Move consumption:
       applyCanonicalCallSite             the frozen Step-236 transition (validate -> atomic commit);
                                          semantics supplied by caller layer
    -> caller post-call effects           OWNER moved-from/alias facts: caller analyzers (postCallerState)
       (bindings, capabilityValidity)     OWNER cleanup effect: caller frame.cleanup (deactivated exactly once)
    -> result relation substitution /     OWNER result relation: contract.result().relation +
       handle instantiation               applyCanonicalCallSite substitution; S3 instantiation for
                                          SemanticallyIndependent (frozen)
    -> ordinary destination assignment    OWNER destination transition: applyCanonicalAssignment /
       (if present)                       S2-R1 flow transition (frozen, already nominal-capable)
```

## 20. Required matrix

Columns: exact-V = argument exact ValueInstance required; Read = read
authority required; MoveOut = MoveOut authority required; Consumed =
caller consumed; Graph = caller aggregate graph mutated; Cleanup =
caller cleanup effect; CalleeV = concrete callee ValueInstance needed;
Relation = result relation effect; Blocker = current implementation
blocker.

| row | exact-V | Read | MoveOut | Consumed | Graph | Cleanup | CalleeV | Relation | Blocker |
|---|---|---|---|---|---|---|---|---|---|
| builtin Copy param | no (abstract Unknown ok) | yes | no | no | n/a | none | no | none (unless contract says) | none — works |
| builtin Move param (Consume) | yes (concrete); Unknown conservative in flow | yes | yes (Owned current) | yes | n/a | external carrier deactivated once | no | pass-through possible | none — works via declared contract |
| nominal Copy param | no | yes | no | no | no | none | no | none | spelling resolver (3 sites) + value-category adapter + callee witness graph |
| nominal Move param (Consume) | yes | yes | yes | yes | no | external carrier deactivated once | no | pass-through possible | spelling resolver + CallableInvocation:96 gate + registerParameter semantics + witness |
| nominal Copy field-read arg | fresh extraction V | yes | no | only as owned temp | fresh child graph (S2 law) | none (Copy) | no | independent arg | none beyond the parameter lanes |
| nominal/builtin Move field-read arg | n/a | yes | NO (S2 frozen) | never | no | none | no | borrowed arg | already fails closed — none |
| SameValue nominal result | caller parent V | — | — | per contract | no (reuse) | carrier rehome for Owned | no | SameValueInstanceAs(arg) substitution | parameter lane only |
| ViewOf nominal result | root only | — | — | per contract | no | none | no | ViewOf root != exact identity (S1-R1) | no body producer; DEFERRED — no Vview |

## 21. Recommended architecture (exactly one)

1. ONE authoritative nominal type resolution: a single shared
   spelling->SemanticType resolver (builtin table + finalized nominal
   namespace of the ONE SourceProgramTypeContext), used by evaluator
   prepareFrame, contract formation seedDeclarationEvidence, and flow
   entry.
2. The existing generic callable parameter-passing semantics:
   CanonicalCallableContract + applyCanonicalCallSite + caller commit
   loops — unchanged in shape; the single cleanup gate receives
   authoritative TypeSemantics supplied by the caller layers (the
   frozen S2-R1 pattern: semantics in, kernel generic).
3. TypeSemantics queried from the shared program type context at the
   six source-layer sites listed in §5 (sites 1-6), replacing
   builtin-only queries; the semantics-layer kernels stay frozen and
   builtin-only exactly as S2-R1/S3 already arranged.
4. Callee-side parameter witness generalized to schema-shaped nominal
   aggregates (S3 instantiation primitive + parameterRoot provenance +
   parameter carrier) — callee analysis world only, never in the
   contract.
5. Nothing else: no new engine, no parameter-as-assignment, no concrete
   callee execution, no child-by-child call transfer, no S2/S3/S1-R1
   changes.

## 22. Implementation gate

One generic path handles BOTH nominal Copy and nominal Move parameters:
the same contract + applyCanonicalCallSite lane, the same TypeSemantics
authority, the same caller/callee world split, with the frozen laws
preserved (parameter passing != assignment; nominal type identity;
TypeSemantics authority; cleanup correctness; caller aggregate
coherence; Model B; S1-R1 firewall; S3 instantiation). GATE: PASS.

## 23. Future test certificates (planning only)

Proposed for a StructV0ClosureS4 suite (check-dualj-struct-v0-s4,
full pipeline + host-injected declared contracts for the Consume
lanes, mirroring the S1-S3 harness):

- S4-TYPE-NOMINAL-01: parameter/return/variable annotation resolves
  through the shared resolver; unfinalized/foreign/unknown spelling
  fails closed; no second resolver exists (compile-time firewall).
- S4-PARAM-COPY-01: norm_like(p: Position) + a = Position(...);
  x = norm_like(a): contract CallerRetains+Read; a unchanged
  (Initialized/Owned/cleanup carrier); result Owned+Independent;
  no caller graph mutation.
- S4-PARAM-MOVE-01: consume(s: State) via declared Consume contract;
  q moved-from (Uninitialized, lastMovedValue), obligation transferred
  exactly once, historical graph registry-live, no Copy of the Move
  aggregate.
- S4-PARAM-MOVE-CLEANUP-01: external carrier + parent-anchored child
  obligations: caller deactivates exactly one external obligation; no
  duplicate or leaked responsibility; no callee BindingId in the
  application.
- S4-ARG-FIELD-COPY-01: f(a.x) Copy terminal composes (fresh extraction
  as owned temporary; caller a unchanged).
- S4-ARG-FIELD-MOVE-REJECT-01: Move terminal field read to a Consume
  parameter fails closed (Borrowed, no MoveOut), zero mutation.
- S4-ARG-TYPE-MISMATCH-01: wrong nominal / builtin-vs-nominal /
  same-shape-different-nominal all reject by identity equality.
- S4-ARG-MOVED-01: moved-from nominal argument rejects (UseAfterMove);
  UseAfterConsume for expired aliases.
- S4-ARG-MALFORMED-GRAPH-01: naked nominal parent unreachable through
  production lanes (S3 firewall); no graph traversal in the argument
  lane.
- S4-ARG-ORDER-01: f(a, b, c): left-to-right evaluation; validation
  failure after a Move argument consumes nothing; abrupt argument
  discharges only its own temporaries.
- S4-RETURN-ANNOTATION-01: make(...) -> Position forms the same
  contract/result semantics as the inferred nominal return; S3
  instantiation composes.
- S4-RELATION-SAMEVALUE-01: borrowed caller-retained nominal tail
  reuses the caller's exact parent V and graph (S1-R1 adapter priority).
- S4-RELATION-VIEWOF-01: nominal ViewOf (if a producer ever exists)
  keeps relation root != exact identity; no Vview fabricated.
- S4-S3-COMPOSITION-01: make_from(p: Position) = argument lane and
  handle instantiation are separate boundaries; result graph never
  touches the argument.

## 24. Stop conditions

None triggered: no parameter-as-assignment, no nominal-specific
dataflow transitions (the canonical transition is already
TypeSemantics-parameterized), no Struct-specific invocation engine, no
structural field-shape equivalence, no concrete callee execution, no
callee BindingId fabrication at call sites, no child-by-child call
transfer, no S2 field-MoveOut widening, no S3 law change, no
SameValue/ViewOf weakening, no layout/ABI work, no field mutation, no
broad CFG redesign (the flow changes are the six localized sites in §5).

## 25. Final status

Struct v0 Closure S4-R:
    RESEARCH COMPLETE — IMPLEMENTATION PLAN READY

Do not implement. Do not begin S5. Do not self-freeze.
Do not commit/push/reset/rebase/stash.
