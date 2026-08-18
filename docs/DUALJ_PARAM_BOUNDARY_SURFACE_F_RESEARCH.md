# DualJ PARAM-BOUNDARY-SURFACE-F — Parameter Boundary Ownership Surface — Final Freeze Audit

> **Historical research record — Historical Syntax Epoch: pre-0.0.1.**
> Code examples in this document may use pre-0.0.1 surface syntax (for
> example colon-typed `name : Type` declarations or the `result`-era
> handler spelling) and are **not** current executable DualJ authority.
> The current 0.0.1 language surface is defined by the DLR under
> `language-reference/source/docs/`.

Status: RESEARCH / SPECIFICATION ONLY. No production code, no test,
no parser/lexer/EBNF, and no documentation of existing gates was
changed by this document. The reviewer decides the freeze from this
report.

```text
Struct S1                 PASS / FROZEN
Struct S2                 PASS / FROZEN
Struct S3                 PASS / FROZEN
Struct S4                 PASS / FROZEN
PARAM-BOUNDARY-SURFACE-R  PASS / RESEARCH FROZEN
STEP236-AFRESH-R1         PASS / FROZEN
STEP236-AFRESH            PASS / FROZEN
```

## 0. Mission and scope

This gate closes exactly one question: whether the leading ownership
surface —

    declaration:        consuming x:T
    named caller owner: f(consuming x)

— is sufficiently closed to become normative DualJ source syntax. It
does NOT reopen the broad design survey (PARAM-BOUNDARY-SURFACE-R),
does NOT reopen the call-boundary transaction semantics
(STEP236-AFRESH), and does NOT expand into a general ownership
language.

All decisions below are audited against two authorities:

1. the frozen semantic baseline (axioms A–Q of the gate, code-backed
   in PublicContract.h, FunctionSemantics.h, CallableInvocation.*,
   SourceCallableContractFormation.*, SourceResultProducer.*,
   SourceControlFlowAnalysis.*, SourceSyntax.*); and
2. the actual current parser/evaluator, re-verified in this audit
   (citations inline).

## 1. Frozen semantic baseline — restated, not reopened

A–Q accepted verbatim as axioms. The load-bearing facts for THIS gate:

- Ordinary parameter passing is not assignment
  (FunctionSemantics.h:54-58).
- Consume is explicit call-boundary ownership transfer; it is never
  inferred from AssignmentMode, type size, Copy/Move semantics,
  cleanup, function name, function body, last-use analysis,
  optimization, result ownership, policy, backend, or ABI.
