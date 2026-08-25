# Gate D: persistent exact-classification binding (DualJ 0.0.2)

Status: FROZEN (D0–D7 complete). This document is the 0.0.2-facing
semantic record of the Gate D feature. It changes no frozen 0.0.1 or
N1.x document; it builds on the numeric classification fork authority
(N1–N1.5.1) exactly as ratified.

## 1. What the feature is

```duj
Rational ? Irrational x
```

declares ONE persistent binding whose **declared domain** is exactly
`{Rational, Irrational}`. The reverse spelling `Irrational ? Rational x`
is accepted and canonicalizes to the SAME declared domain (canonical
presentation order: Rational, Irrational).

This is a **dedicated contextual declaration form**. It is NOT a general
union type:

- there is no `TypeExpr ? TypeExpr` grammar — statement-level `?` is
  consumed only by the dedicated declaration routine; `A ? B` never
  enters expression position;
- `Rational ? Rational x`, `Irrational ? Irrational x`, and arbitrary
  domains such as `Int64 ? Float64 x` are structural source errors;
- no Optional, no nullable value, no third runtime numeric type, no
  general sum type is introduced;
- `type()` / `istype()` are NOT part of this gate (later gates); the
  architecture keeps the declared domain statically available while the
  runtime slot may be Empty, so those gates remain possible;
- Float32 behavior is unchanged.

## 2. State model

A persistent classification binding has three logical slot states,
**U / Q / I — which are NOT RuntimeValue variants**:

- **U**: the runtime slot is `Empty`. There is NO RuntimeValueInstance.
  U is not null, not `Optional.None`, not a RuntimeValue, not printable,
  and not a third numeric classification. Reading a binding that is
  still U is rejected through the ordinary uninitialized-binding
  authority (source semantics: `UseOfUninitializedBinding`).
- **Q**: the slot is `PresentOwned(v)` with `store.typeOf(v) == Rational`.
- **I**: the slot is `PresentOwned(v)` with `store.typeOf(v) == Irrational`.

The declared domain lives in binding/slot metadata (lexical binding
fact, preparation slot domain). The current active state lives in
`Empty / PresentOwned(value)` **plus `store.typeOf(value)`**. No Q/I tag
is ever stored beside a value, so an impossible combination such as
"slot says Rational but payload is Irrational" is structurally
unrepresentable — there is one authoritative declared-domain fact and
one authoritative current runtime value state.

## 3. Legal transitions and transactional assignment

Ordinary successful assignments perform:

```
U -> Q   U -> I   Q -> Q   Q -> I   I -> I   I -> Q
```

There is NO ordinary `Q -> U` or `I -> U`; U is introduced only by
beginning a new lexical lifetime for the declaration (every re-entry of
a loop body, branch, or handle case body starts Empty again — the D0
generic loop-local lifetime authority discharges the slot at the loop
back-edge / continue / break exit).

Assignment is transactional:

1. the RHS is fully evaluated;
2. its exact class is validated against the declared domain;
3. the new owned value/identity is prepared;
4. only then is the slot state committed;
5. the old owned value is retired as the commit lands, under the frozen
   ownership rules.

If RHS evaluation fails (e.g. an ERROR alternative through `try`), the
outcome propagates WITHOUT touching the destination slot: the old value
remains, identical in value and class. Static rejection (class outside
the domain) means the program never runs.

Exact immutable Copy semantics are preserved: assignment from another
binding mints a FRESH ValueInstance identity sharing the SAME immutable
exact payload, exactly as the frozen identity rules require.

## 4. Reads never narrow

Reading a persistent binding denotes the persistent
`{Rational, Irrational}` classification — the SAME unresolved-outcome
shape as a numeric classification fork. There is no flow narrowing.
Consequences:

- `handle x case Rational r … case Irrational i … end` is the canonical
  elimination; the selected case is derived from the authoritative
  runtime value type at run time;
- ordinary contexts (ordinary declarations, ordinary assignments,
  arithmetic operands, print/interpolation) reject the read exactly as
  they reject any unresolved fork;
