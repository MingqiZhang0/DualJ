# DualJ MIG-R0
# MATLAB / Julia → DualJ Verified Migration Constitution

> **Project:** DualJ  
> **Track:** MIG — Scientific Software Migration  
> **Gate:** MIG-R0 — Migration Constitution  
> **Status:** Research constitution / architecture baseline / **NOT production authorization**  
> **Date:** 2026-08-15  
> **Primary targets:** MATLAB scientific applications, Julia scientific applications  
> **Primary outputs:** authoritative `.duj`, optional `suggested.policy`, migration evidence, source maps, foreign-boundary manifests, validation artifacts  
> **Relationship to current compiler roadmap:** Parallel research track. **Must not interrupt the current Struct / source-semantics implementation path.**  
> **Core positioning:** *Preserve scientific semantics, not source syntax.*  
> **Core product principle:** *Migration is evidence-producing compilation.*

---

# 0. Executive Decision

DualJ should eventually provide first-class migration from MATLAB and Julia.

This must **not** be designed as a conventional source-to-source transpiler whose success criterion is merely:

```text
"the output compiles"
```

and it must not be designed as an AI rewriting assistant whose success criterion is:

```text
"the generated code looks plausible"
```

The long-term DualJ migration system should instead be a **verified / evidence-producing migration compiler** whose job is:

```text
existing scientific program
    ↓
capture the actual source-language semantic environment
    ↓
identify the reachable scientific program
    ↓
preserve application semantics in .duj
    ↓
separate optional execution strategy into AUTO / suggested.policy
    ↓
prove, guard, dynamically validate, retain foreign, or explicitly refuse
    ↓
produce a machine-readable and human-readable migration certificate
```

The decisive objective is not:

> “Convert the highest percentage of lines.”

It is:

> **Move as much scientific computation as possible into DualJ without silently changing what the computation means.**

The migration compiler must be allowed to refuse a conversion when it cannot justify semantic preservation.

A result with:

```text
65% statically justified
20% specialization-scoped
10% retained as foreign islands
5% manual
```

is preferable to a nominally “100% converted” project whose numerical, aliasing, dispatch, random-stream, or parallel semantics have silently changed.

---

# 1. Why This Track Exists

DualJ is intended to be approachable to MATLAB and Julia users while retaining deeper safety, performance and systems-programming capabilities.

That creates a product reality:

```text
new scientific language
        +
existing laboratory codebase
        =
migration cost
```

For an established research group, the strongest competitor to DualJ may not be MATLAB, Julia, C++, Python, or Fortran as languages.

It may simply be:

> **“We already have ten years of working code.”**

A rewrite-only adoption model creates simultaneous risks:

- loss of trusted numerical behavior;
- loss of obscure edge-case handling;
- reimplementation of custom data-processing conventions;
- loss of compatibility with instrument pipelines;
- disruption of papers and ongoing experiments;
- retraining costs;
- loss of old MEX / package / toolbox dependencies;
- uncertainty about whether changed results are discoveries or migration bugs;
- difficulty validating a complete rewrite before abandoning the old stack.

Therefore DualJ should be designed as a **low-risk migration target**, not merely a new language that asks users to start over.

---

# 2. Internal DualJ Authority Basis

This migration constitution inherits the current DualJ architectural rules.

## 2.1 `.duj` owns WHAT

`.duj` is the sole application-semantic authority.

It owns, where applicable:

- mathematical formulae;
- application-visible control flow;
- data meaning;
- object/value identity;
- Copy / Move semantics;
- mutation semantics;
- alias-visible behavior;
- errors and exceptional behavior;
- numerical semantics and approximation authority;
- explicit concurrency semantics when concurrency changes observable behavior;
- I/O semantics;
- resource semantics;
- application-visible state transitions.

## 2.2 `.policy` owns HOW only

`.policy` may control execution strategy such as:

- CPU / GPU placement;
- thread / block / warp mapping;
- SIMD;
- tiling;
- unrolling;
- fusion / fission;
- prefetch;
- cache strategy;
- NUMA placement;
- memory space;
- physical layout;
- transfer scheduling;
- buffer reuse;
- specialization choices;
- implementation-variant selection;
- autotuning/search.

But `.policy` must not become a second copy of the scientific program.

Therefore:

```text
source-language application semantics
            ↓
           .duj

source-language execution hints / opportunities
            ↓
AUTO facts and optional suggested.policy
```

Never:

```text
half the algorithm → .duj
half the algorithm → .policy
```

## 2.3 AUTO remains complete

A migrated `.duj` program must remain semantically complete with no policy file.

`suggested.policy` is optional.

Deleting it must not remove scientific meaning or correctness.

## 2.4 Migration is not permission to weaken DualJ

The migration system must adapt source programs to DualJ.

It must not weaken:

- DualJ ownership;
- alias rules;
- lifetime;
- numerical contracts;
- error discipline;
- policy verification;
- source semantic authority;

merely to obtain a higher migration percentage.

---

# 3. Product Thesis

The long-term adoption proposition should become:

> **Bring your existing MATLAB or Julia scientific project. DualJ first tells you what it can preserve, what requires assumptions, what can remain foreign, and what needs human attention. You migrate incrementally instead of performing a big-bang rewrite.**

This changes the adoption equation from:

```text
trust new language
+ rewrite project
+ revalidate science
+ rebuild ecosystem
+ train team
```

to:

```text
analyze old project
+ lock its semantic environment
+ migrate justified regions
+ retain difficult regions
+ compare new and old execution
+ shrink legacy islands over time
```

---

# 4. Hard Non-Goals

## 4.1 No universal “100% automatic conversion” promise

Complete MATLAB and Julia contain semantics that may depend on:

- runtime type evolution;
- workspace state;
- dynamic name resolution;
- `eval`-like behavior;
- generated code;
- dynamic package state;
- foreign libraries;
- runtime method definitions;
- custom array protocols;
- observable device types;
- unsafe assumptions;
- numerical implementation details.

A trustworthy system must sometimes say **no**.

## 4.2 No syntax-only transpilation architecture

The architecture must not be:

```text
MATLAB AST → text rewrite → .duj AST
```

or:

```text
Julia AST → pretty-printer rules → .duj AST
```

Textual similarity is not semantic equivalence.

## 4.3 No AI as correctness authority

AI may explain, propose refactorings, suggest library mappings, summarize source behavior and generate candidate code.

AI may **not** upgrade:

```text
"I think these programs are equivalent"
```

into:

```text
PROVEN
```

## 4.4 No silent numerical tolerance invention

The migration tool may never choose a tolerance merely because outputs are “close.”

Tolerance must come from source semantics, explicit scientific specification, an existing test/contract, a DualJ numeric contract, or explicit user approval.

## 4.5 No mandatory policy generation

AUTO must remain the default.

