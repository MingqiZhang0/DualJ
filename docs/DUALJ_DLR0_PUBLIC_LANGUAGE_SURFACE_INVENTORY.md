# DualJ DLR-0 — Public Language Surface Inventory

Applies to: **DualJ 0.0.1** (tool version string `0.0.1`; internal development release).

Status: **INTERNAL AUDIT ARTIFACT — evidence manifest for DLR-1, not the published
Language Reference.** DLR-1 will decide the final information architecture. This
document is NOT frozen by DLR-0.

Production code was not changed BY DLR-0. Nothing was committed. Nothing
was pushed. No DLR-1, editor, or .policy work was started.

**C-1 CLOSEOUT AMENDMENT (post-DLR-0):** the IMPLEMENTATION-RED finding C-1
(discard-block tail engine fault) was reproduced, root-caused, minimally
fixed, and certificate-closed in a dedicated round: production edits in
`include/DualJ/Runtime/ReferenceProgramPreparation.h`,
`lib/DualJ/Runtime/ReferenceProgramPreparation.cpp`,
`lib/DualJ/Runtime/ReferenceExecutor.cpp`; regression tests
`test/DualJ/Inputs/c1_discard_block_tail.duj` +
`test/DualJ/cli-c1-discard-block-tail.mlir` and CERT-M in
`unittests/DualJ/Runtime/ReferenceExecutionTest.cpp`. Frozen language
semantics, diagnostics classification, exit-code mapping, and the
Unit-staging guard are unchanged. See the C-1 row in §23 for root cause,
fix, and certificates.

---

## 1. Scope and Methodology

**Mission.** Exhaustive, evidence-backed inventory of the programmer-visible
surface of DualJ 0.0.1, answering: *what can a programmer actually write in a
.duj file, and what layer owns each item?* Classification into exactly one of:
A. Core Language, B. Standard Environment, C. Tool/CLI,
D. Implementation Detail (excluded), E. Deferred/Not 0.0.1.

**Method.**

1. Read the complete source surface: lexer/parser (`include/DualJ/Source/SourceSyntax.h`,
   `lib/DualJ/Source/SourceSyntax.cpp`), semantics (`SourceResultProducer.cpp`,
   `SourceControlFlowAnalysis.cpp`, `SourceCallableContractFormation.cpp`,
   `CallableInvocation.cpp`, `SourceLexicalResolution.cpp`, `SourceProgramTypeContext.cpp`,
   `SourceProgramReadiness.cpp`, `SemanticTypes.h`, `StandardHostCallables.cpp`,
   `ProductionSourceDiscardabilityAuthority.cpp`, `QuantitySymbol.cpp`).
2. Read the Reference Engine (`ReferenceExecutor.cpp`, `ReferenceProgramPreparation.cpp`,
   `ReferenceRuntimeValue.cpp`) and the tool (`tools/dualj/dualj.cpp`,
   `DualJToolDriver.cpp`, `LoadedSourceFile.cpp`, `AdaptiveExecutionTimeFormat.cpp`).
3. Read the authority docs (docs/research/ constitutions and amendments,
   docs/DUALJ_STEP240/241 implementation docs, PARAM_BOUNDARY_SURFACE,
   STRUCT_V0_AUTHORITY_AND_CLOSURE, blueprints, IMPLEMENTATION_POLICY).
4. Enumerated every example, lit test, and unit-test fixture.
5. **Live-probed the real binary** `build-linux/bin/dualj` with a disposable
   probe corpus (never written into the repository): ~150 single-purpose .duj
   programs covering every construct, run with `dualj check` (validity) and
   `dualj run` (Reference Engine capability), capturing exit codes 0/2/3/4/5/6/9
   and rendered diagnostics.

Evidence tags used throughout: **P** = lexer/parser source; **S** = semantic
source; **R** = Reference Engine source; **T** = tool source; **D** = authority
docs; **E** = empirical binary probe.

---

## 2. Authority Hierarchy

1. **Frozen semantic authority** — the Step-document chain in `docs/research/`
   and `docs/` with frozen/normative status: STEP_238_A program entry amendment
   (NORMATIVE, supersedes parts of STEP_238), STEP_238 readiness constitution,
   STEP_237 contract-formation constitution, STEP_236 callable-invocation /
   argument-effect constitution, STEP_236B pre-freeze contract schema, STEP_239
   runtime value model constitution, imported Step 223 (function return / tail /
   Unit / entry constitution — imported authority, not tracked in this repo),
   STEP_232/233/234/235 implementation docs, docs/DUALJ_STEP240/241,
   docs/DUALJ_PARAM_BOUNDARY_SURFACE_F_RESEARCH.md (+ IMPLEMENTATION),
   docs/DUALJ_STRUCT_V0_AUTHORITY_AND_CLOSURE.md and Phase docs.
   Note: STEP_236B states *"no explicit V0 freeze authority exists in the
   repository"* — freezing is per-step gate verdict, not a single language
   freeze document (D).
2. **Latest frozen production semantics/certificates** — the Step 240/241
   implementation docs + lit/unittest certificates.
3. **Implemented source surface** — the C++ sources above (read at HEAD, with
   uncommitted working-tree changes present in several files; audit reflects
   working tree + the built binary).
4. **Examples / tests** — evidence only, never language authority.
5. **Implementation notes** — comments, commit messages.
6. **This prompt** — lowest; may only flag, never redefine.

Conflicts encountered are reported in §23 with exact evidence; none silently
rewrote a language rule here.

---

## 3. Core Language Surface Manifest (master index)

Every public item has EXACTLY ONE primary category. Detailed entries follow
in §4–§15.
`Lang 0.0.1` vocabulary (one value per cell): **Defined** (source-valid) /
**Invalid** (rejected by the semantic authority) / **Not-0.0.1** (not part of
the 0.0.1 language — including grammar recognized/reserved but with
semantics unestablished; parser recognition alone is NOT language support).
`RefEngine 0.0.1` vocabulary (one value per cell): **Executable** (every
semantically valid use of the surface executes) / **NotExec** (semantically
valid, but the current Reference Engine cannot execute it — exit 5) /
**Mixed** (depends on type/variant — see the referenced table) / **N/A**
(not part of the current valid language, so execution does not apply) /
**—** (dimension not applicable to this primary category). Explanatory
notes live in the Surface text or the referenced section, never inside
status cells.

