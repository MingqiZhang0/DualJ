# DualJ Result Alternatives v0 — Normative Design and Implementation Specification

> **Historical research record — Historical Syntax Epoch: pre-0.0.1.**
> Code examples in this document may use pre-0.0.1 surface syntax (for
> example colon-typed `name : Type` declarations or the `result`-era
> handler spelling) and are **not** current executable DualJ authority.
> The current 0.0.1 language surface is defined by the DLR under
> `language-reference/source/docs/`.

Status: **Implementation Candidate / Normative Freeze Candidate**  
Target feature: **Function Result Alternatives**  
Primary surface form: `A ? B! ? C`  
Target repository for implementation: `/home/mingqi-zhang/dev/projects/DualJ_DEV`  
Pre-feature baseline: **SEALED** on 2026-08-17

---

## 0. Purpose

This document defines the first implementation version of DualJ function result alternatives.

The feature allows a function to declare several mutually exclusive ways in which one invocation may complete:

```duj
function parse(String text) -> Int64 ? Float64 ? ParseError!
```

The contract above means:

- `Int64` is a NORMAL result alternative.
- `Float64` is a NORMAL result alternative.
- `ParseError!` is an ERROR result alternative.
- Exactly one declared alternative is active when the call completes.
- `!` marks the **role of that result alternative**, not a new type.
- The feature is a **function-completion protocol**, not a general union type.

The design goal is to give DualJ precise multi-outcome function semantics without turning `?` into a general data union, without introducing exceptions, without introducing algebraic effects, and without allowing execution policy to alter application semantics.

## 0.1 Conformance applicability taxonomy

This specification distinguishes present obligations from future interaction rules:

- **MANDATORY_NOW** — required for Result Alternatives v0 on the currently defined source/runtime surface. A failure blocks conformance.
- **CONDITIONAL_ON_EXISTING_SURFACE** — mandatory only when the named language surface already exists in the implementation being certified.
- **DEFERRED_FUTURE_INTERACTION** — a preserved rule that must govern a future feature if that feature is introduced; Result Alternatives v0 must not implement that feature merely to exercise the interaction.
- **NOT_APPLICABLE** — the named source surface is absent from current DualJ, so no source/runtime conformance test can be required now. The associated semantic rule remains recorded where applicable.

Unavailable future surfaces do not turn an otherwise conforming current feature into `BLOCKED`. A final Result Alternatives v0 verdict is `PASS` when every **MANDATORY_NOW** obligation and every applicable **CONDITIONAL_ON_EXISTING_SURFACE** obligation passes, while deferred or unavailable interactions are reported honestly under their taxonomy.

---

# 1. Constitutional Position

## 1.1 `.duj` remains semantic authority

The existing DualJ constitutional rule remains unchanged:

> `.duj` source owns application semantics.  
> Policy may change how a legal program executes, but not what the program means.

Result alternatives therefore belong to `.duj` semantics.

A `.policy`, backend, optimizer, target, or execution strategy may not:

- add or remove alternatives;
- change NORMAL into ERROR or ERROR into NORMAL;
- silently prove an alternative impossible and remove the caller's source-level obligation;
- choose a different alternative;
- change propagation rules;
- change cleanup/lifetime behavior;
- change observable sequencing.

## 1.2 This is not a general union type

The following interpretation is rejected:

```text
A ? B! ? C
=
Union<A, B, C>
```

The following are also rejected:

```text
Optional
Nullable
anonymous enum value
general tagged union value
general sum type syntax
general pattern-matching type
```

The correct conceptual model is:

> A function result contract is a **closed tagged sum over possible function completions**.

It is a **computation-level closed sum**, not a **data-level sum**.

The implementation may internally use a tagged carrier, CFG edges, a discriminator, successor blocks, a status register, a niche encoding, or another equivalent representation. None of those representations become source-level types.

## 1.3 This is not an exception system

`E!` does not mean:

```text
throw E
exception E
panic E
stack unwinding
landingpad
catchable runtime exception
```

An ERROR alternative is a declared terminal way for a function call to complete.

ERROR propagation is ordinary structured control flow.

There is no implicit exception stack and no requirement to lower `!` through LLVM exception-handling machinery.

## 1.4 This is not an algebraic effect system

This feature does not introduce:

- resumable handlers;
- captured continuations;
- effect rows;
- effect polymorphism;
- effect inference;
- user-defined operations with `resume`;
- `handle`/`resume` semantics.

When a callee produces one of its result alternatives, that callee has completed.

The caller may inspect, propagate, discard, or handle the result, but cannot resume the completed callee.

---

# 2. Core Semantic Model

For specification reasoning only, a result contract can be viewed as two finite sets:

```text
N = set of NORMAL canonical payload types
E = set of ERROR canonical payload types
```

For example:

```duj
function f() -> Int64 ? Float64 ? ParseError! ? IOError!
```

corresponds conceptually to:

```text
N = { Int64, Float64 }
E = { ParseError, IOError }
```

This `N/E` notation is **not new DualJ syntax**.

## 2.1 Exactly one active alternative

After a successful function completion through this protocol:

> Exactly one declared result alternative is active.

There is no semantic third state such as:

```text
valueless
unknown
partially active
multiple active alternatives
```

A backend may transiently use implementation states internally, but they are not valid source semantics and must not become observable.

## 2.2 Alternative identity

For v0, a result alternative is identified by:

```text
canonical payload type
+
role (NORMAL or ERROR)
```

