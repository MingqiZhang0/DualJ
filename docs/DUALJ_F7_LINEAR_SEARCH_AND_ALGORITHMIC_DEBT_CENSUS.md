# DualJ linear-search and algorithmic-debt census (DualJ 0.0.2)

Status: F7 AUDIT — LINEAR SEARCH DEBT MAP. This is the repository-wide,
first-party census of DualJ-owned linear-search and related algorithmic
scalability debt. It complements the F7-2 fine-grained hotspot attribution
(`DUALJ_F7_FINE_GRAINED_HOTSPOT_ATTRIBUTION.md`) and does NOT reopen it.

NO PERFORMANCE OPTIMIZATION HAS BEEN IMPLEMENTED. F7-3 has NOT started.

## 1. Audit scope and completeness boundary

Audited first-party source directories: `include/DualJ/` (88 files),
`lib/DualJ/` (31 files), `tools/` (3 files), `standalone-opt/`,
`standalone-translate/`, `standalone-plugin/` (1 file each) — 120 files,
approximately 47K lines. Excluded by policy: build trees, generated
files, vendored third-party code (LLVM/MLIR/FLINT/GMP/MPFR/STL are never
counted as DualJ algorithms; a DualJ call into a third-party API is only
recorded when the concrete DualJ container/operation is itself linear).

Completeness statement: all directly identifiable DualJ-owned
linear-search algorithms under the audited first-party source directories
were reviewed using static candidate discovery (the new read-only tool
`tools/dualj_linear_search_audit.py`), manual implementation inspection,
caller-path analysis, and targeted dynamic measurement where relevant
(F7-2 counter artifacts). This is a best-effort exhaustive audit, not a
mathematical completeness proof.

## 2. Methodology

1. Candidate discovery: 79 static candidates (13 std-algorithm uses,
   17 lookup-shaped definitions, 45 key-scan loops, 4 ById call sites)
   plus F7-2's already-known list.
2. Manual confirmation: every candidate's implementation was read; the
   concrete container type and complexity were established; helpers were
   followed recursively (Section 10 rule).
3. Check-path reachability was established by call-path inspection from
   `dualj check` (`checkDualJFile` -> `analyzeLoadedUnit` ->
   `analyzeDualJSourceProgramSemantics` and its sub-stages).
4. Dynamic measurement reuses the committed F7-2 counter set
   (`DUALJ_PERF_DETAIL=1`) and its recorded run artifacts (heat 8x8 /
   16x16 / 24x24 / Full-KG 6x4, Release exact-backend ON). No new
   production instrumentation was required, so this gate modifies ZERO
   production files.

## 3. Master census (confirmed linear searches)

