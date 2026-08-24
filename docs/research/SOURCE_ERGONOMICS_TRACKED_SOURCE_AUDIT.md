# Source Ergonomics tracked-source audit

Date: 2026-08-24

The authoritative inventory is `git ls-files '*.duj'`: 129 paths. The
pre-migration oracle classified them as 55 runnable, 23 valid but not
executable, and 51 intentional-negative candidates. This ledger assigns every
tracked path to exactly one campaign disposition.

Pure indentation updates to intentional-negative files do not change their
disposition: their invalid token/semantic shape remains deliberate. There are
no generated tracked `.duj` files and no whole-file exemptions.

## Migrated (7)

- `examples/compton_scattering_experiment.duj`
- `examples/compton_spectroscopy_coupled_experiment.duj`
- `examples/result_pipeline_psi_struct.duj`
- `examples/spectroscopy_campaign.duj`
- `examples/triangle_area.duj`
- `unittests/DualJ/Source/Fixtures/control_flow_loop.duj`
- `unittests/DualJ/Source/Fixtures/quantity_variables.duj`

The five examples use canonical multiline parameters, calls, constructions,
and arithmetic. The two fixtures received four-space indentation only.

The two Compton examples retain 31 lines over the approximate 100-column
target. Every one is a String or interpolated String literal whose bytes
cannot be split by the current language without changing semantics. These are
line-level, not whole-file, style exemptions.

## Intentional negative (51)

- `examples/invalid.duj`
- `test/DualJ/Inputs/approx-approximate-input-rejected.duj`
- `test/DualJ/Inputs/approx-implicit-rejected.duj`
- `test/DualJ/Inputs/handle-keyword-binding-invalid.duj`
- `test/DualJ/Inputs/interpolation-fork-hole.duj`
- `test/DualJ/Inputs/numeric-classification-fork-error-role.duj`
- `test/DualJ/Inputs/numeric-classification-fork-ordinary-context.duj`
- `test/DualJ/Inputs/numeric-classification-fork-try.duj`
- `test/DualJ/Inputs/old-result-handler-invalid.duj`
- `test/DualJ/Inputs/print-not-printable.duj`
- `test/DualJ/Inputs/println-int-removed.duj`
- `test/DualJ/Inputs/singleton-handle-invalid.duj`
- `test/DualJ/Inputs/string_bad_utf8.duj`
- `test/DualJ/Inputs/string_concat.duj`
- `test/DualJ/Inputs/string_raw_newline.duj`
- `test/DualJ/Inputs/string_type_mismatch.duj`
- `test/DualJ/Inputs/string_unknown_escape.duj`
- `test/DualJ/Inputs/string_unterminated.duj`
- `test/DualJ/Inputs/syntax-primary-cascade.duj`
- `test/DualJ/Inputs/type_first_old_syntax.duj`
- `test/DualJ/Inputs/typed_while_scope_leak_invalid.duj`
- `test/DualJ/Inputs/while_malformed_double_semicolon.duj`
- `test/DualJ/Inputs/while_malformed_missing_condition.duj`
- `test/DualJ/Inputs/while_malformed_missing_initializer.duj`
- `test/DualJ/Inputs/while_strict_bool_invalid.duj`
- `unittests/DualJ/Source/Fixtures/bad_missing_else.duj`
- `unittests/DualJ/Source/Fixtures/bad_mixed.duj`
- `unittests/DualJ/Source/Fixtures/control_flow_abrupt.duj`
- `unittests/DualJ/Source/Fixtures/control_flow_branch.duj`
- `unittests/DualJ/Source/Fixtures/control_flow_move.duj`
- `unittests/DualJ/Source/Fixtures/control_flow_quantity.duj`
- `unittests/DualJ/Source/Fixtures/exact_mismatch.duj`
- `unittests/DualJ/Source/Fixtures/lexical_bindings.duj`
- `unittests/DualJ/Source/Fixtures/lexical_functions.duj`
- `unittests/DualJ/Source/Fixtures/lexical_unreachable.duj`
- `unittests/DualJ/Source/Fixtures/loop_unit.duj`
- `unittests/DualJ/Source/Fixtures/ownership.duj`
- `unittests/DualJ/Source/Fixtures/private_may_diverge.duj`
- `unittests/DualJ/Source/Fixtures/private_mutate.duj`
- `unittests/DualJ/Source/Fixtures/private_quantity_parameter.duj`
- `unittests/DualJ/Source/Fixtures/private_rebind.duj`
- `unittests/DualJ/Source/Fixtures/private_result_passthrough.duj`
- `unittests/DualJ/Source/Fixtures/program_broken_unreachable.duj`
- `unittests/DualJ/Source/Fixtures/program_capture_unavailable.duj`
- `unittests/DualJ/Source/Fixtures/program_external_call.duj`
- `unittests/DualJ/Source/Fixtures/program_external_unreachable.duj`
- `unittests/DualJ/Source/Fixtures/program_forward_ref.duj`
- `unittests/DualJ/Source/Fixtures/program_main_inferred.duj`
- `unittests/DualJ/Source/Fixtures/quantity_invalid.duj`
- `unittests/DualJ/Source/Fixtures/quantity_references.duj`
- `unittests/DualJ/Source/Fixtures/quantity_scopes.duj`

