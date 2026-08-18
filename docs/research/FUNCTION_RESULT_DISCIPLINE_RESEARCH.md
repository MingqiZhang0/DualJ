# Step 231 — Function Result Discipline / Tail-Context Constitution

> **Historical research record — Historical Syntax Epoch: pre-0.0.1.**
> Code examples in this document may use pre-0.0.1 surface syntax (for
> example colon-typed `name : Type` declarations or the `result`-era
> handler spelling) and are **not** current executable DualJ authority.
> The current 0.0.1 language surface is defined by the DLR under
> `language-reference/source/docs/`.

Status: Research complete; candidate normative constitution

Decision: `STEP_231_FUNCTION_RESULT_DISCIPLINE_GO`

This document specifies how future DualJ source semantic analysis produces the
function-exit facts consumed by the frozen Step 230 result substrate. It does
not specify parser productions or introduce AST, HIR, CFG, operation, runtime,
or backend implementation.

The short user model survives the investigation:

> The final value is the function's value. If a value is intentionally not
> wanted, discard it. If the function must be left early, use return.

The important qualification is that "final" means a compositional semantic
tail context, not the last textual line.

## A. Repository audit

The audit was performed at:

```text
HEAD b6f4fc8bff45ae051a110f14605fd6efbd5ba0bd
branch feat/duj-dialect-bootstrap
```

The working tree already contained the accepted, uncommitted Step 230 campaign:

```text
include/DualJ/Semantics/FunctionResultTypeChecking.h
include/DualJ/Semantics/FunctionResultEvidence.h
include/DualJ/Semantics/OwnedFunctionResultStaging.h
include/DualJ/Semantics/CleanupDomainSemantics.h
include/DualJ/Semantics/FunctionResultLifetimeProvenance.h
include/DualJ/Semantics/FunctionResultProjectionBridge.h
```

with their six tests and additions to `unittests/CMakeLists.txt`. Two untracked
copies of the North Star blueprint were also present:

```text
docs/DUALJ_ULTIMATE_PRODUCT_BLUEPRINT_V1_1.md
docs/DUALJ_ULTIMATE_PRODUCT_BLUEPRINT_V1_1(1)(1).md
```

They remain outside implementation history. No reset, restore, clean, stash,
rebase, or commit was performed. The current session did not contain commit
authority.

The authoritative command was rerun successfully:

```text
cmake --build build --target check-dualj-semantics -j2
RESULT_PROJECTION_INTEGRATION_PASS
```

The repository contains no source parser/AST/HIR and no checked-in
`ControlFlowValueJoin`, Match, Consume Match, tail-context, or discard research.
Those names were searched across the working tree and Git history. The only
source-facing authority is the North Star's Julia-like visual direction,
lexical scope direction, ownership baseline, future-feature list, and dual
physics/compiler ergonomics gate. Therefore this document does not pretend an
older branch-value rule already exists.

The accepted Step 230 dependency structure supports these proposed future
commit boundaries, if commit authority is later granted:

1. completion/result-type authority: result expectation, completion analysis,
   result type checking, and exit evidence;
2. internal result ownership/relation/lifetime plus staging and cleanup-domain
   semantics, depending on boundary 1;
3. projection bridge integration, depending on boundaries 1 and 2.

The shared CMake additions must be split with the tests they activate. The
North Star files must not appear in any of those commits.

### Frozen Step 230 facts consumed here

Step 231 relies on, and does not revise, these facts:

- `Unit` is a real `FunctionResultValueType`, outside `MvmTypeKind`.
- divergence/Never is control-flow bottom, not a value and not an
  `MvmTypeKind` member;
- `NormalTail(T)` and `ExplicitReturn(T)` are distinguishable completion
  observations but contribute identically to result-type evidence;
- a divergent observation carries no type, ownership, relation, or lifetime;
- complete, no-produced-value, divergence-only evidence is `AllDiverging`;
- inferred all-diverging bodies have no inferable result value type;
- explicit `-> T` is an exact expected contract and does not convert values;
- result facts have independent type/completion, ownership, relation, and
  lifetime axes;
- owned result transfer is explicit result-boundary authority, not
  `assignmentModeForType()`;
- Move result staging preserves `ValueInstanceId` and cleanup authority;
- Copy result staging creates a fresh semantic value without claiming distinct
  backing storage;
- a borrowed result must resolve to caller-retained provenance; local and
  consumed-parameter borrowed roots are invalid;
- only an owned result rooted in a consumed parameter may publicly be the same
  value instance as that parameter;
- CCIR v0 cannot represent all-diverging functions, incomplete analysis, or an
  Owned/Borrowed result conflict.

## B. Terminology

**Callable frame** is one function, closure, or lambda whose invocation has an
independent result boundary. A nested callable declaration creates a fresh
frame even though evaluating the declaration occurs inside the outer frame.

**Normal completion** means evaluation reaches the construct's continuation
and supplies a normal value. It is distinct from function return, structured
propagation, loop transfer, panic, and divergence.

**Normal value fact** is the Step 230-ready tuple:

```text
(FunctionResultValueType,
 FunctionResultOwnership,
 FunctionResultRelation,
 optional lifetime-root ValueInstanceId)
```

For `Unit`, the canonical fact is Owned, SemanticallyIndependent, with no
lifetime root. `Unit` has no resource identity that a caller must retain.

**Value demand** is a semantic context in which normal completion must provide
a value. Assignment RHSs, call arguments, and function tails are examples.

**Ignored-value context** evaluates a construct but does not use its normal
outward value. This describes non-final elements of a sequence and the body of
ordinary loops. It does not authorize deletion or bypass obligations.

**Function-tail context** is a value demand whose destination is the current
callable's normal result boundary. It is a special destination, not a textual
position and not a synonym for "expression".