| ID | Symbol | File | Collection | Container | Form | Local Complexity | Check Path | Phase | Invocation Context | Classification |
|----|--------|------|------------|-----------|------|------------------|------------|-------|--------------------|----------------|
| LS-001 | findScope | lib/DualJ/Source/SourceLexicalResolution.cpp:82 | lexical scopes | std::vector | hand loop | O(S) | YES | flow/result | per scope query | POTENTIALLY HOT (0 calls measured on F7-2 workloads; dormant) |
| LS-002 | findDeclaration | …:89 | lexical declarations | std::vector | hand loop | O(D) | YES | flow/result | per declaration query | BOUNDED/HARMLESS (avg 20 examined in Full-KG) |
| LS-003 | findDeclarationForBinding | …:96 | lexical declarations | std::vector | hand loop | O(D) | YES | result/flow | per binding-declaration query | POTENTIALLY HOT (Full-KG 4578 calls / 1.26M examined; time minor) |
| LS-004 | findCallable | …:119 | lexical callables | std::vector | hand loop | O(F) | YES | contract/result | per function boundary | BOUNDED/HARMLESS (F=11) |
| LS-005 | findMathematicalOccurrence | …:126 | math occurrences | std::vector | hand loop | O(P) | YES | presentation | per occurrence query | COLD (0 calls measured) |
| LS-006 | Analyzer::lexicalDeclarationAt | lib/DualJ/Source/SourceResultProducer.cpp:569 | lexical declarations | std::vector | hand loop | O(D) | YES | result production | per declarator/loop-binder node | POTENTIALLY HOT (Full-KG 860 calls / 194K examined) |
| LS-007 | analyzeFieldAccess inWorld scan | …:1606 | frame.values | std::vector | membership scan | O(V) | YES | result production | per field access | POTENTIALLY HOT volume (Full-KG 9.38M examined), time minor |
| LS-008 | analyzeFieldAccess childInWorld scan | …:1664 | frame.values | std::vector | membership scan | O(V) | YES | result production | per field-access segment | LATENT SCALABILITY RISK |
| LS-009 | findAggregateChild | … | frame.aggregateGraph | std::vector | membership scan | O(M) | YES | result production | per field-access segment | LATENT SCALABILITY RISK |
| LS-010 | ownsCleanup (analyzeCall lambda) | …:5482 | frame.cleanup | std::vector | hand loop | O(C) | YES | result production | per argument per call site | POTENTIALLY HOT volume, time minor |
| LS-011 | ResultProducerFlowAuthority::resolveInternal | …:145 | canonicalInternalCallables | std::vector | hand loop | O(F) | YES | result production | per internal call site | BOUNDED/HARMLESS |
| LS-012 | ResultProducerFlowAuthority::resolveExternal | …:157 | canonicalCallables + callables | std::vector | hand loop | O(E) | YES | result production | per external call site | BOUNDED/HARMLESS |
| LS-013 | findCallerBinding | lib/DualJ/Source/CallableInvocation.cpp:26 | callerState | std::vector | hand loop | O(S) | YES | result production | per argument in authority-continuity check | LATENT SCALABILITY RISK (S = all bindings for Consume-heavy programs) |
| LS-014 | findConstruction | lib/DualJ/Source/SourceNominalConstruction.cpp:79 | constructions | std::vector | hand loop | O(C) | YES | result production | per construction node AND per zero-arg call site | POTENTIALLY HOT (O(C²) total over a program) |
| LS-015 | TypeUniverse::isDeclared / canonicalInstance | include/DualJ/Semantics/TypeUniverse.h:87/107 | declarations_/instances_ | std::vector | hand loop | O(T) | YES | type formation | per nominal type reference | BOUNDED/HARMLESS (T = program nominal types) |
| LS-016 | SourceProgramTypeContext::findField | lib/DualJ/Source/SourceProgramTypeContext.cpp:401 | descriptors_ | std::vector | hand loop + ordinal | O(T) | YES | type formation/result | per field identity use | BOUNDED/HARMLESS |
| LS-017 | findQuantitySymbol | lib/DualJ/Source/QuantitySymbol.cpp:104 | quantity catalog | constexpr std::array (60) | hand loop | O(60) | YES | lexical/result | per quantity-name resolution | BOUNDED/HARMLESS (fixed table) |
| LS-018 | resolveSourceFieldPath segment scan | include/DualJ/Source/SourceFieldRead.h | descriptor fields | vector of struct fields | hand loop | O(fields) | YES | result production | per field-access segment | BOUNDED/HARMLESS (≤ struct fields) |
| LS-019 | ReferencePreparedStruct::findField | include/DualJ/Runtime/ReferenceProgramPreparation.h:398 | prepared fields | std::vector | hand loop | O(fields) | NO | preparation/runtime | per prepared field lookup | BOUNDED/HARMLESS; NOT ON CHECK PATH |
| LS-020 | ReferenceExecutionContext ledger scans | include/DualJ/Runtime/ReferenceExecutionContext.h:99 | entries_ | std::vector (active + ≤256 tombstones) | hand loop | O(ledger) | NO | runtime | per ledger query | BOUNDED/HARMLESS; NOT ON CHECK PATH |
| LS-021 | resolveProgramEntry | lib/DualJ/Source/SourceProgramReadiness.cpp:450 | program functions | std::vector | hand loop | O(F) | YES | readiness | once per entry selection | BOUNDED/HARMLESS |
| LS-022 | containsLifetimeDependency (+ contract well-formedness scans) | include/DualJ/Semantics/PublicContract.h:1031 | lifetime dependencies | std::vector | hand loop | O(D²) overall | YES | contract formation | per call site (contract well-formedness) | BOUNDED/HARMLESS (D ≤ parameter count) |

