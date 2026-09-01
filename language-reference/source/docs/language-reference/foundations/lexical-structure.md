---
title: Lexical Structure
applies_to: "0.0.3"
document_kind: language-reference
surface_ids: [L1, L2, L3, L4, L5, L9, L11a, L11b, L11c, L13, L14]
---

# Lexical Structure

Applies to: **DualJ 0.0.3**

## Source text and whitespace

DualJ source is read as bytes. Space, tab, and carriage return are whitespace. Newline is a statement separator in ordinary statement lists.

In ordinary statement lists, `;` can also act as a separator. Some productions assign `;` a specific role. In an initialized `while` header,

```duj
while i = 0; i < 10
    i = i + 1
end
```

`the ;` separates the initializer and condition and cannot be replaced by a newline without changing the parse.

## Comments

A `#` starts a line comment and extends to the end of the physical line.

```duj
# comment
message = "# is data inside this String"
```

DualJ 0.0.3 has no block-comment syntax.

## Identifiers

Identifiers match:

```text
[A-Za-z_][A-Za-z0-9_]*
```

Identifiers are ASCII and case-sensitive.

A lone `_` is tokenized separately and is not a general-purpose identifier. It is used in quantity suffix syntax.

## Globally reserved keywords

The eighteen globally reserved lowercase keywords are:

```text
function end if else elseif return discard handle case try for in while break continue true false struct
```

Capitalized variants such as `Function` or `IF` are ordinary identifiers.

`for` and `in` are reserved even though usable for-loop semantics are not part of 0.0.3. See [Limitations and Deferred Syntax](../appendices/reserved-and-deferred-syntax.md).

## Contextual spellings

### `consuming`

`consuming` is not globally reserved. It is interpreted specially only as:

- a function-parameter modifier; or
- a call-site ownership-transfer acknowledgement.

Elsewhere it is an ordinary identifier.

### `Unit`

`Unit` is not a keyword. It is interpreted as the Unit type spelling in type positions and can otherwise be used as an ordinary identifier.

`result` is not a keyword. It is an ordinary identifier in every identifier position. The exhaustive result-protocol statement is introduced by the reserved keyword `handle`.

## Number tokens

An integer literal is one or more decimal digits, with `_` permitted as a separator between digits (`1_000_000`). Leading zeros are legal and have no special radix meaning.

A floating-point literal is decimal digits with an optional fractional part and an optional exponent; when a `.` is present, digits are required on both sides of it. The exponent marker accepts both lowercase `e` and uppercase `E` (`1e5`, `1E5`):

```text
12.5
0.25
1e5
2.5e-4
```

The following are not floating-point literal forms in 0.0.3:

```text
1.
.5
1e
1e+
```

There is no hexadecimal, binary, or octal syntax in 0.0.3.

## String tokenization

String literals use double quotes and must remain on one physical line.

Recognized escapes are:

```text
\n
\t
\"
\\
```

Unknown escapes, a raw newline inside the quotes, malformed UTF-8, and unterminated literals are invalid.

The literal payload must be valid UTF-8. No normalization rule is applied.

An interpolated String is opened by `$"` and closed by `"`. It may contain interpolation holes `{expression}`; the same single-line, escape, and UTF-8 rules apply. See [String](../types/string.md) for interpolation semantics.

See [String](../types/string.md) for value semantics.

## Quantity spellings

A backslash run beginning with two backslashes introduces a quantity-symbol candidate:

```text
\\alpha
\\alpha_{1}
\\alpha_[1]
\\alpha_(1)
```

The first two are quantity-variable forms. Element and iteration references are grammar-recognized but are not part of the established 0.0.3 semantics.

A single `\` is tokenized as `LeftDivide`, but no operator semantics are authorized for it in 0.0.3.

See [Quantity Symbols](../expressions/quantity-symbols.md).

## Punctuation and operator tokens

Source-visible punctuation/tokens include:

```text
( ) { } [ ] _ , : ; -> = + - * / \ < <= > >= == != . ? !
+= -= *= /= ++ --
```

`[ ] _` are used by quantity suffix forms. `{` and `}` delimit the interpolation holes of an interpolated String (see [String](../types/string.md)). `.` is Struct field access and introduces the dedicated typestate-observation forms `x.type()` and `x.istype(...)` on a classification binding. `=` is statement-level assignment, not an expression operator.

`+= -= *= /=` are the compound-assignment token family and `++` / `--` the postfix increment/decrement tokens. They are single longest-match tokens: `x+=1` and `x += 1` produce the same compound token, while `x + = 1` does not. See [Operators](../expressions/operators.md).

The `:` token remains tokenized but no production accepts it: the pre-0.0.1 colon-typed declaration spelling (`name : Type`) is removed source and reports a dedicated invalid-syntax diagnostic wherever a declaration, parameter, or struct field is expected.

`?` connects alternatives in function result contracts and separates the two class spellings in a persistent exact-classification declaration (`Rational ? Irrational x`). It is not accepted by ordinary TypeExpr positions. `!` marks the ERROR role only on result alternatives and exact case selectors; it is not a unary operator.

Tokens such as `&&`, `||`, `%`, `&`, and `|` are not part of the 0.0.3 token set.