- All argument expressions evaluate left-to-right BEFORE the outer
  boundary; only afterwards may Phase B atomically establish the
  boundary (CallableInvocation.cpp:111-271 Phase A read-only
  validation; :273+ Phase B "materialize all transitions only after
  every validation passes").
- AFRESH (STEP236-AFRESH, implemented) validates every argument
  observation's authority against the POST-evaluation caller world
  before Phase B: validateAuthorityContinuity
  (CallableInvocation.cpp:58-103) runs in Phase A before any caller
  mutation (:141-153). The witness classes are
  EvaluationOwned / DirectSource / BorrowedCapability /
  UnwitnessedBorrow (CallableInvocation.h:110-175).
- Consume transfers SAME ValueInstance; caller authority ends; callee
  receives authority; cleanup responsibility transfers iff applicable;
  never silently Copy-falls-back.
- BoundaryOwnership is independent of AssignmentMode and
  requiresCleanup; Mutate != Exclusive != NoAlias
  (PublicContract.h:36-47).
- Same-boundary Consume+Read/Mutate alias legality and the
  same-V Consume+Consume rejection (zero state change) are frozen
  (S4-CALL-ATOMIC-01).
- ValueInstance identity != ownership-authority identity; SAME-V
  pass-through produces SAME V under a NEW current ownership
  authority; the old authority never resurrects.

## 2. Decision map (one-line verdicts)

| § | question | verdict |
|---|---|---|
| 3 | declaration spelling | FREEZE `consuming` |
| 4 | contextual keyword | FREEZE — Identifier, positional |
| 5 | parameter disambiguation | FREEZE — one-token lookahead slot rule |
| 6 | call-site spelling | FREEZE `f(consuming x)`, slot-attached intent |
| 7 | call-grammar disambiguation | FREEZE — marker admits ONLY a bare source-name token |
| 8 | named-owner rule | FREEZE — marker required |
| 9 | ephemeral rule | FREEZE — marker not required |
| 10 | marker on ephemerals | FREEZE — D, not grammar-supported in v0 |
| 11 | marker creates no authority | FREEZE |
| 12 | field transfer | FREEZE — grammar-level rejection; no S2 expansion |
| 13 | contract is authority | FREEZE |
| 14/15 | missing / wrong marker | FREEZE — two new diagnostics + safe fix-it |
| 16–18 | Copy-type / cleanup certificates | FREEZE |
| 19/20 | same-V alias / double Consume | FREEZE — existing laws unchanged |
| 21–23 | AFRESH / divergence / pass-through | FREEZE — existing laws unchanged |
| 24 | access surface | FREEZE — ownership surface ONLY; Read/Mutate deferred |
| 25 | ordinary parameter default | FREEZE — CallerRetains, not "Read" |
| 26 | public/private/recursive | FREEZE — declaration evidence role only |
| 27 | source compatibility | FREEZE — both directions breaking |
| 28 | parameter rename | FREEZE — position is identity |
| 29 | no dispatch | FREEZE |
| 30 | function types | FREEZE requirement; syntax deferred |
| 31 | method/self | FREEZE requirement; spelling deferred |
| 32/33 | closure / consume-expression firewalls | FREEZE |
| 34–36 | style / quantity ids / recovery | FREEZE (tables below) |
| 37 | caller place restriction | FREEZE — A, direct source binding only |
| 38 | ephemeral + place coexistence | FREEZE — two routes, one boundary law |
| 39 | AST minimum | FREEZE (below) |
| 40 | lowering authority | FREEZE (below) |
| 41 | validation order | FREEZE — production-verified order (below) |
| 42 | unknown contract | FREEZE — fail closed |
| 43/44 | diagnostics / fix-its | FREEZE (below) |
| 45 | tooling | expectations only |

## 3. Declaration spelling — FINAL

**`consuming` is the normative declaration spelling.**

    function submit(consuming state:State)
        ...
    end

Audit results:

- **Current parameter grammar**: `name` (Identifier or
  QuantitySymbolCandidate) + optional `: Type`, comma-separated,
  no modifiers exist today (SourceSyntax.cpp:595-624;
  SourceSyntax.h:123-128). The modifier occupies a NEW slot; nothing
  is re-read.
- **Quantity identifiers**: `consuming \psi:State` is valid —
  the parameter-name slot already accepts QuantitySymbolCandidate
  (SourceSyntax.cpp:602-614).
- **Nested functions / generics / recursion / public contracts**: the
  modifier is a per-slot declaration fact; it composes positionally
  with every existing formation route (§26). No generic machinery is
  touched (axiom: transfer is type-agnostic).
- **Formatting/readability**: participial, Julia-like, no Rust-style
  punctuation density (§34).
- **Collisions**: `consume` (imperative) stays reserved for the
  future VALUE-CONSUME-SURFACE-R expression; `sink` (jargon),
  `owned` (exclusivity connotation), `take`
  (identifier/verb collision), `move` (frozen Move semantics)
  remain rejected per PARAM-BOUNDARY-SURFACE-R §5-§7.

**`consuming` means EXACTLY:**

    BoundaryOwnership::OwnershipTransferred

and implies NOTHING else: not Move assignment, not a cleanup
requirement, not mutation, not Exclusive, not NoAlias, not a shape
change, not storage replacement, not escape.

## 4. Contextual keyword — FINAL

**`consuming` remains lexically Identifier.** The lexer is
unchanged (the keyword set stays the closed if/else chain at
SourceSyntax.cpp:119-140; no `KwConsuming` token is added). The
parser interprets the Identifier text `consuming` contextually
in EXACTLY TWO positions:

1. the parameter-declaration slot (§5);
2. the call-argument slot (§7).

Everywhere else the identifier is ordinary. The following remain legal
where unambiguous:

    consuming = 3
    function consuming(x:Float64) ... end
    struct S; consuming: T; end      # field named consuming
    f(consuming)                     # ordinary identifier argument
    f(consuming(x))                  # ordinary call (§7)
    for consuming in xs ... end      # loop binder named consuming

No globally reserved `consuming` is introduced, so no existing
user source is reinterpreted. The lookahead rules below are
sufficient: each contextual position is decided by ONE token of
lookahead after the Identifier, and both positions are grammars where
a bare `consuming` + name-token juxtaposition has no competing
ordinary reading.

## 5. Parameter grammar disambiguation — FINAL

In the parameter-declaration loop, when the current token is an
Identifier whose text is `consuming`:

- followed by a parameter-name token
  (Identifier | QuantitySymbolCandidate)
  → **contextual modifier**; consume the modifier, then parse the
  following name token as the parameter name (optional `: Type`
  follows exactly as today);
- followed by ANYTHING else (`:`, `,`, `)`, or any
  future parameter terminator such as a default-value `=`)
  → **ordinary parameter named `consuming`**.

Stress table (all v0-legal parse outcomes):

| source | parse |
|---|---|
| `consuming x:T` | modifier + parameter x : T |
| `consuming x : T` | same (whitespace irrelevant) |
| `consuming x` | modifier + untyped parameter x (untyped parameters are legal today) |
| `consuming \psi:T` | modifier + quantity-named parameter \psi : T |
| `consuming consuming:T` | modifier + parameter named consuming : T |
| `consuming: T` | parameter named consuming : T |
| `consuming` | parameter named consuming (no type) |
| `consuming, x:T` | parameter named consuming, then parameter x : T |
| `x consuming` | parse error (same as today — not two parameters) |

The rule is scoped to parameter-list position only. It does NOT apply
to function names, struct fields, loop binders, or assignment targets.
The identifier universe (Identifier + QuantitySymbolCandidate) is
unchanged; `consuming` is merely contextual syntax around the
existing parameter-name slot. If v0 ever adds parameter defaults, the
terminator set extends without disturbing the rule.

## 6. Call-site spelling — FINAL

    submit(consuming state)

is the normative named-owner transfer acknowledgement.

- `consuming` belongs to the CALL ARGUMENT grammar, not to
  general expression grammar.
- Conceptually:

      SourceCallArgumentSyntax {
          expression
          optionalBoundaryIntent    -- CallBoundaryIntent::ConsumeAcknowledged
      }

  NOT `UnaryExpression(Consume, expression)`.
- The marker performs ZERO ownership transition during parsing or
  argument evaluation. Actual transfer remains Step-236 Phase B. The
  marker is consumed only by boundary validation (§40-§41).

## 7. Call-grammar disambiguation — FINAL (narrowed v0)

Existing ordinary expression preserved:

    f(consuming(x))
        => ordinary call: call the function named `consuming` with x,
           pass its result to f.        (SourceSyntax.cpp:857-881 today)

The v0 marker grammar accepts ONLY a bare source-name token:

    CallArgument        ::= ConsumeAcknowledged | Expression
    ConsumeAcknowledged ::= 'consuming' SourceNameToken
    SourceNameToken     ::= Identifier | QuantitySymbolCandidate

Deciding rule, one token of lookahead: in the call-argument loop, an
Identifier `consuming` is a marker IFF immediately followed by a
name token (Identifier | QuantitySymbolCandidate). If followed by
`(` it is an ordinary call expression (unchanged path); if
followed by `,` or `)` it is an ordinary identifier
argument (unchanged path).

Explicitly ACCEPTED in v0:      `f(consuming x)`,
                                `f(consuming \psi)`.

Explicitly REJECTED/DEFERRED in v0 (grammar-level; no marker form
exists):

    f(consuming x.field)     # field MoveOut does not exist (§12)
    f(consuming foo())       # ephemeral; marker is meaningless (§10)
    f(consuming (x))         # 'consuming' + '(' => ordinary call
                             #   consuming((x)), never a marker
    f(consuming x + y)       # binary ephemeral; marker meaningless

Justification (closure argument): every argument that semantically
REQUIRES the marker (§8) is a bare-name DirectSource denotation; every
non-bare-name argument is either EvaluationOwned (marker redundant by
§9/§10) or lacks transfer authority (marker useless by §11). The v0
marker grammar therefore admits exactly the marker-requiring shape and
nothing else. Narrowing now is safe: a future gate may WIDEN to
`consuming <Place>` or `consuming <Expression>`
compatibly, while widening now would make later narrowing breaking.
Note the parenthesized case: `f((x))` where f's slot is Consume
still gets the missing-marker diagnostic with a fix-it that rewrites
to the canonical `f(consuming x)` (§14/§44) — no expressiveness
hole exists.

This narrow rule supersedes the PARAM-BOUNDARY-SURFACE-R §38 wording
("followed by an expression-start token"), which was research-stage
and would have collided with the `consuming(x)` call reading.
The final freeze resolves that collision in favor of the ordinary
call.

## 8. Named-owner rule — FINAL

If the resolved parameter is `BoundaryOwnership::OwnershipTransferred`
AND the evaluated argument's ownership authority derives directly from
a caller-visible named source binding (AFRESH witness class
DirectSource with Owned authority — an owned local/parameter read by
bare name), then the call site MUST contain explicit acknowledgement:

    f(consuming x)

Without it: semantic error MissingOwnershipTransferAcknowledgement
(§14). The local reader must see that the named source becomes
unavailable.

This applies INDEPENDENTLY of Copy/Move AssignmentMode,
requiresCleanup, and object size. A caller-retained parameter read is
Borrowed authority, not Owned — it fails §11 regardless of any marker.

## 9. Fresh owned ephemeral rule — FINAL

    consume_slot(make_value())

requires NO marker when the argument's authority is EvaluationOwned
(AFRESH witness class) — no caller-visible named owner exists whose
destruction needs local acknowledgement. This covers, per the frozen
witness production lanes (STEP236-AFRESH-IMPL §3):

- fresh construction results;
- S3 owned independent call results;
- binary/literal results;
- owned SAME-V pass-through results (SAME V under a NEW
  evaluation-result authority);
- Copy-terminal field extractions (a fresh owned value; the parent is
  NOT consumed).

The rule is defined by AFRESH semantic witness/result authority,
NEVER by syntax category: a parenthesized name is still DirectSource;
a call result is EvaluationOwned however it is written.

## 10. Optional marker on ephemerals — FINAL DECISION: D

`f(consuming make_value())` is **not grammar-supported in v0**:
the marker grammar admits only a bare source-name token (§7), and an
ephemeral argument is never a bare name. Attempting it is a
grammar-level rejection (the surface offers no spelling for it).

Rationale: the marker exists to acknowledge destruction of
caller-visible state; an ephemeral has none. This is the smallest rule
(A's consequence, stated as D's cause), produces no annotation noise,
and is widenable later without breaking anything. It supersedes the
research-stage "legal but redundant" suggestion
(PARAM-BOUNDARY-SURFACE-R §19/§36).

## 11. Marker does not create authority — FINAL

`consuming` is acknowledgement, not capability creation.

    f(consuming borrowed_value)   # parses (bare name), then FAILS
    f(consuming view)             # same
    f(consuming obj.field)        # no v0 grammar form at all (§7/§12)

When a bare-name marker form does parse, semantic analysis still
rejects it with the existing OwnershipTransferAuthorityUnavailable
whenever the existing Place/MoveOut/ownership authority does not
permit transfer. The marker cannot turn Borrowed → Owned, ViewOf →
exact owned value, or Read → MoveOut.

## 12. Field transfer boundary — FINAL

S2 v0 has NO field MoveOut (frozen). Therefore
`f(consuming o.field)` never reaches semantic analysis in v0 —
the marker grammar rejects it at parse time (§7). This is the cleanest
fail-closed outcome and causes NO S2 expansion. If a future gate
widens the marker grammar, semantic analysis must still fail closed on
Move-terminal field borrows (no transfer authority); Copy-terminal
extractions remain ephemerals under §9 (the parent is not consumed).
No field mutation/move-out design exists here.

## 13. Contract remains authority — FINAL

The call-site marker never overrides the callable contract.

    parameter = CallerRetains,  call = f(consuming x)
        => UnexpectedOwnershipTransferAcknowledgement (§15)

The marker is never a request to select another callable (§29), and
never reinterprets the contract. The resolved canonical contract is
the single semantic authority; markers acknowledge or mismatch.

## 14. Missing marker — FINAL

    parameter = OwnershipTransferred, argument = named caller owner,
    call = f(x)
        => MissingOwnershipTransferAcknowledgement
           ("this call boundary consumes x; acknowledge with
            f(consuming x)")

Exact English is implementation detail; the CONCEPT is frozen. Fix-it:
insert `consuming` (possibly also removing parentheses, e.g.
`f((x))` → `f(consuming x)`) ONLY when all §44
conditions hold.

## 15. Redundant / wrong marker — FINAL

    parameter = CallerRetains, call = f(consuming x)
        => UnexpectedOwnershipTransferAcknowledgement
           ("this parameter does not transfer ownership")

Zero caller-state change. The marker is never interpreted as a request
to select another callable.

## 16. Copy-semantic type certificate — FINAL

    n:Int64 = 7
    take(consuming n)     # take's parameter is OwnershipTransferred

After the successful call: n is unavailable/moved-from according to
source binding semantics. NO Copy occurs merely because Int64
assignment is Copy — the kernel's Consume gate consults ownership +
requiresCleanup only, never assignmentMode (CallableInvocation.cpp
84-112; PARAM-BOUNDARY-SURFACE-R §13).

    take(n)               # error: named-owner acknowledgement required

## 17. Cleanup-free certificate — FINAL

The same example demonstrates: Consume does NOT imply
requiresCleanup. A cleanup-free value still transfers ownership
authority; no fake cleanup obligation may be created on either side of
the boundary.

## 18. Cleanup-requiring certificate — FINAL

For a nominal cleanup-requiring aggregate:

    take(consuming state)

transfers SAME V, ownership authority, and exactly-one cleanup
responsibility. After Phase B the caller no longer owns cleanup.
Consume and requiresCleanup remain independent axes (§14 of
PARAM-BOUNDARY-SURFACE-R).

## 19. Same-V alias surface — FINAL

    a and b alias SAME V
    f(consuming a, b)     # slots: Consume + Read

LEGAL where existing lifetime checks permit. `consuming` on b is
NOT required: the marker corresponds to SLOT ownership transfer, not
global alias-destruction syntax. After the boundary, caller aliases
expire per existing Step-236 law (STEP236-AFRESH-R1 §17 reconfirmed:
freshness runs on the post-evaluation world; the pending boundary's
own Consume does not pre-invalidate b).

## 20. Same-V double Consume — FINAL

    f(consuming a, consuming b)   # a,b alias SAME V
        => AliasConsumeConflict (existing kind)

AFRESH + Step-236 validation rejects before Phase B; zero ownership
state change from the rejected outer call (S4-CALL-ATOMIC-01).

## 21. Nested AFRESH certificates — FINAL

A. `outer(consuming x, inner_read(x))` — LEGAL: outer Consume is
   deferred; inner read happens first; AFRESH proves x remains
   current; outer Phase B then consumes x.
B. `outer(x, inner_take(consuming x))` — outer slot0 depends on
   x; inner consumes x; AFRESH rejects the stale outer argument
   (ArgumentAuthorityExpired, ConsumedByLaterArgument).
C. `outer(consuming x, inner_take(consuming x))` — likewise
   rejects the outer stale authority after inner transfer.

The caller marker itself does not alter any of these results — the
marker is inert during argument evaluation (§6).

## 22. Divergence — FINAL (normative documentation example)

    outer(consuming x, diverge())

If the later argument diverges, the outer boundary never commits and x
is NOT consumed by outer. This holds despite the textual
`consuming x`: marker = deferred intent, not an immediate
operation. The boundary is never reached; earlier legitimate
argument-expression effects remain (frozen A/B distinction).

## 23. Pass-through reinitialization — FINAL (normative example)

    x = pass(consuming x)   # pass: consumes parameter 0,
                            #       returns Owned SameValue(parameter 0)

Sequence: RHS argument evaluation → AFRESH → call Phase B consumes the
old x authority → callee stages SAME V into result → result carries a
NEW current ownership authority → RHS completes → ordinary assignment
reinitializes binding x with SAME V. Legal if existing assignment law
permits it (it does: moveAssignIntoUninitialized rehomes the carrier —
PARAM-BOUNDARY-SURFACE-R §18 traces the full path). There is a
temporary moved/uninitialized interval for binding x between boundary
transfer and assignment adoption. No old-authority resurrection
occurs. Exactly-one cleanup responsibility throughout.

## 24. Access surface decision — FINAL: A

Freeze the OWNERSHIP surface only. Read/Mutate source spelling remains
deferred to a later access-surface gate. No `mutating` call
syntax is added here. Reasons (repository-grounded,
PARAM-BOUNDARY-SURFACE-R §20-§21): private access is already
body-inferred with declared ceilings; mandatory call-site mutation
acknowledgement would break existing source for a fact that is not
locally destructive; the slot design composes positionally with a
future access modifier (fixed order, one modifier per axis, unknown
modifiers are parse errors).

## 25. Default ordinary parameter — FINAL

    x:T   means   BoundaryOwnership::CallerRetains

The source spelling alone does NOT freeze Read vs Mutate: retained
access remains governed by the existing access authority
(body-inferred evidence and declared ceilings). Documentation must
never describe an ordinary parameter as simply a "Read parameter".

## 26. Public / private / recursive — FINAL

`consuming x:T` supplies EXACTLY ONE declaration fact:
BoundaryOwnership::OwnershipTransferred, in the same role the type
annotation plays for SemanticType.

- PRIVATE: access and other permitted dimensions keep their existing
  formation rules (inferred with optional declared ceilings).
- PUBLIC/EXPORTED: the modifier becomes a stable public ownership
  contract fact on the formed canonical contract.
- RECURSIVE: a recursive consuming function declares `consuming`
  in the already-required declared/provisional contract
  (RecursiveContractRequired route); the modifier supplies the
  ownership part before recursive body analysis but does NOT magically
  supply every other provisional contract dimension.

One keyword does not replace the public/recursive contract system.

## 27. Source compatibility — FINAL

    x:T          →  consuming x:T       BREAKING
    consuming x:T → x:T                BREAKING

under current v0 compatibility law
(classifyBoundaryOwnershipCompatibility: any BoundaryOwnership change
= Breaking; PublicContract.h:106-113). ABI may remain identical
(lowering may ignore ownership). ABI compatibility != source-semantic
contract compatibility.

## 28. Parameter rename — FINAL

    consuming x:T  →  consuming state:T

retains an identical semantic contract. Parameter position
(ContractParameterIndex) is authority identity; spelling is not.
Renames are never compatibility events.

## 29. Ownership modifier does not dispatch — FINAL

`consuming` does NOT participate in overload/dispatch selection.
DualJ has no overload authority at all: call resolution is by resolved
CallableSymbolId with ONE formed canonical contract per symbol, and
resolution consumes argument TYPES only (SourceResultProducer.cpp:
3757-3803; SourceControlFlowAnalysis.cpp:999-1008). `function
f(x:T)` plus `function f(consuming x:T)` are the SAME symbol
with contradictory contracts → a declaration contradiction, never two
overloads. Any future dispatch authority must constitutionally exclude
ownership/access markers from selection.

## 30. Function-type future reservation — FINAL

No function-type ownership syntax is implemented or forced on the
parser now. One semantic requirement is frozen: a callable
type/contract capable of higher-order invocation must NOT erase
BoundaryOwnership. Conceptually:

    retained  (T)->R   !=   consuming (T)->R

even though exact future source spelling is deferred. Ownership facts
participate in callable-type COMPATIBILITY; they are never an overload
key (§29).

## 31. Method / self future reservation — FINAL

No method syntax is designed now. Frozen requirement: a consuming
receiver must eventually be representable as the SAME
BoundaryOwnership::OwnershipTransferred semantic fact on a
distinguished receiver/parameter authority (parameter slot 0). The
chosen per-slot grammar composes with this (PARAM-BOUNDARY-SURFACE-R
§30): a future receiver modifier occupies the same per-slot ownership
position. Exact dot-call spelling remains DEFERRED.

## 32. Closure capture firewall — FINAL

This gate does NOT design capture ownership. Call-boundary consuming
and capture-time ownership transfer occur at different semantic
sequencing points (boundary transition vs capture formation). The word
may eventually be reused contextually; the ontology remains distinct.

## 33. General consume-expression firewall — FINAL

NOT introduced here:

    consume x
    y = consume x
    return consume x

Those belong to VALUE-CONSUME-SURFACE-R. The imperative `consume`
spelling is reserved for that future investigation. This gate's
modifier is the adjective/participle `consuming` only.

## 34. Format / style — FINAL (realistic examples)

    function evolve(
        state:State,
        dt:Float64,
        consuming workspace:Workspace
    )

    evolve(state, dt, consuming workspace)

    function submit(consuming packet:Packet)
        ...
    end

    submit(consuming packet)

The surface stays Julia-like: one word, no Rust-style punctuation
density, readable in multi-line scientific calls. Line breaks between
the modifier and its source name are ALLOWED (the slot rule is
token-based, not line-based, matching the existing call grammar's
separator handling); comments between them are skipped.

## 35. Quantity identifiers — FINAL

    function f(consuming psi:State)

is valid: QuantitySymbolCandidate is an existing parameter-name token
(SourceSyntax.cpp:602-614). Likewise `f(consuming psi)` is a
valid acknowledged argument, and quantity parsing is not otherwise
touched. The identifier/quantity-symbol universe is NOT changed;
`consuming` is contextual syntax around the existing name slot.

## 36. Parser recovery cases — FINAL categories

| source | category |
|---|---|
| `function f(consuming)` | ordinary parameter named consuming (untyped) — valid |
| `function f(consuming :T)` | ordinary parameter named consuming : T — valid |
| `function f(consuming consuming:T)` | modifier + parameter named consuming : T — valid |
| `f(consuming)` | ordinary identifier argument — valid |
| `f(consuming,)` | ordinary identifier argument + trailing comma — valid |
| `f(consuming x,)` | marker + acknowledged source x — valid |
| `f(consuming consuming(x))` | malformed modifier use — marker + source-name `consuming` followed by unexpected `(`; parse error, recovery may re-read `consuming(x)` as the ordinary argument expression |
| `f(consuming x: T)` | malformed modifier use — `:` after the acknowledged source (type annotations are declaration-slot syntax) |
| `f(consuming consuming x)` | malformed modifier use — extra name token after the acknowledged source |
| `f(consuming a + b)` | malformed modifier use under v0 grammar (§7) |
| `f(consuming (x))` | ordinary call `consuming((x))` — NOT a marker |

Exact English messages remain implementation detail; the CATEGORIES
(ordinary identifier / contextual modifier / malformed modifier use /
ordinary expression) are frozen as above.

## 37. Caller place restriction — FINAL DECISION: A

A. caller marker allowed only for a direct source binding:
   `f(consuming x)` / `f(consuming psi)`.

B (any transferable Place) and C (arbitrary expression) are NOT chosen
for v0. Grounding: the existing generic PlaceAuthority (S3b) is real,
but in v0 the only places that actually hold transferable ownership
authority ARE direct source bindings — fields have no MoveOut (S2) and
every other transferable value is an EvaluationOwned ephemeral. B
would therefore admit syntactically expressible but semantically dead
(or redundant) forms; C additionally collides with the
`consuming(x)` call reading (§7). A keeps grammar and semantics
in 1:1 correspondence and is widenable later. Interaction with field
MoveOut: since the marker grammar never accepts `x.field`, no S2
place law is consulted by the surface at all.

## 38. Fresh ephemeral and place rule coexist — FINAL

No contradiction:

    f(make_state())          # EvaluationOwned → transfers, no marker
    f(consuming x)           # DirectSource named owner → marker required

Two routes converge into the same canonical BoundaryOwnership
application (Phase B). The marker REQUIREMENT is a property of the
argument's AUTHORITY CLASS (DirectSource vs EvaluationOwned), never of
syntax category; the marker GRAMMAR is a property of syntax (bare name
only). Both statements are frozen together and are mutually consistent
because bare-name arguments are never EvaluationOwned.

## 39. AST minimum — FINAL (conceptual, not implemented)

Declaration side:

    SourceParameterSyntax
        name, quantityName, type, span          -- unchanged (SourceSyntax.h:123-128)
        optional boundaryOwnershipModifier      -- NEW: Consume + modifier span

Call side (precedent: NominalConstruction's `initializers`
vector already parallels `children`, SourceSyntax.cpp:836-838):

    Call node
        children                                 -- unchanged expression children
        argumentIntents                         -- NEW parallel vector, index-aligned:
                                                --   optional { ConsumeAcknowledged, span }

Required property: ownership intent attaches to the ARGUMENT SLOT,
never to the expression AST. No expression kind learns about parameter
ownership; intents are not bindings, are never lexically resolved, and
flow only as boundary facts.

## 40. Lowering authority — FINAL

Declaration syntax:

    consuming x:T
        ↓ declaration evidence (formation seedDeclarationEvidence —
          the SAME single route as parameter types)
        ↓ FunctionParameterEntryDisposition::Consume
        ↓ BoundaryOwnership::OwnershipTransferred
        ↓ canonical callable contract
        (public/recursive projection unchanged; the AFRESH
         implementation already extended seedDeclarationEvidence to
         carry declared boundary ownership — prerequisite already
         landed, STEP236-AFRESH-IMPL §14)

Call syntax:

    f(consuming x)
        ↓ caller acknowledgement fact (argument slot intent)
        ↓ resolved slot contract comparison (§13-§15)
        ↓ normal Step-236 / AFRESH validation
        ↓ atomic Phase B

There is NO independent SourceConsume semantics engine. The surface is
a pure projection into the existing canonical authorities.

## 41. Call-site marker validation order — FINAL (production-verified)

The recommended conceptual order IS the production order; no
sequencing change is required:

1. parse the argument marker (parse time; slot-attached);
2. evaluate argument expressions normally, left-to-right — the marker
   is INERT and participates in no evaluation
   (SourceResultProducer.cpp:3731-3740; flow analog
   SourceControlFlowAnalysis.cpp:979-998);
3. resolve the callable / obtain the canonical contract — this happens
   AFTER argument evaluation in BOTH worlds because resolution
   consumes argument types (SourceResultProducer.cpp:3757-3803;
   SourceControlFlowAnalysis.cpp:999-1008); unchanged;
4. verify marker-vs-slot ownership requirement — a NEW PURE predicate
   (no state), legally placed at the head of the call-application
   path after resolution, before/with Phase A;
5. AFRESH authority-continuity validation (existing, Phase A;
   CallableInvocation.cpp:58-103,141-153);
6. ordinary Step-236 validation (existing, Phase A;
   CallableInvocation.cpp:111-271);
7. atomic Phase B (existing; CallableInvocation.cpp:273+).

The marker never changes evaluation state; steps 4-6 are read-only
predicates over the post-evaluation caller world; only step 7 mutates.

## 42. Unknown / unavailable contract — FINAL

If the callable contract or BoundaryOwnership is unavailable, the
call-site `consuming` marker does NOT grant permission. The call
fails closed with the existing resolution diagnostics (UnknownCallable
/ ExpressionEffectUnavailable, etc.). Explicit user intent is never
treated as semantic proof.

## 43. Diagnostic taxonomy — FINAL

A. **MissingOwnershipTransferAcknowledgement** (NEW) — named owner
   passed to an OwnershipTransferred slot without `consuming`.
B. **UnexpectedOwnershipTransferAcknowledgement** (NEW) —
   `consuming` on a CallerRetains slot.
C. **OwnershipTransferAuthorityUnavailable** (existing) — borrowed/
   view/no-MoveOut argument cannot satisfy a Consume slot.
D. **ArgumentAuthorityExpired** (existing, AFRESH) — a later argument
   expression consumed/retired/replaced the observed authority.
E. **AliasConsumeConflict** (existing) — same V into two Consume
   slots at one boundary.
F. Existing field/MoveOut failures where relevant (existing).

These are NOT collapsed into UseAfterMove. When Consume caused the
loss, diagnostics say "consumed at call boundary"; assignment moves
keep saying "moved".

## 44. Fix-it safety — FINAL

Offer the fix-it `f(x)` → `f(consuming x)` ONLY when ALL
hold:

- callable uniquely resolved;
- parameter slot exact;
- slot BoundaryOwnership::OwnershipTransferred;
- x is a caller-owned transferable DIRECT source binding;
- no earlier diagnostic already makes the call invalid;
- adding the marker creates no alias/double-consume invalidity.

Otherwise explain without auto-fixing (never for ephemerals — no v0
spelling exists; never for authority-insufficient sources).

## 45. Tooling contract — FINAL (expectations only)

- signature help: show `consuming` parameters;
- hover: explain that the caller loses ownership after a successful
  call boundary;
- semantic highlighting: MAY distinguish consuming arguments and
  post-call dead bindings.

No IDE feature is required for correctness.

## 46. Documentation examples — FINAL (usable almost verbatim)

```text
1. Ordinary retained parameter:

    function render(state:State, dt:Float64)
        # state remains usable by the caller after the call
        ...
    end

    render(state, dt)      # state stays caller-owned

2. Named consuming parameter:

    function submit(consuming packet:Packet)
        ...
    end

    submit(consuming packet)   # packet becomes unavailable after this call

3. Fresh ephemeral into a consuming slot:

    submit(make_packet())
        # legal without a marker: the fresh result has no
        # caller-visible named owner to acknowledge

4. Missing marker error:

    submit(packet)
        # error: this call boundary consumes `packet`;
        # acknowledge with: submit(consuming packet)

5. Unexpected marker error:

    function inspect(packet:Packet) ... end

    inspect(consuming packet)
        # error: this parameter does not transfer ownership

6. Divergence preserves the named owner:

    outer(consuming x, diverge())
        # diverge() never returns: the boundary never commits,
        # so x remains owned by the caller

7. Nested later Consume triggers the AFRESH error:

    outer(consuming x, inner_take(consuming x))
        # error: inner_take consumed x first (its boundary committed
        # during argument evaluation); the outer argument's authority
        # is stale — ArgumentAuthorityExpired. Only the INNER call
        # consumed x.

8. Copy-semantic Int64 Consume:

    n:Int64 = 7
    take(consuming n)     # SAME value transfers; n becomes unavailable;
                          # no Copy occurs even though Int64 assignment is Copy
    take(n)               # error: named-owner acknowledgement required

9. SAME-V pass-through reinitialization:

    x = pass(consuming x)  # pass consumes parameter 0 and returns the
                           # SAME value; x ends up current again under a
                           # NEW ownership authority (no resurrection)

10. Same-V double Consume rejection:

    f(consuming a, consuming b)   # a and b alias the same value
        # error: AliasConsumeConflict — two Consume slots may not name
        # the same ValueInstance; nothing is consumed, no state changes
```

(Comment syntax `#` verified against the lexer,
SourceSyntax.cpp:98-101.)

## 47. Implementation scope — SMALLEST round (if/when opened)

INCLUDED:

- parser/HIR: `consuming` contextual recognition in the two
  slots; SourceParameterSyntax modifier field; Call `argumentIntents`
  parallel vector (§5/§7/§39);
- declaration contract projection: formation seed reads the modifier
  into FunctionParameterEntryDisposition::Consume /
  BoundaryOwnership::OwnershipTransferred (§40);
- call-argument intent propagation: intents ride the evaluated
  arguments into applyCanonicalCallSite (§40);
- marker-vs-contract validation + the two new diagnostics
  (§13-§15, §43) + fix-it (§44);
- tests (§48).

EXCLUDED (do not touch):

- Step-236 semantics / AFRESH semantics (already implemented and
  frozen);
- field MoveOut; Mutate surface; method system; closure system;
  generic system; general consume expressions; ABI/layout work.

## 48. Required future test certificates — FINAL (minimum set)

- **PARAM-SURFACE-DECL-01** — `consuming x:T` lowers to
  OwnershipTransferred; body move-out of x becomes legal; projected
  contract keeps Consume with no retained access axis.
- **PARAM-SURFACE-CONTEXTUAL-01** — `consuming` stays
  Identifier: `consuming = 3`, `function consuming(x:Float64)`,
  parameter/field/variable named `consuming`, `f(consuming)`,
  `f(consuming(x))` all behave as ordinary identifiers; only the
  two contextual positions interpret it.
- **PARAM-SURFACE-NAMED-CALL-01** — `f(consuming x)` consumes x
  atomically after validation; x moved/uninitialized post-call.
- **PARAM-SURFACE-MISSING-MARKER-01** — `f(x)` to an
  OwnershipTransferred slot with DirectSource-owned x →
  MissingOwnershipTransferAcknowledgement; safe fix-it offered only
  under §44.
- **PARAM-SURFACE-UNEXPECTED-MARKER-01** — `f(consuming x)` to a
  CallerRetains slot → UnexpectedOwnershipTransferAcknowledgement;
  zero state change.
- **PARAM-SURFACE-TEMP-01** — `f(make_state())` transfers the
  EvaluationOwned ephemeral without a marker;
  `f(consuming make_state())` is a v0 grammar-level rejection.
- **PARAM-SURFACE-COPYTYPE-01** — `take(consuming n)`, n:Int64:
  SAME V transfers, n unavailable, no Copy fallback; `take(n)`
  errors.
- **PARAM-SURFACE-CLEANUP-01** — cleanup-requiring aggregate:
  exactly-one responsibility transfers across the boundary;
  cleanup-free value: zero obligation facts.
- **PARAM-SURFACE-BORROW-REJECT-01** — borrowed SameValue / ViewOf
  arguments reject (OwnershipTransferAuthorityUnavailable) even with
  the marker; the marker creates no capability.
- **PARAM-SURFACE-FIELD-REJECT-01** — `f(consuming o.field)` has
  no v0 grammar form; Copy-terminal `f(o.copy_field)` transfers
  as an ephemeral; Move-terminal field into a Consume slot rejects (no
  MoveOut).
- **PARAM-SURFACE-ALIAS-01** — `f(consuming a, b)` with a,b SAME
  V, Consume+Read slots, legal under lifetime checks; no marker on b.
- **PARAM-SURFACE-DOUBLE-CONSUME-01** — `f(consuming a, consuming
  b)`, a,b SAME V → AliasConsumeConflict; zero caller-state change.
- **PARAM-SURFACE-DIVERGE-01** — `outer(consuming x, diverge())`:
  boundary never commits; x remains owned.
- **PARAM-SURFACE-AFRESH-01** — `outer(consuming x, inner_take(
  consuming x))` → ArgumentAuthorityExpired for the outer slot;
  exactly one consumption (the inner one).
- **PARAM-SURFACE-PASSTHROUGH-01** — `x = pass(consuming x)`
  with Owned+SameValue(0): SAME V rehomed under NEW authority;
  temporary moved interval; no resurrection; exactly-one cleanup.
- **PARAM-SURFACE-NODISPATCH-01** — two same-name declarations
  differing only in `consuming` = declaration contradiction,
  never overloads; resolution ignores markers.
- **PARAM-SURFACE-PARAM-RENAME-01** — renaming a consuming parameter
  leaves the canonical contract identical; no compatibility event.
- **PARAM-SURFACE-COMPAT-01** — CallerRetains↔OwnershipTransferred
  changes are breaking in BOTH directions; ABI may remain identical.
- **PARAM-SURFACE-POLICY-FIREWALL-01** — identical source produces
  identical ownership facts across targets/policies/backends.
- **PARAM-SURFACE-UNKNOWN-CONTRACT-01** — unresolved/unknown callable
  with a call-site marker fails closed with the existing resolution
  diagnostics; the marker grants nothing.

## 49. Hard veto check — FINAL

None triggered. The frozen plan requires: no ordinary-passing==
assignment; no implicit Consume from Move type; no hidden Copy
fallback; no immediate evaluation-time Consume (marker is deferred
slot intent); no general UnaryConsumeExpression; no marker overriding
the contract; no marker in dispatch; no global reservation of
`consuming`; no Mutate==Exclusive; no field MoveOut expansion; no
new AFRESH semantics; no payload snapshots; no policy/backend
ownership authority; no general consume expression; no method/
closure/generic implementation; no ABI/layout changes.

## 50. Refinements vs the research gate (documented deltas)

- Caller-marker grammar NARROWED from "Identifier('consuming') +
  expression-start token" (PARAM-BOUNDARY-SURFACE-R §38) to
  "Identifier('consuming') + bare source-name token" (§7): this
  resolves the `f(consuming(x))` collision in favor of the
  ordinary call and enables decision A of §37.
- Ephemeral marker NARROWED from "legal but redundant"
  (PARAM-BOUNDARY-SURFACE-R §19/§36) to "not grammar-supported" (§10
  decision D), the gate's strongly-preferred smallest rule.
- The provisional `StaleConsumedArgument` name was already
  retired by AFRESH in favor of `ArgumentAuthorityExpired`
  (reason axis); this gate inherits the implemented taxonomy (§43).
- Everything else in PARAM-BOUNDARY-SURFACE-R remains in force as
  cited.

## 51. Final freeze decision

**PASS.** Every section of the gate resolves without contradiction
against the frozen baseline, the implemented AFRESH kernel, and the
verified production parser/evaluator. No semantic or grammar blocker
exists. The surface is READY TO FREEZE.

## 52. Normative frozen summary

Declaration:
    `consuming x:T` — contextual modifier on the parameter slot;
    lowers to FunctionParameterEntryDisposition::Consume and
    BoundaryOwnership::OwnershipTransferred in the canonical callable
    contract; implies NOTHING else.

Caller named owner:
    `f(consuming x)` — CallBoundaryIntent::ConsumeAcknowledged on
    the argument slot; REQUIRED when the argument's authority derives
    from a caller-visible named source binding (DirectSource, Owned);
    missing ⇒ MissingOwnershipTransferAcknowledgement.

Caller ephemeral:
    `f(make_state())` — EvaluationOwned arguments transfer with
    no marker; the marker has no v0 spelling for non-name arguments.

Contextual keyword:
    `consuming` remains lexically Identifier, interpreted
    contextually ONLY in the parameter slot and the call-argument
    slot; no global reservation; `consuming = 3`, `function
    consuming(...)`, a parameter/field named consuming, and
    `f(consuming(x))` all remain legal.

Marker AST meaning:
    SourceCallArgumentSyntax { expression; optional boundaryIntent } —
    intent attaches to the argument SLOT (parallel vector on the Call
    node), never to the expression AST; zero ownership transition at
    parse or evaluation time.

Marker required when:
    resolved slot is OwnershipTransferred AND the evaluated argument
    is a caller-owned named source binding (DirectSource + Owned
    authority).

Marker forbidden/redundant when:
    slot is CallerRetains
    (UnexpectedOwnershipTransferAcknowledgement); argument lacks
    transfer authority (OwnershipTransferAuthorityUnavailable);
    argument is any non-name form (no v0 grammar).

Contract authority:
    the resolved canonical contract is the sole semantic authority;
    the marker acknowledges or mismatches, never overrides, never
    dispatches.

Transfer timing:
    argument expressions evaluate left-to-right first; the marker is
    inert; Phase A validates (marker-vs-slot, AFRESH freshness,
    Step-236 checks); Phase B commits atomically; divergence before
    the boundary consumes nothing.

AFRESH relationship:
    unchanged — marker facts ride the existing argument records into
    the same kernel stage; nested-call staleness follows the frozen
    ArgumentAuthorityExpired law.

Copy-type rule:
    SAME ValueInstance transfers; the caller binding becomes
    unavailable; NO Copy fallback — AssignmentMode is never
    consulted.

Cleanup rule:
    cleanup responsibility transfers iff requiresCleanup;
    cleanup-free values create zero obligation facts; Consume never
    implies cleanup.

Alias rule:
    Consume+Read on SAME V at one boundary is legal under existing
    lifetime checks; Consume+Consume on SAME V fails
    AliasConsumeConflict with zero state change.

Function-type requirement:
    a future callable type must not erase BoundaryOwnership;
    retained (T)->R != consuming (T)->R; syntax deferred.

Method/self:
    deferred

Mutate surface:
    deferred

General consume expression:
    deferred

Field MoveOut:
    deferred

## 53. Status / no implementation

DO NOT IMPLEMENT. Do NOT modify the parser. Do NOT add `consuming`.
Do NOT begin Struct S5. Do NOT begin VALUE-CONSUME-SURFACE.
Do NOT commit/push/reset/rebase/stash.

DualJ PARAM-BOUNDARY-SURFACE-F:
    PASS — SURFACE READY TO FREEZE
