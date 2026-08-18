# DualJ Struct × `.policy` 深度关系研究

> **Historical research record — Historical Syntax Epoch: pre-0.0.1.**
> Code examples in this document may use pre-0.0.1 surface syntax (for
> example colon-typed `name : Type` declarations or the `result`-era
> handler spelling) and are **not** current executable DualJ authority.
> The current 0.0.1 language surface is defined by the DLR under
> `language-reference/source/docs/`.

**文件名：** `DUALJ_STRUCT_POLICY_RELATION_RESEARCH.md`  
**项目：** DualJ  
**日期：** 2026-08-14  
**状态：** Research Integration Draft A  
**性质：** 长期架构研究 / 非当前 production authority / 不覆盖既有 Frozen Core  
**当前主线影响：** NON-BLOCKING  
**当前主线仍然是：** Struct v0 Production → Struct v0 Complete → Resume Step 240

---

# 0. 本文最高结论

DualJ 中 `Struct` 与 `.policy` 的关系不能被简化成：

```text
Struct
    +
.policy chooses AoS / SoA
```

更准确的长期关系是：

```text
.duj
    定义唯一的应用 / 科学 / 数学真相
        │
        ├── 公式
        ├── 算法语义
        ├── 状态更新规则
        ├── 类型与 Struct 语义
        ├── ownership / lifetime
        ├── Copy / Move
        ├── effects / failure
        ├── numeric / approximation contract
        └── source-promoted execution guarantees
        │
        ▼
Compiler derives semantic/execution facts
        │
        ├── operation/data-flow facts
        ├── Struct field/access facts
        ├── ownership/lifetime facts
        ├── effect facts
        ├── legal transformation facts
        ├── source capability constraints
        └── numeric legality facts
        │
        ▼
.policy
    计算 HOW
        │
        ├── layout
        ├── placement
        ├── CPU/GPU/accelerator
        ├── SIMD / threads / NUMA
        ├── tiling / unrolling
        ├── representation trajectory
        ├── transfer / prefetch / cache
        ├── specialization
        ├── buffer reuse
        ├── autotuning / search
        └── future execution strategies
        │
        ▼
Candidate Execution Plan
        │
        ▼
Verifier / proof / guard / fallback
        │
        ▼
Verified Execution Plan
        │
        ▼
Physical realization
```

本文最重要、必须永久保留的一条根本规则是：

> **物理公式、数学关系、科学模型、算法的权威定义只存在于 `.duj`。`.policy` 永远不能成为第二份公式文件。**

因此：

> **如果物理公式改变，为了保持程序正确性，用户只需要修改 `.duj`。**

`.policy` 可以因此：

- 继续适用；
- 被重新规划；
- 某些 optimization request 失效；
- 某些 candidate 被 verifier 拒绝；
- 自动选择另一实现；
- 回退到 AUTO / generic implementation；

但绝不能要求用户为了“同步程序真相”去修改第二份公式。

这是本文所有设计推导的出发点。

---

# 1. 权威层级与本文边界

本文不重新定义 DualJ 已冻结的核心宪法。

本文服从现有层级：

```text
DUJ-0001 Frozen constitutional core
    >
latest normative/frozen-candidate DUJ-0003 rules
    >
DualJ Product Blueprint
    >
formal syntax / EBNF
    >
Research Draft / chat example
    >
prototype / MLIR spelling
```

本文主要整合以下已有研究：

- `DUJ-0001_SOURCE_SEMANTIC_AUTHORITY_DRAFT_C_FROZEN_CANDIDATE.md`
- `DUJ-0001_RESEARCH_ADDENDUM_D_ASSURANCE_AND_VALIDATION.md`
- `DUJ-0002_PROOF_GUARD_FALLBACK_*`
- `DUJ-0003_*`
- `DUALJ_STRUCT_ARCHITECTURE_AND_PRODUCTION_ROADMAP.md`
- `DUALJ_MANY_BODY_SYSTEMS_RESEARCH.md`
- `DUALJ_ULTIMATE_PRODUCT_BLUEPRINT_V1_1.md`
- Machine Environment / Contract research
- Representation-aware optimization research
- Step 239 Reference Execution runtime constitution

本文不是：

- 新的语言语法规范；
- 新的 Struct production mission；
- Step 240 的 scope expansion；
- `.policy` 最终语法冻结；
- ABI/FFI 最终规范；
- concurrency 最终规范；
- distributed runtime 最终规范；
- novelty claim。

---

# 2. 第一原则：Formula Single-Source Invariant

本文建议把用户已经明确重申的基本原则在研究中称为：

```text
Formula Single-Source Invariant
```

名称暂不冻结，规则本身是核心。

规则：

> **所有应用层物理公式、数学关系、科学模型、状态转移关系、算法语义，只能由 `.duj` 的 Source Semantic Closure 定义。**

例如：

```duj
function force(a: Particle, b: Particle) -> Vec3
    # 权威物理公式
    ...
end
```

`.policy` 可以决定：

```text
target force {
    prefer gpu
    prefer vectorize
    prefer ...
}
```

但 `.policy` 不可以保存另一份：

```text
force_formula = ...
```

更不可以保存：

```text
if gpu:
    F = formula_A

if cpu:
    F = formula_B
```

除非 `formula_A / formula_B` 本身已经由 `.duj` 的 source contract 明确声明为允许的语义选择。

---

# 3. 最强用户验收测试

DualJ 应长期满足下面这个极其简单但极强的用户测试：

```text
昨天：
    physics.duj = Theory A
    simulation.policy = P

今天：
    Theory A -> Theory B

用户只修改：
    physics.duj

用户不修改：
    simulation.policy
```

正确系统必须保证：

```text
1. 新运行语义来自 Theory B
2. 旧 Theory A 不可能从 policy / cache / native variant 里复活
3. 旧 policy 如果仍合法，可继续使用
4. 旧 policy 如果不再适用，重新规划 / fallback
5. stale optimized artifact 自动失效
6. generic/reference execution仍正确
7. 用户可以稍后为了性能重新 tune policy
8. 但不需要为了 correctness 同步修改 policy
```

若未来 DualJ 出现：

> “你改了 Hamiltonian，所以还要去 `gpu.policy` 改 Hamiltonian。”

则架构失败。

---

# 4. Formula 不只指一行数学表达式

本规则中的 “formula” 应广义理解。

属于 `.duj` 的通常包括：

```text
interaction law
Hamiltonian
Lagrangian
force law
boundary condition
time evolution
integrator 的数学定义
collision rule
transition rule
random process semantics
RNG statistical contract
physical cutoff
physical timestep
convergence / termination semantics
observable definition
error behavior
numeric envelope
approximation envelope
quality/accuracy contract
```

例如：

```text
F_i = sum_j F(r_i, r_j)
```

当然属于 `.duj`。

但下面这些也可能同样属于 `.duj`：

```text
dt = 1e-3 的物理/算法意义
cutoff = r_c
每个 pair 是否必须计算
Monte Carlo transition kernel
shot count 如果 raw shots 是 observable
reduction order 如果 source numeric semantics 要求逐位复现
```

因此不能只用：

```text
“看起来像公式的东西”
```

来区分 WHAT/HOW。

真正的标准是：

> **改变它会不会改变 source-defined application meaning / observable contract？**

如果会，默认属于 `.duj` 或其显式 source contract。

---

# 5. Algorithm 与 Implementation Algorithm 必须区分

“algorithm”这个词很容易让 `.policy` 边界变模糊。

必须区分：

## 5.1 Application-semantic algorithm

例如：

```text
Velocity Verlet
Runge-Kutta 4
Metropolis transition
Barnes-Hut with theta = ...
Particle Mesh approximation
specific quantum estimator
```

如果这些选择影响：

- 结果；
- rounding envelope；
- approximation error；
- statistical process；
- observable；

则是 `.duj` 权威语义。

---

## 5.2 Implementation algorithm

例如一个已经被证明满足同一 source operation contract 的：

```text
scalar matmul
SIMD matmul
GPU tiled matmul
vendor GEMM
different exact lookup structure
different exact accumulation strategy
different legal sorting implementation
```

这些可以成为 `.policy` 的 HOW 选择。

因此：

> `.policy` 可以选择实现算法，但不能未经 source 授权选择不同的应用数学。

---

# 6. Approximation 是最危险的边界

例如：

```text
exact O(N^2) gravity
Barnes-Hut
Fast Multipole
Particle Mesh
```

不能因为它们都“算 gravity”就全部进入 `.policy`。

如果 `.duj` 定义的是严格 exact model：

```text
exact interaction
```

`.policy` 无权偷偷改成 Barnes-Hut。

