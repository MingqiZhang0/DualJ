# Modern Source Adoption audit

Date: 2026-08-25

Branch: `feat/source-modernization`

Starting checkpoint: `80fe53367efd0183bd9343b194138348a17372cc`

This is the narrow source-adoption follow-up to the closed Source Ergonomics
campaign. It changes maintained source spelling only. It does not add parser,
semantic, runtime, numeric, ownership, or evaluation-order authority.

## Authoritative tracked corpus

The inventory remains `git ls-files '*.duj'`: 129 paths. The exhaustive path
ledger and pre-adoption classifications remain in
`SOURCE_ERGONOMICS_TRACKED_SOURCE_AUDIT.md`. This follow-up disposition is:

- modernized: 9;
- already modern/current: 69;
- intentionally negative and left byte-for-byte unchanged: 51.

The counts sum to 129. No tracked `.duj` file is generated.

### Modernized tracked files

- `examples/compton_scattering_experiment.duj`
- `examples/compton_spectroscopy_coupled_experiment.duj`
- `examples/countdown.duj`
- `examples/result_pipeline_psi_struct.duj`
- `examples/spectroscopy_campaign.duj`
- `examples/triangle_area.duj`
- `test/DualJ/Inputs/approx-int64.duj`
- `test/DualJ/Inputs/handle-protocol-boundary.duj`
- `test/DualJ/Inputs/print-values.duj`

These files contain 74 pure same-chain `else` plus nested-`if` links changed
to `elseif`, and 15 safe literal-threshold comparisons changed to put the
inspected simple value on the left. Every comparison rewrite has a literal on
one side and a binding or field read on the other; no calls, mutations,
ownership-sensitive expressions, or arbitrary expression pairs were reordered.

### Unary minus and numeric spelling

Nine literal-negation spellings were modernized: six negative Int64 table
constants, two fixed negative Float64 literals, and the `-7` print fixture.

Eleven nonliteral negations were modernized separately. Eight are Int64
`0 - value` forms covered by the existing wrapped Int64 arithmetic authority.
The three Float64 forms occur only where an explicit `value < 0.0` guard
excludes signed zero and NaN before negation. No general
`0.0 - expression` rewrite was performed.

Sixty long numeric-literal occurrences gained separators in the two Compton
examples and the Float32 boundary fixture. The raw spelling is clearer while
the normalized semantic value is unchanged. No new scientific-notation
spelling was introduced in the tracked corpus: its scale-oriented candidates
are already covered by focused positive tests, while the ordinary decimal
thresholds are clearer as decimals.

### Embedded source and generated-source producers

`unittests/DualJ/Runtime/PrintExecutionTest.cpp` is the one changed embedded
positive-source producer. Its old `println(0 - 7)` snippet now emits
`println(-7)` with the same expected output.

All tracked C++-assembled source generators and raw DualJ strings were scanned.
None emitted a pure old conditional chain or a reversed simple literal
threshold. The repository branch contains no tracked Python or shell generator
for the local heat-equation benchmark sources, so no generated tracked
`.duj` output was edited independently of a generator.

## Preserved source

The 51 intentional-negative paths listed by the exhaustive tracked-source
audit remain unchanged. In particular, old/rejected language spellings in
`type_first_old_syntax.duj`, `old-result-handler-invalid.duj`,
`println-int-removed.duj`, and the malformed numeric/source-syntax matrices
remain test evidence rather than adoption candidates. Positive coverage that
deliberately asserts accepted raw variants such as uppercase `E` also remains
unchanged.

The frozen 0.0.1 Language Reference under `language-reference/` is a
historical exemption. Historical research snapshots were not rewritten to
make their recorded past source surfaces appear current.

Potential comparison rewrites involving two nontrivial expressions were
preserved because reordering them would require new semantic authority.
Output String bytes such as the human-readable fixed-point label
`x 1000000` were also preserved: inserting separators inside those strings
would change program output, not source numeric spelling.

## Companion local-source scope

The intentionally dirty everyday workspace at
`/home/mingqi-zhang/dev/projects/DualJ` was audited separately after its
pre-edit Git inventory was saved outside the repository. Its three local
benchmark generators were updated before their 13 generated `.duj` outputs.
Local source changes remain unstaged and uncommitted there; unrelated dirty
files remain outside this pass.

## Validation

- all 9 modernized tracked `.duj` files pass both `dualj check` and `dualj run`;
- the embedded print-source producer passes its focused target (75 assertions);
- all 51 established Source Ergonomics check targets pass with serial builds;
- lit reports 50 PASS, 4 UNSUPPORTED, 54 total;
- the tracked-corpus oracle preserves the 55 runnable, 23 valid but
  non-executable, and 51 intentional-negative classifications;
- all 55 normalized runnable output payloads match the checkpoint baseline;
- no corpus invocation timed out or crashed; and
- `git diff --check` passes.

The companion local scope has 169 physical `.duj` files: 129 tracked, 30
nonignored untracked, and 10 ignored generated/build outputs. All 17 top-level
local examples pass `dualj check` before and after modernization. Regenerating
the 13 benchmark sources preserves their pre-existing 9-pass/4-fail check
classification; the four failures belong to the pre-existing reduction
generator that emits literal `\n` text. Seven representative runnable
programs have byte-identical normalized output payloads before and after the
source-only changes. Benchmark dimensions and workloads were not changed.
