---
title: Syntax Index
applies_to: "0.0.3"
document_kind: language-reference-index
---

# Syntax Index

Applies to: **DualJ 0.0.3**

The Syntax Index is a reverse lookup from source spelling or source form to its canonical reference page. It is navigational: the linked page owns the rule.

Status notes in this index preserve an important distinction:

- **Defined** — part of DualJ 0.0.3 language semantics.
- **Invalid** — recognized or parseable spelling that is not authorized as a valid 0.0.3 semantic form.
- **Not-0.0.3** — source-visible or grammar-recognized surface whose semantics are not established for 0.0.3.

For execution capability, see the linked reference page. Language validity and Reference Engine capability are separate dimensions.

## Keywords and contextual spellings

| Spelling | Status | Meaning / canonical reference |
|---|---|---|
| `function` | Defined | function declaration — [Functions and Calls](../functions/functions-and-calls.md) |
| `end` | Defined | reserved block/declaration terminator token — [Lexical Structure](../foundations/lexical-structure.md); the enclosing construct owns its semantic use |
| `if` | Defined | conditional statement — [Conditional Statements](../statements/conditional-statements.md) |
| `else` | Defined | alternate conditional branch — [Conditional Statements](../statements/conditional-statements.md) |
| `elseif` | Defined | nested conditional in the else position — [Conditional Statements](../statements/conditional-statements.md) |
| `return` | Defined | explicit function return — [Return Statements](../statements/return-statements.md) |
| `discard` | Defined | explicit result discard — [Discard Statements](../statements/discard-statements.md) |
| `handle` | Defined | exhaustive statement-only result-protocol handler over a callable invocation or a persistent classification binding — [Function Result Alternatives](../functions/result-alternatives.md) |
| `case` | Defined inside a `handle` statement | exact result-alternative branch — [Function Result Alternatives](../functions/result-alternatives.md) |
| `result` | Ordinary identifier | no special syntax or handler meaning |
| `try` | Defined | expose the sole NORMAL payload and propagate exact ERROR alternatives — [Function Result Alternatives](../functions/result-alternatives.md) |
| `for` | Defined as a reserved keyword; for-statement semantics Not-0.0.3 | [Iteration Statements](../statements/iteration-statements.md) and [Limitations and Deferred Syntax](reserved-and-deferred-syntax.md) |
| `in` | Defined as a reserved keyword; for-statement semantics Not-0.0.3 | [Iteration Statements](../statements/iteration-statements.md) and [Limitations and Deferred Syntax](reserved-and-deferred-syntax.md) |
| `while` | Defined | iteration statement — [Iteration Statements](../statements/iteration-statements.md) |
| `break` | Defined inside an enclosing loop | loop transfer — [Iteration Statements](../statements/iteration-statements.md) |
| `continue` | Defined inside an enclosing loop | loop transfer — [Iteration Statements](../statements/iteration-statements.md) |
| `true` | Defined | Bool literal — [Literals](../types/literals.md) |
| `false` | Defined | Bool literal — [Literals](../types/literals.md) |
| `struct` | Defined | nominal Struct declaration — [Structs](../types/structs.md) |
| `consuming` | Defined contextually | parameter modifier / call-site ownership-transfer acknowledgement — [Parameters and `consuming`](../functions/parameters-and-consuming.md) |
| `Unit` | Defined contextually in type positions | special flow/result type spelling — [Built-in Types](../types/builtin-types.md) |

The eighteen lowercase keywords are globally reserved. `consuming` and `Unit` are not keywords; they are contextual spellings. `Rational`, `Irrational`, `Unclarified`, and `TypeInfo` are type/pattern spellings, not keywords; `Unclarified` appears only inside an `istype(...)` pattern.

## Literal and lexical forms

| Source spelling / form | Status | Canonical reference |
|---|---|---|
| `name`, `_name`, `name2` | Defined identifier forms | [Lexical Structure](../foundations/lexical-structure.md) |
| `123`, `007`, `1_000_000` | Defined integer literal syntax (`_` separates digits) | [Literals](../types/literals.md) |
| `1.0`, `0.5`, `1e5`, `2.5e-4` | Defined floating-point literal syntax | [Literals](../types/literals.md) |
| `"text"` | Defined String literal | [String](../types/string.md) and lexical rules in [Lexical Structure](../foundations/lexical-structure.md) |
| `$"text {expr}"` | Defined interpolated String expression | [String](../types/string.md) |
| `()` | Defined Unit literal | [Literals](../types/literals.md) |
| `# comment` | Defined line comment | [Lexical Structure](../foundations/lexical-structure.md) |
| newline | Defined statement separator in ordinary statement lists | [Lexical Structure](../foundations/lexical-structure.md) |
| `;` | Defined separator; also has a specific initialized-`while` header role | [Lexical Structure](../foundations/lexical-structure.md) and [Iteration Statements](../statements/iteration-statements.md) |
| `\\cmd` | Defined quantity-variable form for catalog commands | [Quantity Symbols](../expressions/quantity-symbols.md) |
| `\\cmd_{d}` | Defined identity-labelled quantity-variable form | [Quantity Symbols](../expressions/quantity-symbols.md) |
| `\\cmd_[d]` | Not-0.0.3 | quantity element reference — [Quantity Symbols](../expressions/quantity-symbols.md) |
| `\\cmd_(d)` | Not-0.0.3 | quantity iteration reference — [Quantity Symbols](../expressions/quantity-symbols.md) |

