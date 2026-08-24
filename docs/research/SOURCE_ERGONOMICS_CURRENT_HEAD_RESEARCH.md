# DualJ source ergonomics: current-HEAD research and frozen decisions

Date: 2026-08-24

## Authority and method

This campaign starts from exactly
`2a9c29eafd1ac1c92cc197f76b3216963cd4e547` (`Report total run-command
time`) on `feat/source-ergonomics`, in the linked worktree
`/home/mingqi-zhang/dev/worktrees/DualJ-source-ergonomics`. At the recovery
audit the branch HEAD was
exactly that commit.  The worktree had two unstaged S1 files
(`lib/DualJ/Source/SourceSyntax.cpp` and
`unittests/DualJ/Source/SourceSyntaxTest.cpp`) and this untracked report; the
index was empty.  The two S1 files are now preserved, without endorsement, in
the named stash `recovered source-ergonomics S1 before S0 checkpoint` (stable
patch-id `25897aaef0b13909efa37acd9b3494dfba0a5395`).  The user's unrelated
dirty main workspace is not this worktree and is read-only campaign evidence.

The decisions below were made from the current scanner/parser, lexical and
flow/result producers, program preparation, Reference Executor, current DLR,
all tracked `.duj` files, focused real-source probes, relevant history, and
official language documentation.  Historical DLR-0 material is evidence, not
the current implementation specification.

Recovery found `/tmp/DualJ-source-ergonomics-artifacts`.  Every file in it was
read.  Its tracked-corpus JSON is structurally valid; all 129 recorded paths
exactly equal `git ls-files '*.duj'`, and every recorded source SHA-256 equals
the file at the authoritative commit.  The recovered probe inputs had no
saved outputs, and the recovered report lacked complete token and grammar
inventories, so those portions were regenerated instead of trusted.

Fresh recovery gates from the one Release build at
`/home/mingqi-zhang/dev/projects/DualJ/build-source-ergonomics-release`:

- 51/51 `check-dualj-*` targets passed;
- lit discovered 54 tests: 50 passed, 4 unsupported (single worker outside
  the filesystem sandbox because Python multiprocessing cannot create its
  local control socket inside that sandbox);
- 129 tracked `.duj` files: 55 runnable, 23 valid-but-NotExec, 51 negative;
  no crash or timeout in the complete recovered oracle, with all source
  hashes reverified during recovery;
- fresh D (five sequential Release runs): external wall 0.04, 0.04, 0.03,
  0.03, 0.03 s (median 0.03 s); median RSS 20,932 KiB; zero major faults;
  median reported execution time 95.120 us and median reported total run time
  35.540 ms.  All five executions were Normal and printed the same benchmark
  payload.

The recovered pre-crash D artifacts are also internally coherent: their five
Debug runs have median external wall 0.25 s, median RSS 21,644 KiB, zero major
faults, and median reported total run time 243.449 ms.  They are preserved as
historical evidence, but the Release measurements above are the fresh
recovery baseline.

The 288-path / 135-runnable / 153-negative figures belong to the available
post-F6 corpus, which also included accessible untracked sources and aliases.
They are a later compatibility gate, not a replacement for the authoritative
129-file tracked inventory.

## Current lexer token inventory

`SourceTokenKind` at the authoritative commit contains exactly the following
tokens, grouped here without adding aliases:

- control: `EndOfFile`, `Newline`, `Unknown`;
- names and numeric atoms: `Identifier`, `QuantitySymbolCandidate`,
  `MalformedBackslashRun`, `Integer`, `Float`;
- reserved words: `KwFunction`, `KwEnd`, `KwIf`, `KwElse`, `KwReturn`,
  `KwDiscard`, `KwHandle`, `KwCase`, `KwTry`, `KwFor`, `KwIn`, `KwWhile`,
  `KwBreak`, `KwContinue`, `KwTrue`, `KwFalse`, `KwStruct`;
- strings: `StringLiteral`, `InterpolatedStringStart`,
  `InterpolatedStringMiddle`, `InterpolatedStringEnd`;
- delimiters and separators: `LeftParen`, `RightParen`, `LeftBrace`,
  `RightBrace`, `LeftBracket`, `RightBracket`, `Underscore`, `Comma`, `Colon`,
  `Semicolon`, `Dot`;