Source order is not semantic identity.

Therefore:

```duj
-> A ? B! ? C
```

and:

```duj
-> C ? A ? B!
```

describe the same semantic set of alternatives.

Source order may still be preserved for formatting, documentation, diagnostics, and source mapping. It must not determine runtime branch priority.

---

# 3. Surface Grammar

## 3.1 Function result contract

Normative grammar candidate:

```text
FunctionResultContract
    := ResultAlternative ('?' ResultAlternative)*

ResultAlternative
    := TypeExpr ['!']
```

Examples:

```duj
function f() -> Int64
```

```duj
function f() -> Int64 ? String!
```

```duj
function f() -> Int64 ? Float64 ? ParseError!
```

```duj
function f() -> IOError! ? ParseError!
```

All are valid forms once this feature is implemented.

## 3.2 `!` belongs to ResultAlternative, not TypeExpr

This is a hard rule.

`!` is not part of ordinary type syntax.

Valid:

```duj
function f() -> ParseError!
```

Valid in result-case selector:

```duj
case ParseError! err
```

Invalid:

```duj
String! message
```

Invalid:

```duj
Vector<String!>
```

Invalid:

```duj
function f(String! error) -> Int64
```

Invalid:

```duj
struct S
    String! error
end
```

`ParseError!` is not a type named `ParseError!`.

Inside a selected branch:

```duj
case ParseError! err
```

the binding is:

```text
err : ParseError
```

not:

```text
err : ParseError!
```

---

# 4. Canonical Duplicate Rule

In v0, the same canonical payload type may occur at most once in the entire function result contract, regardless of role.

Reject:

```duj
function f() -> A ? A
```

Reject:

```duj
function f() -> A! ? A!
```

Reject:

```duj
function f() -> A ? A!
```

Transparent aliases resolving to the same canonical type also collide.

Conceptually:

```duj
alias Name = String
function f() -> Name ? String!
```

must be rejected if `Name` and `String` have the same canonical type.

This canonical-identity rule is **MANDATORY_NOW**. A source fixture spelling a transparent alias is **NOT_APPLICABLE** while DualJ has no transparent-alias declaration surface. Transparent aliases are **CONDITIONAL_ON_EXISTING_SURFACE** once that surface exists; Result Alternatives v0 must not invent an alias system solely to construct this fixture.

## 4.1 Why this restriction exists

v0 has no explicit alternative constructor or alternative label. Therefore payload canonical type is used as part of alternative identity.

Allowing the same canonical type twice would create ambiguity in producer selection, exhaustive handling, forwarding, branch dispatch, and diagnostics.

This is a **source disambiguation restriction**, not a claim that the runtime cannot represent duplicate payload types.

A future explicit labeled/nominal result-alternative mechanism could revisit this restriction.

## 4.2 Generic hidden collisions

A future generic declaration such as:

```duj
function f<T>() -> T ? String!
```

would collide when `T = String`.

Therefore generic result-row/result-alternative polymorphism is **deferred**.

Do not silently collapse alternatives after substitution. Do not implement result-row polymorphism in v0.

---

# 5. Ordinary Value World vs Result-Outcome World

## 5.1 No ordinary hidden union type

The compiler must not make a result-alternative call behave like an ordinary value of a hidden type such as:

```text
UnresolvedResult<A, B, E>
```

in the ordinary type system.

The implementation may have an internal semantic object representing a call whose result still requires elimination, but that object must not become a source TypeExpr, storable ordinary value, variable type, field type, container element type, generic value argument, or operator operand type.

## 5.2 Ordinary value boundary

An expression entering ordinary value semantics must have one ordinary type at that point.

Therefore, if:

```duj
function parse() -> Int64 ? Float64 ? ParseError!
```

then these are invalid:

```duj
x = parse()
```

```duj
foo(parse())
```

```duj
parse() + 1
```

unless an explicit result-elimination operation turns the call into an ordinary value first.

---

# 6. The Five v0 Result Operations

A nontrivial result call must be resolved or transported through one of these mechanisms:

1. ordinary projection;
2. `try`;
3. exhaustive `handle` statement;
4. `discard`;
5. direct forwarding.

These are different semantic operations.

---

# 7. Ordinary Projection

If a function result contract contains exactly one NORMAL alternative and zero ERROR alternatives, then an invocation automatically produces an ordinary value.

Example:

```duj
function count() -> Int64
Int64 n = count()
```

This preserves all existing single-result function semantics.

---

# 8. `try`

## 8.1 Surface syntax

v0 candidate:

```text
TryResultExpression
    := 'try' CallableInvocationExpression
```

Examples:

```duj
String text = try read()
```

```duj
return try parse()
```

```duj
foo(try load())
```

After EO-0 sequencing is respected, the NORMAL result may participate in ordinary expression syntax:

```duj
Int64 x = (try f()) + 1
```

## 8.2 Operand narrow, placement general

Hard principle:

> `try` consumes exactly one callable invocation result protocol.

`try` does not consume an arbitrary result-valued expression algebra.

Do not implement `try Expression` as a general region. Do not make one `try` implicitly cover nested sibling calls.

If both calls are nontrivial:

```duj
try outer(inner())
```

must not resolve `inner()` automatically.

The caller must resolve each callable boundary explicitly, for example:

```duj
try outer(try inner())
```

if otherwise legal.

## 8.3 `try` legality

Suppose:

```duj
function f() -> A ? E1! ? E2!
```