只有 `.duj` 明确声明：

```text
允许 approximation family
允许误差 <= epsilon
允许 estimator confidence >= ...
```

之后，`.policy` 才可以在这个 source-authorized envelope 中选择：

```text
which approximation
which tolerance realization
which sample count
which backend
which error-mitigation strategy
```

所以：

```text
Execution transformation
    can change realization

Algorithmic approximation
    requires source authority
```

---

# 7. 第二原则：No Formula Echo

`.policy` 不应该维护 `.duj` 公式的镜像副本。

错误模式：

```text
physics.duj:
    F = G*m1*m2/r^2

physics.policy:
    force_exponent = 2
    gravity_constant = G
```

如果这些 policy 值只是为了复制 source 数学定义，那么：

```text
source truth
    duplicated
```

以后用户把理论改为另一种力律时，就有两份需要同步。

正确模式应该是：

```text
physics.duj
    defines force relation

compiler
    derives operation/data facts

.policy
    reasons from derived facts
```

例如 `.policy` 可以知道：

```text
this region is pure
this region is compute-heavy
this region reads positions
this region mutates forces
this region is vectorizable under condition Q
this region has shape N
```

但不要求用户重新写：

```text
F(r) = ...
```

---

# 8. Formula Opacity 不等于 Compiler Blindness

不能把“No Formula Echo”误解成：

> `.policy` / compiler 完全不能分析 `.duj` 的计算结构。

那会严重限制优化。

正确区分：

```text
Formula Authority
    only .duj

Formula Analysis
    compiler may analyze

Derived Facts
    policy may consume

Alternative Formula Authority
    policy may NOT create
```

例如 compiler 可以从 `.duj` 自动推导：

```text
elementwise
reduction
stencil
matrix multiplication
pure region
read-only region
affine access
loop dependence
known shape
known sparsity contract
```

`.policy` 可以根据这些事实做 HOW 决策。

关键是：

> **这些事实是从当前 `.duj` 自动派生的，不是用户需要在 `.policy` 中同步维护的第二份科学模型。**

---

# 9. 第三个原则：No Semantic Backedge

整个系统的信息流应该是单向的：

```text
.duj semantics
    ↓
derived facts
    ↓
.policy planning
    ↓
verified physical execution
```

普通 safe application semantics 中不允许反向：

```text
selected layout
selected GPU
policy result
optimizer success
actual assembly
        ↓
change .duj meaning
```

因此 ordinary `.duj` 不能因为：

```text
“compiler vectorized this loop”
```

而选择另一套公式。

也不能因为：

```text
“policy selected GPU”
```

而改变物理模型。

如果 source 本来就需要观察机器：

```text
measure physical GPU behavior
requires specific instrument/device
requires StableAddress
requires fixed ABI
```

那必须通过 source contract 主动把这个事实提升进 source semantic closure。

---

# 10. Struct North Star

当前 Struct North Star 保持不变：

> **DualJ Struct 是 nominal semantic value；其字段通过 logical place 访问；FieldPlace 不是 Binding、不是 lifetime origin、不是 physical address；字段可以承载 child ValueInstance；whole Move 迁移 aggregate ownership graph；structural Copy 在合法时产生 fresh semantic graph；physical layout 只是 realization。**

因此：

```text
Struct
    != C struct memory layout
```

更不是：

```text
Struct
    = base pointer + fixed offsets
```

它首先是：

```text
nominal semantic aggregate
```

---

# 11. Struct 与 `.policy` 的真正关系

Struct 对 `.policy` 的作用不是：

> “告诉 policy 一个 C struct 长什么样。”

而是提供：

```text
logical type facts
logical field topology
ValueInstance facts
field access facts
ownership facts
lifetime facts
validity facts
cleanup facts
Copy/Move facts
source representation constraints
source freedoms
```

`.policy` 使用这些事实，在合法范围内规划 physical execution。

因此：

```text
Struct
    constrains policy

Struct
    also creates optimization freedom
```

这两面都很重要。

---

# 12. Struct 提供给 `.policy` 的不是公式

假设：

```duj
struct Particle
    position: Vec3
    velocity: Vec3
    mass: Float64
end

function update_force(...)
    # physics formula
end
```

`Particle` 能为 execution planner 提供：

```text
fields
field types
read/mutate patterns
ownership
storage requirements
lifetime constraints
collection size
alignment possibilities
```

而 `update_force` 的公式仍然只在 `.duj`。

`.policy` 不需要：

```text
了解或复制完整 force equation
```

它只需要 compiler 从当前程序自动产生的 execution-relevant facts。

---

# 13. Struct 的四套 topology 永远不能合并

当前 Struct 研究已经明确：

```text
Source Aggregate Topology
    用户写的 nested Struct

Semantic Relation Topology
    ownership / lifetime / dependency / cleanup / validity

Analysis Decomposition Topology
    compiler 的 BDD / SAT / TN / partition / tree decomposition

Physical Representation Topology
    AoS / SoA / scalarized / GPU / CPU / registers
```

必须：

```text
Source nesting
    !=
Semantic factorization
    !=
Analysis decomposition
    !=
Physical layout
```

`.policy` 主要作用在第四层以及整个 execution plan。

它可以使用前几层的 derived facts，但不能重写它们的 authority。

---

# 14. TypeDeclarationIdentity != SemanticType != RepresentationPlan

这一条对 `.policy` 尤其关键。

```text
TypeDeclarationIdentity
    source nominal declaration identity

SemanticType
    language semantic type

RepresentationPlan
    physical realization choice
```

所以：

```duj
struct Position
    x: Float64
    y: Float64
end

struct Momentum
    x: Float64
    y: Float64
end
```

即使 `.policy` 给它们选择完全相同的 layout：

```text
same physical layout
```

仍然：

```text
Position != Momentum
```

反过来，同一个：

```text
Particle
```

可以在不同阶段拥有不同的 physical representation。

---

# 15. Policy 永远不能决定 Copy / Move

当前 Struct 研究已经锁死：

```text
assignmentModeForType
```

不得依赖：

```text
runtime size
CPU
GPU
policy
optimization level
alignment
placement
profitability
current representation
```

所以：

```text
Copy / Move
    source/type semantics
```

`.policy` 不能说：

```text
这个 Struct 很小
所以 Move 改成 Copy
```

也不能说：

```text
GPU 上复制比较方便
所以 semantic Move 变 Copy
```

---

# 16. Semantic Move != Physical Migration

必须永久分开：

```text
Semantic Move
    same ValueInstance
    ownership carrier changes
```

与：

```text
Physical Migration
    bytes / realization move between locations
```

可能出现：

```text
semantic Move
physical data unchanged
```

也可能：

```text
semantic Move
4 GB GPU transfer happens
```

同样：

```text
no semantic Move
```

也可能因为 `.policy`：

```text
CPU -> GPU migration
```

---

# 17. Semantic Copy != Physical Replication

Semantic Copy：

```text
fresh ValueInstance
```

不等于：

```text
immediately duplicate all physical bytes
```

未来合法实现可能：

```text
copy-on-write
shared immutable backing
deduplicated storage
lazy materialization
```

前提是 source Copy contract仍然被满足。

反过来，一个 semantic ValueInstance也可能为了 read performance拥有：

```text
CPU replica
GPU0 replica
GPU1 replica
```

但这不意味着 source执行了三次 Copy。

因此：

```text
Semantic Copy
    !=
Physical Replication
```

必须成为长期 firewall。

---

# 18. Fresh semantic identity != Fresh allocation

例如 field replacement：

```text
old child V42 dies
new child V99 is installed
```

语义上：

```text
V99 is fresh
```

但如果没有：

```text
surviving dependency
StableAddress
FFI constraint
async physical use
```

implementation完全可能复用旧 allocation。

所以：

```text
fresh ValueInstance
    does not require
fresh physical memory
```

这对高性能资源复用非常重要。

---

# 19. FieldPlace != Physical Offset

```duj
state.psi
```

长期不能被定义为：

```text
base_address(state) + 24
```

它应该首先是：

```text
logical projection
```

physical realization可能：

```text
inline
separate allocation
GPU buffer
SoA column
register
compressed block
```

只要合法。

这正是 `.policy` 能改变表示而 source code 不变的基础。

---

# 20. FieldId 也不能变成 layout identity

`FieldId` 表示 source declaration 内部的 semantic projection identity。

它不是：

```text
offset
LLVM field index authority
address
ABI identity
```

所以 `.policy` 选择 SoA / packed / split storage 时，FieldId不变。

---

# 21. AoS / SoA 的正确作用对象

一个重要修正：