## Punctuation and delimiters

| Spelling | Role | Canonical reference |
|---|---|---|
| `(` `)` | parameter/call delimiters, grouping, Unit literal, quantity suffix form | [Lexical Structure](../foundations/lexical-structure.md) |
| `{` `}` | quantity identity-label suffix only in 0.0.3 | [Quantity Symbols](../expressions/quantity-symbols.md) |
| `[` `]` | quantity element-reference suffix only; element semantics Not-0.0.3 | [Quantity Symbols](../expressions/quantity-symbols.md) |
| `_` | quantity suffix marker when tokenized separately; otherwise not a standalone source form | [Lexical Structure](../foundations/lexical-structure.md) |
| `,` | parameter, argument, construction-clause, field-list, and declarator-list separator | [Functions and Calls](../functions/functions-and-calls.md) / [Structs](../types/structs.md) / [Bindings and Assignment](../values/bindings-and-assignment.md) |
| `:` | Invalid — the pre-0.0.1 colon-typed declaration spelling (`name : Type`) is removed source | [Bindings and Assignment](../values/bindings-and-assignment.md), [Functions and Calls](../functions/functions-and-calls.md), [Structs](../types/structs.md), [Reserved and Deferred Syntax](reserved-and-deferred-syntax.md) |
| `->` | function result annotation | [Functions and Calls](../functions/functions-and-calls.md) |
| `?` | function-result alternative separator; also the dedicated separator in a persistent exact-classification declaration | [Function Result Alternatives](../functions/result-alternatives.md) / [Exact Classification](../types/exact-classification.md) |
| `!` | ERROR-role suffix on a result alternative only; not unary logical-not | [Function Result Alternatives](../functions/result-alternatives.md) |
| `=` | first binding / assignment / reinitialization, and named construction clause separator | [Bindings and Assignment](../values/bindings-and-assignment.md) / [Structs](../types/structs.md) |
| `.` | binding-rooted Struct field access; also introduces the dedicated observation forms `x.type()` and `x.istype(...)` | [Structs](../types/structs.md) / [Typestate Observation and Narrowing](../values/typestate-observation.md) |
| `\` | parser-recognized LeftDivide token; semantic use Invalid | [Operators](../expressions/operators.md) |

## Operators

| Operator | Language status summary | Canonical reference |
|---|---|---|
| `+` | Defined for exact-type `Int64` or `Float64` operands | [Operators](../expressions/operators.md) |
| `-` | Defined for exact-type `Int64` or `Float64` operands | [Operators](../expressions/operators.md) |
| `*` | Defined for exact-type `Int64` or `Float64` operands | [Operators](../expressions/operators.md) |
| `/` | Defined for exact-type `Int64` or `Float64`; engine capability differs by type | [Operators](../expressions/operators.md) |
| `==` | Defined comparison for authorized same-type operands; engine capability differs by type | [Operators](../expressions/operators.md) |
| `!=` | Defined comparison for authorized same-type operands; engine capability differs by type | [Operators](../expressions/operators.md) |
| `<` | Defined comparison for authorized same-type operands; engine capability differs by type | [Operators](../expressions/operators.md) |
| `<=` | Defined comparison for authorized same-type operands; engine capability differs by type | [Operators](../expressions/operators.md) |
| `>` | Defined comparison for authorized same-type operands; engine capability differs by type | [Operators](../expressions/operators.md) |
| `>=` | Defined comparison for authorized same-type operands; engine capability differs by type | [Operators](../expressions/operators.md) |
| `-` unary | Defined negation for `Int64` and `Float64` operands | [Operators](../expressions/operators.md) |
| `\` | Invalid as a semantic binary operator in 0.0.3; `\=` does not exist | [Operators](../expressions/operators.md) |
| `+=` | Defined compound-assignment statement over an existing initialized assignable binding; inherits the frozen binary operator matrix | [Operators](../expressions/operators.md) / [Bindings and Assignment](../values/bindings-and-assignment.md) |
| `-=` | Defined compound-assignment statement; inherits the frozen binary operator matrix | [Operators](../expressions/operators.md) / [Bindings and Assignment](../values/bindings-and-assignment.md) |
| `*=` | Defined compound-assignment statement; inherits the frozen binary operator matrix | [Operators](../expressions/operators.md) / [Bindings and Assignment](../values/bindings-and-assignment.md) |
| `/=` | Defined compound-assignment statement; Int64 NotExec, Float64 executable | [Operators](../expressions/operators.md) / [Bindings and Assignment](../values/bindings-and-assignment.md) |
| `++` postfix | Defined statement-only increment; Int64 binding only; Unit result | [Bindings and Assignment](../values/bindings-and-assignment.md) / [Operators](../expressions/operators.md) |
| `--` postfix | Defined statement-only decrement; Int64 binding only; Unit result | [Bindings and Assignment](../values/bindings-and-assignment.md) / [Operators](../expressions/operators.md) |
| `++` prefix | Not part of the 0.0.3 surface — see [Reserved and Deferred Syntax](reserved-and-deferred-syntax.md) | [Operators](../expressions/operators.md) |
| `--` prefix | Not part of the 0.0.3 surface — see [Reserved and Deferred Syntax](reserved-and-deferred-syntax.md) | [Operators](../expressions/operators.md) |

`&&`, `||`, unary `!`, and `%` are not DualJ 0.0.3 operators. The `!` token exists only as a result-alternative role marker. Chained increment forms (`i++++`, `++i++`) are closed, not backlog features. See [Limitations and Deferred Syntax](reserved-and-deferred-syntax.md).

## Built-in type spellings

| Spelling | 0.0.3 role | Canonical reference |
|---|---|---|
| `Int64` | built-in Copy scalar type | [Built-in Types](../types/builtin-types.md) |
| `Float64` | built-in Copy scalar type | [Built-in Types](../types/builtin-types.md) |
| `Float32` | built-in Copy scalar type; no literal, produced by `approx.float32` | [Built-in Types](../types/builtin-types.md) |
| `Bool` | built-in Copy scalar type | [Built-in Types](../types/builtin-types.md) |
| `Rational` | built-in exact Copy type; classification-domain member | [Exact Classification](../types/exact-classification.md) |
| `Irrational` | built-in exact Copy type; classification-domain member | [Exact Classification](../types/exact-classification.md) |
| `TypeInfo` | built-in Copy typestate descriptor; produced only by `x.type()` | [Typestate Observation and Narrowing](../values/typestate-observation.md) |
| `String` | built-in Move type | [String](../types/string.md) |
| `VectorFloat64` | built-in Move type; no ordinary 0.0.3 source value constructor/literal | [Built-in Types](../types/builtin-types.md) |
| `Unit` | special flow/result type; not an ordinary bindable value type | [Built-in Types](../types/builtin-types.md) |

`Unclarified` is not a type spelling: it is an `istype(...)` pattern family only. See [Typestate Observation and Narrowing](../values/typestate-observation.md).

User-declared `struct` names are nominal type spellings. See [Structs](../types/structs.md).

## Statement and declaration forms

| Source form | Status | Canonical reference |
|---|---|---|
| `function f(...) -> ResultType ... end` | Defined | [Functions and Calls](../functions/functions-and-calls.md) |
| `function f(...) -> A ? E! ... end` | Defined closed result contract | [Function Result Alternatives](../functions/result-alternatives.md) |
| `handle f() ... case A value ... end` | Defined statement-only exhaustive handler | [Function Result Alternatives](../functions/result-alternatives.md) |
| `handle x ... case Rational r ... end` | Defined classification-binding elimination | [Function Result Alternatives](../functions/result-alternatives.md) / [Exact Classification](../types/exact-classification.md) |
| `struct S ... end` | Defined at program root | [Structs](../types/structs.md) |
| `if cond ... [elseif cond ...] [else ...] end` | Defined | [Conditional Statements](../statements/conditional-statements.md) |
| `while cond ... end` | Defined | [Iteration Statements](../statements/iteration-statements.md) |
| `while init; cond ... end` | Defined | [Iteration Statements](../statements/iteration-statements.md) |
| `for x in expr ... end` | Not-0.0.3 semantics | [Iteration Statements](../statements/iteration-statements.md) / [Limitations and Deferred Syntax](reserved-and-deferred-syntax.md) |
| `break` | Defined inside a loop | [Iteration Statements](../statements/iteration-statements.md) |
| `continue` | Defined inside a loop | [Iteration Statements](../statements/iteration-statements.md) |
| `return expr` | Defined subject to the established function-result rules | [Return Statements](../statements/return-statements.md) |
| `return` | Defined Unit return | [Return Statements](../statements/return-statements.md) |
| `discard expr` | Defined subject to discardability | [Discard Statements](../statements/discard-statements.md) |
| `discard ... end` | Defined subject to discardability; normal completion is Unit | [Discard Statements](../statements/discard-statements.md) |
| `T x [= expr]` | Defined typed declaration (type-first) | [Bindings and Assignment](../values/bindings-and-assignment.md) |
| `Rational ? Irrational x` | Defined persistent exact-classification declaration; declared domain `{Rational, Irrational}` | [Exact Classification](../types/exact-classification.md) |
| `T a, b [= expr], ...` | Defined multi-declarator declaration; one TypeExpr, independent BindingIds, left-to-right | [Bindings and Assignment](../values/bindings-and-assignment.md) |
| `x : T` | Invalid — removed pre-0.0.1 colon-typed declaration | [Reserved and Deferred Syntax](reserved-and-deferred-syntax.md) |
| `x = expr` | Defined first-binding / assignment / reinitialization form | [Bindings and Assignment](../values/bindings-and-assignment.md) |
| `x op= expr` | Defined compound-assignment statement (`+= -= *= /=`); existing initialized target only; Unit result | [Bindings and Assignment](../values/bindings-and-assignment.md) / [Operators](../expressions/operators.md) |
| `i++` / `i--` | Defined statement-only postfix increment/decrement; Int64 binding only; Unit result | [Bindings and Assignment](../values/bindings-and-assignment.md) / [Operators](../expressions/operators.md) |
| expression statement | Defined subject to the expression's validity | [Expressions](../expressions/expressions.md) |

## Expression forms

| Source form | Status | Canonical reference |
|---|---|---|
| non-Unit literal | Defined | [Literals](../types/literals.md) |
| `()` | Defined Unit literal | [Literals](../types/literals.md) |
| `name` | Defined binding read when the name resolves and has a current value | [Names and Scopes](../values/names-and-scopes.md) / [Bindings and Assignment](../values/bindings-and-assignment.md) |
| `f(args)` | Defined call form | [Functions and Calls](../functions/functions-and-calls.md) |
| `try f(args)` | Defined for exactly one callable boundary under the result-alternative rules | [Function Result Alternatives](../functions/result-alternatives.md) |
| `f(consuming name)` | Defined ownership-transfer acknowledgement form where required | [Parameters and `consuming`](../functions/parameters-and-consuming.md) |
| `S(field=expr, ...)` | Defined nominal construction form subject to declaration-order rules | [Structs](../types/structs.md) |
| `base.field` / `a.b.c` | Defined binding-rooted field access subject to field ownership rules | [Structs](../types/structs.md) |
| `(expr)` | Defined grouping | [Expressions](../expressions/expressions.md) |
| `-expr` | Defined unary minus for `Int64`/`Float64` | [Operators](../expressions/operators.md) |
| `lhs op rhs` | Defined when the operator/type pair is authorized | [Operators](../expressions/operators.md) |
| `$"...{expr}..."` | Defined interpolated String | [String](../types/string.md) |
| `x.type()` | Defined typestate observation over a persistent classification binding; produces `TypeInfo` | [Typestate Observation and Narrowing](../values/typestate-observation.md) |
| `x.istype(P)` | Defined static type-pattern predicate over a persistent classification binding; produces `Bool` | [Typestate Observation and Narrowing](../values/typestate-observation.md) |
| quantity occurrence | Defined or Not-0.0.3 depending on suffix form | [Quantity Symbols](../expressions/quantity-symbols.md) |

## Reverse lookup for common questions

| Question | Go to |
|---|---|
| Is this spelling reserved? | [Lexical Structure](../foundations/lexical-structure.md) |
| Is this operation valid for these types? | [Operators](../expressions/operators.md) |
| Does assignment Copy or Move? | [Ownership and Lifetime](../values/ownership-and-lifetime.md) |
| Why did a binding lose its value? | [Ownership and Lifetime](../values/ownership-and-lifetime.md) |
| Is `for` usable? | [Limitations and Deferred Syntax](reserved-and-deferred-syntax.md) |
| Why can `check` pass while `run` cannot execute? | [Status and Scope](../foundations/status-and-scope.md) |
| What does `main` mean to `dualj run`? | [`dualj` CLI](../../tool-reference/dualj-cli.md) |
| What do `print` / `println` mean? | [Standard Environment Output](../../standard-environment/output.md) |
| What can a `Rational ? Irrational` binding hold? | [Exact Classification](../types/exact-classification.md) |
| When does `if x.istype(...)` narrow? | [Typestate Observation and Narrowing](../values/typestate-observation.md) |
