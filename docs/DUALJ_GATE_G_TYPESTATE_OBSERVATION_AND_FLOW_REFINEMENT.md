# Gate G: typestate observation and flow refinement (DualJ 0.0.2)

Status: FROZEN (G0-G8 complete). This document defines the implemented Gate G
language and compiler law. It extends the
frozen Gate D persistent exact-classification binding and changes no frozen
0.0.1 or N1.x authority.

## 1. Scope and permanent separation

For one persistent declaration:

```duj
Rational ? Irrational x
```

three different facts exist:

1. **Declared domain** `D(x) = {Rational, Irrational}` is permanent binding
   metadata for the complete lexical lifetime. It is the assignment and
   declared classification-protocol authority.
2. **Runtime typestate** is exactly one of `U_D`, `Q`, or `I`. `U_D` is an
   Empty runtime slot and has no `RuntimeValueInstance`; `Q` and `I` are a
   `PresentOwned(v)` slot whose class is respectively the authoritative
   `RuntimeValueStore::typeOf(v)`. No parallel Q/I runtime tag is permitted.
3. **Flow knowledge** is a compiler-only set of possible concrete states. It
   is never a source type, runtime value, result alternative, or declared
   domain.

The declared domain never narrows. Runtime state is never inferred from the
abstract set. Compiler uncertainty such as `{Q,I}` is not runtime
Unclarified; it means that every execution is present and concrete while the
compiler does not know which class is active.

Gate G is only typestate observation plus flow refinement. It introduces no
general union, Optional/null, algebraic sum, generic type grammar, method
system, runtime-generated type, metaclass, or second result-alternative
representation.

## 2. Observation surface and stable Places

Gate G v0 has two dedicated compiler intrinsics over a stable lexical binding
root:

```duj
x.type()
x.istype(TypePattern)
```

These receiver-looking forms are dedicated syntax nodes, not calls, fields,
or methods. `x.foo()`, rvalue receivers, calls, fields, views, and indexed
projections are outside v0. The future law is:

> Flow narrowing is granted only to a stable observable Place.

The only Gate G v0 stable Place is `PlaceRoot::Binding`. Explicit assignment
to that binding invalidates prior knowledge. Future views, mutable
projections, captures, shared mutation, concurrency, or accessors require
their own stability proof and inherit no smart narrowing automatically.

### 2.1 ObserveTypeState is not ReadValue

Ordinary identifier evaluation remains `ReadValue`: it requires definite
initialization and may participate in Copy/Move/value/result semantics.
`type()` and `istype()` use a separate `ObserveTypeState` path over binding
and place metadata. Observation is legal when the slot is Empty and must not:

- copy, move, move-out, or mint the observed binding's value;
- create or activate a payload for U;
- establish or retire cleanup;
- alter ownership, slot state, declared domain, or value identity.

Unclarified is therefore never implemented as a fake payload.

## 3. Observed type and TypeInfo

The observed type of a persistent classification binding is:

```text
Empty                              -> Unclarified<D(x)>
PresentOwned(v), typeOf(v)=Rational   -> Rational
PresentOwned(v), typeOf(v)=Irrational -> Irrational
```

`x.type()` produces the smallest compiler-owned intrinsic descriptor value,
named `TypeInfo`. `TypeInfo` is immutable, Copy, cleanup-free,
compiler-created, canonical, and printable. Its identity is a structured
descriptor (`SemanticType` for a concrete class, or canonical declared-domain
identity for Unclarified), never presentation text. The canonical
presentations in this gate are `Rational`, `Irrational`, and
`Unclarified<Rational,Irrational>`.

Gate G exposes no user construction, String conversion, dynamic type
creation, general equality/dispatch, TypeInfo-to-TypeExpr conversion, or
unrestricted reflection. `istype` does not construct a TypeInfo value.

## 4. Unclarified observation family

Unclarified is an observation family/group, not an ordinary source type,
RuntimeValue, payload, third result alternative, or Optional/null state.

Only the dedicated `istype` pattern grammar recognizes:

```duj
Unclarified
Unclarified<>
Unclarified<Rational, Irrational>
```

The first two are equivalent open-family patterns and match every
Unclarified observation-family member. A non-empty argument list is an exact
domain specialization. It matches exactly the Unclarified state with the
same canonical declared clarification domain; it is not subset matching.

`Unclarified<Rational,Irrational>` and
`Unclarified<Irrational,Rational>` resolve to the same semantic domain
identity and canonical presentation. Canonicalization uses the Gate D
`DeclaredExactClassDomain` authority after resolving semantic types, never
string sorting or spelling comparison. Duplicate, malformed, incomplete,
unsupported, or non-domain lists are rejected.

No `TypeExpr '<' ... '>'` production is added. In particular, declarations,
parameters, and result annotations involving any Unclarified spelling remain
invalid.

## 5. Static TypePattern satisfaction

`x.istype(P)` means that `observedType(x)` satisfies a statically resolved
`TypePattern P`. The argument is syntax, not an expression. Gate G patterns
are concrete semantic types `Rational` and `Irrational`, the two open-family
Unclarified spellings, and the exact canonical Gate D domain specialization.
Dynamic variables such as `x.istype(t)` do not exist as narrowing targets.

