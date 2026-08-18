# DualJ Many-Body Systems Research Program
## 从科学 many-body、实时模拟到 machine-adaptive execution 的旗舰资格领域

> **状态：Research Draft / Architecture Qualification Proposal**  
> **日期：2026-08-11**  
> **项目：DualJ**  
> **目的：研究 many-body systems 是否应成为 DualJ 的旗舰资格领域，以及它应如何反向压力测试 DualJ 的语言语义、`.policy`、Target/Device Contract、Machine Discovery、Storage、Numeric Contract 与自举路线。**  
> **重要边界：本文不是语法冻结稿，也不授权现在跳过当前 Function Result / Source / Contract IR 路线去实现 particle DSL、GPU runtime 或 distributed engine。**

---

# 0. Executive Verdict

本轮研究的结论是：

> **Many-body systems 不应只是 DualJ 的一个应用示例，而应被正式提升为 DualJ 的 Architecture Qualification Domain（架构资格领域）之一。**

原因不是“many-body 很耗算力”，而是它同时把 DualJ 最核心的几个问题推到极限：

1. **WHAT / HOW 分离是否真的成立**：相同物理、游戏或 agent 规则，能否在 CPU、SIMD、NUMA、GPU、custom accelerator 上形成完全不同的执行计划，而 `.duj` 保持稳定；
2. **Semantic identity 与 physical storage 是否真的分离**：排序、分箱、迁移、压缩、AoS/SoA/AoSoA、host/device replica 不得改变 logical entity 的身份；
3. **Policy 是否真的“计算”执行策略**：不能退化成静态配置文件，而要能基于 machine capability、workload shape、profiling evidence 选择合法实现；
4. **Numeric Contract 是否真正有约束力**：parallel reduction、floating-point reordering、atomics、duplicate compute 都会让“数学等价”与“数值等价”分离；
5. **Ownership / alias / reduction / lifetime 是否足够精确**：pair interaction 天然存在多源读取、多目标累积、共享更新与临时 buffer；
6. **Machine Discovery 是否有真实用途**：同一 many-body workload 在不同硬件上最优执行形态经常相反；
7. **Realtime deadline 是否能与 semantic authority 分离**：游戏侧要求 p99 frame time，但 Policy 不能为了赶帧偷偷改变游戏规则；
8. **Approximation authority 是否清晰**：Barnes–Hut、truncation、reduced update rate、lower fidelity 等不能因“更快”就自动成为 HOW；
9. **Explainability 是否真实**：系统必须能说明为什么某台机器采用某种 neighbor representation、layout、reduction 与 device placement；
10. **Custom hardware 是否真正 capability-driven**：一个编译器从未见过名字的模拟/真实设备，只要满足 contract，就应能参与执行计划。

因此，Many-Body Systems Gate 的任务不是“证明 DualJ 能写粒子循环”，而是：

> **证明 DualJ 能让复杂的 scientific / realtime semantics 保持稳定，同时把 data layout、search realization、parallel schedule、memory placement、device mapping 与 machine adaptation 推到非常深的层次，而且所有变化仍有可验证的语义边界。**

---

# 1. 本文与 DualJ 现有宪法的关系

本文完全继承以下长期原则：

```text
.duj
    = application semantic authority
    = WHAT

.policy
    = execution strategy
    = HOW

Target / Device / Machine Contract
    = 机器有什么、能做什么

Compiler / Verifier
    = 判断某个 HOW 是否仍然忠于 WHAT
```

并继续坚持：

```text
Binding
    != ValueInstance
    != StorageObject
    != Address Representation
```

以及：

```text
Programming Depth (.duj)
    与
Execution Depth (.policy / target)
    必须尽可能正交
```

本文特别强调：**many-body 不应导致 DualJ core language 被污染成 particle DSL。**

不建议现在加入：

```text
particle
neighbor
force
atom
entity
boid
```

之类的语言关键字。

Many-body 应首先作为：

- 标准库压力测试；
- effect/access 压力测试；
- numeric contract 压力测试；
- storage/layout 压力测试；
- policy/target 压力测试；
- machine-adaptive execution 压力测试；
- public demo / benchmark qualification workload。

如果未来确实出现不可替代、跨领域稳定的语言级 primitive，再单独通过语义 Gate 研究。

---

# 2. 为什么 many-body 是一个罕见地“正中 DualJ 靶心”的领域

Many-body workload 有一个非常特殊的结构：

## 2.1 上层语义通常非常简单

典型科学模型只需要表达：

```text
state
interaction law
time evolution
boundary condition
random process
observable
numerical requirements
```

例如 classical particles：

```text
r_i(t)
v_i(t)
m_i

F_i = sum_j F(r_i, r_j)

dr_i/dt = v_i
dv_i/dt = F_i / m_i
```

游戏或 agent world 也类似：

```text
position
velocity
state
neighbor relation
interaction rule
update rule
```

这些都很接近研究者/设计者真正想表达的数学或世界规则。

## 2.2 下层 execution space 却极其巨大

同一个逻辑模型可以有：

```text
AoS
SoA
AoSoA

sorted / unsorted
cell list
Verlet list
BVH
spatial hash
brute force

half list
full list

atomics
private accumulation
duplicate compute
colored interaction graph
two-pass reduction

scalar
SIMD
threads
SIMT
GPU
multi-GPU
NUMA
MPI

host resident
device resident
replicated
streamed
partitioned
```

这就是 DualJ 最希望从 `.duj` 中移走的复杂度。

---

# 3. 外部先行系统告诉我们的事实

本文不主张“把 WHAT 和 HOW 分开”本身具有原创性。相反，已有系统从不同方向证明了这类 separation 的现实价值。

## 3.1 Kokkos：execution / memory abstraction 已经是 HPC 的核心问题

Kokkos 官方 Programming Model 把 Execution Space、Execution Pattern、Execution Policy、Memory Space、Memory Layout、Memory Trait 作为核心抽象，让算法和数据结构能映射到不同并行和内存架构。

