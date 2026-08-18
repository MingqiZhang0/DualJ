# DualJ Struct v0 Closure S2 — Source Field Read / Logical Place Projection / Copy Extraction

Implementation record. Status: IMPLEMENTED, UNCOMMITTED, awaiting
independent audit.

```text
Struct v0 Closure S1:
    PASS / FROZEN

Struct v0 Closure S2:
    CODE GO — implemented (this record)
```

## 1. Syntax

- New `SourceTokenKind::Dot`. Number scanning already consumes a
  digit-adjacent decimal point, so float literals are byte-identical;
  a standalone `.` after any primary becomes the projection token.
- New `SourceSyntaxKind::FieldAccess`: children[0] = base expression;
  the field name is carried in text/nameSpan (a source spelling, never
  a BindingId, never a lexical declaration).
- `parsePostfix` builds left-associative chains (`p.inner.x` = nested
  FieldAccess nodes). Malformed forms (`p.`, `p..x`, `.x`) recover with
  diagnostics; no methods, no optional chaining, no property dispatch.

## 2. One Binding-root Place, one terminal extraction

Both the flow and the evaluator FLATTEN the chain into a single
FieldPath and resolve every segment's spelling against the
authoritative nominal descriptor (FieldId) with the frozen
projectType transition between segments. The evaluator then:

  root identifier -> lexical BindingId -> flowFactBefore(base) ->
  current Frame identity (the S1 anti-stale fusion, extended to
  assignment-introduced ImplicitVariable roots as local owned roots)
  -> deriveFieldReadSemantics (frozen L2: PlaceAuthority + terminal
  field semantics; read required; MoveOut never granted; projection
  never amplifies)
  -> current-child traversal through the REAL aggregate graph
  (findAggregateChild per FieldPath segment; no storage/layout, no
  fabricated child)
  -> terminal extraction per the frozen FieldReadRealization law:
     Copy terminal -> OwnedCopyExtraction (fresh scalar value, or
     recursively fresh aggregate via copyAggregateValue);
     Move terminal -> BorrowedObservation: Borrowed
     SameValueInstanceAs(childV), sourceValue == childV,
     lifetimeSource == childV, no MoveOut, no cleanup transfer.

Intermediates are never evaluated or copied (certified by the
record-census certificate: a three-segment scalar chain read adds
ZERO nominal records).

## 3. Flow

The abstract solver flattens the same chain, resolves the FieldPath
against the authoritative type context, and projects the terminal type
WITHOUT concrete aggregate traversal: Copy terminal -> Owned/Copy
value; Move terminal -> Borrowed value; no concrete child identity
enters the lattice. New canonical diagnostic
FieldProjectionUnavailable (flow-owned; the result producer never
duplicates) covers non-Binding roots, non-nominal roots, unknown
fields, and invalid projections.

Nominal-typed assignment now has its own abstract transition in the
flow lattice (the semantics-layer transfer kernel is builtin-only and
stays untouched): Copy -> destination Initialized with unknown
identity; Move -> destination takes the source identity, source
MovedFrom, cleanup carrier transfer.

## 4. Diagnostics

FieldProjectionUnavailable (new, flow-owned) classifies as
SourceInvalid in program readiness. Root unavailability keeps the
existing UseAfterMove / UseOfUninitializedBinding authorities. A
local Move-field tail borrow cannot escape (existing
InvalidBorrowedResultEscape law — no Owned laundering).

## 5. Certificates (187 assertions, check-dualj-struct-v0-s2)

READ-SYNTAX-01..03 + negative forms; READ-COPY-01..03;
READ-MOVE-01..03; READ-NESTED-01..03 (record census: Outer==2,
Mid==3, Leaf==6 — no intermediate Copy); READ-AUTH-01..02 (borrowed
root Read legal; field place always moveOut==false); READ-CURRENT-01;
READ-WHOLECOPY-01; READ-WHOLEMOVE-01 (moved root rejects while its
historical aggregate stays registry-live; new root reads the same
graph); READ-S1-01 (field read feeds the generic construction RHS
lane); READ-TAIL-01 / RETURN-01 (Step-230 parity); READ-ESCAPE-01;
READ-EMPTY-01; READ-FIREWALL-01 (field names never enter lexical
declarations/named bindings); READ-FIREWALL-02 (compile-time: no
offset/layout authority); READ-FAIL-01..03 (unknown field,
non-nominal root, uninitialized root).