Rules:

```text
NORMAL count = 0
    INVALID in v0

NORMAL count = 1
    potentially valid

NORMAL count >= 2
    INVALID

ERROR count
    0..N
```

## 8.4 `try` with zero ERROR alternatives

If:

```duj
function f() -> A
```

then:

```duj
A x = try f()
```

is valid and semantically identity.

A future lint may report `unnecessary try`, but this is not a correctness error.

## 8.5 `try` with zero NORMAL alternatives

If:

```duj
function fail() -> IOError! ? ParseError!
```

then:

```duj
try fail()
```

is invalid in v0.

Making it legal would require a bottom/Never/unreachable expression model, which is deferred.

## 8.6 `try` with multiple NORMAL alternatives

If:

```duj
function f() -> Int64 ? Float64 ? IOError!
```

then:

```duj
try f()
```

is invalid.

Expected type must not filter alternatives.

Reject:

```duj
Int64 x = try f()
```

The compiler must not choose the `Int64` alternative merely because the expected type is `Int64`.

## 8.7 `try` semantics

For:

```duj
function f() -> A ? E1! ? E2!
```

`try f()` behaves conceptually as:

```text
A NORMAL
    -> ordinary A
    -> continue current expression

E1 ERROR
    -> exact propagation from current function

E2 ERROR
    -> exact propagation from current function
```

No ordinary union value exists.

---

# 9. Exact ERROR Propagation

Every ERROR alternative propagated by `try` must be legal in the enclosing function.

Minimum requirements:

```text
same canonical payload type
same ERROR role
legal payload transport
legal lifetime/escape
legal ownership transfer
```

No v0 automatic conversion is allowed.

Do not do subtype widening, ordinary widening, automatic error wrapping, or ERROR-to-NORMAL reclassification.

Example:

```duj
function read() -> String ? IOError!

function count() -> Int64 ? IOError!
    String text = try read()
    text.length()
end
```

This is legal. The enclosing function does not need `String` in its own result contract. Only propagated ERROR alternatives require outgoing compatibility.

---

# 10. Exhaustive `handle` Statement

## 10.1 Surface syntax

Normative v0 candidate:

```duj
handle parse(text)

case Int64 value
    ...

case Float64 value
    ...

case ParseError! err
    ...

end
```

The handler keyword is `handle`. The branch keyword is `case`. `result` is an ordinary identifier and has no handler meaning.

Do not use `handle`, `match`, `switch`, `catch`, or `resolve` for v0.

## 10.2 Handler grammar

```text
ResultHandlingStatement
    := 'handle' CallableInvocationExpression
       ResultCase+
       'end'

ResultCase
    := 'case' ResultAlternative [Identifier]
       Statement*
```

`ResultAlternative` is the same grammar object used in the function result contract.

---

# 11. Handler Exhaustiveness

Every declared result alternative must be handled exactly once.

Given:

```duj
function f() -> A ? B! ? C
```

this is complete:

```duj
handle f()

case A a
    ...

case B! b
    ...

case C c
    ...

end
```

Reject missing alternatives, extra alternatives, duplicate alternatives, and wrong roles.

If the contract contains `B!`, then `case B` must be rejected.

Recommended diagnostic shape:

```text
handle case role mismatch:
    declared alternative: B!
    written case: B
```

Handler coverage uses canonical type identity plus role.

---

# 12. No Wildcard / Default / Guards / Grouping / Fallthrough

Do not implement in v0:

```duj
case _
default
else
case Int64 value if value > 0
case A | B
case A ? B
```

Do not implement fallthrough.

Do not require `break` at the end of a case.

Each exact alternative selects one branch. Source order is not branch priority.

If the caller does not care about any alternative, use `discard f()`.

---

# 13. Branch Binder

## 13.1 Non-Unit binder

```duj
case Int64 value
```

binds:

```text
value : Int64
```

```duj
case ParseError! err
```

binds:

```text
err : ParseError
```

`!` does not enter the local type.

## 13.2 Binder optional for non-Unit

Both are valid:

```duj
case IOError! err
```

```duj
case IOError!
```

Missing binder means the caller explicitly acknowledges the alternative but does not need access to the payload.

## 13.3 Binderless cleanup timing

For:

```duj
case String!
    recover()
```

conceptual sequence:

```text
select exact alternative
-> no binder exists
-> explicitly consume active payload
-> perform required payload cleanup
-> begin branch body
```

Do not keep an invisible inaccessible owner alive until case end.

---

# 14. Unit

Canonical v0 syntax:

```duj
case Unit
```

and:

```duj
case Unit!
```

Binders are forbidden:

```duj
case Unit value
case Unit! error
```

Both invalid.

`Unit!` is not `Never`.

---

# 15. Branch Selection Must Be Non-Destructive

Handler dispatch conceptually proceeds:

```text
1. inspect active alternative identity non-destructively
2. select exact case
3. only then transfer/bind/discard the active payload
```

Do not consume a payload while testing whether another case matches.

This is especially important for Move/noncopyable payloads.

---

# 16. Branch Scope

Case bindings are branch-local.

```duj
handle f()

case Int64 value
    use(value)

case Float64 value
    use(value)

end
```

The two `value` names are separate bindings.

No binding named `value` is synthesized after the handler. Never create an implicit `Int64 | Float64` join.

---

# 17. Result Handler Is Statement-Only

`handle ... end` is a statement, not an expression value.