对 DualJ 的启发：

- execution target 不应该只是 `CPU | GPU` enum；
- memory space 是一等执行事实；
- parallel pattern 本身需要足够明确，compiler 才能判断 transformation legality；
- reduction 不是普通 `for` 的附属细节；
- hardware portability 需要同时考虑 compute 与 memory。

但 DualJ 不应照搬 Kokkos API ceremony。DualJ 的目标是让这些 execution concerns 尽量位于 `.policy` / Target 层，而不是污染 Level-1 科学代码。

## 3.2 LAMMPS：同一个物理计算在 CPU/GPU 上可能需要相反的策略

LAMMPS 的 KOKKOS backend 是非常强的现实证据。

短程 interaction 的 neighbor representation 可以选择：

```text
half neighbor list
full neighbor list
```

GPU 上 full neighbor list 虽然会重复计算 pair interaction，但可能因为避免 atomic update 而更快；CPU 上 half list 往往更划算。

同时还有：

```text
Newton on/off
neighbor thread strategy
bin size
transpose layout
host/device communication
sorting
```

这些选择都会随 hardware 和 workload 改变。

这非常接近 DualJ 想交给 Policy 的决策空间：

> **同一个物理 interaction semantics，可以有计算量更大但同步更少的实现，也可以有计算量更小但共享更新更复杂的实现。**

这意味着 DualJ verifier 不能把“执行的操作次数不同”自动视为 semantics 不同；它必须理解更深的 equivalence condition。

## 3.3 HOOMD-blue：最佳策略不仅依赖机器，还依赖当前 workload shape

HOOMD-blue 的 GPU kernels 支持 runtime autotuning。官方文档说明 tuned kernel parameters 会随 hardware、粒子数、density 等因素改变，并且系统变化后可能需要重新 tune。

对 DualJ 的直接启发：

```text
policy(
    machine capabilities,
    program semantic facts,
    workload structural facts,
    profiling/cost evidence
)
    -> CandidateExecutionPlan
```

比：

```text
policy(machine)
```

更现实。

这也意味着 future `.policy` 需要面对：

- plan validity；
- profiling feedback；
- safe replanning point；
- plan epoch；
- workload drift；
- machine state drift；
- tuning cache；
- deterministic/reproducible mode。

## 3.4 Halide：algorithm / schedule separation 是重要先行

Halide 已经把 image algorithm 与 schedule 显式分离。

因此 DualJ 绝不能宣传：

> “DualJ 第一次把算法与执行策略分离。”

真正可能形成 DualJ 独特性的，是更广的组合：

```text
general-purpose scientific systems language
+
semantic ownership/lifetime
+
numeric contracts
+
external computational policy
+
machine capability discovery
+
target/device contracts
+
adaptive execution
+
self-host/minimal bootstrap
```

## 3.5 Legion：logical data / physical realization / mapper 是另一个重要先行

Legion 让 application task 声明 logical region 访问与 privilege，然后 mapper 决定：

```text
task -> processor
logical region -> physical memory instance
```

并强调 mapper decision 应影响 performance，而不改变 correctness。

这与 DualJ 长期方向非常接近。

DualJ 需要特别吸取 Legion 的两个思想：

1. **logical object 与 physical instance 分离；**
2. **机器最好被理解为 processor / memory / transfer capability graph，而不是一个平面 device list。**

但 DualJ 不应把 Legion mapper model 直接搬进 source language。我们的 Policy 必须服从 `.duj` 的更广语义体系，包括 ownership、numeric envelope、failure semantics 等。

---

# 4. Many-body 的核心资格问题：什么属于 WHAT，什么属于 HOW？

这是整个研究的中心问题。

## 4.1 明显属于 `.duj` 的内容

通常包括：

```text
entity/body 的逻辑状态
interaction law
boundary condition
time integrator 的数学定义
random process 的语义
observable
termination condition
error behavior
numeric / reproducibility envelope
允许的 approximation envelope
合法的质量/精度退化范围
```

例如：

```text
所有距离 < r_c 的粒子对都必须贡献 Lennard-Jones force
```

如果这是物理模型的一部分，它属于 `.duj`。

## 4.2 典型可属于 `.policy` 的内容

只要 verifier 能证明保持 `.duj` semantics，通常可能包括：

```text
AoS / SoA / AoSoA

exact neighbor lookup realization
spatial bin size
sort frequency
SIMD width
thread topology
CPU/GPU selection
half/full interaction enumeration
legal accumulation strategy
memory placement
NUMA placement
host/device residency
buffer reuse
prefetch
GPU launch geometry
communication schedule
safe specialization
autotuning search
```

## 4.3 不能自动归入 Policy 的内容

以下通常直接改变 application semantics：

```text
少算一部分粒子
扩大/缩小 physical cutoff
改变 collision rule
减少 agent update frequency
删除某类 interaction
改变 integration timestep
改用 approximate long-range solver
改变 tensor truncation
改变 Monte Carlo transition rule
改变 RNG statistical semantics
```

除非 `.duj` **明确授权**这些变化。

因此最重要的规则是：

> **“它更快”永远不是进入 Policy 合法空间的充分理由。**

---

# 5. 第一个核心抽象不应是 Particle，而应是 Logical Interaction Relation

Many-body 最容易犯的设计错误，是过早加入：

```text
Particle<T>
NeighborList<T>
```

作为语言本体。

更通用、更有资格价值的研究对象是：

> **Logical Interaction Relation：哪些 logical entities 必须发生 interaction。**

概念上：

```text
R(i, j, state)
    = true / false
```

或者：

```text
neighbors(i)
    = { j | R(i,j,state) }
```

`.duj` 权威定义的是：

```text
哪些 pair / tuple interaction 属于本次 semantic step
```

而不是：

```text
如何找到这些 pair
```

这样下面这些就可能成为 execution realization：

```text
O(N^2) brute force
uniform grid
spatial hash
BVH
exact tree search
Verlet neighbor list
sorted cell list
```

前提是它们能证明枚举的 logical interaction relation 等价。

