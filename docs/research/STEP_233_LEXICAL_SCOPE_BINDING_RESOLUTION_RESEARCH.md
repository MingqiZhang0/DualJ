# Step 233 — Lexical Scope / Binding Resolution Constitution

Status: research complete; candidate normative constitution

Decision: STEP_233_LEXICAL_SCOPE_BINDING_RESOLUTION_GO

This document defines callable-local lexical scope v0 for DualJ. It is a
source-semantic authority for a future thin producer. It does not implement a
scope stack, change source parsing, add CFG joins, or revise Steps 230–232.

The central result is:

> At an assignment target, first resolve the nearest visible lexical
> declaration. Assign that declaration if it is assignable. Only when no
> lexical declaration exists may plain assignment introduce an implicit
> variable in the current scope. Explicit typed declarations and binder
> constructs introduce a new binding in the current scope and may therefore
> shadow an outer declaration. Same-scope duplicates are errors.

This rule keeps Level-1 scientific code concise while making shadowing an
observable source choice instead of an accidental symbol-table insertion.

## 1. Current repository audit

The audit began from:

    repository /home/mingqi-zhang/dev/projects/DualJ
    branch     feat/duj-dialect-bootstrap
    HEAD       cf7af7d2947ce4d81223c84d27c6a2419403a29c

The required repository-reality commands were run. The branch was nine commits
ahead of its remote tracking branch. The only worktree entries were these
untracked user documents:

    docs/DUALJ_MANY_BODY_SYSTEMS_RESEARCH.md
    docs/DUALJ_ULTIMATE_PRODUCT_BLUEPRINT_V1_1(1)(1).md
    docs/DUALJ_ULTIMATE_PRODUCT_BLUEPRINT_V1_1.md

They were not read as authority, modified, staged, or committed. The repository
contained no AGENTS.md. The hidden .agents and .codex trees and the source,
semantic, test, and research trees were searched with rg for repository
instructions and relevant scope vocabulary. No additional repository
instruction was found.

git diff --check was clean at entry. The required frozen baselines passed:

    cmake --build build --target check-dualj-source-results -j2
    SOURCE_SYNTAX_TESTS_PASS cases=10
    SOURCE_RESULT_PRODUCER_TESTS_PASS assertions=279 fixtures=10
      branch_join_certificates=25 iteration_authority_cases=4
      loop_lexical_scope_cases=11 assignment_transfer_cases=7
      type_resolution_cases=6

    cmake --build build --target check-dualj-semantics -j2
    RESULT_PROJECTION_INTEGRATION_PASS

Repository evidence relevant to this step:

- SourceSyntax is structural and stores syntax, spelling, and spans. It has no
  lexical or ownership decision.
- SourceResultProducer currently has one name-to-Binding map per callable.
  Straight-line assignment treats absence from that map as first binding. This
  is an implementation slice, not a nested-scope rule.
- if assignment is explicitly diagnosed as unsupported non-straight-line state
  because source state joins are not implemented.
- loop analysis checkpoints named bindings and semantic value, cleanup, and
  provenance registries, then restores them. This correctly prevents one
  abstract iteration from becoming callable-final state.
- loop binder collision is explicitly rejected as
  IterationVariableShadowingUnsupported because Step 232 did not freeze general
  shadowing. The comment correctly rejects unordered_map insertion as language
  authority.
- BindingId, ValueInstanceId, StorageObjectId, CleanupScopeId, and StagingId are
  distinct strong types. SemanticState provides canonical uninitialized,
  Copy, Move, overwrite, and use-classification operations.
- CleanupDomainSemantics already models cleanup scopes and binding-to-cleanup
  mappings independently of BindingFact dataflow.

Consequently, Step 233 must specify a scope tree and binding resolution before
the current flat map can be generalized. Nothing in current code is evidence
that branches leak variables, that loop shadowing is illegal, or that lexical
and cleanup scopes are identical.

## 2. Existing frozen rules

This constitution consumes these frozen rules without reopening them:

1. Binding is not ValueInstance, StorageObject, or a view/dependent projection.
2. Names are spellings; a name is not BindingId or value identity.
3. Parser ownership stops at syntax, spelling, nesting, and spans.
4. Source type spelling and semantic type resolution are separate.
5. Ordinary assignment uses canonical SemanticState Copy/Move authority.
6. Parameter passing is not ordinary assignment. Aggregate ordinary parameters
   are normally caller-retained Borrow at entry.
7. Iteration element semantics come from SourceIterationAuthority and are not
   inferred from the iterable TypedValue.
8. Loop-body abstract normal state does not leak to callable-final state.
9. Lexical analysis scope is not CleanupScopeId.
10. Branch and loop assignment-state joins, a full iterator protocol, CFG, and
    SSA are not implemented.
11. A nested lexical scope does not reset Step-231 result discipline. A nested
    callable does.
12. return targets the nearest callable; break and continue target the nearest
    legal loop. Neither targets a lexical scope.
13. Function-result transfer, staging, and borrowed-result lifetime remain
    Step-230 authority.
14. Logical cleanup is not a promise about physical free timing.

## 3. Terminology

Lexical scope is a source region with a stable parent relation and a set of
declarations. It decides where a name is visible.

Callable lexical root is the root scope for one function, closure, or lambda
body. Its parameters and ordinary body locals share the root. A nested callable
has a new root and a callable-boundary edge to its declaration environment.

Declaration is a structural source event that introduces a named entity. A
variable declaration introduces a BindingId. A function declaration introduces
a callable symbol declaration, which need not be represented by the same
production ID type as a mutable value binding.

Binding is the compiler-internal identity of a variable, parameter, loop
binder, or future pattern binder. A binding has one spelling but distinct
bindings may share that spelling in nested scopes.

Binding state is flow-sensitive information for a BindingId: type,
initialization, current ValueInstance evidence, move state, and related facts.
The declaration exists even on paths where no runtime value exists.

Point of introduction is the source point after which a sequential declaration
is visible. Variable declarations are not hoisted.

Shadowing means a declaration in a child scope uses the same spelling as a
visible outer declaration and therefore becomes the nearest result of lookup.
Reassignment changes the state of an existing BindingId and is not shadowing.

Implicit first binding is a variable declaration caused by a plain assignment
whose target spelling has no visible lexical declaration.

External symbol authority is the module/import/builtin/callable environment
queried only after local lexical lookup. Its complete module policy is outside
local v0.

Capture candidate is an outer runtime value binding found by lookup after
crossing a callable boundary. Detection is name resolution; authorization and
runtime representation are closure/capture semantics.

Lexical exit ends visibility. It does not itself define value transfer,
cleanup discharge, storage deallocation, or result staging.