Do not implement:

```duj
Int64 x = handle f()
    ...
end
```

But statement-only does not imply mandatory fallthrough.

This is valid if every reachable case terminates:

```duj
function f() -> Int64

    handle g()

    case A a
        return 1

    case B! err
        return 2

    end

end
```

The handler produced no `Int64`; the CFG simply has no reachable successor after it.

---

# 18. `discard`

`discard` accepts any result contract.

Example:

```duj
discard save()
```

If:

```duj
save() -> Unit ? IOError!
```

both outcomes are explicitly acknowledged and consumed.

`discard` means evaluate the call once; whichever result alternative is active is consumed according to normal payload cleanup semantics.

## 18.1 `discard` vs `discard try`

These are not equivalent.

```duj
discard save()
```

consumes all alternatives locally.

```duj
discard try save()
```

applies `try` first, so ERROR alternatives must propagate.

An outer `discard` cannot retroactively cancel `try` propagation.

---

# 19. Bare Nontrivial Result Calls

A nontrivial result call used as a statement must not silently disappear.

If:

```duj
function f() -> A ? B
```

then:

```duj
f()
```

is invalid.

The same applies to `A ? E!` and `E!`.

Use `discard`, `handle`, `try`, or direct forwarding as appropriate.

---

# 20. Function Result Production Authority

The same function-exit authority must govern explicit `return` and tail result production.

Do not create separate semantic systems for them.

The existing `SourceResultProducer` or its authoritative successor should remain the single result-production authority.

---

# 21. Ordinary Producer vs Direct Forwarding

This distinction is constitutional.

## 21.1 Ordinary producer

```duj
function makeError() -> IOError

function f() -> Int64 ? IOError!
    return makeError()
end
```

`makeError()` produces ordinary `IOError`. The enclosing result context may classify that ordinary value as `IOError!`.

## 21.2 Direct forwarding

```duj
function makeError() -> IOError!

function f() -> IOError
    return makeError()
end
```

must be invalid.

The unresolved callee result preserves its role.

## 21.3 Handling discharges the old role

This may be legal:

```duj
function f() -> IOError

    handle makeError()

    case IOError! err
        return err

    end

end
```

Inside the case, `err` is ordinary `IOError`, so the enclosing function may produce a new NORMAL role according to its own contract.

---

# 22. Direct Forwarding Rule

An unresolved callee result contract may be forwarded only if every possible active alternative has an exact legal target.

Conceptually:

```text
source NORMAL set subset target NORMAL set
source ERROR set  subset target ERROR set
```

Additionally every payload transport must satisfy existing ownership, lifetime, escape, View, and storage-dependency rules.

Direct forwarding performs no ordinary conversion.

Example:

```duj
inner() -> Int64 ? IOError!
outer() -> Float64 ? IOError!
```

```duj
return inner()
```

is invalid even if ordinary DualJ allows `Int64 -> Float64` lossless formation.

---

# 23. `return try call()` Is Different

With:

```duj
inner() -> Int64 ? IOError!
outer() -> Float64 ? IOError!
```

this may be valid:

```duj
return try inner()
```

because:

```text
inner ERROR
    -> exact error propagation

inner NORMAL Int64
    -> try removes old result role
    -> ordinary Int64
    -> ordinary enclosing result formation
    -> existing legal Int64 -> Float64 formation, if permitted
```

Therefore `return inner()` and `return try inner()` must not share one semantic shortcut.

---

# 24. Producer Selection for Ordinary Values

When an ordinary payload appears in a function result-demanded context:

1. determine its ordinary static semantic type;
2. try exact canonical alternative match first;
3. only if no exact match exists, use already-approved ordinary contextual formation/lossless widening rules;
4. zero candidates -> mismatch;
5. one candidate -> select;
6. more than one candidate -> ambiguity.

Do not add source-order preference, NORMAL-over-ERROR preference, result-specific conversion ranking, or runtime RTTI alternative selection.

---

# 25. Static Type, Not Dynamic Type

If a future type system has `Dog <: Animal` and a contract has both `Animal` and `Dog`, producer selection follows ordinary static type rules.

Do not inspect the runtime object to choose an alternative.

---

# 26. `if` in Function Result Context

Result-demanded context may be distributed into terminal branches.

```duj
function f(Bool flag) -> Int64 ? String!
    if flag
        42
    else
        "bad"
    end
end
```

Do not compute `join(Int64, String)` and do not create an anonymous union.

Validate each terminal branch against the enclosing contract.

Outside result context, ordinary heterogeneous joins remain governed by existing DualJ rules.

---

# 27. `while`, `break`, `continue`

Result alternatives do not introduce loop-result protocols.

```duj
while try condition()
    ...
end
```

may be legal if `condition() -> Bool ? E!` and `E!` can propagate.

But result alternatives do not make `break f()` into a result-forwarding mechanism.

Inside cases, `return`, `break`, and `continue` use ordinary CFG/scope-exit machinery.

---

# 28. Unified Scope-Exit / Cleanup Authority

Do not implement separate cleanup loops for `return`, `try` error propagation, `break`, `continue`, or result-case fallthrough.

These transfers must feed one authoritative scope-exit/cleanup mechanism.

That authority determines which locals and temporaries leave scope, which values were moved, which owners remain live, which cleanup actions are required, and which View/storage dependencies end.

---

# 29. Outgoing Payload Transfer Order

