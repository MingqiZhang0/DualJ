# Source Ergonomics campaign closeout

Date: 2026-08-24

Branch: `feat/source-ergonomics`

Starting checkpoint: `9e7ff5a743d3f7461d23034f7641d3382821cd06`

This record closes the bounded Source Ergonomics campaign. It does not reopen
the frozen source-semantics decisions or the completed F1-F6 performance work.

## Implementation milestones

- `e67c2a7` — Support multiline parenthesized source layout
- `866d62b` — Add scientific numeric and comparison syntax
- `642c9e0` — Add elseif source spelling
- `4b7ffdb` — Migrate tracked source to canonical style

The final documentation-only commit containing this closeout follows those
implementation milestones.

## Implemented surface

S1 made physical newlines soft only while parsing ordinary calls, parameter
lists, grouping parentheses, and nominal construction. It supports blank lines,
comments, and multiline trailing commas without creating phantom entries.
Ordinary statement separation and the byte-tight quantity suffix `_(` remain
unchanged.

S1 also repaired two parser progress violations. Parameter recovery now exits
at an enclosing boundary, EOF, or a closing parenthesis and consumes a comma
when the comma belongs to the parameter list. Nominal-construction recovery
consumes its comma and soft-newline tokens, but exits at hard enclosing
boundaries instead of repeatedly appending diagnostics at the same token. Every
iteration therefore consumes input or terminates its production; EOF is never
handled by pretending to advance beyond EOF.

S2 added source/AST/runtime support for `>` and `>=` while preserving operand
order and inheriting the existing comparison-family evaluation authority. It
added a true prefix unary AST node and Int64/Float64 negation, including UB-free
Int64 wrapping and IEEE Float64 signed-zero, NaN, and infinity behavior. It did
not authorize Float32, Rational, or Irrational unary arithmetic.

S2 also added `e`/`E` scientific notation and digit separators. Raw token text
and spans remain authoritative. A shared normalized numeric decode path removes
valid separators for all retained-spelling consumers, including reference
program preparation and exact-sqrt recognition. Malformed exponents and
separator placements produce controlled source diagnostics rather than host
conversion exceptions.

S3 recognizes `elseif` and projects it onto the existing nested `else { If ...
}` representation. It introduces no independent control-flow semantics.

S4 records the 0.0.2 canonical surface style: four spaces, no tabs, an
approximate 100-column target, trailing commas for multiline lists, lowercase
scientific `e`, leading binary operators on continuation lines, and parentheses
around multiline arithmetic. No formatter command was introduced.

S5 accounts explicitly for all 129 tracked `.duj` files in
`SOURCE_ERGONOMICS_TRACKED_SOURCE_AUDIT.md`: 7 migrated, 51 intentional
negative, and 71 already canonical. There are no generated tracked files or
whole-file exemptions. Thirty-one over-target lines remain as line-level
exemptions because they are unsplittable String/interpolated-String literals.

## Authority corrections

`SOURCE_ERGONOMICS_CURRENT_HEAD_RESEARCH.md` now states the three narrow
corrections required by the frozen campaign authority:

- `>` and `>=` preserve source/AST order but do not create a new general binary
  operand-evaluation guarantee;
- unary minus is authorized here only for Int64 and Float64;
- every retained numeric-spelling consumer uses the normalized decode spelling,
  while raw spelling and span remain unchanged.

## Validation evidence

All validation used the existing Release build at
`/home/mingqi-zhang/dev/projects/DualJ/build-source-ergonomics-release`, with
`-j1` and temporary storage rooted at `/home/mingqi-zhang/dev/tmp`.

- the S1 syntax executable completed under `ulimit -v 2097152` with 113
  assertions and zero failures;
- all 51 established relevant `check-dualj-*` targets passed serially;
- lit discovered 54 tests: 50 passed and 4 were unsupported;
- the tracked-source oracle completed all 129 files with 55 runnable positives,
  23 valid-but-not-executable files, and 51 intentional-negative candidates;
- the oracle recorded zero timeouts and zero crashes;
- all 55 runnable output payloads matched the pre-migration baseline after
  removing source-path and timing presentation lines;
- every negative retained its classification and intended primary diagnostic.
  `string_raw_newline.duj` has one fewer secondary recovery cascade (the stale
  unresolved-identifier diagnostic), while retaining its string, delimiter,
  and statement-boundary diagnostics.

Detailed logs are retained outside the repository under
`/home/mingqi-zhang/dev/tmp/source-ergonomics-final-validation`,
`/home/mingqi-zhang/dev/tmp/source-ergonomics-final-corpus`, and
`/home/mingqi-zhang/dev/tmp/source-ergonomics-final-performance`.

## Performance sanity

The existing `D_full_stencil` 20x20/400-site workload ran five times with the
final Release compiler. All runs completed normally and preserved the baseline
payload (`sites = 400`, initial total heat `35.19999999999997`). Final wall time
was approximately 0.04 seconds in every run, versus a historical median of
approximately 0.25 seconds. Final median maximum RSS was 21,000 KiB, versus
21,644 KiB historically. This establishes that no major scaling regression was
reintroduced; it is not a new performance claim and does not start F7.

## Final boundary audit

- no deferred operator, expression, module, generic, lambda, indexing, slicing,
  method, default-argument, named-call-argument, or arbitrary-continuation
  feature was implemented;
- no temporary parser/test progress instrumentation remains;
- the original dirty development workspace was not reset, cleaned, or edited;
- no worktree or build tree was created under `/tmp`;
- no branch was pushed.

The remaining limitations are deliberate authority boundaries: soft newlines
are confined to the four approved parenthesized contexts, unary minus is
confined to Int64 and Float64, the approximate line target permits the recorded
unsplittable String lines, and formatting authority is documented without a
new formatter executable. Within those boundaries, the campaign is closed.
