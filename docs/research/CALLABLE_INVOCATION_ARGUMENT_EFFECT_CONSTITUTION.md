# DualJ Step 236
# Callable Invocation / Argument Access / Escape / Ownership Effect Constitution

> **Historical research record — Historical Syntax Epoch: pre-0.0.1.**
> Code examples in this document may use pre-0.0.1 surface syntax (for
> example colon-typed `name : Type` declarations or the `result`-era
> handler spelling) and are **not** current executable DualJ authority.
> The current 0.0.1 language surface is defined by the DLR under
> `language-reference/source/docs/`.

Status: **RESEARCH ONLY**

Production status: **PRODUCTION NOT AUTHORIZED**

Step 236-A amendment (2026-08-12): quantity-identifier examples use the exact
Step-234 double-backslash source spelling (for example, `\\psi`). Previous
single-backslash forms were documentation defects; callable semantics are
unchanged.

This document freezes the source-semantic meaning of invoking a resolved
DualJ callable. It does not implement call resolution, effect inference,
mutation, Consume syntax, an interprocedural solver, FFI, or backend
attributes.

## 1. Status and repository reality

Research began on 2026-08-12 in
`/home/mingqi-zhang/dev/projects/DualJ`, branch
`feat/duj-dialect-bootstrap`, at exact HEAD
`68d7a39390748b953c2c1fad5521b0e371b7fe8c` (`distinguish cleanup value and
ownership guards`). The branch was 18 commits ahead of and 0 behind its
upstream. The only pre-existing worktree entries were these untracked,
user-owned files:

- `docs/DUALJ_CONSERVATIVE_DUAL_LANE_REPRESENTATION_SEMANTICS_RESEARCH.md`
- `docs/DUALJ_MANY_BODY_SYSTEMS_RESEARCH.md`
- `docs/DUALJ_MATHEMATICAL_PHYSICAL_SYMBOL_IDENTIFIER_AND_RENDERING_CONSTITUTION.md`
- `docs/DUALJ_PHYSICS_STRUCTURAL_LAYER_LATTICE_DOMAIN_FIELD_HILBERT_RESEARCH.md`
- `docs/DUALJ_ULTIMATE_PRODUCT_BLUEPRINT_V1_1.md`
- `docs/DUALJ_ULTIMATE_PRODUCT_BLUEPRINT_V1_2.md`

They are read-only user material for this campaign and must not be edited,
moved, deleted, staged, or committed. Repository search found no `AGENTS.md`.

Entry baselines were all GREEN:

| Target | Real result |
|---|---|
| `check-dualj-source-control-flow` | PASS; 1856 assertions, 5 fixtures, 256 generated branch cases, 160 generated loop cases, 165 fixed-point certificates, 729 join-law certificates, 46 quantity cases, 19 cleanup cases, 22 cleanup-guard certificates |
| `check-dualj-quantity-symbols` | PASS; 4068 assertions, 41 catalog entries, 205 generated catalog cases, 384 lexical certificates |
| `check-dualj-lexical-resolution` | PASS; 1114 assertions, 3 fixtures, 64 formal-law certificates |
| `check-dualj-source-results` | PASS; 12 syntax cases and all aggregate prerequisites; result producer 307 assertions, 10 fixtures, 25 branch-join certificates |
| `check-dualj-semantics` | PASS; `RESULT_PROJECTION_INTEGRATION_PASS` |

## 2. Scope

For a resolved callable `f`, caller state `S`, and source arguments
`a0 ... an-1`, this constitution answers:

1. evaluation and sequencing of arguments;
2. the relation between caller values and callee parameter slots;
3. caller-visible Read and Mutate permissions;
4. explicit ownership and cleanup transfer;
5. retained capability/escape facts;
6. owned and borrowed result relations;
7. alias behavior, including repeated arguments;
8. normal and diverging completion;
9. stable public contract compatibility; and
10. the single future authority consumed by source control flow.

It freezes language semantics, not the spelling of a consuming parameter or
the C++ names of future adapters.

## 3. Authority hierarchy

The applicable hierarchy, reconstructed from repository reality, is:

1. DUJ-0001 frozen constitutional core, as identified by Blueprint v1.2;
2. DUJ-0003 normative/frozen-candidate identity, assignment, ownership,
   cleanup, and dataflow rules, represented by Blueprint v1.2 and production
   kernels;
3. Blueprint v1.2 product/source-policy boundary and Physics-First
   ergonomics;
4. Contract Core v0 and its projection, boundary-access, compatibility, and
   origin kernels introduced by commits `7abf5aa`, `12beb75`, `c9a96aa`,
   `30d4495`, and `996fc92`;
5. Step 230 function-result evidence, lifetime, cleanup, and owned-result
   staging kernels (`e563b8d`, `83be373`, `9468668`);
6. frozen Step 231 result/tail discipline and Step 232 source-result
   architecture;
7. frozen Step 233 lexical identity and callable-frame constitution;
8. frozen Step 234 quantity-symbol neutrality;
9. frozen Step 235 abstract-flow constitution and its production record;
10. this Step 236 research constitution;
11. future production representations and lowering projections.

The tracked tree contains no standalone DUJ-0001, DUJ-0003, Step 225,
Step 226, Step 227, Step 228, Step 229, or Step 230 research document. It also
contains no standalone EBNF. Their production kernels and commit history are
real, but the missing standalone trace is **YELLOW**. This document does not
invent missing prose or silently elevate an implementation convenience above
the hierarchy.

## 4. Frozen facts inherited unchanged

1. Argument passing is not ordinary assignment. In particular,
   `Vector<Float64>` being Move-on-assignment never auto-moves an ordinary
   argument.
2. A caller `BindingId` and a callee parameter `BindingId` are distinct.
3. Parameter rebinding is callee-local; mutation of a shared logical value is
   not rebinding.
4. Mutation does not imply Exclusive or NoAlias. Deterministic overlapping
   mutable access is permitted.
5. Copy/Move assignment is fixed by static type and never by runtime size,
   device, policy, or optimization.
6. `BindingId`, `ValueInstanceId`, `StorageObjectId`, cleanup responsibility,
   borrow relation, call edge, and parameter position remain different
   identities. No `CallValueId` or `ParameterValueId` is introduced.
7. Step 230 remains the authority for `FunctionResultOwnership`, result
   staging, Move/Copy return, and borrowed-result lifetime validation.
8. `CurrentValuePresent` is not
   `OwnedCleanupResponsibilityPresent`.
9. `.duj` owns access, mutation, Consume, escape, result relation, cleanup,
   and completion semantics. `.policy` cannot change them.
10. `!` is a naming convention only; spelling never authorizes mutation.
11. Return, break, and continue never cross a callable frame. A caller sees a
    call completion, not the callee's internal control edge.

## 5. Non-goals and firewalls

- No production change in `include/`, `lib/`, `unittests/`, or CMake.
- No surface syntax for Consume, borrow, mutation permission, or lifetimes.
- No general-purpose effect algebra, global-state model, IO enum extension,
  exceptions, unsafe syntax, closure capture, or mutual recursion.
- No C/Fortran/CUDA ABI design and no backend `readonly`, `readnone`,
  `nocapture`, or `noalias` emission.
- No value-producing-if, quantity ELEMENT/ITERATION execution, left-divide,
  representation/layout, Physics Structural Layer, or policy work.
- No auto-clone, hidden retain, automatic Vector Move, raw-address semantics,
  or transactional rollback.

## 6. Current repository call-semantics inventory