When a value leaves the current function through ordinary return, direct forwarding, or `try` error propagation, outgoing payload ownership must be established before destroying the frame/storage from which the payload is sourced.

Conceptual order:

```text
1. evaluate/obtain active outgoing payload
2. validate outgoing transport legality
3. transfer payload into outgoing ownership/location
4. mark source moved/consumed
5. cleanup scopes being exited
6. transfer control to caller
```

Never destroy the source frame first and then attempt to recover the outgoing payload.

---

# 30. Move / Cleanup-Bearing Payloads

ERROR role does not alter ordinary ownership semantics.

If `String` is Move/cleanup-bearing, then:

```duj
case String! err
```

transfers the active `String` payload into ordinary branch-local ownership `err`.

If the branch later returns `err`, ownership transfers outward according to existing return rules.

Inactive alternatives are never constructed and never destroyed.

---

# 31. View / Escape / Storage Dependencies

Result transport must preserve all existing lifetime restrictions.

It must never extend a View lifetime, convert a View into ownership, erase an escape restriction, detach a payload from a StorageObject dependency, or allow a result wrapper to launder a shorter lifetime into a longer one.

Therefore same canonical type + same role is necessary but not sufficient for forwarding.

---

# 32. EO-0 — Sequential Evaluation Constitution

This feature depends on deterministic source sequencing.

EO-0 is a core-language constitution, not a result-specific effect rule.

EO-0 constitutional rule for the current surface (**MANDATORY_NOW**):

> For ordinary synchronous eager constructs, unconditional sibling subexpressions are evaluated exactly once in deterministic source order. A later sibling does not begin before the earlier sibling completes. Conditional constructs evaluate only the children selected by their own control rules.

Policy/backend optimization may reorder physically only when application semantics are preserved.

## 32.1 Eager binary operators

For:

```duj
left() + right()
```

observable evaluation:

```text
left
then right
then operator
```

If `left` leaves abruptly, `right` is not evaluated.

If `right` leaves abruptly, the operator is not performed. Effects completed before either abrupt edge are not rolled back.

## 32.2 Calls

```duj
callee(a(), b(), c())
```

observable sequence:

```text
1. evaluate callable/receiver
2. evaluate a
3. evaluate b
4. evaluate c
5. invoke callable
```

If an argument leaves abruptly, later arguments are not evaluated, the callable is not invoked, and earlier effects are not rolled back.

## 32.3 Indexing

**NOT_APPLICABLE** in the current DualJ source surface. Index expressions and array/index places do not presently exist. This subsection is a **DEFERRED_FUTURE_INTERACTION**, not a Result Alternatives v0 blocker.

```duj
base()[i()][j()]
```

required constituent evaluation when indexing is introduced:

```text
base
i
j
then access
```

## 32.4 Short-circuit logic

`&&` and `||` are **NOT_APPLICABLE** to current DualJ because that syntax is absent. If introduced, this **CONDITIONAL_ON_EXISTING_SURFACE** rule applies: evaluate the left operand first and the right only when required. EO-0 must never reclassify short-circuit syntax as an eager sibling construct.

## 32.5 `if`

Evaluate the condition first and execute only the selected branch.

---

# 33. EO-0 and `try`

For:

```duj
left() + (try middle()) + right()
```

if `middle()` produces ERROR:

```text
left executes
middle executes
right does not execute
remaining arithmetic does not execute
ERROR propagates
```

No prior valid side effect is rolled back.

`try` is short-circuit control flow, not a transaction.

---

# 34. Assignment: Destination Designation vs Mutation

Do not equate destination designation, write/exclusive activation, and store commit.

They are separate semantic/access events.

Current DualJ assignment targets only ordinary bindings. For `x = rhs()`, the binding destination is already designated, RHS is evaluated once, and one legal assignment/store occurs only after normal RHS completion. ERROR propagation performs no final assignment and rolls back no earlier effect. This current binding rule is **MANDATORY_NOW**.

General place, array, and index assignment are **NOT_APPLICABLE** in the current source surface. Sections 34.1-34.6 preserve a **DEFERRED_FUTURE_INTERACTION** and must not be implemented merely to remove an N/A result.

## 34.1 Destination constituent evaluation

For:

```duj
base()[index()] = rhs()
```

required rule when a general place/index surface is introduced:

```text
1. evaluate destination constituent expressions in source order
   - base()
   - index()
2. establish/fix the logical destination identity
3. evaluate rhs()
4. if RHS completes normally:
       perform one legal store to the previously designated destination
   if RHS leaves abruptly:
       perform no final store
```

LHS constituent expressions are not reevaluated after RHS.

## 34.2 Destination identity

If LHS designates StorageObject `S` before RHS, rebinding the original source binding during RHS must not silently retarget the assignment to another StorageObject `T`.

## 34.3 Destination designation is not automatic exclusivity

Evaluating destination source expressions does not automatically mean Exclusive or NoAlias begins immediately.

Preserve:

```text
Mutation != Exclusive != NoAlias
```

Write/exclusive activation remains controlled by ordinary access/ownership semantics.

## 34.4 Preserve provenance and lifetime

Do not lower pending destinations to provenance-free raw addresses that can silently become invalid while RHS runs.

Retain enough StorageObject/provenance/lifetime/projection information for a legal store.

## 34.5 RHS failure is not rollback

For:

```duj
array[nextIndex()] = try read()
```

if `read()` produces ERROR:

```text
array evaluation happened
nextIndex() side effects happened
read() happened
final assignment store did not happen
previous side effects are not rolled back
```

This example becomes a conformance requirement only when a general array/index assignment surface exists.

## 34.6 Commit safety

If RHS can invalidate properties of the pending destination, the implementation must preserve or revalidate what is required for safe commit.

The source specification does not freeze whether the implementation uses reservation, revalidation, stable storage, or another proven-safe mechanism.

---

# 35. Compound Assignment Boundary

EO-0 must not define generalized compound assignment as `move old lhs out -> evaluate rhs -> compute -> store` for every type.

That model is incomplete for Move-only or cleanup-bearing values.

For v0:

- preserve existing scalar/numeric compound assignment semantics;
- resolve the existing binding target exactly once;
- evaluate RHS exactly once;
- do not let operand type silently change source evaluation order;
- do not generalize Move-only/user-defined compound mutation semantics as part of this result feature.

Non-binding LHS constituent rules are **DEFERRED_FUTURE_INTERACTION** because such targets are absent today.

Generalized noncopyable compound mutation is deferred.

---

# 36. IR / CFG Requirements

Result-dependent control flow must be visible to compiler analysis and optimization.

Do not hide `ERROR -> leave current function` inside an opaque ordinary value-producing SSA op.

Before generic ownership, dataflow, reordering, speculation, cleanup, or buffer-lifetime passes operate on result-aware code, the result-dependent control-flow edges must be visible through ordinary CFG or a correct control-flow interface understood by those passes.

## 36.1 Acceptable lowering shapes

A result-aware call may conceptually lower to:

```text
call
 |
 +-- NORMAL(payload) --> continuation block
 |
 +-- ERROR(payload)  --> propagation block
```

An exhaustive handler may lower to:

```text
call
 |
 +-- A(payload) --> case A block
 |
 +-- B(payload) --> case B block
 |
 +-- C(payload) --> case C block
```

MLIR `cf.switch`, block arguments, successor operands, or correct branch/region-branch interfaces are possible tools. The physical lowering is not frozen by this spec.

## 36.2 No automatic exception lowering

DualJ ERROR alternatives are not LLVM exceptions.

Do not automatically lower them through `invoke`, `landingpad`, `personality`, `catch`, or `resume`.

---

# 37. Reference Executor

The Reference Executor should prefer clarity and auditability.

A suitable conceptual representation is:

```text
active alternative identity
+
payload
+
role
```

Required behaviors:

```text
direct forwarding
    -> transfer same semantic alternative

try NORMAL
    -> expose ordinary payload

try ERROR
    -> structured function exit

result
    -> exact branch dispatch

discard
    -> consume active payload
```

---

# 38. SAME-V

Cross-backend semantic equivalence compares semantic behavior, not raw representation.

Compare at least:

```text
active semantic alternative
payload value
NORMAL/ERROR role
observable side-effect order
cleanup behavior
ownership/lifetime outcome
final program-visible result
```

Do not require same tag number, tag bits, payload layout, ABI packet, or niche encoding.

---

# 39. Static Callable Contract Authority

Caller obligations are determined by the static callable result contract.

If optimization proves one alternative unreachable for a specific call, source typing still follows the declared static contract.

This prevents Debug/Release, backend, or policy from changing source legality.

---

# 40. Callable Compatibility — Deferred but Constrained

A future callable-substitution rule may treat fewer possible outcomes as behaviorally narrower:

```text
source NORMAL subset target NORMAL
source ERROR subset target ERROR
```

with exact canonical identity and role.

However semantic substitutability does not imply ABI identity, and calls through a statically wider callable type obey the wider static contract.

Do not expand v0 into general callable variance redesign unless existing infrastructure requires a minimal bridge.

---

# 41. Entrypoint Boundary

v0 must not allow unresolved multi/error result protocols to escape the program entrypoint unless an explicit host termination mapping already exists.

Do not hardcode `ERROR -> print and exit 1` into `!`.

Arbitrary payloads such as `String!`, `Int64!`, or `SomeStruct!` do not inherently define host process exit behavior.

Keep current entrypoint rules unless a separate termination protocol is designed.

---

# 42. FFI / extern Boundary

v0 result alternatives are forbidden on foreign ABI boundaries unless an explicit ABI mapping exists.

Do not let policy choose whether `E!` becomes errno, status code, out parameter, or exception.

---

# 43. Async / Future Boundary

Async/detached/GPU/RPC execution is explicitly deferred.

A synchronous result outcome may be immediately projected, tried, handled, discarded, or forwarded.

A deferred computation returns a handle before the final outcome exists, which forces a first-class stored representation. That is a separate major language gate.

Do not silently make result alternatives first-class merely to support future async.

---

# 44. Generic Result Rows

Do not implement result row variables, open result rows, effect-row-style result polymorphism, or generic numbers of result alternatives.

v0 contracts are closed.

---

# 45. API Evolution

v0 result contracts are closed/frozen source contracts.

Adding an alternative can break exhaustive callers. Removing an alternative can also be source-breaking because an existing handler may contain an extra invalid case. Changing role or canonical payload type is breaking.

Do not introduce non-exhaustive handler syntax in v0.

---

# 46. Diagnostics

Diagnostics are part of the quality bar.

## 46.1 Unresolved result in ordinary value context

Conceptual shape:

```text
call to 'parse' has multiple result alternatives and cannot be used as an ordinary value

handle alternatives:
    Int64
    Float64
    ParseError!

resolve the call with 'try', 'handle', 'discard', or direct forwarding where legal
```