- operators/punctuation: `Arrow`, `Equal`, `Plus`, `Minus`, `Star`, `Slash`,
  `LeftDivide`, `PlusEqual`, `MinusEqual`, `StarEqual`, `SlashEqual`,
  `PlusPlus`, `MinusMinus`, `Less`, `LessEqual`, `EqualEqual`, `BangEqual`,
  `Question`, `Bang`.

Scanner behavior is longest-match for the existing multi-character operators.
Space, tab, and CR are discarded.  Every LF becomes `Newline`; a `#` comment
is discarded up to but not including its LF.  A single backslash is
`LeftDivide`; exactly two followed by ASCII letters form a quantity-symbol
candidate.  Decimal numbers are currently only digits, optionally followed by
`.` and at least one digit.  There are no `Greater`, `GreaterEqual`, exponent,
numeric-separator, `KwElseIf`, `AndAnd`, `OrOr`, percent, or caret tokens.
`!` is nevertheless a real `Bang` token because result alternatives use it.

## Current parser grammar inventory

This is an inventory of the implemented recursive-descent grammar, not a
proposal.  Error recovery is omitted from the notation but is part of the
implementation.

```text
unit              := separators { statement boundary separators } EOF
separators        := { NEWLINE | ";" }
boundary          := NEWLINE | ";" | EOF | "end" | "else"

statement         := function-declaration | struct-declaration | if-statement
                   | return-statement | discard-statement | handle-statement
                   | for-statement | while-statement | "break" | "continue"
                   | typed-declaration | assignment | compound-assignment
                   | increment-statement | expression

function          := "function" identifier "(" [parameters] ")"
                     "->" result-contract boundary sequence "end"
parameters        := parameter { "," parameter }
parameter         := ["consuming"] type (identifier | quantity-variable)
result-contract   := result-alternative { "?" result-alternative }
result-alternative:= type ["!"]

struct            := "struct" identifier boundary
                     { type field { "," field } boundary } "end"
typed-declaration := type declarator { "," declarator }
declarator        := (identifier | quantity-variable) ["=" expression]
assignment        := assignable "=" expression
compound-assignment := binding ("+=" | "-=" | "*=" | "/=") expression
increment-statement := binding ("++" | "--")

if-statement      := "if" expression separators sequence
                     ["else" separators sequence] "end"
return-statement  := "return" [expression]
discard-statement := "discard" expression
                   | "discard" boundary sequence "end"
handle-statement  := "handle" call boundary
                     "case" result-alternative [identifier] boundary sequence
                     { "case" result-alternative [identifier] boundary sequence }
                     "end"
for-statement     := "for" binding "in" expression separators sequence "end"
while-statement   := "while" expression separators sequence "end"
                   | "while" initializer ";" expression separators sequence "end"

expression        := equality
equality          := comparison { ("==" | "!=") comparison }
comparison        := additive { ("<" | "<=") additive }
additive          := multiplicative { ("+" | "-") multiplicative }
multiplicative    := postfix { ("*" | "/" | "\\") postfix }
postfix           := primary { "." identifier }
primary           := integer | float | boolean | string | interpolated-string
                   | quantity-occurrence | "try" postfix-primary-call
                   | identifier ["(" call-or-construction-contents ")"]
                   | "(" ")" | "(" expression ")"
call-arguments    := call-argument { "," call-argument }
call-argument     := expression | "consuming" binding
construction      := identifier "(" field "=" expression
                     { "," field "=" expression } ")"
```

The parser also structurally reserves the exact intrinsic call spellings
`approx.float32(...)` and `approx.float64(...)`, and interpolated-string holes
reuse `expression`.  Parameter, call, construction, and grouping parentheses
currently accept no internal LF.  None of their comma lists accepts a trailing
comma.  There is no prefix-unary production.  Binary operators are
left-associative through precedence climbing with levels 1 equality, 2
comparison, 3 additive, and 4 multiplicative/left-divide.

## Current implementation discoveries

- The scanner emits every LF as `Newline`; comments end before the LF, so the
  newline remains.  The parser treats newline and semicolon as ordinary
  separators.  There is no indentation-sensitive continuation and no ASI.
- Parentheses have distinct grammar roles: function parameters, call
  arguments, nominal construction clauses, grouping/Unit, and tight quantity
  iteration suffixes.  Current code accepts no newline in any of them.  The
  quantity parser independently verifies byte-touching source spans around
  `_(`, the decimal label, and `)`.