**Abrupt effect** is a control transfer that has no normal value for the local
construct: explicit return, structured propagation, break, continue, panic,
or divergence.

**Semantic presence** means a resolved source construct belongs to a callable
frame, whether reachable or not. It is used only for result-discipline usage.
It does not create reachable exit evidence.

**Read Match** inspects a scrutinee without consuming authority. **Consume
Match** explicitly supplies consuming authority. The exact future spelling is
not frozen here.

## C. Compositional definition of tail context

Tail context is defined by destination propagation.

1. The outer body of each callable is evaluated with destination
   `FunctionNormalResult(current-frame)`.
2. A sequence evaluates every element except its final element in
   ignored-value context. If reached, its final element inherits the sequence's
   destination.
3. An empty sequence normally produces `Unit` at its inherited destination.
4. A nested block inherits its enclosing destination and applies the same
   sequence rule.
5. A value-producing `if` or `match` propagates its destination to every arm
   that can normally complete.
6. An ordinary loop does not propagate its own destination into iteration
   bodies. Iteration-body values are ignored; the loop construct supplies its
   own `Unit` normal value if it completes.
7. `discard E` evaluates `E` in an explicit ignored-value context. On every
   normal completion of `E`, `discard E` supplies `Unit` to its own inherited
   destination.
8. `return`, structured propagation, break, continue, panic, and divergence do
   not forward a normal-value destination. Their effects propagate to their
   semantic target.
9. A nested callable body never inherits the enclosing callable's destination.
   It starts a new function-normal-result destination.

Consequently, "last" is conditional and path-sensitive. In this function,
both branch tails target the function result:

```duj
function f(flag)
    if flag
        1.0
    else
        2.0
    end
end
```

In this function, the `if` is not a function tail. Its normal value is ignored,
and only `x * x` targets the function result:

```duj
function f(x)
    if x < 0
        log_negative(x)
    end
    x * x
end
```

A later expression is not made tail merely by being the last reachable token
after constant folding. Tail destinations are assigned structurally; CFG
reachability determines which assigned destinations actually emit evidence.

### Missing `else`

An `if` without `else` has an implicit false branch that normally produces
`Unit`. The consequences depend on value demand:

- in ignored-value context, the chosen branch's normal value is ignored and
  the `if` is ordinary conditional execution;
- in value-demanded context, the implicit `Unit` participates in the branch
  value requirement;
- therefore a value-producing then-branch with no else is rejected in a
  value-demanded context as a missing value, unless every then-path is abrupt;
- a then-branch that also produces `Unit` is compatible;
- a returning or diverging then-branch supplies no local value, leaving the
  false path's `Unit` as the only normal local value.

This rejects an accidental partial result such as:

```duj
function f(flag)
    if flag
        1.0
    end
end
```

with a source-semantic "missing value in value-demanded branch" diagnostic,
not a parser error. The false path must not silently return `Unit` alongside a
`Float64` result.

## D. Construct-by-construct normal-value semantics

| Construct | Normal outward value | Abrupt behavior |
|---|---|---|
| literal, arithmetic, indexing, ordinary value call | expression's typed/owned result fact | operand/call effects propagate |
| empty block | `Unit` | none |
| nonempty block | final element when value-demanded; ignored when enclosing context ignores it | all abrupt effects propagate |
| `x = y` | `Unit` | RHS and ownership failures propagate |
| `A[i] = x` and other mutation | `Unit` | index/RHS/call failures propagate |
| `x: T` | `Unit` | declaration diagnostics only |
| `x: T = e` | `Unit` | initializer effects propagate |
| callable declaration | `Unit` in outer frame | declared body analyzed in a fresh frame |
| total `if/else` | selected normal branch value | abrupt branch effects propagate |
| `if` without `else` | implicit false-path `Unit`; see value-demand rule | abrupt then effects propagate |
| exhaustive `match` | selected normal arm value | guard/arm effects propagate |
| `for`, ordinary `while` | `Unit` on normal completion | return/propagation escape; break/continue handled by loop |
| unconditional `loop` with reachable unit break | `Unit` on break | returns/propagation escape; proven no-exit remainder diverges |
| `discard e` or discard block | `Unit` for each normal operand completion | every abrupt effect is preserved |
| `return e` | none | function exit with `e`'s result fact |
| bare `return` | none | function exit with canonical `Unit` fact |
| `panic`, semantically non-returning call | none | divergence |

Assignment and mutation yielding `Unit` is normative. Julia treats assignment
as the RHS value, which supports chaining, but that rule is dangerous in DualJ:
an accidental tail assignment could silently turn an ownership transfer or
mutation into the function result. `Unit` keeps the mutation visible, prevents
accidental returns, and avoids making assignment-result ownership a second
transfer authority. Chaining must use an explicit value expression or helper.

This is a deliberate DualJ difference from Julia, justified by ownership and
accidental-return safety rather than parser convenience.

An expression does not become effect-free because its value is ignored.
Evaluation order, mutation, IO, panic, allocation, cleanup, and error behavior
are identical in demanded and ignored contexts.

## E. Explicit return semantics

`return e` performs these semantic steps:

1. evaluate `e` normally under the function-result transfer destination;
2. determine its type, ownership, relation, and lifetime source using ordinary
   expression/ownership analysis plus Step 230 result transfer authority;
3. if `e` completes normally, create an explicit function-exit fact for the
   nearest callable frame;
4. perform protected result staging and required cleanup when lowering later
   occurs;
5. do not produce a local normal value.

Bare `return` is exactly `return ()`. It is not void, absence of evidence, or
divergence.

Return escapes nested lexical blocks, `if`, `match`, loops, and discard. It
does not escape a nested callable frame. DualJ does not adopt non-local lambda
return: return in a closure or lambda targets that callable itself.