Only suggest `try` if the contract has exactly one NORMAL alternative.

## 46.2 `try` with multiple NORMAL alternatives

```text
'try' requires exactly one NORMAL result alternative

NORMAL alternatives:
    Int64
    Float64
```

## 46.3 Missing ERROR propagation target

```text
cannot propagate ParseError!:
the enclosing function does not declare ParseError!
```

If lifetime/escape is the blocker, diagnose that actual blocker.

## 46.4 Handler missing / extra / duplicate / role mismatch

Provide precise source-located diagnostics and canonical alternative names.

## 46.5 Unit binder

```text
Unit result alternatives do not bind a payload
```

---

# 47. Parser / Syntax Isolation

The parser must not broaden ordinary `TypeExpr`.

The result feature should have dedicated grammar entry points such as:

```text
FunctionResultContract
ResultAlternative
ResultHandlingStatement
ResultCase
TryResultExpression
```

Do not make ordinary type parsing accept `?` or suffix `!`.

---

# 48. Contextual Keyword Consideration

`result` is an ordinary identifier. `handle`, `case`, and `try` are globally reserved keywords in the current surface.

If doing so would require a disproportionate parser redesign, reserving them in v0 is acceptable.

This is an implementation choice, not a reason to change the surface semantics.

---

# 49. Required Implementation Architecture Principle

Do not implement the feature through several parallel authorities such as:

```text
AlternativeReturnChecker
TailAlternativeChecker
TryReturnChecker
HandlerReturnChecker
```

Preserve authoritative layers:

```text
function result authority
control-flow authority
scope-exit / cleanup authority
ordinary type authority
ordinary ownership/lifetime authority
```

Result alternatives should plug into those existing authorities.

---

# 50. Implementation Gate: Architecture Audit First

Before changing grammar, perform a bounded architecture audit of the current DualJ tree.

Locate and understand:

```text
function header parsing
result-type parsing
SourceResultProducer or equivalent
explicit return analysis
tail-result analysis
callable result contracts
ordinary conversion/result formation
call argument evaluation
binary evaluation
assignment
compound assignment
indexing
CFG/reachability
definite initialization
ownership state
String Move/cleanup
View/escape/lifetime
Reference Executor
MLIR lowering
DLR/canonical language docs
existing negative syntax tests
```

The goal is not to redesign the project. The goal is to map this specification onto current authorities.

---

# 51. Architecture Conflict Rule

If the audit finds a previously frozen/normative DualJ rule that directly contradicts this specification:

1. identify the exact conflict;
2. identify the existing normative authority/test;
3. do not silently rewrite unrelated language semantics;
4. stop that conflicting subpart;
5. report the conflict clearly.

If current behavior is merely an implementation accident with no normative/test authority, align it carefully with this specification and add regression tests.

---

# 52. Mandatory Test Matrix

Implementation is not complete when parsing succeeds.

## 52.1 Header parsing

Valid:

```text
-> A
-> A ? B
-> A ? E!
-> E1! ? E2!
-> A ? B! ? C
```

Invalid malformed syntax:

```text
leading ?
trailing ?
double ??
detached !
double !!
missing type
ordinary TypeExpr containing ?
ordinary variable type containing !
```

## 52.2 Canonical duplicate rejection

Test `A ? A`, `A! ? A!`, and `A ? A!` now. The canonical transparent-alias collision rule remains normative, but its source fixture is **NOT_APPLICABLE** until a transparent-alias surface exists.

## 52.3 `try`

Test:

```text
one normal / zero errors
one normal / one error
one normal / several errors
zero normal
two normals
missing enclosing error target
exact error propagation
no error conversion
nested calls
call arguments
return try
discard try
```

## 52.4 Handler

Test:

```text
all alternatives
missing case
extra case
duplicate case
role mismatch
source order irrelevant
binder present
binder absent
Unit
Unit!
Unit binder rejection
branch-local scopes
no fallthrough
all branches return
mixed return/fallthrough
break
continue
```

## 52.5 Ordinary vs forwarding

Test:

```text
ordinary E -> enclosing E!
unresolved E! cannot become enclosing E NORMAL
handling E! -> ordinary E -> may produce new role
direct forwarding exact subset
direct forwarding cannot ordinary-convert NORMAL
return try may re-enter ordinary conversion
```

## 52.6 Control-flow joins

Test:

```text
if in result-demanded tail position
explicit return inside if
no anonymous union join
ordinary variable joins remain unchanged
handler fallthrough reachability
all-cases-terminate reachability
```

## 52.7 Sequencing

At minimum:

```text
call arguments left-to-right
try aborts later call arguments
binary sibling sequencing according to EO-0
binding assignment error-before-store
RHS error -> no final store
no rollback of prior eager sibling/RHS side effects
```

Index constituent sequencing and general assignment-destination sequencing are **CONDITIONAL_ON_EXISTING_SURFACE** and currently **NOT_APPLICABLE**. Their future rules remain in Sections 32.3 and 34.

## 52.8 Ownership / cleanup

Use Move/cleanup-bearing payloads such as current `String` where appropriate.

Test:

```text
active payload transferred exactly once
inactive alternatives never cleaned
binder owns payload
binderless case cleans before branch body
return from case moves payload outward
try error moves outgoing payload before frame cleanup
no double cleanup
no leak
already-evaluated argument temporaries cleaned on propagation
```