---

# 6. Interaction Relation 必须比“cutoff neighbor”更一般

真正的 many-body 不只有 pairwise distance cutoff。

未来 qualification corpus 应覆盖：

```text
pair interaction
triplet / angle interaction
bond graph
constraint graph
fixed lattice neighbors
dynamic contact graph
agent perception relation
multi-species interaction
directional interaction
field-mediated interaction
long-range all-to-all relation
```

因此 core research 不能把 interaction abstraction 锁死成：

```text
distance(i,j) < r
```

更合理的长期视角是：

```text
LogicalRelation
    +
InteractionKernel
```

但这些暂时是研究术语，不是冻结类型名。

---

# 7. Reduction / Accumulation 是 many-body 对 DualJ effect system 的最大压力之一

典型 pair force：

```text
read position[i]
read position[j]

compute contribution c_ij

accumulate force[i] += c_ij
accumulate force[j] -= c_ij
```

这不是普通的：

```text
Mutate(force)
```

就能完整描述的问题。

因为合法 execution realization 可能包括：

```text
atomic add
thread-local force buffer
block-local buffer
full-neighbor duplicate compute
graph coloring
two-stage reduction
segmented reduction
```

它们都在实现同一“贡献集合被组合”的语义。

## 7.1 未来值得研究一种 contribution/reduction effect

本文不授权现在加入新的 production enum。

但 many-body 暴露出一个明确需求：

```text
普通 Mutate
```

与：

```text
以某种 algebra 对结果进行贡献/归约
```

是不同的信息。

未来可能需要研究：

```text
Contribution / Reduction semantic fact
```

其至少要知道：

```text
identity element
join operation
associativity assumption
commutativity assumption
numeric contract
ordering requirement
overflow/rounding behavior
```

## 7.2 数学 associative 不等于浮点 associative

这是最危险的地方。

数学上：

```text
(a + b) + c = a + (b + c)
```

IEEE floating point 中一般不成立。

因此：

```text
parallel tree reduction
atomic order
serial order
SIMD reduction
GPU warp reduction
```

可能给出不同 bit pattern。

所以 compiler 不能仅凭 algebraic rewrite 就允许 reorder。

Policy transformation legality 必须受 `.duj` numeric contract 约束。

---

# 8. Numeric Contract 应成为 Many-Body Gate 的核心主线

Many-body qualification 必须至少压力测试三类需求。

> 以下命名仅为研究占位，不是最终语法/类型名。

## 8.1 Strict Reproducible

目标：

```text
同一合法输入
在规定的支持范围内
得到严格规定的 deterministic result
```

这可能严重限制：

```text
reduction order
FMA contraction
parallel schedule
random stream mapping
```

适合：

- deterministic replay；
- debugging；
- verification；
-某些 lockstep 游戏；
- reference execution。

## 8.2 Bounded Numeric Envelope

允许：

```text
不同 reduction tree
不同 instruction realization
```

但要求结果保持在明确：

```text
error bound
tolerance
statistical contract
```

内。

这是 scientific high-performance 很可能更实用的模式。

## 8.3 Performance-oriented Authorized Envelope

允许更大的 execution set，但仍必须由 `.duj` 明确授权。

重点是：

> **“Fast” 不是关闭数值规则，而是 `.duj` 允许了更宽但仍明确的 numeric envelope。**

Policy 永远不能自己扩大它。

---

# 9. Randomness 是 many-body 另一个必须提前看到的问题

Monte Carlo、Brownian dynamics、stochastic trajectory、game procedural behavior 都依赖 RNG。

传统 parallelization 很容易产生：

```text
thread count changed
    ->
random stream assignment changed
    ->
simulation trajectory changed
```

因此 DualJ 长期需要研究：

> **Randomness 是 application semantics 还是 execution detail？**

初步判断：

- RNG 分布、seed semantic、independence requirement 属于 `.duj`；
- generator implementation、vectorization、device realization 可以属于 HOW；
- 如果用户要求 reproducibility，random draw 与 logical event/entity 的映射必须稳定；
- 不能让 thread index 隐式成为 application RNG identity。

一个有潜力的方向是：

```text
logical random stream identity
    !=
worker/thread identity
```

这与：

```text
ValueInstance
    !=
Storage location
```

是相似的哲学。

但这需要未来独立 Random Semantics Gate，本文不冻结实现。

---

# 10. Logical Entity Identity 不能等于 array index

高性能 many-body execution 会不断改变 physical order：

```text
sort
bin
compact
partition
migrate
load balance
host/device transfer
MPI decomposition
```

所以：

```text
entity identity
```

不能由：

```text
current array slot
```

定义。

必须保持：

```text
Semantic Entity Identity
    independent of
Physical Storage Position
```

这与 DualJ 现有：

```text
ValueInstanceId != StorageObjectId
```

完全一致。

Many-body 可以成为这个原则最强的真实压力测试之一。

---

# 11. 避免“ownership”术语碰撞：Language Ownership != Distributed Residency

HPC 文献常说：

```text
owned atom
ghost atom
```

但 DualJ 已经有严格的语言级 ownership。

未来 DualJ many-body library 不应随意把：

```text
MPI rank responsible for this entity
```

也命名成：

```text
Owned
```

否则会混淆：

```text
谁负责析构/资源语义
```

和：

```text
哪个 partition 当前是 entity 的 home
```

建议未来区分术语，例如：

```text
language ownership

vs

home partition
resident partition
local residency
replica
ghost/cache copy
```

具体名称以后研究。

---

# 12. Physical Storage Model：one logical object 可能有多个 physical realization

Many-body 会逼我们超越最简单的：

```text
one value
    ->
one contiguous allocation
```

例如 logical particle collection：

```text
Body {
    position
    velocity
    mass
}
```

Policy 可能物理化为：

```text
position[] -> GPU allocation A
velocity[] -> GPU allocation B
mass[]     -> constant/shared allocation C
```

甚至同时存在：

```text
host replica
device replica
checkpoint replica
```