Return after a partial move is legal only if its operand remains a valid,
fully usable value for the required result transfer. Existing ownership and
initialization analysis diagnoses use-after-move or unsupported partially
initialized aggregate results. Result discipline does not repair them.

Explicit and implicit result paths use the same Step 230 transfer authority.
The keyword changes the exit origin and control flow, not the value's ownership
meaning.

## F. Discard semantics

For any source effect `E`, discard obeys:

```text
normal(E) = no path       => normal(discard E) = no path
normal(E) = one or more   => each such completion becomes Unit
function-exits(discard E) = function-exits(E)
propagation(discard E)    = propagation(E)
breaks(discard E)         = breaks(E)
continues(discard E)      = continues(E)
divergence(discard E)     = divergence(E)
```

The operand or block is evaluated exactly once in normal language order.
Discard transforms only the normal outward value. It does not swallow return,
break, continue, structured propagation, panic, or divergence.

Discard does not:

- change Copy, Move, Borrow, Consume, access, mutation, topology, or escape;
- move from a binding merely because its value is unwanted;
- delete side effects or grant dead-code elimination permission;
- assert purity;
- waive cleanup;
- satisfy a must-handle, linear, error, or resource obligation by itself.

An owned temporary returned by the operand still receives ordinary cleanup if
discardability authority permits abandonment. A binding operand is evaluated
under the language's ordinary ignored-value access rules; `discard A` is not
syntactic Consume.

A discard block applies the same transform to the block's normal outward
value. Internal non-final values use ordinary sequence rules. A divergent
discard operand does not produce `Unit`, because it never completes normally.

Discard may be the explicit evidence used to suppress a future ordinary
unused-result diagnostic. The severity of implicit ordinary unused values is
not a result-semantic question and remains an ergonomic policy choice. A
must-handle diagnostic is never suppressible solely by writing discard.

## G. Explicit-return / explicit-discard same-frame discipline

The candidate rule is accepted as normative for Step 231:

> One callable frame may contain explicit `return` or explicit `discard`, but
> not both.

This is a semantic-presence analysis, not a parser token scan and not a CFG
exit-kind inference. The minimal representation is a two-bit usage set:

```text
usesExplicitReturn: Bool
usesExplicitDiscard: Bool
```

The four derived states are neutral, return-only, discard-only, and conflict.
Independent bits are preferable to a mega-enum because union is the complete
composition rule and conflict is a predicate.

Rules:

- each explicit return keyword sets the return bit of its resolved frame;
- each explicit discard construct sets the discard bit of its resolved frame;
- implicit tail results set neither bit;
- bare return sets the return bit;
- structured propagation sets neither bit;
- return/discard inside a nested callable affects only the nested frame;
- a conflict is a source-semantic error regardless of otherwise compatible
  result types;
- syntax after an unconditional return still counts once it has been
  semantically assigned to the same frame;
- malformed syntax that cannot be frame-resolved remains a parser/recovery
  issue, not false discipline evidence.

Counting unreachable semantic presence makes legality deterministic and
independent of constant folding, optimizer reachability, build mode, and
termination proof. Reachability still controls exit observations. Thus:

```duj
return 1
discard foo()
```

is a same-frame conflict, but the unreachable discard does not emit a normal
tail or change result-type evidence.

The rule is intentionally stronger than common precedent. Its ergonomic cost
is acceptable only because implicit tails coexist with discard, structured
propagation does not count as return, and side-effect-oriented APIs should
normally return `Unit`. Compiler corpus code with frequent early returns and
frequent genuinely unwanted non-Unit results may need small helper functions or
to choose one consistent frame style. This tradeoff should be reevaluated from
real code before language-version freezing, but a producer need not invent a
different rule.

The law that return escapes discard remains meaningful even though a direct
same-frame example is rejected by discipline. It is required for correct
effect composition, diagnostics, nested callable analysis, and any future
revision of the style rule.

## H. Nested callable frames

Every function, local function, closure, and lambda creates a fresh result
frame with its own:

- function-tail destination;
- explicit-return/discard usage bits;
- return target;
- structured-propagation target;
- exit observation set;
- result expectation;
- ownership/lifetime boundary.

Evaluating a nested callable declaration in the outer frame normally produces
`Unit`; analyzing the nested body does not execute or merge its effects into
the outer body.

Therefore this is legal:

```duj
function outer()
    discard foo()

    function inner()
        return 1
    end

    2
end
```

Outer is discard-only and produces normal tail `Int64`. Inner is return-only
and produces explicit return `Int64`.

Capture does not merge result frames. It may create ordinary lifetime and
escape obligations, which ownership analysis must check separately.

## I. Divergence / Never

Divergence is absence of normal continuation, not a value. It has no runtime
result fact and does not create `Unit`.

In a demanded branch join, diverging arms contribute no normal value and do
not conflict with producing arms. For example:

```duj
if cond
    1.0
else
    panic("bad")
end
```

has normal value type `Float64` on its producing path and separately observes
divergence.

A function whose complete path coverage is divergence-only emits Step 230
`AllDiverging`. With inferred result expectation, result inference is
unavailable. With explicit `-> T`, the signature contract can be satisfied
without fabricating body value evidence. CCIR v0 may still report the function
as not representable.

Only semantic proof of non-returning behavior emits divergence. A syntactic
loop is not sufficient. A call declared non-returning, panic, an unconditional
loop with no reachable loop/function exit, or a proved nonterminating CFG
region qualifies. Unknown termination does not become `Unit`, but it also does
not invent a divergence observation. Ordinary `for`/`while` have a normal
completion possibility and therefore a `Unit` value independent of whether a
particular runtime execution terminates.