```text
AoS / SoA
```

通常主要是：

```text
Collection<Struct>
```

的 inter-instance layout 问题，而不是单个 Struct 的固有属性。

例如：

```duj
Particle[]
```

才真正对应：

```text
AoS:
    [x,y,z,vx,vy,vz,m]
    [x,y,z,vx,vy,vz,m]
    ...

SoA:
    x[]
    y[]
    z[]
    vx[]
    vy[]
    vz[]
    m[]
```

因此长期需要区分：

```text
Intra-Value Representation
    单个 Struct 内部如何 realization

Inter-Instance Layout
    Collection 中多个 Struct 实例如何排列
```

`.policy` 不应该把二者粗暴压成一个：

```text
Struct.layout
```

---

# 22. One semantic Struct != One StorageObject

一个：

```text
SimulationState V17
```

可以逻辑上是一个 Struct。

物理上未来可以是：

```text
psi
    GPU VRAM

energy / time
    CPU memory

diagnostics
    NUMA node 1

metadata
    separate cold storage
```

因此：

```text
one Semantic Struct
    !=
one allocation
    !=
one device
    !=
one address range
```

但：

```text
ownership / cleanup / lifetime
```

仍然服从 Struct semantic graph。

---

# 23. Physical topology != Ownership topology

即使一个 Struct 被拆成：

```text
CPU piece
GPU piece
remote piece
```

也不能自动推出：

```text
三个独立 owner
```

ownership 是 source semantic relation。

placement 是 execution fact。

当前 DUJ-0003 已经明确：

```text
OwnershipDomain
DevicePlacement
AsyncCompletion
```

不能被压成一个：

```text
OnGPU
```

同理：

```text
physical split
```

不能自动变成：

```text
semantic split
```

---

# 24. Struct 的 ownership 信息既是限制，也是性能资产

例如：

## Read-only

如果 planner知道：

```text
only Read
```

未来可考虑：

```text
replicate
prefetch
cache
mirror to GPU
```

## Mutate

如果：

```text
Mutate
```

需要考虑：

```text
coherence
authoritative write path
invalidation
writeback
```

## Consume

如果：

```text
Consume
```

caller失去 semantic ownership。

这可能给 execution planner更多 storage-stealing / reuse 自由。

但注意：

> semantic Consume 是 source事实，不是 policy命令。

---

# 25. Lifetime 约束必须最小化

DualJ 已经明确：

```text
LifetimeSafe
!=
StorageStable
!=
ShapeStable
!=
Exclusive
!=
NoAlias
```

因此不能因为：

```text
存在 borrow
```

就说：

```text
policy freeze everything
```

如果某个 dependent只要求：

```text
ValueInstance lifetime
```

那么 physical relocation可能仍然合法。

只有依赖：

```text
Storage validity
```

才约束 backing replacement。

只有 source明确要求：

```text
StableAddress
```

才真正要求 physical address稳定。

这会直接扩大 `.policy` 的合法优化空间。

---

# 26. StableAddress / ABI / FFI 是 source 主动收缩 HOW 空间

普通 Struct：

```text
policy freedom
    large
```

增加：

```text
StableAddress
```

合法 realization减少。

增加：

```text
fixed ABI / repr
```

进一步减少。

增加：

```text
source-selected allocator
```

placement/reuse自由进一步缩小。

因此：

> `.duj` source contract 可以收缩 execution freedom；`.policy` 不能反向扩大 source 禁止的空间。

---

# 27. FFI 需要区分 boundary representation 与 persistent representation

两种完全不同情况：

## A. 临时边界 materialization

C call只要求：

```text
call moment:
    ABI compatible bytes
```

则内部 Struct可以：

```text
GPU SoA
    ->
temporary C-compatible materialization
    ->
C call
    ->
continue internal optimized representation
```

## B. 外部长期持有 pointer

若 foreign code：

```text
stores pointer
```

那么 source必须表达更强的：

```text
stable address / persistent layout / lifetime
```

这会长期约束 `.policy`。

这两个不能混成：

```text
“用了 FFI，所以整个程序永远 repr(C)”
```

---

# 28. `.policy` 可以很强，但 Struct 只是它的一部分

Representation / Struct planning只是 `.policy` 的一个子域。

长期 `.policy` 还可以控制：

```text
loop schedule
tiling
unrolling
SIMD
threading
work stealing
NUMA
GPU launch geometry
kernel selection
device placement
transfer overlap
prefetch
cache strategy
pipeline scheduling
compile/runtime specialization
autotuning
bounded search
distributed placement
future unknown hardware strategies
```

所以不能定义：

```text
.policy = Struct representation planner
```

正确是：

```text
Struct contributes semantic facts
to the general HOW planner
```

---

# 29. `.policy` 不能被人为限制成弱配置文件

现有 Product Blueprint 已经明确：

```text
Policy can be computationally powerful,
but semantically subordinate.
```

长期 `.policy` 可以拥有：

```text
conditions
iteration
functions
abstraction
machine queries
search
cost models
autotuning
vendor logic
AI suggestions
```

只要它最终跨越 authority boundary 时输出的是：

```text
execution proposal
constraint
preference
evidence request
guard request
candidate plan
```

而不是：

```text
新的应用语义
```

---

# 30. Policy 内部计算强，不等于 Policy 有 semantic authority

未来甚至可以：

```text
AI planner
vendor planner
research planner
user planner
```

全部非常复杂。

它们可以：

```text
猜
搜索
评估
测量
rank candidate
```

但不能：

```text
mint noalias
mint semantic equivalence
mint Copy/Move permission
mint formula authority
```

因此长期架构应坚持：

```text
free proposal
    +
conservative authorization
```

---

# 31. `.policy` 可以 target 公式所在的 region，但不能拥有公式

例如：

```text
target update_force {
    prefer gpu
}
```

是合理的。

因为：

```text
update_force
```

只是一个 source SemanticId / callable target。

但：

```text
target update_force
```

不意味着 `.policy` 拥有 `update_force` 的数学定义。

这个 distinction 对 formula change 非常关键。

---

# 32. 新核心发现：Native / External Variant 不能只按名字绑定

考虑：

```duj
function force(...)
    # Formula A
end
```

policy：

```text
target force {
    prefer native_kernel_X
}
```

后来用户只改 `.duj`：

```duj
function force(...)
    # Formula B
end
```

如果 runtime 仍然因为：

```text
function name == "force"
```

就调用 `native_kernel_X`，

那么旧 Formula A 可能悄悄复活。

这是严重架构错误。

因此：

> **外部/native/缓存 specialization 必须绑定到当前 source semantic contract，而不是仅绑定 source name。**

---

# 33. Semantic Compatibility Binding

本文提出一个强研究候选：

```text
Semantic Compatibility Binding
```

名字暂不冻结。

核心：

```text
external/native implementation
        must be compatible with
current source semantic operation
```

可能使用：

```text
semantic fingerprint/hash
verified lowering relation
translation validation
registered operation contract
proof certificate
guarded capability contract
```

具体机制以后研究。

但必须满足：

```text
formula changes
    ->
semantic compatibility identity changes or revalidation required
    ->
old specialization cannot silently execute
```

---

# 34. Formula change 必须自动 invalidate stale plan

因此 future plan/cache key不能只包含：

```text
function name
policy name
GPU model
```

至少概念上还要绑定：

```text
current source semantic fingerprint
relevant source contracts
numeric contract
policy version
deployment contract
machine capabilities
verifier/compiler evidence version
```

这样：

```text
Formula A -> Formula B
```

即使：

```text
function name unchanged
```

旧 optimized plan也会：

```text
invalid
```

然后：

```text
reverify
replan
fallback
```

---

# 35. Semantic hash != source text hash

这个 distinction 也很重要。

如果用户只改：

```text
comment
whitespace
formatting
```

不应该因为 source bytes变化就一定让所有 optimized plans语义失效。

长期更合理的是分别存在：

```text
source/artifact hash
semantic fingerprint/hash
```

已有 DualJ assurance research 已经提出：

```text
separate semantic hash / artifact hash
```

Struct–policy integration 应继续沿用。

---

# 36. Formula Change Independence Test

建议未来建立强回归测试：

## FPI-T01 — Formula body change

1. `force.duj` 定义 Formula A。
2. policy P 选择 optimized path。
3. build / run 与 reference oracle一致。
4. 只改 `.duj` 为 Formula B。
5. `.policy` 文件完全不改。
6. old plan/cache存在。
7. build / run。

必须：

```text
old plan rejected or revalidated
new result follows Formula B
reference/optimized differential PASS
```

---

# 37. FPI-T02 — Constant change