## 4. Scope tree model

The specification model has:

    LexicalScopeId
    CallableId
    DeclarationId
    BindingId for assignable value bindings
    Parent(scope)
    CallableOwner(scope)
    OrderedDeclarations(scope)

IDs are compiler-internal identities. Production may use globally unique IDs
or a callable-qualified pair, provided identity never aliases across distinct
declarations and is stable for all uses of one declaration.

Scopes form a rooted tree within a source environment. A callable root has a
lexical declaration-site link for lookup, tagged as a callable boundary. It is
not merged into the outer callable's local-state domain.

Current local v0 introduces these scopes:

| Construct | Scope rule |
|---|---|
| callable body | one fresh callable lexical root |
| if then arm | fresh child of the scope containing the if |
| if else arm | separate fresh child of that same enclosing scope |
| for body | fresh child containing the iteration binder and body locals |
| while body | fresh child containing body locals |
| block-form discard | fresh child, like an ordinary nested block |
| ordinary semantic nested block | fresh child |
| future match arm | one fresh child per arm |
| nested callable | a fresh callable root, not an ordinary state-sharing child |

A Sequence node is not automatically scope-introducing. It executes in the
scope assigned by its containing construct. This prevents the rule "every end
creates scope" and prevents parser node shape from becoming language authority.

For an if, each arm has a scope; there is no shared synthetic if-local scope.
The condition is evaluated in the enclosing scope. For a for, the iterable is
resolved in the enclosing scope before the binder is introduced. The binder
and body locals share the for-body child. A while condition is resolved from
the enclosing environment and the body is a child. A future match scrutinee is
outside arm scopes; each pattern binding is visible in its arm guard and body.

## 5. Binding introduction

There are distinct introduction operations.

    DeclareVariable(S, name, optional type, optional initializer)
    DeclareBinder(S, name, binder kind, semantic input)
    DeclareCallable(S, name, signature)
    ImplicitFirstBind(S, name, assigned value)

All allocate a fresh declaration identity when legal. Variable and binder
forms allocate a fresh BindingId. They never derive identity from spelling.

Sequential point rules are:

- parameters exist throughout their callable root;
- a for binder exists throughout its body but not its iterable expression;
- future pattern binders exist in the authorized guard/body region, not the
  scrutinee;
- an explicit or implicit variable exists after its declaration/assignment
  statement through the end of its scope;
- the initializer of x: T = expr is resolved in the pre-declaration
  environment. Thus an explicit shadow can intentionally initialize from the
  outer x;
- the RHS of x = expr is resolved before assignment-target introduction. A
  first-binding x is not recursively visible in its own RHS;
- a function symbol is visible in its own body for direct recursion and, after
  its declaration point, in the remainder of the enclosing statement scope.

Structural declaration processing does not depend on reachability. A
declaration after return still gets a structural identity and participates in
duplicate checking. It does not thereby create a reachable initialized value.

## 6. Identifier lookup

Conceptually:

    resolve(S, name, position):
        cursor = S
        crossedCallable = false
        while cursor exists:
            if cursor has a declaration of name visible at position:
                return Found(declaration, crossedCallable)
            if parent edge is a callable boundary:
                crossedCallable = true
            cursor = Parent(cursor)
        return NotFound

Within one scope there is at most one declaration for a name in the ordinary
term namespace, so container traversal order cannot affect the result. The
nearest visible declaration wins.

Resolution is sequential for variables and local function declarations.
Nothing later in the block retroactively changes an earlier use. Therefore:

    x
    x = 1

diagnoses UnknownIdentifier at the first x. DualJ rejects Python-style
whole-function prescanning that would reinterpret the earlier use as a local
use-before-initialization.

After local lexical lookup fails, identifier/call resolution may query the
external symbol authority. A local declaration has priority over an external
callable or builtin. A local non-callable used as a call target is a
NotCallable-style semantic error; the resolver must not skip it to find an
external callable of the same spelling.

Assignment-target resolution is intentionally local-first and does not query
external/module symbols before applying implicit-first-binding. This preserves
low-ceremony locals such as sum = 0 even when a builtin named sum exists.
Masking an external name may be linted. Full import conflict and qualification
rules are deferred to the module gate.

## 7. Plain assignment resolution

The v0 rule is:

    ResolveAssignmentTarget(S, name):
        result = resolve(S, name, current position)
        if result is a runtime value across a callable boundary:
            return CaptureRequiredOrUnavailable
        if result is an assignable binding:
            return ExistingBinding(result.BindingId)
        if result is a nonassignable lexical declaration:
            return AssignmentTargetResolutionError
        if result is NotFound:
            return ImplicitFirstBind(S, name)

Thus "no lexical binding" means a lookup failure through the entire visible
lexical chain at the assignment position, not merely absence in the current
scope.

Plain assignment never silently shadows a visible outer binding:

    x = 1
    child block
        x = 2
    end

The inner target is the outer BindingId. The value state changes according to
ordinary assignment authority. After the child, x still denotes that same
outer BindingId.

Only complete lookup failure creates a new binding in the current scope:

    child block
        y = 2
    end

y is child-local and is not visible after the block.

The target rule decides identity only. Copy, Move, overwrite, reinitialization,
type compatibility, borrowed assignment, cleanup transfer, and use-after-move
remain their existing semantic authorities. Assignment continues to produce
Unit.

## 8. Explicit declaration resolution

Both current candidate forms are declarations:

    x: T
    x: T = expr

They always attempt to introduce a fresh BindingId in the current lexical
scope. They never resolve an outer x as their target.

If the current scope already contains any ordinary term declaration named x,
the result is DuplicateBindingInScope or the more specific
ExplicitDeclarationConflict. This includes an earlier parameter, implicit
first binding, explicit variable, loop/pattern binder, or function symbol in
that same scope. A typed form is never an upgrade, reinitialization, or
type-assertion on an existing binding:

    x = 1
    x: Int64 = 2       duplicate declaration

    x: Int64 = 1
    x: Int64 = 2       duplicate declaration

An outer same-name declaration is not a duplicate. The explicit declaration
creates an intentional shadow, subject to the shadowing constitution below.

x: T creates an uninitialized binding. x: T = expr creates the binding and
then supplies the initializer value to the existing initialization/ownership
authority. If initialization fails, the structural declaration still occupies
the name; flow state is incomplete or uninitialized as determined by that
authority.

No new let, var, local, global, nonlocal, or shadow keyword is required.

## 9. Shadowing constitution

V0 uses a uniform distinction:

- plain assignment cannot shadow a visible lexical declaration;
- explicit typed declarations may shadow declarations in outer lexical scopes;
- syntactic binders, including parameters, for binders, and future pattern
  binders, are explicit introductions and may shadow outer declarations;
- no construct may redeclare a name in the same scope;
- allowed shadowing may produce an optional warning but is never invalid merely
  because a warning engine is disabled.

Detailed cases:

| Case | V0 result |
|---|---|
| explicit child local shadows outer local | legal, fresh BindingId |
| for binder shadows outer local | legal, fresh loop-body BindingId |
| body-root local declaration has parameter name | illegal same-scope duplicate |
| child local declaration shadows parameter | legal, fresh BindingId |
| nested function parameter shadows outer local/parameter | legal and natural |
| local declaration shadows an outer callable symbol | legal in a child scope |
| local and function declaration collide in same scope | duplicate-name error |
| local masks external callable/builtin | legal; local lookup wins; optional lint |
| same-scope explicit declaration repeats | error |

This is not "allow all reuse." It permits reuse only where the scope tree makes
the two identities unambiguous and where syntax explicitly introduces the
inner identity. It avoids a special ban on loop shadowing, which would be
awkward for nested numerical loops, while preventing x = expr from silently
changing meaning when moved into a block.

Recommended optional diagnostics include ShadowsOuterLocal,
ShadowsParameter, ShadowsCallable, ShadowsLoopBinder, and MasksExternalSymbol.
They are tooling policy, not correctness authority. Implementations should
highlight both definitions and offer rename support rather than turn warnings
into semantic errors.

## 10. Function parameter scope

Parameters are initialized lexical bindings in the callable root. Duplicate
parameter spellings are ParameterNameCollision errors. Because ordinary body
locals also inhabit the callable root, an explicit body-root declaration with
a parameter name is a same-scope duplicate:

    function f(x: Int64)
        x: Int64 = 2
    end

Plain assignment to a parameter resolves the parameter BindingId and is
permitted as binding reassignment:

    function f(x: Int64)
        x = 2
        x
    end

It does not alter the caller's binding. For an aggregate caller-retained
parameter:

    function f(A: VectorFloat64)
        A = make_vector()
        A
    end

the target remains the parameter BindingId. If ordinary assignment authority
authorizes the transfer, the binding stops denoting the borrowed caller value
and denotes the newly assigned local-owned value. Dropping the old borrowed
relationship does not destroy, move, or rebind the caller's object. The new
owned value carries whatever cleanup obligation the canonical assignment
creates or transfers.

This scope permission does not manufacture an unsupported Borrow-to-owned,
Copy, or Move operation. A future producer must query the canonical assignment
authority and report AssignmentTransferUnavailable if it lacks the required
disposition.

    mutate(A)

is object mutation through the value denoted by A and is not binding
reassignment. Whether mutation is authorized is independent of name
resolution.

## 11. Function body scope

One callable body has one callable lexical root. Parameters and top-level body
locals inhabit it. There is no extra implicit body child below the parameter
scope, because that would make a body-root typed declaration silently shadow a
parameter rather than diagnose a collision.

Each callable also has independent:

- local declaration identity domain;
- result-discipline frame;
- return target;
- flow-state entry;
- cleanup/lifetime analysis context.

Nested ordinary scopes do not reset any of these callable authorities. In
particular, return plus discard anywhere in one callable remains the Step-231
mixed-discipline conflict even when the two constructs occur in different
branches or nested blocks.

## 12. Loop-variable scope

For:

    for x in iterable
        body
    end

the iterable is resolved and evaluated in the enclosing scope. Then a child
scope is entered, a fresh binder BindingId is introduced there, and the body is
resolved in that same child. The binder and every implicit or explicit
body-local binding leave visibility at loop exit.

This structurally handles zero iterations:

    for x in empty
        y = 1
    end
    y

y is UnknownIdentifier after the loop, not a maybe-initialized leaked binding.
No definite-assignment special case is required to remove it.

A loop binder may shadow an outer x because the for header is an explicit
binder form. The iterable can still refer to the outer x because it is
evaluated before the binder is introduced. After the loop, the outer x is
visible with the same BindingId.

Within the body:

    for x in xs
        x = something
    end

plain assignment resolves the iteration BindingId and rebinds it if ordinary
assignment authority permits. It does not mutate or replace an element of xs.
mutate(x), an indexed element update, or another collection mutation operation
has separate semantics. A warning such as LoopBinderReassigned may be useful,
especially for borrowed elements, but rebinding is not a scope error.

The binder may later receive Borrowed, Owned, or Consumed element dispositions.
The lexical rule is independent of SourceIterationAuthority's current
KnownFreshOwnedElement subset.

A while body is likewise a child scope. A first-bound body x is not visible
afterward. If an outer x exists, body x = expr assigns that outer BindingId and
future loop-state analysis must join its zero-iteration and iteration states.

## 13. Branch scope

Every then arm and else arm is a separate child scope. Therefore:

    if cond
        x = 1
    else
        x = 2
    end
    x

creates two branch-local BindingIds and the final x is UnknownIdentifier. Same
spelling and type do not merge declarations.

To share a binding, declare it in the enclosing scope:

    x: Int64
    if cond
        x = 1
    else
        x = 2
    end
    x

Both assignments resolve the same enclosing BindingId. A later flow gate proves
whether it is initialized and joins its value/ownership state.

When the if itself produces a value, the simplest idiom is:

    x =
        if cond
            1
        else
            2
        end

The branch value authority joins the expression result; the enclosing
assignment then introduces or assigns one binding. This avoids branch-leaking
implicit locals without declaration ceremony.

The design chooses branch scopes over Julia-compatible non-scoping if blocks.
It makes declaration identity structural, prevents spelling-based magical
merge, improves refactoring, and gives match arms the same isolation model.

## 14. Nested block scope

An ordinary semantic nested block creates a child scope regardless of its
concrete future surface spelling. This constitution does not authorize
begin/end, do/end, or another new syntax.

A block-form discard also creates a child scope:

    discard
        x = 1
    end
    x

The final x is unknown. discard's outward-value rule remains exactly
"approved normal value becomes Unit"; it does not receive a special leaking
declaration model. A single-expression discard does not create an extra scope
around its operand merely because it is discard.

Each future match arm is a separate child. Pattern bindings are visible only
in their authorized guard and arm body. Equal spellings in different arms are
different BindingIds and never merge after the match. Read Match versus Consume
Match remains ownership authority, not lexical authority.

## 15. Nested callable boundary

A nested function declaration is evaluated in the outer callable but its body
uses a fresh callable root. Lookup may follow a tagged declaration-site link so
the resolver can distinguish:

