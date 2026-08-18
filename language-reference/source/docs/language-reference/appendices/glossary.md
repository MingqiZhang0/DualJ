---
title: Glossary
applies_to: "0.0.1"
document_kind: language-reference-glossary
---

# Glossary

Applies to: **DualJ 0.0.1**

The glossary gives short programmer-facing definitions. A linked canonical reference page owns the full rule; glossary text does not create a second specification.

## A

### Analysis unavailable

A state in which the current semantic analysis cannot establish the required 0.0.1 semantics for a recognized form. It is distinct from **Invalid**: unavailable analysis does not certify a valid program. The stock tool reports this state separately from source-invalidity. See [Status and Scope](../foundations/status-and-scope.md).

### Argument

An expression supplied to a function call. Function arguments are evaluated left-to-right in DualJ 0.0.1. See [Functions and Calls](../functions/functions-and-calls.md) and [Parameters and `consuming`](../functions/parameters-and-consuming.md).

## B

### Binding

A source-level name associated with a fixed type and, when initialized, a current value. A binding may remain in scope without currently holding a value. See [Bindings and Assignment](../values/bindings-and-assignment.md).

### Bool

The built-in Copy type of the literals `true` and `false`, and the required condition type for `if` and `while`. See [Built-in Types](../types/builtin-types.md).

### Borrow

The default parameter-boundary behavior in which the caller retains ownership while the callee receives the permitted read access. Borrow does not transfer ownership. See [Parameters and `consuming`](../functions/parameters-and-consuming.md).

## C

### Call-site acknowledgement

The contextual `consuming` marker written on a caller-visible named argument when a transferring parameter requires the caller to acknowledge ownership transfer. The marker acknowledges the established parameter contract; it does not invent a transfer by itself. See [Parameters and `consuming`](../functions/parameters-and-consuming.md).

### Cleanup responsibility

The programmer-visible lifetime obligation associated with owning a Move value that requires cleanup. Internal ledgers, carriers, and runtime bookkeeping are not part of the language model. See [Ownership and Lifetime](../values/ownership-and-lifetime.md).

### consuming

A contextual spelling used in two source positions: to declare an ownership-transferring parameter and to acknowledge that transfer for a caller-visible named argument. It is not a globally reserved keyword. See [Parameters and `consuming`](../functions/parameters-and-consuming.md).

### Construction

Creation of a nominal Struct value by supplying named field clauses in declaration order. See [Structs](../types/structs.md).

### Copy

Type semantics in which a by-value Copy operation creates an independent value instance while the source binding keeps its current value. `Int64`, `Float64`, and `Bool` are Copy types; a Struct is Copy when all of its fields are Copy. See [Ownership and Lifetime](../values/ownership-and-lifetime.md).

### Current value

The value presently held by a binding. A binding can be in scope without a current value before initialization or after its Move/consume transfers that value away. See [Bindings and Assignment](../values/bindings-and-assignment.md).

## D

### `.duj` source

Source text in the DualJ language domain: the WHAT layer. The `.duj` filename suffix is a public convention rather than a language-semantic requirement enforced by the CLI. See [Status and Scope](../foundations/status-and-scope.md).

### Defined

A language-status label meaning the source form or semantic rule is part of DualJ 0.0.1. Defined does not imply that every type/variant is executable by the 0.0.1 Reference Engine. See [Status and Scope](../foundations/status-and-scope.md).

### Discard

A statement form that intentionally ignores an authorized produced result. DualJ provides both `discard expr` and `discard ... end`; the discarded result is still subject to discardability rules. See [Discard Statements](../statements/discard-statements.md).

### Discardability

The semantic property governing whether an explicitly produced result may be discarded. In 0.0.1, explicit discard is deliberately narrower than “any value can be ignored.” See [Discard Statements](../statements/discard-statements.md).

## E

### Entry

The callable selected by an execution product to start a program. In DualJ 0.0.1, `main` is an ordinary language-level function name; default root-`main` selection and entry eligibility belong to the Tool Reference. See [`dualj` CLI](../../tool-reference/dualj-cli.md).