`.duj`：

```text
parameter a = 1
```

改为：

```text
parameter a = 2
```

如果这个常数属于 source semantics：

```text
policy cannot retain old semantic constant
```

policy可以根据新的 derived workload重新优化，但不能要求同步更新：

```text
policy_a = 2
```

---

# 38. FPI-T03 — Formula shape changes, policy target survives

例如：

```text
old:
    simple pair force

new:
    pair force + correction term
```

policy：

```text
target force {
    prefer gpu
}
```

可以继续存在。

但 compiler必须重新推导：

```text
operation graph
effects
accesses
required capabilities
```

如果旧 GPU strategy仍合法：

```text
use it
```

否则：

```text
replan/fallback
```

用户不必同步复制 correction term。

---

# 39. FPI-T04 — Stale native kernel

公式变化后：

```text
cached native kernel
```

若没有 current semantic compatibility evidence：

```text
must not execute
```

这是必须的 negative test。

---

# 40. FPI-T05 — Policy hard requirement

如果用户自己写了：

```text
prove some_property
```

公式变化后这个 proof失败：

```text
POLICY_UNSATISFIED
```

可以发生。

但：

```text
SOURCE INVALID
```

不能因此发生。

用户如果坚持这个特定 performance profile，可以选择修改 policy。

但程序 correctness 不需要 policy 同步公式。

---

# 41. Formula independence 不等于 “policy 永远不需要 retune”

必须区分：

```text
correctness maintenance
```

与：

```text
performance tuning
```

物理公式改变后：

```text
correctness:
    only .duj change required

performance:
    old policy may no longer be optimal
    user may optionally retune
```

这是合理的。

DualJ 的承诺不是：

> “任何公式改动后旧 policy 永远最佳。”

而是：

> **“任何公式改动后旧 policy 永远不能成为第二份语义真相。”**

---

# 42. Derived-Fact Interface

为了真正实现“只改 `.duj`”，`.policy` 最好主要消费：

```text
compiler-derived execution facts
```

而不是让用户复制 source facts。

候选事实包括：

```text
SemanticId
SemanticType
FieldId / projection
Read / Mutate / Consume
purity/effect class
shape
size
alignment evidence
alias/access footprint evidence
reduction pattern
loop dependence
parallelism opportunities
storage validity constraints
source numeric contract
available implementation variants
```

这些都来自当前 source analysis。

---

# 43. Policy 可以观察 operation structure，但不能 author operation semantics

例如：

```text
this region is a reduction
```

是 derived fact。

policy可以：

```text
prefer tree reduction
```

但如果 source numeric contract要求 strict sequential Float64 rounding：

```text
tree reduction may be illegal
```

所以 verifier必须再检查 numeric semantics。

`.policy` 不能因为：

```text
tree reduction faster
```

自行扩大 rounding envelope。

---

# 44. Floating-point 是 Formula Single-Source 的关键压力测试

同一数学公式：

```text
a + b + c + d
```

不同 schedule可能改变 floating-point rounding。

所以：

```text
same mathematical formula
```

不一定等于：

```text
same source numeric semantics
```

因此：

- reassociation；
- FMA；
- parallel reduction；
- fast-math；
- approximate reciprocal；

是否允许，必须由 `.duj` numeric contract决定。

不能由 `.policy` 自己决定：

```text
precision doesn't matter
```

---

# 45. RNG / stochastic program 同样如此

例如：

```text
Monte Carlo
random scattering
quantum sampling
```

`.policy` 并不能因为 parallelization 更方便，就随意改变：

```text
RNG stream
random draw order
sample count
distribution semantics
seed/replay contract
```

除非 `.duj` 只约束更宽的 statistical semantics，并明确允许这些 execution freedoms。

---

# 46. Struct representation planning 必须是联合执行规划的一部分

不能设计三个互不相关的 optimizer：

```text
StructLayoutPlanner
LoopPlanner
DevicePlanner
```

然后各自独立做“最优”决定。

因为：

```text
layout
schedule
device
memory capacity
transfer cost
kernel choice
```

高度耦合。

例如：

```text
SoA
```

可能让 GPU kernel更快，

但如果前后两个 CPU kernel要求 AoS，conversion cost可能使总时间更差。

因此 `.policy` 长期应优化：

```text
execution trajectory
```

而不只是：

```text
instant layout
```

---

# 47. Pointwise best layout != globally best execution

例：

```text
Kernel A:
    SoA = 1 ms
    AoS = 2 ms

Kernel B:
    AoS = 1 ms
    SoA = 2 ms

AoS <-> SoA:
    10 ms
```

局部选最优：

```text
A = SoA
B = AoS
total = 12 ms
```

一直 AoS：

```text
2 + 1 = 3 ms
```

所以 `.policy` 应长期考虑：

```text
future uses
transition cost
capacity
placement
conversion
```

---

# 48. Representation Trajectory

强研究候选：

```text
Representation Trajectory
```

不是：

```text
Struct type -> permanent layout
```

而是：

```text
construction
    CPU-friendly

simulation
    GPU SoA

diagnostics
    CPU read replica

checkpoint
    serialization representation
```

同一个 logical ValueInstance 在不同阶段可以有不同 physical realization。

---

# 49. One ValueInstance -> 0/1/many realizations

当前 Struct 架构已经允许：

```text
logical aggregate
    ->
0 / 1 / many StorageObjects
```

长期进一步可考虑：

```text
(ValueInstance, content version)
    ->
multiple realizations
```

例如：

```text
CPU current
GPU0 current read replica
GPU1 current read replica
```

但这属于 future runtime research，不进入 Struct v0。

---

# 50. Use-sensitive realization

OpenXLA Shardy 的一个重要先行启发是：

> 同一个逻辑 tensor 的不同 uses 可以有不同 sharding，并在需要时 reshard。

DualJ 长期同样不应强制：

```text
one ValueInstance = one globally current physical layout
```

对于不同 uses：

```text
CPU use -> host realization
GPU use -> GPU realization
```

可以共存。

但 semantic identity仍然只有 source一份。

---

# 51. Content version != ValueInstance identity

未来异步/coherence research可能需要：

```text
V42 @ content epoch e7
V42 @ content epoch e8
```

表示：

```text
same semantic identity
content changed through legal mutation
```

而 replacement：

```text
V42 dies
V99 created
```

是完全不同的事件。

不要把：

```text
mutation
replacement
replication
migration
```

压成一个 generation 状态。

---

# 52. Async realization 不能污染 source legality

如果 `.policy` 选择：

```text
submit Read(A) to GPU asynchronously
```

之后 source合法执行：

```text
Mutate(A)
```

HOW layer不能说：

> “因为我选择了 async GPU，所以 source mutation 现在非法。”

正确实现只能：

```text
wait
snapshot
version
retain old realization
choose another plan
fallback
```

因此：

> **Policy-created implementation obligations must not shrink source legality.**

---

# 53. Policy-created dependencies 必须由 policy/runtime 自己承担

更一般：

```text
HOW creates:
    async task
    replica
    temporary
    transfer
    cache
    speculative work
```

这些产生的新 execution obligation：

```text
cannot become
new source ownership/lifetime restriction
```

除非 source contract本来就声明对应 execution guarantee。

---

# 54. Semantic cleanup != Physical reclamation

DualJ 已有核心：

```text
logical lifetime end
    !=
physical storage reclaim instant
```

异步执行下应继续细分：

```text
semantic lifetime end

source-visible cleanup obligation

implementation execution retirement

physical storage reclamation
```

如果 GPU 旧任务仍在使用 backing：

```text
semantic V can be dead
physical storage may remain
```

但 source不能因为 backing还在就“复活” V。

---

# 55. Representation transition 应 transactional

例如：

```text
CPU AoS
    ->
GPU SoA
```

可能需要：

```text
allocate
copy
convert
validate
compile/load specialized kernel
```

若中途：

```text
OOM
device lost
guard failed
certificate failed
```

不能先破坏旧合法 realization。

长期原则：

```text
prepare
verify
commit
```

失败：

```text
discard candidate
keep old valid realization
```

---

# 56. Epoch-validated representation commit

如果后台从：

```text
V42 content e7
```

构造 GPU candidate，

构造过程中 source mutation变成：

```text
V42 content e8
```

则 e7 candidate完成后不能直接成为当前 realization。

必须：

```text
check input semantic/content epoch
```

不匹配时：

```text
discard
retain old snapshot for existing task
recompute
or legally reconcile
```

这是 future strong research candidate。

---

# 57. Logical field independence != Physical noalias

不能因为：

```text
Field A != Field B
```

或：

```text
V42 != V43
```