| ID | Surface | Category | Lang 0.0.1 | RefEngine 0.0.1 | Evidence |
|----|---------|----------|------------|-----------------|----------|
| L1 | Identifiers `[A-Za-z_][A-Za-z0-9_]*` (case-sensitive) | A | Defined | Executable | P |
| L2 | Keywords (14): function end if else return discard for in while break continue true false struct | A | Defined | — | P |
| L3 | Contextual `consuming` (parameter modifier / call marker) | A | Defined | Executable | P/S/E |
| L4 | Contextual type spelling `Unit` (type positions only) | A | Defined | Executable | S/E |
| L5 | Whitespace space/tab/CR; newline; `#` line comments; `;` separators | A | Defined | Executable | P/E |
| L6 | Integer literal (digits, leading zeros legal; within-Int64-range executable, out-of-range valid source but engine NotExec — §6) | A | Defined | Mixed | P/R/E |
| L7 | Float literal `digits.digits` (fraction required) | A | Defined | Executable | P/E |
| L8 | Bool literals `true` `false` | A | Defined | Executable | P/E |
| L9 | String literal `"..."` (escapes `\n \t \" \\`, single-line, strict UTF-8) | A | Defined | Executable | P/E |
| L10 | Unit literal `()` | A | Defined | Executable | P/E |
| L11a | Quantity VARIABLE occurrence `\\cmd` / `\\cmd_{d}` (41-command catalog; declaration/parameter/read) | A | Defined | Executable | P/S/E |
| L11b | Quantity ELEMENT reference `\\cmd_[d]` (grammar recognized; semantics unestablished — reserved keyword/suffix surface stays A via L2/§4.2) | E | Not-0.0.1 | N/A | P/S/E |
| L11c | Quantity ITERATION reference `\\cmd_(d)` (grammar recognized; semantics unestablished) | E | Not-0.0.1 | N/A | P/S/E |
| L12 | Binary operators `+ - * / == != < <=` (same-type operands only; per-type status in §7.3) | A | Defined | Mixed | P/S/R/E |
| L13 | `\` LeftDivide token (parses; no authorized semantics) | A | Invalid | N/A | P/S/E |
| L14 | `->` result annotation | A | Defined | Executable | P/E |
| L15 | Grouping `(e)` | A | Defined | Executable | P |
| L16 | Function declaration (TYPE-FIRST params `Type name`, optional `consuming` modifier, explicit required `-> T`; every parameter repeats its own TypeExpr — no grouped shorthand) | A | Defined | Executable | P/S/E |
| L17 | Function call `f(args)`, zero-arg form | A | Defined | Executable | P/E |
| L18 | Call-site marker `f(consuming name)` | A | Defined | Executable | P/S/E |
| L19 | Tail result (last expression of body is the result; Unit otherwise) | A | Defined | Executable | S/E |
| L20 | `return` / bare `return` | A | Defined | Executable | S/E |
| L21 | Variable declaration `T x` / `T x = e` (TYPE-FIRST; the pre-0.0.1 `x : T` spelling is REMOVED source) | A | Defined | Executable | S/E |
| L34 | Multi-declarator declaration `T a = e, b, c = f` (ONE TypeExpr; independent BindingIds; left-to-right; duplicate names in one statement Invalid) | A | Defined | Executable | P/S/R/E |
| L35 | Compound assignment `x += -= *= /= e` (existing initialized assignable binding only; never implicit-first-binding; Unit outward; inherits the frozen binary operator capability matrix — Int64 `/=`: language-valid, engine NotExec; `\=` does not exist) | A | Defined | Mixed | P/S/R/E |
| L36 | Postfix `i++` / `i--` (statement-only; Int64 binding ONLY — the unit step is the frozen Int64±1 authority; Unit outward; never a value expression) | A | Defined | Executable | P/S/R/E |
| L37 | Removed surface: `name : Type` in statement/parameter/field position; prefix `++i`/`--i`; chained `i++++`/`++i++` — all Invalid/absent; grouped parameter shorthand `f(Int64 a, b)` Invalid | A | Invalid / absent | N/A | P/S/E |
| L22 | Assignment `x = e` (first-binding / overwrite / reinit) | A | Defined | Executable | S/E |
| L23 | `if` / `else` / `end` | A | Defined | Executable | S/E |
| L24 | `while cond` and `while init; cond` | A | Defined | Executable | S/E |
| L25 | `for x in e` statement (grammar recognized/reserved — keywords for/in stay A via L2/§4.2; iteration semantics unestablished) | E | Not-0.0.1 | N/A | P/S/E |
| L26 | `break` / `continue` (inside an enclosing loop only) | A | Defined | Executable | S/E |
| L27 | `discard e` / `discard … end` block (subject to the discardability authority — invalid-value bodies fail check, exit 9; block form fixed by C-1 closeout) | A | Defined | Executable | S/R/E |
| L28 | Struct declaration `struct Name … end` (root level only) | A | Defined | Executable | P/S/E |
| L29 | Nominal construction `S(a=e, …)` (declaration order) / `S()` (zero-field only) | A | Defined | Executable | S/R/E |
| L30 | Field access `base.field`, chaining `a.b.c` (binding roots; Copy-field reads) | A | Defined | Executable | S/R/E |
| L31 | Copy / Move type semantics (per-type table) | A | Defined | Executable | S/E |
| L32 | Builtin type spellings Int64 Float64 Bool VectorFloat64 String (+Unit) (per-type status in §5) | A | Defined | Mixed | S/E |
| L33 | Default entry-selection policy: `dualj run` selects the ROOT-LEVEL function whose lexical name is `main` (eligibility: zero params, explicit `-> Unit`, complete contract) — tool policy, not a language rule | C | — | — | S/T/E |
| SE1 | `println(String) -> Unit` | B | Defined | Executable | S/R/E |
| SE2 | `println_int(Int64) -> Unit` | B | Defined | Executable | S/R/E |
| T1 | `dualj check <file>` | C | — | — | T/E |
| T2 | `dualj run <file>` / `dualj etu=<unit> run <file>` (etu = execution-time DISPLAY unit override, presentation only) | C | — | — | T/E |
| T3 | `dualj --help` / `-h`, `dualj --version` | C | — | — | T/E |
| T4 | `dualj -log [etu=<unit>] run\|check <file> [<log-file>]` (local tool logging: tee capture, sibling default `.log`, append, exit 10 on log I/O failure) | C | — | — | T/E |

Note: the `main` DECLARATION itself is an ordinary function declaration
(L16/L17, Core Language) — entry-ness is a selection fact (STEP_238_A) and
the spelling `main` is confined to the tool default policy (L33). No
language keyword or declaration form named `main` exists.

---

## 4. Lexical Surface

### 4.1 Source encoding, lines, whitespace
- The file is read as raw bytes, binary mode, no BOM handling, no newline
  rewriting (T, LoadedSourceFile.cpp:71-74). CR is skipped as whitespace
  (P, SourceSyntax.cpp:171); CRLF files work (E).
- Whitespace: space, tab, CR. Newline tokens are statement separators
  (together with `;` and block `end` boundaries).
- Comments: `#` to end of physical line; the newline is NOT consumed.
  No block comments. `#` inside a string literal is payload, not a comment
  (P, SourceSyntax.cpp:177-180; E: `println("# not a comment")` prints it).
- In ordinary statement lists, newline and `;` both act as statement
  separators and repeated separators are skipped (P, skipSeparators). Some
  grammar productions assign `;` a specific syntactic role: in the
  initialized while header `while <init>; <cond>` the `;` separates the two
  header clauses and CANNOT be replaced by a newline (the parser requires
  the Semicolon token to enter the two-clause form; P, parseWhile; E).

### 4.2 Identifiers and keywords
- Identifier: `[A-Za-z_][A-Za-z0-9_]*`, case-sensitive, ASCII only.
  `_` alone is a separate token (P, SourceSyntax.cpp:186-191) and is
  reachable only inside quantity suffixes; anywhere else it is a parse error (E).
- **Globally reserved keywords (14)** — lexed by spelling, lowercase only
  (P, SourceSyntax.cpp:255-274). `Function`, `IF`, etc. are ordinary identifiers:

| Keyword | Owned by | Reachable 0.0.1 |
|---------|----------|-----------------|
| function | function declaration | yes |
| end | function / if / while / for / discard-block / struct terminators | yes |
| if / else | if statement | yes |
| return | return statement | yes |
| discard | discard statement | yes |
| for / in | for statement (grammar recognized; semantics unestablished — Not-0.0.1, see L25) | yes (grammar only) |
| while | while statement | yes |
| break / continue | loop transfers | yes |
| true / false | Bool literals | yes |
| struct | struct declaration | yes |