所以 long-term storage model 需要允许：

```text
one semantic collection
    ->
multiple constituent physical storage objects
    ->
possibly multiple coherent / stale replicas
```

本文不要求现在修改 `StorageObjectId`。

但未来 storage research 必须明确：

- logical identity；
- physical instance；
- replica；
- coherence authority；
- dirty state；
- transfer ownership；
- placement；
- lifetime；
- migration；
- view validity。

Many-body 是最适合证明这些概念是否自洽的 workload。

---

# 13. Data Layout Independence 应成为一个独立 Gate

第一批必须验证：

```text
AoS
SoA
AoSoA-like
```

对于同一 `.duj` logical data model：

```text
body.position
body.velocity
body.mass
```

Policy 可以选择：

```text
struct Body[N]
```

或者：

```text
x[N], y[N], z[N]
vx[N], vy[N], vz[N]
mass[N]
```

甚至：

```text
chunked AoSoA<W>
```

关键 acceptance criterion：

> **layout changes may alter address/storage organization, but may not alter Value identity, field semantics, alias law, lifetime law, or public behavior.**

这也是 DualJ “StorageObject != Address” 原则的实际证明。

---

# 14. Memory Placement：Policy 应面向 capability，而不是 API 名字

不希望 `.policy` 变成：

```text
cudaMalloc here
mmap there
numa_alloc_onnode there
```

长期应该是 capability-based：

```text
required:
    writable by GPU
    FP64 accessible
    capacity >= X
    alignment >= A
    atomic64 if strategy requires it
```

Machine contract 给出候选 memory domain。

Policy 选择。

Verifier 再判断 plan 是否满足所有 semantic / lifetime / synchronization constraints。

因此：

```text
MemoryCapability
```

应该比：

```text
raw address
```

更接近 safe execution authority。

---

# 15. Policy 的输入：不能只看 machine，还要看 workload shape

推荐长期模型：

```text
policy(
    MachineEnvironmentSnapshot,
    ProgramSemanticFacts,
    LegalTransformationSet,
    WorkloadStructuralFacts,
    OptionalProfileEvidence,
    ExecutionObjective
)
    -> CandidateExecutionPlan
```

## 15.1 Machine facts

例如：

```text
core topology
SIMD width
memory domains
NUMA
GPU / accelerator
atomic capabilities
precision
transfer graph
synchronization support
```

## 15.2 Structural workload facts

例如：

```text
N
state footprint
neighbor count distribution
density
spatial imbalance
interaction sparsity
kernel arithmetic intensity
transfer volume
```

## 15.3 Profiling facts

例如：

```text
kernel latency
bandwidth
occupancy
cache miss proxy
transfer time
load imbalance
```

## 15.4 Policy 不应默认看到一切 application state

如果 Policy 可以无限读取：

```text
所有粒子位置
游戏剧情状态
AI secret state
```

再任意计算策略，它很容易变成隐藏的第二 application language。

默认更合理的是暴露：

> **structural / performance summaries rather than unrestricted application meaning.**

如果未来允许更深访问，也必须证明所有 resulting plan 都属于 `.duj` 已授权的合法执行集合。

---

# 16. Plan Epoch：动态 adaptive execution 需要合法切换点

实时重规划不应意味着：

```text
任意 instruction 中间
突然换 layout / device / partition
```

更合理的模型是：

```text
Execution Plan Epoch 0
    run

safe semantic boundary

observe workload/machine facts

policy proposes Plan Epoch 1

verifier validates transition

perform required migration/synchronization

Execution Plan Epoch 1
    run
```

Many-body 天然提供 safe point：

```text
end of timestep
end of Monte Carlo sweep
kernel boundary
explicit synchronization point
checkpoint boundary
```

未来需要研究：

- epoch transition atomicity；
- in-flight operation；
- view/lifetime invalidation；
- migration cost；
- rollback；
- failed transition fallback；
- reproducible mode 是否允许 replanning。

---

# 17. Machine Discovery 在 many-body 中第一次有“非玩具级”价值

同一个 `.duj` simulation：

## Machine A

```text
8 CPU cores
16 GB RAM
no discrete GPU
```

Policy 可能选择：

```text
CPU SIMD
compact SoA
few worker queues
host-only storage
```

## Machine B

```text
64 CPU cores
4 NUMA nodes
large GPU
256 GB RAM
```

Policy 可能选择：

```text
GPU particle state
GPU neighbor build
GPU pair force
CPU I/O/checkpoint
NUMA-aware staging
```

## Machine C

```text
custom accelerator
FP64
large vector lanes
native distance op
no atomic64
```

Policy 可以：

- 使用 native distance；
- 拒绝需要 atomic64 的 accumulation；
- 转而选择 full-neighbor duplicate compute 或 private reduction；
- 不需要 compiler 硬编码该设备品牌/name。

这正是 DualJ Target Capability Contract 最应该证明的场景。

---

# 18. Realtime / Game Many-Body：deadline 不能升级成 semantic authority

游戏 many-body 的目标经常是：

```text
120 Hz
    ->
8.33 ms frame/tick budget
```

Policy 可以为了 deadline 改变：

```text
thread schedule
layout
device
buffering
prefetch
neighbor implementation
task partition
```

但不能擅自：

```text
少算 30% entity
减少 collision
改变 AI rule
增大 physical timestep
降低 interaction precision
跳过 simulation tick
```

除非 `.duj` 明确授权：

```text
quality modes
approximation envelope
simulation-rate alternatives
LOD semantics
```

所以 execution objective 应表达为：

```text
minimize p99 latency
subject to semantic constraints
```

而不是：

```text
hit 8.33 ms at any cost
```

---

# 19. Scientific Throughput 与 Game Latency 是两个非常好的互补资格模式

## Scientific mode

主要测：

```text
throughput
scaling
accuracy
reproducibility
memory efficiency
time-to-solution
```

## Realtime mode

主要测：

```text
p50 frame/tick time
p95
p99
worst bounded stalls
allocation predictability
synchronization jitter
plan-switch latency
```