For `D={Rational,Irrational}`, pattern denotation is:

```text
[[Rational]]                    = {Q}
[[Irrational]]                  = {I}
[[Unclarified]]                 = all U_D in the family
[[Unclarified<>]]               = all U_D in the family
[[Unclarified<D>]]              = exactly {U_D}
```

Matching is semantic-identity comparison, never comparison of type names or
presentation strings.

## 6. Compact abstract classification state

Gate G reuses the authoritative initialization lattice:
`InitState::{Uninitialized,Initialized,MaybeInitialized}`. A two-bit
`ExactClassPossibilities` mask supplies only the possible active concrete
classes:

```text
00 = none, 01 = Rational, 10 = Irrational, 11 = both
```

The mask is per-binding dynamic flow data, requires no allocation, and does
not duplicate the static declared domain. Ordinary bindings carry the neutral
non-classification state. For a classification binding, the complete
well-formed matrix is:

```text
Uninitialized   + 00 = {U_D}
Initialized     + 01 = {Q}
Initialized     + 10 = {I}
Initialized     + 11 = {Q,I}
MaybeInitialized+ 01 = {U_D,Q}
MaybeInitialized+ 10 = {U_D,I}
MaybeInitialized+ 11 = {U_D,Q,I}
```

All other classification combinations are ill formed. The mask must survive
`DataflowBindingFact`, `SourceBindingFlowFact`, compact/materialized arena
facts, environment equality/join/subsumption, and point snapshots. Binding
static info retains the declared domain; dynamic compact facts retain the
mask.

## 7. Concretization, abstraction, refinement, and join

For abstract fact `A=(InitState, mask, D)`, define `gamma(A)`:

```text
gamma(Uninitialized, 00, D) = {U_D}
gamma(Initialized, m, D)    = concrete class states selected by m
gamma(MaybeInitialized,m,D) = {U_D} union states selected by m
```

For any non-empty concrete-state set `S`, `alpha(S)` is unique:

- U only: `Uninitialized+00`;
- no U: `Initialized` plus the concrete-class mask in S;
- U plus at least one concrete class: `MaybeInitialized` plus that mask.

An empty set represents an unreachable edge and has no abstract fact.

Refinement against pattern `P` is the single canonical finite-set law:

```text
S_true  = gamma(A) intersection [[P]]
S_false = gamma(A) minus [[P]]
true fact  = alpha(S_true),  absent when empty
false fact = alpha(S_false), absent when empty
```

There are no pattern-specific else shortcuts. In particular, from `{U,Q,I}`
testing Rational yields `{Q}` and `{U,I}`, never Q and I.

Join is `alpha(gamma(a) union gamma(b))` for classification facts sharing the
same binding and declared domain. Subsumption is concrete-set containment.
The implementation must certify well-formedness; idempotence, commutativity,
and associativity of join; subsumption; lift/materialize and
compact/materialize round trips; and preservation of domain/static metadata.

## 8. Branch and reachability law

Only a direct condition syntax `if x.istype(P)` (and direct elseif conditions,
which are nested `If` syntax) carries refinement. A stored Bool carries no
predicate provenance, and Gate G adds no `!`, `&&`, or `||` dataflow rule.

The then successor receives the true fact and the else/residual successor the
false fact. An absent refined fact makes that successor unreachable through
the existing source reachability machinery. Nested if, return-pruned paths,
and elseif residuals repeatedly apply the same law.

Example from `{U,Q,I}`:

```text
if Rational:       then Q, residual U|I
elseif Irrational: then I, residual U
else:              U
```

From `{Q,I}`, the same chain leaves the final else unreachable.

## 9. Assignment transfer and invalidation

Assignment compatibility always consults permanent `D(x)`, never a narrowed
current class. A successful assignment kills the previous mask and installs:

```text
Rational RHS       -> Initialized + 01
Irrational RHS     -> Initialized + 10
absorbed Q/I fork  -> Initialized + 11
```

A failed or propagated RHS leaves the destination fact exactly unchanged,
preserving Gate D transactional commit behavior. Copy from a narrowed source
preserves the source and installs the corresponding destination possibility;
the fresh value identity prevents later source/destination changes from
propagating as aliases. A new lexical declaration without initializer begins
`Uninitialized+00` on every lifetime entry.

## 10. Flow-sensitive ordinary reads versus protocol reads

Ordinary reads of a classification binding become:

```text
Uninitialized or MaybeInitialized -> ordinary uninitialized rejection
Initialized + 01                  -> Rational ordinary value
Initialized + 10                  -> Irrational ordinary value
Initialized + 11                  -> existing unresolved Q/I outcome
```

The last row reuses Gate D's existing classification-result alternative
authority; no union representation is introduced.

Classification protocol observation/elimination remains declared-domain
based. `handle x` is legal according to permanent `D(x)` even when ordinary
flow knowledge is singleton. Its exhaustive cases, `try`, direct forwarding,
result roles, and fork absorption are not redefined by narrowing. A case may
be unreachable, but the protocol remains the Gate D protocol.

