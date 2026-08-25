# DualJ Numeric Usability N2 — Presentation, print/println, Interpolation, Approximation, Persistent Classification Binding, and Introspection: Research and Design Record

Status: RESEARCH RECORD + progressive implementation log. Each section is
marked USER-FROZEN DECISION / EXISTING FROZEN RULE / REPOSITORY FACT /
NEW PROPOSED DESIGN / IMPLEMENTED / DEFERRED / BLOCKED. Nothing here
rewrites N1.x history; N1.5.1 remains closed and its invariants are
preserved (immutable premises, immutable certificates, capability
satisfaction, validated host adapters, contract join, host exception
containment, OFF/ON firewall).

Mission spelling correction (USER DECISION): the earlier `double32` /
`approx.double32` spellings were a USER TYPO. DualJ uses `Float32` /
`approx.float32` / `approx.float64`, consistent with the existing
`Float64` family. `double32` must never appear in DualJ.

## 1. Named laws

- PRINT LAW (USER-FROZEN): `print(x)` writes Present(x) and appends
  NOTHING. No newline, no separator, no trailing space, no implicit
  flush beyond the existing output contract.
- PRINTLN LAW (USER-FROZEN): `println(x)` writes Present(x) then exactly
  ONE newline. The only semantic difference from print is that newline.
  println never inspects whether the text already ends in a newline.
- NEWLINE LAW (USER-FROZEN; matches REPOSITORY FACT): `\n` means LF
  U+000A (UTF-8 byte 0x0A) on every host; the lexer already decodes
  `\n` to LF (lib/DualJ/Source/SourceSyntax.cpp:179). No CRLF
  translation at the language level. Byte law: print("a\n") ==
  println("a") == bytes 61 0A; print("\na") == 0A 61;
  println("a\n") == 61 0A 0A; print("A");print("B");println("C");print("D")
  == "ABC\nD" with no final newline.
- PRESENTATION != APPROXIMATION LAW (USER-FROZEN): printing,
  interpolation, type(), istype() never approximate. Approximation
  happens only inside an explicit approx.* operation.
- EXACT PRESENTATION LAW (USER-FROZEN): exact Rational prints as
  canonical p/q (gcd-reduced, q > 0, q == 1 prints p; never 4/6, 2/-3,
  2/1, -0, never decimal). Exact Irrational prints as an exact DualJ
  form (pretty quadratic subset, else total exact fallback); never
  decimal, never FLINT debug output, never FLINT-owned stdout.
- INTERPOLATION LAW (USER-FROZEN + NEW): `$"..."` is a genuine
  String-producing expression, usable anywhere a String is legal.
  Holes evaluate left-to-right (EO-0); an abrupt hole prevents later
  holes; completed effects are not rolled back. Interpolation does not
  classify and does not eliminate forks: a statically unresolved
  Rational ? Irrational fork is invalid in a hole. `"a {b}"` stays
  literal; only `$"` interpolates. No format specifiers in this slice.
- EXPLICIT APPROXIMATION LAW (USER-FROZEN): approximation creates a NEW
  value; it never mutates the exact source's value, class, binding, or
  representation. `approx.float32(exact)` / `approx.float64(exact)` are
  explicit semantic operations.
- CLASSIFICATION-BINDING LAW (NEW, GATE D scope): `Rational ? Irrational a`
  is a dedicated persistent numeric classification binding, NOT a
  general union. DeclaredClassificationDomain = {Rational, Irrational}
  (canonical order, spelling-order independent). Current state is
  Unclarified OR Active(Rational, value) OR Active(Irrational, value).
  Assignment commits atomically: RHS fully evaluated and verified first;
  on failure the old state (including Unclarified) is unchanged.
  Transitions: U->Q, U->I, Q->Q, Q->I, I->Q, I->I; no ordinary
  transition back to U. Arbitrary `A ? B` declarations stay invalid.
