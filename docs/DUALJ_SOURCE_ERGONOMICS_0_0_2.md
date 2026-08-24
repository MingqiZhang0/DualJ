# DualJ 0.0.2 Source Ergonomics

This document is the current 0.0.2 source-surface delta over the frozen DualJ
0.0.1 Language Reference snapshot in `language-reference/`. It does not rewrite
the historical 0.0.1 reference.

## Parenthesized layout

Every physical LF remains a scanner token and remains a statement separator
outside approved ordinary parentheses. The parser treats LF as soft only in:

1. function parameter lists;
2. call argument lists;
3. nominal-construction initializer lists;
4. grouping parentheses.

Comments and blank physical lines work in those contexts because their LF
tokens are retained. Semicolons are never soft. Quantity iteration suffixes
such as `\\alpha_(1)` keep their byte-touching rules and do not use this
continuation behavior.

Multiline parameter, argument, and nonempty construction-initializer lists may
have one trailing comma. It creates no phantom entry. Single-line lists do not
use a canonical trailing comma.

```duj
function add(
    Float64 lhs,
    Float64 rhs,
) -> Float64
    lhs + rhs
end

Point point = Point(
    x = add(
        1.0,
        2.0,
    ),
    y = 3.0,
)
```

A newline outside one of the four contexts never turns `f` followed by `(x)`
into a call.

## Operators

The comparison level is:

```text
comparison := additive (("<" | "<=" | ">" | ">=") additive)*
```

`>` and `>=` have exactly the same operand legality, engine capability, and
evaluation-order authority as `<` and `<=`. Their AST children remain
`[lhs, rhs]`; the compiler never swaps operands. Source authors may choose the
obviously equivalent orientation for a literal threshold and a simple value,
but that readability choice creates no authority to reorder arbitrary
expressions. Float64 execution uses direct IEEE `>` and `>=`, never logical
negation of another comparison, so NaN remains unordered.

Prefix negation is a true unary expression:

```text
unary          := "-" unary | postfix
multiplicative := unary (("*" | "/" | "\\") unary)*
```

The authorized Source Ergonomics domain is only `Int64` and `Float64`.
`Rational`, `Irrational`, and `Float32` unary arithmetic remain outside this
campaign. Int64 negation uses UB-free two's-complement wrapping, including the
minimum value. Float64 negation changes the IEEE sign directly, including
signed zero, infinities, and NaNs. `i--` remains postfix decrement; `--i`
remains invalid.

## Numeric spelling

The scanner grammar is:

```text
digits   := digit (digit | "_" digit)*
exponent := ("e" | "E") ("+" | "-")? digits
integer  := digits
float    := digits "." digits exponent? | digits exponent
```

Examples include `1e5`, `1E5`, `1e+5`, `2.5e-4`, `1_000`,
`0.000_001`, and `1.0e-1_000`. Lowercase `e` is canonical.

An underscore is valid only between two digits in the same component.
`1000_`, `1__000`, `1._0`, and `1e_5` are malformed numeric literals.
`_1000` remains an identifier.

Raw token text and span remain authoritative. Every retained-spelling numeric
consumer uses the shared normalized decode view from
`DualJ/Source/NumericLiteral.h`, including ReferenceProgramPreparation and
ExactSqrtIntrinsic. Normalization removes separators only for decoding and
never mutates the source evidence.

## Conditional spelling

`elseif` is reserved source spelling. It projects to the existing semantic
shape of an `else` sequence containing one nested `If`; there is no independent
control-flow node.

```duj
if value < 0
    -1
elseif value == 0
    0
else
    1
end
```

`else-if` remains invalid.

## Canonical source style

Canonical 0.0.2 source uses:

- four spaces per indentation level and no tabs;
- the inspected value on the left of a simple literal threshold comparison,
  such as `temperature > 0.5` rather than `0.5 < temperature`;
- `elseif` when an `else` branch consists solely of the next `if` in the
  same logical chain;
- true unary spelling for negative Int64 and Float64 literals, such as `-50`
  and `-2.5`;
- an approximate 100-column target;
- one item per line in a multiline parenthesized list;
- a trailing comma in multiline parameter, argument, and construction lists;
- no trailing comma added to a canonical single-line list;
- lowercase `e` in canonical scientific notation;
- parentheses around multiline arithmetic;
- the binary operator at the beginning of each arithmetic continuation line.

For example:

```duj
Int64 momentumSquared = (
    momentumX * momentumX
    + momentumY * momentumY
)
```

```duj
if temperature > 0.5
    print("#")
elseif temperature > 0.15
    print("O")
else
    print(" ")
end
```

Comparison orientation is a source-readability rule only. It does not permit
swapping calls, mutations, ownership-sensitive operands, or other expressions
whose evaluation order may be observable. Similarly, `0.0 - expression` is
not mechanically interchangeable with `-expression`: Float64 signed-zero
behavior must remain exact.

The column count is a target, not a semantic limit. A String or interpolated
String literal that cannot be split without changing program bytes may exceed
it. No `dualj fmt` command is introduced by this campaign; these rules are the
authority that a future formatter must follow, and the tracked-source audit is
the current conformance record.

## Deferred surface

This delta does not add `&&`, `||`, unary logical `!`, `%`, `^`, ternary
expressions, chained-comparison semantics, indexing, slicing, methods,
additional interpolation forms, default or named ordinary arguments, modules,
imports, generics, lambdas, or continuation outside approved parentheses.

The complete tracked-source classification is recorded in
`docs/research/SOURCE_ERGONOMICS_TRACKED_SOURCE_AUDIT.md`.
The follow-up adoption disposition is recorded in
`docs/research/MODERN_SOURCE_ADOPTION_AUDIT.md`.