就直接生成：

```text
LLVM noalias
```

未来：

```text
COW
shared immutable backing
compressed dictionary
deduplication
```

都可能让不同 semantic values共享 physical resources。

反过来：

```text
same StorageObject
```

的两个 planned footprints也可能完全不重叠。

因此 backend alias facts必须来自：

```text
actual planned access footprint
```

而不是 semantic identity差异。

---

# 58. `.policy` 的 precondition 不只是 prove / guard

未来 optimized kernel可能要求：

```text
aligned
contiguous
SoA
GPU resident
specific layout
```

除了：

```text
prove
guard
unsafe assume
```

还有一个重要 HOW：

```text
construct the required property
```

例如：

```text
allocate aligned copy
pack contiguous buffer
convert to SoA
transfer to GPU
create safe snapshot
```

所以长期 precondition resolution 可以是：

```text
existing proof
or
runtime guard
or
verified property construction
or
unsafe obligation
or
different plan / fallback
```

这不改变公式，只改变 realization。

---

# 59. Implementation variant 必须实现 current source semantics

未来可能存在：

```text
generic CPU variant
SIMD variant
GPU tiled variant
vendor accelerator variant
```

它们都必须满足：

```text
same source operation contract
```

而不是每个 variant 自己带一份 physics formula。

正确：

```text
.duj semantic operation
        ↓
implementation compatibility proof
        ↓
variant
```

错误：

```text
CPU formula
GPU formula
vendor formula
policy formula
```

---

# 60. Source change → automatic variant revalidation

因此 external variant registry必须避免：

```text
function_name -> kernel
```

长期更接近：

```text
current semantic operation
    +
numeric contract
    +
effect contract
    +
access contract
        ->
eligible implementation variants
```

source公式变化后：

```text
eligible set
```

自动重新计算。

---

# 61. `.policy` 只应引用稳定 semantic target

长期 policy target应该优先：

```text
Callable SemanticId
Region SemanticId
TypeDeclarationId
FieldId
Collection/allocation site semantic identity
```

而不是：

```text
source line 123
LLVM struct field #2
offset 24
0x7f...
```

这样 `.duj` source refactor和lowering变化不容易把policy绑错对象。

---

# 62. 但 target stability 不能代替 semantic compatibility

即使：

```text
Callable SemanticId force
```

没有变化，

body formula可能变化。

所以：

```text
stable target identity
```

只能回答：

> “policy仍然指的是哪个 source entity？”

不能回答：

> “旧 implementation仍然实现它吗？”

后者必须重新验证 semantic compatibility。

这是非常重要的两个层次。

---

# 63. `.policy` 可以 target-specific，不必强制 hardware-agnostic

“不要限制 policy”意味着：

```text
portable capability policy
```

和：

```text
NVIDIA-specific policy
AMD-specific policy
custom-FPGA policy
```

都应该可能存在。

允许：

```text
if device_family == X:
    choose strategy A
```

不允许：

```text
if device_family == X:
    therefore formula/Move/noalias is correct
```

硬件身份可以影响 HOW。

不能产生 WHAT authority。

---

# 64. Machine capability 可以决定 feasibility，不能决定 formula

例如 custom accelerator支持：

```text
native distance
FP64
vector width 1024
```

policy可以：

```text
use native distance
```

前提是它已经是 current `.duj` operation 的合法 implementation。

不能因为 accelerator有一个：

```text
approx_distance
```

就偷偷替换 source exact distance。

---

# 65. Formula change 与 machine change 是两个独立轴

应长期满足：

```text
change formula:
    semantic fingerprint changes
    execution plan revalidated
    machine contract may stay same

change machine:
    semantic fingerprint stays
    execution plan reselected
    formula stays same
```

这就是 WHAT / HOW 真正解耦。

---

# 66. Formula change 与 policy change 也是两个独立轴

```text
change .duj formula:
    program meaning changes

change .policy:
    implementation strategy changes
    program meaning must not
```

这提供一个很强的 differential testing matrix。

---

# 67. 四种 Change Impact 应区分

| 变化 | Semantic meaning | Policy plan | 用户是否需同步另一份公式 |
|---|---|---|---|
| `.duj` formula change | 变化 | 必须 revalidate/replan | **不需要** |
| `.duj` Struct semantic change | 变化 | revalidate/replan | 不需要第二份 semantic schema |
| `.policy` change | 不应变化 | 变化 | 不适用 |
| machine change | 不应变化 | 变化 | 不适用 |

---

# 68. Policy plan cache 的最小安全思想

未来缓存不能仅按：

```text
policy hash
hardware model
```

概念上至少要覆盖：

```text
source semantic fingerprint
source contract version
numeric contract
policy version
deployment baseline
machine capability contract
relevant runtime fact schema
compiler/verifier version
implementation variant identity
```

否则 stale plan可能跨 formula change复用。

---

# 69. `.policy` 不能让 optimization failure 变 formula failure

如果 formula变化后旧 policy不适用：

```text
optimization failed
```

正确：

```text
replan
fallback
POLICY_UNSATISFIED
```

错误：

```text
source semantics changed to old plan
UB
silent wrong physics
```

---

# 70. Reference execution 是这条原则的重要保险

DualJ 的 reference executor / semantic oracle 长期非常重要。

它提供：

```text
.duj semantic execution
```

作为：

```text
optimized policy execution
```

的 differential oracle。

因此 formula change test可以直接：

```text
reference run after source change
vs
optimized run after source change
```

任何 stale policy/native kernel都应该立即暴露。

---

# 71. Struct 与 `.policy` 的用户收益

最终用户应该获得：

## 71.1 科学模型集中

```text
一个地方维护 physics
```

而不是：

```text
CPU physics
GPU physics
CUDA physics
policy physics
```

## 71.2 数据模型可读

用户仍然写：

```duj
struct Particle
    position: Vec3
    velocity: Vec3
    mass: Float64
end
```

而不为了 GPU 被迫手写：

```text
x[]
y[]
z[]
vx[]
vy[]
vz[]
mass[]
```

## 71.3 性能策略可单独演进

机器换了：

```text
policy / AUTO changes
```

理论不换：

```text
.duj stays
```

## 71.4 理论变化可单独演进

理论换了：

```text
.duj changes
```

机器策略：

```text
revalidated automatically
```

## 71.5 Correctness 与 tuning 分离

用户可以先：

```text
make model correct
```

再：

```text
tune execution
```

不用同时维护两套数学。

---

# 72. Prior Art：Halide

Halide 已经明确展示了：

```text
algorithm
    !=
schedule
```

官方 scheduling tutorial甚至明确强调 schedule不应改变algorithm意义，并展示：

```text
inline
compute_root
compute_at
tile
vectorize
parallelize
```

如何改变执行顺序、存储、局部性和并行性。

因此 DualJ 绝不能 claim：

> “首次把算法和 schedule 分离。”

DualJ 应学习 Halide 的核心经验：

> 用户可以探索 HOW，而不应该破坏 WHAT。

但 DualJ 范围更广，需要同时处理：

```text
ownership
lifetime
Struct nominal identity
failure
cleanup
numeric contracts
heterogeneous placement
policy evidence
```

---

# 73. Prior Art：Legion

Legion 对 Struct–policy 特别重要。

它明确区分：

```text
logical region
physical instance
```

logical region没有固定 placement/layout；

mapping过程选择 physical instance。

Legion Structure Slicing 又进一步把：

```text
fields
```

纳入 logical data model，并支持：

```text
AoS
SoA
hybrid
```

以及 field-level non-interference 和 data movement reduction。

因此：

> “logical fields 与 physical layout 分离”不是 DualJ 新颖点。

DualJ 需要在这个先行之上继续整合：

```text
ValueInstance
Copy / Move
lifetime
ordered cleanup
source numeric semantics
formula single-source authority
```

---

# 74. Prior Art：Kokkos

Kokkos `View` 明确区分：

```text
LayoutType
MemorySpace
MemoryTraits
ExecutionSpace
```

并且默认 layout会根据 execution space选择。

这说明：

```text
compute target
memory placement
layout
```

本来就是耦合的 HPC 设计问题。

DualJ 不应该把这些全塞回 `.duj` scientific code。

相反：

```text
.duj
    semantic data

.policy
    execution choices
```

更符合 DualJ 目标。

---

# 75. Prior Art：OpenXLA Shardy

Shardy 特别有两个启发：

1. 用户可以只给部分 sharding constraint，其余通过 propagation完成；
2. 同一个 tensor 的某个 subset of uses 可以拥有特定 sharding，而其他 uses可以不同，并在需要时 reshard。

