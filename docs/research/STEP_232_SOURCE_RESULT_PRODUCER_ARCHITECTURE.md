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
    -> callable/control and typed-expression resolution
    -> compositional normal/abrupt source effects
    -> source result origin and discipline analysis
    -> Step 230 exit-observation adapter
    -> frozen evidence, exact expectation, staging, and lifetime authority
```

The lexer and parser own spelling, nesting, and spans only. Syntax nodes do not
contain tail, result type, transfer, ownership, lifetime, or discardability
decisions. The source producer resolves callable and loop targets, propagates
demand through sequences and branches, and keeps structural return/discard
presence separate from reachable effects. It does not perform Step 230 result
joins or exact expectation checks itself.

Owned Copy and Move results are accepted only through
`stageOwnedFunctionResult`. Borrowed exits are accepted only after
`resolveBorrowedResultLifetime`. Normal tail and explicit return use the same
adapter and retain distinct `SourceResultOrigin` values. Discard queries the
independent `SourceDiscardabilityAuthority`; its production fallback returns
`Unknown`, never permission.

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
- There is no closure/lambda spelling, consume-parameter spelling,
  break-with-value, value-producing ordinary loop, Unit/Never MVM kind, or
  parser-inferred divergence.
- The source slice has no authorized vector literal, local-view constructor,
  or consumed-parameter declaration syntax. Tests reach existing aggregate
  staging and lifetime authority through explicitly declared external-call
  semantics; resource discard decisions remain external.
- Runtime execution, CFG construction, backend lowering, CCIR changes, and
  public serialization of source discipline are outside Step 232.

Malformed syntax makes coverage incomplete. Unsupported or unknown semantic
authority also stays incomplete; neither state is converted to Unit,
divergence, permission, or a public contract fact.