Never must not be added to `MvmTypeKind`.

## J. Branch, match, and loop composition

### If

For a value-demanded total `if`, every normally completing branch supplies a
normal fact. Abrupt arms are removed from the local value join and their
effects propagate. Normal facts remain path facts until the existing Step 230
analysis checks function exits; source analysis should diagnose a synthetic
missing-else Unit specifically when possible.

Examples:

```text
value / value       -> both normal facts join
value / return      -> local value from first arm; explicit function exit
value / divergence  -> local value plus divergence
return / return     -> no local normal value; two explicit function exits
return / divergence -> no local normal value; exit plus divergence
```

Return never supplies the local `if` value. It supplies function-exit evidence.

### Match

Match is exhaustive over the statically known scrutinee domain. Nonexhaustive
match is a source-semantic exhaustiveness error rather than implicit `Unit` or
implicit panic. Guards do not prove coverage unless the guard is statically
total; an unguarded fallback arm is the ordinary way to close guarded coverage.
An exhaustive zero-arm match over a proven uninhabited domain diverges.

In value-demanded context, every normally completing selected arm contributes
its normal fact. Return, propagation, and divergence arms contribute only their
abrupt effects. In ignored context, normal arm values are ignored but
exhaustiveness and ownership rules still apply.

Read Match and Consume Match are independent of result joining:

- Read Match cannot introduce by-value bindings that Move a Move-semantic
  payload from a caller-retained scrutinee;
- arm results under Read Match may copy Copy values or return valid borrowed
  views, but cannot gain owned same-instance authority from matching;
- Consume Match explicitly consumes the scrutinee and may authorize selected
  payload ownership transfer according to the ownership model;
- only the selected arm executes, but cleanup of the remainder belongs to the
  ownership/cleanup authority;
- result facts are derived from the selected arm expression after those rules,
  never from "match is an expression" alone;
- guard evaluation is Read-only with respect to captured payload unless a
  separately explicit semantic operation says otherwise.

### Ordinary loops

`for` and ordinary `while` are `Unit`-producing constructs. Their body tails
are in ignored-value context. Zero iterations is a normal `Unit` path. Normal
exhaustion and unit `break` also produce `Unit`. `continue` restarts the loop
and supplies no loop value. Break-with-value is not part of this constitution.

Return and structured propagation inside a loop escape to their callable
targets. Panic/divergence remains divergence. A loop at function tail emits a
normal-tail Unit fact if it can complete. A loop followed by another expression
is not the function tail and its Unit is ignored.

An unconditional `loop` with no reachable `break` has no normal value. If all
remaining paths are proved non-returning, it contributes divergence. If it has
a reachable unit break, the loop's normal result is Unit. Introducing a future
value-producing loop or break-with-value requires a separate language-design
step and must not be inferred by the producer.

## K. Ownership implications of tail results

Function-tail destination invokes Step 230 result transfer authority. It does
not invoke ordinary assignment semantics and does not always mean Move.

| Tail source | Result fact direction |
|---|---|
| Copy scalar/local | Owned Copy, fresh semantic value, semantically independent |
| owned local Move aggregate | Owned Move through result staging; same value survives and local binding becomes moved/uninitialized |
| caller-retained borrowed parameter | Borrowed result, same value or valid view, lifetime tied to that parameter |
| consumed parameter | may produce Owned same-instance result through Move if still valid |
| view derived from caller-retained parameter | Borrowed `ViewOf`, lifetime tied to the parameter root |
| view rooted in local storage | invalid borrowed result escape |
| view rooted in consumed parameter | invalid borrowed result escape |
| already moved or partially invalid source | ownership/use diagnostic; no valid exit fact |

Thus:

```duj
function identity(A: Vector<Float64>)
    A
end
```

does not silently infer Consume merely because `A` is in tail position.
Ordinary parameter passing is Borrow unless the function boundary explicitly
has Consume authority. The result is therefore borrowed/same-instance with a
caller-retained lifetime, or rejected if the public/result form cannot express
that contract. An owned identity-style result requires Consume authority at the
parameter boundary; Step 231 does not invent its surface keyword.

An implicit local vector tail is ergonomic: the compiler applies owned result
staging and cleanup transfer without source ceremony. This is precisely the
kind of obvious local ownership the North Star says should be inferred.

Returning a view uses lifetime provenance rooted in semantic value identity,
which survives carrier-changing Move. Projection to caller-visible parameter
positions remains Step 230 authority.

## L. Structured error propagation

A future `?`-like construct has two conceptual paths:

```text
success -> normal unwrapped value continues locally
error   -> structured exit from nearest propagation-capable callable
```

It is not explicit-return usage and therefore does not conflict with discard.
It is not divergence. It does not get swallowed by discard.

For result-type aggregation, the error path must eventually materialize a
complete function-result fact of the callable's error-capable result type. The
source effect retains origin `StructuredPropagation`. At the current Step 230
adapter boundary, that value-producing non-normal function exit is normalized
into the existing `FunctionResultExitObservation::explicitReturn(...)` bucket,
because Step 230 intentionally treats normal and early value exits identically
for type/ownership evidence and has no third value-exit bucket. The source
origin must remain separately available for diagnostics and discipline; the
Step 230 enum must never be used as a proxy for keyword presence.

This normalization is an adapter rule, not permission to make `?` equivalent
to source `return`. A future extension may rename or generalize the Step 230
channel, but no such production change is required to implement the first
source producer.

Examples:

```duj
function parse_number(text)
    token = lex_number(text)?
    convert_number(token)
end
```

has a normal tail result plus a structured error exit. No discipline bit is
set.

```duj
function probe(path)
    discard telemetry(path)?
    read_value(path)?
end
```