- a function declaring `-> Rational ? Irrational` may forward the read
  through the frozen direct-forwarding law.

## 5. Target-domain absorption of unresolved forks (D3)

An unresolved exact classification fork (e.g. `sqrt(2) * sqrt(3)`, whose
Irrational * Irrational operation is classified `Irrational ? Rational`
by the NumericClassificationAuthority) may initialize or assign to a
persistent binding IF AND ONLY IF the binding's declared domain is
exactly `{Rational, Irrational}`. The target domain is the contextual
authority that permits absorption; the runtime commits the actual class
(`sqrt(2)*sqrt(2)` is exactly 2 — Rational; `sqrt(2)*sqrt(3)` is exactly
sqrt(6) — Irrational).

Ordinary contexts that rejected unresolved forks before Gate D CONTINUE
to reject them unchanged: the expected type of an ordinary declaration
must not filter a fork, and no global weakening of the fork rule was
introduced. No exact classification was reimplemented in the parser or
the runtime slot; the existing unresolved-outcome machinery is the only
fork authority.

## 6. Backend / readiness boundaries (D6)

- The reference check path supports Gate D in every configuration.
- Reference EXECUTION supports Gate D only with the optional
  FLINT-backed exact algebraic backend (`DUALJ_EXACT_ALGEBRAIC_BACKEND`).
- Without that backend, the same programs are Valid but explicitly NOT
  READY: the preparation support gate fails closed with the stable
  reason `UnsupportedRuntimeType` ("valid source, but reference engine
  cannot execute this entry"). Gate D is never silently lowered, the
  declared domain is never erased to an ordinary Rational/Irrational,
  and Empty is never lowered as null.
- No compiled/MLIR backend claims `.duj` source execution today (the
  `dualj` tool has exactly the check/run reference modes), so no false
  backend support claim exists.
- Ordinary already-supported programs are ready exactly as before.

## 7. Demonstration

`examples/exact_classification_domain.duj` (tracked) demonstrates:
declaration in U, first Rational assignment, reassignment to Irrational,
reassignment back to Rational, and one contextual unresolved-fork
absorption — printing `rational: 2`, `irrational: sqrt(2)`,
`rational: 3`, `irrational: sqrt(6)`.

## 8. Implementation authority map

- Syntax: `SourceSyntaxKind::ExactClassDeclaration` (both class spelling
  evidences + ordinary declarator list; canonical text).
- Lexical resolution: ordinary `ExplicitVariable` bindings per
  declarator under the frozen left-to-right declaration law.
- Declared-domain metadata: `semantics::DeclaredExactClassDomain` tag on
  the semantic binding facts, the flow arena's slot-static binding info,
  and the preparation slot domain (`slotDeclaredDomains`). The single
  `type` field of such a binding holds only the canonical first member
  as a path-invariant join key — never a value-type authority.
- Assignment/initialization authority: the producer lane's
  `applyCanonicalAssignment` domain branch and the D3 absorb lane; the
  flow lane mirrors the ONE domain commit shape.
- Runtime: generic `Empty / PresentOwned` slots; the executor absorbs a
  fork outcome into a declared-domain slot only when the committed
  store type is a NORMAL domain member; every other outcome propagates
  untouched.
- Lifetime: the D0 generic loop-local discharge covers these
  declarations like any other (`collectLoopLocals` traverses executable
  child regions, including handle case bodies).

## 9. Validation record

- `check-dualj-exact-class-domain-execution` (backend-ON): 80
  assertions covering the D2 transition matrix, D3 absorption both
  classes, D4 ownership/cleanup stress, D5 full lifetime matrix.
- Lit: positive execution (exact-backend), not-ready boundary
  (no-exact-backend, stable `UnsupportedRuntimeType`), structural
  rejections (duplicate/arbitrary domain, read-before-assignment,
  out-of-domain assignment), and unchanged ordinary-context fork
  rejections.
- Full matrices: Debug (backend OFF) 51/51; flint (backend ON) 57/57.
- Tracked corpus: 136 + 1 (this example) = 137 classified with zero
  timeout/crash; all pre-Gate-D entries behavior-identical.