- UNCLARIFIED LAW (NEW): Unclarified is a BINDING STATE, not a numeric
  value: not assignable, not returnable, not a third fork alternative,
  not printable as a value, not Optional/null. The fork's NORMAL
  alternatives remain exactly {Rational, Irrational}.
- TYPESTATE OBSERVATION LAW (NEW): type()/istype() observe
  authority-produced binding/place state. They never reclassify, never
  approximate, never mutate. `type()` on an Unclarified binding works
  precisely because it observes binding state, not a ValueInstance.
- ISTYPE TYPEPATTERN LAW (NEW): `a.istype("...")` requires a STRING
  LITERAL parsed at compile time into a TypePattern. Runtime String
  arguments are rejected in v0. Unknown/malformed patterns are
  compile-time diagnostics, never silent false.
- BACKEND FIREWALL LAW (EXISTING FROZEN RULE, restated): OFF/ON agree on
  parsing, validity, classification, print/println/interpolation
  grammar, TypePattern grammar, the Unclarified model, and
  type()/istype() source meaning. OFF may yield Valid + NotExecutable.
- HOST FIREWALL LAW (EXISTING FROZEN RULE, restated): no generic exact
  host ingress (no std::function<void(ExactAlgebraicValue)>, no qqbar_t
  exposure). Exact values are rendered by the DualJ-owned presentation
  authority to UTF-8 text, which crosses the ONE output sink.

## 2. Architecture map (REPOSITORY FACTS from the current tree)

Source layer:
- Scanner + recursive-descent parser (lib/DualJ/Source/SourceSyntax.cpp).
  String literals lexed by Scanner::scanString (:149-200); escapes are
  exactly `\n`->LF, `\t`->TAB, `\"`, `\\`; unknown escapes, raw
  newlines, bad UTF-8, unterminated all diagnosed. Tokens carry DECODED
  payloads; downstream never re-parses spelling.