is discard-only. Propagated errors escape discard; successful telemetry values
are subject to discardability obligations before becoming Unit.

Concrete `Result<T,E>`, conversion, residual, and `?` spelling remain a future
error-semantics design. Until that design can supply the materialized error-path
result fact, a producer must not lower `?` by guessing.

## M. Must-handle and resource boundary

Discard expresses intent to suppress an outward value; it does not prove that
abandonment is legal. Before erasure, the future obligation authority must
answer for the exact value fact and source operation:

```text
Discardability:
    Allowed
    Forbidden(obligation kind and origin)
    Unknown/incomplete
```

The interface must be queried after evaluating/typing the operand and before
normal-value erasure. It must be independent of ordinary unused-value linting.

Required behavior:

- ordinary freely discardable values may become Unit;
- owned resources still receive deterministic cleanup;
- linear tokens may forbid discard;
- must-handle error/result values may forbid discard or require an explicit
  domain-specific abandonment operation;
- a function-level annotation comparable to "discardable result" may affect an
  ordinary unused diagnostic, but cannot globally override resource law;
- unknown obligation knowledge must not be treated as permission.

Step 231 does not invent the resource system or a blanket rule that all
`Result` values are nondiscardable. It freezes the authority boundary so a
parser/HIR layer cannot decide.

## N. Diagnostic authority matrix

| Diagnostic | Owning authority | Not owned by |
|---|---|---|
| malformed return/discard syntax | parser | result checker |
| return/discard outside legal callable/block grammar | source name/control resolution | Step 230 |
| mixed explicit return/discard in one frame | source result-discipline analysis | parser token scan, optimizer |
| missing value in value-demanded `if` branch | source control/value analysis | parser |
| nonexhaustive `match` | pattern/exhaustiveness analysis | result projection |
| incompatible normal tail/explicit result value types | Step 230 completion/type checker, with source origins attached | parser |
| explicit `-> T` mismatch | Step 230 result expectation checker | conversion/lowering |
| inferred all-diverging result unavailable | Step 230 result expectation checker | parser |
| invalid Move/Copy result transfer, use after move, partial move | ownership/result-transfer analysis | tail-context analysis |
| invalid local/consumed borrowed escape | lifetime provenance/ownership analysis | parser, CCIR serialization |
| Owned/Borrowed path conflict | result ownership analysis; projection reports not representable if it survives | parser |
| must-handle/resource cannot be discarded | obligation authority at discard boundary | unused-result lint |
| invalid break/continue target | source control-target analysis | Step 230 |
| incomplete or unrepresentable public result contract | projection bridge/readiness | parser |
| ordinary unused non-Unit result | future source diagnostic policy | resource authority |

Diagnostics should preserve source origin, callable frame, path/arm identity,
expected type, observed fact, and ownership/lifetime witness where relevant.
Explain text is not semantic authority.

## O. Public-contract implications

Implicit versus explicit return and the presence of discard are source/internal
style facts. They do not belong in Contract Core or public compatibility by
themselves.

A refactor from implicit tail to explicit return is public-contract compatible
when it preserves all observable and caller-visible facts: result type,
ownership, relation, lifetime dependencies, parameter boundary facts, panic/IO,
numeric contract, capability retention, and callable use.

Discard affects the public contract only indirectly if it changes real
behavior—for example, a different normal result type, cleanup effect, panic,
IO, or handled error. The usage bit itself is not serialized.

Changing result ownership or losing a precise result relation remains governed
by the Step 225–229 compatibility rules. Step 231 adds no CCIR field.

## P. Adversarial corpus

Abbreviations used below:

```text
N      normal completion
NV     normal value fact/type
ER     explicit-return observations
SP     structured-propagation exit
D      proven divergence
RD     discipline: neutral, R, Dsc, or Conflict
O      ownership direction
```

The authority column names the first useful diagnostic owner; downstream Step
230 still checks all valid observations.