同一个基础 many-body engine 同时过两类 Gate，会强迫 DualJ 既考虑 HPC，也考虑长期交互式系统。

---

# 20. Long-range algorithm：Algorithm vs Schedule 的边界必须严格

下面这些不能被笼统放在同一个 Policy bucket：

```text
exact O(N^2) gravity

Barnes-Hut

Fast Multipole Method

Particle Mesh
```

后几种通常引入不同 approximation / discretization / error semantics。

所以除非 `.duj` 写明：

```text
允许误差 <= epsilon
允许指定 approximation family
```

否则 Policy 不能偷偷从 exact solver 换成 approximate solver。

这给出一个很重要的 DualJ general rule：

> **Execution transformation 可以改变 realization；Algorithmic approximation 只有在 application semantic contract 明确授权时才能进入 Policy choice set。**

---

# 21. Quantum many-body 是第二阶段，而不是第一 demo

Quantum many-body 很适合 DualJ，但不应作为第一 implementation target。

它会压力测试：

```text
complex arithmetic
large sparse matrices
tensor contractions
eigensolver
Krylov
MPS / tensor network
GPU
distributed memory
precision
truncation
```

但这里很多 performance decision 同时具有强 algorithmic semantics：

```text
contraction order
    可能只是 HOW

bond-dimension truncation
    通常涉及 approximation WHAT

Krylov tolerance
    可能是 numeric semantic parameter

backend sparse format
    通常是 HOW
```

这正好适合作为更成熟阶段的 semantic firewall test。

---

# 22. Lattice / Grid Many-Body 也必须纳入资格域

不要让 Many-Body Gate 退化成 particle-only benchmark。

需要至少覆盖：

```text
Ising lattice
spin systems
cellular / local-rule worlds
PDE-derived local field systems
agent lattice
graph interaction
```

这能测试：

- structured interaction relation；
- stencil；
- checkerboard/coloring；
- domain decomposition；
- deterministic update semantics；
- synchronous vs asynchronous update authority。

尤其需要警惕：

```text
parallel asynchronous update
```

不能因为快就默认等价于：

```text
synchronous semantic update
```

---

# 23. Distributed Many-Body：partition 应主要属于 execution，但边界要明确

多节点系统会引入：

```text
domain partition
ghost/replica
communication
migration
load balance
collective reduction
```

很多属于 HOW。

但 `.duj` 必须仍然拥有：

```text
logical global state
interaction semantics
global result semantics
failure semantics if distributed failure matters
```

未来需要研究：

```text
logical global entity
    vs
home partition
    vs
resident replica
    vs
communication cache
```

并继续避免把 distributed “ownership” 与 language ownership 混为一谈。

---

# 24. Many-Body Qualification Program

建议正式建立如下阶段。

---

## MBS-0 — Reference Pair System

### 目标

建立最小、可审计的 `.duj` many-body 语义。

建议：

```text
Lennard-Jones short-range particles
```

规模很小即可。

### 必须证明

```text
REFERENCE authoritative
particle/entity identity stable
interaction law clear
time integration clear
numeric contract explicit
no Policy required for correctness
```

### 不追求

```text
GPU
autotuning
distributed
complex layout
```

---

## MBS-1 — Layout Independence

同一 `.duj`：

```text
logical Body
```

至少产生：

```text
AoS
SoA
AoSoA-like
```

三种 physical plan。

### Acceptance

- semantic result 在 declared numeric contract 内一致；
- entity identity 不随 sort/layout 改变；
- no fake noalias；
- views/lifetimes 仍正确；
- explain 能指出 layout 选择原因；
- 实际 benchmark 出现可测 performance 差异。

---

## MBS-2 — Exact Neighbor Realization

同一 interaction relation，至少实现：

```text
brute force
uniform grid / cell list
Verlet-style list
```

全部必须 exact wrt declared relation。

加入：

```text
half/full interaction enumeration
atomics/private reduction
```

### Acceptance

Policy 只能选择被 verifier 证明等价的方案。

---

## MBS-3 — Numeric / Reduction Gate

专门研究：

```text
serial reduction
parallel tree
SIMD
atomics
GPU reduction
duplicate-compute realization
```

至少验证：

```text
strict mode
bounded numeric mode
```

不能用“浮点差一点正常”作为没有 contract 的借口。

---

## MBS-4 — Heterogeneous Machine-Adaptive Gate

至少两台显著不同 machine capability profile：

```text
CPU-focused
GPU/heterogeneous
```

同一 `.duj`，Policy 产生不同 plan。

### 必须证明

```text
device choice real
memory placement real
transfer schedule real
performance effect real
application semantics unchanged
```

---

## MBS-5 — Dynamic Policy / Plan Epoch Gate

在 simulation 中改变 workload：

```text
uniform
    ->
clustered / imbalanced
```

Policy 必须能：

```text
observe
propose
verify
transition at safe point
```

### Acceptance

- transition 不破坏 lifetime/storage authority；
- old/new plan 有可追踪 epoch；
- failure 可以 fallback；
- explanation 有因果链。

---

## MBS-6 — Realtime Game Gate

建议 workload：

```text
boids / crowd / RTS-like large-agent world
```

要求：

```text
fixed semantic tick
p50/p95/p99 latency measurement
deterministic or declared numeric behavior
no semantic degradation without authorization
```

---

## MBS-7 — Long-Range / Approximation Authority Gate

加入：

```text
gravity N-body
```

比较：

```text
exact direct
approximate tree/mesh family
```

只有 `.duj` 明确授权 approximation envelope 时，Policy 才能选择后者。

---

## MBS-8 — Lattice / Quantum Gate

建议：

```text
Ising / spin lattice
sparse Hamiltonian
Krylov or tensor contraction
```

目标是压力测试：

```text
structured relation
sparse storage
distributed reduction
precision
approximation authority
```

---

## MBS-9 — Unknown / User-defined Device Gate

让用户定义一个 simulated/custom target。