- Current declarations are type-first and support ordered multi-declarators.
  `+= -= *= /=` and postfix `++ --` are statement-only forms.  Result
  alternatives use `?` and role suffix `!`; `try`, `handle`, and `case` are
  live current paths.  These post-DLR-0 surfaces are not assumptions.
- Calls and constructions evaluate arguments/initializer RHSs left-to-right.
  The current binary implementation visits the left child and then the right;
  this campaign does not independently broaden binary evaluation-order
  authority beyond the already-frozen authority of the existing comparison
  family. Binding identity and ownership/lifetime facts are attached
  downstream to syntax nodes and resolved spans; the parser must preserve
  node and child source order.
- Decimal integer and decimal-point tokens retain their exact source spelling
  in `SourceToken::text` and `SourceSyntaxNode::text`.  Runtime preparation,
  not the lexer, currently performs `stoll`/`stod`.  Exact-sqrt source
  recognition also consumes integer source spelling.  New literal spellings
  must preserve this architecture.
- The current development tool is 0.0.2, while `language-reference/` is an
  explicitly frozen 0.0.1 DLR and README records the 0.0.2 delta elsewhere.
  This campaign must publish the current 0.0.2 development grammar without
  silently rewriting the historical meaning of 0.0.1.

### Quantity-suffix newline and whitespace authority

A quantity occurrence starts as a `QuantitySymbolCandidate`.  If followed by
`_`, each adjacent source span must byte-touch: candidate to `_`, `_` to the
opening `{`, `[`, or `(`, opener to the one canonical decimal label, and label
to its matching closer.  Space, tab, CR, comment, or LF at any of those joins
is invalid.  Iteration syntax such as `\\alpha_(1)` therefore remains valid,
while `\\alpha _(1)`, `\\alpha_( 1 )`, and a multiline `\\alpha_(\n1\n)` are
invalid.  This is checked from retained spans in `quantityOccurrence()`; it is
not ordinary parenthesized expression grammar and must never inherit S1 soft
newlines.

### Result-alternative interaction with `!` and `?`

`?` separates function result alternatives, and a following `!` token on an
alternative's type marks that alternative as the Error role:
`Int64 ? String!`.  The scanner therefore already emits `Question` and `Bang`.
`resultAlternative()` is the only expression-adjacent parser path that accepts
`Bang`; there is no logical-not expression.  Empty alternatives, doubled `?`,
and a bare `!` after `?` are diagnosed as missing type references.  A fresh
probe of `function f() -> Int64 ? String!` passed, while a body expression
starting with `!` failed.  S1 and S2 must preserve this contract spelling, and
logical `!` remains deferred.

### Numeric literal spelling and decoding authority

The scanner owns token extent and retains the raw decimal spelling in
`SourceToken::text`; the parser copies it unchanged into integer/float syntax
nodes.  `ReferenceProgramPreparation.cpp` is the runtime decoding authority:
it calls `std::stoll(node.text)` for `IntegerLiteral` (inside a catch that
turns failure into an unsupported-runtime diagnostic) and directly calls
`std::stod(node.text)` for `FloatLiteral`.  That asymmetric Float64 failure
handling is a current implementation risk that S2 must close for newly
recognized exponent spellings.  `ExactSqrtIntrinsic.h` separately uses
`std::from_chars` on the integer child spelling to recognize exact-sqrt source.
Lexical resolution, control-flow analysis, and result production classify the
node but do not decode its digits. S2 must therefore preserve full spelling
and spans in the lexer, and normalize only the readability `_` characters at
every retained-spelling numeric consumer, including
ReferenceProgramPreparation and ExactSqrtIntrinsic/from_chars. The scanner
never becomes a floating-point evaluator.

## Current source-surface matrix

`Defined` below means current language semantics, not necessarily Reference
Engine capability.  “No token” means the scanner emits `Unknown` rather than
a dedicated token.

