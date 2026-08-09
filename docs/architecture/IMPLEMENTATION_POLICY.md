# DualJ Implementation Policy

Status: Active Engineering Policy

This document defines implementation-layer engineering policy for the DualJ
compiler, runtime, semantic reference implementation, and target-specific
optimization code.

It does not redefine DualJ language semantics.

## 1. Primary Implementation Language

C++20 is the primary implementation language of DualJ.

In particular, the following should normally be implemented in portable C++20:

- semantic reference implementations;
- ownership, lifetime, cleanup, and alias analysis;
- compiler infrastructure;
- runtime reference paths;
- correctness-critical algorithms;
- target-independent lowering infrastructure.

A semantic rule must not depend on handwritten assembly in order to be defined
or understood.

## 2. Optimization Escalation Order

When performance or low-level machine control is insufficient, optimization
should normally proceed through the following layers:

1. improve the algorithm or data structure;
2. improve memory layout, locality, and allocation behavior;
3. improve the portable C++20 implementation;
4. use compiler intrinsics, SIMD facilities, or target builtins where suitable;
5. improve LLVM/MLIR lowering or code-generation strategy;
6. use target-specific handwritten assembly when the preceding layers cannot
   provide the required performance or machine-level control.

This is an escalation order, not an absolute requirement to exhaust every
possible technique before assembly may be considered. A well-demonstrated
machine-level requirement may justify proceeding directly to the appropriate
lower layer.

## 3. Role of Assembly

Handwritten assembly is an accepted DualJ implementation technique when C++20,
compiler intrinsics, or LLVM/MLIR code generation cannot adequately express or
produce the required behavior.

Appropriate uses may include:

- exact instruction-sequence control;
- register-sensitive hot paths;
- specialized SIMD or ISA features;
- ABI or calling-convention glue;
- stack or execution-context manipulation;
- target-specific atomic or synchronization primitives;
- extremely performance-sensitive kernels for which generated machine code has
  been demonstrated to be inadequate.

Assembly is a target-specific implementation leaf, not a replacement for the
language semantic model.

## 4. Semantic Authority Boundary

Assembly must not redefine, weaken, or bypass DualJ semantics.

In particular, handwritten assembly must not independently authorize or invent:

- ownership facts;
- lifetime facts;
- cleanup obligations;
- aliasing facts;
- distinct-backing-storage facts;
- noalias facts;
- move/copy legality;
- safety proofs;
- policy permissions.

Those facts must be established by the authoritative semantic and proof layers
before target-specific implementation code consumes them.

A faster implementation is not permission to change the meaning of a DualJ
program.

## 5. Reference Implementations

Where practical, correctness-critical optimized implementations should retain a
portable C++20 reference path.

The reference path serves as:

- an executable specification;
- a differential-testing oracle;
- a portability fallback;
- a debugging aid;
- a way to separate semantic correctness from target-specific optimization.

Target-specific assembly implementations should be tested against the reference
implementation using deterministic equality where the contract requires exact
agreement, or explicitly defined tolerances where the contract permits them.

## 6. Target Isolation

Target-specific assembly should remain isolated behind narrow interfaces.

Preferred structure:

    DualJ semantic/core logic
        |
        v
    target-independent implementation interface
        |
        +-- portable C++20 reference implementation
        |
        +-- x86-64 optimized implementation
        |      +-- intrinsics / builtins
        |      `-- assembly where required
        |
        `-- AArch64 optimized implementation
               +-- intrinsics / builtins
               `-- assembly where required

Target-specific code must not leak target assumptions into the semantic core.

## 7. Performance Claims

Assembly should not be introduced merely because it is assumed to be faster.

For performance-motivated assembly, DualJ should prefer evidence such as:

- generated-assembly inspection;
- profiling;
- reproducible benchmarks;
- instruction-count or latency analysis;
- demonstrated compiler code-generation limitations.

If the compiler-generated implementation is equivalent or faster, the portable
implementation should normally be preferred.

## 8. Current Semantic Kernel Rule

The current straight-line ownership semantic kernel remains a pure C++20
reference implementation.

Its purpose is semantic correctness, auditability, determinism, and future
differential validation. It is not presently an assembly-optimization target.

Future optimized implementations must preserve the same authoritative semantic
results.

## 9. Guiding Principle

DualJ prefers the highest implementation layer that can express the required
behavior correctly and efficiently.

When that layer is insufficient, DualJ may deliberately descend to lower-level
control, including handwritten assembly.

The implementation may descend all the way to machine instructions.

The language semantics do not descend with it.