## 6. Files changed

- include/DualJ/Source/SourceSyntax.h (Dot token, FieldAccess kind)
- lib/DualJ/Source/SourceSyntax.cpp (lexer dot; parsePostfix)
- lib/DualJ/Source/SourceLexicalResolution.cpp (FieldAccess visits only
  the base expression)
- include/DualJ/Source/SourceFieldRead.h (resolveSourceFieldPath)
- include/DualJ/Source/SourceControlFlowAnalysis.h (flow diagnostic
  kind)
- lib/DualJ/Source/SourceControlFlowAnalysis.cpp (analyzeFieldAccess;
  nominal assignment transition)
- include/DualJ/Source/SourceResultProducer.h (result diagnostic kind)
- lib/DualJ/Source/SourceResultProducer.cpp (analyzeFieldAccess;
  ImplicitVariable local-root provenance)
- lib/DualJ/Source/SourceProgramReadiness.cpp (diagnostic disposition)
- unittests/DualJ/Source/StructV0ClosureS2Test.cpp (new, 187)
- unittests/CMakeLists.txt (check-dualj-struct-v0-s2)

## 7. S2-R1: canonical nominal abstract assignment transfer

The S2 nominal flow branch (a manual Copy/Move state machine inside
SourceControlFlowAnalysis) was removed. The canonical semantics-layer
kernel now has ONE parameterized core:

    transferDataflowAssignment(before, src, dst, TypeSemantics)

whose body is the pre-existing assignment state machine (well-formedness,
lookup, type equality, source-Initialized gate, Copy/Move transitions,
self-assignment law) — moved verbatim; only the builtin-only semantics
lookup was replaced by the supplied authoritative TypeSemantics. The
legacy overload `transferDataflowAssignment(before, src, dst)` is a thin
wrapper: intrinsicTypeSemantics -> the SAME core (nominal fails closed
exactly as before). The flow now routes `typeSemantics(type)` (context
for builtins + nominals, intrinsic fallback) into the core for EVERY
category through one code path, then attaches only its own lattice
concerns (ownership, moved-from causes, cleanup actions) around the
core result — identical to the builtin path. Authority split:
DataflowTransfer owns TRANSITION; TypeUniverse/type context owns TYPE
SEMANTICS; SourceControlFlowAnalysis owns ROUTING/EVIDENCE. No
aggregate graph, FieldId, or runtime topology participates in abstract
assignment.

Static audit: every production `transferDataflowAssignment` call site
routes through the core (flow assignment parameterized; flow
declaration initializer + MLIR adapter via the legacy wrapper). The
only remaining direct init/identity writes in the flow are: destination
fact creation for binding-less RHS, ownership/cause/cleanup
attachments, the S1 construction-clause field transition (construction
domain), and Step-236 post-caller-state application.

New certificates (S2 suite 187 -> 264):
S2-R1-NOMINAL-COPY-01 / NOMINAL-MOVE-01 (production flow result ==
canonical parameterized core result, structural equality over all core
facts); canonicalTransferStateParity (nominal Move algebra == builtin
Move algebra; legacy overload == parameterized core byte-identical;
uninitialized/MaybeInitialized/type-mismatch/missing-source reject for
BOTH; Copy destination identity unknown; Copy self-assignment law);
S2-R1-IMPLICIT-01..05 (implicit bindings are local owned roots; failed
implicit destinations grant no Read authority; caller-retained
parameters never become Local by similarity; the frozen rebind law
fails closed for retained Move-parameter rebinds — no sticky
provenance).

## 8. ImplicitVariable provenance

Assignment-introduced bindings derive SourceLocalRootProvenance (they
are locally owned by construction of the frozen implicit-binding law).
Parameter provenance now follows the CURRENT value authority:
current flow ownership Owned -> local root (rebound to a locally-owned
value); otherwise the frozen caller-retained declaration/contract
semantics apply unchanged. Provenance is never sticky across a rebind.
Today's concrete rebind boundary stays fail-closed (the canonical
overwrite kernel rejects obligation-less caller-retained destinations),
so the Owned branch is exercised only where the frozen kernels
authorize a rebind (e.g. Consume-parameter rebinds); the law is stated
forward, the boundary is certified.