| Surface | Current lexer | Current parser | Semantic / executor status | Current documentation/tests | Risk | Frozen action |
|---|---|---|---|---|---:|---|
| physical newline | `Newline` for LF | separator | separates ordinary statements | DLR + broad fixtures | high | keep tokens; soften only in selected parser contexts |
| statement separator | newline or `;` | accepted in sequences | stable Unit/flow boundary | DLR + while-header adversarial tests | high | unchanged; semicolon is never a soft newline |
| ordinary parentheses | dedicated tokens | strict, no inner newline | call/group/list semantics live | syntax/runtime tests | high | parser-aware continuation only |
| parameter lists | tokens exist | comma list, no trailing comma/newline | type-first, `consuming`, ordered | parameter tests | high | soft LF + multiline trailing comma |
| call arguments | tokens exist | comma list, no trailing comma/newline | left-to-right, per-slot ownership intent | invocation/runtime tests | high | soft LF + multiline trailing comma |
| nominal construction clauses | ordinary parens/comma/equal | named clauses, no trailing comma/newline | RHS order and field identity live | Phase 5B tests | high | soft LF + multiline trailing comma |
| grouped expressions | ordinary parens | one expression, strict | transparent semantic grouping | syntax tests | medium | soft LF while parsing the grouped expression |
| result contracts | `?` and `!` tokens | outside parameter `)` | closed alternative set/role semantics live | result-alternative tests/DLR | high | no continuation change in this slice |
| quantity suffix parentheses | `_` + ordinary parens, spans retained | tight decimal suffix, touching enforced | syntax live; standalone iteration-value check/execution unavailable | 4,068 quantity assertions | critical | do not soften; newline/whitespace remains invalid |
| comments | scanner discards through physical-line end | following LF remains | no semantic node | DLR + fixtures | low | comments work inside legal continuation via soft LF |
| blank lines | repeated `Newline` | repeated separators | ordinary empty physical lines only | fixtures | low | repeated soft LF inside legal continuation |
| trailing commas | comma token | rejected at list closer | no semantics | negative behavior in probes | medium | allow only parameters, call args, construction clauses |
| `<`, `<=` | dedicated longest-match tokens | comparison precedence level 2 | same-type comparisons; capability type-dependent | DLR + semantic/runtime tests | low | unchanged |
| `>`, `>=` | no token | absent | absent | DLR says absent; probes reject | medium | add without operand swapping |
| `==`, `!=` | dedicated tokens | precedence level 1 | same-type comparisons; capability type-dependent | DLR + tests | low | unchanged |
| unary `-` | `Minus` (and longest-match `--`) | absent | absent; binary subtraction live | DLR says absent; probes reject | high | add true prefix unary node and runtime operation |
| scientific exponent | `e/E` becomes identifier tail | absent | absent | DLR says absent; probes reject | medium | decimal E notation, Float64, spelling retained |
| digit separators | number ends before `_` | absent | absent; `_` also identifier/quantity syntax | DLR says absent; probes reject | medium | conservative between-digits rule |
| `elseif` | currently ordinary identifier | no conditional clause | absent; can cascade as a bad declaration | DLR says nested `else`/`if`; probe rejects | high | keyword spelling projected to exact nested-If AST |
| `else-if` | `KwElse Minus KwIf` | invalid | absent | not defined | low | remain invalid |
| `&&`, `||` | constituent characters unknown | absent | would require short-circuit flow | deferred-syntax page | high | audit only; defer |
| unary `!` | `Bang` exists | only result-alternative role suffix | logical-not absent | DLR/result tests | high | defer; preserve result syntax |
| `%`, `^` | unknown | absent | no arithmetic authority | deferred-syntax page | high | defer |
| chained comparisons | tokens parse left-associatively today | nested binary AST | rejected by operand-type authority in ordinary numeric cases | precedence docs | high | retain rejection; add no chain semantics |
| expression continuation | newline always stops expression | absent | absent | probes | high | only inside approved ordinary parentheses |
| declaration continuation | newline stops declaration | absent | absent | multi-declarator tests | high | no arbitrary continuation; signatures only via their parens |

## Live positive/negative probe matrix before implementation

All rows below were rerun with the fresh Release compiler built from the
authoritative production sources.  Unless marked as a syntax-unit result,
exit 0 means `dualj check` accepted the source and exit 4 means it emitted
source diagnostics.