| Concept | Current type/enum | Current authority owner | Production? | Internal function | External function | Public contract | Flow integration | Frozen / missing |
|---|---|---|---:|---|---|---|---|---|
| function parameter position | `FunctionParameterIndex` | `FunctionSemantics.h` | yes | signature substrate | not used by `SourceKnownCallable` | projected to `ContractParameterIndex` | no | stable positional identity |
| public parameter identity | `ContractParameterIndex` | `PublicContract.h` | yes | projection target | usable in CCIR | yes | no | frozen; spelling-independent |
| entry ownership | `FunctionParameterEntryDisposition::{Borrow,Consume}` | function signature semantic | yes | substrate exists; source parser emits Borrow only | missing from `SourceKnownCallable` | `BoundaryOwnership` | test bridge has Consume only | canonical fact exists; source integration missing |
| caller-retained access | `AccessPermission::{Read,Mutate}` | body analysis / CCIR | yes | partial analysis kernels exist | missing | `ParameterContract.retainedAccess` | Step 235 has no Mutate | frozen public axis; producer missing |
| shape/storage topology | `ShapePermission`, `StoragePermission` | CCIR | yes | analysis fields mostly Unknown | missing | yes | no | public axis exists; call-site projection missing |
| capability escape | `CapabilityRetention`, `RetirementAnchor` | CCIR | yes | body summary field exists | missing | yes | no | canonical model exists; source producer missing |
| borrowed-result lifetime | `LifetimeDependency`, `ValueLifetimeProvenance` | CCIR + Step 230 lifetime bridge | yes | result bridge supports parameter roots | external adapter has argument index | yes | not in flow resolution | supported but split |
| result ownership | internal `FunctionResultOwnership`; public `ResultOwnership` | Step 230, then CCIR projection | yes | yes | `SourceExternalResultSemantic` duplicates it | yes | only result producer | frozen result authority |
| result relation | internal `FunctionResultRelation`; public `ResultRelation` | Step 230, then CCIR projection | yes | yes | `SourceExternalRelationKind` duplicates it | yes | absent from `SourceFlowCallResolution` | split adapter |
| result transfer | `FunctionResultTransferMode`; external `SourceExternalOwnedTransferKind` | Step 230 staging / source adapter | yes | yes | explicit Copy/Move adapter | not a dispatch fact | absent from flow | Step 230 owns semantics |
| completion evidence | `FunctionCompletionAnalysis` | Step 230 | yes | yes | `SourceExternalCompletionKind` | only `PanicPermission` approximates one may-axis | `SourceFlowCallCompletion` | no one canonical call form |
| call flow effect | `SourceFlowArgumentEffect::{Read,Consume,Unavailable}` | `SourceControlFlowAuthority` | yes | local calls rejected unavailable | injected external table | no | yes | Step-235 bridge only; Mutate/escape/result absent |
| source external descriptor | `SourceKnownCallable`, `SourceExternal*` | `SourceResultProducer` | yes | no | yes | no direct CCIR input | indirectly adapted | temporary parallel authority |
| local call resolution | lexical `SourceCallableSymbolId` / `LexicalSymbol` | Step 233 | yes | direct recursion resolves lexically | external fallback by spelling | no | local effect unavailable | identity exists; semantics missing |
| argument order | `Call.children` order plus sequential analyzer loops | parser/source producers | yes | syntax-independent | yes | absent | left-to-right in both analyzers | observed implementation; frozen below |
| parameter entry carrier | source `Binding` / `SourceBindingFlowFact` | source producer | yes | every parsed parameter gets own `BindingId` | n/a | n/a | Borrowed/MaybeOwned attachment | caller relation not yet explicit |
| cleanup transfer | `CleanupObligation`, staging and source cleanup actions | cleanup/Step 230/Step 235 | yes | assignment/result paths | result only | semantic consequence | Consume action exists | argument-boundary integration incomplete |
| alias topology | value identity and result relation only | identity + CCIR | partial | caller roots can be attributed | argument-index result relation | no parameter-pair noalias field | no | intentional: no implicit noalias |
| unknown call | typed `Invalid`, `Unavailable`, diagnostics | owning adapters | yes | local effect unavailable | unknown external invalid | analysis Unknown distinct from contract Unspecified | yes | unknown never means pure |
| IO/global/capture | `IoPermission`; capture unavailable | CCIR / Step 233 | partial | IO body producer absent | external effect absent | IO exists | no | global/capture deferred |

Two current implementation details must not be mistaken for the final
language model:

- `ResultProducerFlowAuthority` gives every known external argument Read and
  cannot express mutation or Consume.
- `SourceResultProducer::registerParameter` treats the closed scalar set as a
  narrow copy-readable adapter while `VectorFloat64` is borrowed. Its own
  comment says a general value-category authority must replace it. The Step
  236 ordinary-boundary rule below is the source-semantic authority.

The concrete call paths were also audited:

- `SourceControlFlowAnalysis::analyzeCall` evaluates child expressions in
  vector/source order, stops before the boundary on argument divergence,
  queries the injected authority, applies Consume only to arguments that have
  a source BindingId, and then routes Normal/Diverges. It has no Mutate,
  escape, alias-root, temporary-transfer, or result-relation input.
- Its Consume loop mutates caller facts one slot at a time and has no
  prevalidated transfer set. A hypothetical same-binding Consume/Consume
  summary could partially move the first occurrence before rejecting the
  second. Existing tests cover one-argument Consume in ordinary, condition,
  iterable, and loop cases, not this pair. Step 236 therefore requires
  validate-then-atomic-transfer; the research gate does not patch production.
- `SourceResultProducer::analyzeCall` independently evaluates arguments,
  rejects lexical/internal callable execution as incomplete, looks up an
  external descriptor by spelling, and produces owned independent or borrowed
  same/view/local/unknown results. It does not consume/mutate argument state.
- Both analyzers reject local callable effects despite Step 233 resolving
  direct recursion as a lexical callable symbol. This is the principal
  production gap Step 236 is intended to close later.

## 7. Duplicate-authority audit

The overlaps divide into legitimate projections and drift risks.

| Pair | Classification | Reason / required direction |
|---|---|---|
| `FunctionParameterEntryDisposition` -> `BoundaryOwnership` | legitimate projection | signature semantic to stable public position |
| body `FunctionResult*` -> public `ResultContract` | legitimate projection | Step 230 keeps compiler ValueInstance witnesses; CCIR removes them |
| `FunctionParameterIndex` -> `ContractParameterIndex` | legitimate projection | same position at different layers, never BindingId |
| `FunctionCompletionAnalysis` vs call-site completion | legitimate only if projected | body evidence must become one caller contract; it cannot be queried independently |
| `SourceFlowArgumentEffect` vs CCIR parameter fields | drift risk | flat Read/Consume drops Mutate, escape, topology, and ownership/access separation |
| `SourceExternalRelationKind` vs `ResultRelation` | duplicated authority | same independent/same/view concepts with a second unknown/local taxonomy |
| `SourceExternalOwnedTransferKind` vs Step 230 result transfer | duplicated adapter | must be derived from canonical result authority, never maintained separately |
| `SourceExternalCompletionKind` vs Step 230 completion / `PanicPermission` | drift risk | Normal/Diverges cannot express mixed normal/diverging paths |
| string `resolveCall(name, types)` vs Step 233 resolved symbol identity | drift risk | effect must attach to a resolved callable, not spelling or expected result type |

The future must have one semantics-owned canonical callable contract. The
source-flow and source-result structures are consumers/projections, not
authorities. External declarations and internal body/declared contracts are
two evidence sources for the same canonical object.

## 8. Terminology

- **Caller binding** `Bc`: the caller-local `BindingId` named by an argument
  expression, when one exists.
- **Parameter slot** `Pi`: stable positional function identity
  (`FunctionParameterIndex` internally, `ContractParameterIndex` publicly).
- **Parameter binding** `Bp[i]`: the callee-local `BindingId` introduced for
  slot `Pi`.
- **Argument value** `V`: the existing logical `ValueInstanceId` produced or
  observed by the argument expression. A temporary can own it without a
  source `BindingId` visible to the user.
- **Read/Mutate**: maximum access to a caller-retained logical value during
  the call. Read is a permission ceiling, not proof that a read occurs.
- **Consume**: guaranteed ownership and cleanup-responsibility transfer at
  the call boundary. It is not an access ordinal.
- **Escape**: a capability derived from an argument survives the call
  boundary, either through the result or explicit capability retention.
- **Topology**: in the inherited Blueprint/CCIR terminology, logical shape
  change and backing-storage replacement. It is not a parameter alias graph.
- **Result relation**: semantic independence, same ValueInstance as one
  parameter, view of one parameter, or a public unspecified envelope.
- **Completion**: presence/absence of normal continuation and possible
  divergence. Invalid/unavailable are analysis outcomes, not completions.

Access and ownership are different axes. The existing public CCIR correctly
stores Read/Mutate only as `retainedAccess` for `CallerRetains`: after Consume,
there is no caller-retained capability to describe. An internal owned
parameter may of course be read or mutated under owned-value rules; no fake
public `Owned+Mutate` field is required to preserve orthogonality.

## 9. Caller BindingId versus parameter BindingId

For every call slot `Pi`, the callee introduces a fresh lexical binding
`Bp[i]`. If caller binding `Bc` currently observes `V`, ordinary entry may
establish `Bp[i] -> borrow(V)`, but always:

```text
Bp[i] != Bc
V is the existing ValueInstance; neither binding is V
```

The parameter slot is positional contract identity, not either binding.
Renaming the source parameter preserves `Pi` and the public contract.

**Parameter-rebind theorem.** An assignment whose resolved target is `Bp[i]`
can change only the current carrier fact of `Bp[i]`. It cannot replace,
initialize, uninitialize, or rename `Bc`. Caller state changes only through
an explicit callable contract effect on `V` (Mutate or Consume), never through
the callee-local assignment target.

No address-copy story is needed. A parameter relation is stated in logical
ValueInstance terms before any storage/address lowering.

## 10. Formal call transition and ordering

Let `S0` be the caller state before a call. The v0 transition is:

```text
S0
  -- evaluate a0, a1, ... an-1 strictly left-to-right --> Sargs + A0...An-1
  -- validate arity/types/contract/alias transfer set --> valid or diagnostic
  -- establish every Bp[i] relation and all Consume transfers atomically --> Sb
  -- execute callee in its own callable frame --> completion + result evidence
  -- stage/handoff result, retire call-bounded borrows, route cleanup --> Safter
```

`Ai` records the argument's value/type, optional source binding, ownership and
cleanup carrier, lifetime provenance, and known aliases. It is not a new
semantic identity.

The order is frozen **left-to-right**. The parser preserves source order in
`Call.children`; both current source analyzers already sequence each child
from the preceding child's normal state. This matches deterministic DualJ
semantics and makes `f(g(), h())` unambiguous.

All argument expressions finish before any outer-call Consume transfer. Thus
`f(v, read(v))` evaluates both arguments while `v` is still caller-owned. The
outer boundary then transfers exactly the contract-selected values. A later
argument that diverges prevents reaching the outer boundary at all; earlier
effects remain and earlier owned temporaries are cleaned on that abrupt path.

This separates five events that must never be implemented as one accidental
loop: expression evaluation, boundary validation/establishment, callee
execution, result production, and caller continuation cleanup.

## 11. Overall call-model alternatives