Compiler 不认识其 brand/name。

只通过 capability contract：

```text
FP64
vector/SIMT
memory
atomic support
synchronization
native operations
```

已有 Policy 必须能判断：

```text
which plan legal
which plan illegal
which fallback available
```

---

# 25. 推荐的第一个 Flagship Demo

研究结论很明确：

> **第一套大型公开技术 demo 应优先考虑 Lennard-Jones / short-range particle world。**

原因不是它新颖，而是它小而全。

它天然覆盖：

```text
logical particle state
identity
pair interaction
cutoff relation
neighbor search
reduction
time integration
sorting
layout
CPU parallelism
SIMD
GPU
memory transfer
runtime tuning
numeric reproducibility
```

而且有强外部 comparator：

```text
LAMMPS
Kokkos
Cabana ecosystem
HOOMD-blue
```

这让 benchmark 不会变成自说自话。

---

# 26. Flagship Demo 的理想展示方式

屏幕左侧：

```text
many_body.duj
```

只显示：

```text
state
interaction law
integrator
numeric contract
```

中间：

```text
many_body.policy
```

显示当前 strategy search / constraints。

右侧实时展示：

```text
Machine capabilities

Chosen layout
Chosen neighbor strategy
Chosen reduction
Chosen device
Memory placement
Transfer graph
Thread/SIMD/GPU geometry
Numeric legality
Fallback plan
```

底部：

```text
REFERENCE result
AUTO result
POLICY result

numeric comparison
performance
p99 latency
memory footprint
```

并有完整 explain：

```text
machine fact
    ->
policy decision
    ->
verifier decision
    ->
execution plan
```

这会非常直观地回答：

> “为什么需要 DualJ？”

---

# 27. Benchmark 不能只看 FLOP/s

Many-body qualification 应至少记录：

```text
wall time / timestep
time-to-solution
memory footprint
memory bandwidth
transfer volume
neighbor build time
interaction time
reduction time
scaling efficiency
energy if available
```

Realtime 加：

```text
p50
p95
p99
max / stall count
```

Numeric 加：

```text
bitwise equality where required
absolute/relative error
energy drift
momentum drift
statistical observable difference
```

Adaptive execution 加：

```text
tuning overhead
plan transition overhead
payback time
plan stability
```

---

# 28. Correctness / Performance 对照矩阵

每个 benchmark 至少运行：

```text
REFERENCE
AUTO
POLICY-A
POLICY-B
```

如果有多个 target：

```text
Machine-A
Machine-B
Custom-Simulated-Target
```

必须回答：

| 问题 | 必须有证据 |
|---|---|
| `.duj` 是否相同 | source hash / semantic manifest |
| Numeric contract 是否相同 | contract report |
| Plan 是否真的不同 | execution-plan diff |
| 为什么不同 | explain trace |
| 结果是否合法 | verifier + numeric oracle |
| 性能是否真的改善 | benchmark |
| Policy 失败怎么办 | fallback/reject test |
| 删除 Policy 是否仍正确 | AUTO/reference test |

---

# 29. Explainability 是 qualification requirement，不是 UI bonus

Many-body 计划空间太大，如果 compiler 只输出：

```text
optimized
```

没有价值。

至少要能解释：

```text
Selected full neighbor enumeration

because:
    target atomic64 throughput is insufficient
    duplicate compute is legal under interaction symmetry
    memory capacity permits full list
    numeric contract permits this accumulation realization
```

或者：

```text
Rejected GPU strategy

because:
    requested reduction requires atomic64
    target exposes atomic32 only
```

或者：

```text
Retained CPU execution

because:
    transfer cost estimate exceeds predicted GPU kernel benefit
    under current N
```

这会把 `.policy` 从“魔法性能文件”变成真正可审计的执行系统。

---

# 30. Many-body 对 DualJ Core 可能提出的未来需求

> **以下全部是 research pressure points，不是当前 production feature list。**

## 30.1 Contribution / Reduction semantics

普通 Mutate 可能不够表达 parallel accumulation。

## 30.2 Logical relation / iteration-set semantics

需要区分：

```text
what interactions exist
```

与：

```text
how interactions are enumerated
```

## 30.3 Replica / physical-instance model

一个 logical object 可能有多个 physical copies / layouts。

## 30.4 Random-stream semantics

需要让 RNG identity 与 worker/thread identity 分离。

## 30.5 Plan epoch

动态 Policy 需要可验证的 safe transition model。

## 30.6 Approximation authority

必须明确哪些 approximation 属于 `.duj` 授权空间。

## 30.7 Stronger numeric contract integration

Reduction transformation 必须真正消费 numeric facts。

## 30.8 Execution objective

例如：

```text
minimize time
minimize p99 latency
minimize memory
minimize transfer
```

必须被理解为 optimization objective，而不是 semantic authority。

---

# 31. 明确 Anti-Goals

Many-body Program 不应导致以下退化。

## 31.1 不做 particle-only language

DualJ 不是：

```text
CUDA particles DSL
```

## 31.2 不把 `.policy` 变成第二套 application code

禁止：

```text
if GPU exists:
    change physics
```

## 31.3 不把所有 algorithm 都叫 HOW

Approximation 和 model choice 仍然可能属于 WHAT。

## 31.4 不用 brand string 作为 correctness proof

禁止：

```text
if gpu == "Vendor X Model Y"
    assume atomic64
```

## 31.5 不把 fresh storage 当成 semantic independence

继续坚持：

```text
fresh address
!=
fresh ValueInstance proof
!=
noalias proof
```

## 31.6 不因为游戏 deadline 就擅自降低 simulation semantics

## 31.7 不为了 benchmark 胜利写隐藏 target-special-case

如果必须在 compiler source 里：

```text
if benchmark == LennardJones
```

才能赢，资格考试失败。

---

# 32. 与当前 DualJ 开发路线的关系

当前 DualJ 仍应继续：

```text
Function Result / Source semantic closure
    ->
real .duj frontend
    ->
REFERENCE
    ->
AUTO
    ->
minimal real Policy
    ->
self-host
```