1. a name found inside the nested callable root;
2. a lexically enclosing callable symbol that needs no runtime value capture;
3. a runtime value binding found only after crossing the callable boundary;
4. no declaration anywhere.

For:

    function outer()
        x = 1
        function inner()
            x
        end
    end

the inner x is not UnknownIdentifier. Resolution finds the outer BindingId and
classifies it as CaptureRequired. Because capture ownership, storage,
mutability, cleanup, and escape semantics are not frozen, local v0 emits
CaptureSemanticsUnavailable and does not treat x as an ordinary usable binding.

This conservative boundary preserves the correct definition link for future
capture work without pretending a closure exists. It also lets IDEs report
"outer binding requires capture" instead of "unknown name." Capture legality
is structural and does not become valid merely because the reference is
unreachable.

A nested callable parameter named x introduces a new binding in the new root
and may shadow outer x. It requires no capture. Nested callable bodies reset
return/discard discipline and return targets; ordinary child blocks do not.

## 16. Function declaration binding

Function declarations introduce nonassignable callable symbols in the ordinary
term lookup space of their enclosing scope. This does not claim that a callable
symbol must be represented by SemanticState BindingId, ValueInstanceId, or
StorageObjectId.

Evaluating a function declaration statement continues to produce Unit under
Step 232. Introducing its callable symbol is a lexical environment effect, not
an outward value or a change to function-result authority.

Local v0 uses declaration-before-use with a recursion exception:

- a nested function is visible in its own body;
- it is visible in the enclosing sequential scope after its declaration;
- a use before its declaration is unresolved;
- ordinary variables are never hoisted;
- same-scope local/function name collision is a duplicate declaration;
- assignment to a resolved callable symbol is an invalid assignment target,
  not an implicit local declaration;
- mutual recursion needs an explicit future declaration-group or module
  policy and is deferred;
- module/top-level function discovery and hoisting are deferred.

This avoids letting parser traversal order accidentally freeze hoisting while
still supporting direct recursion:

    function fact(n: Int64)
        if n <= 1
            1
        else
            n * fact(n - 1)
        end
    end

Calls resolve lexical declarations first, then external callable authority.
A local variable named touch masks an external touch. Calling it must validate
that the resolved declaration is callable.

## 17. Uninitialized binding

x: T introduces a real BindingId with Uninitialized flow state. Lexical lookup
therefore succeeds even before initialization:

    x: Int64
    x

The diagnostic is UseBeforeInitialization, owned by flow/state authority, not
UnknownIdentifier.

For:

    x: Int64
    if cond
        x = 1
    end
    x

the then assignment targets the enclosing BindingId. The false path leaves it
uninitialized. Future dataflow joins produce MaybeInitialized or equivalent;
lexical resolution is complete and stable before that join.

Moved-from and never-initialized are likewise flow distinctions on a known
BindingId. Name resolution must not replace either with UnknownIdentifier.

Structural binding identity is separate from runtime initialization. An
unreachable explicit declaration has a BindingId but no reachable ValueInstance
or cleanup obligation.

## 18. Scope exit

Leaving scope removes its declarations from visibility. It does not erase
outer binding state changes made by assignments that resolved outward.

For a child-local binding, lexical exit supplies a structural event to later
ownership/cleanup analysis:

    ExitScope(scope, bindings declared in scope, normal or abrupt edge)

This event is evidence, not the cleanup decision. Different exits may require
different transfer and cleanup handling.

Examples:

- An inner scalar copied into the block's outward expression can survive as an
  independent value although its local name disappears.
- An owned aggregate moved into a block expression or function result preserves
  ValueInstance identity under the frozen Move authority. The old binding
  becomes invisible; result staging prevents local cleanup from destroying the
  transferred result.
- A borrowed view rooted in a child-local owned value is rejected on escape by
  lifetime authority. The resolver provides declaration/scope provenance but
  does not decide validity.
- Physical storage may outlive lexical visibility because of staging,
  optimization, temporary extension, async work, or another authorized
  lifetime mechanism.

## 19. Binding vs ValueInstance vs Storage

The following relations are constitutional:

    spelling        resolves to       BindingId or Symbol declaration
    BindingId       has flow state     optional ValueInstance evidence
    ValueInstance   may use            optional StorageObject
    ValueInstance   may root           view/dependent projection
    cleanup         tracks             obligation carrier/domain

None of the arrows is identity equality.

Shadowing allocates a new BindingId but may initialize it by Copy or Move from a
value denoted by the outer binding. Reassignment preserves the target
BindingId but changes its flow/value evidence. Move may preserve a
ValueInstance across different carriers. Copy creates a fresh ValueInstance
without necessarily proving distinct physical storage. A view has dependent
provenance and is not a renamed owner binding.

This model lets lexical identity be fixed before CFG while value identity
continues to evolve through dataflow.

## 20. Lexical scope vs cleanup/lifetime

LexicalScopeId is not CleanupScopeId and must not be a typedef alias. The two
structures often correlate but answer different questions:

| Authority | Question |
|---|---|
| lexical scope | which declaration does this name denote here? |
| ownership/value state | which value and disposition does the binding denote? |
| lifetime | may a dependent value remain valid across this edge? |
| cleanup domain | where must an active responsibility be discharged/re-homed? |
| result staging | how does a value cross the callable boundary? |

A later implementation may produce a mapping or certificate such as:

    BindingDeclaredInLexicalScope(BindingId, LexicalScopeId)
    CleanupDomainForBinding(BindingId, CleanupScopeId)
    LexicalScopeExit(LexicalScopeId, control edge)

The mapping is not necessarily one-to-one. Result staging, moved values,
borrowed views, temporary lifetime extension, future async constructs, and
resource handles all require the authorities to remain distinct.

Normally an owned child-local value reaches a logical cleanup frontier at
child exit unless it was moved, staged, re-homed, or otherwise transferred.
Only cleanup/lifetime authority may certify which case applies.

## 21. Control-flow interaction

Lexical structure is computed from source structure and declaration order
before CFG analysis. Reachability cannot add, remove, merge, or legalize
declarations.

Control targets are independent:

    resolveName(identifier)   -> binding or symbol declaration
    resolveReturn(return)     -> nearest callable
    resolveBreak(break)       -> nearest legal loop
    resolveContinue(continue) -> nearest legal loop

A future implementation should not create one universal ScopeContext whose
integer depth controls names, cleanup, return, loops, and result semantics.
These authorities compose through typed facts.

Sequential ordinary blocks need no join for an unconditional outer assignment.
if and ordinary loops do. Abrupt edges still leave lexical scopes, but their
result, transfer, and cleanup effects are handled by their owning authorities.