| Model | Description | Result |
|---|---|---|
| A. assignment-like | apply the type's assignment Copy/Move to every argument | **REJECT**: auto-moves ordinary vectors, conflates Bc/Bp, and makes scientific reads unusable |
| B. borrow/access-oriented | ordinary arguments establish caller-retained value relations; access and escape are separate | sound and ergonomic for ordinary calls, but needs an explicit ownership-transfer extension |
| C. explicit ownership-capability boundary | B plus positional access, explicit Consume, escape, result relation, topology, and completion | **RECOMMENDED V0**, using the existing orthogonal CCIR axes rather than a new effect algebra |

## 12. Ordinary argument passing and scalar identity

An ordinary, non-consuming parameter establishes a call-bounded relation to
the argument's existing `V`; it does not run ordinary assignment and does not
copy the caller `BindingId`. This rule is uniform for scalar and aggregate
arguments.

For `Int64`, `Float64`, and `Bool`, current v0 operations are immutable/read
or parameter-local rebinds. The abstract call boundary therefore need not
materialize a fresh parameter ValueInstance. If a callee operation needs an
owned scalar result or local assignment, that real Copy operation creates a
fresh ValueInstance under the frozen Copy law. An implementation may pass
bits in registers, but it may not use that representation choice to change
the logical result relation.

This deliberately replaces the narrow scalar special case in the current
SourceResultProducer adapter. It does not weaken `Copy creates a fresh
ValueInstance`: it says call-boundary observation is not itself Copy.

For a Move-semantic vector:

```duj
v = make_vector()
inspect(v)
inspect(v)
```

both calls borrow/read the same `V`; `v` remains initialized, caller-owned,
and responsible for cleanup after both calls. No clone and no Move occurs.

## 13. Read

For a caller-retained parameter, Read means:

- the callee may observe the logical value;
- the callee may locally rebind `Bp[i]`;
- the callee may not mutate `V` through this capability;
- caller `Bc`, caller ownership, and caller cleanup responsibility are
  unchanged;
- Read alone grants neither escape nor borrowed-result lifetime; and
- an unused parameter still satisfies a Read ceiling.

A body declared Read that performs any caller-visible logical mutation is a
contract violation. Complete body analysis with no such mutation may infer
Read. Incomplete analysis with no observed mutation is Unknown, never Read.

## 14. Mutate

Mutate means the callee may change the logical contents of the same `V`
through the parameter capability. On normal return:

```text
caller BindingId: unchanged
ValueInstanceId: unchanged
caller ownership: retained
caller cleanup carrier: unchanged
logical contents: may differ
shape/storage: only as separately permitted
```

Mutation is a may-effect/capability ceiling. A body may choose not to mutate.
Conditional mutation changes content knowledge, not caller initialization or
cleanup state; Step 235 need not become a full value-content analysis.

Mutate never implies Exclusive, NoAlias, distinct backing storage, a new
ValueInstance, or caller rebinding. `ShapePermission` and
`StoragePermission` remain separate public dimensions. A storage object may
be replaced while the logical ValueInstance remains the same if the contract
allows that topology effect.

## 15. Consume alternatives

| Design | Transfer point | Caller post-state | Advantages | Defects | Decision |
|---|---|---|---|---|---|
| A. unconditional boundary Consume | atomically at call entry, after all arguments evaluate | source binding moved/uninitialized; cleanup transferred | stable public contract, deterministic caller flow, simple recursion and cleanup proof | requires explicit contract and careful alias lifetime checking | **ACCEPT** |
| B. body-conditional Consume | only if an executed callee path later consumes | `MaybeMoved` correlated with hidden callee paths | can avoid transfer on unused paths | leaks implementation CFG, destabilizes public contract, complicates recursion, cleanup, separate compilation, and conditional calls | **REJECT v0** |
| C. no ordinary source Consume yet | no source parameter can transfer | caller always retains | smallest immediate implementation | cannot express ownership-taking compiler containers/resources or owned pass-through without extra copies; existing signature/CCIR substrate would remain unusable | **REJECT as constitution**; surface syntax may still wait for production design |

## 16. Recommended Consume model

DualJ v0 has a consuming parameter semantic category. Its source spelling is
not frozen here. The category must be explicit in the resolved callable
contract; it is never inferred from assignment mode, argument type, function
name, `!`, body path, result ownership, or policy.

At the outer call entry, after every argument expression has completed and
the transfer set has been validated:

1. caller ownership of each consumed `V` ends;
2. the caller source binding, if any, becomes moved/uninitialized;
3. the unique cleanup responsibility moves to the consuming parameter's
   callee-owned carrier/domain;
4. `Bp[i]` becomes the owning carrier for the same `V`;
5. the transfer happens even if the body never reads or mutates the value;
6. conditional Consume is not a v0 contract category; and
7. every caller-side borrow/view whose lifetime root is `V` expires for the
   normal continuation unless a later authority explicitly re-establishes it;
8. parameter rebinding later is local but must discharge, transfer, or stage
   its currently owned value first.

Because the contract itself performs Consume, a consuming body that does
nothing is not a contract violation. Conversely, a Borrow contract whose body
transfers caller ownership is invalid.

## 17. Ownership and cleanup transfer

For each live owned `V` on every concrete path, at every sequencing point,
exactly one of these is true:

1. exactly one active cleanup-responsibility carrier exists;
2. responsibility is within one explicit atomic/structured transfer;
3. responsibility is staged or handed off to another frozen authority; or
4. `V`'s lifetime has legally ended.

Zero responsibility while `V` remains live and two active cleanup owners are
both invalid. A borrowed parameter is never a cleanup owner merely because it
has a current value.

The Consume transition is one structured transaction over authority facts,
not a transactional call over program effects:

```text
before: Bc -> V, caller cleanup(V)
entry:  Bc -> moved, Bp[i] -> V, callee cleanup(V)
```

Normal/abrupt callee exit must then do exactly one of:

- clean `V` in the callee;
- transfer/stage `V` into an owned result or another authorized owner; or
- preserve responsibility in the applicable abrupt/failure authority.

If the function returns the consumed parameter by Move, the identity chain is
`caller V -> callee V -> result V`; no new ValueInstance is created. Step 230
staging performs the callee-to-result handoff. If the function consumes `V`
but returns an independent Copy/derived result `Vr`, callee cleanup still
retires `V`, and `Vr` has its own identity/responsibility.

## 18. Escape and NoEscape

Escape is not Access and not ownership. The existing CCIR already gives v0 a
more precise representation than a flat `Escape` enum:

- result-carried borrowing is `ResultRelation` plus `LifetimeDependency`;
- callee-retained access after return is `CapabilityRetention` plus a
  `RetirementAnchor`;
- absence of either relation is NoEscape for that channel.

NoEscape means no borrow/reference/capability derived from the parameter
survives the call boundary. It does not mean NoRead, NoMutation, NoAlias,
NoPanic, or ownership transfer. `MayEscape` is a conservative public may
envelope: a body may retain nothing, but every retaining path must fit the
declared ceiling. Declared NoEscape plus any actual escape path is a contract
violation.

Closure capture, global/static storage, caller-visible aggregates beyond the
result, and an unbounded retirement anchor remain unavailable. They must not
be smuggled through `ResultRelation::Unspecified`. A future feature must add a
real contract entity/retirement authority.

## 19. Result ownership and relation

Step 236 reuses, and does not redefine, these Step 230/CCIR facts:

| Result | Ownership | Relation | Identity/lifetime consequence |
|---|---|---|---|
| independent computation | Owned | `SemanticallyIndependent` | caller receives an owned result identity; arguments unchanged absent Mutate/Consume |
| consumed pass-through | Owned | `SameValueInstanceAsParameter(Pi)` | valid only for consumed `Pi`; Move preserves V |
| whole borrowed value | Borrowed | `SameValueInstanceAsParameter(Pi)` | caller must retain `Pi`; result lifetime depends on it |
| derived view | Borrowed | `ViewOfParameter(Pi)` | caller must retain `Pi`; result lifetime depends on it |
| nonuniform precise paths | exact ownership, public `Unspecified` relation where valid | `Unspecified` | not analysis Unknown; no invented alias guarantee |
| missing/incomplete proof | unavailable analysis | none | reject/projection gap; never assume independent |

Owned, Borrowed, SameValue, View, Copy, and Move are not synonyms. An owned
result can be a Move-preserved argument identity or an independent Copy/new
identity. A borrowed result cannot be semantically independent in current
CCIR and cannot originate from a local or consumed parameter root.

One precise result relation names one positional parameter in v0. Step 230 can
already carry multiple lifetime roots for nonuniform borrowed exits, but a
single result aliasing multiple arguments as one composite view is not a v0
precise relation. Such a feature is deferred rather than represented by a
general graph.

## 20. Borrowed-result lifetime

For `result = view_of(argument Pi)`:

```text
Lifetime(result) <= Lifetime(the caller-retained source of Pi)
```

The relation uses `ContractParameterIndex`, never parameter spelling. It does
not create lifetime privilege. A local root is an invalid borrowed escape; an
unknown provenance is unavailable; a consumed root cannot support a borrowed
result under current CCIR.

Consequently, a borrowed result from an owned temporary such as
`view(make_vector())` cannot outlive that temporary's full-expression cleanup
boundary. If the result is demanded beyond that point, the call is rejected
with a lifetime violation. No hidden clone or lifetime extension is allowed.

## 21. Alias topology and same-value arguments

The inherited `TopologyEffect` means `ContentOnly`, logical shape change, and
storage replacement, represented today by `ShapePermission` and
`StoragePermission`. It is not a noalias declaration.

v0 has no parameter-pair NoAlias promise. Argument relations are determined
by ValueInstance/alias provenance, not BindingId spelling. Two different
bindings can still name or view the same `V`; two equal spellings can denote
different values at different sequencing points.