- **Contextual spellings (NOT keywords, never reserved):**
  - `consuming` — plain identifier reinterpreted by one-token lookahead in
    exactly two positions: parameter modifier (`function f(consuming T x) -> Unit`,
    TYPE-FIRST: the modifier precedes the parameter's own TypeExpr)
    and call argument marker (`f(consuming x)`). Elsewhere it is an ordinary
    name: `consuming = 1` and `f(consuming(x))` are ordinary code (P,
    SourceSyntax.cpp; E).
  - `Unit` — ordinary identifier interpreted ONLY as a type spelling in type
    positions (S, SourceResultProducer.cpp:3967-3968). It is not a keyword and
    can be used as an ordinary name elsewhere (L4).

### 4.3 Numbers
- Integer: `[0-9]+`; leading zeros are legal and carry no special meaning
  (`007` == 7) (P:278-289; E).
- Float: `digits '.' digits` — the fraction is REQUIRED. `1.` is Integer(1)
  followed by Dot (parse error); `.5` is Dot (parse error); `1e5` lexes as
  Integer(1) + Identifier(e5) (name error) (P; E). No exponent notation, no
  hex/binary/octal, no underscores in numbers.
- The lexer/parser/semantic layers carry the digit string verbatim; the value
  is decoded only at Reference Engine preparation via `std::stoll`/`std::stod`
  (R, ReferenceProgramPreparation.cpp:772-793). Consequences (two-dimension):
  an integer literal outside the Int64 range is **valid DualJ source** but the
  Reference Engine refuses it (`integer literal outside the Int64 range`,
  exit 5) (E, p34).

### 4.4 String literal (lexical rules)
- `"…"` single-line only: a raw newline/CR inside the quotes is a lexer
  diagnostic (RawNewlineInStringLiteral → Invalid) (P:199-206; E).
- Escapes accepted: `\n`, `\t`, `\"`, `\\` (P:219-238). Any other escape
  (`\q`, `\u00e9`, trailing `\`) is UnknownStringEscape → Invalid (E).
- Unterminated literal → Invalid (E).
- Payload is strict-UTF-8-validated at lex time: overlong encodings, UTF-16
  surrogates, out-of-range code points, truncated sequences all rejected
  (InvalidStringLiteralUtf8) (P:15-74). No normalization.
- The StringLiteral token carries the DECODED payload; nothing downstream
  re-parses the quoted spelling (P).

### 4.5 Backslash runs and quantity occurrences
- `\` (one backslash) = LeftDivide operator token (parses; semantically
  unauthorized, L13).
- `\\` + ASCII letters = QuantitySymbolCandidate (quantity occurrence); with no
  following letters → MissingQuantityCommand diagnostic.
- 3+ backslashes → MalformedBackslashRun diagnostic.
- Quantity occurrence grammar (P, parseQuantityOccurrence):
  `\\<command>` — unlabeled variable;
  `\\<command>_{d}` — identity-labeled variable;
  `\\<command>_[d]` — element reference;
  `\\<command>_(d)` — iteration reference.
  `d` is a decimal label without leading zeros (symbolic labels:
  UnsupportedSymbolicQuantityLabel); whitespace inside a suffix is illegal;
  `{}`, `[]`, `()` tokens are reachable ONLY here.
- Catalog: 41 commands — the 23 standard lowercase Greek letters, six
  lowercase variants (varepsilon, vartheta, varkappa, varsigma, varphi,
  varrho), 11 uppercase Greek letters, and hbar (P, QuantitySymbol.cpp). Source command is the ASCII name
  (e.g. `\\alpha`, `\\Gamma`, `\\hbar`); unknown commands →
  InvalidQuantitySymbol (Invalid).

### 4.6 Punctuation / tokens
`( ) { } [ ] _ , : ; -> = + - * / \ < <= == != . += -= *= /= ++ --`
— `{}` `[]` `_` only in quantity suffixes; `->` declaration arrow;
`.` field access only. `+= -= *= /=` compound-assignment tokens and
`++`/`--` postfix increment/decrement tokens are single longest-match
forms (`x+=1` ≡ `x += 1`; `x + = 1` is NOT one token). `:` remains a token
but no production accepts it (the colon-typed declaration spelling is
REMOVED source). Anything else (`>`, `>=`, `&&`, `||`, `!`, `%`,
`&`, `|`) is UnknownCharacter → Invalid (P; E). There is no `!`
operator; `!=` is its own token.

---

## 5. Built-in Types

| Type | Spelling | Copy/Move | Cleanup | Source-producible | Operators (Lang) | Ref Engine |
|------|----------|-----------|---------|-------------------|------------------|------------|
| Int64 | Int64 | Copy | no | integer literal | + - * / == != < <= (same Int64 operand) | + - * wrap (UB-free); / NOT executable (exit 5); < <= == != executable |
| Float64 | Float64 | Copy | no | float literal | + - * / == != < <= (same Float64) | all executable |
| Bool | Bool | Copy | no | true/false | == != (Lang also accepts < <= at type level) | == != executable; < <= NOT executable ("Bool ordering is not runtime-supported") |
| String | String | **Move** | **yes** | string literal | none ("String has no binary operators in v0" → Invalid) | none |
| VectorFloat64 | VectorFloat64 | **Move** | **yes** | none (no literal, no constructor — no vector VALUE is producible in 0.0.1 source) | `+ - * /`: SourceInvalid (arithmetic admits only Int64/Float64). `== != < <=`: language-valid at type level (comparison lane, Bool result) | any vector operator: NotExec ("Vector arithmetic is not runtime-supported", exit 5) — unreachable in practice: no vector value exists in source |
| Unit | Unit | n/a | no | `()` | n/a | flow value only, not a stored value |
| nominal struct types | `struct Name` | derived: all-Copy fields → Copy; any Move field → Move | per fields | `S(a=…)` / `S()` | `== != < <=` language-valid at type level (comparison lane, Bool result; E: nlt/nne/u14) | `== != < <=` NOT executable ("binary operands are not builtin scalars", exit 5) |

- Exact-type discipline: NO implicit conversions or promotions anywhere
  (`1 + 2.0`, `1 < 2.5`, `Int64 x = 1.0` are all Invalid) (S; E).
- Comparison `== != < <=` yields Bool for same-type operands; arithmetic yields
  the operand type (S:3497-3502).
- BuiltinTypeKind (SemanticTypes.h) = Float64, Int64, Bool, VectorFloat64,
  String — five kinds; Unit exists only as the FunctionResultValueType::unit
  flow value, never a BuiltinTypeKind, never bindable (`Unit x = ()` → Invalid
  "resolved type is unsupported in variable position") (E, u03).
- Type spellings resolve through: special spelling `Unit`, then the program
  nominal namespace, then the builtin table (S:3965-3978; SourceSyntax.cpp:1133-1139).
  Type namespace is separate from the value/callable namespace (a binding may
  share a struct's name) (E, u08).

---

## 6. Literals

| Literal | Source form | Semantic type | Notes / Ref Engine |
|---------|-------------|---------------|--------------------|
| Integer | digits | Int64 | value decoded at engine prep via stoll; out-of-Int64-range = valid source, exit 5 (E) |
| Float | digits '.' digits | Float64 | decoded via stod; no exponent, fraction required (E) |
| Bool | true / false | Bool | keywords |
| String | "…" | String | decoded+validated payload; FRESH value instance per evaluation, no interning (R:428-433); single-line; escapes see 4.4 |
| Unit | () | Unit flow value | statement/tail/result use; not assignable to a binding |

---

## 7. Expressions and Operators

### 7.1 Expression grammar (parser, SourceSyntax.cpp)
`primary := Int | Float | true | false | StringLiteral | Identifier |
Identifier '(' args ')' | S(name=e, …) construction | quantity occurrence | '(' e ')' | '()'`
`postfix := primary { '.' Identifier }`
`binary := postfix { op postfix }` by precedence. No unary operators
(`-1` is a parse error) (P; E). No indexing, no ternary, no lambda, no casts.

### 7.2 Precedence / associativity (parser evidence SourceSyntax.cpp:920-934)

| Level (higher binds tighter) | Operators |
|------------------------------|-----------|
| 4 | `*` `/` `\` |
| 3 | `+` `-` |
| 2 | `<` `<=` |
| 1 | `==` `!=` |

- All binary operators are LEFT-associative (RHS parsed at precedence+1).
- `\` sits in the precedence table but has no authorized semantics (L13).
- `=` is NOT an expression operator — assignment exists only at statement level;
  consequently `f(x = 1)` is not an expression form, and `a == b` vs `a = b`
  are unambiguous.
- **Call argument evaluation order: left-to-right — REFERENCEABLE.**
  Frozen by the Step 236 callable-invocation constitution ("The order is
  frozen **left-to-right**"; "left-to-right argument order and boundary
  sequencing are frozen"; D, STEP_236 §271/§282/§1267); AFRESH argument
  authority and boundary sequencing depend on earlier vs later arguments.
  The implementation matches (S:3547-3563).
- **Binary operand evaluation order: NOT YET REFERENCEABLE.** The
  implementation evaluates the left-hand operand before the right-hand
  operand, but no sufficiently explicit frozen language authority has been
  identified for general binary operand order. Recorded as an
  implementation fact only (see C-10).

### 7.3 Operator matrix (semantic authority + engine capability)

| Spelling | Lang operand types (exact) | Lang result | Engine | Notes |
|----------|----------------------------|-------------|--------|-------|
| + - * | Int64,Int64 or Float64,Float64 | operand type | Int64 via UB-free wrapping; Float64 native; other types rejected | no promotion |
| / | Int64,Int64 or Float64,Float64 | operand type | Float64 native; **Int64 division NOT runtime-supported (exit 5)** | examples/unsupported.duj demonstrates |
| \ | — | — | — | parses; "binary expression lacks an authorized flow/type transfer" → Invalid |
| == != | same-type Mvm incl. Bool, VectorFloat64, nominal (NOT String) | Bool | Int64, Float64, Bool executable; nominal/vector → exit 5 (non-scalar) | |
| < <= | same-type Mvm incl. Bool, VectorFloat64, nominal (NOT String) | Bool | Int64, Float64 executable; Bool → exit 5; VectorFloat64 → exit 5; nominal → exit 5 | |

- String operands: all operators fail closed as source-INVALID with
  "String has no binary operators in v0" (S:716-721) — String operators are
  not "valid but unsupported"; they are not part of the language.
- Vector ARITHMETIC (`+ - * /`) is SourceInvalid, as is Bool arithmetic
  ("arithmetic operands have no authorized scalar operation"). Vector
  COMPARISON (`== != < <=`) is language-valid (comparison lane) but
  Reference Engine NotExec — the engine message "Vector arithmetic is not
  runtime-supported" fires for ANY Vector operator reaching preparation.
  See §5.
- Diagnostic category for type mismatches: InvalidOperandType → SourceInvalid.

### 7.4 Calls, construction, field access, quantities (expression-level)
- Call `f(args)` — see §9. Argument evaluation order is left-to-right
  (FROZEN, REFERENCEABLE — §7.2).
- Nominal construction `S(name = e, …)` — clauses must be in DECLARATION order,
  one per field, no duplicates, no omissions (E, u12/u13); zero-clause `S()`
  is classified by the shared call/construction resolution: zero-field
  nominal → construction (E, q66); a name resolving to BOTH a callable and a
  nominal type → AmbiguousCallConstructionHead (Invalid); a nonzero-field
  nominal → construction-invalid, "zero-clause construction requires a
  zero-field nominal" (E, q67) (S:3528-3538).
- Field access `base.field` — base MUST be a bare lexical binding (identifier
  or quantity variable); `(S(x=1)).x` is Invalid ("field access requires a
  lexical Binding root") (S:1338-1345; E). Chaining `a.b.c` is nested
  FieldAccess. Field read of a Copy field yields an owned copy; field read of
  a Move (String/VectorFloat64) field is NOT authorized (field MoveOut absent)
  → Invalid (E, r10).
- Quantity occurrences: variable forms (`\\alpha`, `\\alpha_{1}`) behave as
  ordinary binding reads (declaration/parameter of the same key required).
  Element (`\\alpha_[d]`) and iteration (`\\alpha_(d)`) references: with a
  visible base binding they are recognized but semantically unestablished —
  AnalysisUnavailable, exit 9 ("quantity element read awaits place/projection
  semantics") (E, s05/s06); with no base binding → Invalid
  (UnknownQuantityBaseBinding) (E, r03/r04).

---

## 8. Bindings and Assignment

- **First binding forms:**
  1. Typed declaration `T x` or `T x = e` (TYPE-FIRST) — the TypeExpr is
     REQUIRED by the grammar (`UnresolvedSourceType` / "resolved type is
     unsupported…" otherwise). Multi-declarator `T a = e, b, c` declares
     each name as an INDEPENDENT BindingId, left-to-right; earlier
     declarators are visible to later initializers; duplicates in one
     statement are Invalid. `T x` without initializer is legal; the binding
     starts uninitialized and may be read only after a later assignment
     (UseOfUninitializedBinding). The pre-0.0.1 `x : T` spelling is REMOVED
     (dedicated invalid-syntax diagnostic).
  2. Bare assignment `x = e` with NO existing binding in scope creates an
     implicit binding whose type is the RHS type (S; E).
  3. Parameters `["consuming"] Type name` — the TypeExpr is REQUIRED by the
     grammar (a missing type is malformed syntax; a parameter without
     resolution is Invalid). Grouped shorthand `f(Int64 a, b)` is Invalid.
  4. while initializer `while x = e; cond` (loop-scoped) and for binder (deferred).
     The while header initializer was NOT extended: typed declarations,
     compound assignment, and increments are not header-initializer forms.
- **The same spelling `x = e` means:** first-binding when `x` has no
  lexical binding in scope; ordinary assignment/overwrite when the existing
  binding is initialized; reinitialization when the existing binding is
  uninitialized or moved-from/consumed. Interpretation therefore uses TWO
  independent facts: (1) LEXICAL RESOLUTION — whether a binding already
  exists (decides first-binding vs assignment); (2) FLOW/OWNERSHIP STATE —
  initialized / uninitialized / moved-from of that binding (decides
  initialize-into-uninitialized vs overwrite-and-retire). No `let`/`var`
  keyword exists (S:2729; E).
- **Assignment rules:** destination type is FIXED for the binding's lifetime
  (type-changing assignment → Invalid) (E, q16). Copy types overwrite by copy;
  Move types retire the old value instance and take the new one
  (retire-then-redeclare for aggregates) (S:2786-2818). Move overwrite of an
  initialized binding is legal (E, u05).
- **Moved-from / reinitialization:** after `b = a` on a Move binding, `a` has
  no current value; a later READ of `a` is Invalid ("binding may not have a
  current value…", possibly-moved/use-after-move category); a later ASSIGNMENT
  `a = …` reinitializes it legally (E, p51/p52). Use-after-consume (after
  `f(consuming a)`) is Invalid the same way (E, p73).
- **Shadowing** in inner scopes is legal; duplicate declaration in the SAME
  scope is Invalid ("name is already declared in this lexical scope") — and the
  duplicate never becomes a resolvable symbol (E, p33/r07).
- **Scopes** (P/S, SourceLexicalResolution.h:28-41): ProgramRoot, CallableRoot
  (one per function, including nested functions — nested functions are legal
  and executable (E, p24) but capture is not implemented:
  CaptureSemanticsUnavailable → AnalysisUnavailable), IfThen, IfElse, ForBody,
  WhileHeader, WhileBody, DiscardBlock. Bindings declared inside an
  if/else/while body die at the block end (E, p36); the while INITIALIZER
  binding is visible in condition+body but dies at loop exit (E, p39);
  assignments from inside a branch to an OUTER binding persist (E, r19).
- **Loop-carried moved value:** a binding that is MaybeInitialized + MovedFrom
  at a loop backedge is Invalid (LoopCarriedMovedValue) (S:638-640) — Move
  bindings must be fully reinitialized on every path that reaches a loop edge.

---

## 9. Functions / Parameters / Results

### 9.1 Declaration grammar (parser, SourceSyntax.cpp)
`function <name> '(' [<param> {',' <param>}] ')' '->' <Type>`
where `<param> := ['consuming'] <Type> <name>` (TYPE-FIRST; every parameter
repeats its own TypeExpr — no grouped shorthand) and `<name>` is an
Identifier or quantity variable occurrence (quantity function NAMES are
unsupported: QuantityFunctionDeclarationUnsupported). Body is a statement
sequence terminated by `end` (MissingEnd otherwise).

- The `->` must be on the header line (before the newline/separator) (E, r25).
- Result annotation is REQUIRED source syntax. An ordinary function without
  `-> ResultType` is Invalid; source-level function-result inference is closed.
  Empty/non-value tails must conform to an explicitly declared `-> Unit`.
- Parameter type is REQUIRED for validity (MissingParameterType → Invalid).
  Nominal parameter types may forward-reference struct declarations
  (two-phase formation) (E, u07).
- Zero-parameter form `function f() -> ResultType … end` is the normal form.

### 9.2 Names / calls
- Declaration-before-use: single-pass resolution; calling a function defined
  LATER in the file is Invalid ("external callable declaration was not
  resolved" / UnknownCallable) (E, p25). No retroactive repair.
- Duplicate function name in one scope → Invalid (E, r07). Callables and value
  bindings share ONE namespace per scope (a function and a variable may not
  share a name in the same scope).
- Calls: `f(args)`; arguments evaluated strictly left-to-right (FROZEN —
  Step 236 constitution; REFERENCEABLE); arity and exact types
  must match the callee signature ("canonical callable signature mismatch" →
  Invalid) (E). `()` is not a valid argument value (Unit is not Mvm) (E, r18).
- Recursion: recognized but unestablished — a recursive callable yields
  "recursive callable requires a complete provisional contract" →
  AnalysisUnavailable, exit 9 (E, p61). (Mutual recursion likewise, plus
  declaration-before-use if forward.) Nested calls, multi-parameter calls,
  calls as RHS, calls in conditions, calls as tail — all supported and
  executable (E, r20/s17/s18).

### 9.3 Parameters and the consuming modifier (PARAM-BOUNDARY-SURFACE)
- Default parameter contract: **Borrow** — BoundaryOwnership::CallerRetains,
  AccessPermission::Read (S:315-321, 598-601). Caller keeps the value; the
  callee may read it. `take(p)` twice on one binding is legal (E, p56).
- `consuming <Type> <name>` parameter (TYPE-FIRST: the modifier precedes the
  parameter's own TypeExpr): ownership TRANSFERS at entry
  (BoundaryOwnership::OwnershipTransferred); the body owns the value and its
  cleanup obligation (S). Legal on Copy types too (no cleanup, owned
  at entry) (E, p21).
- Call-site acknowledgement `f(consuming <bare-name>)`: required when the
  callee's slot transfers ownership of a caller-visible named source —
  MissingOwnershipTransferAcknowledgement → Invalid (E, p71). An
  acknowledgement on a non-transferring slot is Invalid
  (UnexpectedOwnershipTransferAcknowledgement) (E, u01). The marker is
  acknowledgement metadata ONLY — it performs no transition itself; the
  kernel remains the ownership authority (P:1057-1059).
- Consuming a value the caller only borrowed is Invalid ("Consume requires a
  definite owned ValueInstance") (E, r15).
- AFRESH: arguments are evaluated left-to-right; a later argument may not
  consume/retire/replace the authority of an earlier argument witness
  (ArgumentAuthorityExpired → Invalid) (S/CallableInvocation.cpp:62-103).

### 9.4 Results / tail / return
- **Tail result:** the normal (non-abrupt) result of the LAST statement of the
  body is the function result. A non-value statement tail yields Unit; an
  empty body yields Unit (E, r06). An expression statement in a NON-tail
  position is evaluated and its value dropped (E, u11) — only the tail matters.
- if/else in tail position with a value in BOTH branches produces that value
  (E, t03). A value-demanded if with a missing else is Invalid ("implicit
  false-path Unit") (E, t04). if/else with returns in branches: legal
  (E, t01/t02).
- **return:** `return e` and bare `return` (Unit). Inside if branches: fine.
  Inside a LOOP body: a value-returning `return` cannot establish a non-Unit
  function result (the loop itself yields Unit → ExplicitResultTypeMismatch →
  Invalid) (E, t05); bare `return` in a loop of a Unit function is legal
  (E, u04). Statements after a return are unreachable but legal (E, r14).
- Explicit result-type mismatch → Invalid (E, q11/p64/t09).
- One frame may not mix explicit `return` and explicit `discard`
  (MixedExplicitReturnDiscard → Invalid) (S:2042-2048).
- `-> Unit` / bare-return Unit / empty-body Unit are all Executable.

### 9.5 Entry point (STEP_238_A authority; TOOL policy for `main`)
- Language: `main` is an ORDINARY callable; entry-ness is a selection fact of
  the executable product/tool, never a language rule (D, STEP_238_A §5-6).
- Tool default policy for `dualj run`: select the ROOT-LEVEL function whose
  lexical name is `main` (SourceEntrySelectionRequest::defaultRootMain);
  no other selector exists in 0.0.1.
- Entry eligibility (all required): root-level; no capture; ZERO source
  parameters; the language-required explicit result declaration; result accepted by the sealed
  termination contract — v0 implemented minimum is **Unit only** (`-> Int64`,
  `-> Float64`, `-> Bool` are rejected: UnsupportedTerminationResult);
  canonical contract complete; result not Borrowed.
- Except for the language-level required result annotation, these are RUN-only facts: `dualj check` reports such files Valid;
  `dualj run` reports exit 5 with the specific reason (E: p26-p29, q30).
- Termination channels (frozen): Normal(Unit) / StructuredFatal (support
  ABSENT in 0.0.1) / Diverged. Never equated with exit codes.

---

## 10. Ownership Surface (programmer-visible)

| Item | Facts |
|------|-------|
| Copy types | Int64, Float64, Bool, and nominal structs whose fields are ALL Copy. Assignment copies; passing by value copies (fresh value instance); the source binding keeps its value; a Copy binding is "readable by value" even as a borrowed parameter (S:940-956; E: p56, s09, s10). |
| Move types | String, VectorFloat64, nominal structs with any Move field. Assignment MOVES: source binding loses its current value; later reads Invalid; reinitialization legal. |
| Borrow parameters | default: CallerRetains/Read. Reading fine; the callee cannot move it out or rebind ownership. A borrowed String/struct cannot be tail-returned (Invalid at call site) (E, r16). |
| consuming parameters | ownership transferred at entry; body owns + cleans up. |
| consuming call marker | required acknowledgement when a caller-visible named source is transferred; unexpected on non-transferring slots → Invalid. |
| use-after-move / use-after-consume | Invalid (read of a moved-from/consumed binding). |
| field MoveOut | NOT authorized: reading a Move-typed struct field is Invalid (E, r10). Copy field reads copy. |
| discard | see §11: only Owned + Independent + scalar-builtin results are authorized for discard. |
| Cleanup | storage-backed (Move) values carry cleanup; scope exit/return/break/continue/loop-backedge discharge obligations (implementation detail: ledgers/carriers are NOT language surface). |

---

## 11. Statements and Control Flow

| Form | Status / contract | Engine |
|------|-------------------|--------|
| if cond … [else …] end | cond must produce Bool (else Invalid — InvalidOperandType; analysis gaps classify through the normal validity/availability machinery, never by weakening this rule); else optional; else-if via nesting inside else (E, r12) | Executable (runtime Bool check) |
| while cond … end | cond must produce Bool (else Invalid — InvalidOperandType); loop until cond false | Executable |
| while init; cond … end | initializer executes ONCE (ordinary assignment semantics); condition (must produce Bool, else Invalid) evaluated EVERY iteration; continue jumps to the CONDITION; break exits; initializer binding scoped to the loop (dies after) | Executable (E: output.duj, p48) |
| break / continue | innermost enclosing loop only; outside any loop → Invalid ("loop transfer has no enclosing target") | Executable (loopId matching) |
| for x in e … end | grammar recognized/reserved (keywords for/in); NOT-0.0.1: iteration semantics unestablished — every iterable authority answer except KnownFreshOwnedElement → IterableEffectUnavailable / IterationSemanticsUnavailable / IterationSemanticsUnsupported → AnalysisUnavailable (exit 9); an authority-REJECTED iterable (InvalidIterationSemantics) would be SourceInvalid — the production authority currently answers Unknown for everything | Not executable |
| return [e] | see §9.4 | Executable |
| discard e | authority-gated: Allowed iff result Owned + SemanticallyIndependent + scalar builtin (Int64/Float64/Bool); everything else (String, VectorFloat64, nominal, Unit, borrowed, non-independent) → Unknown → AnalysisUnavailable (exit 9); Forbidden is never fabricated | Executable (evaluates, drops) |
| discard … end (block) | (A) SYNTACTIC PLACEMENT: any statement position the grammar admits (P). (B) SEMANTIC LEGALITY: the discarded value remains subject to the discardability authority — a String/nominal/Unit body is NOT valid (DiscardabilityUnknown → exit 9; E: c1_tail_string). (C) NORMAL COMPLETION: IF the construct is semantically valid and completes normally, it completes as Unit in every position (C-1 RESOLVED: tail, non-tail, if-branch tail) | Executable for valid blocks; invalid-value blocks never reach the engine |
| T x [= e] declaration | TYPE-FIRST; see §8 | Executable |
| T a = e, b, c multi-declarator | one TypeExpr; independent BindingIds; left-to-right; see §8 | Executable |
| x = e assignment | see §8 | Executable |
| x += -= *= /= e compound assignment | existing initialized assignable binding ONLY (never implicit-first-binding); frozen binary operator authority + canonical write-back; Unit outward; Int64 `/=`: check-OK / engine NotExec | Executable except Int64 `/=` |
| i++ / i-- postfix | statement-only; Int64 binding ONLY; Unit outward; never a value expression; prefix/chained forms absent | Executable |
| expression statement | evaluated; value dropped unless tail | Executable |
| function decl / struct decl | functions nestable; structs root-level only (nested → Invalid) | functions Executable; struct decls are formation input, not runtime statements |

Flow completeness: the abstract fixed-point over while loops uses a binding
budget (bindings*5+1); non-convergence → FixedPointInvariantFailure.
Evaluation-order facts: conditions evaluated before bodies; both while forms
check the condition before each iteration; a genuinely divergent loop simply
keeps running (no budget is imposed by the CLI — see §15, C-3).

---

## 12. Struct Surface

| Capability | 0.0.1 status |
|------------|--------------|
| Declaration | `struct Name` + type-first field lines (`Type field`) + `end`; one TypeExpr per line may declare several fields (`Float64 x, y, z` = three ordered fields); field initializers absent; ROOT LEVEL only (E, s07). Type spellings: builtin or nominal. |
| Formation | two-phase: forward nominal references legal across the file (E, u07); duplicate type names, duplicate field names, unknown field types, by-value recursive cycles (direct or indirect) → Invalid (E, q21/q22/s08). |
| Type positions | nominal names usable as parameter / result / variable types. |
| Construction | `S(a=e, b=e)` named-clause: all fields exactly once, in DECLARATION order (E, u12/u13). `S()` zero-clause only for zero-field structs (E, q66/q67). Nested construction of struct fields works (E, r11). |
| Field access | `base.field`, chained `a.b.c`; base must be a lexical binding; Copy fields read by copy (E, t11/r22); Move-field read NOT authorized (Invalid). |
| Function passing/returning | Copy structs: by copy both ways (E, s10). Move structs: `consuming` transfer (E, s12/first.duj). |
| Field mutation `p.x = 2` | NOT in 0.0.1 → Invalid (E, q02). |
| Field MoveOut | NOT in 0.0.1 → Invalid. |
| Methods / consuming receivers / rvalue member roots | NOT in 0.0.1 (rvalue field-access base → Invalid). |
| Generics | NOT in 0.0.1 (no type parameters in the grammar). |

---

## 13. String Surface

- **CORE LANGUAGE (type/literal only):** type spelling `String`; literal form
  §4.4/§6; Move semantics (binding transfer, use-after-move, reinit); borrow
  parameters; consuming transfer and passthrough (`function id(consuming String s) -> String … s …`)
  (E, s16); struct fields (declaration + construction OK; read invalid);
  fresh value identity per literal evaluation; no interning.
- **NOT in the language:** concatenation, indexing, length, comparison,
  formatting, interpolation — ALL binary operators on String are source-INVALID
  ("String has no binary operators in v0"), not merely unsupported (E, p13/p14).
- **STANDARD ENVIRONMENT (host output only):** `println(String)` — see §14.
  Host output semantics live in the host callable, NOT in String grammar.
- Discarding a String result is not authorized (discardability Unknown →
  AnalysisUnavailable) (E, u02/p22).

---

## 14. Standard Environment Surface

Exactly TWO canonical host-provided callables (StandardHostCallables.cpp);
no others exist, no overloads, no implicit anything:

| Spelling | Signature | Parameter contract | Result | Observable | Engine |
|----------|-----------|--------------------|--------|------------|--------|
| println_int | (Int64) -> Unit | CallerRetains, Read, ShapeStable, StorageStable | Unit, Owned, SemanticallyIndependent | MayIO, NoPanic, NumericContract::Strict, NormalOnly | Executable: writes decimal Int64 + newline to host stdout |
| println | (String) -> Unit | same, String parameter | Unit, Owned, SemanticallyIndependent | same | Executable: writes exact UTF-8 bytes + newline to host stdout |

- Both are READ-only on their argument (the caller keeps the value; printing
  does not consume) (E: message.duj prints the same binding twice).
- Host runtime bindings reject ownership-transferring parameters ("host
  runtime callables do not transfer ownership in v0") (R:1042-1046).
- Stable external identities: println_int = 1, println = 2 (implementation
  detail; the SPELLINGS are the public surface).
- Nothing else: no stdin, no file I/O, no read, no other print variants.
- Crosscheck note: unit-test fixtures inject additional external callables
  (`touch`, `make_vector`, `head`, `panic`, `host_log`, …) through
  TEST-ONLY SourceKnownCallable authorities to exercise callable/effect
  machinery. They are not part of the DualJ 0.0.1 standard environment and
  do not exist in the production tool; production recognizes exactly the two
  callables above.

---

## 15. Tool / CLI Surface

| Command | Behavior | Exit codes (frozen) |
|---------|----------|---------------------|
| `dualj check <file>` | load + parse + semantic validity only. Valid → `<path>: check OK` (stdout), exit 0. Diagnostics → stderr as `<path>:line:col: error: <msg>`. | 0 ok; 2 usage; 3 load failure; 4 invalid DualJ; 9 semantic analysis unavailable |
| `dualj run <file>` | validity gate FIRST (invalid/9 as above), then Reference Engine readiness (entry `main` policy), then execution. Valid-but-not-executable → `<path>: valid source, but reference engine cannot execute this entry` (stdout) + readiness diagnostics (stderr), exit 5. Successful → program output, then `<path>: execution Normal`. | 0 ok; 2/3/4/9 as check; 5 not executable; 6 engine fault; 7 resource limit; 8 host cancellation |
| `dualj --help` / `-h` | help text incl. the exit-code table | 0 |
| `dualj --version` | `dualj 0.0.1` + development-release notice + fixed metadata line | 0 |

- **-log local tool logging (0.0.1):** grammar
  `dualj -log [etu=<unit>] run <file> [<log-file>]` and the same for
  `check` (the narrow logging exception makes `etu=<unit> check` legal
  ONLY under `-log`; check still never times anything — the log records
  the requested etu and N/A for execution_status/execution_time).
  Default log: replace the final `.duj` with `.log` (sibling of the
  source); a custom path follows the source argument (no directory
  creation); existing logs are APPENDED. Tee behavior: the terminal
  output is unchanged while stdout/stderr are captured into the entry
  (version, ISO-8601 local timestamp with numeric UTC offset, mode,
  source, cwd, etu, STDOUT, STDERR, exit_code, execution_status,
  execution_time). The save-confirmation line
  (`log file <name> saved to <path>`, HOME shown as `~`) is printed ONLY
  for a successful DualJ operation with a successful log write; failed
  operations are recorded with their real exit code and no
  confirmation. Log I/O failure = exit 10, fail closed BEFORE run/check
  (late write failure also exits 10). PURE TOOL PRESENTATION: no
  executor, timer, `.duj` semantics, or diagnostic behavior change; no
  environment/diagnostic-architecture redesign.
- Exit codes are FROZEN: 0,2,3,4,5,6,7,8,9,10; **1 is deliberately unassigned**
  (dualj.cpp). 7 (resource limit) and 8 (cancellation) exist only for
  embedders: the CLI installs EMPTY ReferenceExecutionControls
  (DualJToolDriver.cpp:330) — no step budget, no cancellation — so a genuinely
  divergent loop makes `dualj run` run forever (E: killed by external timeout).
  **C-3 finding**, see §23.
- `check` = semantic validity. `run` = validity + execution readiness +
  execution. Language-valid ≠ runnable (two-dimension): Int64 `/`, Bool
  `< <=`, nominal `== !=`, out-of-Int64-range literals, `-> Int64` entries,
  parameterized entries, library units without `main` are all check-OK /
  run-exit-5 (E).
- **etu override (0.0.1):** `dualj etu=<unit> run <file>` with unit in
  auto (default, adaptive) / ns / us / ms / s — ASCII `us` input renders
  UTF-8 `μs`; fixed units keep exactly 3 fractional digits and are never
  auto-downgraded. PURE TOOL PRESENTATION: the measured duration, the
  timer boundary (executor-only), the Reference Executor, the `.duj`
  program, exit codes, and diagnostics are all unchanged. Legal only
  once, immediately before `run`; every other placement (with `check`,
  `--help`, `--version`, duplicated, after `run`/file) and every unknown
  unit is invalid usage (exit 2, never silently ignored).
- Execution timing: `execution time: X.YYY <unit>` on stdout whenever the
  Reference Executor was actually invoked (even on fault); unit selection
  ns/μs/ms/s over the [0.9, 999) interval, exactly 3 fractional digits
  (AdaptiveExecutionTimeFormat). **TOOL OBSERVATION — not language-observable
  behavior**; belongs in the future Tool Reference.
- File loading: no extension check (any path accepted); regular-file check;
  exact binary bytes; no BOM/newline handling; 1 GiB size cap
  (LoadedSourceFile.cpp). `.duj` is a CONVENTION, not a language rule.

---

## 16. Implementation-Detail Exclusion List

These are internal concepts that MUST NOT leak into DLR prose (category D).
Higher-level concepts in the right column remain legitimate programmer-facing
semantic terms despite sharing words with internals.

| Internal (excluded) | Notes |
|---------------------|-------|
| SourceSyntaxNode / SourceParseResult internals | AST plumbing |
| SourceToken / SourceSpan internals | lexer plumbing (spans surface only as diagnostic positions) |
| BindingId, ValueInstanceId, StorageObjectId, CleanupScopeId, StagingId | identity counters |
| TypeDeclarationId, NominalTypeInstanceId, TypeUniverse(Id), FieldId/FieldOrdinal | nominal identity machinery |
| RuntimeValueInstanceId, RuntimeValueStore, RuntimeScalarPayload, RuntimeAggregateValue, RuntimeStringPayload internals | runtime representation |
| ReferencePreparedExpression / ReferencePreparedStatement / ReferenceProgramPreparation | lowering artifacts |
| ReferenceExecutionContext / slots / step counters | runtime machinery |
| CleanupLedger / cleanup carriers / ledger tombstones / retirement | cleanup implementation (observable CONSEQUENCE = value lifetime, which IS surface) |
| AFRESH internal witness types (ArgumentAuthorityWitness etc.) | internal (observable consequence = ArgumentAuthorityExpired validity) |
| ToolDriver / LoadedSourceFile / AdaptiveExecutionTimeFormat internals | tool plumbing (status lines/exit codes/timing line ARE tool surface) |
| C++ representation: std::string, shared_ptr, std::variant | host implementation (String's Move semantics is the language fact, not the host type) |
| execution trace internals | debugging |
| MLIR dialect (DualJTypes/Ops), LLVM lowering, CAPI, python bindings | not part of the .duj 0.0.1 story |
| QuantitySymbolId / DecimalQuantityLabel internals | internal (catalog commands ARE surface) |
| ProgramAnalysisInstanceId / issuance counters | provenance plumbing |

Programmer-facing semantic concepts that MAY appear in DLR prose:
binding, value, value instance, Copy, Move, consuming, reinitialization,
current value, borrow, ownership transfer, cleanup responsibility (as
lifetime consequence), tail result, discardability.

---

## 17. Deferred / Not in 0.0.1

Established absence (parser/authority/production capability evidence), not a
roadmap:

| Item | Evidence of absence |
|------|---------------------|
| for-loop SEMANTICS (keyword+grammar exist; iteration semantics unestablished) | IterationSemanticsUnavailable/IterableEffectUnavailable → AnalysisUnavailable (exit 9) |
| quantity element/iteration reference semantics | "awaits place/projection semantics" → exit 9 |
| recursion (incl. mutual) | "recursive callable requires a complete provisional contract" → exit 9 |
| String concatenation / indexing / length / comparison / interpolation / formatting | operators on String are Invalid; no index syntax exists |
| general `consume x` expression | no such production exists; only the parameter modifier and call-site acknowledgement |
| field mutation `p.x = e` | Invalid |
| field MoveOut | Invalid |
| methods, consuming receivers, arbitrary rvalue member roots | Invalid / no grammar |
| full generics | no type-parameter grammar |
| modules / imports / multi-file programs | single-file toolchain; no import syntax |
| file I/O, stdin, other host callables | only println / println_int exist |
| overload resolution | one spelling per scope; duplicate names Invalid |
| `> >= && || !`, unary minus, `%`, exponent notation | not tokens |
| Int64 division, Bool ordering, nominal equality/ordering, and VectorFloat64 comparison `== != < <=` AT RUNTIME (each language-valid at the type level; engine NotExec — exit 5). VectorFloat64 ARITHMETIC is SourceInvalid and therefore is NOT a runtime gap | exit 5 reasons (unreachable in practice for Vector: no vector value exists in 0.0.1 source) |
| `Never` result type; StructuredFatal channel; argc/argv entry injection | reserved/absent |
| `.policy` | SEPARATE FUTURE LANGUAGE/DOMAIN — not an absent .duj keyword |

---

## 18. .duj / .policy / .target Separation

- **.duj = WHAT** — the source language this inventory documents.
- **.policy = HOW** — a separate future language/domain; NOT part of DualJ
  0.0.1, NOT an absent keyword. Appears nowhere in the 0.0.1 parser.
- **.target = MACHINE FACTS** — machine/target description; not source
  language, not in 0.0.1.
- DLR-0 documents the .duj surface only; .policy/.target appear exclusively
  in this separation section. No future .policy syntax is documented here.
- File naming: `.duj` is a public CONVENTION with no language semantics
  (the loader accepts any path/extension; E).

---

## 19. Syntax/Token Completeness Matrix

Classification: INVENTORIED PUBLIC SURFACE / INTERNAL STRUCTURE /
UNREACHABLE / DEFERRED.

### 19.1 Token kinds (51 audited — P, SourceSyntax.h)

| Token | Classification |
|-------|----------------|
| EndOfFile, Unknown, MalformedBackslashRun | INTERNAL (diagnostic/stream carriers) |
| Newline | INVENTORIED (separator) |
| Identifier | INVENTORIED |
| QuantitySymbolCandidate | INVENTORIED |
| Integer, Float | INVENTORIED |
| StringLiteral | INVENTORIED |
| KwFunction, KwEnd, KwIf, KwElse, KwReturn, KwDiscard, KwWhile, KwBreak, KwContinue, KwTrue, KwFalse, KwStruct | INVENTORIED (globally reserved) |
| KwFor, KwIn | INVENTORIED (grammar) + DEFERRED (semantics) |
| LeftParen, RightParen | INVENTORIED (params/calls/grouping/unit/suffix) |
| LeftBrace, RightBrace, LeftBracket, RightBracket, Underscore | INVENTORIED (quantity suffix only; UNREACHABLE elsewhere) |
| Comma, Colon, Semicolon, Arrow, Equal | INVENTORIED — `:` now parses but NO production accepts it: the colon-typed declaration spelling is REMOVED source (dedicated invalid-syntax diagnostic) |
| Plus, Minus, Star, Slash, Less, LessEqual, EqualEqual, BangEqual | INVENTORIED (authorized operators) |
| PlusEqual, MinusEqual, StarEqual, SlashEqual | INVENTORIED (compound-assignment statement tokens; single longest-match — `x+=1` ≡ `x += 1`, `x + = 1` is NOT one token) |
| PlusPlus, MinusMinus | INVENTORIED (postfix increment/decrement statement tokens; prefix/chained forms have no production) |
| LeftDivide | INVENTORIED (parses; semantically Invalid → effectively UNREACHABLE in valid programs) |
| Dot | INVENTORIED (field access) |

### 19.2 Syntax kinds (28 audited — P, SourceSyntax.h)

| Kind | Classification |
|------|----------------|
| Error, Sequence | INTERNAL (structural/diagnostic) |
| Function, StructDeclaration, If, Return, Discard, Assignment, VariableDeclaration, CompoundAssignment, IncrementStatement, While, Break, Continue, IntegerLiteral, FloatLiteral, BoolLiteral, StringLiteral, UnitLiteral, Identifier, MathematicalVariable, Call, NominalConstruction, Binary, FieldAccess | INVENTORIED PUBLIC SURFACE |
| For | INVENTORIED; Lang status Not-0.0.1 (grammar recognized/reserved; semantics unestablished) |
| MathematicalElementReference, MathematicalIterationReference | INVENTORIED; Lang status Not-0.0.1 (grammar recognized; semantics unestablished; unreachable in valid programs today) |

### 19.3 Three distinct measures (parser dispatch ≠ syntax kinds ≠ source forms)
- **Parser statement-dispatch branches (14):** function, struct, if, return,
  discard, for, while, break, continue, typed declaration (type-first
  lookahead + declarator list), assignment, compound assignment, postfix
  increment/decrement, expression statement.
- **Parser expression-level branches (13):** integer, float, bool, string,
  unit, identifier, call, nominal construction, quantity occurrence,
  grouping, postfix field access, binary loop, paren paths.
  → Parser branches audited: 27.
- **Programmer-visible statement/control-flow forms (16):** function
  declaration, struct declaration, if/else/end, while \<cond\>,
  while \<init\>; \<cond\>, for x in e, break, continue, return [expr],
  discard \<expr\>, discard … end, typed declaration (incl.
  multi-declarator), assignment, compound assignment, postfix
  increment/decrement, expression statement.
- **Programmer-visible expression forms (9, mutually exclusive):**
  non-Unit literal (Int64/Float64/Bool/String), unit literal, identifier
  read, call, nominal construction, field access, grouping, binary
  operation, quantity occurrence.
Syntax-kind count (28) is §19.2. No residue.

### 19.4 Modifiers
- consuming (parameter + call-site): INVENTORIED.
- No other source-visible modifiers exist.

**Unexplained tokens/kinds/branches: 0.**

---

## 20. Examples Coverage Matrix (examples/)

| Example | Constructs demonstrated | Status |
|---------|------------------------|--------|
| fibonacci.duj | TYPE-FIRST reality test: multi-declarator `Int64 a = 0, b = 1, i = 0`, loop-local `Int64 next`, postfix `i++`, tail result; prints 55 | canonical; check OK, runs |
| first.duj | struct decl (type-first fields), field access `p.x + p.y`, `consuming` parameter (`consuming Pair p`), consuming call marker, nominal construction `Pair(x=20,y=22)`, `discard` of Int64 call result, entry `main() -> Unit` | canonical; check OK, runs |
| hello.duj | `println(String)`, entry | canonical; runs |
| message.duj | String binding, repeated borrowed `println` | canonical; runs |
| output.duj | while-with-initializer, reassignment, tail result, `println_int` | canonical; runs |
| sum_to.duj | while (plain), `discard sum_to(10)` | canonical; runs |
| invalid.duj | (negative) call arity/type mismatch | intentionally invalid (exit 4) |
| unsupported.duj | (two-layer) reachable Int64 `/` | check OK; run exit 5 |
| unreachable_unsupported.duj | (two-layer) unreachable Int64 `/` does not block execution; `()` tail | check OK; runs |

No obsolete (pre-0.0.1 colon-typed) syntax found in examples. The removed
`name : Type` spelling is covered by permanent negative tests
(SourceSyntaxTest colonDeclarationRemovalTestsHold + MutationSugarSemanticsTest
old-* cases).

---

## 21. Tests Coverage Crosscheck

- CURRENT corpus: 9 examples + 12 test/DualJ/Inputs .duj +
  43 unittests/DualJ/Source/Fixtures .duj = **64 .duj files** (across these
  three corpus groups only), plus 25 test/DualJ lit .mlir tests and 66
  unittest translation units (unittests/ *.cpp test sources; filesystem
  count == unittests/CMakeLists.txt registration, no orphan sources; incl.
  the TYPE-FIRST MutationSugarSemanticsTest and the type_first_old_syntax
  Input/lit negative).
  Historical DLR-0 discovery baseline
  (pre-C-1): 8 + 10 + 43 = 61 .duj and 20 lit .mlir — preserved in §25,
  not repeated here.
- Every construct found in tests is in this inventory. No source-visible
  syntax appears ONLY in a test and missing here. (Quantity fixture families,
  string literal error fixtures, while-header error fixtures, binding/
  assignment fixtures, ownership fixtures, struct closure fixtures all map
  to inventoried entries.)
- **DOCUMENTATION-CERTIFICATE GAPS** (inventoried items with no positive
  source fixture in examples/tests; each verified by live probe instead):
  `#` comments (no fixture), `-` subtraction, `==`, `!=`, `<=`,
  bool literals in examples, `-> Bool` result, bare `return`,
  quantity variable declaration
  (fixtures exercise the parser; semantic fixtures use the catalog only),
  nominal `==` two-layer case. These are documentation gaps, NOT bugs.
- **C-1 closeout additions (after DLR-0):** `discard … end` block form now has
  permanent positive coverage — `test/DualJ/Inputs/c1_discard_block_tail.duj` +
  `test/DualJ/cli-c1-discard-block-tail.mlir` (CLI lane) and
  `unittests/DualJ/Runtime/ReferenceExecutionTest.cpp` CERT-M (executor lane:
  tail / non-tail / if-branch-tail). At that point the corpus stood at
  11 test Inputs and 21 lit .mlir tests. The CURRENT certificate (§25)
  counts the corpus as it stands today (12 Inputs · 25 lit .mlir); the
  DLR-0 discovery baseline stays preserved in §25 as historical.
- Negative-fixture coverage confirms the lexical/semantic rejection rules:
  `quantity_invalid.duj` exercises non-catalog quantity commands
  (`\\sum`, `\\sqrt_[0]`, `\\nabla_(0)` → InvalidQuantitySymbol, §4.5);
  `string_unknown_escape`/`string_bad_utf8`/`string_unterminated`/
  `string_raw_newline` Inputs exercise the String lexical rejection set
  (§4.4); `while_malformed_*` Inputs exercise malformed while headers.
- Fixture-injected external callables (`touch`, `make_vector`, `head`,
  `panic`, `host_log`) are TEST-ONLY authority injections, not production
  standard environment (see §14).

---

## 22. Glossary Candidates (for DLR-1; definitions deferred)

binding · value · value instance · Copy · Move · consuming · borrow ·
ownership transfer · reinitialization · current value · moved-from ·
function · parameter · argument · result · tail result · explicit return ·
Unit · Bool · Int64 · Float64 · String · VectorFloat64 · Struct / nominal
type · field · construction · field access · literal · operator ·
discard · discardability · entry · .duj · standard environment ·
quantity symbol · lexical scope · shadowing · cleanup responsibility.

---

## 23. Unclear / Conflict Items

| ID | Classification | Item | Evidence |
|----|----------------|------|----------|
| C-1 | IMPLEMENTATION-RED — **status: RESOLVED** | `discard … end` BLOCK in tail position of a Unit function: `dualj check` → Valid, `dualj run` → exit 6 "reference engine fault: Unit-typed callable staged a non-Unit result". **Root cause:** preparation lowered the block form to a bare prepared Sequence, dropping the Discard wrapper, so the block's final inner value propagated as the enclosing statement/function result and tripped the Unit-staging guard (ReferenceProgramPreparation.cpp Discard case). **Fix:** new `ReferencePreparedStatement::discardTail` flag, set only for the block-form Discard; the executor's Sequence case now completes a Normal discardTail sequence as Unit while abrupt flows still propagate. Guard untouched; frozen semantics unchanged. **Regression certificate:** `unittests/DualJ/Runtime/ReferenceExecutionTest.cpp` CERT-M (tail / non-tail / if-branch-tail blocks; assertions 188→199) + `test/DualJ/cli-c1-discard-block-tail.mlir` + `test/DualJ/Inputs/c1_discard_block_tail.duj` (check 0 / run 0 / Normal). Expression form and non-tail block behavior verified unchanged. | E: p65/q10 (before) → c1_tail.duj (after); R/P sources |
| C-2 | DOCUMENTATION-CERTIFICATE GAP | `\` LeftDivide: parser token (precedence 4), enumerated in STEP239 §64/§65, omitted from STEP240 §10 / STEP241 §20 operator lists; semantically Invalid ("binary expression lacks an authorized flow/type transfer"). | P, S:700-711, D, E p04 |
| C-3 | TOOL-ONLY finding | `dualj run` installs empty execution controls: no step budget, no cancellation → divergent loops hang the tool; exit 7/8 unreachable through the CLI (embedder-only). | T: DualJToolDriver.cpp:330; E s20 (externally killed) |
| C-4 | DOCUMENTATION-CERTIFICATE GAP | Blueprints V1_1/V1_2 list `Generic<T>`, indexing, `for/in/end` as first-version grammar; 0.0.1 implementation defers them. Blueprints are North-Star, not 0.0.1 authority. | D |
| C-5 | DOCUMENTATION-CERTIFICATE GAP | Fixture coverage gaps listed in §21. | E/grep |
| C-6 | TWO-LAYER (established) | Bool `< <=`, nominal `== != < <=`, and VectorFloat64 `== != < <=`: language-valid at the type level, Reference Engine NotExec (exit 5). Established deliberate two-dimension behavior, not an open question; DLR-1 must state it without collapsing the layers. | S/R/E u10/u14/nlt/nne |
| C-7 | AUTHORITY STRUCTURE (established fact) | No single "0.0.1 language freeze" document exists; freezing is per-step gate verdicts (STEP236B admits this). The authority chain of §2 is the operative baseline. Not an open question about the language surface. | D |
| C-8 | TWO-LAYER (established; boundary statement due for DLR-1) | Integer literal range: the language never decodes literals (any digit string is valid source, type Int64); only the engine imposes the Int64 range (exit 5). Current behavior is established; DLR-1 must state the boundary explicitly. | P/S/R/E p34 |
| C-9 | UNCLEAR (implemented fact) | `return <expr>` inside a LOOP body cannot establish a non-Unit result (loop yields Unit → Invalid); bare `return` inside loops of Unit functions is legal. No frozen doc explicitly covers it. | S/E t05/u04 |
| C-10a | RESOLVED (call argument order) | Call argument evaluation order is FROZEN left-to-right by the Step 236 constitution ("The order is frozen **left-to-right**"; boundary-after-all-arguments; AFRESH earlier/later argument dependency). REFERENCEABLE (§7.2, §9.2). | D STEP_236 §271/§282/§1267; S:3547-3563 |
| C-10b | UNCLEAR (binary operand order) | The implementation evaluates binary left-hand before right-hand operand, but no sufficiently explicit frozen authority has been identified for general binary operand order. Marked NOT YET REFERENCEABLE (§7.2). | S |
| C-11 | DOCUMENTATION-CERTIFICATE GAP | The precedence/associativity table (§7.2) and the 14-keyword/literal grammar (§4) exist only as parser source evidence; no frozen doc states them. Also STEP239's frozen-authority inventory predates String and Struct (added by STEP240/241). DLR-1 must back these with the parser evidence, not doc memory. | D |

C-row status vocabulary: RESOLVED (historical defect, closed) / TWO-LAYER
(established deliberate language-vs-engine split) / DOCUMENTATION-CERTIFICATE
GAP (evidence exists, fixtures/docs lag) / TOOL-ONLY (tool behavior, never
language) / AUTHORITY STRUCTURE (established authority fact) / UNCLEAR
(genuine open question for DLR-1).

No SEMANTIC-RED found between frozen authority and production source in the
audited surface. DLR-0 itself made no production changes; the C-1 closeout
round then fixed exactly the C-1 defect (three production files + two test
files, see the C-1 row) and nothing else.

---

## 24. DLR-1 Inputs (information architecture requirements — derived, NOT built)

- Needs a separate **lexical** page: identifiers, 14 keywords, contextual
  spellings (`consuming`, `Unit`), comments, string literal rules,
  numbers, quantity occurrences, punctuation.
- Needs a **types** page: 5 builtins + Unit + nominal types; Copy/Move/cleanup
  table; exact-type discipline.
- Needs a **literals** page (5 families incl. string escape/UTF-8 rules).
- Needs an **expressions/operators** page with the precedence table and the
  two-dimension operator matrix (language validity vs engine capability per
  operand type).
- Needs a **bindings/assignment** page: declaration vs first-binding vs
  overwrite vs reinitialization; scope table; moved-from rules.
- Needs a **functions** page: declaration grammar, parameters (`consuming`),
  results (required annotation, tail conformance, explicit/bare return), calls and the call-site
  `consuming` acknowledgement.
- Needs a dedicated **ownership** page (Copy/Move, borrow, transfer,
  reinitialization, use-after-move/consume).
- Needs a **statements/iteration** page (if/else, both while forms,
  break/continue, return, discard forms + discardability authority table);
  `for` must be marked semantically-deferred with the keywords documented.
- Needs a **Struct** page (declaration/formation, construction order rules,
  field access constraints, explicit deferred list).
- Needs a **String** page: language surface (literal+Move) strictly separated
  from host output (`println`).
- Needs a **syntax index**: every token and syntax kind with its disposition
  (mirrors §19).
- **Standard environment must be its own section/tree**, never core grammar.
- **CLI must be separate** (Tool Reference): commands, frozen exit codes,
  status/timing lines; timing explicitly TOOL-ONLY.
- Every entry needs the two-dimension status (Language status × Ref Engine
  status) — never one "supported" flag.
- Diagnostics presented as semantic categories only (never frozen English
  wording).
- Include the .duj/.policy/.target separation statement and the
  implementation-detail exclusion list.
- Glossary from §22.
- The UNCLEAR/conflict items of §23 must be resolved or explicitly carried
  forward before freezing DLR prose.

---

## 25. Completeness Certificate (CURRENT audited artifact)

Every count has an explicit enumerable basis (section reference or inline
enumeration). No decorative numbers.

| Count | Value | Basis |
|-------|-------|-------|
| Token kinds audited | 51 | §19.1 table (exact enumeration; +6 mutation-sugar tokens) |
| Keywords (globally reserved) | 14 | §4.2 table |
| Contextual modifiers/spellings | 2 | consuming (parameter modifier / call marker); Unit type spelling (§4.2) |
| Builtin source type spellings | 6 | Int64 Float64 Bool VectorFloat64 String Unit (§5); nominal names are open-ended |
| Literal families | 5 | §6 table |
| Operators audited | 9 | + - * / == != < <= (authorized) + \ (parser-only, Invalid) (§7.3) |
| Mutation-sugar tokens | 6 | += -= *= /= ++ -- (§4.6; statement-only; \= absent; prefix/chained forms absent) |
| Expression forms (programmer-visible) | 9 | non-Unit literal (Int64/Float64/Bool/String) · unit literal · identifier read · call · nominal construction · field access · grouping · binary operation · quantity occurrence (§19.3, mutually exclusive) |
| Statement/control-flow forms (programmer-visible) | 16 | function declaration · struct declaration · if/else/end · while \<cond\> · while \<init\>; \<cond\> · for x in e · break · continue · return [expr] · discard \<expr\> · discard … end · typed declaration (incl. multi-declarator) · assignment · compound assignment · postfix increment/decrement · expression statement (§19.3) |
| Ownership-relevant forms | 6 | consuming parameter · consuming call marker · borrow (default parameter) · Move transfer · reinitialization · discard construct (§10) |
| Struct forms | 5 | declaration · field line (type-first, multi-field per line) · construction · field access · chained access (§12) |
| Standard Environment callables | 2 | §14 table |
| Tool commands/options | 5 | check · run · --help · -h · --version (§15); run option etu=<unit> (auto/ns/us/ms/s); -log logging mode (exit code 10) |
| Syntax kinds audited | 28 | §19.2 table (exact enumeration; +CompoundAssignment +IncrementStatement) |
| Parser branches audited | 27 | 14 statement-dispatch + 13 expression-level (§19.3) |
| Examples audited | 9 | §20 |
| Test Inputs .duj (CURRENT) | 12 | §21 (10 DLR-0 + 1 C-1 closeout + 1 TYPE-FIRST old-syntax negative) |
| Source Fixtures .duj (CURRENT) | 43 | §21 |
| Lit .mlir tests (CURRENT) | 25 | §21 (exact 25-file enumeration; previous certificate 22 = 20 DLR-0 + 1 C-1 closeout + 1 TYPE-FIRST old-syntax negative) |
| Unittest translation units (CURRENT) | 66 | §21 (unittests/ *.cpp test sources; filesystem count == unittests/CMakeLists.txt registration) |
| **Unexplained tokens/kinds/branches** | **0** | §19 |

Historical DLR-0 discovery baseline (pre-C-1, preserved for audit history;
NOT the current certificate): test Inputs 10 · lit .mlir 20 · live binary
probes ~150.