Many-body research 应：

```text
现在记录 architecture requirements

后续作为 corpus
    ->
再作为 library/runtime qualification
    ->
再进入 machine-adaptive flagship
```

不要因为 Many-Body Gate 很有吸引力，就提前实现：

```text
GPU runtime
particle language keyword
distributed runtime
bare-metal target
custom ISA backend
```

这会破坏“先研究、后实现”的主线。

---

# 33. 建议的研究顺序

## Research MBS-R1 — Semantic Boundary

只研究：

```text
interaction relation
state update semantics
reduction
numeric contract
approximation boundary
```

不编码 production。

## MBS-R2 — Storage / Identity / Replica

研究：

```text
logical entity identity
layout
physical instance
replica
migration
view/lifetime
```

## MBS-R3 — Policy Input / Plan Epoch

研究：

```text
machine snapshot
workload facts
profiling evidence
replanning
safe point
```

## MBS-R4 — Reduction / Numeric Contract

专门做 adversarial algebra + floating-point analysis。

## MBS-R5 — First Reference Workload

等真实 `.duj` 可以运行后，用最小 LJ workload 检验语言 ergonomics。

## MBS-I1 — Layout + Exact Neighbor implementation

Gate 通过后再实现。

---

# 34. 一个未来的 Candidate `.duj` 目标形态

> **下面只是 ergonomics sketch，不是语法提案。**

我们希望科学部分最终接近：

```duj
function pair_force(ri, rj, sigma, epsilon)
    dr = ri - rj
    r2 = dot(dr, dr)

    inv_r2 = 1.0 / r2
    sr2 = sigma * sigma * inv_r2
    sr6 = sr2 * sr2 * sr2

    magnitude = 24.0 * epsilon * inv_r2 * sr6 * (2.0 * sr6 - 1.0)
    magnitude * dr
end

function step(state, dt)
    compute_forces!(state)
    integrate!(state, dt)
end
```

普通科研用户不应该为了 GPU 写：

```text
warp
lane
shared-memory tile
atomic primitive
device pointer
```

这些属于更深的 execution layer。

---

# 35. 一个未来 Candidate `.policy` 的目标形态

> **同样只是 conceptual sketch。**

```text
policy many_body(machine, workload)

require numeric_contract(program)

prefer exact_neighbor_realization

if machine has:
    fp64
    gpu.parallel
    memory.device >= workload.state_bytes
then
    place particle_state in best_gpu_local_memory

    if atomic64 is efficient
        choose half_neighbor + atomic_accumulation
    else
        choose full_neighbor + duplicate_compute
    end
else
    choose cpu_simd
end

choose layout by:
    vector_width
    cache
    field_access_pattern

retune at timestep_boundary
when:
    density_imbalance changes significantly
```

关键不是 syntax，而是：

```text
每一个 choice 都必须产生 CandidateExecutionPlan
    ->
Verifier 检查
```

Policy 不能直接生效。

---

# 36. 必须建立一个 Many-Body Semantic Oracle

REFERENCE backend 需要成为资格考试权威。

第一阶段可以很慢：

```text
O(N^2)
single-thread
stable interaction enumeration
strict numeric behavior
```

它的职责不是快，而是：

```text
明确
可审计
可复现
可对照
```

所有复杂 Policy plan 都必须能和 Reference 进行：

```text
exact comparison
or
contract-aware numerical comparison
```

---

# 37. Many-body 与 Self-host 的关系

Many-body 不是 self-host 的替代品。

两者测试的方向不同：

```text
Compiler Self-host
    ->
语言深度
数据结构
parser/graph/CFG
long-running codebase
bootstrap trust

Many-body
    ->
machine adaptation
data layout
parallelism
numeric contract
memory hierarchy
heterogeneous execution
```

两者结合，才真正证明 DualJ 既能“写自己”，又能“把科学程序推到底层机器”。

---

# 38. Many-body 与 Game Development 的关系

研究结论不是：

> “DualJ 应该转型 game language。”

而是：

> **Many-body simulation 是科学计算与游戏引擎之间非常自然的桥。**

同一个基础能力：

```text
large entity set
dynamic interaction graph
state evolution
parallel accumulation
spatial data structure
```

科学里对应：

```text
particles
molecules
plasma
active matter
```

游戏里对应：

```text
crowd
boids
projectiles
debris
RTS units
ecosystem
```

因此 future Realtime Many-Body Gate 能测试 DualJ 是否有资格进入 game-engine / simulation systems 领域，而无需现在优先建设完整 game ecosystem。

---

# 39. 成功标准：何时可以说 Many-body 真正证明了 DualJ？

只有满足至少以下条件，才有资格把它当 flagship proof：

1. 同一 `.duj` source 在 REFERENCE / AUTO / 多个 Policy 下工作；
2. `.duj` 不包含 target-specific tuning；
3. 至少三种明显不同 data layout 被合法选择；
4. 至少两种 exact neighbor realization 被合法选择；
5. 至少两种 reduction strategy 被验证；
6. CPU 与 GPU/heterogeneous plan 真的不同；
7. machine capability 变化会产生合理新 plan；
8. unknown/custom device 能通过 capability contract 参与；
9. numeric behavior 有明确 contract，而不是“差不多”；
10. Policy 失败时 `.duj` 仍合法，能 fallback/reject；
11. dynamic workload 可以在 safe point 合法 replan；
12. explain 能还原 machine fact → policy → verifier → plan；
13. performance improvement 是实测，不是估算冒充 benchmark；
14. entity identity 在 sort/layout/migration 后仍正确；
15. noalias、ownership、storage identity 没有被混淆；
16. realtime mode 不因 deadline 越权改变 simulation semantics；
17. approximation algorithm 只有在 `.duj` 授权时才可选；
18. 删除全部 Policy 后，AUTO 仍然正确、安全、可运行。

---

# 40. 对 DualJ 产品定位的影响

如果这一资格领域最终成功，DualJ 的核心定位可以进一步具体化：