For the same live `V`, the boundary matrix is:

| Slot pair | Same V | Distinct V | Rule |
|---|---|---|---|
| Read / Read | legal | legal | shared observation |
| Read / Mutate | legal | legal | Read observes sequential mutations when executed later |
| Mutate / Read | legal | legal | same as above, ordered by callee execution |
| Mutate / Mutate | legal | legal | overlapping mutation is deterministic, not exclusive |
| Consume / Read | legal with lifetime checks | legal | one callee owner plus a call-bounded nonowning alias |
| Read / Consume | legal with lifetime checks | legal | argument order does not change atomic boundary ownership |
| Consume / Mutate | legal with lifetime checks | legal | one owner plus mutable alias; no caller owner remains |
| Mutate / Consume | legal with lifetime checks | legal | symmetric ownership rule, sequential access |
| Consume / Consume | **illegal** | legal | same V cannot transfer into two owning parameter carriers |

“With lifetime checks” means the nonowning alias cannot be used after the
consuming owner has retired/transferred `V`, and it cannot escape the call.
The owner may rebind only after old `V` is cleaned/transferred/staged; any
remaining alias use then becomes a lifetime violation. The current production
does not yet implement this proof, but the language semantics is closed.

Consume plus alias is not hidden destruction: transfer occurs at entry, while
destruction may occur later. Exactly one consuming slot owns cleanup. A
borrowed result from that consumed `V` remains invalid; an owned same-value
pass-through result is valid.

`CallerRetains` is a positional statement that this slot performs no
ownership transfer. If its actual argument aliases a value transferred by a
different Consume slot, the one global transfer still wins: the non-consuming
slot becomes a callee call-bounded alias, not a second caller owner. Every
caller binding/view rooted in that V expires on the continuation. Call-site
substitution must also reject a `ViewOf`/`SameValue` borrowed result or a
capability retention whose nominal source slot actually aliases the consumed
V. An owned pass-through result may re-establish ownership, but v0 does not
silently rebase old caller aliases; the caller must form new aliases from the
result.

Within the callee:

```duj
# a and b initially alias V
mutate!(a)
read(b)       # sees the mutation

a = new_value
read(b)       # still reads old V if it remains live; a now names another V
```

Parameter rebinding never rewrites the other parameter binding.

## 22. Parameter rebinding and local ownership

For an ordinary borrowed parameter:

```duj
function f(x: VectorFloat64)
    x = make_vector()
end
```

entry gives callee `Bp[x] -> borrow(Vcaller)`. Assignment resolves to `Bp[x]`,
drops that borrow relation without cleaning `Vcaller`, and makes `Bp[x]` the
local owner of the new RHS value. Caller `Bc[x] -> Vcaller` and its cleanup
responsibility are unchanged.

The order-sensitive stress cases are:

```duj
function mutate_then_rebind(x: VectorFloat64)
    normalize!(x)       # mutates caller V
    x = make_vector()   # local rebind only
end

function rebind_then_mutate(x: VectorFloat64)
    x = make_vector()   # local rebind first
    normalize!(x)       # mutates new local V, not caller V
end
```

For a consuming parameter, entry makes `Bp[x]` the owner of caller `V`.
Rebinding remains local, but canonical overwrite must retire or transfer the
old owned `V` exactly once before installing the new value.

Conditional ordinary rebind has this callee-local join:

```text
borrowed original path join locally-owned replacement path = MaybeOwned Bp
```

It does **not** make caller ownership MaybeOwned. Caller `Bc` remains the
unconditional owner of its original `V` on both paths. Step 235's
`Borrowed join Owned -> MaybeOwned` attachment exists solely to guard cleanup
of the callee parameter's current carrier.

## 23. Conditional effects: capability, may, must, and exact facts

One boolean is not a sound summary for every dimension:

| Dimension | Contract meaning | Branch composition | Implementation check |
|---|---|---|---|
| Read | access ceiling / guaranteed no mutation through capability | Read join Read = Read | any mutation rejects |
| Mutate | may mutate | Read join Mutate = Mutate | body may perform zero mutations |
| Consume | guaranteed boundary transfer | no branch join; fixed before body | body use is irrelevant; Borrow body cannot steal ownership |
| NoEscape / retention | may-retention ceiling; absence is guarantee | any escape path yields retention/MayEscape | NoEscape body escape rejects |
| result ownership/relation | exact on every normal result path or explicit conservative envelope | Step 230 evidence join | body must fit declared relation |
| MayDiverge | may-effect | OR across all reachable paths/calls | NoDivergence/NoPanic contract rejects observed path |
| AlwaysDiverges | must/no-normal fact | only when complete analysis has no normal exit | cannot be inferred from one branch |

Thus:

```duj
if flag
    mutate!(x)
end
```

summarizes `MayMutate`; caller availability is unchanged. A path-dependent
Consume is rejected as a body design under v0 because the boundary contract
already decided transfer. Conditional escape conservatively publishes the
may-retention/result-lifetime relation.

Effect join is axis-specific and is not Step 235's binding-state join. For a
body containing `g(x)` where `g` may mutate followed by Read-only `h(x)`, the
enclosing parameter summary is MayMutate. Loops do not count mutations; zero
or more mutations still summarizes MayMutate. Effects on diverging paths are
included because mutation-before-divergence is observable on abrupt behavior
and is not rolled back.

Declared contracts are permission envelopes, while body analysis is evidence:

- declared Read + observed Mutate: reject;
- declared Mutate + observed none: valid;
- declared NoEscape + observed retention: reject;
- declared MayEscape + observed none: valid;
- declared independent owned result + borrowed parameter result: reject.

## 24. Completion and divergence

`SourceFlowCallCompletion::{Normal,Diverges,Unavailable,Invalid}` is a useful
Step-235 adapter, not the canonical completion constitution. It cannot express
a callable with both a normal and a diverging path. The canonical contract
must retain separate facts:

```text
normal continuation: MayReturn or NoNormalReturn
divergence envelope: NoDivergence or MayDiverge
```

Complete body evidence may additionally prove AlwaysDiverges as
`NoNormalReturn + MayDiverge`. Unknown/incomplete knowledge is neither of
these semantic promises and makes call effects unavailable.

Arguments are evaluated before boundary entry. If argument `h(y)` diverges,
the outer call never consumes anything, but effects of earlier `g(x)` and
cleanup of earlier temporaries remain. If the callee mutates and then
diverges, mutation remains; a function call is not a transaction. On a
proven-diverging call the caller has `NoNormalFlow`; its abrupt environment
already includes completed argument effects and entry transfers.

Cleanup on divergence follows the applicable structured abrupt/termination
authority. Step 236 requires responsibility never to be lost or duplicated,
but does not invent exception unwinding or failure atomicity. `panic()` and
future structured propagation are not exceptions unless a later authority
says so.

The callee's `return` is consumed by its own result authority. Its break and
continue are consumed by its own resolved loops. None becomes a Step-235
abrupt edge in the caller.

## 25. Calls inside structured control flow

Once a resolved callable has one canonical summary, call application is the
ordinary expression transfer used everywhere:

- in an `if` condition, apply argument/boundary effects before branching;
- at a `while` condition, apply them on every loop-head evaluation before
  true/false routing;
- in `for item in make_iterable(x)`, apply iterable-call effects before the
  binder is introduced, preserving Step 233;
- inside a branch, effects contribute only to that branch before Step 235
  joins caller binding facts;
- a divergence contributes only the abrupt route and no normal predecessor.

For a loop condition, the transfer participates in the fixed-point equation:

```text
ConditionSummary(Hn) -> true-state into body, false-state into loop exit
```

A consuming condition can therefore move a binding at each reached
evaluation and will usually make a later iteration illegal unless the body
reinitializes it. No special loop exemption exists.

Nested calls compose inside-out, left-to-right:

```duj
f(g(x), h(y))
```

Evaluate/apply `g`, retain its result temporary; then evaluate/apply `h`; then
validate and establish `f`'s boundary; then run `f`; then stage its result and
retire remaining temporaries. The expected outer result type never selects
which callable or overload was resolved; return type remains outside dispatch.

## 26. Temporaries

An owned temporary has a real ValueInstance and exactly one temporary cleanup
carrier even if it has no user-visible BindingId.

- Owned temporary -> Read/Mutate: caller-side temporary ownership remains
  through the call; cleanup occurs after call-bounded borrows retire at the
  full-expression boundary.
- Owned temporary -> Consume: responsibility transfers at outer call entry;
  the caller performs no duplicate cleanup.
- Earlier temporary + later argument divergence: outer boundary was not
  reached, so the earlier temporary is cleaned on the argument-evaluation
  abrupt path.
- Borrowed result from a temporary: it cannot survive the temporary cleanup
  point; demanded escape is a lifetime violation.
- Inner owned result used as an outer Read argument: inner result staging
  creates the temporary owner; outer call borrows; temporary cleanup follows.
- Inner owned result used as an outer Consume argument: inner caller/boundary
  responsibility immediately transfers to the outer callee at the outer
  boundary.

A discarded call result is still produced and must be cleaned if owned. A
call that diverges after mutation does not undo either mutation or prior
temporary creation.

## 27. Recursion and inference boundary

Recommendation:

| Callable class | v0 summary source | Rule |
|---|---|---|
| private, nonrecursive, acyclic | complete body inference may produce the canonical summary | incomplete proof is unavailable; declared contract may bound/check it |
| public/exported | explicit stable contract for ownership, escape, result/lifetime, topology, and completion envelope; complete inference may verify or fill only dimensions explicitly authorized by Step 227 policy | accidental current body behavior cannot silently become the public promise |
| direct recursive, public or private | explicit/provisional contract required before body analysis | recursive calls consume that contract; body is checked against it; no v0 interprocedural fixed point |
| mutual recursion | deferred if unsupported by current lexical/source system | no speculative solver |
| external | validated declaration/bridge must supply the same canonical contract | missing dimension is unavailable, never pure |