## 22. Branch-state join boundary

Step 233 fixes join identity but does not implement joins.

Future branch analysis receives:

    BindingId fixed by lexical resolution
    incoming BindingFact/value/cleanup/lifetime state
    one outgoing state per reachable branch
    branch-local declarations excluded from successor visibility
    abrupt branches separated from normal successor states

If both branches assign an explicitly declared outer x, both outgoing records
refer to the same BindingId and must be joined. If only one branch assigns it,
initialization may become MaybeInitialized. If the branches declare local x
independently, their BindingIds are distinct and neither is a successor binding.

Same spelling, same type, or matching ValueInstance evidence never authorizes a
binding merge. Binding identity comes only from declaration resolution.

For loops, the binder and body locals are excluded from the successor scope.
Assignments to visible outer bindings require a join between the zero-iteration
path and loop-carried/exit states. The iterator protocol and ownership of
elements do not alter this identity rule.

## 23. Diagnostics authority

The source semantic resolver owns declaration and lookup diagnostics after
parsing:

| Diagnostic class | Owning authority |
|---|---|
| malformed declaration syntax | parser |
| unresolved type spelling | semantic type resolver |
| UnknownIdentifier | lexical/external name resolution |
| DuplicateBindingInScope | lexical declaration authority |
| ParameterNameCollision | callable-root declaration authority |
| LoopVariableCollision | same-scope binder collision; outer shadow is legal |
| FunctionNameCollision | lexical symbol declaration authority |
| ExplicitDeclarationConflict | lexical declaration authority |
| AssignmentTargetResolutionError | lexical target resolution |
| NotCallable | resolved-symbol/call semantic authority |
| CaptureRequired / CaptureSemanticsUnavailable | callable-boundary resolution/capture gate |
| UseBeforeInitialization / MaybeUninitialized | flow-state authority |
| use after move / transfer unavailable | ownership/assignment authority |
| invalid borrow escape | lifetime authority |
| cleanup failure | cleanup authority |

Duplicate legality is structural. For example:

    function f()
        return 1
        x: Int64 = 2
        x: Int64 = 3
    end

still diagnoses the duplicate declaration. Neither unreachable declaration
creates a reachable ValueInstance or runtime cleanup obligation.

Diagnostics should retain use span, declaration span, declaration kind,
BindingId or symbol identity when allocated, scope relationship, and whether a
callable boundary was crossed. Final English wording is not frozen. Useful
messages include:

- x is already declared in this lexical scope;
- x resolves to an outer binding; plain assignment updates that binding;
- this declaration shadows parameter x;
- outer x requires capture, but capture semantics are unavailable.

Warnings about legal shadows or suspicious loop-binder reassignment cannot
change correctness.

## 24. Source/public-contract boundary

The source frontend may emit compiler-internal scope facts:

- lexical scope tree and parent edges;
- callable-boundary edges;
- declaration and Binding IDs;
- identifier-to-declaration resolutions;
- assignment-target resolutions;
- declaration kinds and spans;
- capture candidates;
- shadow relationships and diagnostics.

These facts ordinarily do not enter public CCIR. Whether a local was implicit,
explicit, shadowing, branch-local, or named differently is not a public
compatibility fact. Public result ownership, lifetime, effects, numeric
contracts, and other frozen contract facts remain with their existing
authorities. Step 233 does not expand CCIR.

.policy cannot change lexical lookup, shadowing legality, first-assignment
introduction, binding lifetime, or assignment-target identity. These are .duj
language semantics. Policy may configure non-correctness warning presentation
only if the wider policy constitution permits it.

## 25. Adversarial corpus

### 25.1 Basics and sequential declarations

| Case | Verdict |
|---|---|
| x = 1; x | implicit root BindingId; final use resolves it |
| x = 1; x = 2; x | second assignment updates same BindingId |
| x; x = 1 | first use UnknownIdentifier; no retroactive local |
| x: Int64; x = 1; x | explicit binding, then initialization, then valid use |
| x: Int64; x | known binding; UseBeforeInitialization |
| x = 1; x: Int64 = 2 | duplicate declaration |
| x: Int64 = 1; x: Int64 = 2 | duplicate declaration |

### 25.2 Nested scopes

    x = 1
    child
        x = 2
    end
    x

Both assignments target the outer BindingId; final x observes its updated
state.

    x = 1
    child
        x: Float64 = 2.0
        use(x)
    end
    use(x)

The explicit child declaration is a legal shadow with a fresh Float64
BindingId. The final use resolves the original outer BindingId.

### 25.3 If

| Case | Binding result | Post-if |
|---|---|---|
| each arm has x = value, no outer x | two branch-local IDs | x unknown |
| enclosing x: Int64, both arms x = value | one outer ID | visible; flow join required |
| x = value-producing if | assignment target in enclosing scope | one visible binding |
| each arm has x: Int64 = value | two explicit branch-local IDs | x unknown |

This resolves the ergonomic conflict: branch-local scratch names remain cheap,
while an intentionally shared destination is explicit or receives the if
expression value.

### 25.4 Loops

| Case | Verdict |
|---|---|
| for x in xs; y = x; end; y | y is loop-local; final y unknown |
| y: Float64; for x in xs; y = ...; end; y | assignments target outer y; loop join required |
| x = 1; for x in xs; ...; end; x | binder legally shadows; final x is outer |
| for x in xs; x = value; end | rebind loop BindingId; does not mutate xs |
| while cond; x = value; end; x | body-local x does not escape |
| outer x; while cond; x = value; end | update outer x; zero-iteration join required |

### 25.5 Parameters

| Case | Verdict |
|---|---|
| f(x: Int64): x = 2; x | reassign parameter BindingId; caller binding unchanged |
| f(x: Int64): x: Int64 = 2 | same-root duplicate error |
| f(A: VectorFloat64): A = make_vector(); A | same parameter ID; assignment authority may replace borrow with local-owned value |
| f(A: VectorFloat64): mutate(A) | object mutation, not rebinding |
| child inside f(x): x: T = value | legal explicit child shadow |

### 25.6 Nested callables and functions

    function outer(x: Int64)
        y = 2
        function inner(x: Float64)
            x
        end
    end

inner x is its parameter and shadows outer x; no capture is needed.

    function outer()
        x = 1
        function inner()
            x
        end
    end

inner x resolves structurally to outer x as a capture candidate and is rejected
with CaptureSemanticsUnavailable in v0.

Direct recursion sees the function's own symbol. A call before a sequential
nested function declaration is unresolved. Two same-scope function/local
declarations collide. Mutual recursion is deferred rather than accidentally
hoisted.