## 11. Loop fixed-point and exits

The compact classification fact participates in the existing monotone loop
fixed point. A direct predicate refines the body's true entry and the
condition-false exit; assignment and `continue` carry their current facts to
the backedge, where ordinary join forms the next head. No condition
refinement survives a write unless re-established on the next test.

Post-loop continuation is:

```text
join(condition-false exit, every break exit targeting this loop)
```

A break from the true-refined body may therefore retain Rational, so the
post-loop state cannot generally be treated as “not Rational”. Continue joins
the current environment into the backedge. Return is abrupt and never joins
normal continuation. Nested loop targets remain distinct. Loop-local and
case-local declarations are projected/discharged by the existing lifetime
authority, so re-entry starts a fresh Empty slot and fresh flow fact.

Every new executable loop certificate must be manually audited for progress
on fallthrough, continue, break, return, and handler paths, and run with a
30-second timeout.

## 12. Backend readiness and presentation boundary

Source checking of observation, pattern satisfaction, and narrowing is
backend-independent. Backend OFF must preserve all semantic facts and never
erase exact classes or weaken `UnsupportedRuntimeType`.

The current preparation authority rejects a callable containing a Gate D
domain binding in backend-OFF mode because both possible exact payload types
must be runtime-supported. Gate G retains that honest boundary, including for
an observation that happens while the slot is Empty: the callable's declared
domain can later hold an exact payload, and preparation remains whole-callable
and fail-closed. Backend ON observes active class only through slot presence
and `RuntimeValueStore::typeOf`.

TypeInfo presentation receives the smallest dedicated canonical descriptor
presentation hook. It must not route semantic identity through String. The
ordinary runtime-value presentation authority remains authoritative for
ordinary values and unchanged.

## 13. Performance boundary

The dynamic mask occupies a byte or existing padding in the compact fact and
uses bit operations. No per-fact vector, set, heap allocation, general type
list, or broad flow-engine refactor is authorized. G8 measures representative
check/run performance and the available Full-KG 6x4 probe. Gate G fixes only
a material regression it introduces and does not become the deferred F7
campaign.

## 14. Implementation authority map

- **Syntax:** `SourceSyntax` gains dedicated observation and predicate kinds
  plus contextual TypePattern syntax. The postfix parser recognizes only a
  binding-root `.type()` / `.istype(...)`; ordinary `FieldAccess` and call
  syntax remain unchanged.
- **Lexical resolution:** observation/predicate roots resolve through the
  ordinary stable local-binding lookup without performing an identifier
  value use. The pattern never resolves as a value binding.
- **Semantic authority:** one new Semantics-level header owns observed-type
  descriptors, pattern resolution/matching, mask well-formedness,
  gamma/alpha refinement, join, and subsumption. Both source analysis lanes
  consume it.
- **Flow:** `DataflowBindingFact` carries the dynamic compact mask;
  `FlowStateArena::DynamicFlowFact` compacts/materializes it, while
  `BindingStaticInfo` continues to carry the Gate D domain. If/elseif and loop
  successors call the same refinement law.
- **Result production:** observation bypasses `analyzeIdentifier`'s value-read
  initialization gate; narrowed ordinary reads consult flow facts, while
  `handle` continues to request the declared protocol.
- **Preparation:** dedicated prepared expression kinds preserve binding slot,
  static pattern/descriptor, and Bool/TypeInfo result facts; no runtime
  pattern expression exists.
- **Runtime:** the executor observes `ReferenceRuntimeSlot::Empty` or the
  present value's `RuntimeValueStore::typeOf`. TypeInfo is a compiler-owned
  intrinsic descriptor result, not a fake exact payload. `istype` compares
  structured prepared descriptors.
- **Presentation:** a dedicated TypeInfo renderer yields canonical text;
  print/println accept TypeInfo through the shared static printability gate
  without converting it to String identity.
- **Readiness:** existing exact payload support remains the fail-closed
  callable readiness boundary.
- **Tests:** syntax, semantic authority algebra, source flow points, result
  production, preparation/runtime observation, ownership/lifetime, lit,
  corpus, stale syntax, backend matrices, and performance sanity.

## 15. Explicit deferrals

Gate G does not add general unions, Optional/null, algebraic sums, generic
TypeExpr syntax, general methods/receivers, arbitrary expression or field
narrowing, unstable-Place narrowing, dynamic TypePattern values, Bool
predicate provenance, logical predicate composition, arbitrary TypeInfo
construction/equality/dispatch, reflection/metaclasses, or F7 scalability
work. Any such feature requires a later independent language gate.

## 16. Implementation closure

The frozen law above is implemented through dedicated observation/predicate
syntax, structured `ObservedType`/`TypePattern` descriptors, the compact
`ExactClassPossibilities` flow mask, canonical gamma/alpha refinement, and the
existing source control-flow fixed point. The implementation does not add a
general receiver system or generic TypeExpr grammar.

The executable 0.0.2 example is
`examples/typestate_observation_and_narrowing.duj`. The detailed G0-G8
implementation and validation record is
`docs/DUALJ_GATE_G_IMPLEMENTATION_FREEZE.md`.