- `$` is currently an UnknownCharacter — free for `$"`.
- Postfix grammar is field-only (FieldAccess; "no methods, no property
  dispatch" — SourceSyntax.h:249-253). `a.type()` today is a parse
  error.
- TypeExpr is a single identifier; `?`/`!` never enter TypeExpr
  (SourceSyntax.h:155-157) — `?` exists only in function result
  contracts (`-> A ? B`).
- Call resolution law (three lanes: control-flow, result-producer,
  preparation): user-declared function FIRST; then compiler-owned
  intrinsic classification (exact-sqrt precedent); then external
  authority. New intrinsics must follow this exact order.
- Diagnostics: five typed families; every new kind must be classified
  in the no-default classifySourceProgramDiagnostic switches.

Standard environment (CURRENT, post-Gate B.1):
- The standard host-callable set is EMPTY. The v0.0.1 callables
  println_int(Int64) (external identity 1) and println(String) (identity
  2) are REMOVED/retired; both identities are permanently reserved and
  never reused (RETIRED IDENTITY LAW). Output is the compiler-owned
  print/println intrinsic pair (Gate B). Neither retired spelling is a
  reserved keyword — user functions may shadow them.

Historical (v0.0.1, pre-Gate B):
- println_int(Int64) and println(String) were DISTINCT monomorphic
  canonical external declarations (ExternalCallableId 1 and 2) with
  fixed contracts; no overloading existed.

Runtime:
- RuntimeOutputSink (include/DualJ/Runtime/RuntimeOutputSink.h) is ONE
  byte-exact primitive since Gate B.1: writeUtf8(bytes) only. The
  historical line-oriented surface (writeInt64, writeUtf8Line) existed
  solely for the retired host callables and was removed in Gate B.1.
- Host call execution: only (Int64)->Unit and (String)->Unit adapters,
  mechanically validated at preparation; exceptions contained as
  EngineFault.
- String values: store-owned immutable payloads, Move semantics,
  cleanup ledger, per-evaluation minting of literals; no String
  operators exist (concatenation rejected today).
- Exact values: closed minting via ExactValueConstructionAuthority;
  payload access via store exactReal(); reclamation at temporary
  consumption / slot retirement / frame teardown.
- ExactAlgebraicValue: no presentation API today; toRationalInt64 is
  Int64-limited; the qqbar_t is confined to ExactAlgebraicValue.cpp.
- Slots: Empty/PresentOwned/PresentBorrowed; declaration into an
  occupied slot faults; while-loop locals discharge at back-edges;
  ResultCase-local loop re-entry debt (D3-D label) remains DEFERRED and
  untouched.

FLINT 3.6.0 backend facts (installed toolchain):
- Rational extraction: qqbar_get_fmpq (guard with qqbar_is_rational);
  fmpq is canonical (reduced, den > 0); decimal text via fmpz_get_str
  base 10 (arbitrary precision — no Int64 bottleneck).
- Pretty quadratic subset: qqbar_degree(x) <= 2 guard +
  qqbar_get_quadratic(a, b, c, q, x, factoring) with x = (a + b*sqrt(c))/q,
  q > 0, content-reduced. factoring=1 is the deterministic choice
  (minimal squarefree c); factoring=0/2 leave heuristic factorization.
- Total fallback: minimal polynomial is the unique primitive
  positive-leading-coeff Z[x] polynomial (QQBAR_COEFFS); no
  qqbar_root_index API — derive the selector as "index among real roots
  in increasing order" via qqbar_conjugates + qqbar_cmp_re +
  qqbar_equal. qqbar_get_fexpr_root_indexed exists but binds the
  contract to FLINT's fexpr format and root order; DualJ owns its own
  textual form instead.
- qqbar_print*/qqbar_get_str_nd are decimal approximations — FORBIDDEN
  for exact presentation by law.
- approx.* (future): no qqbar_get_d; path is qqbar_get_arb_re +
  arf_get_d with explicit rounding (ARF_RND_NEAR at sufficient
  precision).

## 3. Gate A — Unified Presentation Authority (NEW PROPOSED DESIGN)

One DualJ-owned renderer:

    runtime value / TypeState
        -> PresentationAuthority (lib/DualJ/Runtime/ReferencePresentation)
        -> deterministic UTF-8 text
        -> interpolation / print / println / RuntimeOutputSink

print, println, and $"..." holes render the same value identically;
only output termination differs. Presentation observes authorized state;
it never classifies, approximates, mints, or mutates.

Canonical presentations (NEW DECISIONS):
- String: its own bytes verbatim.
- Int64: decimal, `-` sign, no `+`.
- Bool: `true` / `false` (source spellings).
- Rational: canonical p/q (FLINT fmpq is already reduced with den > 0;
  DualJ text rule: den == 1 -> just p).
- Irrational: pretty subset when degree <= 2 — DualJ-owned rendering of
  the (a + b*sqrt(c))/q tuple: `-` sign once in front; b == 1 omits the
  coefficient; a == 0 omits the rational term; q == 1 omits the
  denominator; parentheses when needed; sqrt(c) with minimal squarefree
  c. Else total fallback `root(P, k)`: P the primitive minimal
  polynomial in a DualJ-owned sparse text form, k the 1-based index
  among the polynomial's real roots in increasing order. Exact, total,
  deterministic, locale-independent, provenance-independent.

TypeState presentation (Gate E/F design): `Int64`, `String`, `Bool`,
`Float32`, `Float64`, `Rational`, `Irrational`,
`Unclarified<Rational, Irrational>`.

## 4. Gate B — print/println (IMPLEMENTED)

- print/println are compiler-owned intrinsics (DualJ/Source/OutputIntrinsics.h),
  classified at the same three resolution points as exact sqrt
  (user function first, then intrinsic, then external). One argument in
  this slice; no variadic machinery; no general overload resolution.
  Shadowing law preserved: a user-declared print/println wins.
- RuntimeOutputSink gained ONE byte-oriented primitive:
  `writeUtf8(std::string_view)` (no appended newline, no formatting, no
  flush policy). print(x) = writeUtf8(Present(x)); println(x) =
  writeUtf8(Present(x)) + writeUtf8("\n").
- Migration (IMPLEMENTED): the println(String) external declaration is
  SUPERSEDED by the intrinsic println over the printable domain
  (byte-identical behavior for String programs: presentation of a String
  is its bytes, plus println's one LF — exactly the old writeUtf8Line
  bytes). External identity 2 is permanently retired, never reused.
- Gate B.1 (IMPLEMENTED): println_int(Int64) is REMOVED from the
  source-visible Standard Environment — no alias, no adapter, no
  deprecation path. println(Int64) is the canonical replacement (the
  same Presentation Authority path as every printable type). External
  identity 1 is permanently retired and reserved, never reused. The
  spelling is not a keyword: user-declared println_int shadows normally.
  The legacy sink methods writeInt64/writeUtf8Line existed solely for
  the two retired callables and were removed with them; RuntimeOutputSink
  is now exactly writeUtf8. println_int(42) fails source analysis as an
  unresolved callable (test/DualJ/Inputs/println-int-removed.duj).
- The executor renders through the ONE Presentation Authority
  (presentRuntimeValue) and hands TEXT ONLY to the sink: the host
  boundary never sees a runtime value, a classification, or a backend
  object. The program-output capability travels as a non-owning
  RuntimeOutputSink* installed at preparation; a program using
  print/println without it is Valid but NotExecutable
  (ExternalBindingUnavailable at preparation — capability honesty).
- Printable domain (v0, extended by the Approximation Gate): String,
  Int64, Bool, Float64, Float32; Rational/Irrational when the backend is
  ON (OFF: source Valid, execution NotExecutable — firewall). Structs,
  VectorFloat64, Unit, and everything else are rejected at SOURCE
  analysis (print/println argument type is not printable in v0).

## 5. Gate C — interpolated String (IMPLEMENTED)

- Lexer (IMPLEMENTED): `$"` opens an interpolated-string scan producing
  InterpolatedStringStart (marker) / InterpolatedStringMiddle (decoded
  literal segment before a hole) / InterpolatedStringEnd (final segment,
  closes the string). Holes are ordinary expression tokens scanned by
  the NORMAL scanner mode; hole braces are consumed structurally (a
  brace-depth stack closes a hole only at its own depth, so nested
  `$"..."` inside holes works). A lone `$` stays an unknown character.
- Parser (IMPLEMENTED): SourceSyntaxKind::InterpolatedString; children =
  hole expressions in source order; stringSegments = decoded literal
  segments (count = holes + 1). Holes parse through the ordinary
  expressionValue grammar — no mini-language.
- Escapes inside `$"..."`: the SAME decoder as ordinary strings (one
  shared scanStringEscape), PLUS `{{` -> `{` and `}}` -> `}` in literal
  segments. Ordinary strings are unaffected: "x = {x}" stays literal.
  Diagnostics (all SourceInvalid, classified in the no-default switch):
  LoneClosingBraceInInterpolation, UnterminatedInterpolatedString (also
  EOF inside a hole), EmptyInterpolationHole, plus the shared
  RawNewlineInStringLiteral / UnknownStringEscape /
  InvalidStringLiteralUtf8 inside segments.
- Analysis lanes (IMPLEMENTED): flow lane and producer lane analyze holes
  left-to-right, demand a single printable value (the ONE isPrintableV0
  domain shared with print/println), and reject unresolved forks with
  the existing UnresolvedResultAlternatives family — interpolation never
  eliminates a fork implicitly. Result type is ordinary String.
- Runtime (IMPLEMENTED): the executor assembles the COMPLETE String in
  memory (segments + presentRuntimeValue per hole, left-to-right),
  mints ONE fresh owned runtime String (same ledger establishment as a
  String literal), and only then can print/println observe it. Abrupt
  hole completion propagates immediately: later holes never execute, no
  String is minted, no partial text reaches the sink. Hole temporaries
  are discharged after presentation; named bindings are never consumed.
  Backend firewall: exact-typed holes are Valid source OFF and honestly
  NotExecutable (inherited from the hole's own preparation gate);
  String/Int64/Bool interpolation is identical OFF and ON.

## 6. Approximation gate (IMPLEMENTED)

- Spellings: Float32 (IEEE-754 binary32), Float64 (existing binary64).
  Float32 is a genuine scalar semantic type (BuiltinTypeKind::Float32,
  RuntimeScalarKind::Float32, Copy scalar); Float32 arithmetic and
  comparison are DEFERRED to the base-type expansion gate. No Float32
  literal syntax in this gate.
- approx.float32 / approx.float64: compiler-owned qualified intrinsics
  (include/DualJ/Source/ApproximationIntrinsics.h), parsed as ONE
  structurally-recognized dotted callee spelling (no namespaces, no
  member dispatch); classified at the same three points as the other
  intrinsics. Source domain: Int64, Rational, Irrational (the exact
  real numbers of the current taxonomy). approximate->approximate is
  REJECTED (deferred conversion gate). New value, source observed and
  never consumed/mutated/reclassified. No implicit exact -> float
  assignment: `Float64 d = 42` stays invalid.
- Rounding: round-to-nearest, ties-to-even, DIRECT — no double
  intermediate anywhere. Int64: DualJ-owned integer bit arithmetic
  (include/DualJ/Runtime/ApproximateScalar.h, backend-free). Exact
  values (backend ON): DualJ-owned arbitrary-precision integer
  arithmetic over the canonical fmpq (rationals, exact ties included)
  or over exact dyadic interval bounds refined until nearest-even
  rounding of both bounds agrees (irrationals; FLINT qqbar_get_arb_re +
  arb_get_interval_fmpz_2exp supply only the exact bounds). No host
  float arithmetic participates; results are assembled as raw bits and
  materialized with std::bit_cast.
- IEEE behavior: overflow -> +/-inf (the mantissa-carry path implements
  the exact overflow threshold, ties-to-even included); subnormals
  rounded explicitly at the fixed subnormal shift; underflow -> +0/-0
  (sign preserved); exact zero -> +0; NaN impossible (exact reals are
  finite).
- Float presentation (frozen): canonical shortest round-trip decimal via
  std::to_chars (locale-independent by the C++ standard; the relied-upon
  property is shortest round-trip in the SAME destination type). -0 ->
  "-0"; inf -> "inf"/"-inf"; NaN -> "nan" (one canonical spelling for
  all NaN payloads — presentation canonicalization, not bitwise
  identity). Float32/Float64 joined the ONE Presentation Authority
  domain; print/println/$"..." needed no float-specific changes. The
  Gate B/B.1-era "Float64 is not printable" negative tests were
  migrated to Unit-valued calls (a genuinely non-printable type).
- istype("Float32") is true for Float32 values; istype("Rational") is
  FALSE — semantic type identity, not mathematical membership.
  (istype itself is a later gate.)

## 7. Gate D — persistent classification binding (IMPLEMENTED)

Dedicated declaration `Rational ? Irrational a` (local bindings only,
exactly the two NORMAL numeric classifications, canonical
{Rational, Irrational} order). Runtime slot: Empty or one owned
ValueInstance; the active class is always derived from the authoritative
RuntimeValueStore type, with no independent Q/I tag. Assignment is atomic
(evaluate -> verify domain -> commit -> retire old). Loop re-entry must
reset to Empty/Unclarified. Gate D is frozen through D7; see
`DUALJ_NUMERIC_CLASSIFICATION_FORK_GATE_D_PERSISTENT_EXACT_CLASSIFICATION_BINDING.md`.

## 8. Gate G — type() / istype() and flow refinement (IMPLEMENTED)

Compiler-owned stable-binding typestate observation, not value dispatch.
`type()` yields immutable compiler-created `TypeInfo`, never a String;
`istype` takes dedicated static TypePattern syntax (`Rational`, `Irrational`,
`Unclarified`, `Unclarified<>`, or the exact canonical Unclarified domain).
Direct if/elseif/while guards refine a compact finite flow fact. Observation
does not read a payload, while narrowed ordinary reads project singleton Q/I
and Q|I continues through the existing result-alternative authority. See
`DUALJ_GATE_G_TYPESTATE_OBSERVATION_AND_FLOW_REFINEMENT.md`.

## 9. Current implementation status

Filled in progressively per gate. See the mission report for commands,
exit codes, and counts.

- Gate A substrate (IMPLEMENTed): `ExactAlgebraicValue::exactPresentation()`
  (include/DualJ/Runtime/ExactAlgebraicValue.h,
  lib/DualJ/Runtime/ExactAlgebraicValue.cpp) renders the canonical
  DualJ-owned exact text: Rational -> canonical p/q (fmpq reduced,
  den > 0, q == 1 prints p; arbitrary precision via fmpz_get_str, never
  Int64-routed); Irrational degree 2 -> pretty (a + b*sqrt(c))/q with
  minimal squarefree c (qqbar_get_quadratic factoring=1); Irrational
  degree > 2 -> root(P, k) with P the primitive minimal polynomial in
  DualJ-owned sparse text and k the 1-based index among real roots in
  increasing order (qqbar_conjugates + qqbar_cmp_re). Non-real input
  aborts (precondition of the real-only law). No decimal approximation,
  no FLINT debug/stdout output. Tests: DualJExactPresentationTests
  (unittests/DualJ/Runtime/ExactPresentationTest.cpp, target
  check-dualj-exact-presentation; backend-ON only) — canonical
  rationals, sign/denominator normalization, arbitrary precision beyond
  Int64 (2^63, 2^126, 3*2^63/7), sqrt(2)/-sqrt(2)/sqrt(6),
  sqrt(2)*sqrt(3) == sqrt(6) (provenance independence), sqrt(8) ==
  2*sqrt(2), sqrt(5)/2, (1 + sqrt(5))/2, root(x^4 - 10*x^2 + 1, 4)
  fallback, determinism, classification/value stability, no-decimal
  evidence. Defects found by these tests in the interrupted code and
  fixed: fmpq_set_si's unsigned denominator silently wrapped negative
  int64 denominators (rational(2,-3) -> 2/18446744073709551613);
  _qqbar_vec_clear already frees the vector (extra flint_free was a
  double free). Both builds green: backend-ON 51 unittest targets +
  48/48 lit, backend-OFF 47 unittest targets + 48/48 lit.
- Gate A authority (IMPLEMENTED): `presentRuntimeValue(store, value)`
  (include/DualJ/Runtime/ReferencePresentation.h,
  lib/DualJ/Runtime/ReferencePresentation.cpp) — the ONE DualJ-owned
  renderer. String -> verbatim bytes; Int64 -> decimal ('-', no '+');
  Bool -> true/false; Rational/Irrational -> exactPresentation()
  (backend-ON only; OFF fails closed). Float64/VectorFloat64/nominal
  aggregates/released tombstones/unknown identities -> std::nullopt,
  fail-closed, never a fallback spelling, never an approximation. The
  authority observes the store: no classification, no minting, no
  mutation, no release. Tests: DualJReferencePresentationTests
  (unittests/DualJ/Runtime/ReferencePresentationTest.cpp, target
  check-dualj-reference-presentation) run in BOTH builds — scalar/String
  canonical text, extremes (INT64_MIN/MAX), verbatim embedded escapes,
  fail-closed domain, store invariance (no mint/mutate/release),
  determinism; backend-ON additionally: 2/3, sqrt(2), sqrt(2)*sqrt(3)
  == sqrt(6), root(x^4 - 10*x^2 + 1, 4), classification/payload
  preservation.
- Gate B print/println (IMPLEMENTED): compiler-owned output intrinsics
  (include/DualJ/Source/OutputIntrinsics.h — ONE shared classification
  consumed by flow lane, producer lane, and preparation), prepared as
  ReferencePreparedExpression::Print, executed by
  ReferenceExecutionEngine::executePrint through presentRuntimeValue ->
  RuntimeOutputSink::writeUtf8 (new byte-exact primitive). The
  program-output capability is a non-owning sink installed at
  prepareReferenceProgram; absent capability or missing backend (exact
  arguments) fail closed as UnsupportedCallable -> NotExecutable, never
  reinterpreted. println(String) external declaration superseded
  (identity 2 retired). Gate B.1 (IMPLEMENTED): println_int(Int64)
  REMOVED from the Standard Environment (identity 1 retired/reserved);
  RuntimeOutputSink is now exactly writeUtf8; all active .duj
  tests/examples migrated from println_int(x) to println(x)
  (byte-identical); readiness capability tests now use a test-owned
  external callable (host_emit, identity 100); negative proof:
  println_int(42) fails source analysis (lit: println-int-removed.duj);
  shadowing proof: user-declared println_int remains legal. Tests:
  DualJPrintExecutionTests
  (unittests/DualJ/Runtime/PrintExecutionTest.cpp, target
  check-dualj-print-execution; BOTH builds) — every byte law pinned
  through an in-memory sink (print adds nothing, println adds one LF,
  embedded-newline equivalence, empty/newline-only payloads, sequential
  ABC\nD, non-consuming repeat print of Int64/String/Irrational,
  shadowing by user functions, source-level rejection of Float64/Unit/
  arity violations, capability-absent NotExecutable); backend-ON exact
  output (sqrt(2) -> "sqrt(2)", sqrt(4) -> "2", non-consuming fork
  re-use); backend-OFF exact program Valid + NotExecutable. lit:
  test/DualJ/cli-print-println-v0.mlir (both builds; od byte prefixes,
  newline-law equivalence, tool-status separation) and
  test/DualJ/cli-print-exact-v0.mlir (backend ON; exact byte output).
  Gate C will reuse the SAME presentRuntimeValue authority for $"..."
  holes; nothing in Gate B pre-decides interpolation.
- Gate C $"..." interpolation (IMPLEMENTED): structured lexer tokens
  (Start/Middle/End carrying decoded segments; hole braces consumed via
  a brace-depth stack), SourceSyntaxKind::InterpolatedString (children =
  holes, stringSegments = literals), lexical resolution visits holes in
  the enclosing scope, both analysis lanes demand printable single-value
  holes (fork firewall via UnresolvedResultAlternatives), preparation
  projects ReferencePreparedExpression::InterpolatedString, and the
  executor assembles the complete String through presentRuntimeValue
  before minting ONE ordinary runtime String. Tests:
  DualJInterpolatedStringSyntaxTests (syntax certificates, both builds)
  and DualJInterpolationExecutionTests (execution/lifetime/EO-0/abrupt/
  fork-firewall/exact, both builds); lit cli-interpolation-v0.mlir (both
  builds) + exact interpolation bytes in cli-print-exact-v0.mlir (ON).
- Approximation gate (IMPLEMENTED): Float32 semantic/runtime type;
  approx.float32/approx.float64 intrinsics with direct ties-to-even
  conversion (DualJ-owned integer bit arithmetic for Int64, DualJ-owned
  arbitrary-precision fmpq/interval arithmetic for exact values — never
  through host double, never through text); canonical shortest
  round-trip Float presentation in the ONE Presentation Authority;
  print/println/$"..." integration with zero float-specific output code.
  Tests: DualJApproximationBitsTests (backend ON; bit-pinned references,
  double-rounding witness, ties, subnormal/underflow/overflow, signed
  zero, 2000-case LCG corpus cross-checked against an independent MPFR
  oracle) and DualJApproximationExecutionTests (both builds; source
  domain negatives, no-implicit-conversion negatives, OFF firewall).
  lit: cli-approx-v0.mlir (both builds) + exact approximation bytes in
  cli-print-exact-v0.mlir (ON).
- Gate D persistent classification and Gate G typestate observation/flow
  refinement: IMPLEMENTED and frozen for the 0.0.2 development surface.