### 25.7 Unreachable structure

    return 1
    x: Int64 = 2
    x: Int64 = 3

Both declarations enter the structural model; the second is a duplicate.
Neither produces reachable runtime value state or cleanup.

### 25.8 Ownership, borrow, and cleanup stress

An inner owned A moved to the block's outward value or function result can
survive after binding A leaves visibility. Step-230 staging owns the transfer.
A copied scalar similarly survives as an independent value. A view(A) rooted
in inner local A cannot escape unless lifetime authority proves a valid root;
scope provenance is evidence, not the verdict. Moved/staged values are not
cleaned as abandoned locals merely because the source binding's lexical region
ended.

### 25.9 Scientific and compiler ergonomics

RK4 needs no explicit local declarations because its temporaries are
straight-line root locals:

    function rk4_step(y, dt)
        k1 = rhs(y)
        k2 = rhs(y + dt * k1 / 2)
        k3 = rhs(y + dt * k2 / 2)
        k4 = rhs(y + dt * k3)
        y + dt * (k1 + 2*k2 + 2*k3 + k4) / 6
    end

Newton iteration declares only state that intentionally survives the loop.
residual and step are naturally loop-local:

    function newton(x0, tolerance, max_iterations)
        x = x0
        iteration = 0
        while iteration < max_iterations
            residual = f(x)
            step = residual / derivative_f(x)
            x = x - step
            iteration = iteration + 1
        end
        x
    end

A Monte Carlo reduction likewise keeps per-sample facts local while updating
enclosing accumulators:

    function monte_carlo(samples)
        total = 0.0
        count = 0
        for sample in samples
            contribution = evaluate(sample)
            total = total + contribution
            count = count + 1
        end
        total / count
    end

Nested matrix/tensor traversal gains predictable binder isolation. row_total is
one per outer iteration, j is local to the inner loop, and total is the only
post-loop accumulator:

    function matrix_sum(A)
        total = 0.0
        for i in rows(A)
            row_total = 0.0
            for j in columns(A)
                row_total = row_total + element(A, i, j)
            end
            total = total + row_total
        end
        total
    end

Particle and physics updates make rebinding versus mutation visible:

    function advance_particles(particles, dt)
        for particle in particles
            acceleration = force(particle) / mass(particle)
            mutate_particle(particle, acceleration, dt)
        end
        ()
    end

    function choose_state(state, stable)
        next_state =
            if stable
                state
            else
                repair(state)
            end
        next_state
    end

Replacing mutate_particle with particle = advanced_particle(particle, dt)
would only rebind the loop binder and would not update particles. That is a
useful, teachable distinction rather than a scope exception.

Compiler-style code remains similarly concise. Traversal state lives in the
callable root; token, node, and definition are constrained to the constructs
that own them:

    function parse_all(tokens)
        position = 0
        nodes = empty_nodes()
        while position < length(tokens)
            token = token_at(tokens, position)
            node = parse_one(token)
            nodes = append_node(nodes, node)
            position = position + 1
        end
        nodes
    end

    function resolve_all(nodes)
        diagnostics = empty_diagnostics()
        for node in nodes
            if is_identifier(node)
                definition = lookup_definition(node)
                diagnostics = check_definition(diagnostics, definition)
            else
                ignored = classify_non_identifier(node)
            end
        end
        diagnostics
    end

The branch-local definition and ignored bindings cannot accidentally appear
after their arms. Arena indices, lexer positions, AST nodes, and diagnostic
builders use ordinary first-binding syntax; explicit typed declarations are
needed only for uninitialized join destinations or deliberate shadows.

## 26. Formal/compositional model

Let Visible(S, p) be declarations whose point of introduction precedes source
position p and whose scope contains p.

    resolve(S, n, p) =
        the unique declaration d in the nearest ancestor scope of S
        such that d.name = n and d is visible at p,
        otherwise NotFound

    declare(S, n, p, kind) =
        Duplicate if S already owns a declaration named n;
        otherwise allocate a fresh declaration identity with introduction p

    explicitDeclare(S, n, initializer) =
        resolve initializer in the environment before the new declaration;
        declare(S, n, after-statement, Variable)

    assignTarget(S, n, p) =
        CaptureRequired(d) if resolve finds runtime value d across a
            callable boundary;
        Existing(d) if resolve finds assignable d without crossing one;
        InvalidTarget(d) if resolve finds nonassignable lexical d;
        declare(S, n, after-statement, ImplicitVariable) if NotFound

    enterChild(S, construct) =
        fresh S2 with Parent(S2) = S and same CallableOwner

    enterCallable(S, declaration) =
        fresh root R with declaration-site lookup edge to S,
        new CallableOwner, result frame, return target, and flow entry

    leave(S2) =
        remove S2 declarations from visibility;
        emit scope-exit provenance for other semantic authorities

Required laws:

1. Deterministic nearest binding: resolve is unique and independent of map or
   traversal order.
2. Same-scope uniqueness: two declarations of one ordinary term spelling in
   one scope are invalid regardless of reachability.
3. Child isolation: a child-only declaration is not visible after child exit.
4. Outer preservation: child exit does not change an outer BindingId.
5. No accidental assignment shadow: if a visible assignable declaration
   exists, plain assignment targets it.
6. Explicit shadow identity: a legal explicit child declaration allocates a
   BindingId distinct from every outer declaration.
7. Sequentiality: later declarations do not change earlier resolutions.
8. Callable isolation: nested callable locals and flow state are independent,
   even though lookup can detect capture candidates.
9. Reachability independence: declaration legality and resolution do not
   depend on optimizer or CFG reachability.
10. Branch non-merge: declarations from sibling scopes never merge by spelling.
11. Name/value separation: changing ValueInstance evidence never changes
   identifier resolution.
12. Authority separation: lexical exit alone cannot authorize cleanup, borrow
   escape, Move, Copy, or result transfer.

These operations describe language behavior, not a required C++ container,
visitor, CFG, SSA, MLIR, or LLVM representation.

## 27. Prior-art comparison

This research used primary or official language documentation.

### Julia