这支持本文的两个结论：

```text
.policy may be partial specification
```

和：

```text
one semantic value does not require one global physical realization
```

---

# 76. Prior Art：MLIR Transform Dialect

MLIR Transform Dialect证明：

```text
transform IR
```

可以与：

```text
payload IR
```

分离。

它还明确处理：

```text
transform handle
payload mutation
handle invalidation
recoverable / irrecoverable transformation failure
```

这对 `.policy` IR 有很强启发。

但 DualJ 不能直接把 Transform Dialect当 semantic verifier。

MLIR Transform可以承载 transformation orchestration；

DualJ仍然必须自己决定：

```text
source semantics
policy legality
ownership
numeric validity
formula authority
```

---

# 77. Prior Art：MLIR Side Effects & Speculation

MLIR官方区分：

```text
memory effects
undefined behavior
nontermination
non-local control flow
speculatability
```

这提醒 DualJ：

> “结果一样”并不足以授权 policy随便提前、重复或丢弃计算。

如果 `.policy` 做：

```text
prefetch
speculative execution
run both branches
duplicate remote task
```

必须确认额外执行不会：

```text
trap
I/O
mutate source-visible state
perform observable allocation
invoke destructor
change failure behavior
```

这属于以后 policy execution research。

---

# 78. Prior Art：Futhark

Futhark uniqueness类型展示了：

```text
pure value-level update semantics
```

可以在unique条件下通过：

```text
in-place physical update
```

高效实现。

这支持 DualJ：

```text
semantic identity / value semantics
    !=
physical allocation strategy
```

以及：

```text
ownership facts can enable storage reuse
```

但 Futhark 的 type/alias设计与 DualJ并不相同，不能直接照搬。

---

# 79. Prior Art：Cogent

Cogent特别重要，因为它证明：

```text
functional value semantics
```

可以由：

```text
imperative update semantics
```

refine，并通过 linear types保障 destructive update不可被source观察成错误alias行为。

DualJ 可以借鉴这种“高层语义与低层实现分离 + refinement”的思想。

但 DualJ 的 `ValueInstance / OwnerCarrier / .policy / dynamic heterogeneous realization` 是不同架构组合。

---

# 80. Prior Art：Dargent

Dargent 提供另一个关键校准：

当：

```text
layout
```

本身是：

```text
protocol
ABI
hardware register
external interface
```

的正确性要求时，

layout就不再只是性能 HOW。

它需要进入 source-visible contract / verified layout refinement。

这与 DualJ 的：

```text
physical facts non-semantic by default
source may explicitly promote them
```

高度一致。

---

# 81. 当前不能 claim 的 novelty

禁止宣称：

```text
DualJ 首次分离 algorithm/schedule
DualJ 首次分离 logical/physical data
DualJ 首次允许 AoS/SoA 自动选择
DualJ 首次让 runtime 搬数据
DualJ 首次使用 ownership 做 in-place optimization
DualJ 首次使用 transformation meta-language
DualJ 首次动态 sharding
```

这些都有强 prior art。

---

# 82. 目前真正值得研究的组合

当前 strongest research candidate 不是某一项功能，而是组合：

```text
Source Formula Single Authority
+
general-purpose scientific language
+
nominal Struct semantics
+
ValueInstance
+
OwnerCarrier
+
ValidityDomain
+
type-determined Copy / Move
+
ordered cleanup
+
source numeric / approximation contracts
+
computationally powerful but semantically subordinate .policy
+
machine capability contracts
+
verified representation/execution planning
+
proof / guard / fallback / unsafe evidence separation
+
reference semantic oracle
```

状态：

```text
STRONG RESEARCH DIRECTION
NO NOVELTY CLAIM
PRIORITY AUDIT INCOMPLETE
```

---

# 83. No-Go 1：No Formula Duplication

任何设计如果要求用户把：

```text
physics formula
```

同时写在：

```text
.duj
.policy
```

两处，

则 Reject。

---

# 84. No-Go 2：No Name-Only Native Binding

任何 external/native implementation如果只通过：

```text
function name
```

永久绑定，而不重新验证 current source semantic body/contract，

则 Reject。

---

# 85. No-Go 3：No Policy-Selected Physics

`.policy` 不得：

```text
select formula A vs B
change Hamiltonian
change physical cutoff
change physical timestep
change stochastic rule
change observable
```

除非 `.duj` 已经明确把这些变化授权为 source-level alternatives。

---

# 86. No-Go 4：No Layout-Derived Semantics

不能：

```text
because layout is SoA
    field MoveOut becomes legal
```

也不能：

```text
because GPU layout
    lifetime is extended
```

physical representation不能反向授权 semantics。

---

# 87. No-Go 5：No Identity-to-NoAlias Leap

```text
different ValueInstance
```

不能直接推出：

```text
physical noalias
```

必须证明 planned physical accesses。

---

# 88. No-Go 6：No Borrow-Freezes-Everything Rule

存在 borrow不代表：

```text
no relocation
no layout change
no device move
```

必须检查 borrow真正依赖哪些 ValidityDomains。

---

# 89. No-Go 7：No Pointwise Struct Optimization

每个 Struct独立选择自己的最佳 layout/device，一般不能推出 global最佳。

原因：

```text
shared VRAM
NUMA
bandwidth
transfer path
kernel interaction
conversion cost
```

是全局耦合的。

---

# 90. No-Go 8：No Formula-Insensitive Cache Reuse

source semantic formula改变后，任何依赖旧语义的：

```text
plan
native variant
translation-validation certificate
specialization cache
```

必须失效或重新验证。

---

# 91. No-Go 9：No Policy-Created Source Restriction

policy 自己选择 async / GPU / replica后产生的 implementation obligation，

不能反过来让原来合法 `.duj` 操作非法。

---

# 92. No-Go 10：No Policy as Only Guarantee Holder

例如：

```text
constant-time
replayability
accuracy
memory budget
fixed device if experiment depends on it
```

如果是 source correctness/guarantee，

不能只写在 `.policy`。

删掉 `.policy` 后 guarantee仍然必须存在。

---

# 93. Proposed Research Law A — Formula Change Independence

候选表述：

> **For source-correctness purposes, changing an application formula or scientific relation requires modification only of the `.duj` semantic source. Any cached, specialized, native, policy-selected, or representation-specific implementation that depended on the previous source semantics must be automatically invalidated, revalidated, replanned, or safely bypassed; it must never require maintenance of a duplicated formula in `.policy`.**

中文：

> **为了保持程序正确性，应用物理公式或科学关系的修改只需要发生在 `.duj`。任何依赖旧语义的缓存、特化、native implementation、policy plan 或 representation-specific implementation，都必须自动失效、重新验证、重新规划或安全绕过；绝不能要求 `.policy` 维护另一份公式。**

---

# 94. Proposed Research Law B — Derived-Fact Mediation

> `.policy` 应优先通过 compiler-derived semantic/execution facts理解当前程序，而不是通过用户手工复制 source formula。

这样：

```text
formula changes
    ->
compiler facts change automatically
    ->
planner adapts automatically
```

---

# 95. Proposed Research Law C — Semantic Compatibility Before Specialization

任何 optimized/native implementation进入 execution前必须建立：

```text
implementation
    satisfies
current source semantic contract
```

不能只因为：

```text
名字相同
形状相似
历史上匹配
profile说很快
```

就使用。

---

# 96. Proposed Research Law D — Physical Freedom Is Residual Freedom

`.policy` 的合法自由度可以理解为：

```text
所有 source obligations 已满足后
剩余仍未被 source 约束的 execution freedom
```

因此 source semantics应避免无必要地保证：

```text
address
layout
storage
noalias
exclusivity
```

否则会白白损失 HOW freedom。

---

# 97. Proposed Research Law E — Policy Retuning Is Optional for Correctness

公式变化后，用户可以因为性能选择重新写 `.policy`。

但这是：

```text
performance maintenance
```

不是：

```text
semantic maintenance
```

这是用户体验层必须明确区分的。

---

# 98. 用户故事：冷原子 / 多体模拟

假设：

```duj
struct Atom
    position: Vec3
    velocity: Vec3
    internal_state: ...
end

function interaction(...)
    # authoritative physical model
end
```

`.policy`：

```text
target atom_collection {
    prefer ...
}

target interaction {
    prefer gpu
    prefer vectorize
}
```

后来论文推导改变：

```text
interaction law A
    ->
interaction law B
```

用户只改：

```text
interaction(...)
```

正确 compiler：

```text
re-analyze
recompute access/dependence/effect facts
invalidate old semantic specialization
reselect GPU/CPU plan
verify
run
```