## 4.6 No big-bang migration requirement

Mixed-language projects are a supported migration state.

## 4.7 No false precision in migration percentages

Line-count conversion percentages are not semantic evidence.

---

# 5. Core Terminology

## 5.1 Source Semantic Capsule (SSC)

A versioned capture of source-language environment facts required to interpret the program.

## 5.2 Migration Semantic IR (MSIR)

A migration-only intermediate representation that normalizes MATLAB / Julia semantic facts before `.duj` emission.

MSIR is **not** a new `.duj` primitive.

## 5.3 Migration Claim

A statement that a source region and a DualJ region preserve an explicitly defined observable behavior over an explicitly defined domain.

## 5.4 Migration Domain

The environment/type/shape/version/input/dispatch assumptions under which a claim is valid.

## 5.5 Foreign Island

A region that remains executed by MATLAB, Julia, or another foreign runtime while the surrounding application migrates to DualJ.

## 5.6 Migration Certificate

A structured report containing source environment, domains, evidence, guards, foreign regions, numerical/RNG/concurrency facts and validation evidence.

## 5.7 Semantic Compatibility Catalog

A versioned database mapping source-library operations to DualJ semantic contracts, not merely function names.

---

# 6. Top-Level Architecture

```text
                         SOURCE PROJECT
                    MATLAB         JULIA
                       │              │
                       └──────┬───────┘
                              ▼
                  ┌────────────────────────┐
                  │  SOURCE ENV CAPTURE    │
                  │  Source Semantic       │
                  │  Capsule               │
                  └───────────┬────────────┘
                              ▼
                  ┌────────────────────────┐
                  │ LANGUAGE FRONTEND      │
                  │ parse / resolve /      │
                  │ lower / specialize     │
                  └───────────┬────────────┘
                              ▼
                  ┌────────────────────────┐
                  │ MIGRATION SEMANTIC IR  │
                  │ MSIR                   │
                  └───────────┬────────────┘
                              │
          ┌───────────────────┼────────────────────┐
          ▼                   ▼                    ▼
  Static migration      Guard/specialize      Foreign/manual
          │                   │                    │
          └───────────────────┼────────────────────┘
                              ▼
                         program.duj
                              │
              ┌───────────────┴───────────────┐
              ▼                               ▼
        DualJ verifier                Migration validator
                                              │
                                   static / symbolic / dynamic
                                              │
                                              ▼
                                   Migration Certificate

                              optional:
                                  │
                                  ▼
                          Policy Opportunity IR
                                  │
                                  ▼
                          suggested.policy
```

---

# 7. Source Semantic Capsule

A `.m` or `.jl` file alone is often not sufficient to define a reproducible migration source.

The migration system must capture the environment needed to understand the program.

---

# 8. MATLAB Source Semantic Capsule

A MATLAB SSC should record, as applicable:

```text
MATLAB release
platform / architecture when semantically relevant
project root
current folder
MATLAB path
entry-point functions
input classes
input shapes
variable-size bounds
real / complex properties
sparse / dense properties
workspace assumptions
global variables
persistent state
function handles
class definitions
value-vs-handle class facts
toolbox / add-on dependencies
MEX dependencies
MAT-file / data dependencies
parallel-pool assumptions
RNG generator/state assumptions
GPU observability
file-system dependencies
environment variables
dynamic function resolution
eval/evalc/assignin/evalin usage
```

MATLAB name resolution may depend on variables, imports, local functions, folders, path state, and class dispatch.

Scripts may interact with base or caller workspaces.

Therefore source text alone is insufficient evidence in these cases.

---

# 9. Julia Source Semantic Capsule

A Julia SSC should record:

```text
Julia version
Project.toml
Manifest.toml / versioned Manifest
LOAD_PATH / active environment
package UUIDs
package versions
extensions / weak dependencies where relevant
entry points
concrete entry signatures
reachable method closure
world age / method table snapshot where relevant
macro expansion environment
generated-function specialization facts
global variables / const status
module structure
foreign C/Fortran libraries
preferences / artifacts when semantically relevant
RNG type/state
task/thread assumptions
custom AbstractArray types
BroadcastStyle/custom broadcast behavior
custom indexing behavior
I/O/data dependencies
eval / runtime method definition
```

---

# 10. Julia Application Migration ≠ Library Migration

These must be separate product modes.

## Application migration

```text
specific Julia project
+ fixed environment
+ entry points
+ concrete or bounded input domain
        ↓
reachable specialized application
        ↓
DualJ
```

This is an early serious target.

## Library migration

```text
open-world reusable Julia package
supporting future downstream types/methods/extensions
```

This is substantially harder and must not be overpromised.

---

# 11. Julia Should Use Compiler-Level Evidence

The Julia frontend should prefer semantic information from Julia itself:

- parsed AST;
- macro-expanded AST;
- lowered IR;
- inferred/typed code;
- method resolution;
- concrete specialization;
- world information.

Conceptually:

```text
Julia source
   ↓
macro expansion
   ↓
lowering
   ↓
dispatch/type specialization
   ↓
MSIR
```

This is particularly important for macros and generated functions.

---

# 12. Migration Semantic IR (MSIR)

MSIR should capture:

```text
source identity
source spans
source environment identity
value identity model
types / type constraints
shape / rank / bounds
complexity / sparsity
alias relationships
mutation
copy semantics
indexing semantics
array/broadcast semantics
call target / dispatch evidence
control flow
loops
reductions
ordering constraints
concurrency independence
errors/exceptions
I/O
filesystem effects
global/workspace state
RNG stream identity
numerical contract
approximation permissions
foreign calls
device observability
resource lifetime
```

MSIR must preserve uncertainty explicitly:

```text
alias:
    exact_same
    distinct
    may_alias
    unknown
```

Never infer independence simply because the source uses two different names.

---

# 13. Evidence Lattice

Recommended initial model:

| Code | Name | Meaning |
|---|---|---|
| **P** | Proven Static | Translation is statically justified over the stated domain |
| **G** | Proven with Guard | Static justification holds when explicit runtime guards succeed |
| **S** | Specialized | Valid for a frozen source environment, type/shape/dispatch domain |
| **D** | Dynamically Checked | Differential/property tests support the claim, but this is not proof |
| **F** | Foreign | Source implementation remains authoritative at runtime |
| **M** | Manual Required | No trustworthy automatic mapping is available |

`F` is a legitimate migration state, not a failure.

---

# 14. Evidence Composition

Evidence is compositional.

Example:

```text
function solve()

    local algebra       P
    FFT mapping         P
    ODE mapping         S
    legacy MEX          F
```

The function must not be reported as fully `P`.

The certificate should retain a structured dependency/evidence tree.

---

# 15. What Goes to `.duj`

Normally:

- formulas;
- algorithmic branches;
- convergence/stopping conditions;
- mathematical reduction definitions;
- scientific shape-dependent behavior;
- array indexing meaning;
- alias-visible behavior;
- mutation;
- data-model meaning;
- source-defined error behavior;
- RNG/distribution semantics where observable;
- numerical expectations;
- ordering guarantees;
- correctness-critical dependencies;
- explicit concurrency guarantees when observable;
- safe/unsafe assumptions that affect correctness.

---

# 16. What May Become Policy Opportunity

Only after proving it is execution strategy rather than application meaning:

```text
CPU vs GPU
thread count
warp/block mapping
SIMD width
vectorization strategy
tile size
memory placement
AoS / SoA
alignment
NUMA
prefetch
kernel fusion
buffer reuse
transfer scheduling
specialization choice
autotuning objective
```

A source performance annotation must be semantically decomposed before it contributes to policy.

---

# 17. Performance Annotation Decomposition

General model:

```text
source annotation
       ↓
semantic prerequisite
       +
execution opportunity
```

Semantic prerequisite:

```text
.duj / verifier evidence
```

Execution opportunity:

```text
AUTO / suggested.policy
```

---

# 18. Julia `@fastmath`

`@fastmath` may change floating-point behavior.

It must not become merely:

```text
policy.fast_math = true
```

Correct conceptual flow:

```text
source @fastmath
      ↓
derive/require DualJ numerical permission
      ↓
.duj numeric envelope or explicit approximation authority
      ↓
compiler proves which transforms are legal
      ↓
AUTO/policy may select a fast realization inside that envelope
```

---

# 19. Julia `@inbounds`

`@inbounds` removes safety checks under a programmer assumption.

Migration should treat it as:

```text
source assumes index safety
        ↓
prove
or
guard
or
explicit DualJ unsafe boundary
```

It must not simply disappear.

---

# 20. Julia `@simd`

Decompose:

```text
semantic claim:
    iteration independence /
    reorderability /
    dependency assumptions /
    possible numeric reassociation permission

execution opportunity:
    actual SIMD strategy
```

The first belongs to source semantics/evidence.

The second belongs to AUTO/`.policy`.

---

# 21. MATLAB `parfor`

`parfor` cannot automatically become an ordinary `for` plus a policy switch.

Migration must model at least:

- independence requirements;
- reduction variables;
- observable iteration order;
- worker-local state;
- random streams;
- side effects;
- client-visible outputs.

Only execution topology belongs in policy.

---

# 22. Device Placement and Observable Device Type

MATLAB `gpuArray`, Julia GPU arrays, or other device-specific values require classification.

If application code can observe:

- dynamic type;
- device identity;
- explicit transfer;
- availability;
- branch behavior based on device type;

then placement is not purely HOW.

Device placement may move fully into policy only when the migration system proves it is application-unobservable.

---

# 23. MATLAB Value Classes vs Handle Classes

Migration must preserve:

- independent value behavior;
- shared handle identity;
- mutation visibility;
- object lifetime;
- equality/identity expectations.

A syntactically simple assignment cannot be translated without class semantics.

---

# 24. Julia Assignment and Mutable Aliasing

Julia assignment of a mutable object generally creates another binding to the same object rather than copying the object.

Therefore source syntax alone cannot decide Copy.

MSIR must distinguish:

```text
binding relation
value/object identity
mutation visibility
explicit copy
```

DualJ's separation of Binding, ValueInstance, Copy, Move and alias semantics is an advantage here.

---

# 25. Arrays Are a Major Migration Gate

Migration must model:

- index origin;
- valid axes;
- shape;
- rank;
- dimension expansion;
- slicing;
- view versus copy;
- linear indexing;
- mutation;
- custom indexing;
- sparse behavior;
- structured array behavior;
- broadcasting;
- scalarization rules;
- alias behavior.

A migration system that gets arrays “mostly right” is not acceptable for numerical research code.

---

# 26. MATLAB Array Semantics

The MATLAB importer should eventually cover with explicit evidence:

- 1-based indexing;
- linear indexing;
- matrix versus elementwise operations;
- implicit expansion;
- colon/range semantics;
- empty arrays;
- logical indexing;
- sparse matrices;
- complex values;
- shape-changing assignment;
- language-visible value behavior.

Implementation optimizations such as copy-on-write must not be confused with semantic Copy.

---

# 27. Julia AbstractArray / Broadcast Semantics

Julia arrays are extensible.

Custom types may define:

- axes;
- indexing;
- mutation;
- broadcastability;
- broadcast style;
- output container choice;
- lazy behavior.

Therefore:

```julia
f.(x)
```

cannot universally be lowered as an ordinary dense elementwise loop.

Application migration may specialize the frozen environment.

Open-world library migration must preserve extensibility or reject the claim.

---

# 28. MATLAB Workspace Semantics

Workspace-heavy scripts are a high-risk migration category.

Potential behavior:

- base workspace reads/writes;
- caller workspace reads/writes;
- global variables;
- persistent variables;
- `assignin`;
- `evalin`;
- dynamically introduced names;
- state surviving script execution.

The analyzer should prefer functionization where semantics can be made explicit.

Automatic functionization is itself a migration claim and must be validated.

---

# 29. Julia Global and Module State

Julia migration must account for:

- mutable globals;
- `const` globals;
- module identity;
- import/using semantics;
- runtime method additions;
- `eval`;
- world age;
- package extensions.

A closed-world application migration may freeze these into the SSC.

That does not imply open-world equivalence.

---

# 30. Multiple Dispatch

Julia dispatch is semantic authority.

For each relevant call:

```text
call
    ↓
applicable methods
    ↓
most-specific method
    ↓
world/environment constraints
```

A migration certificate should record the basis for dispatch closure.

For closed scientific applications, a reachable specialization graph may be migrated.

For reusable libraries, unresolved future dispatch remains an open-world requirement.


---

# 31. Generated Functions and Macros

Macros and generated functions require expansion/specialization evidence.

The migration system should prefer:

```text
source construct
        ↓
source-language expansion/lowering
        ↓
captured semantic result
```

rather than reimplementing every macro's intended behavior manually.

Requirements:

- source spans remain traceable;
- generated code remains attributable to human-authored origin;
- environment/version is captured;
- dynamic generation outside the frozen domain remains explicit.

---

# 32. Numerical Semantics

Migration validation must distinguish:

```text
bitwise equality
exact mathematical equality under source arithmetic model
same IEEE operations/order
same source-approved numeric envelope
same distribution/statistical contract
empirically close under selected tests
```

These are not interchangeable.

A certificate must state which level is claimed.

---

# 33. Solver Semantics

Scientific libraries are a central migration problem.

A mapping such as:

```text
MATLAB ode45
    → some DualJ ODE solver
```

is not automatically valid.

Compatibility may depend on:

- algorithm family;
- adaptive stepping;
- default tolerances;
- event handling;
- interpolation;
- stopping criteria;
- error behavior;
- stiffness assumptions;
- output sampling;
- callback order;
- numerical reproducibility.

The Semantic Compatibility Catalog must capture these contracts.

---

# 34. Library Compatibility Catalog

The catalog should be versioned and machine-readable.

Conceptual record:

```yaml
source:
  language: MATLAB
  release: R2026a
  symbol: fft

target:
  dualj_contract: std.math.fft.v1

compatibility:
  kind: equivalent_if
  conditions:
    - dtype in [...]
    - normalization == ...
    - dimensions semantics == ...
    - error semantics compatible

evidence:
  static_rule: ...
  differential_suite: ...
```

Names are not enough.

---

# 35. Initial High-Value Library Domains

Prioritize:

1. basic arrays;
2. BLAS-like dense linear algebra;
3. sparse linear algebra;
4. FFT;
5. interpolation;
6. statistics;
7. ODEs;
8. nonlinear solvers;
9. optimization;
10. random-number generation;
11. signal processing;
12. scientific file I/O;
13. plotting only after computational semantics are secure.

---

# 36. Random Number Generation

RNG migration requires its own certificate layer.

At minimum distinguish:

```text
distribution
algorithm
seed
stream identity
stream partitioning
task/thread ownership
worker ownership
sequence order
exact sequence reproducibility
```

Same seed does not imply same sequence across languages or versions.

---

# 37. MATLAB RNG

The MATLAB capsule should capture, where relevant:

- generator algorithm;
- seed;
- state;
- stream object;
- parallel worker streams;
- toolbox-specific streams;
- release/version assumptions.

If exact reproduction is required, the certificate must say so explicitly.

---

# 38. Julia RNG

Julia's default RNG implementation and task-local behavior are version-sensitive implementation details.

Migration must not infer:

```text
Random.seed!(x)
    ==
same sequence forever
```

A certificate may instead claim one of:

- same distribution;
- same explicit RNG algorithm;
- same frozen Julia version/environment;
- same validated test corpus;
- exact stream where explicitly established.

---

# 39. Concurrency and Scheduling

Migration must distinguish:

```text
observable concurrency semantics
```

from:

```text
execution scheduling
```

Observable semantics may include:

- allowed ordering;
- races;
- synchronization;
- reductions;
- task-local state;
- worker-local state;
- cancellation;
- exception propagation;
- RNG stream partitioning.

Those belong in `.duj` or migration evidence.

Actual worker/thread/GPU mapping belongs in policy.

---

# 40. I/O and External State

Migration claims must include effects such as:

- file reads;
- file writes;
- path interpretation;
- current working directory;
- environment variables;
- sockets;
- subprocesses;
- instrument APIs;
- databases;
- graphics/device sessions;
- time;
- OS randomness.

Pure numerical equivalence is insufficient if external state transitions differ.

---

# 41. Foreign Islands

Foreign islands are a first-class migration state.

They should support:

```text
DualJ
   ↓
foreign MATLAB
   ↓
DualJ
```

and:

```text
DualJ
   ↓
foreign Julia
   ↓
DualJ
```

without pretending the foreign region was migrated.

---

# 42. Foreign Boundary Contract

A foreign call boundary should describe, where possible:

```text
input types
input shapes
output types
output shapes
complexity/sparsity
mutation
alias relationships
ownership/copy behavior
lifetime
RNG effects
global/workspace effects
filesystem/I/O effects
errors/exceptions
thread/concurrency requirements
device placement observability
numeric expectations
```

Unknown means `UNKNOWN`.

It must never silently become “pure.”

---

# 43. MATLAB Foreign Bridge

A plausible early implementation route is the official MATLAB Engine API from a native host runtime.

This permits:

- starting/connecting to MATLAB;
- calling MATLAB functions;
- exchanging inputs/outputs.

It is suitable as a migration bridge.

It is **not** evidence that the region has been migrated, and it does not imply independent deployment without the required MATLAB environment.

---

# 44. Julia Foreign Bridge

Julia exposes an embedding API suitable for invoking Julia from native code.

A DualJ foreign bridge can use this as a transitional mechanism.

As with MATLAB:

```text
foreign execution
≠
migration
```

Certificates must distinguish them.

---

# 45. Gradual Migration Model

A long-lived research project should be able to evolve as:

```text
Stage 0
100% MATLAB / Julia

Stage 1
analysis only

Stage 2
core numerical kernels in DualJ
legacy I/O / plots / special solvers foreign

Stage 3
most computation DualJ
small foreign compatibility island

Stage 4
fully native DualJ
```

No stage should require destroying the old validated path prematurely.

---

# 46. Reference Execution

Whenever licensing/runtime access permits, the original source program should remain executable as a reference during migration.

```text
source implementation
        │
        ├── same inputs
        ▼
reference observations

DualJ implementation
        │
        ├── same inputs
        ▼
target observations
```

Differential testing must remain labeled as test evidence, not formal proof.

---

# 47. Translation Validation

The migration architecture should borrow from translation-validation philosophy:

> Verify the particular translated result rather than trusting the translator by construction.

Potential layers:

```text
source semantic facts
        ↓
MSIR
        ↓
.duj
        ↓
proof obligations / SMT / symbolic checks
```

Not every scientific program will admit a full proof.

The validator should support multiple evidence classes rather than all-or-nothing theorem proving.

---

# 48. Fail-Closed Compilation

A crucial constitutional rule:

> **The migration compiler is allowed to reject a region rather than emit unjustified `.duj`.**

General trust model:

```text
cannot establish safe translation
        ↓
G / S / D / F / M
```

not:

```text
guess
```

This is consistent with verified-compiler philosophy: refusal is safer than producing code under a false preservation claim.

---

# 49. Dynamic Validation

Dynamic validation may include:

- regression replay;
- randomized property tests;
- boundary-value tests;
- metamorphic tests;
- distribution tests;
- numerical invariant checks;
- solver residual checks;
- conservation laws;
- differential output checks.

But:

```text
tests passed
≠
semantic proof
```

The certificate must preserve this distinction.

---

# 50. Scientific Invariant Validation

DualJ migration can go beyond ordinary output comparison.

User/source-authorized invariants may include:

```text
norm conservation
particle number conservation
symmetry
Hermiticity
positive semidefiniteness
energy envelope
mass conservation
boundary conditions
residual tolerance
monotonicity
dimensional/unit consistency
```

The migration system may use these as evidence.

It must not invent them.

---

# 51. Migration Certificate Structure

A project certificate should include at least:

```text
source environment identity
source hashes
source language version
dependency snapshot
entry points
migration domain
generated DualJ hash
DualJ compiler version
MSIR version
per-function evidence
per-call/library mappings
guards
specialization assumptions
foreign islands
manual regions
numerical claims
RNG claims
concurrency claims
I/O/effect claims
dynamic validation suite
validation results
known unsupported behavior
policy status
```