Boundary Consume makes recursive ownership semantics simple: every recursive
call transfers at that call entry. A frame cannot continue using its moved
source unless it retained a separate legal alias. Read and Mutate recursion
use the declared ceiling without circular inference.

The explicit recursive rule is conservative and deterministic. A future
whole-program fixed point can be added as an inference optimization without
changing caller-visible semantics.

## 28. Internal and external canonical authority

### Recommended authority owner

The unique future source of truth is the **semantics-owned canonical callable
contract attached to a resolved callable identity**. It should reuse and
extend the existing `CanonicalFunctionContract`/CCIR vocabulary, not create a
fourth independent enum family.

Architecture decision: the callable contract is conceptually the semantic
object from which public CCIR is serialized and from which private call-site
facts are consumed. Existing `CanonicalFunctionContractView` is the preferred
core; it needs a canonical completion projection and resolved signature/type
association, not a parallel `SourceCallEffect` authority. Step 230 result
evidence and body access/inference remain upstream producers; they do not
become competing contracts.

```text
Internal DualJ callable
  explicit contract + complete body evidence
                    \
                     -> validated canonical callable contract
                    /
External declaration/bridge
                              |
                              +-> public CCIR serialization/fingerprint
                              +-> call-site application projection
                              +-> source flow/result projections
```

The call-site query takes a resolved callable identity and argument types. It
must not resolve by name string, parameter spelling, expected result type, or
backend symbol. Dispatch remains whatever the current resolved-callable layer
supports; Step 236 does not design Julia multiple dispatch.

### Minimal v0 conceptual payload

```text
ResolvedCallableContract =
  resolved identity + parameter/result types +
  per positional parameter:
    BoundaryOwnership
    retained AccessPermission when caller retains
    ShapePermission
    StoragePermission
  ResultOwnership + ResultRelation
  LifetimeDependencies + CapabilityRetentions
  completion envelope
  existing observable semantics where proved
```

This is an orthogonal product, not a flat per-parameter enum and not a general
graph/effect algebra.

| Representation alternative | Assessment |
|---|---|
| flat Read/Mutate/Consume/Escape enum | rejects: conflates access, transfer, and lifetime; causes impossible state explosion |
| orthogonal product of existing axes | **recommended**: finite, validates cross-axis constraints, matches CCIR |
| general effect/alias graph | rejects for v0: unnecessary complexity, unstable public path structure, invites global/IO/capture scope creep |

The caller receives a stable summary, never the callee CFG. Branch/path detail
is joined into may ceilings, exact result facts, and boundary transfers before
publication.

## 29. SourceControlFlowAnalysis integration law

The future application pipeline is:

```text
SourceSyntax + SourceLexicalResolution
    -> ResolvedCallable
    -> CanonicalCallableContract
    -> CallSiteApplication
         1. evaluate arguments left-to-right
         2. validate types, positions, transfer uniqueness, lifetimes
         3. establish parameter value/access relations
         4. update caller availability and cleanup for Consume
         5. expose result ownership/relation/lifetime
         6. route normal/diverging completion
    -> SourceControlFlowAnalysis
    -> SourceResultProducer
    -> Step 230 result staging/projection where applicable
```

`SourceFlowCallResolution` should become a lossy consumer projection or be
replaced by call-site application. `SourceExternal*` should adapt into the
canonical contract and then disappear as independent semantics. The test-only
injected authority remains useful for isolated flow tests, but production
internal calls must not depend on fake summaries.

Unknown contract knowledge returns typed unavailable. Invalid arity/type or a
malformed/contradictory contract returns invalid. Neither path supplies Read,
NoEscape, independent result, normal completion, or any other permission.

## 30. Public contract stability

Public source semantics includes more than binary ABI. A machine calling
convention can remain unchanged while caller ownership, mutation, lifetime,
or reachability changes. Therefore:

```text
ABI-compatible != source-semantic-contract-compatible
```

The stable public contract includes:

- positional parameter identity and boundary ownership;
- caller-retained Read/Mutate ceiling;
- shape/storage topology permissions;
- result ownership and result relation;
- lifetime dependencies and capability retention/escape;
- completion/divergence envelope;
- existing observable/numeric fields where part of CCIR.

Parameter spelling, body CFG, mutation count, allocation strategy, physical
address, backend attributes, representation/layout, and policy choices are
not public call facts.

### Compatibility matrix

Compatibility is directional: old contract -> new contract, viewed from code
that was legal and semantically justified under the old promise.

| Old | New | Compatible? | Reason |
|---|---|---:|---|
| Read | Read | yes | same ceiling |
| Read | Mutate | **no** | new caller-visible mutation |
| Mutate | Read | yes | narrows permission; existing CCIR rule |
| Borrow/CallerRetains | Consume | **no** | caller becomes moved and loses cleanup |
| Consume | Borrow/CallerRetains | **no** | existing CCIR treats ownership direction exact; callers may rely on transfer/cleanup |
| NoEscape | MayEscape/retention | **no** | new lifetime obligation and retained capability |
| MayEscape | NoEscape | yes | narrows capability retention |
| IndependentOwned | BorrowedFromArg | **no** | changes cleanup, relation, and lifetime |
| BorrowedFromArg | IndependentOwned | **no in CCIR v0** | ownership categories are conservatively exact even though lifetime burden is removed |
| precise relation | different precise relation | **no** | caller-visible identity/lifetime promise changed |
| Unspecified relation | precise valid relation | yes | strengthens public knowledge |
| precise relation | Unspecified | **no** | loses a guarantee |
| NormalOnly | MayDiverge | **no** | adds caller-observable absence of normal completion |
| MayDiverge | NormalOnly | yes | narrows behavior, matching MayPanic -> NoPanic direction |
| AlwaysDiverges | may return normally | **no** | code previously proven unreachable can become reachable |
| MayChangeShape | ShapeStable | yes | narrows topology effect |
| ShapeStable | MayChangeShape | **no** | new caller-visible shape mutation |
| parameter spelling renamed | spelling renamed, same position | yes | contract identity is positional |

Read/Mutate, NoEscape/retention, and MayDiverge are upper bounds. Consume is a
guaranteed entry transition. Result ownership/relation is exact on normal
results. This distinction prevents “implementation got stronger” from being
misapplied across unlike axes.

## 31. Self-host compiler pressure test

| Compiler-style call | Natural v0 contract | Assessment |
|---|---|---|
| `parse(tokens)` | Read tokens; independent owned AST; MayDiagnostic as future observable, no argument Consume | GREEN; repeated inspection natural |
| `resolve(ast, symbols)` | Read AST/map, Mutate diagnostics/table only where declared; independent owned result | GREEN |
| `emitDiagnostic(diags, d)` | Mutate `diags`, Read `d`, NoEscape unless stored by design | GREEN; no exclusivity needed |
| `append(vector, value)` | Mutate vector; ordinary Read value by default, explicit Consume only for ownership-taking container element semantics | GREEN |
| `lookup(map, key)` | Read/Read; borrowed view result tied to map if returned | GREEN; lifetime is positional |
| `format(span)` | Read; independent owned result | GREEN |
| `readFile(path)` | Read path; independent owned bytes; IO extension already has CCIR position but producer deferred | YELLOW implementation, no semantic conflict |
| recursive parser | explicit recursive contract, usually Read/Mutate and NoEscape | GREEN; avoids circular inference |

Ordinary compiler code is not forced to spell borrow/move/lifetime ceremony.
Explicit Consume is reserved for an actual ownership-taking boundary.

## 32. Theoretical-physics pressure test

| Scientific call | Contract | Consequence |
|---|---|---|
| `expectation(H, psi)` | Read/Read; independent scalar result | `H` and `psi` remain live; no clones |
| `normalize!(psi)` | Mutate; NoEscape | same BindingId and ValueInstance, caller cleanup retained, contents changed |
| `apply(H, psi)` | Read/Read; independent owned state | arguments unchanged |
| `evolve!(psi, H, dt)` | Mutate/Read/Read | deterministic in-place update, no exclusive assumption |
| `evolve(H, psi, dt)` | Read/Read/Read; independent owned state | functional form remains light |
| `copy_state(psi)` | Read; independent owned Copy/result identity | explicit semantic copy operation, not call-entry copy |
| `measure(state)` | Read; independent result; MayMutate only if measurement semantics explicitly says so | name alone gives no purity |
| `solver(A, b)` | Read/Read; independent owned result | ordinary numerical code has no ownership ceremony |
| `f(psi, psi)` with two Mutate slots | allowed | callee sequence defines observations |

There is no RED pressure. The model supports the central sequence naturally:

```duj
psi = make_state()
energy = expectation(H, psi)
normalize!(psi)
energy2 = expectation(H, psi)
```

## 33. Quantity-symbol neutrality

`x`, `\\psi`, `\\Sigma`, `\\pi`, and `\\hbar` use exactly the same call laws once
lexical resolution produces their BindingIds. Quantity spelling changes no
access, ownership, escape, alias, cleanup, result, or completion fact.
`\\pi` and `\\hbar` have no builtin constant or physical meaning. If declared as
variables, they are ordinary argument values.

## 34. Required adversarial source/semantic matrix

Notation used below:

- `Bx:V1/Ox` means caller binding `Bx` names `V1` and is its owner/cleanup
  carrier; `/b` means nonowning borrow; `T1:Vt/Ot` is an owned temporary.
- `P0/Bp0` is positional parameter 0 and its distinct callee BindingId.
- `R`, `M`, and `C` mean Read, Mutate, and Consume; `NE` means NoEscape.
- `borrow(V)` means boundary relation without transfer; `xfer(V)` means
  atomic entry ownership/cleanup transfer.
- “post/cleanup” always describes the caller normal continuation; abrupt
  consequences are stated explicitly.

Every row supplies caller BindingIds/relevant ValueInstances and pre-call
ownership; positional parameter/access contract; argument evaluation and
boundary action; callee-local state; result relation; caller post-state and
cleanup; and legality/diagnostic.

| # / case | Caller IDs, values, pre-ownership | Parameter identity / contract | Evaluation and boundary | Callee-local state | Result relation | Caller post / cleanup | Verdict |
|---|---|---|---|---|---|---|---|
| 1 scalar Read | `Bx:V1/Ox` Int64 | `P0/Bp0:R,NE` | eval Bx left-to-right; `borrow(V1)`, no Copy/Move at entry | Bp0 observes V1; rebind would be local | independent owned scalar if function computes one | Bx still V1/Ox; no cleanup-required scalar | legal |
| 2 vector ordinary Read | `Bv:V1/Ov` | `P0/Bp0:R,NE` | `borrow(V1)`; Vector assignment mode ignored | Bp0 observes V1 | Unit/independent as declared | Bv live, Ov remains unique cleanup | legal; second Read call legal |
| 3 vector Mutate | `Bv:V1/Ov` | `P0/Bp0:M,NE` | `borrow(V1)`, grant mutation | Bp0 mutates same V1 | independent/Unit | Bv->V1/Ov; contents may change | legal; no noalias |
| 4 parameter local rebind | `Bv:V1/Ov` | `P0/Bp0:R` | borrow V1 | Bp0 rebinds to new local V2/O2; old borrow dropped | Unit | Bv->V1/Ov unchanged; O2 cleaned locally | legal |
| 5 mutate then rebind | `Bv:V1/Ov` | `P0/Bp0:M` | borrow V1 | mutate V1, then Bp0->V2/O2 | Unit | Bv->same mutated V1/Ov; V2 cleaned | legal |
| 6 rebind then mutate | `Bv:V1/Ov` | `P0/Bp0:M` ceiling | borrow V1 | Bp0->V2/O2 first; mutate V2 | Unit | Bv->unmodified V1/Ov | legal; observed caller effect may be Read-only but contract remains M |
| 7 `f(v,v)` Read/Read | `Bv:V1/Ov` twice | `P0/Bp0:R`, `P1/Bp1:R` | evaluate V1 twice, then two borrows | Bp0 and Bp1 alias V1 | declared result | Bv live/Ov | legal |
| 8 Read/Mutate alias | `Bv:V1/Ov` twice | `P0:R`, `P1:M` | two borrows; second has mutation ceiling | Bp0/Bp1 alias; sequential reads see prior mutation | declared result | same V1/Ov, contents may change | legal |
| 9 Mutate/Mutate alias | `Bv:V1/Ov` twice | `P0:M`, `P1:M` | two mutable capabilities, no transfer | both alias V1; body order determines value | declared result | same V1/Ov, contents may change | legal; no exclusivity |
| 10 proposed Consume/Read alias | `Bv:V1/Ov` twice | `P0:C`, `P1:R,NE` | evaluate both while caller owns; one `xfer(V1)` plus alias | Bp0 owns O1; Bp1 borrows V1 while live | owned same-V pass-through or independent; never borrowed-from-consumed | Bv moved; all caller aliases rooted at V1 expire; no caller cleanup | legal with alias lifetime proof |
| 11 Consume/Consume alias | `Bv:V1/Ov` twice | `P0:C`, `P1:C` | validation detects duplicate V in transfer set before transfer | no callee entry | none | static invalid call; caller state is not partially transferred | `AliasConsumeConflict` |
| 12 owned temporary to Read | `T1:Vt/Ot`, no Bc | `P0:R,NE` | create T1; borrow Vt | Bp0 observes Vt | independent/Unit | on return retire borrow then Ot cleans Vt | legal |
| 13 owned temporary to Consume | `T1:Vt/Ot` | `P0:C` | create T1; entry xfers Vt/Ot | Bp0 owns Vt | any valid owned result | caller has no Ot; callee/result cleans | legal |
| 14 borrowed result from caller local | `Bv:V1/Ov` | `P0:R`; result escape declared | borrow V1 | Bp0 observes V1 | Borrowed ViewOf(P0), dependency result<=P0 | Bv/Ov retained; result valid no longer than V1 | legal with explicit relation/dependency |
| 15 borrowed result from temporary | `T1:Vt/Ot` | `P0:R` | borrow Vt | result view rooted at Vt | Borrowed ViewOf(P0) | Ot must clean at full-expression; escaping result would outlive root | lifetime violation if demanded beyond boundary |
| 16 independent owned result | `Bx:V1/Ox` | `P0:R` | borrow V1 | computes fresh V2/O2 | Owned Independent | Bx/Ox unchanged; caller adopts O2 | legal |
| 17 pass-through owned result | `Bv:V1/Ov` | `P0:C` | entry xfer V1/Ov | Bp0 owns V1 then stages it | Owned SameValue(P0) | Bv moved; caller result carrier owns same V1 | legal; Move identity preserved |
| 18 conditional mutation | `Bv:V1/Ov`, `Bf:Vf` | `P0:M`, `P1:R` | borrow both | one path mutates V1 | declared result | Bv live/Ov; contents may be old or mutated | legal; summary MayMutate |
| 19 conditional consume | `Bv:V1/Ov` | proposed body-path C | arguments ordinary | one path would steal V1 | none/varies | would require caller MaybeMoved correlated to callee CFG | illegal v0; contract must C at entry or Borrow always |
| 20 conditional escape | `Bv:V1/Ov` | `P0:R,MayEscape` | borrow | one path retains capability with valid anchor | declared result/retention | caller lifetime obligation follows conservative retention | legal only under MayEscape; NoEscape rejects |
| 21 one branch diverges | `Bx:V1/Ox` | `P0:R` | borrow | normal branch produces; other diverges | exact on normal branch | normal: Bx unchanged; abrupt records same prior effects | legal; completion MayDiverge |
| 22 both branches diverge | `Bx:V1/Ox` | `P0:R` | borrow | no normal result paths | none; AllDiverging evidence | no normal caller state; abrupt responsibility routed | legal only with explicit result/completion authority as required |
| 23 mutate then diverge | `Bv:V1/Ov` | `P0:M` | borrow | mutate V1 then diverge | none | no normal state; abrupt world observes mutation; Ov remains unique unless termination retires lifetime | legal; no rollback |
| 24 nested call | `Bx:V1/Ox`, `By:V2/Oy` | inner and outer positional contracts | fully apply inner first; retain result temp; then next arg/outer boundary | distinct callable frames/Bp sets | inner relation feeds outer argument relation | cleanup follows nested ownership chain | legal when every summary known |
| 25 `g(x)` as argument | `Bx:V1/Ox` | `g.P0:M`; outer `f.P0:R` | apply g mutation, obtain V2 temp, then outer borrow | outer Bp observes V2 | outer declared | Bx still V1/Ox but possibly mutated; V2 cleaned after outer | legal |
| 26 `h(y)` diverges after earlier temp | `By:V1/Oy`; earlier `T1:Vt/Ot` | outer slots; h MayDiverge | T1 created; h diverges; outer boundary not reached | outer frame not entered | none | Ot cleaned on argument abrupt route; By per h effects | legal divergence; lost-temp cleanup is invalid implementation |
| 27 call in if condition | `Bx:V1/Ox` | condition callable contract | evaluate/apply call before branch | callee frame ends; Bool result drives arms | owned/copy Bool | both arms start from post-call state; cleanup/result handled | legal; ignored effects would be bug |
| 28 call in while condition | `Bv:V1/Ov` | e.g. `P0:M`, MayDiverge | apply at each loop head | repeated mutation follows loop sequence | Bool each normal evaluation | fixed point includes effects; divergence has no exit predecessor | legal under Step-235 transfer law |
| 29 call in iterable | `Bxs:V1/Oxs` | make-iterator `P0:R` | call before item binder introduction | iterator/result then binder | declared iterable result | Bxs unchanged; temp/result cleanup explicit | legal; binder cannot affect call |
| 30 parameter conditional rebind | caller `Bv:V1/Ov` | `P0/Bp0:R` | borrow V1 | paths: Bp0 borrow V1 or Bp0->V2/O2; join MaybeOwned | typically Unit | caller always Bv->V1/Ov; guarded local cleanup only on owned path | legal |
| 31 MaybeOwned read | caller as #30 | same P0 | post-branch callee read of definitely-present current Bp0 | reads V1 or V2 by path | declared result | caller ownership never Maybe; O2 guarded cleanup | legal when availability definite |
| 32 MaybeOwned return attempt | caller as #30 | same P0 | same boundary | return current Bp0 whose ownership is Borrowed or Owned by path | nonuniform ownership without authorized uniform contract | caller unchanged; staging cannot guess path | `ResultTransferUnavailable` / contract violation |
| 33 recursive Read | `Bv:V1/Ov` | explicit recursive `P0:R,NE` | each recursive call borrows current V1 | fresh Bp per frame; same V may be observed | declared exact result | caller V1/Ov retained through recursion | legal with explicit contract |
| 34 recursive Mutate | `Bv:V1/Ov` | explicit recursive `P0:M,NE` | borrow at each entry | frames may mutate same V sequentially | declared result | caller same V/Ov, contents changed | legal; no fixed-point inference required |
| 35 recursive Consume | `Bv:V1/Ov` | explicit `P0:C` | outer entry transfers; recursive entry transfers from current owning carrier | each transfer leaves prior frame carrier moved; one owner at a time | owned pass-through or independent | original Bv moved; final owner cleans/returns | legal if body obeys moves; use-after-transfer invalid |
| 36 public Read -> Mutate | caller assumptions Read | same P0 position | version change only | new body may mutate | same nominal type/result | old caller can observe new changes | breaking contract |
| 37 public Mutate -> Read | caller allowed mutation | same P0 | version narrows ceiling | new body cannot mutate | same result | ownership/lifetime unchanged | compatible |
| 38 NoEscape -> MayEscape | caller lifetime ended at call | same P0 | new retention/result dependency | capability may survive | possibly same nominal result type | old lifetime schedule unsound | breaking |
| 39 MayEscape -> NoEscape | caller already preserved lifetime | same P0 | removes retention | none survives | strengthened result/retention | old callers remain legal | compatible |
| 40 Borrow -> Consume | `Bv:V1/Ov` expected live | same P0 | new version xfers at entry | callee owner instead of borrow | may even keep same result type | Bv now moved, cleanup changed | breaking |
| 41 independent -> borrowed result | args caller-owned | result contract changes | same argument eval | callee returns alias instead of fresh owner | Borrowed FromArg vs Owned Independent | new lifetime dependency and cleanup behavior | breaking |
| 42 parameter rename | same argument states | `P0` unchanged; `x` -> `state` | no semantic change | Bp spelling changes only | same | same | compatible |
| 43 two bindings, same ValueInstance | `Ba:V1/Oa`, `Bb:V1/b` (legal alias) | any non-double-C pair | compare ValueInstance/provenance, not names | alias behavior follows matrix | declared relation names slot, not binding | Oa remains owner for R/M; if one C, Oa transfers and Bb expires after call | legal subject to matrix/lifetime |
| 44 branch-local argument | outer `Bf`; arm local `Bt:Vt/Ot` | call P0:R in that arm | create/call only on reached arm | Bp borrows Vt in call | result cannot borrow past Bt scope unless lifetime fits | Ot cleans at arm exit; no binding escapes join | legal local call; escaping borrow rejected |
| 45 quantity variable argument | `Bpsi:V1/O1` from declared `\\psi` | P0:R/M/C as ordinary | lexical ID then normal rule | no quantity-special carrier | ordinary relation | ordinary post/cleanup | legal exactly like `x` |
| 46 `\\pi` ordinary argument | `Bpi:V1` declared variable | P0:R | borrow; no builtin constant substitution | ordinary Bp | ordinary | Bpi unchanged | legal; undeclared remains lexical error |
| 47 caller after callee rebind | `Bv:V1/Ov` | P0:R or M | borrow V1 | Bp rebinds V2 | Unit/independent | `use(v)` sees V1 (possibly mutated only if M action preceded rebind); Ov intact | legal; theorem certificate |
| 48 caller cleanup after Read | `Bv:V1/Ov` | P0:R | no transfer | Bp never owns cleanup | any nonborrow escape per contract | caller Ov remains and cleans exactly once | legal; callee cleanup would be double-owner bug |
| 49 caller cleanup after Consume | `Bv:V1/Ov` | P0:C | atomic xfer Ov -> Op | Bp owns/stages/cleans V1 | declared | caller has no Ov and Bv moved | legal; caller cleanup would double-clean |
| 50 returned owned V after pass-through | `Bv:V1/Ov` | P0:C | caller->callee xfer | Bp stages same V1 before local cleanup | Owned SameValue(P0) | result carrier adopts V1/Oresult; Bv moved | legal; exactly one carrier throughout |
| 51 `\\Sigma` alias mutation | `BS:V1/O1` passed twice | P0:M, P1:R | two borrows | sequential alias semantics | declared | same V1/O1 | legal, symbol-neutral |
| 52 `\\hbar` independent result | `Bh:V1` declared scalar | P0:R | borrow | compute fresh V2 | Owned Independent | Bh unchanged; result owns V2 as applicable | legal, no physical builtin |
| 53 Consume + Mutate through different bindings | `Ba:V1/Oa`, `Bb:V1/b` | P0:C, P1:M | one atomic xfer plus mutable alias | Op sole owner; Bp1 may mutate while V1 live | no borrowed result/retention rooted in either actual alias | Ba moved, Bb expired, no caller cleanup | legal with lifetime proof |
| 54 Consume then independent result | `Bv:V1/Ov` | P0:C | xfer V1 | callee cleans V1, computes V2 | Owned Independent | Bv moved; caller owns V2 only | legal; V1/V2 responsibilities distinct |