## 52.9 View / lifetime

Where current DualJ machinery permits:

```text
no lifetime extension through try
no lifetime extension through handler
no lifetime extension through forwarding
illegal escaping result rejected
pending destination/storage dependencies preserved
```

The pending general-place destination item is **CONDITIONAL_ON_EXISTING_SURFACE** and currently **NOT_APPLICABLE**; ordinary result transport lifetime tests remain **MANDATORY_NOW**.

## 52.10 Existing language regression

Existing `-> A` programs must remain behaviorally unchanged.

Fibonacci and all current baseline suites must continue passing.

---

# 53. Full-Energy Adversarial Programs

Permanent or dedicated adversarial tests should include shapes such as:

```duj
foo(a(), try b(), c())
```

```duj
left() + (try middle()) + right()
```

```duj
return inner()
```

```duj
return try inner()
```

```duj
array[index()] = try read()
```

```duj
array[try index()] = rhs()
```

The two array/index programs above are **DEFERRED_FUTURE_INTERACTION** examples and **NOT_APPLICABLE** to the current source surface. They must not block the current Result Alternatives v0 verdict and must not motivate adding array/index syntax in this task.

```duj
discard f()
```

```duj
discard try f()
```

and nested result/try cases using `String`, branch-local bindings, early return, and definite-initialization/reachability where existing infrastructure supports them.

---

# 54. Baseline Preservation

Before this feature, the sealed baseline established:

```text
CLI battery: PASS
all registered check-dualj-* targets: PASS
Grammar QA: failures=0
DLR conformance: failures=0
Fibonacci: 55 / execution Normal
A ? B! ? C: rejected
```

After implementation:

- every existing baseline must still pass;
- only the final negative expectation for valid result-alternative syntax should intentionally change;
- unrelated CLI/DLR behavior must remain unchanged.

---

# 55. Documentation

Update canonical language documentation, not just tests.

Document:

```text
function result grammar
NORMAL vs ERROR role
not-a-union rule
try
handle/case
discard
direct forwarding
Unit
exhaustiveness
ownership/lifetime preservation
sequencing interaction
v0 exclusions
```

Regenerate DLR through the existing official generator. Do not hand-edit generated reader assets as source of truth.

---

# 56. Explicit v0 Non-Goals

Do not implement in this task:

```text
general union types
nominal enum redesign
wildcard handle cases
default handle cases
case guards
or-pattern/grouped cases
expression-valued handle statement
Never/bottom type
exception handling
throw/catch
algebraic effects
resumable handlers
error conversion graph
automatic subtype error propagation
result-row polymorphism
open result rows
async/Future result carrier
FFI result ABI mapping
entrypoint termination mapping
generic result alternatives
user-defined noncopyable compound-assignment redesign
policy-defined result semantics
```

---

# 57. Freeze Summary

The v0 design to implement is:

```text
A ? B! ? C
    closed function-completion alternatives

?
    OR among declared result alternatives

!
    ERROR role marker on ResultAlternative

handle call()
case A a
case B! b
case C c
end
    exhaustive statement-level elimination

try call()
    unique NORMAL -> ordinary value
    ERROR -> exact propagation

discard call()
    explicit consumption of whichever result occurs

return call()
    direct exact result forwarding when the call is unresolved

return try call()
    ERROR exact propagation
    NORMAL returns to ordinary value semantics

Unit / Unit!
    no binder

non-Unit binder omitted
    explicit payload discard before branch body

ordinary TypeExpr
    never receives ? or !

result-aware control flow
    must be CFG-visible

ownership/lifetime
    preserved by existing authorities

policy/backend
    cannot change semantic alternatives or sequencing
```

---

# 58. Final Implementation Readiness Judgment

Subject to the mandatory architecture audit in Sections 50-51:

> The result-alternative semantic design is mature enough to begin implementation.

The implementation must not treat parser acceptance as completion.

The feature is complete only when syntax, semantic formation, caller obligations, `try`, handler, `discard`, forwarding, control flow, ownership, lifetime, Reference Executor, diagnostics, DLR, full regression, and adversarial tests agree on one semantic model.

---

# 59. Required Final Implementation Report

The implementing agent must finish with:

```text
# DualJ Result Alternatives v0 Implementation Report

## Architecture audit
## Files changed
## Grammar and parser
## Result contract representation
## Canonical duplicate detection
## Ordinary producer semantics
## Direct forwarding
## try semantics
## handle/case handler
## discard semantics
## Unit handling
## CFG / reachability
## Evaluation-order preservation
## Ownership / cleanup
## View / lifetime
## Reference Executor
## IR / MLIR control-flow visibility
## Diagnostics
## Documentation / DLR
## Targeted tests
## Full registered regression
## Grammar QA
## Fibonacci regression
## End-to-end result-alternative smoke
## Remaining deferred scope
## Git / scope audit
## Final verdict
```

The verdict must explicitly state PASS/FAIL for:

```text
RESULT CONTRACT FORMATION
CANONICAL DUPLICATE REJECTION
TRY
RESULT HANDLER
DISCARD
DIRECT FORWARDING
CONTROL FLOW
EVALUATION ORDER
OWNERSHIP/CLEANUP
LIFETIME/VIEW
REFERENCE EXECUTOR
IR CONTROL-FLOW VISIBILITY
DLR
FULL REGRESSION
LEGACY -> A SAME-V
```

No commit and no push unless separately authorized.