---

# 52. Source Maps

Users must be able to ask:

```text
Where did this DualJ statement come from?
```

and:

```text
What happened to this MATLAB / Julia statement?
```

Migration therefore requires bidirectional mapping:

```text
source span
    ↔
MSIR evidence
    ↔
.duj span
```

Generated/macro-expanded code should retain expansion origin and human-authored origin where possible.

---

# 53. Human-Readable Report

Example:

```text
Project: lattice_sim

Source
    Julia 1.x
    Project/Manifest captured

Entry points
    simulate
    measure

Migration summary
    Proven static             68%
    Guarded                   11%
    Specialized               10%
    Dynamically checked        4%
    Foreign                    6%
    Manual                     1%

High-risk semantics
    RNG                        2 sites
    @fastmath                  1 region
    custom AbstractArray       1 type
    generated function         3 specializations

Library mappings
    LinearAlgebra.mul!         exact mapped contract
    FFTW.fft                   specialized mapping
    custom_solver              foreign

Policy
    none required

Optimization opportunities
    GPU candidate loops        5
    SIMD candidates            9
    layout candidates          2
```

---

# 54. Migration Metrics

Do not use LOC conversion percentage as the primary metric.

## 54.1 Reachable Semantic Coverage

Fraction of reachable semantic operations covered by migrated regions.

## 54.2 Runtime Coverage

Observed execution coverage during representative workloads.

## 54.3 Scientific Criticality Weighting

Allow project-defined critical regions to carry higher weight.

Example:

```text
Hamiltonian construction       high
time evolution                  high
plot labels                     low
```

## 54.4 Foreign Boundary Count

Count and runtime cost of remaining crossings.

## 54.5 Evidence Strength Distribution

P/G/S/D/F/M profile.

## 54.6 Validation Coverage

Which migrated claims have:

- static checks;
- guards;
- differential tests;
- invariant tests.

---

# 55. Migration Safety Budgets

The system should expose configurable acceptance budgets such as:

```text
max unresolved dynamic calls
max foreign boundaries
max manual regions
require exact RNG?
require no D-level evidence?
require no runtime guard?
require all numeric kernels >= S?
```

Example laboratory release policy:

```text
publication pipeline:
    no M
    no unresolved RNG
    core solver >= G
    all foreign boundaries pinned
```

---

# 56. MATLAB Migration Difficulty Classes

## M1 — High-confidence numerical functions

Typical:

- explicit function inputs;
- dense numeric arrays;
- normal loops;
- elementwise operations;
- straightforward linear algebra;
- no dynamic workspace;
- no `eval`;
- supported library mappings.

Strong candidate for P/G/S.

## M2 — Shape/type dynamic but bounded

Candidate for guards/specialization.

## M3 — Workspace-heavy scripts

Require workspace capture, functionization or foreign retention.

## M4 — Dynamic name/code generation

Often F/M unless tightly bounded.

## M5 — Heavy toolbox / MEX application

Depends strongly on compatibility catalog and foreign bridge.

---

# 57. Julia Migration Difficulty Classes

## J1 — Type-stable scientific kernels

Strong candidate for specialized migration.

## J2 — Generic code with closed application dispatch

Use reachable method closure.

## J3 — Custom AbstractArray/broadcast ecosystem

Requires protocol specialization/evidence.

## J4 — Macro/generated-function heavy

Use source expansion + environment pinning.

## J5 — Open-world package framework

Hard library-migration problem.

## J6 — Runtime `eval` / method-table mutation

Foreign/manual unless tightly bounded.

---

# 58. MATLAB Script Functionization

A migration assistant may propose transforming implicit workspace scripts into explicit functions.

But it must report:

- variables read from workspace;
- variables written to workspace;
- persistent/global effects;
- file state;
- implicit paths;
- unresolved names.

Automatic functionization is itself a migration claim and must be validated.

---

# 59. Julia Specialization Migration

A high-value initial strategy:

```text
entry function
+ concrete input tuple
+ frozen Project/Manifest
+ reachable method closure
        ↓
specialized MSIR
        ↓
DualJ
```

The certificate must state:

> Valid for this specialization domain; not a claim that the entire Julia package has been migrated for arbitrary future types.

---

# 60. Package / Toolbox Boundary Strategy

Three outcomes should be first-class:

```text
native semantic mapping
foreign boundary
manual implementation
```

A package/toolbox is not migrated merely because a target API has the same function name.

---

# 61. Compatibility Catalog Governance

Catalog entries should be:

- versioned;
- reviewed;
- test-backed;
- source-version aware;
- target-contract aware;
- deprecatable;
- explicit about numerical differences;
- explicit about error differences.

A catalog update may change future migration evidence.

Existing certificates must retain the catalog version they used.

---

# 62. Policy Advisor

The Policy Advisor runs **after** authoritative `.duj` migration.

Inputs:

```text
.duj semantics
compiler-derived dependence/shape/access facts
source performance hints
profiling
target facts
```

Output:

```text
suggested.policy
```

Example:

```text
candidate:
    loop L42 → GPU

reason:
    independent iterations
    arithmetic intensity
    large N

status:
    suggestion only
```

---

# 63. Source Performance Hints

Source hints should be preserved as provenance, not authority:

```text
Julia @simd was present here
MATLAB parfor was present here
MATLAB gpuArray was used here
```

The Policy Advisor may consume those only after semantic analysis.

---

# 64. Policy Must Be Regenerable

Because policy is HOW:

```text
delete suggested.policy
        ↓
re-run compiler/AUTO
        ↓
generate a different policy later
```

No scientific migration information may depend on the policy file.

---

# 65. AI Role

AI is useful for:

1. explaining why a region is F/M;
2. proposing source refactors that expose semantics;
3. suggesting likely compatibility mappings;
4. summarizing source-vs-DualJ differences;
5. generating candidate edge cases and tests.

But AI output is always:

```text
candidate
```

until verified.


---

# 66. Migration UX

Illustrative future workflow:

```text
duj migrate analyze ./project
```

produces:

- source capsule;
- dependency report;
- migration risk report;
- estimated evidence profile;
- high-risk semantic sites.

Then:

```text
duj migrate plan
```

shows:

- automatic regions;
- guard proposals;
- specialization boundaries;
- foreign islands;
- manual regions.

Then:

```text
duj migrate build
```

may generate:

```text
src-duj/
suggested.policy          # optional
migration.lock
migration-certificate.json
migration-report.md
foreign-manifest.json
validation/
```

Names are illustrative, not frozen CLI.

---

# 67. Migration Lock

A versioned lock artifact may record:

```text
source hashes
MATLAB/Julia version
toolboxes/packages
Manifest identity
compatibility catalog version
migration compiler version
MSIR schema version
user-approved assumptions
```

Changing these facts invalidates or weakens previous evidence.

A stale certificate must never be silently reused.

---

# 68. Re-Migration

The system should support incremental upstream changes:

```text
source commit A
    ↓ migrate
DualJ result A

source commit B
    ↓ semantic migration diff
only affected MSIR regions revalidated
```

This matters when laboratories develop old and new stacks in parallel.

---

# 69. Bidirectional Development Is Not a Goal

DualJ should not promise permanent round-trip dual authority:

```text
edit MATLAB
edit DualJ
sync both forever
```

During migration, source MATLAB/Julia may remain upstream authority.

After a region is adopted into DualJ, `.duj` should become authority for that region.

The cutover must be explicit.

---

# 70. Authority Cutover

Each module may carry a migration authority state:

```text
SOURCE_AUTHORITY
MIRRORED_VALIDATION
DUALJ_AUTHORITY
FOREIGN
```

This makes long migrations auditable.

---

# 71. Research Reproducibility

Migration artifacts should make it possible to reconstruct:

- original source environment;
- generated `.duj`;
- evidence;
- validation tests;
- foreign runtime dependencies;
- migration tool versions.

This can become valuable for paper reproducibility and long-term scientific maintenance.

---

# 72. Adoption Strategy

The subsystem should optimize for **risk reduction**, not maximum automation.

A research group should be able to:

1. analyze without changing code;
2. see migration risks first;
3. migrate one module;
4. keep the rest working;
5. run old and new versions side by side;
6. retain difficult libraries;
7. validate scientific outputs;
8. gradually reduce legacy dependencies.

---

# 73. Why Ecosystem Compatibility Matters More Than Syntax

Researchers rely on:

- third-party libraries;
- toolboxes;
- instrument software;
- established solvers;
- file formats;
- plotting ecosystems;
- custom laboratory code.

Therefore a major fraction of migration engineering effort must go to:

```text
semantic library compatibility
foreign interop
data compatibility
```

not only parser rules.

---

# 74. Permanent Migration Qualification Corpus

Create a long-term corpus spanning:

- dense linear algebra;
- sparse linear algebra;
- FFT/spectral analysis;
- ODE;
- PDE;
- optimization;
- Monte Carlo;
- signal processing;
- imaging;
- data fitting;
- quantum lattice models;
- cold-atom simulation;
- molecular dynamics;
- statistical physics;
- many-body calculations;
- scientific I/O;
- legacy script workflows.

Each corpus should ideally include:

```text
source version
source environment
DualJ target
reference outputs
scientific invariants
migration certificate
```

---

# 75. Migration Compatibility Gate for DualJ Language Design

Every major new DualJ semantic feature should be challenged with:

> Can representative MATLAB and Julia scientific programs map to this without loss of meaning?

Candidate gates:

```text
Array
Struct
Function
Module
Generic/dispatch
View
Mutation
Numeric contracts
Concurrency
RNG
Error handling
I/O
```

This makes migration a **qualification tool for DualJ itself**.

---

# 76. Example: Assignment Qualification

Compare superficially similar source forms:

```matlab
B = A;
```

and:

```julia
B = A
```

The gate asks:

```text
Can DualJ represent source identity and alias semantics
well enough that both migrate correctly?
```

If not, DualJ's own value model is incomplete.

---

# 77. Example: Parallel Qualification

Corpus:

- MATLAB `parfor`;
- Julia threaded loops;
- ordinary sequential loops.

Gate:

```text
Can DualJ separate legal ordering/independence semantics
from physical worker scheduling?
```

If not, WHAT/HOW separation is incomplete.

---

# 78. Example: Numeric Qualification

Corpus:

- strict IEEE code;
- `@fastmath`;
- reductions;
- iterative solvers;
- reproducible workflows.

Gate:

```text
Can DualJ express the allowed numeric envelope
without placing scientific tolerance in policy?
```

---

# 79. Security / Trust Boundary

Migration may execute or analyze legacy/untrusted code.

Future implementation must consider:

- sandboxing;
- filesystem access;
- subprocesses;
- network calls;
- package build scripts;
- MEX/native code;
- Julia `ccall`;
- arbitrary code during macro/package loading;
- MATLAB startup/path hooks.

Source capture and dynamic validation must not blindly execute arbitrary repositories with unrestricted host access.

This is an implementation requirement, not solved by MIG-R0.

---

# 80. Licensing Boundary

MATLAB migration/foreign execution may depend on:

- MATLAB installation;
- licensed toolboxes;
- redistribution restrictions.

DualJ must distinguish:

```text
migration analysis capability
```

from:

```text
ability to redistribute source-runtime behavior
```

No foreign MATLAB claim should imply deployment without the required MATLAB environment unless a lawful supported deployment route exists.

---

# 81. Performance Validation Order

Correctness before tuning:

```text
1. source semantic capture
2. DualJ migration
3. correctness/evidence validation
4. REFERENCE execution
5. AUTO performance
6. optional policy optimization
```

Do not tune policy to win benchmarks before preservation is established.

---

# 82. Benchmark Anti-Goal

Never:

```text
if migrated_project == known_benchmark:
    choose hidden special implementation
```

Performance must arise from general language/compiler/policy mechanisms.

---

# 83. MIG-R0 Stop Conditions

MIG-R0 must stop and escalate if a proposal requires:

1. `.policy` to own missing source algorithms;
2. the migration tool to invent numerical tolerance;
3. assuming no alias without evidence;
4. a performance hint to override correctness;
5. AI output to be treated as proof;
6. unsupported behavior to be silently dropped;
7. foreign code to be reported as migrated;
8. source environment/version to be ignored;
9. RNG exactness to be inferred from seed alone;
10. open-world Julia library equivalence to be inferred from one specialization;
11. MATLAB workspace semantics to be ignored;
12. library functions to be mapped by name alone;
13. line coverage to be marketed as semantic coverage;
14. DualJ core semantics to be weakened for importer convenience.

---

# 84. Open Research Questions

MIG-R0 intentionally leaves these open.

## 84.1 Exact MSIR type system

How much type/value/shape identity should MSIR encode directly?

## 84.2 SMT boundary

Which claims can be automatically validated symbolically?

## 84.3 Floating-point refinement

How should DualJ state and validate source-approved numerical envelopes?

## 84.4 Solver contracts

How fine-grained should compatibility entries be?

## 84.5 Foreign aliasing

How are mutable foreign objects represented safely?

## 84.6 Cross-runtime GC/lifetime

How do Julia/MATLAB lifetimes interact with DualJ ownership?

## 84.7 Callback direction

How does foreign code call back into DualJ?

## 84.8 Parallel random streams

How are stream identities preserved under worker remapping?