| Case | N / NV | ER / SP / D | O | RD | Verdict and authority |
|---|---|---|---|---|---|
| tail scalar: body `1` | yes / Int64 | none | owned Copy, independent | neutral | legal; Step 230 infers Int64 |
| tail vector local: body `A` | yes / Vector | none | owned Move via staging | neutral | legal if A is valid; ownership |
| tail Unit: empty body | yes / Unit | none | canonical Unit | neutral | legal |
| bare `return` | no | ER(Unit) | canonical Unit | R | legal; Step 230 |
| `return 1` | no | ER(Int64) | owned Copy | R | legal |
| `return A` local vector | no | ER(Vector) | owned Move/staged | R | legal if valid |
| `discard f()` normal | yes / Unit | none | operand unchanged; Unit outward | Dsc | legal only if discardable |
| empty discard block | yes / Unit | none | canonical Unit | Dsc | legal |
| discard as function tail | yes / Unit | none | canonical Unit | Dsc | legal; explicit `-> T` must accept Unit |
| discard non-tail then `x*x` | yes / scalar tail | none | scalar result | Dsc | legal |
| return in discard block | no on return path | ER(value) | return operand fact | Conflict | return escapes, then same-frame discipline error |
| divergent discard operand | no | D | none | Dsc | legal if no return keyword; never Unit |
| if both branches scalar values | yes / joined scalar facts | none | per branches | neutral | legal if compatible |
| if one value, one return | value path | ER(return type) | per exits | R | legal if Step 230 facts compatible |
| if one value, one diverges | value path | D | producing branch | neutral | legal; divergence is bottom |
| tail if missing else, then Int | false path Unit plus Int | none | mixed facts | neutral | illegal missing value; source value analysis |
| tail if missing else, then Unit | yes / Unit | none | canonical Unit | neutral | legal |
| non-tail if missing else, then value | continuation reaches next item | none | then value ignored | neutral | legal subject to unused policy |
| nested if with total leaf values | yes / leaf facts | leaf abrupt effects | per leaves | union in frame | legal if every normal leaf compatible |
| exhaustive match, all value arms | yes / arm facts | none | arm-derived | neutral | legal if compatible |
| match with return arm | other arm values | ER | per exits | R | legal if compatible |
| Read Match returning moved payload | attempted normal | none | unauthorized owned Move | neutral | illegal; ownership analysis |
| Consume Match returning payload | yes / payload type | none | owned as authorized | neutral | legal if cleanup/result rules pass |
| guarded nonexhaustive match | incomplete | none | none | neutral | illegal; exhaustiveness analysis |
| ordinary `for` at tail | yes / Unit | body abrupt effects | canonical Unit | body usage | legal if body valid |
| zero-iteration `for` | yes / Unit | none from body on that path | canonical Unit | semantic presence still counts | legal |
| `for` body always `return 1` | zero-iteration Unit path | ER(Int64) | mixed result facts | R | inferred conflict or explicit mismatch; Step 230 |
| unconditional loop without exits | no | D | none | body usage | AllDiverging if proof complete |
| unconditional loop with unit break | yes / Unit | possible D/other exits | canonical Unit | body usage | legal; no break value |
| `break` in loop | loop normal Unit | no function exit | canonical Unit | neutral | legal control target |
| `continue` in loop | no local continuation that iteration | no function exit | none | neutral | legal control target |
| return from loop | loop path has no normal value | ER(value) | result operand fact | R | escapes loop; legal if result facts agree |
| break/continue outside loop | none | none | none | frame usage unaffected | illegal; control-target analysis |
| outer discard, inner return | outer tail; inner own exit | isolated | isolated | outer Dsc, inner R | legal |
| closure return, outer discard | two frames | closure ER | isolated | outer Dsc, closure R | legal |
| unreachable return then discard | reachable ER only | ER | return fact | Conflict | discipline error; source frame analysis |
| unreachable discard after divergence | D only | D | none | Dsc | legal; discard counts but emits no Unit |
| discard must-handle call | would be Unit | none | operand-specific | Dsc | legal only if obligation authority allows |
| discard owned resource temporary | Unit after cleanup | none | owned temp retired | Dsc | legal only if resource is abandonable |
| local borrowed view tail | attempted borrowed value | none | local lifetime root | neutral | illegal borrowed escape; lifetime analysis |
| parameter borrowed view tail | yes / view type | none | borrowed ViewOf parameter | neutral | legal with lifetime dependency |
| borrowed parameter vector tail | yes / Vector | none | borrowed SameValue parameter | neutral | legal if contract/result representation permits |
| consumed parameter vector tail | yes / Vector | none | owned SameValue parameter | neutral | legal if still initialized |
| previously moved parameter tail | no valid fact | none | invalid use | neutral | illegal; ownership/dataflow |
| Copy scalar parameter tail | yes / scalar | none | owned Copy, independent | neutral | legal; caller parameter unchanged |
| `-> Float64` with tail Int64 | yes / Int64 | none | owned Copy | neutral | illegal exact mismatch; Step 230 |
| `-> Float64` with discard tail | yes / Unit | none | canonical Unit | Dsc | illegal exact mismatch; Step 230 |
| inferred all-diverging body | no | D | none | neutral | inference unavailable; Step 230 |
| explicit result plus all divergence | no | D | none | neutral | type contract satisfied; projection may HOLD as unrepresentable |
| `?` success then scalar tail | scalar normal | SP(error result) | path-derived | neutral | legal after error algebra supplies facts |
| discard around `?` | Unit on success | SP escapes | operand unchanged | Dsc | no R/Dsc conflict; obligation check still applies |
| explicit return plus `?` | normal/ER as body dictates | ER and SP | path-derived | R | legal; `?` does not set discard |

### Representative path derivations

```duj
function f(x)
    if x
        return 1
    end
    2
end
```

Emits `ExplicitReturn(Int64)` for the true path and `NormalTail(Int64)` for the
false path. It is return-only and Step 230 resolves uniform Int64.

```duj
function f(x)
    if x
        return 1
    else
        return 2
    end
end
```

Emits two explicit-return Int64 observations, no normal tail, and is not
all-diverging.

```duj
function f(x)
    if x
        1.0
    else
        panic("bad")
    end
end
```

Emits a normal-tail Float64 observation and divergence. The diverging arm does
not contribute Never as a value.

## Q. Open questions

The remaining questions are intentionally nonblocking for function-result
semantics:

1. Should ignoring an ordinary non-Unit value without `discard` be an error, a
   warning, or accepted by default? This changes diagnostic policy, not
   evaluation or exit facts.
2. What are the concrete spellings for Read/Consume Match, Consume parameter
   boundaries, closures, and structured propagation? Their semantic interfaces
   are fixed here, but syntax remains under the North Star's surface-freeze
   process.
3. Which types/operations are must-handle or nondiscardable, and what explicit
   domain operation abandons them? The required authority boundary is fixed;
   the future obligation system owns its catalog.
4. Which termination proofs will the compiler attempt beyond structurally
   obvious non-returning control flow? Failure to prove divergence must remain
   conservative and must never imply Unit.
5. Does bootstrap/compiler corpus experience justify keeping the same-frame
   return/discard rule in its current strict form for the first stable language
   version? Step 231 adopts the rule so implementation is deterministic; only
   real corpus evidence should reopen it.

None of these questions allows parser, HIR, or CFG code to choose a different
result type, tail rule, control effect, or ownership transfer.

## Julia-like ergonomics stress test

### Physics corpus