## 35. Dirty-work composition rules

These rules are intended to be executable/checkable by future production:

1. Resolve callable identity before effect application; expected result type
   never participates.
2. Evaluate argument `i+1` only from argument `i`'s normal post-state.
3. Do not perform any outer Consume until all arguments finish normally.
4. Validate duplicate transfer of the same ValueInstance before changing any
   caller state.
5. Establish one fresh parameter BindingId per positional slot.
6. Ordinary Read/Mutate establishes a call-bounded relation to the existing
   argument ValueInstance; no automatic Copy, Move, or clone.
7. Read preserves caller binding/value/owner/cleanup and forbids mutation
   through that capability.
8. Mutate preserves caller binding/value/owner/cleanup and may change logical
   contents, shape, or storage only to their separate ceilings.
9. Consume moves the same ValueInstance and its one cleanup responsibility at
   boundary entry and invalidates the caller source binding.
10. Parameter assignment targets only the callee BindingId. Dropping a borrow
    does not clean; overwriting an owner must retire/transfer/stage first.
11. Multiple borrowed parameter aliases are legal; callee sequential order is
    observable. No noalias fact is emitted.
12. One consuming owner may coexist with call-bounded aliases while the value
    is live; two consuming owners for one V are invalid. Caller aliases rooted
    in the transferred V expire, and nominally borrowed result/retention slots
    are revalidated against actual alias substitution.
13. Borrowed results require a precise caller-retained parameter lifetime
    source. Local, consumed, temporary-outliving, or unknown roots reject.
14. Independent owned results use Step 230 transfer/staging and do not alter
    arguments absent Mutate/Consume.
15. Divergence removes normal continuation but retains preceding effects and
    cleanup obligations on the abrupt route.
16. A public implementation effect must be a subset of its declared may
    envelope and must exactly satisfy ownership/result transition facts.
17. Unknown/incomplete authority yields typed unavailability, never a default
    permission.

## 36. Finite-model audits

The recommended parameter-pair model is finite without inventing an effect
algebra. The pair certificate enumerates `R`, `M`, and `C` for ordered slots
under two alias facts:

```text
distinct V: 9/9 pairs legal
same V:     8/9 pairs legal
sole invalid same-V pair: C/C
```

The result/ownership cross-check uses existing CCIR well-formedness laws:

- Owned + Independent: valid;
- Owned + SameValue(Pi): valid only when Pi is Consume;
- Borrowed + SameValue/View(Pi): valid only when Pi is CallerRetains and an
  explicit result lifetime dependency names Pi;
- Borrowed + Independent: invalid;
- Borrowed relation rooted in Consume: invalid;
- analysis Unknown does not become public Unspecified.

The compatibility certificate checks directional narrowing: Read->Mutate,
NoEscape->retention, NoDivergence->MayDiverge, and topology widening are
breaking; the reverse may-narrowings are compatible. Boundary ownership and
result ownership remain exact/breaking in either direction under existing
CCIR v0. A temporary, uncommitted enumerator was run and reported:

```text
STEP236_FINITE_SANITY_PASS alias_distinct=9 alias_same=8
alias_same_invalid=1 compatibility_cases=11 compatible=4 breaking=7
```

These are finite sanity certificates, not mechanized proof.

## 37. Error model

Semantic diagnostic categories must remain distinct even if final names
change:

| Category | Meaning |
|---|---|
| UnknownCallable | no resolved callable identity |
| InvalidCall | resolved target but arity/type/contract is malformed or inapplicable |
| EffectUnavailable | callable exists but required summary knowledge is incomplete |
| OwnershipTransferUnavailable | requested transfer lacks definite availability or a unique cleanup carrier |
| LifetimeViolation | borrow/result/retained capability outlives its proven root |
| ContractViolation | implementation exceeds a declared ceiling or contradicts exact result/ownership facts |
| AliasConsumeConflict | the same V would acquire two consuming owners, or an alias is used after the sole owner retires it |
| UseAfterConsume | caller or prior callee carrier is used after boundary transfer |
| ResultRelationUnavailable | result ownership/relation/provenance cannot be proved |

Unavailable is not Invalid, and Unknown is not permission. Missing summary
never falls back to Read, Pure, NoEscape, IndependentResult, or NormalOnly.

## 38. Adversarial attempt to break Step 236