## 84.9 Interactive workspace migration

Can notebook/REPL workflows migrate without immediate functionization?

## 84.10 Package migration

When should open-world Julia package migration become a real product target?

---

# 85. Recommended Research Roadmap

## MIG-R0 — Migration Constitution

**Current document.**

Research only.

Freeze candidate concepts:

- product purpose;
- SSC;
- MSIR;
- evidence lattice;
- WHAT/HOW extraction;
- fail-closed principle;
- foreign-island legitimacy;
- certificate philosophy.

No production importer.

---

## MIG-R1 — MATLAB Semantic Capture

Research:

- path/name resolution;
- scripts/workspaces;
- globals/persistent;
- shape/type/complexity;
- arrays;
- value/handle classes;
- function handles;
- toolbox dependency graph;
- MEX;
- RNG;
- `parfor`;
- GPU observability;
- I/O/environment.

Deliver:

```text
MATLAB SSC schema
MATLAB → MSIR map
MATLAB adversarial corpus
```

---

## MIG-R2 — Julia Semantic Capture

Research:

- Project/Manifest;
- module/code loading;
- AST/macro/lowered IR;
- dispatch;
- world age;
- generated functions;
- type specialization;
- alias/mutation;
- AbstractArray;
- broadcast;
- RNG/tasks;
- concurrency;
- `ccall`;
- I/O.

Deliver:

```text
Julia SSC schema
Julia → MSIR map
application-specialization model
Julia adversarial corpus
```

---

## MIG-R3 — Foreign Boundary Constitution

Research:

- MATLAB Engine;
- Julia embedding;
- data conversion;
- aliasing;
- lifetime;
- exceptions;
- callbacks;
- threading;
- ownership;
- RNG/global state;
- cost model.

Deliver:

```text
ForeignContract
foreign manifest
safe boundary rules
```

---

## MIG-R4 — Translation Validation

Research:

- static obligations;
- symbolic validation;
- runtime guards;
- differential testing;
- invariant testing;
- numeric envelopes;
- source maps;
- certificate schema.

Deliver:

```text
MigrationCertificate v0
evidence composition rules
validation taxonomy
```

---

## MIG-R5 — Scientific Compatibility Catalog

Start with:

- arrays;
- BLAS/linear algebra;
- FFT;
- sparse;
- interpolation;
- statistics.

Later:

- ODE;
- nonlinear solvers;
- optimization;
- RNG;
- signal/image;
- domain packages.

---

## MIG-I0 — First MATLAB Implementation

Only after DualJ core semantics are sufficiently stable.

Deliberately narrow candidate subset:

```text
functions only
explicit inputs/outputs
numeric scalars
dense numeric arrays
for/while/if
basic arithmetic
basic indexing
selected library mappings
no eval
no workspace mutation
no handle classes
no MEX migration
```

Goal: prove architecture, not market coverage.

---

## MIG-I1 — Julia Specialized Application Prototype

Candidate target:

```text
frozen Project/Manifest
entry signatures
type-stable numerical kernels
closed reachable dispatch
ordinary arrays
selected stdlib mappings
```

---

# 86. Relationship to Current Struct Work

This migration track must **not** interrupt current Struct Phase 5B.2.

Struct is directly relevant because it establishes:

- nominal identity;
- field semantics;
- aggregate Copy/Move;
- cleanup;
- construction;
- ordinary value publication.

These are exactly the facts future migration needs for:

- MATLAB structs/classes;
- Julia structs;
- scientific aggregate data models.

Therefore:

```text
finish Struct correctly now
        ↓
use Struct later as migration substrate
```

not:

```text
pause Struct
        ↓
start importer early
```

---

# 87. Conditions Before Serious Importer Implementation

DualJ should have sufficiently stable versions of:

- functions;
- result semantics;
- Struct;
- arrays;
- indexing;
- mutation;
- basic generic/type system;
- modules/packages;
- numeric contract;
- errors;
- foreign-call runtime boundary;
- REFERENCE execution;
- basic AUTO.

The research track may proceed earlier.

---

# 88. Product-Level Acceptance Criteria

DualJ migration is successful when a research group can:

1. point the tool at an existing project;
2. receive useful analysis before changing code;
3. see exact unsupported/risky semantics;
4. migrate a small module;
5. keep the rest working;
6. run old and new implementations on the same scientific cases;
7. receive structured evidence;
8. deploy `.duj` without requiring policy;
9. optimize later through AUTO/policy;
10. gradually retire MATLAB/Julia dependencies.

---

# 89. Migration Trust Principle

Build trust through **honest incompleteness**.

Preferred:

```text
Cannot prove this transformation.
Keeping function as foreign MATLAB.
```

over:

```text
Converted successfully.
```

when the tool is guessing.

---

# 90. Long-Term Product Statements

Recommended internal positioning:

> **DualJ should be a low-risk migration target for scientific software, not a rewrite-only language.**

> **Preserve scientific semantics, not source syntax.**

> **Migration is evidence-producing compilation.**

> **AUTO first; policy optional.**

> **Foreign code is an explicit migration state, not an embarrassment.**

> **Refusal is safer than unjustified translation.**

---

# 91. External Research / Engineering Evidence

This constitution is informed by external engineering precedents.

## 91.1 MATLAB Coder

MATLAB Coder demonstrates that substantial MATLAB code can be specialized for static compilation when entry points and input properties such as type, size, and complexity are known.

This supports a **domain-scoped MATLAB migration mode**.

It does not imply arbitrary MATLAB code is statically migratable.

## 91.2 MATLAB environment semantics

Official MATLAB documentation shows that program meaning can depend on:

- workspace state;
- function precedence;
- path;
- project dependencies.

This supports the Source Semantic Capsule requirement.

## 91.3 Julia compiler introspection

Julia exposes macro expansion, lowering, typed/inferred code and dispatch information.

This supports compiler-assisted migration rather than text rewriting.

## 91.4 Julia Project/Manifest

Julia environments can be reconstructed using Project/Manifest metadata.

This supports environment-pinned application migration.

## 91.5 Verified compilation / translation validation

CompCert provides an important trust precedent: a compiler can be allowed to fail rather than emit code outside its preservation guarantee.

Alive2 demonstrates practical bounded translation validation for compiler transformations.

DualJ should borrow the **trust philosophy**, not claim identical guarantees before such guarantees actually exist.

---

# 92. External References

## MATLAB / MathWorks

1. MATLAB Coder — Input Specification  
   https://www.mathworks.com/help/coder/input-specification.html

2. Specify Types of Entry-Point Function Inputs  
   https://www.mathworks.com/help/coder/ug/primary-function-input-specification.html

3. `coder.screener`  
   https://www.mathworks.com/help/coder/ref/coder.screener.html

4. Function Precedence Order  
   https://www.mathworks.com/help/matlab/matlab_prog/function-precedence-order.html