### Explicit return

A `return expression` or bare `return` statement that exits a function directly, rather than producing its result through normal tail completion. See [Return Statements](../statements/return-statements.md).

### Executable

A Reference Engine capability label meaning that semantically valid uses of the described surface can be executed by the DualJ 0.0.1 Reference Engine. It is not a synonym for “valid DualJ.” See [Status and Scope](../foundations/status-and-scope.md).

## F

### Field

A named component declared by a Struct type. Field access in 0.0.1 is binding-rooted, and Move-typed field MoveOut is not defined. See [Structs](../types/structs.md).

### Field access

A binding-rooted expression such as `value.field` that reads a Struct field under the field ownership rules. See [Structs](../types/structs.md).

### Float64

The built-in Copy floating-point type produced by decimal literals with a required fractional part. See [Built-in Types](../types/builtin-types.md) and [Literals](../types/literals.md).

### First binding

The behavior of `x = expr` when no lexical binding named `x` already exists in the relevant scope: a new binding is established with the RHS type. This is distinct from assignment to an existing binding. See [Bindings and Assignment](../values/bindings-and-assignment.md).

### Function

A callable declared with `function`, a parameter list, a required `-> ResultType` annotation, a body, and `end`. See [Functions and Calls](../functions/functions-and-calls.md).

### Function result

The value or Unit outcome established by a function through its normal tail or explicit return behavior, subject to the function's result contract. See [Functions and Calls](../functions/functions-and-calls.md).

## I

### Invalid

A language-status label meaning the source violates an established DualJ 0.0.1 semantic rule. Invalid is distinct from Not-0.0.1 or analysis-unavailable forms. See [Status and Scope](../foundations/status-and-scope.md).

### Int64

The built-in Copy integer type produced by integer literals. Some syntactically valid integer literal digit strings are outside the 0.0.1 Reference Engine decode range. See [Built-in Types](../types/builtin-types.md) and [Literals](../types/literals.md).

## L

### Lexical scope

A source region that governs name visibility and the lifetime of bindings declared within it. See [Names and Scopes](../values/names-and-scopes.md).

### Literal

A source form that directly denotes a value or Unit outcome. DualJ 0.0.1 has integer, floating-point, Bool, String, and Unit literal families. See [Literals](../types/literals.md).

## M

### Move

Type semantics in which ownership of the same value instance transfers and the source binding loses its current value. Move is not Copy. `String` and `VectorFloat64` are Move types; a Struct is Move when any field is Move. See [Ownership and Lifetime](../values/ownership-and-lifetime.md).

### Moved-from

The state of a binding after its current Move value has transferred elsewhere. Reading the binding is invalid until it is reinitialized. See [Ownership and Lifetime](../values/ownership-and-lifetime.md).

### Mixed

A Reference Engine capability label used when executability depends on a type or variant of a Defined language surface. The owning page supplies the capability matrix. See [Status and Scope](../foundations/status-and-scope.md).

## N

### Nominal type

A user-declared Struct type whose identity comes from its declaration, rather than only from its field shape. See [Structs](../types/structs.md).

### Not-0.0.1

A language-status label for a source-visible or grammar-recognized form whose semantics are not part of DualJ 0.0.1. Parser recognition alone does not make a form a usable language feature. See [Status and Scope](../foundations/status-and-scope.md) and [Limitations and Deferred Syntax](reserved-and-deferred-syntax.md).

### NotExec

A Reference Engine capability label meaning that a program or operation may be valid DualJ while the 0.0.1 Reference Engine cannot execute the relevant surface. See [Status and Scope](../foundations/status-and-scope.md).

## O

### Overwrite

Assignment to an already initialized binding. For an owned Move value this may retire the old current value before the new one becomes current, according to the established ownership rules. See [Bindings and Assignment](../values/bindings-and-assignment.md).

### Operator