| # | Attack | Verdict | Constitutional defense / remaining work |
|---:|---|---|---|
| 1 | Vector auto-moved as ordinary argument | PASS | call is not assignment; only explicit Consume transfers |
| 2 | callee rebind changes caller BindingId | PASS | Bp != Bc and assignment resolves to Bp |
| 3 | mutation creates a new ValueInstance | PASS | mutation preserves V; topology axes do not replace identity |
| 4 | caller and callee both clean consumed V | PASS | atomic transfer moves the sole responsibility |
| 5 | nobody cleans a live owned V | PASS | exactly-one invariant rejects zero-carrier live states |
| 6 | borrowed argument is cleaned by callee | PASS | borrow carries no cleanup responsibility |
| 7 | Consume + Read alias creates two owners | PASS | only Consume slot owns; Read is a bounded alias |
| 8 | Consume + Consume same V | PASS | transfer-set validation rejects before state mutation |
| 9 | Mutate silently implies noalias | PASS | all R/M alias pairs are legal; no noalias field emitted |
| 10 | argument evaluation reordered | PASS | left-to-right is frozen; boundary follows all arguments |
| 11 | later divergence loses earlier temporary cleanup | PASS | outer boundary is unreached; abrupt route retains temporary owner |
| 12 | borrowed temporary result outlives source | PASS | lifetime dependency cannot extend the temporary; reject |
| 13 | borrowed result relation is lost | PASS | ResultRelation + LifetimeDependency are canonical public facts |
| 14 | independent result falsely aliases argument | PASS | implementation must satisfy exact relation; unknown is unavailable |
| 15 | conditional Consume leaks hidden path dependence | PASS | body-conditional Consume rejected in v0 |
| 16 | public Read->Mutate silently accepted | PASS | directional compatibility is Breaking |
| 17 | NoEscape->Escape silently accepted | PASS | adding retention/dependency is Breaking |
| 18 | recursive summary circularity | PASS | recursive call requires explicit/provisional contract |
| 19 | unknown external effect assumed pure | PASS | external declaration must validate into canonical contract |
| 20 | condition call effect ignored | PASS | call application precedes branch transfer |
| 21 | iterable call effect ignored | PASS | application precedes binder introduction |
| 22 | quantity argument gets special semantics | PASS | BindingId resolution then ordinary call law |
| 23 | parameter rename changes contract | PASS | positional `ContractParameterIndex` identity |
| 24 | policy changes access/Consume | PASS | `.duj` semantic firewall |
| 25 | backend attribute becomes source authority | PASS | backend facts may only lower proved source contracts |
| 26 | scalar adapter copy is mistaken for universal call law | PASS | explicitly classified as narrow implementation artifact |
| 27 | same spelling is used as alias proof | PASS | alias reasoning uses ValueInstance/provenance |
| 28 | result type selects overload/effect contract | PASS | resolved callable precedes result use; result type not dispatch |
| 29 | consuming owner rebinds while alias is later used | PASS | alias lifetime validation rejects use after retirement |
| 30 | callee mutates then diverges and caller assumes rollback | PASS | call is nontransactional; abrupt effect remains |

No attack is RED. The production representation for call-bounded
consume-plus-alias lifetime checking is YELLOW engineering work, but the
semantic owner, cleanup carrier, and rejection point are fixed.

## 39. Production blueprint (not authorized in this gate)

A future Step 236 Production should proceed in dependency order:

1. define/extend one semantics-owned canonical completion field compatible
   with `FunctionCompletionAnalysis` and public stability;
2. create a resolved-callable contract view by reusing existing CCIR parameter,
   result, lifetime, retention, topology, and observable types;
3. validate internal explicit/body evidence into that view;
4. validate external declarations into the same view;
5. add a call-site application layer that owns left-to-right boundary
   establishment, alias transfer-set validation, temporary ownership, and
   result relation projection;
6. make `SourceControlFlowAnalysis` consume the application result rather
   than its flat hand-written enum;
7. make `SourceResultProducer` consume the same application/result facts and
   remove independent `SourceExternal*` semantic decisions;
8. support local/direct-recursive calls only when a complete explicit
   contract is available;
9. check declared contract ceilings against body evidence; and
10. retain Step 230 as the sole result staging/lifetime authority.

Possible C++ names are YELLOW. The projection relationships and semantic
owner are GREEN. No production work is permitted by this research commit.

## 40. Future test blueprint

The production campaign needs direct `.duj` fixtures:

- `call_read.duj`
- `call_mutate.duj`
- `call_rebind.duj`
- `call_alias.duj`
- `call_consume.duj`
- `call_result_relation.duj`
- `call_diverge.duj`
- `call_quantity.duj`
- `call_recursive.duj`

Required test families:

1. ordinary scalar/vector Read and repeated Read;
2. Mutate with caller BindingId/ValueInstance/cleanup invariance;
3. local rebind, mutate-then-rebind, rebind-then-mutate, and conditional
   MaybeOwned cleanup guards;
4. left-to-right nested argument evaluation and boundary-after-all-arguments;
5. owned temporary to Read/Consume, discarded result, and later-argument
   divergence cleanup;
6. all ordered R/M/C alias pairs for distinct and same ValueInstances,
   including different bindings to the same V;
7. Consume availability, one responsibility transfer, pass-through owned
   result, recursive Consume, and duplicate-consume rejection;
8. independent, same-value, view, borrowed, owned, local-invalid, consumed-
   invalid, temporary-invalid, and unknown result relations;
9. NoEscape/retention and result lifetime dependencies by positional identity;
10. NormalOnly, MayDiverge, AlwaysDiverges, mutate-then-diverge, and argument
    divergence;
11. calls in if/while/iterable/branch/loop positions;
12. private inference, public declaration checking, recursive explicit
    contracts, and unknown/incomplete rejection;
13. internal/external declarations yielding byte-equivalent canonical
    contracts and identical call-site transfers;
14. public compatibility directions for every finite axis and combined
    Breaking-dominates cases;
15. parameter renaming and resolved-callable identity independent of spelling;
16. `x`, `\\psi`, `\\Sigma`, `\\pi`, and `\\hbar` argument neutrality;
17. self-host compiler corpus and theoretical-physics corpus; and
18. policy/backend negative tests proving no authority creep.

Generated certificates should include at least:

- every two-parameter access/ownership/alias combination;
- hundreds of 3-parameter combinations with one/multiple alias classes;
- hundreds of result ownership/relation/lifetime combinations;
- hundreds of public old/new compatibility pairs;
- nested calls across normal/diverging completion combinations; and
- branch/loop joins before and after calls.

The suite must assert BindingIds, abstract availability, ValueInstance
relations where concrete, cleanup action/guard ownership, result staging,
diagnostic category, and normal/abrupt routing. Counts should be printed as
stable aggregate certificates.

## 41. RED / YELLOW / GREEN

### GREEN — source semantics frozen enough for production planning

- ordinary argument passing is not assignment and never auto-moves vectors;
- caller and parameter BindingIds are distinct;
- ordinary parameters establish call-bounded access to existing values;
- Read and Mutate are closed, orthogonal to ownership/escape, and Mutate is
  not Exclusive/NoAlias;
- explicit v0 Consume exists and transfers unconditionally at call entry
  after all arguments evaluate;
- conditional Consume is rejected;
- caller availability and cleanup transfer are closed by the exactly-one
  responsibility invariant;
- left-to-right argument order and boundary sequencing are frozen;
- same-value R/M alias pairs and Consume alias behavior are defined;
- result ownership/relation/lifetime reuse Step 230 and CCIR;
- escape uses result dependency/capability retention rather than a flat enum;
- completion uses separate normal/divergence facts;
- recursive v0 calls require explicit/provisional contracts;
- internal and external callables converge on one canonical contract;
- public compatibility and body implementation checking are directional and
  explicit;
- unknown effects are never permission;
- control-flow/result producer integration law is defined;
- physics and self-host pressure tests contain no RED; and
- policy, representation, and backend firewalls remain intact.

### YELLOW — representation/traceability work that does not change language

- standalone DUJ-0001, DUJ-0003, Steps 225-230, and EBNF documents are absent
  from the tracked tree;
- exact future C++ owner/type names and replacement schedule for
  `SourceFlowArgumentEffect` / `SourceExternal*`;
- source spelling of an explicit consuming parameter;
- completion's final CCIR representation and fingerprint schema migration;
- call-bounded alias lifetime implementation for Consume plus borrow;
- inference engine/call graph implementation for private acyclic functions;
- diagnostic English and exact witness format;
- IO producer, global state, closures/capture, richer retained entities,
  aggregate multi-root views, structured propagation payload, and FFI.

### RED

None. No existing frozen authority requires assignment-like argument passing,
automatic exclusive mutation, conditional ownership transfer, or a competing
result relation. Current narrow source adapters are incomplete projections,
not contradictions with the recommended constitution.

## 42. Gate checklist and verdict

- [x] ordinary Move-type argument does not implicitly Move
- [x] caller/parameter BindingId relationship is closed
- [x] Read semantics is closed
- [x] Mutate semantics is closed
- [x] v0 Consume decision is explicit
- [x] cleanup transfer and exactly-one responsibility are closed
- [x] argument evaluation and transfer order are explicit
- [x] alias and Consume-plus-alias cases are explicit
- [x] escape and borrowed-result relations are explicit
- [x] result semantics remains Step 230-compatible
- [x] conditional-effect model is explicit
- [x] public contract stability and compatibility are explicit
- [x] recursive summary rule is explicit
- [x] internal/external canonical authority is explicit
- [x] unknown effects are never pure/permission
- [x] Step 235 integration law is explicit
- [x] no policy/backend authority creep
- [x] self-host and physics pressure tests have no RED
- [x] adversarial review has no RED

Step 236 Research verdict: **PASS / GO for a separate future production
gate**. This verdict does not authorize production in the current gate.

STEP_236_CALLABLE_INVOCATION_ARGUMENT_EFFECT_CONSTITUTION_GO