而 `.policy` 中不出现：

```text
interaction law B
```

的镜像。

---

# 99. 用户故事：Struct layout 改变，physics 不变

同样的 `.duj`：

```text
Particle
force law
integrator
```

Machine A：

```text
CPU
```

policy/AUTO选择：

```text
AoS / SIMD
```

Machine B：

```text
GPU
```

选择：

```text
SoA / SIMT
```

Machine C：

```text
custom accelerator
```

选择：

```text
split representation
```

所有情况：

```text
same .duj formula
same source Struct semantics
```

这就是 DualJ 的目标价值。

---

# 100. 用户故事：Native primitive

自定义 accelerator提供：

```text
native pair_distance
```

policy可以请求：

```text
use native pair_distance
```

但 verifier必须知道：

```text
native pair_distance
implements current source-required distance operation
under current numeric contract
```

如果 source后来改成：

```text
modified metric
```

旧 native primitive不能再因为函数名仍叫 `distance` 就自动使用。

---

# 101. 用户故事：Strict vs relaxed numerics

`.duj` strict：

```text
strict Float64 behavior
```

policy想：

```text
GPU fast reduction
```

如果 reduction改变结果超出 source envelope：

```text
reject/fallback
```

如果 source明确允许：

```text
reassociation / tolerance
```

policy才获得更大 freedom。

所以 numeric authority仍然在 `.duj`。

---

# 102. Formula / Struct / Policy 三者关系的最终图

```text
                     .duj
                      │
       ┌──────────────┴──────────────┐
       │                             │
       ▼                             ▼
Scientific / Algorithm        Struct Semantics
Truth                         Nominal Values
       │                             │
formula/model                 type / fields
state transition              ValueInstance
numeric contract              ownership/lifetime
effects                       cleanup/Place
       │                             │
       └──────────────┬──────────────┘
                      │
               Semantic Analysis
                      │
                      ▼
               Derived Facts
                      │
        ┌─────────────┼─────────────┐
        │             │             │
        ▼             ▼             ▼
      Data          Compute       Machine
    freedoms       freedoms       options
        │             │             │
        └─────────────┼─────────────┘
                      ▼
                   .policy
              powerful HOW planner
                      │
                      ▼
             Candidate Execution Plan
                      │
                      ▼
                   Verifier
                      │
                      ▼
             Verified Execution Plan
                      │
                      ▼
             Physical Realization
```

最重要的缺失箭头是：

```text
.policy
    -X->
Scientific Formula Authority
```

这个箭头永远不能出现。

---

# 103. Policy Erasure 在这里的准确含义

Policy erasure不是要求：

```text
with policy
without policy

physical machine trace identical
```

显然不可能。

有policy时可能：

```text
GPU transfer
SIMD
threads
prefetch
replica
JIT
```

无policy时可能没有。

真正要求：

```text
source-visible behavior
```

仍然落在 `.duj` 允许的 semantic envelope 内，

并保持 `.duj` 声明的 extra-functional guarantees。

因此 physics formula不可能由policy添加。

---

# 104. `.policy` 的 formula-independent 目标不等于 policy 无法高度特化

`.policy` 可以非常 specific：

```text
针对某个 function
针对某个 Struct collection
针对某个 GPU
针对某个 shape range
针对某个 kernel family
```

甚至可以pattern-match当前 compiler-derived IR。

但它不能要求用户把：

```text
formula coefficients
formula equations
algorithm truth
```

再复制一份进去。

formula改变后，

高特化policy可以：

```text
become non-applicable
re-match
re-prove
re-tune
fallback
```

这不破坏根本规则。

---

# 105. Formula-specific performance hint 的安全边界

如果用户极端专家化地写：

```text
if source-derived property Q:
    use strategy X
```

可以。

但如果写：

```text
if manually duplicated formula constant == 3.14:
    use strategy X
```

并依赖它保持source correctness，

这是坏设计。

即使允许某种 formula-pattern targeting，

它也应该是：

```text
non-authoritative matching
```

匹配失败最多：

```text
optimization not applied
```

不能：

```text
execute stale semantics
```

---

# 106. Policy Meta-Program 与 Application Program

未来 `.policy` 本身可能是计算上很强的程序。

必须区分：

```text
Application Program:
    .duj
    defines WHAT

Planner Program:
    .policy
    computes HOW
```

planner可以失败：

```text
search timeout
plugin failure
cost model error
```

这些都不应自动成为：

```text
application semantic error
```

最多：

```text
policy failure
fallback
implementation limit
```

---

# 107. `.policy` 的可查询事实也需要 authority boundary

如果 future policy能读取 runtime facts，需要区分：

```text
public shape
machine capabilities
alignment
resource availability
```

与：

```text
secret scientific/application data
```

因为 device/schedule choice本身可能泄漏信息。

所以：

```text
what policy may observe
```

是 meta-execution permission问题。

但这不需要现在进入 Struct v0。

---

# 108. Policy Evidence 应可追踪到 current source semantics

一个 future plan不能只是：

```text
verified = true
```

它应能解释：

```text
which source semantic version
which contract
which proof
which guard
which machine capability
which implementation variant
which runtime epoch
```

支持了它。

formula变了，

依赖旧 semantic version的证据自动失效。

---

# 109. Explainability：用户真正应该看到什么

例如：

```text
为什么没有使用 GPU？
```

可能回答：

```text
GPU plan legal:
    YES

old native specialization:
    INVALID
    source semantic fingerprint changed

new generic GPU lowering:
    LEGAL

estimated transfer cost:
    too high

selected:
    CPU SIMD
```

而不是：

```text
optimizer decided
```

---

# 110. Build / Cache / Reproducibility

formula-only source change后：

```text
source semantic fingerprint
```

必须触发依赖计划失效。

如果 source保证 replayability：

```text
selected plan
policy version
machine contract
relevant runtime decision
```

可能还需要记录。

但这些仍然是 execution provenance，不是公式本身。

---

# 111. Struct–Policy future test matrix

建议未来至少保留：

| Case | Expected |
|---|---|
| formula change, policy unchanged | correct new semantics |
| formula change, stale native cache | reject/revalidate |
| policy removed | source semantics unchanged |
| CPU→GPU placement | ValueInstance semantics unchanged |
| AoS→SoA | Struct nominal identity unchanged |
| different layouts same nominal type | same semantic type |
| same layout different nominal types | different semantic types |
| semantic Move, no physical transfer | legal |
| no semantic Move, physical migration | legal |
| semantic Copy with shared backing | legal only if Copy contract preserved |
| field replacement reuses storage | legal when old obligations ended |
| active Storage-dependent view + relocation | reject/alternative |
| ValueLifetime-only dependent + relocation | potentially legal |
| formula strict numeric + parallel reduction | reject unless semantics preserved |
| source approximation envelope + alternate solver | policy may choose within envelope |
| native kernel keyed only by name | reject architecture |
| layout choice creates Move permission | reject |
| different FieldId implies noalias | reject |
| optimization failure changes formula result | reject |
| policy-created async makes source operation illegal | reject plan/fallback |

---

# 112. External Research Summary

本轮重新检查的主要 primary / official sources：

## Halide

- Official scheduling tutorial:  
  https://halide-lang.org/tutorials/tutorial_lesson_08_scheduling_2.html
- Formal semantics of user-schedulable Halide:  
  https://arxiv.org/abs/2210.15740

关键先行：

```text
algorithm / schedule separation
schedule should preserve algorithm meaning
```

---

## Legion

- Physical Regions:  
  https://legion.stanford.edu/tutorial/physical_regions.html
- Custom Mappers:  
  https://legion.stanford.edu/tutorial/custom_mappers.html
- Publications / Structure Slicing:  
  https://legion.stanford.edu/publications/index.html

关键先行：

```text
logical data / physical instance separation
mapping controls placement/layout
field-level structure slicing
AoS / SoA / hybrid
```

---

## Kokkos

- `View` API / layout / memory space:  
  https://kokkos.org/kokkos-core-wiki/API/core/view/view.html
- Programming Guide `View`:  
  https://kokkos.org/kokkos-core-wiki/ProgrammingGuide/View.html

关键先行：

```text
layout
memory space
execution space
```

是互相关联的 execution concerns。

---

## OpenXLA Shardy

- Compiler API:  
  https://openxla.org/shardy/compiler_api
- Propagation:  
  https://openxla.org/shardy/propagation
- Overview:  
  https://openxla.org/shardy/overview

关键先行：

```text
partial sharding constraints
propagation
use-specific sharding
resharding
```

---

## MLIR

- Transform Dialect:  
  https://mlir.llvm.org/docs/Dialects/Transform/