## 4. Repeated full scans and nested scans

| ID | Outer Traversal | Inner Search | Combined Complexity | Check Path | Evidence | Risk |
|----|-----------------|--------------|---------------------|------------|----------|------|
| RS-001 | deriveProvenance (per field access / assignment) | frame.values + aggregateGraph + provenance + cleanup scans | O(V+M+P+C) per derive | YES | F7-2: 3824 derives, early-return for local roots | LATENT |
| RS-002 | snapshotAbstractBindings (per function closeout) | flow.bindings × findDeclarationForBinding × frame.bindings | O(B·(D+B)) | YES | F7-2: Full-KG 22 calls / 141754 examined | LATENT |
| RS-003 | prepareFrame + importLexicalDiagnostics (per function) | whole-program declarations + diagnostics | O(F·(D+Diag)) | YES | F7-2: Full-KG 22 calls / 9702 examined | POTENTIALLY HOT (time minor) |
| RS-004 | cleanup transfer/staging kernels (+ isCleanupRegistryWellFormed) | cleanupRegistry full scan + O(C²) precondition | O(C²) per call | YES | per Move/staging (concrete lane) | LATENT |
| RS-005 | applyCanonicalAssignment retirement marking | retiredChildObligations × aggregateChildCleanup | O(9·C) per overwrite | YES | per aggregate overwrite | LATENT |
| RS-006 | classifyDataflowEnvironmentChange (fixed-point, per iteration) | dataflowEnvironmentsHaveSameDomain/Equivalent/Subsumes with O(B²) nested uniqueness + findDataflowBindingFact | O(B²) per iteration (O(1) arena-ID equality short-circuits first) | YES | flow = 40 ms for Full-KG today | LATENT SCALABILITY RISK |
| RS-007 | ContractFormer::seed / ownDeclaredContract | callables × declarations × contracts | O(F·D) once | YES | bounded | BOUNDED/HARMLESS |
| RS-008 | checkConformance / sameLifetimeDependencies | contract parameters × dependencies | O(n·m) | YES | bounded | BOUNDED/HARMLESS |

## 5. Dynamic scan volumes (F7-2 counter artifacts, Release ON, per check, both analysis runs)

| ID | Workload | Calls | Success | Elements Examined | Avg Examined | Max Length |
|----|----------|------:|--------:|------------------:|-------------:|-----------:|
| LS-002 | heat8 / heat16 / heat24 / Full-KG | 8 / 8 / 8 / 284 | 8 / 8 / 8 / 284 | 16 / 16 / 16 / 5796 | 2 / 2 / 2 / 20.4 | ~declarations |
| LS-003 | heat8 / heat16 / heat24 / Full-KG | 136 / 520 / 1160 / 4578 | 136 / 520 / 1160 / 4578 | 4962 / 68898 / 339298 / 1258368 | 36.5 / 132 / 292 / 275 | ~declarations |
| LS-004 | heat8 / heat16 / heat24 / Full-KG | 14 / 14 / 14 / 317 | 14 / 14 / 14 / 317 | 21 / 21 / 21 / 1702 | 1.5 / 1.5 / 1.5 / 5.4 | ~functions |
| LS-006 | heat8 / heat16 / heat24 / Full-KG | 266 / 1034 / 2314 / 860 | — | 18352 / 269872 / 1344432 / 194288 | 69 / 261 / 581 / 226 | ~declarations |
| LS-007 | heat8 / heat16 / heat24 / Full-KG | 0 / 0 / 0 / 3824 | — | 0 / 0 / 0 / 9379304 | — / — / — / 2453 | ~frame.values |
| RS-002 | heat8 / heat16 / heat24 / Full-KG | 4 / 4 / 4 / 22 | — | 4558 / 67342 / 335822 / 141754 | 1140 / 16836 / 83956 / 6443 | ~bindings×cleanup |
| RS-003 | heat8 / heat16 / heat24 / Full-KG | 4 / 4 / 4 / 22 | — | 540 / 2076 / 4636 / 9702 | 135 / 519 / 1159 / 441 | ~declarations |