| Probe | Exit | Observed current behavior |
|---|---:|---|
| ordinary single-line calls/parameters/groups/constructions | 0 in existing unit/corpus fixtures | established positive control |
| multiline call | 4 | LF is parsed as an expression start; call closer is then missing |
| multiline parameter list | 4 | LF where a parameter type is required; header contract cascades |
| multiline grouped expression | 4 | LF where a grouped expression is required |
| multiline nominal construction | 4 | LF prevents named-clause lookahead and ordinary call parsing fails |
| comment inside intended continuation | 4 | comment disappears but its LF remains and terminates/fails the expression |
| blank line inside intended continuation | 4 | repeated LF tokens remain equally strict |
| trailing parameter comma | 4 | closer is treated as the start of another parameter |
| trailing call comma | 4 | closer is treated as the start of another expression |
| trailing construction comma | 4 | closer is treated as another named initializer |
| `foo` LF `(` | 4 | remains two statement starts; it does not become a call |
| `>` and `>=` | 4 | `>` is `Unknown`; `>=` starts with the same unknown character |
| `-1`, `-1.0`, `-x`, `-(x+y)` | 4 | `Minus` cannot start a primary expression |
| `1e5`, `1E5`, `1e+5`, `2.5e-4` | 4 | number ends before identifier `e`/`E`; neighboring tokens cascade |
| `1_000`, `1_000.25`, `1.0e-12` | 4 | number ends before `_`; exponent remains unrelated identifier/operator text |
| `elseif` | 4 | lexed as ordinary identifier and parsed as a bad declaration in the branch body |
| `&&`, `||` | 4 | both constituent characters are `Unknown` |
| unary `!` | 4 | `Bang` exists but cannot start an expression |
| `%` | 4 | `Unknown` character; no arithmetic production |
| `Int64 ? String!` result contract | 0 | `?` separator and `!` Error-role suffix are live and must be preserved |
| `\\alpha_(1)` | syntax parse PASS in quantity unit tests; CLI check 4 | canonical tight suffix parses; iteration-value flow/execution remains unavailable |
| `\\alpha _(1)` | 4 | illegal whitespace inside quantity occurrence |
| `\\alpha_( 1 )` | 4 | illegal whitespace before label and before closer |
| multiline `\\alpha_(\n1\n)` | 4 | missing/malformed tight suffix; never ordinary continuation |

Malformed exponent/separator neighbors currently cascade because attempted
spellings split into unrelated tokens.  The frozen S2 scanner design replaces
only those numeric attempts with one bounded malformed-numeric diagnostic.
No deferred operator is admitted as a side effect.

## Tracked `.duj` corpus baseline methodology

The authoritative inventory is `git ls-files '*.duj'`, sorted by Git, and has
129 entries.  The recovered `tracked_corpus_oracle.py` ran both
`dualj check <path>` (60-second timeout) and `dualj run <path>` (300-second
timeout) for every entry.  It recorded source bytes/lines/SHA-256, exit status,
timeout status, base64 stdout/stderr, raw hashes, timing-normalized hashes, and
diagnostic messages.  Classification was mechanical:

- check nonzero: `INTENTIONAL_NEGATIVE_CANDIDATE` (51);
- check zero and run zero: `RUNNABLE_POSITIVE` (55);
- check zero and run nonzero: `VALID_NOT_EXECUTABLE` (23).

Recovery independently compared the 129 JSON paths with current Git paths,
recomputed every source SHA-256, checked the class totals and all timeout/crash
fields, and reran one live sample from each class.  The live samples reproduced
the expected outcomes: `examples/arithmetic.duj` checked/ran successfully,
`tail_scalar.duj` checked but returned NotExec, and `bad_missing_else.duj`
returned source errors.  This validates the complete stored oracle without
pretending that untracked main-workspace examples belong to the tracked
baseline.

## Full unit and lit baseline

The fresh Release build executed these 51 project check targets successfully:

```text
check-dualj-approximation-execution
check-dualj-argument-freshness
check-dualj-callable-contract-formation
check-dualj-callable-invocation
check-dualj-exact-sqrt-source
check-dualj-execution-time-format
check-dualj-interpolated-string-syntax
check-dualj-interpolation-execution
check-dualj-lexical-resolution
check-dualj-loop-local-lifetime-execution
check-dualj-mlir-dataflow
check-dualj-mutation-sugar
check-dualj-numeric-classification-fork-v0
check-dualj-occupied-slot-guard
check-dualj-param-surface
check-dualj-phase3a-field-identity-projection
check-dualj-phase3b-place-authority
check-dualj-phase3c-field-read
check-dualj-phase4-aggregate-ownership
check-dualj-phase4a-aggregate-evidence
check-dualj-phase5a-construction-activation
check-dualj-phase5a-construction-authority
check-dualj-phase5b1-nominal-construction-frontend
check-dualj-phase5b1a-zero-clause-authority
check-dualj-phase5b2-publication
check-dualj-phase5b2-real-source-construction
check-dualj-print-execution
check-dualj-quantity-symbols
check-dualj-readiness-capability-provenance
check-dualj-readiness-premise-integrity
check-dualj-reference-execution
check-dualj-reference-presentation
check-dualj-result-alternatives-v0
check-dualj-semantics
check-dualj-source-control-flow
check-dualj-source-program-readiness
check-dualj-source-program-type-context
check-dualj-source-results
check-dualj-source-syntax
check-dualj-string-execution
check-dualj-string-literal-syntax
check-dualj-string-storage-lifetime
check-dualj-struct-v0-s1
check-dualj-struct-v0-s2
check-dualj-struct-v0-s3
check-dualj-struct-v0-s4
check-dualj-struct-v0-s5
check-dualj-structured-control-assignment-summary
check-dualj-tool-logger
check-dualj-type-universe
check-dualj-while-initializer-execution
```

`check-standalone` then discovered 54 lit tests and completed with 50 PASS,
4 UNSUPPORTED, 0 FAIL in 1.43 seconds.  Running lit inside the restricted
sandbox failed before test execution because Python multiprocessing could not
bind its local control socket; the identical single-worker command succeeded
outside that restriction.  This is an execution-environment limitation, not a
test failure.

## Comparative evidence (not DualJ authority)

- Python's current lexical reference distinguishes physical and logical
  lines, retains ordinary logical-line boundaries, and permits comments and
  blank physical lines under implicit delimiter continuation:
  <https://docs.python.org/3/reference/lexical_analysis.html#implicit-line-joining>.
- The Rust Style Guide uses block indentation, one item per line, trailing
  commas for newline-delimited lists, no break for `f()` or `()`, no space
  after unary operators, and leading binary operators on continuation lines:
  <https://doc.rust-lang.org/stable/style-guide/expressions.html>.
  The Rust Reference separately specifies prefix negation as an operator
  expression, and its token reference specifies number/exponent tokenization,
  separators, and reserved malformed-exponent forms:
  <https://doc.rust-lang.org/reference/expressions/operator-expr.html#negation-operators>
  and <https://doc.rust-lang.org/reference/tokens.html#number-literals>.
- Julia's current manuals provide decimal E notation, digit separators,
  unary numeric operators, the six basic comparison spellings, and
  end-delimited `if`/`elseif`/`else`:
  <https://docs.julialang.org/en/v1/manual/integers-and-floating-point-numbers/>,
  <https://docs.julialang.org/en/v1/manual/mathematical-operations/>, and
  <https://docs.julialang.org/en/v1/manual/control-flow/>.
- Kotlin's current conventions use four-space continuation indentation for
  long signatures and document trailing commas for declaration/call sites:
  <https://kotlinlang.org/docs/coding-conventions.html#trailing-commas>.

These references establish modern expectations and useful failure modes.
They do not authorize short-circuiting, promotion, chaining, or any other
DualJ semantics.  All seven official pages above were reopened and checked
during recovery on 2026-08-24; only their documented surface conventions are
used as comparison evidence.

## Frozen grammar and semantic decisions

Phase mapping is frozen as follows.  S1 is only parser-aware soft LF inside
the four approved ordinary-parenthesis roles plus the three specified trailing
comma sites.  S2 is only `>`/`>=`, true prefix numeric `-`, decimal E notation,
and conservative between-digit separators, with the semantic/runtime rules
below.  S3 is only the reserved `elseif` spelling projected to the existing
nested-If representation.  No S2 operator or S3 keyword is to be smuggled into
S1, and no deferred feature is needed to complete S1-S3.

### Newlines and delimited layout

Every physical LF remains a token.  A run of `Newline` tokens is ignored only
while the parser is already inside one of these recognized ordinary
parenthesized contexts:

1. a function parameter list;
2. a call argument list;
3. a nominal-construction initializer list;
4. a grouped expression.

This is a parser context, not global parenthesis depth in the scanner.
Semicolons are not ignored.  No newline outside such a context can extend an
expression or declaration.  Quantity suffix `_(` parentheses never enter the
ordinary-continuation context, and their current byte-touching whitespace rule
is unchanged.  Because comments are discarded before their LF and blank lines
are repeated LF tokens, both work naturally in the approved contexts.