- Side Effects & Speculation:  
  https://mlir.llvm.org/docs/Rationale/SideEffectsAndSpeculation/

关键先行：

```text
transform IR / payload IR
handle invalidation
recoverable failure
effect modeling
speculation legality
```

---

## Futhark

- Uniqueness Types and In-Place Updates:  
  https://futhark-lang.org/blog/2022-06-13-uniqueness-types.html

关键先行：

```text
high-level value semantics
can permit lower-level in-place realization
under alias/consumption constraints
```

---

## Cogent / Dargent

- Cogent project / refinement overview / Dargent:  
  https://trustworthy.systems/projects/OLD/cogent/

关键先行：

```text
functional value semantics
imperative update refinement
verified data layout refinement
layout becomes source-relevant when external correctness depends on it
```

---

# 113. Internal Baseline Summary

本文依赖以下现有 DualJ 核心事实：

## DUJ-0001

```text
source says WHAT
policy says HOW
deployment says WHERE guarantee is claimed
runtime binding says WHICH authorized implementation is present
compiler proves/guards bridge
```

并且 safe policy：

```text
semantically erasable
cannot change source input/output/effect semantics
cannot broaden numeric behavior
cannot weaken Γ
cannot turn optimization failure into UB
```

---

## Struct Roadmap

```text
FieldPlace != Binding
FieldPlace != lifetime origin
FieldPlace != physical address

TypeDeclarationIdentity
!= SemanticType
!= RepresentationPlan

policy cannot change Copy/Move
physical layout is realization
```

---

## Many-Body Research

已经明确：

```text
interaction law
boundary condition
integrator math
random process semantics
observable
numeric/approximation envelope
```

属于 `.duj`，

而：

```text
AoS/SoA
SIMD
CPU/GPU
placement
buffer reuse
prefetch
launch geometry
safe specialization
```

通常可以成为 `.policy` 的 execution choices。

---

# 114. 本文建议加入未来 Policy Research Gate 的问题

未来单独研究，不阻塞 mainline：

## P-S1 — Formula Change Independence

验证：

```text
only .duj formula change
```

是否能自动：

```text
invalidate semantic-dependent plans
replan
fallback
```

---

## P-S2 — Semantic Compatibility for Native Variants

研究：

```text
semantic fingerprint
translation validation
contract-based implementation registry
```

中哪一种适合作为第一版本。

---

## P-S3 — Derived-Fact API

定义 `.policy` 可以稳定查询哪些：

```text
source-derived execution facts
```

而不暴露第二 semantic authority。

---

## P-S4 — Struct Representation Planning

研究：

```text
intra-value
inter-instance
use-sensitive realization
representation trajectory
```

---

## P-S5 — Plan Evidence / Invalidation

研究：

```text
source semantic change
machine change
runtime epoch change
policy change
```

如何准确 invalidate plan。

---

## P-S6 — Numeric Legality

保证：

```text
layout/schedule/device/reduction
```

不能超出 source numeric contract。

---

## P-S7 — FFI / StableAddress

研究：

```text
boundary materialization
persistent representation
```

的精确区别。

---

# 115. 当前 production Stop Lines

本文研究不得改变当前 Struct v0 stop lines。

当前仍不进入：

```text
partial Move
field MoveOut
self-relative owner+view
general escaping field projection
custom destructor
generic surface
stable ABI
FFI layout
dynamic representation trajectory runtime
multiple physical replica coherence
content epoch implementation
distributed execution
general runtime replanning
AI planner API
TN/BDD/SAT/QPU production checker
```

---

# 116. 当前主线状态

保持：

```text
Struct Architecture:
    GREEN

Semantic Type Universe:
    GREEN

Generalized Place:
    GREEN

Aggregate Ownership:
    GREEN

Construction / Failure:
    GREEN

Cleanup Hierarchy:
    GREEN

Representation Firewall:
    GREEN

Struct Semantic Foundation Production:
    CODE GO

Immediate Production Task:
    Semantic Type Universe Bridge
```

---

# 117. Trajectory

本文完成后不继续扩大 `.policy` / Struct 研究 scope。

回到：

```text
Struct v0
    ↓
Semantic Type Universe
    ↓
Nominal Types
    ↓
Generalized Place
    ↓
Aggregate Ownership
    ↓
Construction / Failure
    ↓
Field Replacement
    ↓
Callable Field Boundary
    ↓
Final Struct Adversarial Audit
    ↓
STRUCT v0 COMPLETE
    ↓
Resume Step 240
```

高级：

```text
STRUCT-F
Tensor Network
Quantum-inspired factorization
advanced representation trajectory
advanced policy runtime
```

全部：

```text
PARKED / NON-BLOCKING
```

---

# 118. 最终架构判断

Struct 与 `.policy` 的最佳关系不是：

```text
Struct asks policy how to store its fields
```

也不是：

```text
policy owns a second GPU version of the scientific program
```

而是：

> **Struct 与所有 `.duj` source semantics 一起定义“这个科学程序中的值和关系究竟是什么”；`.policy` 只利用 compiler 从这些 source semantics 派生出的事实，去规划这些值和计算在具体机器上怎样存在、怎样移动、怎样并行、怎样布局、怎样复用和怎样执行。**

最关键的是：

> **`.policy` 可以非常强，但它的强大必须体现在 HOW 的搜索空间，而不是拥有第二份 WHAT。**

---

# 119. 最终用户原则

对科学用户来说，DualJ 最终必须做到：

```text
改物理：
    改 .duj

换硬件：
    改/换 .policy，或让 AUTO 适配

调性能：
    改 .policy

改数据模型：
    改 .duj Struct

改 layout：
    通常改 .policy

改算法语义：
    改 .duj

改实现算法：
    可以由 .policy / compiler 选择，
    但必须证明仍实现当前 .duj contract
```

---

# 120. 最后一条验收标准

本文最终只需要记住一句话：

> **如果我改了物理公式，却还必须去 `.policy` 同步修改另一份公式，DualJ 就失败了。**

正确的 DualJ 应该是：

```text
one scientific truth
    .duj

many verified realizations
    .policy / AUTO / backend
```

**公式只有一份。实现可以有无数份。**

---

# Appendix A — Candidate terminology status

下列词仅为研究候选，不是冻结公共语法：

```text
Formula Single-Source Invariant
No Formula Echo
No Semantic Backedge
Semantic Compatibility Binding
Derived-Fact Interface
Representation Trajectory
Epoch-Validated Representation Commit
```

它们用于帮助研究，不应因为命名而制造新概念负担。

真正需要保留的是其对应约束。

---

# Appendix B — 一页式 Authority Matrix

| 内容 | `.duj` | `.policy` | Verifier/Compiler | Backend |
|---|---:|---:|---:|---:|
| 物理公式 | **Authority** | No | Analyze | Implement |
| 数学关系 | **Authority** | No | Analyze | Implement |
| Struct nominal identity | **Authority** | No | Preserve | Lower |
| Field semantics | **Authority** | No | Preserve | Lower |
| Copy / Move | **Authority** | No | Check | Implement |
| Lifetime / cleanup | **Authority** | No | Check | Implement |
| Numeric envelope | **Authority** | No | Check | Respect |
| Approximation authority | **Authority** | Choose only if authorized | Check | Implement |
| AoS / SoA | usually No | **Choose/Request** | Verify | Realize |
| CPU/GPU | usually No | **Choose/Request** | Verify capability/contracts | Execute |
| SIMD / tiling | No | **Choose/Request** | Verify | Execute |
| placement | No by default | **Choose/Request** | Verify | Realize |
| StableAddress | source when required | cannot weaken | enforce | preserve |
| FFI fixed layout | source when required | cannot override | enforce | preserve |
| native kernel | no duplicated formula | request/select | **compatibility authority** | execute |
| noalias | no automatic implication | request/propose | **proof authority** | consume fact |
| performance objective | No unless Γ | **Authority for preference** | optimize | execute |
| semantic result | **Authority** | No | preserve | realize |

---

# Appendix C — Recommended future compiler invariant

A future DualJ compiler should be able to assert:

```text
For every executed optimized/native plan:

    there exists current source semantic authority

    and

    every semantic-strengthening fact
        has current evidence

    and

    every implementation variant
        is compatible with the current source semantic operation

    and

    no policy-local formula or stale cached semantics
        contributes independent application truth.
```

如果这条最终能被 compiler、tests、reference executor 和 evidence ledger共同守住，

那么：

```text
physics changes
    only .duj changes
```

就不再只是一句设计口号，

而会变成 DualJ 可工程化、可审计、可测试的核心性质。