> **Write the model once. Let DualJ adapt its execution to the machine without rewriting the model.**

在 scientific systems 场景里：

> **Keep the physics visible. Push the performance engineering down.**

Many-body 是这两句话最容易被看见、最难作弊的证明场景。

---

# 41. Research Decision

正式建议：

```text
DualJ Many-Body Systems
    status:
        APPROVED AS LONG-TERM ARCHITECTURE QUALIFICATION DOMAIN

not:
        immediate implementation priority

not:
        particle-specific core language direction

recommended first flagship:
        Lennard-Jones short-range particle simulation

recommended progression:
        Reference
        -> Layout
        -> Exact Neighbor
        -> Numeric/Reduction
        -> Heterogeneous
        -> Dynamic Policy
        -> Realtime
        -> Long-range
        -> Lattice/Quantum
        -> Unknown Custom Target
```

Many-body 应当**参与塑造 DualJ**，但方式应该是：

> 用它不断攻击 DualJ 的抽象边界，发现 core semantics、Policy、Target 和 Storage 的不足；而不是为了方便一个 demo，往语言里塞 many-body 专用魔法。

---

# 42. 下一阶段研究问题清单

后续正式 MBS research campaign 应优先回答：

1. DualJ 中“interaction relation”的最小通用语义对象是什么，是否需要语言级表示？
2. Exact neighbor realization 的 equivalence certificate 应如何定义？
3. Contribution/reduction 与 ordinary mutation 是否需要不同的 effect fact？
4. Numeric contract 如何限制 reduction reorder？
5. Strict reproducibility 的跨 target 边界应有多强？
6. RNG stream identity 如何独立于 thread/device schedule？
7. 一个 logical collection 对应多个 physical instance 时，现有 Storage model 哪里会失效？
8. Replica coherence 属于 runtime、policy plan 还是 language effect？
9. Policy 可以看到哪些 workload facts，而不会成为第二套 application semantics？
10. Plan epoch 什么时候失效、谁有权触发 replan？
11. 如何证明 half/full neighbor enumeration 的 semantic equivalence？
12. 如何表达 “duplicate computation but same logical contribution”？
13. Approximate algorithm 的授权应属于 numeric contract、source contract 还是独立 semantic layer？
14. distributed residency 与 language ownership 如何彻底防止术语与实现混淆？
15. realtime quality degradation 如何只在 `.duj` 明确授权范围内发生？
16. custom device native operation 怎样证明与 `.duj` operation 等价？
17. Policy cost model 是否可能影响 correctness decision？答案应严格为否。
18. tuning evidence 什么时候过期？
19. benchmark 如何防止 special-case cheating？
20. MBS Gate 哪些结果需要成为未来 DualJ release qualification tests？

---

# 43. External Research References

以下均用于架构比较与现实 workload 证据，不代表 DualJ 将复制其设计。

1. **Kokkos Programming Guide — Machine Model / Programming Model / Parallel Dispatch**  
   https://kokkos.org/kokkos-core-wiki/ProgrammingGuide/Machine-Model.html  
   https://kokkos.org/kokkos-core-wiki/ProgrammingGuide/ProgrammingModel.html  
   https://kokkos.org/kokkos-core-wiki/ProgrammingGuide/ParallelDispatch.html

2. **Kokkos Custom Reductions**  
   https://kokkos.org/kokkos-core-wiki/ProgrammingGuide/Custom-Reductions.html

3. **LAMMPS Developer Documentation — Neighbor Lists**  
   https://docs.lammps.org/Developer_par_neigh.html

4. **LAMMPS package / KOKKOS settings**  
   https://docs.lammps.org/latest/package.html  
   https://docs.lammps.org/Speed_kokkos.html

5. **HOOMD-blue Autotuning**  
   https://hoomd-blue.readthedocs.io/en/stable/hoomd/operation/tuner.html  
   https://hoomd-blue.readthedocs.io/en/v5.1.0/hoomd/operation/autotunedobject.html

6. **Halide — algorithm/schedule separation**  
   https://halide-lang.org/

7. **Legion Programming System — logical data / mapping**  
   https://legion.stanford.edu/overview/index.html  
   https://legion.stanford.edu/mapper/index.html

---

# 44. Internal DualJ Baseline

本文应与以下 DualJ 现有长期原则联合阅读：

```text
DUJ-0001 Frozen constitutional core
latest DUJ-0003 normative/frozen-candidate semantics
DualJ Ultimate Product Blueprint
Machine Contract / Minimal-Trust Bootstrap research
Function/Public Contract research
ValueInstance / Storage / Binding separation
Numeric Contract direction
Policy WHAT/HOW firewall
```

如本文未来内容与更高权威语义规则冲突，以高权威规则为准。

---

# 45. Final Statement

Many-body systems 的真正价值，不是让 DualJ 有一个漂亮 benchmark。

它是一个非常严格的“语言真相机”。

它会不断追问：

```text
这个东西真的是 application semantics 吗？
还是 execution strategy？

这个优化真的等价吗？
还是只在实数数学上等价？

这个 object 还是同一个 object 吗？
还是只是地址没变？

这个 Policy 是在调优吗？
还是偷偷改了程序？

这个 GPU plan 是因为 capability 合法吗？
还是因为 compiler 写死了 vendor 特例？

这个 runtime adaptation 是合法 replanning 吗？
还是在未验证的时刻改变了世界？

这个 realtime degradation 是 application 授权的吗？
还是 scheduler 越权？

这个 approximation 在 contract 内吗？
还是“为了快”被偷偷放进去？
```

如果 DualJ 能在 large many-body systems 中持续回答这些问题，而且仍然让科学家看到的是：

```text
model
equation
interaction
state
evolution
```

而不是：

```text
warp
atomic
NUMA
cache line
device pointer
```

那么 DualJ 的核心哲学才算真正被工程世界证明。

> **Many-body should not turn DualJ into a particle language.  
> Many-body should force DualJ to become the language it claims to be.**