A source spelling that combines operands according to an authorized operator rule. Operator validity is type-specific, and language validity is distinct from Reference Engine executability. See [Operators](../expressions/operators.md).

### Ownership transfer

A change of ownership/authority over the same value instance, such as Move assignment or entry through a `consuming` parameter. Ownership transfer does not mean Copy. See [Ownership and Lifetime](../values/ownership-and-lifetime.md).

## P

### Parameter

A named function-boundary slot declared in a function header. Parameters require an established type for a valid 0.0.1 function contract. See [Functions and Calls](../functions/functions-and-calls.md).

## Q

### Quantity symbol

A catalog-backed source name introduced by a double-backslash command spelling such as `\\alpha`. Variable forms are Defined in 0.0.1; element/iteration suffix forms are grammar-recognized but Not-0.0.1. See [Quantity Symbols](../expressions/quantity-symbols.md).

## R

### Reference Engine

The execution engine used by the DualJ 0.0.1 toolchain to run the subset of valid DualJ that it can execute. Reference Engine capability is a separate dimension from language validity. See [Status and Scope](../foundations/status-and-scope.md).

### Reinitialization

Assignment that gives a new current value to an existing binding that presently has none, for example after Move/consume or after an uninitialized declaration. See [Bindings and Assignment](../values/bindings-and-assignment.md).

### Result

A semantic value or Unit outcome produced by an expression, statement, or function according to its context. Function tail results and explicit returns are defined in [Functions and Calls](../functions/functions-and-calls.md).

## S

### Source-valid

Informal shorthand for a source program that satisfies the established DualJ semantic validity rules. Source-valid does not imply Reference Engine executability.

### Shadowing

Declaration of an inner-scope binding whose name matches a binding in an outer scope. Same-scope duplicate declaration is a different case and is invalid. See [Names and Scopes](../values/names-and-scopes.md).

### Standard Environment

Canonical source-visible host-provided facilities that are not language grammar. DualJ 0.0.1 provides `println` and `println_int` as Standard Environment callables. See [Standard Environment](../../standard-environment/README.md).

### String

The built-in immutable UTF-8 Move type produced by String literals. DualJ 0.0.1 defines ownership movement and borrowing for String but no String binary operators. See [String](../types/string.md).

### Struct

A nominal aggregate type declared with `struct`. Its field types determine whether the Struct is Copy or Move. See [Structs](../types/structs.md).

## T

### Tail result

The normal result of the last statement in a function body, used as the function's result when the body completes normally and the result contract permits it. See [Functions and Calls](../functions/functions-and-calls.md).

### Tool Reference

Documentation for the `dualj` command-line product behavior, including `check`, `run`, entry selection, exit codes, file loading, and timing. Tool behavior is deliberately separate from `.duj` language semantics. See [Tool Reference](../../tool-reference/README.md).

## U

### Unit

The special flow/result type represented by `()`. In DualJ 0.0.1 it is not an ordinary bindable value type. See [Built-in Types](../types/builtin-types.md) and [Literals](../types/literals.md).

### Uninitialized binding

An existing binding that has a type but does not yet have a current value. Reading it is invalid until initialization/reinitialization establishes a value. See [Bindings and Assignment](../values/bindings-and-assignment.md).

## V

### Value

A semantic program value. Values are conceptually distinct from the source bindings that may currently refer to or own them. See [Ownership and Lifetime](../values/ownership-and-lifetime.md).

### Value instance

The semantic identity tracked across ownership movement. Move preserves the same value instance; Copy creates an independent value instance. See [Ownership and Lifetime](../values/ownership-and-lifetime.md).

### VectorFloat64

A built-in Move type present in the 0.0.1 type system. Ordinary 0.0.1 source provides no literal or constructor that directly produces a VectorFloat64 value. See [Built-in Types](../types/builtin-types.md).

## See also

- [Syntax Index](syntax-index.md)
- [Limitations and Deferred Syntax](reserved-and-deferred-syntax.md)
- [Status and Scope](../foundations/status-and-scope.md)