### Trailing comma

One comma may precede the closing `)` of a function parameter list, call
argument list, or nonempty nominal-construction clause list.  It creates no
parameter, argument, or clause.  Unit and nullary calls remain `()` and `f()`.
No trailing-comma rule is added to result alternatives, typed declarators,
struct field lines, or any future container syntax.

### Comparisons

`>` and `>=` join `<` and `<=` at precedence level 2 and remain
left-associative under the existing parser architecture. Their valid operand
domain, engine availability, and evaluation-order authority exactly mirror
current `<`/`<=`; this campaign establishes no new general binary-order
guarantee. The AST retains children `[lhs, rhs]`, and neither analysis nor
execution may swap them. Float64 uses direct IEEE `>`/`>=` operations, not
swapping and not logical negation. Thus NaN stays unordered and signed zero
follows IEEE comparison. Chaining gains no special meaning.

### Unary numeric negation

The grammar is:

```text
unary-expression := "-" unary-expression | postfix-expression
multiplicative-expression := unary-expression
```

The AST has a dedicated unary node whose child is the source operand and whose
span includes the prefix. The operand is evaluated exactly once. Source
Ergonomics authorizes only the current ordinary arithmetic scalars `Int64` and
`Float64`; `Rational`, `Irrational`, `Float32`, `Bool`, `String`,
`VectorFloat64`, nominal values, and Unit are rejected. Rational/Irrational
unary semantics remain deferred to Gate D unless separately established by
prior frozen authority.

- Int64 uses the existing two's-complement wrapping authority, implemented
  without host signed-overflow UB.  Negating a computed Int64 minimum produces
  that same wrapped minimum.
- Float64 performs true IEEE sign negation, preserving the distinction between
  `+0.0` and `-0.0` and applying directly to infinities/NaNs if reached.
The raw positive digits in `-9223372036854775808` remain the child literal
spelling rather than becoming a signed token. Preparation recognizes that
exact magnitude only under the true unary node so execution can produce the
required UB-free wrapped Int64 minimum. Recursive unary grammar deliberately
accepts `- -x`. Longest-match tokenization keeps `--x` as the unsupported
`MinusMinus` prefix, while `i--` remains the existing postfix statement.

### Decimal scientific literals and separators

```text
digit-sequence := digit (digit | "_" digit)*
exponent       := ("e" | "E") ("+" | "-")? digit-sequence
integer        := digit-sequence
float          := digit-sequence "." digit-sequence exponent?
                | digit-sequence exponent
```

An exponent-bearing literal is `Float64`. The scanner retains the complete
source spelling and exact span. Every consumer that decodes retained numeric
spelling uses one shared normalized decode view with `_` removed, including
ReferenceProgramPreparation and ExactSqrtIntrinsic/from_chars; the lexer never
converts to host floating point. Lowercase `e` is canonical, uppercase `E`
remains valid.

Separators are legal only between two digits in the same integer, fractional,
or exponent component.  `1_000`, `0.000_001`, and `1.0e-1_000` are valid;
`1000_`, `1__000`, `1._0`, and `1e_5` receive one deterministic malformed
numeric-literal diagnostic.  `_1000` remains lexically an identifier because
leading underscore is existing identifier syntax; in a numeric value position
it remains rejected as an unresolved/non-numeric expression rather than being
reclassified and breaking identifier syntax.

### `elseif`

`elseif` becomes one reserved keyword.  The parser projects an `elseif`
clause into the exact existing representation of an `else` sequence containing
one nested `If`.  Only the surface terminator is shared; downstream analysis
sees the same condition order, branch scopes, result/tail behavior, joins,
ownership, cleanup, and abrupt flow as explicit nested source.  Multiple
clauses recurse through the same representation.  A final `else` remains
optional.  `else-if` remains invalid.

## Explicitly deferred after audit

`&&`, `||`, unary logical `!`, `%`, `^`, ternary syntax, comparison chaining,
indexing, slicing, methods, string interpolation extensions, default
arguments, named ordinary call arguments, modules, imports, generics,
lambdas, and continuation outside approved parentheses remain out of scope.
They require new flow, arithmetic, namespace, ownership, or grammar authority;
the existence of analogous features elsewhere is not authority to add them.