Success/failure split: every measured lexical search on these four
workloads is successful (the queried key exists); failure paths are
expected to examine the full collection (classic linear-scan worst
case), so the avg-examined values above are success-side early-stop
numbers. LS-001/LS-005 had zero calls on all four workloads.

## 6. Bounded/harmless scans (by design)

LS-002, LS-004, LS-011, LS-012, LS-015, LS-016, LS-017, LS-018, LS-021,
LS-022, RS-007, RS-008: collections are semantically tiny (≤ struct
field count, ≤ function count, fixed catalogs, contract arity) or
invoked once per program. Small sequential scans can be optimal; none of
these is a proposed map-replacement target.

## 7. Negative evidence (investigated and found NOT linear)

| Helper | Data Structure | Complexity | Why It Is Not Linear Debt |
|--------|----------------|------------|---------------------------|
| findResolution (SourceLexicalResolution.cpp:104) | sorted index vector | O(log n) | std::lower_bound over resolutionLookupOrder_ |
| findFlowPoint (SourceControlFlowAnalysis.cpp:3434) | sorted index vector | O(log n) | std::upper_bound over flowPointLookupOrder_ |
| FlowStateArena::find / SourceFlowSchema::slot | arena slots | O(1) | ordinal-addressed slot lookup |
| SourceFlowEnvironment::find/contains | arena state | O(1) | state-ID/arena addressing |
| findNamedBindingById (SourceResultProducer.cpp:981) | side index vector | O(1) | bindingIndexByOrdinal direct addressing |
| bindingAssignedBefore (StructuredControlAssignmentSummary.cpp:81) | sorted vector | O(log n) | std::lower_bound |
| ContractFormer::indexOf (indexBySymbol_) | std::map | O(log F) | map lookup |
| findNominalType / declarationOf / projectType | std::map | O(log n) | declarationsByName_ / universe maps |
| IndexedValueRegistry::contains | sorted identities_ | O(log n) | std::binary_search |
| RuntimeValueStore values_ | std::map | O(log n) | map-based store |
| SourceFlowEnvironment::operator== | arena state IDs | O(1) | interned state identity |

## 8. Non-search algorithmic debt

### 8.1 Linear data movement

| ID | Operation | Lookup | Movement | Context | Classification |
|----|-----------|--------|----------|---------|----------------|
| LM-001 | IndexedValueRegistry::tryPushBack (SemanticState.h:122) | O(log n) lower_bound | O(V) middle insert (memmove) | per value mint | LATENT SCALABILITY RISK (ΣO(V) movement over many mints) |
| LM-002 | saveConcreteIterationState (SourceResultProducer.cpp:420) | — | O(state) full Frame copy | per structured-control statement (while/handle) | LATENT |

### 8.2 Full-scan and quadratic validation

