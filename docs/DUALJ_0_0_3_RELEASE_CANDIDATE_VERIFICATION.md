# DualJ 0.0.3 — Release Candidate Verification

Date: 2026-09-01
Evidence classes: PROVEN (executed, output observed) / MEASURED /
INFERRED / NOT PROVEN.

## Candidate identity

- Candidate HEAD: `dbdb90d2140abbf83fd717219d9e92ffe4ac1d6e`
  ("0.0.3-RC: release closure — version 0.0.3 metadata, DLR conformance,
  correctness fixes"), on branch `feat/dualj-0.0.3`, directly on top of
  the accepted RM-R4 base `e5e3b5f5b409cdd233580ece09ca3bd835563aca`.
- This document is the only delta on top of the candidate HEAD (added as
  the immediately following commit); binaries below were built from the
  exact candidate tree.
- Release binary: `build-release-f73i1/bin/dualj` (Release,
  `DUALJ_EXACT_ALGEBRAIC_BACKEND=ON`)
  - SHA-256: `6f62b10a5064de6a2d1f6cd345bff4ebd933049fc0966d4eda8ed56ec60ed7c6`
  - BuildID[sha1]: `80fa19d9ad7a10b46dc91241654925888efc08e0`
- Clean-rebuild certificate (PROVEN): a from-scratch out-of-tree Release
  configure+build (`/tmp/dualj-build-rc-clean`, 42 compile units, 68
  ninja steps) produced a **bit-identical** `dualj` (same SHA-256).

## Version output (PROVEN)

```text
$ dualj --version
dualj 0.0.3
Internal development release. Features, behavior, and interfaces are subject to change.
2026.09.01  Mingqi Zhang
$ dualj --where
/home/mingqi-zhang/dev/projects/DualJ/build-release-f73i1/bin/dualj
```

Release date: **2026.09.01**. Version: **0.0.3**.

## C1 — version metadata audit (PASS)

- Single authoritative version source: `tools/dualj/dualj.cpp`
  (`kToolVersion`, `kReleaseMetadataLine`). No CMake/project-level
  version exists (`pyproject.toml` uses dynamic version, LLVM-template
  heritage; IRRELEVANT).
- TEST EXPECTATION updates: `test/DualJ/cli-help-version.mlir`,
  `test/DualJ/Inputs/cli_informational_contract.py`,
  `test/DualJ/cli-log.mlir` — all pass against the new output.
- RELEASE-FACING updates: `README.md` (8 current-release references;
  the historical `DUALJ_SOURCE_ERGONOMICS_0_0_2.md` link title kept);
  the entire DLR under `language-reference/` relabeled 0.0.3 (38 source
  pages, frontmatter `applies_to`, status labels, CLI version literals),
  `language-reference/README.md`, `READER_BUILD_MANIFEST.json`,
  `tools/build_content.py`, generated `assets/content.js` regenerated.
- Final census of remaining `0.0.2` / `2026.08.25`: `2026.08.25` = 0
  occurrences. Remaining `0.0.2` occurrences are all HISTORICAL
  (docs/ campaign documents, code/test provenance comments, example
  file comments — protected), plus one intentional preserved EO-0
  history sentence in `foundations/status-and-scope.md` ("introduced in
  0.0.1 and carried forward unchanged by 0.0.2 and 0.0.3") and its two
  generated copies in `assets/content.js`.
- `git diff --check`: clean.

## C2 — DLR conformance (PASS)

Full audit: `docs/DUALJ_0_0_3_DLR_IMPLEMENTATION_CONFORMANCE.md`.

- Claims audited: 351 across all 38 DLR pages (six area audits,
  evidence-grounded in source + tests + live probes).
- Implemented + verified: 343. Corrected overclaims: 2.
  Under-documented/stale corrections: 9. Internal contradiction
  alignments: 2 (Struct comparison set; operator matrix vs Float32/
  TypeInfo — resolved by implementation correction, not doc promotion).
- Release blockers found: 1 (parameter-rebinding RM-R2 retirement
  fault) — fixed and certified. Unresolved blockers: **0**.
- Deferred/Not-0.0.3 confirmed absent/rejected (PROVEN): Array, field
  mutation, field MoveOut, methods, general consume expressions, full
  generics, finalized layout/ABI, additional primitive scalar families,
  for-loop semantics, recursion, quantity element/iteration semantics,
  `A | B` unions, wildcard/guard/or-pattern cases, `Never`, throw/catch,
  async, FFI, modules, overloads, String operators, `\=`, prefix/chained
  `++`, old colon syntax.

## A/B. Builds and core suites (PROVEN)

Three configurations, all rebuilt from the candidate tree and fully
exercised (every `check-dualj-*` target built and run):

- `build-gate-g-on` (Debug, backend ON): **63/63 runnable targets PASS**
  — all 61 `check-dualj-*` suites (source/parser, semantics/type,
  readiness, ReferenceExecution, RuntimeValueRootAccounting,
  ResultAlternatives, LoopLocalLifetime, StringStorageLifetime,
  Struct v0 S1–S5, Phase3/4/5 families, while-initializer,
  presentation, print/interpolation, approximation, type observation,
  tool suites) + aggregate lit `check-standalone` + this list includes
  the exact-backend set below. The only failing targets are the four
  per-suite lit aliases (see "Known environmental limitations").
- `build-gate-g-off` (Debug, backend OFF): **57/57 runnable targets
  PASS** — the corresponding supported suite (the 6 backend-ON-only
  exact-execution targets are correctly absent from this build).
- `build-release-f73i1` (Release, backend ON): CLI/examples build;
  binary identity above; clean rebuild reproduced bit-identical.

## C. Exact backend ON (PROVEN)

`check-dualj-exact-algebraic-backend`, `check-dualj-exact-execution`,
`check-dualj-exact-class-domain-execution`,
`check-dualj-exact-presentation`, `check-dualj-exact-value-runtime`,
`check-dualj-exact-sqrt-source` — all PASS. Backend-gated lit lanes
(`cli-exact-sqrt-v0`, `cli-exact-class-domain-execution`,
`cli-exact-class-domain-fork`, `cli-print-exact-v0`,
`cli-type-observation`, `cli-numeric-classification-fork-v0`) PASS.

## D. Backend OFF (PROVEN)

Same programs remain Valid and become intentionally NotExecutable:
`dualj check examples/numeric_classification_fork.duj` → exit 0;
`dualj run` → exit 5 (`UnsupportedRuntimeType`). The three
`*-not-executable` lit lanes PASS under OFF (UNSUPPORTED under ON);
ordinary programs (fibonacci, gcd, …) run normally under OFF. The
backend changes execution capability only, never source semantics —
unsupported exact behavior remains intentional and is pinned by lit
gating both ways.

## E. CLI (PROVEN, live probes on the release binary)

- `--version` / `--where`: output above, exit 0.
- Bare invocation: welcome block, exit 0; unknown command → stderr
  `dualj: unknown command "…"`, exit 2; informational-with-args → exit 2.
- `create`: non-`.duj` target → exit 2; existing target → exit 11;
  success → exit 0.
- `check`/`run`: valid → 0; invalid → 4; valid-but-NotExec → 5; missing
  file → 3. (Exit-code table matches `dualj-cli.md` 0–11; 7/8 are
  embedder-only paths, NOT PROVEN through the stock CLI by design.)
- Log/etu contracts: pinned by lit `cli-log.mlir`, `cli-etu.mlir`,
  `cli-output-*.mlir` — PASS in both builds.

## F. Representative examples (PROVEN)

Bounded matrix, all `check` exit 0 + `run` exit 0 on the release binary
(backend ON): hello, first, arithmetic, variables, fibonacci,
break_continue, countdown, functions, function_composition,
bool_function, gcd (RB-1 regression case, prints `gcd(48, 18) = 6`),
exact_vs_approximate, exact_classification_domain,
numeric_classification_fork, exact_vs_newton_sqrt2, fractional,
struct_rectangle, result_pipeline_psi_struct, result_alternatives_v0,
result_alternatives_simple, result_alternatives_order,
print_vs_println, interpolation_showcase, output,
typestate_observation_and_narrowing, heat_equation_2d_scalar8x8,
wave_equation_1d_scalar32, lorenz_rk4, mandelbrot_ascii (29 total,
covering basics / loops / functions / exact arithmetic / Struct v0 /
result alternatives / presentation / typestate / scientific scalar
workloads). Negative lanes: `invalid.duj` check → 4; `unsupported.duj`
run → 5. Examples were only read/executed, never modified.

**26x8 was NOT rerun.** The frozen RM-R3 large-workload certificate
stands (`docs/DUALJ_RM_R3_26X8_RESOURCE_CONTROLLED_VALIDATION.md`,
MEASURED/PROVEN at RM-R3 commit `4fa8807`): full 26x8 Normal,
185,336,265 minted, retained high water 15,874, final retained 0,
~298 MiB RSS plateau (298,200 KiB max RSS, constant over the sampling
window), wall 135.8 s; scientifically reproducible (identical minted/
high-water across stages). The two candidate-tree runtime fixes (RB-1,
RB-2) do not alter the machinery that certificate measures beyond
correcting the borrowed-slot retirement path that the certificate's
invariant itself demands.

## G. DLR final consistency (PROVEN)

Post-correction re-checks on the candidate tree: reader regeneration +
`grammar_contract_qa.py` (contracts=5 failures=0) +
`reader_inline_qa.py` (pages=38 failures=0) + `dlr_conformance.py`
against the final release binary (50 duj blocks: 47 passed, 3 skipped
fragments, 0 failed; 4 executable run-passed). No new discrepancy
against the C2 matrix.

## H. Repository hygiene (PROVEN)

- `git diff --check`: clean at closure commit.
- No generated binaries/logs tracked; build trees are untracked.
- Protected WIP untouched: all pre-existing untracked entries
  (examples/ WIP dirs and files, `1`, `post_10x12_run1.rss`, two WIP
  docs) remain unmodified and unstaged; `git add -u` + explicit paths
  only. No force operations, no push, no tag.
- Feature creep: none — the only code changes are version metadata, the
  two release-blocking correctness fixes, and their regression tests.

## Known environmental limitations

- The four per-suite lit alias targets (`check-standalone-dualj`,
  `-capi`, `-python`, `-standalone`) fail with the pre-existing
  configuration error `'NoneType' object has no attribute
  'use_lit_shell'` when invoking lit.py directly against source test
  dirs. Classification: **ENVIRONMENTALLY UNAVAILABLE / pre-existing
  configuration failure** — present before this release closure and
  unrelated to it. The authoritative aggregate `check-standalone`
  ("Running the standalone regression tests") is green in both builds:
  ON 57 passed / 4 unsupported / 0 failed; OFF 54 passed / 7 unsupported
  / 0 failed (61 discovered; unsupported = complementary backend-gated
  lanes + `python/smoketest.py`). Not a fake green: the failing aliases
  never executed any test.
- `python/smoketest.py` lit test is UNSUPPORTED in this environment
  (both builds) — pre-existing.

## Known deferred 0.0.4+ features

Array; field mutation; field MoveOut; methods; general consume
expressions; full generics; finalized layout/ABI semantics; additional
primitive scalar families; for-loop/iteration semantics; recursion;
quantity element/iteration semantics; String operators; modules;
overloads. All confirmed absent/rejected in 0.0.3 and documented as such
in `appendices/reserved-and-deferred-syntax.md`.

## Release blockers

None unresolved. One found during C2 (parameter-rebinding retirement
fault) was fixed as a minimal correctness fix and certified in all three
build configurations.

## Final RC verdict

- Version metadata consistently 0.0.3 / 2026.09.01: PROVEN.
- DLR ↔ implementation: no unexplained contradiction: PROVEN (C2).
- Backend ON required tests pass: PROVEN. Backend OFF required tests
  pass: PROVEN. Exact backend certificates pass: PROVEN.
- CLI passes: PROVEN. Representative examples pass: PROVEN.
- Repository hygiene passes: PROVEN. Protected WIP untouched: PROVEN.
- No feature creep: PROVEN (diff reviewed: version metadata, DLR
  corrections, two correctness fixes + regression tests, release docs).

**0.0.3-RC = PASS. 0.0.3 = READY FOR RELEASE.**

No `v0.0.3` tag created; no push performed (per instructions, the tag
awaits explicit authorization).