The [Julia scope manual](https://docs.julialang.org/en/v1/manual/variables-and-scoping/)
distinguishes hard and soft scopes, makes loops soft scope in global contexts,
and notably does not make if or begin introduce scope. Existing locals are
assigned; otherwise behavior depends on the enclosing scope category and, in
soft global contexts, global existence and interactive/file context.

DualJ keeps Julia-like low-ceremony x = expr, but rejects context-sensitive
soft scope and non-scoping if. Every relevant nested control body has a strict
child scope, and plain assignment always searches the complete lexical chain.
The answer is independent of REPL mode, global existence, and warnings.

### Python

The [Python execution model](https://docs.python.org/3/reference/executionmodel.html#binding-of-names)
treats assignment, parameters, function definitions, and for targets as
binding operations. If a name is bound anywhere in a function block, uses
throughout that block are treated as local unless global/nonlocal applies. This
enables concise code but creates the familiar earlier-use/UnboundLocalError
surprise. Python if and for suites also do not provide the child-local behavior
chosen here.

DualJ does not prescan a whole callable to retroactively classify locals.
Declarations are sequential, a plain assignment first searches already-visible
outer bindings, and explicit typed declarations carry shadow intent.

### Rust

The [Rust scope reference](https://doc.rust-lang.org/reference/names/scopes.html)
makes let bindings visible after the let statement, gives for and match pattern
bindings body/arm scope, allows explicit pattern bindings to shadow many outer
names, and separates lexical scopes from destructor/drop scopes.

DualJ borrows the useful declaration-versus-assignment distinction and
point-after-initializer behavior. It does not require let for every Level-1
local: a lookup-failing x = expr remains an implicit declaration, while x: T
and binders provide explicit shadow intent.

### C and C++

The official [WG14 C standards page](https://open-std.org/jtc1/sc22/wg14/www/standards.html)
links the public committee drafts whose identifier-scope clauses define block
scope and declaration-based visibility. The current
[C++ working draft scope clauses](https://eel.is/c++draft/basic.scope) define
nested scopes, parent scopes, points of declaration, block scope, and
unqualified lookup. C-family block declarations demonstrate predictable
nearest-declaration behavior but require explicit declaration syntax. C++ also
has storage/destructor associations that DualJ must not copy into BindingId.

DualJ adopts block isolation and ordered lookup, not declaration ceremony or an
identity between block scope and cleanup timing.

### Swift

The [Swift declarations reference](https://docs.swift.org/swift-book/documentation/the-swift-programming-language/declarations/)
separates declarations from later initialization and describes definite
initialization before use. It also distinguishes changing a binding from
mutating a referenced object.

DualJ likewise treats x: T as a real uninitialized declaration and leaves
maybe-initialized proof to flow analysis. Parameter rebinding is not caller
binding mutation.

### Kotlin and Scala

The [Kotlin scope specification](https://kotlinlang.org/spec/scopes-and-identifiers.html)
distinguishes declaration and statement scopes, orders statement-scope
bindings by appearance, normally rejects multiple same-name values in one
scope, and permits an inner linked scope to bind a name already available from
outside. The [Scala scope specification](https://www.scala-lang.org/files/archive/spec/3.4/02-identifiers-names-and-scopes.html)
also defines nested binding precedence, and its block rules reject duplicate
definitions of one name in a namespace.

DualJ takes the predictable same-scope uniqueness and ordered statement model,
but avoids overloading/module precedence decisions in local v0.

### ML family

The [OCaml local-definition documentation](https://ocaml.org/docs/values-and-functions)
shows that let introduces a name only in its explicit body, and the
[OCaml core-language manual](https://ocaml.org/manual/coreexamples.html)
emphasizes that a let binding introduces an identifier rather than mutating
one.

The sharp separation between binding introduction and mutable state is useful
for DualJ's formal model. DualJ remains more imperative and ergonomic:
assignment may rebind an existing BindingId and may introduce a first local
when lookup completely fails.

No prior language is copied wholesale. The selected combination is driven by
DualJ's frozen value identity, result, lifetime, and scientific ergonomics.

## 28. Deferred questions

The following do not block callable-local v0:

- module/global/import declaration order, overload sets, qualification, and
  top-level function hoisting;
- mutual-recursion declaration groups;
- complete closure capture ownership, mutability, storage, escape, and cleanup;
- concrete Match syntax, patterns, and guard spelling;
- future closure/lambda syntax;
- whether particular legal shadows or loop-binder reassignments warn by
  default;
- destructuring binders and multi-target assignment;
- async/generator suspension lifetime mapping;
- concrete representation names for LexicalScopeId, callable symbols, and
  capture-candidate facts;
- full iterator element ownership and loop-carried dataflow;
- CFG/SSA algorithms and branch-state lattice joins.

None of these may change the v0 facts that local lookup is nearest and
sequential, plain assignment cannot shadow a visible lexical declaration,
explicit/binder introduction may shadow outer declarations, branch and loop
bodies are child scopes, and sibling declarations do not merge.

## 29. Candidate v0 constitution

The following clauses are ready to freeze:

1. Every callable owns a fresh lexical root; parameters and body-root locals
   inhabit that root.
2. Lexical scopes form a tree with tagged callable-boundary edges.
3. Each if/else arm, for body, while body, block-form discard, ordinary nested
   semantic block, and future match arm owns a child scope.
4. A syntax Sequence does not create scope by itself; its containing semantic
   construct decides.
5. Lookup is sequential and returns the nearest visible declaration. Later
   declarations do not affect earlier uses.
6. Parameters, loop binders, future pattern binders, explicit typed variables,
   implicit first bindings, and function declarations are distinct declaration
   events with stable identities.
7. Plain assignment resolves the nearest visible assignable lexical binding.
   Only complete lexical lookup failure introduces a binding in the current
   scope.
8. Plain assignment never shadows a visible lexical declaration.
9. x: T and x: T = expr always declare in the current scope; they never update
   an outer or same-scope binding.
10. Same-scope duplicate declarations are errors, including implicit/explicit,
    parameter/local, binder/local, and function/local collisions.
11. Explicit typed declarations and syntactic binders may shadow outer
    declarations; legal shadow warnings are optional and nonsemantic.
12. A for binder may shadow an outer name. Its iterable resolves before binder
    introduction. Binder and body locals are invisible after the loop.
13. Loop-binder assignment rebinds the binder and does not mean collection
    element mutation.
14. Branch locals do not escape or merge by spelling. Sharing requires an
    enclosing declaration or a value-producing branch expression.
15. x: T creates an uninitialized known binding; use-before-initialization and
    MaybeInitialized are flow facts, not lookup failures.
16. Parameter plain assignment rebinds the local parameter binding, never the
    caller's binding. Object mutation remains distinct.
17. Function declarations are nonassignable lexical symbols, visible in their
    own body and after their sequential declaration point. Local mutual
    recursion and module hoisting are deferred.
18. A nested callable outer-value reference is classified as CaptureRequired
    and rejected as CaptureSemanticsUnavailable until the capture gate; it is
    not UnknownIdentifier.
19. Scope structure and duplicate legality are independent of reachability.
    Unreachable declarations have structural identity but no implied runtime
    value or cleanup.
20. Scope exit ends visibility and emits provenance. It does not itself perform
    Copy, Move, cleanup, storage deallocation, lifetime validation, or result
    transfer.
21. LexicalScopeId, BindingId, ValueInstanceId, StorageObjectId,
    CleanupScopeId, and result staging remain distinct authorities.
22. Local lexical style is compiler-internal and does not expand public CCIR.
23. .policy cannot change lexical resolution or shadowing legality.
24. Name resolution, control-target resolution, ownership, cleanup, lifetime,
    and function-result analysis remain separate composable authorities.

## 30. Implementation prerequisites

The next gate should implement only a Lexical Scope / Binding Resolution
Producer over real SourceSyntax, followed by focused source tests.

The source frontend MAY own:

- construction of callable roots and child scope records;
- stable declaration, binding, and callable-symbol IDs;
- ordered nearest-name lookup;
- explicit and implicit binding introduction;
- assignment-target resolution;
- same-scope duplicate and parameter/binder/function collision diagnostics;
- shadow relations and optional shadow warnings;
- callable-boundary/capture-candidate detection;
- source spans and definition/use links;
- scope-exit provenance for downstream authorities.

The source frontend MAY NOT own or invent:

- Copy or Move meaning;
- ValueInstance identity or StorageObject placement;
- assignment transfer legality;
- initialization-state joins;
- iterator element ownership;
- borrowed-view escape legality;
- cleanup discharge or physical free timing;
- function result transfer or staging;
- result type/evidence discipline;
- public contract projection;
- numeric semantics;
- CFG, SSA, backend, or runtime behavior.

Implementation ordering:

1. represent scopes/declarations and sequential introduction points;
2. resolve parameters, locals, binders, functions, and identifier uses;
3. resolve plain assignment targets before invoking existing assignment
   authority;
4. emit capture-unavailable and structural diagnostics;
5. test identifier-to-BindingId results and visibility;
6. only in a later gate add branch/loop flow-state joins.

Production SourceSyntax, SourceResultProducer, SemanticState, CCIR, backend, and
runtime must remain unchanged during this research step.

## 31. GO/HOLD verdict

The local v0 questions required by the gate are closed:

| Question | Verdict |
|---|---|
| A. Can plain assignment shadow? | No. It assigns nearest visible binding; only total lookup failure creates current-scope binding. |
| B. Can explicit declaration shadow? | Yes, across a child-scope boundary; same-scope declaration is an error. |
| C. Can loop binder shadow? | Yes. It is an explicit binder with a fresh loop-body BindingId. |
| D. Can local declaration shadow parameter? | Yes in a child scope; no in the callable root, where it is a duplicate. |
| E. Does if create lexical child scopes? | Yes, one independent child per arm. |
| F. Does for/while body create lexical child scope? | Yes. |
| G. Does discard block create scope? | Yes for block form; single-expression discard adds no scope. |
| H. Do branch locals merge by same spelling? | No, never. |
| I. Does first assignment search outer scopes? | Yes, through the full visible lexical chain. |
| J. Can unreachable declaration cause duplicate-binding error? | Yes; lexical validity is structural. |
| K. Can nested callable see outer names before capture semantics exist? | Resolver detects the outer declaration as CaptureRequired, but v0 rejects use with CaptureSemanticsUnavailable. |
| L. Does lexical scope equal cleanup scope? | No. A later explicit mapping/certificate may relate them. |

### Required decision table

| Source pattern | Binding result | Visible after construct? | Shadow? | Needs flow join? | Diagnostic? |
|---|---|---:|---:|---:|---|
| x = 1 | implicit BindingId in current scope | yes, to scope end | no | no in straight line | none if assignment valid |
| x: Int64 | explicit uninitialized BindingId | yes, to scope end | only if outer x | no at declaration | use may be uninitialized |
| x: Int64 = 1 | explicit initialized BindingId | yes, to scope end | only if outer x | no in straight line | duplicate if same-scope x |
| outer x plus inner x = value | resolves outer BindingId | yes as outer | no | only if control-flow construct | assignment diagnostics only |
| outer x plus inner x: T = value | fresh inner BindingId | no after child | yes | no successor join for inner | optional shadow warning |
| if arm first-binding x | distinct arm-local BindingId | no after if | no outer shadow | no successor binding | post-if x is unknown |
| enclosing x: T plus branch x = value | same enclosing BindingId | yes | no | yes | maybe-uninitialized/type/ownership later |
| for x in xs | fresh for-body binder BindingId | outer x only after loop | yes if outer x | element/loop state later | optional shadow warning |
| loop body first-binding y | fresh loop-body BindingId | no | no unless explicit | no successor binding | post-loop y unknown |
| parameter x; x = value | same parameter BindingId rebound | yes in callable root | no | if conditional/loop | transfer diagnostics possible |
| parameter x; x: T = value in root | declaration rejected | parameter remains | attempted same-scope duplicate | no | ParameterNameCollision/duplicate |
| nested function references outer x | outer BindingId found across boundary as capture candidate | not usable in v0 | no | capture gate, not flow join | CaptureSemanticsUnavailable |
| unreachable x: T declaration | structural BindingId only | lexically yes after point | normal rules | no reachable value join | duplicate still diagnosed |

The strict branch-local rule does not create an unacceptable scientific
ergonomics conflict. Simple straight-line scientific functions remain:

    function rk4_step(y, dt)
        k1 = rhs(y)
        k2 = rhs(y + dt * k1 / 2)
        k3 = rhs(y + dt * k2 / 2)
        k4 = rhs(y + dt * k3)
        y + dt * (k1 + 2*k2 + 2*k3 + k4) / 6
    end

Loop-heavy code needs declarations only for values intentionally consumed
after the loop:

    total = 0.0
    for sample in samples
        weight = evaluate(sample)
        total = total + weight
    end
    total

Newton iteration naturally updates outer state while keeping residual and step
temporaries loop-local. Matrix/tensor and particle loops obtain local binders
without ceremony; nested binders may intentionally reuse conventional names.
Compiler code obtains deterministic symbol-table, AST-walk, arena-index, and
diagnostic locals, with explicit child declarations available for intentional
shadowing. Rename, go-to-definition, find-references, hover, and shadow
highlighting all follow stable declaration identities.

No new syntax, module prerequisite, or ownership redesign is required to
implement identifier-to-BindingId production. The remaining capture, module,
iterator, and CFG questions have explicit conservative boundaries and cannot
change local v0 binding identity.

Therefore:

    STEP_233_LEXICAL_SCOPE_BINDING_RESOLUTION_GO