## Already canonical (71)

- `examples/arithmetic.duj`
- `examples/bool_function.duj`
- `examples/break_continue.duj`
- `examples/comments.duj`
- `examples/conditionals.duj`
- `examples/countdown.duj`
- `examples/early_return.duj`
- `examples/exact_vs_approximate.duj`
- `examples/factorial.duj`
- `examples/fibonacci.duj`
- `examples/first.duj`
- `examples/fractional.duj`
- `examples/functions.duj`
- `examples/gcd.duj`
- `examples/hello.duj`
- `examples/message.duj`
- `examples/multiplication_table_9x9.duj`
- `examples/numeric_classification_fork.duj`
- `examples/output.duj`
- `examples/power.duj`
- `examples/result_alternatives_order.duj`
- `examples/result_alternatives_simple.duj`
- `examples/result_alternatives_v0.duj`
- `examples/struct_rectangle.duj`
- `examples/sum_of_squares.duj`
- `examples/sum_to.duj`
- `examples/unreachable_unsupported.duj`
- `examples/unsupported.duj`
- `examples/variables.duj`
- `test/DualJ/Inputs/approx-exact.duj`
- `test/DualJ/Inputs/approx-int64.duj`
- `test/DualJ/Inputs/c1_discard_block_tail.duj`
- `test/DualJ/Inputs/cleanup-bearing-case-binder-field-read.duj`
- `test/DualJ/Inputs/exact-fork-branches.duj`
- `test/DualJ/Inputs/exact-sqrt-construction.duj`
- `test/DualJ/Inputs/handle-in-loop.duj`
- `test/DualJ/Inputs/handle-protocol-boundary.duj`
- `test/DualJ/Inputs/handle-result-identifier.duj`
- `test/DualJ/Inputs/interpolation-basic.duj`
- `test/DualJ/Inputs/interpolation-exact.duj`
- `test/DualJ/Inputs/interpolation-string-value.duj`
- `test/DualJ/Inputs/numeric-classification-fork-not-executable.duj`
- `test/DualJ/Inputs/print-exact.duj`
- `test/DualJ/Inputs/print-law-abcd.duj`
- `test/DualJ/Inputs/print-law-newline-a.duj`
- `test/DualJ/Inputs/print-values.duj`
- `test/DualJ/Inputs/println-law-newline-b.duj`
- `test/DualJ/Inputs/repair-a-result-case-binder.duj`
- `test/DualJ/Inputs/repair-b-branch-local-nominal-construction.duj`
- `test/DualJ/Inputs/repair-c-typed-destination-consuming-fresh-return.duj`
- `test/DualJ/Inputs/repair-d-loop-nominal-context.duj`
- `test/DualJ/Inputs/typed_while_arithmetic.duj`
- `test/DualJ/Inputs/typed_while_minimal.duj`
- `test/DualJ/Inputs/typed_while_nested.duj`
- `test/DualJ/Inputs/while-loop-local-nominal-field-read.duj`
- `test/DualJ/Inputs/while-loop-local-nominal-no-field-read.duj`
- `unittests/DualJ/Source/Fixtures/branch.duj`
- `unittests/DualJ/Source/Fixtures/discard_tail.duj`
- `unittests/DualJ/Source/Fixtures/explicit_scalar.duj`
- `unittests/DualJ/Source/Fixtures/nested_frames.duj`
- `unittests/DualJ/Source/Fixtures/private_nested_call.duj`
- `unittests/DualJ/Source/Fixtures/private_read.duj`
- `unittests/DualJ/Source/Fixtures/program_discard_unknown.duj`
- `unittests/DualJ/Source/Fixtures/program_explicit_solve.duj`
- `unittests/DualJ/Source/Fixtures/program_main_helpers.duj`
- `unittests/DualJ/Source/Fixtures/program_main_parameterized.duj`
- `unittests/DualJ/Source/Fixtures/program_main_scalar.duj`
- `unittests/DualJ/Source/Fixtures/program_main_unit.duj`
- `unittests/DualJ/Source/Fixtures/program_nested_main.duj`
- `unittests/DualJ/Source/Fixtures/program_valid_library.duj`
- `unittests/DualJ/Source/Fixtures/tail_scalar.duj`

## Mechanical style evidence

- tracked count: 129;
- disposition count: 7 migrated + 51 intentional negative + 71 already
  canonical = 129;
- tabs: 0;
- non-four-space leading indentation: 0;
- over-target non-String lines: 0;
- retained over-target String/interpolated-String lines: 31, all listed by the
  line-level exemption above;
- changed runnable-example output payloads: identical to the baseline after
  removing compiler path/timing lines.

The final corpus oracle and test/lit evidence are recorded by the campaign
closeout after S6.
