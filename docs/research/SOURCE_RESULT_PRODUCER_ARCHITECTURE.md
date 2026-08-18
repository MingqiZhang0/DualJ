# Step 232 — Source Result Producer Architecture

Status: implemented source-semantic slice

This note records the authority boundaries of the first real `.duj` source
result path. It does not revise the Step 230 substrate or the Step 231
constitution.

## Pipeline

```text
source text
    -> lexer tokens and source spans
    -> one structural SourceSyntaxNode representation
    -> structural type-reference spelling and spans
    -> callable/control, type-reference, and expression resolution
    -> explicit iteration-element authority
    -> canonical binding Copy/Move state transitions
    -> compositional normal/abrupt source effects
    -> source result origin and discipline analysis
    -> Step 230 exit-observation adapter
    -> frozen evidence, exact expectation, staging, and lifetime authority
```

The lexer and parser own spelling, nesting, and spans only. A type reference is
stored as raw identifier spelling plus its span. The parser does not decide
whether `Int64`, `ParticleState`, or any other spelling names a semantic type.
Syntax nodes do not contain tail, resolved result type, transfer, ownership,
lifetime, iteration-element, or discardability decisions. The source semantic
resolver maps the current closed type set and diagnoses unresolved names or
unsupported positions after parsing.

The source producer resolves callable and loop targets, propagates demand
through sequences and branches, and keeps structural return/discard presence
separate from reachable effects. A `for` iterable is queried through
`SourceIterationAuthority`; only a known fresh-owned element result creates a
loop binding. Unknown, unsupported, and invalid iteration outcomes remain
separate diagnostics and never copy the iterable value into the element.

The known element is installed inside a loop-body lexical analysis checkpoint,
not in callable-final persistent state. The checkpoint contains visible named
bindings plus the value, cleanup, and lifetime-provenance registries. On loop
scope exit those normal-state facts are restored, while already materialized
return/divergence/loop-transfer effects, diagnostics, and structural discipline
presence remain in the enclosing analysis. This models a possible body
iteration without claiming that an element exists on the zero-iteration path.
IDs remain monotonic and are not reused.

General lexical shadowing policy is not frozen. A same-name outer binding is
therefore preserved and diagnosed as
`IterationVariableShadowingUnsupported`; container insertion behavior never
decides the language rule. Nested loop checkpoints naturally retain an outer
iteration binding while the inner body is analyzed, then remove only the
inner-loop abstract state.

Straight-line source assignment uses the frozen `SemanticState` kernels.
Copy creates a fresh `ValueInstanceId`; Move preserves identity, makes the
source binding uninitialized with `MovedFrom`, and transfers the active cleanup
carrier. Supported overwrite and self-assignment also use the canonical
kernels. Branch/loop-body assignment is conservatively incomplete until source
state joining is added. Assignment still produces Unit and is not reused as
function-result or argument-passing authority.

Owned Copy and Move results are accepted only through
`stageOwnedFunctionResult`. Borrowed exits are accepted only after
`resolveBorrowedResultLifetime`. Normal tail and explicit return use the same
adapter and retain distinct `SourceResultOrigin` values. Discard queries the
independent `SourceDiscardabilityAuthority`; its production fallback returns
`Unknown`, never permission.

The current parameter adapter is deliberately narrow: the closed v0 scalar set
is Copy-readable at a Borrow entry boundary and `VectorFloat64` remains a
caller-retained borrow. This knowledge lives in the semantic producer, not the
parser and not `assignmentModeForType`. A future general value-category query
should replace this adapter; it is not claimed as a general parameter rule.

## Concrete v0 slice

The parser supports Julia-like `function`, sequence, `if`/`else`, `return`,
`discard`, assignment/update, ordinary `for` and `while`, unit `break`,
`continue`, typed parameters, optional exact result types, scalar/Unit
literals, identifiers, calls, and simple binary expressions. Empty sequences,
assignment/update, callable declarations, and normally completing ordinary
loops produce canonical Unit. Loop bodies are ignored-value contexts.

## Deliberately deferred syntax and semantics

- Match and Consume Match spelling is not authorized in the repository, so no
  parser production or source lowering is invented.
- Structured propagation and its Result/error algebra remain a distinct future
  abrupt origin.
- Complete iterator protocols, borrowed/consuming iteration elements, and
  iteration state machines remain unfrozen. Step 232 accepts only facts from an
  injected narrow authority.
- Qualified, generic, union, trait, dependent, and type-expression grammars are
  not introduced. A Step 232 type reference is one identifier spelling.
- There is no closure/lambda spelling, consume-parameter spelling,
  break-with-value, value-producing ordinary loop, Unit/Never MVM kind, or
  parser-inferred divergence.
- The source slice has no authorized vector literal, local-view constructor,
  or consumed-parameter declaration syntax. Tests reach existing aggregate
  staging and lifetime authority through explicitly declared external-call
  semantics; resource discard decisions remain external.
- Runtime execution, CFG construction, backend lowering, CCIR changes, and
  public serialization of source discipline are outside Step 232.
- General branch/loop assignment-state joins and a complete resource or
  must-handle system remain deferred. Unsupported non-straight-line assignment
  is diagnosed instead of mutating a guessed state.

Malformed syntax makes coverage incomplete. Unsupported or unknown semantic
authority also stays incomplete; neither state is converted to Unit,
divergence, permission, or a public contract fact.
