# DualJ Struct Production Phase 2 — Root-Level Nominal Type Formation

Implementation record. Status: **PASS / PRODUCTION** (all completion
gates evaluated below).

This slice closes the chain:

```
source nominal declaration
  -> predeclared semantic identity
  -> resolved field schema
  -> validated finite by-value type graph
  -> derived TypeSemantics
```

No constructor, field access/Place, aggregate runtime, generic,
ABI/repr/FFI, or representation work is implemented.

## 1. Starting HEAD / branch

- Branch: `feat/duj-dialect-bootstrap`
- HEAD: `dd7b3b1741ac9b60a8a13ae65a73b052f0421ad0` ("harden provenance
  issuance exhaustion")
- Working tree at slice start: Phase 1 + Phase 1A changes (uncommitted),
  pre-existing untracked `docs/*.md` research files. Nothing was
  discarded or overwritten.

## 2. Baseline (recorded before any modification)

- `build-linux`: `ninja` no work; all 15 test binaries exit 0;
  DualJTypeUniverseTests 96 assertions PASS.
- lit (`ninja check-standalone`): 11 discovered, 10 passed,
  1 unsupported.
- `git diff --check`: PASS. `MvmTypeKind::Struct` grep: 0.

## 3. Existing source/parser architecture (audit summary)

- Real hand-rolled lexer + recursive-descent parser:
  `lexDualJSource` / `parseDualJSource` → `SourceParseResult{roots,
  diagnostics}`; `SourceSyntaxNode` is the single grab-bag node
  (`SourceSyntax.h`). Type references are bare spellings
  (`SourceTypeReferenceSyntax{spelling, span}`); the parser is
  deliberately spelling-only.
- Pipeline driver: `analyzeDualJSourceProgram` (parse → lexical →
  contract formation → result analysis), wrapped by
  `analyzeDualJSourceProgramSemantics` (adds unit status + call graph).
  No context object was threaded; `SourceSemanticAuthorities` is the
  existing non-owning bundle.
- No type-name namespace existed; type spellings bypassed lexical
  resolution; two duplicated closed string→builtin switches
  (`resolveType` in SourceControlFlowAnalysis.cpp, `resolveSemanticType`
  in SourceResultProducer.cpp) were the only "type environment".
- No production TypeUniverse owner existed (Phase 1A prerequisite).
- DUJ-0001/DUJ-0003 are frozen spec-document identifiers, not dialect
  or diagnostic codes; no standalone tracked text exists.

## 4. Production TypeUniverse owner chosen

New `dualj::source::SourceProgramTypeContext`
(`include/DualJ/Source/SourceProgramTypeContext.h`,
`lib/DualJ/Source/SourceProgramTypeContext.cpp`):

- Owns exactly one `TypeUniverse` (member, not pointer).
- Non-copyable, non-movable (static-asserted in tests): its universe
  authority can never be duplicated with divergent counters.
- Created exactly once per program analysis inside
  `analyzeDualJSourceProgram` (the production pipeline), formed from
  the parsed roots before any consuming stage, and shared read-only
  (`std::shared_ptr<const SourceProgramTypeContext>`) through
  `SourceProgramContractAnalysis::typeContext` so the analysis bundle
  keeps its frozen copyable-provenance behavior (a
  SourceProgramReadinessTest case copies the analysis artifact; the
  shared handle points at the SAME single universe object — the
  authority itself is never copied).
- No existing structure was a viable owner: `SourceProgram*Analysis`
  are passive result bundles, not authorities.

## 5. TypeUniverseId issuance/ownership model

The domain id is a **required explicit parameter** of the two public
pipeline entry points, positioned first (MLIR context-first
convention):

```cpp
analyzeDualJSourceProgram(TypeUniverseId typeDomain, source, ...);
analyzeDualJSourceProgramSemantics(TypeUniverseId typeDomain, source, ...);
```

- One analysis creates exactly one context for the caller-named domain:
  within the context lifetime, one TypeUniverseId corresponds to
  exactly one coherent TypeUniverse authority — structurally, not by
  discipline. This closes the Phase 1A residual for the production
  path.
- The host names the compilation domain explicitly; there is no
  process-global issuer, no atomic, no UUID, no content hash. All 37
  existing test call sites were updated to pass `TypeUniverseId{1}`
  explicitly (greppable); Phase 1A-style cross-domain fixtures use
  distinct literals.
- Static audit: zero `TypeUniverseId{...}` literal constructions in
  production `include/`+`lib/`; the only production `TypeUniverse`
  member is `SourceProgramTypeContext::universe_`.
- These ids remain internal compiler semantic identity — not ABI,
  cross-build, cross-process, serialized, or FFI identity.

## 6. Nominal namespace model

A separate **program type namespace** lives in the context
(`declarationsByName_`), disjoint from the lexical value/callable
namespace (`SourceLexicalResolution` is untouched except an explicit
no-op case). Consequence, pinned by test: a value binding named `State`
and a nominal type named `State` coexist legally (roadmap's separate
Type Namespace). No accidental behavior: struct declarations never
create lexical bindings.

## 7. Source declaration syntax implemented

Minimal frozen skeleton only:

```
struct Name
  field: TypeSpelling
  ...
end
```

- Lexer: `struct` keyword (`KwStruct`).
- Parser: `parseStruct` — name, then `name: Type` field lines until
  `end`; empty body legal. New `SourceSyntaxKind::StructDeclaration`
  and `SourceFieldDeclarationSyntax{name, nameSpan, type}` carried on
  the node's new `fields` member (declaration order; syntax-only).
- Nested (non-root) struct declarations parse for recovery but are
  diagnosed: `NestedStructDeclarationUnsupported` ("struct declarations
  are only supported at the root level"), classified SourceInvalid.
- Malformed forms reuse existing deterministic diagnostics
  (MissingEnd, ExpectedIdentifier, ExpectedTypeReference,
  UnexpectedToken). No packed/align/offset/repr/soa/gpu/stack/heap
  surface of any kind.

## 8. Predeclaration pass

Phase A of `formNominalTypes`: every root-level struct declaration (in
source order) gets `declareNominalType()` + `canonicalInstance()` and a
type-namespace registration BEFORE any field type is resolved.
Duplicate names: diagnostic `DuplicateNominalTypeName` ("duplicate
nominal type declaration 'State'"); the first registration wins and the
duplicate is never silently overwritten. When the parse carries
diagnostics, formation is skipped entirely — no nominal identity is
formed over a syntactically broken program.

## 9. Two-phase formation

Phase B runs strictly after Phase A completes: B1 field schema
resolution, B2 by-value dependency graph, B3 SCC cycle rejection, B4
dependency-ordered finalization. Formation state per descriptor:
`Predeclared` / `Finalized` / `Invalid`. Before `Finalized`, and
forever for `Invalid`, `typeSemantics` is unavailable — no guessed
semantics at any point.

## 10. Forward reference resolution

Field spellings resolve against (a) the builtin spelling table and
(b) the FULLY predeclared type namespace, so `struct A { b: B }` with
`B` declared later is legal (T06), and declaration reordering preserves
legality and derived semantics (T12). Parser order never decides
legality.

## 11. Field schema representation

`SourceNominalFieldSchema{name, nameSpan, SemanticType}` in declaration
order inside `SourceNominalTypeDescriptor{declaration, instance, name,
nameSpan, fields, state}`. No FieldId: the frozen roadmap attaches
field identity to Phase 3 Place work; the v0 schema works on
declaration order + names, so no field identity authority was
introduced (deferred, §30). No offset/index/alignment/address anywhere.

## 12. Dependency graph

Edge `i -> j` iff descriptor `i` has a field whose resolved type is the
canonical instance of `j` (i contains j by value). Builtin fields: no
edge. Edges to already-invalid declarations are excluded (their
dependents fail closed at finalization instead). v0 has no explicit
indirection type, so all nominal edges are by-value; the graph
representation documents the edge-kind extension seam for future
box/ref/pointer edges without identifying "nominal dependency" with
"illegal recursion" permanently.

## 13. SCC algorithm and rejection rule

Iterative Tarjan (explicit stacks; no recursion depth risk) over the
graph, visiting nodes and edges in declaration order — fully
deterministic. Rejection rule: SCC size > 1, or size 1 with a
self-edge, is a recursive by-value cycle → one deterministic diagnostic
per cyclic SCC with a concrete source-name cycle path ("recursive
by-value type cycle: A -> B -> A"), members marked Invalid. Direct
(T08), mutual (T09), and long cycles A->B->C->D->A (T10) are rejected;
the diamond DAG (T11) is accepted. The diagnostic speaks of the
semantic recursion problem, never of any backend.

## 14. Empty nominal behavior

`struct Empty end` is legal, derives Copy/no-cleanup (all-zero-fields
vacuous rule), and two empty nominal types stay distinct (T01). Empty
nominal != Unit: Unit remains the separate result-lane concept, not a
SemanticType.

## 15. Derived AssignmentMode

`Copy` iff every field is Copy (empty => Copy); any Move field =>
Move. Computed inside `TypeUniverse::finalizeNominalType` from the
resolved field semantic types only. No size/policy/device/layout rule
exists (T03, T04).

## 16. Derived requiresCleanup

`true` iff any field requires cleanup. Propagates through nesting
(T04, T05). No runtime child cleanup execution exists — this is the
semantic obligation fact only.

## 17. Nested nominal propagation

`finalizeNominalType` requires every nominal field to be already
finalized in the same universe, else it fails closed. Formation
finalizes in Kahn topological order (dependencies first, declaration
order tie-break — deterministic O(V+E)), so deep chains derive
correctly (T05: Move/cleanup outward through three levels; Copy chains
likewise). A by-value recursive component can never be finalized:
self-reference makes its own semantics permanently unavailable.

## 18. recordSemantics authority closure

The Phase 1/1A transitional arbitrary hook `recordSemantics` is
**deleted** (grep: 0 occurrences). The only way nominal TypeSemantics
come into existence is now `TypeUniverse::finalizeNominalType(instance,
fieldsInDeclarationOrder)`:

- one-shot: re-finalization returns nullopt and never rewrites
  committed semantics;
- fail-closed: unknown/foreign instance, or any unavailable field
  semantics, returns nullopt and records nothing;
- the derivation rule lives in the universe (semantic authority); the
  source layer supplies resolved field types in topological order.

Static audit: the only production caller of `finalizeNominalType` is
`SourceProgramTypeContext::formNominalTypes`. Phase 1A tests were
migrated to the typed path (re-finalization rejection replaces the old
monotone re-record checks). There is exactly one semantic authority —
no parallel derive/record pair.

## 19. Unified TypeSemantics query path

`SourceProgramTypeContext::typeSemantics(SemanticType)` delegates to
`TypeUniverse::typeSemantics`: builtin intrinsics + finalized nominal
descriptors through one query. The formation pipeline itself consumes
it (derivation), and it is exposed on the analysis result for all
downstream analyses.

Deliberate v0 boundary (audited, §52/§53 of the brief): value-position
type resolution (`resolveType` in control flow, `resolveSemanticType`
in result production) still resolves builtin spellings only, so no
nominal SemanticType can enter value flow yet (there are no
constructors); the ~20 existing `intrinsicTypeSemantics` sites
therefore cannot dead-end on nominals in v0 and were NOT mechanically
rewired to hold context pointers. When Phase 3+ admits nominal values,
those sites move to the context query — recorded as a deferred item
(§30). The two spelling switches were unified into one table:
`resolveBuiltinTypeSpelling` (SourceSyntax), now shared by control
flow, result production, and nominal formation — one spelling
authority instead of three copies.

## 20. Diagnostics

New `SourceNominalFormationDiagnosticKind`:
`DuplicateNominalTypeName`, `DuplicateFieldName`, `UnknownFieldType`,
`RecursiveByValueTypeCycle` — all with source spans and source-name
messages ("unknown type 'B' in nominal type 'A'", "duplicate field 'x'
in nominal type 'Position'", "recursive by-value type cycle: A -> B ->
A"). No SCC node numbers, no universe local ids, no MLIR/LLVM text.
Emission order is deterministic (source order; Tarjan in declaration
order). All kinds classify as `SourceInvalid` via a new
`classifySourceProgramDiagnostic` overload, and
`deriveCompilationUnitCheckStatus` absorbs the formation stream — an
invalid nominal program is `CompilationUnitCheckStatus::Invalid`
(pinned by the driver integration test).

## 21. Files changed

Semantics:
- `include/DualJ/Semantics/TypeUniverse.h` — `recordSemantics` deleted;
  `finalizeNominalType` added (the single nominal-semantics authority).

Source:
- `include/DualJ/Source/SourceSyntax.h` — `KwStruct`,
  `StructDeclaration`, `SourceFieldDeclarationSyntax`, node `fields`
  member, `NestedStructDeclarationUnsupported`,
  `resolveBuiltinTypeSpelling` declaration.
- `lib/DualJ/Source/SourceSyntax.cpp` — `struct` keyword, `parseStruct`
  with root-level enforcement, spelling table implementation.
- `include/DualJ/Source/SourceProgramTypeContext.h` — NEW. Context,
  descriptor, schema, diagnostics.
- `lib/DualJ/Source/SourceProgramTypeContext.cpp` — NEW. Two-phase
  formation, Tarjan SCC, Kahn finalization.
- `lib/DualJ/Source/SourceLexicalResolution.cpp` — explicit no-op case
  for `StructDeclaration` (type names never enter the value namespace).
- `lib/DualJ/Source/SourceControlFlowAnalysis.cpp` — `resolveType` via
  the shared spelling table; `StructDeclaration` handled as
  no-flow-authority in the body switch.
- `lib/DualJ/Source/SourceResultProducer.cpp` — `resolveSemanticType`
  via the shared spelling table; same switch case.
- `include/DualJ/Source/SourceCallableContractFormation.h` +
  `.cpp` — `typeContext` member on `SourceProgramContractAnalysis`;
  `typeDomain` first parameter; context creation + formation in the
  driver.
- `include/DualJ/Source/SourceProgramReadiness.h` + `.cpp` —
  `typeDomain` parameter pass-through; new classify overload; nominal
  stream in unit status; `NestedStructDeclarationUnsupported`
  classified.
- `lib/DualJ/Source/CMakeLists.txt` — new source file.

Tests:
- `unittests/DualJ/Semantics/TypeUniverseTest.cpp` — migrated to
  `finalizeNominalType`; new derivation/dependency-order/one-shot
  tests (96 -> 104 assertions).
- `unittests/DualJ/Source/SourceSyntaxTest.cpp` — struct parsing,
  malformed, nested-placement cases (12 -> 20 cases).
- `unittests/DualJ/Source/SourceProgramTypeContextTest.cpp` — NEW
  (118 assertions).
- `unittests/DualJ/Source/CallableContractFormationTest.cpp` (32) and
  `SourceProgramReadinessTest.cpp` (5) — explicit `TypeUniverseId{1}`
  first argument; no logic changes.
- `unittests/CMakeLists.txt` — new target
  `DualJSourceProgramTypeContextTests` + `check` hook.

## 22. Tests added

- 7 parser cases (valid shape, empty struct, missing end, missing name,
  missing colon, missing type, non-identifier field line, field
  initializer rejected, nested placement diagnosed + recovery shape).
- 21 formation/driver adversarial functions, 118 assertions (§23).

## 23. Adversarial test matrix

| Case | Result |
|---|---|
| T01 empty nominal legal; two empties distinct | PASS |
| T02 Position vs Velocity same schema, distinct identity | PASS |
| T03 all-Copy fields => Copy/no-cleanup | PASS |
| T04 VectorFloat64 field => Move/cleanup | PASS |
| T05 deep nesting propagation (both directions) | PASS |
| T06 forward reference legal | PASS |
| T07 unknown nominal field type error; no phantom | PASS |
| T08 direct recursion rejected ("A -> A") | PASS |
| T09 mutual recursion rejected ("A -> B -> A") | PASS |
| T10 long cycle rejected ("A -> B -> C -> D -> A") | PASS |
| T11 diamond DAG accepted | PASS |
| T12 declaration order independence | PASS |
| T13 duplicate nominal name error; first registration wins | PASS |
| T14 duplicate field name error; type invalid | PASS |
| T15 builtin frozen table via context | PASS |
| T16 nominal never equal to builtin | PASS |
| T17 same TypeSemantics never merges identity | PASS |
| T18 invalid formation grants no semantics, incl. dependents of invalid types; unaffected types still finalize | PASS |
| T19 cross-context identity safety + foreign rejection + replay determinism | PASS |
| T20 ownership static_asserts; firewall by API construction | PASS |
| extra: type/value namespace separation (`State` type + `State` value) | PASS |
| extra: driver integration — context created by pipeline; legal program Valid; recursive program Invalid unit status | PASS |

## 24. Builtin regression

All 15 pre-existing test binaries pass unchanged; the frozen builtin
table is asserted through the context (T15) and the universe
(TypeUniverseTest). No builtin behavior, diagnostic text, or fixture
changed.

## 25. Phase 1A identity regression

DualJTypeUniverseTests: 104 assertions PASS — cross-domain declaration/
instance collision inequality, foreign-domain rejection, same-domain
stability, StrongId family firewall, deterministic reconstruction,
domain-then-local ordering, value equality. Phase 1A guarantees intact
(G24); the only API delta is the recordSemantics -> finalizeNominalType
authority closure, with equivalent adversarial coverage.

## 26. Policy firewall audit

No `.policy` artifact exists or was touched. No policy/target/device/
layout/size/profitability parameter exists on `formNominalTypes`,
`finalizeNominalType`, `typeSemantics`, or any descriptor. Struct
nominal identity, field types, Copy/Move, and cleanup derive only from
`.duj` source through compiler semantic authority.

## 27. Representation firewall audit

`TypeDeclarationId` / `NominalTypeInstanceId` / `SemanticType` /
descriptor / schema carry no offset, size, alignment, MLIR TypeID,
LLVM StructType, layout hash, AoS/SoA, or address. Includes of the new
files: standard headers + SemanticTypes.h/TypeUniverse.h/SourceSyntax.h
only. Same-schema types stay distinct (T02); identity cannot structure-
merge. `TypeDeclarationIdentity != SemanticType != RepresentationPlan`
preserved.

## 28. MLIR firewall audit

`MLIRDataflowAdapter.cpp` untouched; it still maps IR kind strings to
`SemanticType::Builtin` only and cannot construct nominal identity. No
nominal MLIR lowering implemented (not needed by any source test).
DualJMLIRDataflowAdapterTests PASS; lit MLIR tests identical.

## 29. Contract Core untouched audit

No change to CanonicalCallableContract, contract projection, result
relations, lifetime provenance, staging, or invocation semantics. The
only ContractFormation deltas are the `typeContext` member, the
`typeDomain` parameter, and the formation call in the driver.
Nominal-typed parameters/results remain conservative-unavailable at
the callable boundary (they cannot resolve in value positions in v0).

## 30. Deferred items (explicitly not this slice)

- Nominal types in value/parameter/result positions (needs Phase 3
  Place work; then the `intrinsicTypeSemantics` value-flow sites move
  to the context query — §19).
- FieldId / field projection identity (Phase 3).
- Constructor syntax/runtime, aggregate ValueInstance, field
  MoveOut/partial Move, aggregate cleanup execution.
- Explicit indirection (box/ref/pointer) and the edge-kind extension of
  the dependency graph.
- Generics (the declaration/instance seam is preserved unused).
- Public/module/ABI stable identity encoding; serialization of any
  identity.
- `MvmTypeKind` alias removal (mechanical, future cleanup).

## 31. Full regression results

- `build-linux`: full default `ninja` clean (no warnings); all 16 test
  binaries exit 0 (15 pre-existing + DualJSourceProgramTypeContextTests,
  118 assertions). DualJTypeUniverseTests 104 PASS;
  DualJSourceSyntaxTests 20 cases PASS.
- `build` (second configured tree): full build clean; all 16 test
  binaries exit 0.

## 32. lit results

`ninja check-standalone`: 11 discovered, 10 passed, 1 unsupported —
identical to baseline.

## 33. git diff --check

PASS (no whitespace errors).

## 34. Working-tree status

HEAD `dd7b3b1`; Phase 1 + 1A + 2 uncommitted on
`feat/duj-dialect-bootstrap`. Phase 2 files: §21. Pre-existing
untracked `docs/*.md` research files untouched. No unrelated
modifications; no foreign files deleted or renamed.

## 35. Final gate evaluation

- G1 baseline recorded: §2. PASS
- G2 context owns exactly one coherent TypeUniverse: §4
  (non-copyable/movable member, static-asserted). PASS
- G3 no duplicate production authority per TypeUniverseId: §5 (one
  context per analysis; zero production literal domains). PASS
- G4 root-level nominal declarations parsed/represented: §7. PASS
- G5 all declarations predeclared before field resolution: §8–9. PASS
- G6 forward references work: T06. PASS
- G7 unknown nominal names fail deterministically: T07. PASS
- G8 duplicate nominal names fail: T13. PASS
- G9 duplicate field names fail: T14. PASS
- G10 direct recursion rejected: T08. PASS
- G11 mutual recursion rejected: T09. PASS
- G12 long cycle rejected: T10. PASS
- G13 acyclic diamond accepted: T11. PASS
- G14 empty nominal accepted: T01. PASS
- G15 same-schema declarations distinct: T02/T17. PASS
- G16 all-Copy => Copy: T03. PASS
- G17 any Move => Move: T04. PASS
- G18 cleanup propagates: T04/T05. PASS
- G19 nested nominal propagation: T05. PASS
- G20 unresolved/invalid never grants permission: T07/T14/T18. PASS
- G21 recordSemantics seam closed: §18 (deleted; single typed
  authority). PASS
- G22 production nominal TypeSemantics query path: §19
  (`SourceProgramTypeContext::typeSemantics`; value-flow rewiring
  deferred with the v0 boundary audited). PASS
- G23 builtin semantics unchanged: §24. PASS
- G24 Phase 1A identity tests pass: §25. PASS
- G25 declaration != SemanticType != representation: §27. PASS
- G26 no MvmTypeKind::Struct: grep 0. PASS
- G27 no policy/device/layout in identity/semantics: §26–27. PASS
- G28 no MLIR/LLVM nominal identity authority: §28. PASS
- G29 no constructor implementation: none. PASS
- G30 no FieldPlace/generalized Place: none. PASS
- G31 no aggregate runtime: none. PASS
- G32 no partial Move/field MoveOut: none. PASS
- G33 no generic syntax: none. PASS
- G34 no ABI/repr/FFI: none. PASS
- G35 no Step 240 code: none. PASS
- G36 all unit tests PASS: §31 (16/16). PASS
- G37 lit baseline preserved: §32. PASS
- G38 git diff --check PASS: §33. PASS

**DualJ Struct Production Phase 2: PASS / PRODUCTION.**
**Nominal Type Formation: CLOSED.**

Next mainline slice: Struct Production Phase 3 — Generalized Place,
field projection, field read. Not started here.