```duj
function kinetic_energy(p: Vector<Float64>, mass: Float64) -> Float64
    dot(p, p) / (2.0 * mass)
end

function rk_step(state, dt)
    k1 = rhs(state)
    k2 = rhs(state + 0.5 * dt * k1)
    state + dt * k2
end

function newton_step(x, f, df)
    x - f(x) / df(x)
end

function monte_carlo_step(state, rng)
    candidate = propose(state, rng)
    if accept(candidate, state, rng)
        candidate
    else
        state
    end
end
```

The mathematics remains visually dominant. Local Move aggregate tails can use
compiler-managed result staging, so no ownership keyword is needed in the
ordinary local case. Total branch tails read naturally. Assignment yielding
Unit does not burden these examples because assignments are non-tail.

Newton iteration with an ordinary loop remains natural when the accumulator is
the explicit tail after the loop:

```duj
function solve(x0)
    x = x0
    for iteration in 1:max_iterations
        x = newton_step(x, f, df)
    end
    x
end
```

Making the loop itself Unit prevents the last iteration's incidental body value
from becoming a result, especially for zero iterations.

### Compiler corpus

```duj
function lookup(table, key)
    if has_key(table, key)
        table[key]
    else
        none()
    end
end

function parse_atom(tokens)
    token = peek(tokens)?
    match token
        Identifier(name) => identifier_node(name)
        Number(text) => number_node(parse_number(text)?)
        _ => unexpected_token(token)
    end
end

function visit(node)
    Consume Match node
        Binary(left, right) => combine(visit(left), visit(right))
        Literal(value) => literal_ir(value)
    end
end
```

Total if/match tails are concise, structured propagation avoids explicit-return
style pollution, and Consume Match makes the ownership-sensitive visitor case
auditable without changing result joining.

The same-frame return/discard rule is the main stress point. A lexer/parser
helper often wants early returns and may call APIs whose status is deliberately
ignored. The rule remains workable if side-effect APIs return Unit, fallible
APIs use `?` or explicit handling, and genuinely separate work moves to a
helper. It becomes ceremony if ordinary libraries routinely return non-Unit
status values that callers ignore. Real bootstrap code must measure this before
the syntax is permanently versioned.

The rule does not increase Level 1 burden: typical physics functions use
implicit tails, ordinary Unit side-effect calls, and rare discard. Level 4
compiler code receives explicit frame-level discipline rather than pervasive
ownership annotations.

## Prior art and deliberate DualJ choices

Authoritative references consulted:

- Julia functions return the last evaluated expression; explicit return exits
  immediately; bare return conventionally returns `nothing`:
  <https://docs.julialang.org/en/v1/manual/functions/>.
- Julia compound blocks and `if` return selected last-expression values, while
  its assignments evaluate to the RHS:
  <https://docs.julialang.org/en/v1/manual/control-flow/> and
  <https://docs.julialang.org/en/v1/manual/variables/>.
- Rust blocks use a final operand or Unit, `if` without an executed arm yields
  Unit, divergence uses `!`, and ordinary `for`/`while` yield Unit:
  <https://doc.rust-lang.org/reference/expressions/block-expr.html>,
  <https://doc.rust-lang.org/reference/expressions/if-expr.html>, and
  <https://doc.rust-lang.org/reference/expressions/loop-expr.html>.
- Rust match arm types join, match ownership depends on scrutinee/binding mode,
  and must-use diagnostics remain distinct from `_` intent:
  <https://doc.rust-lang.org/reference/expressions/match-expr.html>,
  <https://doc.rust-lang.org/reference/expressions/underscore-expr.html>, and
  <https://doc.rust-lang.org/reference/attributes/diagnostics.html>.
- Kotlin treats `if` as a value expression when total, represents return/break/
  continue with bottom `Nothing`, and has a real Unit value:
  <https://kotlinlang.org/docs/control-flow.html>,
  <https://kotlinlang.org/docs/returns.html>, and
  <https://kotlinlang.org/docs/functions.html>.
- Swift requires exhaustive branches for conditional expressions, permits
  never-returning branches, and separates unused-result suppression through
  `@discardableResult`:
  <https://docs.swift.org/swift-book/ReferenceManual/Expressions.html> and
  <https://docs.swift.org/swift-book/ReferenceManual/Attributes.html>.
- OCaml treats if/match as expressions and constrains imperative sequencing to
  Unit-shaped use:
  <https://ocaml.org/docs/mutability-imperative-control-flow>.
- Zig requires non-void values to be used or explicitly ignored and gives
  structured error propagation an early-return behavior:
  <https://ziglang.org/documentation/master/>.

Known precedent supports implicit tails, Unit, bottom/divergence, exhaustive
value branches, Unit ordinary loops, explicit ignored-result intent, and
separation of must-use diagnostics. No precedent is authority for DualJ.

The following are deliberate DualJ choices:

- assignment and mutation return Unit despite Julia familiarity;
- missing-else is acceptable for conditional execution but cannot silently
  supply a partial non-Unit demanded value;
- ordinary loops are Unit and have no break-with-value;
- return and discard cannot coexist in one callable frame;
- discard is a value transform, not an ownership/effect escape hatch;
- implicit tail ownership comes from result-transfer/lifetime authority rather
  than assignment or expression-oriented-language precedent;
- structured propagation is not counted as explicit return discipline.

The combination may be uncommon, but this research makes no originality claim.

## Formal source-result effect model

The future source semantic layer should use independent axes, conceptually:

```text
SourceResultEffect {
    reachableNormalFacts: abstract set<ResultFact>
    functionExits: abstract set<(ExitOrigin, ResultFact)>
    divergenceObserved: Bool
    loopTransfers: abstract set<(target, Break | Continue)>
    coverage: Incomplete | Complete
    usesExplicitReturn: Bool
    usesExplicitDiscard: Bool
}

ExitOrigin = ExplicitReturn | StructuredPropagation
```