5. Base and Function Workspaces  
   https://www.mathworks.com/help/matlab/matlab_prog/base-and-function-workspaces.html

6. `assignin`  
   https://www.mathworks.com/help/matlab/ref/assignin.html

7. Identify Program Dependencies  
   https://www.mathworks.com/help/matlab/matlab_prog/identify-dependencies.html

8. Dependency Analyzer  
   https://www.mathworks.com/help/matlab/ref/dependencyanalyzer-app.html

9. Handle vs Value Classes  
   https://www.mathworks.com/help/matlab/matlab_oop/comparing-handle-and-value-classes.html

10. `parfor` independence  
    https://www.mathworks.com/help/parallel-computing/ensure-that-parfor-loop-iterations-are-independent.html

11. `parfor`  
    https://www.mathworks.com/help/parallel-computing/parfor.html

12. `rng`  
    https://www.mathworks.com/help/matlab/ref/rng.html

13. Repeatable random numbers  
    https://www.mathworks.com/help/matlab/math/generate-random-numbers-that-are-repeatable.html

14. `gpuArray` / `gather`  
    https://www.mathworks.com/help/parallel-computing/gpuarray.html  
    https://www.mathworks.com/help/parallel-computing/gpuarray.gather.html

15. MATLAB Engine API for C++  
    https://www.mathworks.com/help/matlab/calling-matlab-engine-from-cpp-programs.html

## Julia

16. Methods / Multiple Dispatch  
    https://docs.julialang.org/en/v1/manual/methods/

17. Types  
    https://docs.julialang.org/en/v1/manual/types/

18. Julia AST developer documentation  
    https://docs.julialang.org/en/v1/devdocs/ast/

19. Metaprogramming  
    https://docs.julialang.org/en/v1/manual/metaprogramming/

20. Base introspection (`macroexpand`, `code_lowered`, `code_typed`)  
    https://docs.julialang.org/en/v1/base/base/

21. Performance Tips (`@inbounds`, `@fastmath`, `@simd`)  
    https://docs.julialang.org/en/v1/manual/performance-tips/

22. Random  
    https://docs.julialang.org/en/v1/stdlib/Random/

23. Array Interfaces / Broadcast  
    https://docs.julialang.org/en/v1/manual/interfaces/  
    https://docs.julialang.org/en/v1/manual/arrays/

24. Embedding Julia  
    https://docs.julialang.org/en/v1/manual/embedding/

25. Project/Manifest  
    https://pkgdocs.julialang.org/v1/toml-files/

26. Code Loading  
    https://docs.julialang.org/en/v1/manual/code-loading/

## Verification / Trust

27. CompCert C — semantic preservation  
    https://compcert.org/man/manual001.html

28. CompCert motivations  
    https://compcert.org/motivations.html

29. Alive2 — Bounded Translation Validation for LLVM  
    https://www.microsoft.com/en-us/research/publication/alive2-bounded-translation-validation-for-llvm/

30. Alive2 project  
    https://github.com/AliveToolkit/alive2

## Scientific Software Adoption Context

31. Switching Software in Science: Motivations, Challenges, and Solutions  
    https://pubmed.ncbi.nlm.nih.gov/30712996/

32. Software engineering practices for scientific software development: a systematic mapping study  
    https://arxiv.org/abs/2010.09914

External references provide engineering precedent and adoption context.

They do **not** override DualJ's internal semantic constitution.

---

# 93. Internal DualJ References

MIG-R0 is intended to remain consistent with:

- `DUALJ_ULTIMATE_PRODUCT_BLUEPRINT_V1_2.md`
- `DUALJ_STRUCT_POLICY_RELATION_RESEARCH.md`
- `DUALJ_DUJ_POLICY_BOUNDARY_RESEARCH_DRAFT_B.md`
- `DUALJ_SYNTAX_DESIGN_PHILOSOPHY_DRAFT_A.md`
- DUJ-0001 frozen constitutional core
- current DUJ-0003 normative/frozen-candidate semantic rules
- current Function / Result / Source Semantics work
- current Struct frozen/research gates

Authority order remains the existing DualJ authority hierarchy.

This document does not create a new DUJ-0001 primitive.

---

# 94. Final MIG-R0 Recommendation

```text
MIG-R0 Architecture Direction:
    KEEP / STRONGLY RECOMMENDED

MATLAB Migration:
    FEASIBLE AS DOMAIN-SCOPED VERIFIED MIGRATION

Julia Application Migration:
    FEASIBLE AS ENVIRONMENT + SPECIALIZATION-SCOPED MIGRATION

Open-World Julia Library Migration:
    LONG-TERM / HARD / DO NOT OVERPROMISE

Automatic .duj generation:
    YES, WHEN EVIDENCE SUPPORTS IT

Automatic .policy generation:
    OPTIONAL SUGGESTION ONLY

Foreign MATLAB / Julia islands:
    FIRST-CLASS REQUIREMENT

AI migration assistance:
    YES, NON-AUTHORITATIVE

Migration certificate:
    FIRST-CLASS PRODUCT REQUIREMENT

Current production authorization:
    NO

Current Struct roadmap:
    CONTINUE UNINTERRUPTED
```

---

# 95. One-Page Constitutional Summary

```text
1. .duj remains the only scientific/application semantic authority.

2. .policy receives HOW only and is optional.

3. Migration preserves semantics, not syntax.

4. Capture the source environment before claiming equivalence.

5. MATLAB and Julia lower into a shared Migration Semantic IR.

6. Every migrated region carries evidence.

7. Use:
       P = proven static
       G = proven with guard
       S = specialization-scoped
       D = dynamically checked
       F = foreign
       M = manual

8. Refuse migration when evidence is insufficient.

9. Never invent scientific/numerical tolerances.

10. RNG, concurrency, aliasing, arrays and library solvers are
    semantic migration concerns, not cosmetic translation details.

11. Foreign islands enable gradual adoption.

12. A library-name match is not a semantic contract match.

13. AI may propose; verifier/compiler decides.

14. Migration certificates and source maps are first-class outputs.

15. Migration corpus becomes a qualification gate for DualJ itself.

16. Finish current language semantics before building a broad importer.

17. DualJ should become a low-risk migration target for scientific
    software, not a rewrite-only language.

18. Migration is evidence-producing compilation.
```

---

# 96. Closing Principle

The long-term goal is not to tell a laboratory:

> “Trust us and rewrite your scientific software.”

The stronger proposition is:

```text
Bring your existing scientific program.

DualJ will identify what it means,
capture the environment that gives it that meaning,
translate what can be justified,
guard what can be conditionally justified,
retain what must remain foreign,
refuse what it cannot defend,
and show you the evidence.

Then optimize the verified .duj program
without rewriting the science.
```

That is the migration standard this track should target.