| ID | Operation | Complexity | Called From | Classification |
|----|-----------|------------|-------------|----------------|
| QV-001 | isValueRegistryWellFormed | O(V²) | per aggregate call-result instantiation (prospective world) | P0 component (F7-2 PROVEN) |
| QV-002 | isAggregateRegistryWellFormed | O(M²) | same | P0 component |
| QV-003 | isAggregateRegistryTypeCoherent + isAggregateValueRegistryCoherent | O(V·M) | same | P0 component |
| QV-004 | isAggregateChildCleanupRegistryWellFormed | O(C²) | same | P0 component |
| QV-005 | isAggregateRegistryAuthoritativelyConsistent | O(M) + per-record schema allocations | per retire/move/copy/instantiate | P1 |
| QV-006 | isDataflowEnvironmentWellFormed | O(B²) | per join/compare in flow | P1 (latent; flow currently 40 ms) |
| QV-007 | isCleanupRegistryWellFormed | O(C²) | per cleanup transfer/staging kernel | P2 |
| QV-008 | CleanupDomainSemantics validations | O(S²)/O(B²)/O(D²) | per function cleanup-domain analysis | P3 |
| QV-009 | FunctionResultLifetimeProvenance validations | O(R²) | per function result analysis | P3 |
| QV-010 | instantiateAggregateResultValue prospective-world copy + six validations | O(V+M+C) copies + O(V²+M²+V·M+C²) per call | per aggregate-return call site | **P0 — the F7-2 PROVEN cubic pathology** |

## 9. Risk ranking

- **P0 — proven active pathology**: QV-010 (instantiateAggregateResultValue
  prospective-world quadratic validation repeated per aggregate-return
  call site; ~O(n³) total; ≈96-98% of Full-KG's ~19 s check, executed
  twice via contract formation and production result analysis). This
  remains the single dominant frontend pathology established by F7-2;
  this audit does not replace that conclusion.
- **P1 — high latent scalability risk**: QV-005, QV-006, RS-006,
  LM-001, LS-013.
- **P2 — moderate**: RS-001, RS-002, RS-004, RS-005, LM-002, LS-014,
  QV-007.
- **P3 — bounded/harmless**: LS-002/004/011/012/015-022, RS-007/008,
  QV-008/009 and all fixed-small scans.

## 10. Relation to F7-2

F7-2 PROVED that the current Full-KG primary pathology is the
aggregate-result prospective-world quadratic validation repeated per
call (`instantiateOwnedResult` ->
`instantiateAggregateResultValue` -> full registry copies ->
`isValueRegistryWellFormed` O(V²) + `isAggregateRegistryWellFormed`
O(M²) + O(V·M) consistency work), i.e. record QV-010. The many O(N)
searches catalogued here are real debt but were measured (F7-2) to be
time-minor for Full-KG; none of them replaces the F7-2 conclusion.
Linear search is NOT the main current Full-KG pathology.

## 11. Summary counts

- static candidates inspected: 79 + F7-2 known list
- confirmed linear-search algorithms: 22 (LS-001..LS-022)
- confirmed repeated full scans: 8 (RS-001..RS-008)
- confirmed nested linear scans: RS-002, RS-005, RS-006 (nested class)
- confirmed linear data-movement operations: 2 (LM-001, LM-002)
- confirmed quadratic-or-worse validations: 10 (QV-001..QV-010)
- linear searches reachable from dualj check: 21 of 22 (LS-019/020 not)
- linear searches in contract formation: LS-002/003/004 (via
  seed/ownDeclaredContract/prepareFrame), LS-022
- linear searches in result production: LS-003/006/007/008/009/010/
  011/012/013/014
- dynamically measured searches: 7 (LS-002/003/004/006/007, RS-002,
  RS-003)
- bounded/harmless searches: 12
- latent scalability risks: 10 entries (LS-008, LS-009, LS-013,
  RS-001, RS-004, RS-006, LM-001, LM-002, QV-005, QV-006)
- currently hot searches: none (the hot pathology is a quadratic
  validation, not a search)
- searches not on check path: 2 (LS-019, LS-020)

NO OPTIMIZATION IMPLEMENTED.