This is a specification shape, not a production type request. The normal and
exit collections may be represented by the existing finite join analyses
rather than enumerating paths. Coverage must remain explicit.

### Sequential composition

For `A ; B`:

- abrupt effects from A are preserved;
- B's reachable effects are included only on normal paths of A;
- the normal value of A is ignored;
- if A has a normal continuation, the sequence's normal facts are B's normal
  facts; otherwise it has none;
- discipline bits are semantic-presence union even if B is unreachable;
- coverage is conservative and cannot become complete by dropping an unknown
  path.

### Branch join

For mutually exclusive branches:

- union function exits, divergence, and loop transfers;
- join/retain all normal path facts only when the surrounding value is
  demanded; ignored contexts preserve evaluation/effects without requiring a
  common outward value;
- OR discipline bits;
- coverage is complete only when branch/exhaustiveness coverage and each child
  coverage are complete.

Branch join is commutative and branch-order independent. The existing Step 230
joins provide the commutative, idempotent evidence reduction.

### Discard transform

Discard replaces every reachable normal fact with canonical Unit after the
obligation check. All abrupt axes and coverage are preserved. It ORs the
discard-usage bit. Applying discard twice is value-idempotent but records no
additional semantic power.

### Function boundary

At the callable boundary:

1. reject unresolved break/continue targets;
2. diagnose both discipline bits set;
3. turn each reachable outer normal fact into `NormalTail` evidence;
4. turn explicit-return facts into `ExplicitReturn` evidence;
5. normalize materialized structured-propagation result facts into the current
   Step 230 early-exit evidence bucket while retaining source origin;
6. turn proved non-returning path evidence into `Diverges`;
7. state coverage explicitly;
8. pass observations to `analyzeFunctionResultExitObservations`;
9. pass the signature expectation and resulting evidence to Step 230 checking,
   staging/lifetime, and projection authorities.

Nested callable declarations contribute only their outer declaration Unit;
their body effect is closed at a separate function boundary.

### Algebraic laws

The producer must preserve:

```text
branchJoin(A, B) == branchJoin(B, A)
branchJoin(A, A) == A                 (abstract evidence)
sequence(sequence(A, B), C)
    == sequence(A, sequence(B, C))   (same reachability/targets)
discard(E).abrupt == E.abrupt
discard(E).normal == mapNormalToUnit(E.normal)
divergence contributes no ResultFact
functionBoundary(nested(E)) isolates E
discipline(E) is independent of CFG reachability
```

Associativity is qualified by lexical scope creation and target resolution;
rebracketing must not change scope or control targets.

## R. Candidate normative constitution

The following clauses are ready to govern implementation:

1. Every callable body has a semantic function-tail destination.
2. Sequence/block/branch propagation defines tail context compositionally.
3. Empty blocks, assignment, mutation, declarations, ordinary loops, and
   normally completing discard produce Unit.
4. Total if/match branch tails produce values; abrupt arms contribute no local
   value.
5. Missing else supplies an implicit Unit false path and cannot form a partial
   demanded non-Unit value.
6. Match is exhaustive; Read Match cannot manufacture Move authority and
   Consume Match is explicit consuming authority.
7. Ordinary for/while and unit break produce Unit; continue produces no value;
   break-with-value is absent.
8. Return targets the nearest callable, bare return means `return ()`, and
   return escapes all non-callable constructs including discard.
9. Discard transforms only normal outward values to Unit after obligation
   approval.
10. Explicit return and explicit discard may not both be semantically present
    in one callable frame; unreachable presence counts; nested callables reset
    the rule.
11. Structured propagation is a separate early-exit origin, does not conflict
    with discard, and is normalized only at the Step 230 evidence adapter.
12. Divergence is bottom, not Unit or a value type.
13. Implicit and explicit results share Step 230 transfer authority; neither
    inherits assignment semantics.
14. Borrowed parameter tails remain borrowed unless Consume boundary authority
    exists; local owned aggregate tails can be compiler-staged Moves.
15. Exact `-> T` mismatch is not conversion.
16. Result-discipline style is not a public contract fact.

## S. Implementation prerequisites

Implementation prerequisites, in order:

1. a real lexer/parser that records source structure and spans only;
2. callable-frame and control-target resolution, including fresh nested frames;
3. typed expression facts including canonical Unit;
4. a source-result-effect analysis implementing the algebra above;
5. ownership/relation/lifetime derivation for normal and early result values;
6. an obligation query before discard erasure;
7. an adapter that emits only the frozen Step 230 facts;
8. diagnostics with source origins;
9. CFG lowering after the source semantic rules are executable and tested.

No parser/HIR/CFG layer may own or invent:

- result type inference, compatibility, or implicit conversion;
- the meaning of Unit or divergence;
- branch result joins;
- result ownership, relation, or lifetime;
- Move/Copy result staging or cleanup transfer;
- discardability of must-handle/resource values;
- public contract projection;
- a value-producing ordinary loop or break-with-value;
- a rule that discard swallows abrupt control;
- reachability-dependent return/discard legality.

## T. GO/HOLD recommendation

The only nonblocking future choices are concrete grammar/spelling for closure,
Match mode, `?`, and explicit Consume; ordinary unused-result diagnostic
severity; the obligation registry's concrete API; and the proof algorithm used
to recognize additional divergence. None permits a producer to invent result
semantics.

## Final recommendation

The source-level Function Result Discipline is sufficiently specified for a
parser/HIR/CFG producer to be implemented without inventing new result
semantics, provided structured propagation is not lowered until its separate
error algebra can materialize complete error-path result facts.

```text
STEP_231_FUNCTION_RESULT_DISCIPLINE_GO
```
