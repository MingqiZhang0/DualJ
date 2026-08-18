# DualJ `.duj ↔ .policy` 交互边界研究定稿

**项目：** DualJ  
**文档类型：** Research Constitution / Boundary Study  
**版本：** Draft B  
**日期：** 2026-08-14  
**状态：** 研究结论收敛，可作为后续 `.policy` 本体研究的上游约束  
**本文主题：** `.duj` 与 `.policy` 之间的语义边界、授权关系、验证关系  
**本文明确不做：** `.policy` 自身语言语法、schedule IR、kernel DSL、autotuning 语言的最终设计

---

## 0. 一句话结论

DualJ 的核心不是让 `.policy` 变成第二份程序，而是建立一个严格单向关系：

```text
.duj
    定义 WHAT：程序究竟要做什么
        ↓
compiler 提取语义事实与合法执行自由度
        ↓
.policy
    定义 HOW：这段计算具体怎样在机器上执行
        ↓
.target
    定义 MACHINE：机器实际上具备什么能力
        ↓
compiler / verifier
    证明 HOW 在该 MACHINE 上仍然实现 WHAT
```

最重要的三条原则：

```text
.duj defines computation.
.policy defines execution.
.target defines machine capability.
```

以及：

```text
.duj constrains .policy.
.policy cannot redefine .duj.
```

`.policy` 可以非常强大、可以计算、可以搜索、可以针对具体硬件做极端优化，但它始终是**执行策略层**，不是第二份 application semantics。


---

## 1. 本轮研究究竟研究了什么

过去几轮基于 X Algorithm 大型生产代码、编译器先行工作、GPU/并行系统、effect/ownership/verification 文献所做的研究，核心不是：

> `.policy` 自己究竟应该采用什么语法？

也不是：

> `.policy` 应该怎样写一个 CUDA kernel？

真正研究的是：

> **`.duj` 在什么条件下允许 `.policy` 改变执行方式，而仍然能保证应用语义没有被背叛？**

也就是：

```text
.duj
  │
  │ semantic facts / constraints
  ▼
┌─────────────────────────────────────┐
│        .duj ↔ .policy boundary      │
│                                     │
│  legality                           │
│  semantic authority                 │
│  proof / evidence                   │
│  numeric envelope                   │
│  ownership / alias                  │
│  target capability                  │
│  representation observability       │
└─────────────────────────────────────┘
  │
  │ allowed execution freedom
  ▼
.policy
```

因此，这几轮研究可以概括成：

> **我们研究的是 `.policy` 有什么权限，而不是 `.policy` 的内部语言究竟怎样工作。**


---

## 2. `.policy` 的正确定位

`.policy` 最适合被理解为：

> **一个比 CUDA 更广义、更可移植、更可验证的硬件执行控制层。**

更准确地说，是把今天分散在：

```text
CUDA
OpenMP
OpenMP target
Halide schedule
MLIR transform
GPU kernel mapping
NUMA configuration
memory placement
SIMD intrinsics
device dispatch
autotuning scripts
backend-specific knobs
```

中的 **HOW 部分**统一成一个一等执行层。

`.policy` 的目标不是让用户写另一套算法，而是让用户对同一套 `.duj` 语义进行硬件级执行塑形。


---

## 3. CUDA 类比：哪些部分等价，哪些部分不等价

CUDA kernel 往往把 WHAT 与 HOW 混在一起：

```cpp
__global__ void saxpy(float *x, float *y, float a, int n) {
    int i = blockIdx.x * blockDim.x + threadIdx.x;

    if (i < n) {
        y[i] = a * x[i] + y[i];
    }
}
```

这里同时包含：

### WHAT

```text
y[i] = a * x[i] + y[i]
```

### HOW

```text
blockIdx
blockDim
threadIdx
thread mapping
GPU execution topology
```

DualJ 希望把它拆开。

`.duj`：

```duj
function saxpy!(x, y, a)
    for i in eachindex(x)
        y[i] = a * x[i] + y[i]
    end
end
```

`.policy`：

```text
illustrative only:

target gpu

map loop i -> gpu_threads
block_size = 256

place x -> device_memory
place y -> device_memory

vectorize where legal
prefetch where profitable
```

因此：

> `.policy` 可以承担 CUDA 中的“硬件执行控制部分”，但不能承担 CUDA kernel 里决定数学意义的那部分。


---

## 4. 三层权威模型

### 4.1 `.duj`：Application Semantic Authority

`.duj` 负责：

```text
algorithm
formula
control flow
data meaning
error meaning
resource semantics
ownership semantics
numeric semantics
explicit concurrency semantics
I/O
application-visible state transitions
```

例如：

```duj
function step!(particles, dt)
    for p in particles
        p.position += p.velocity * dt
    end
end
```

这里“粒子位置如何演化”是应用算法。

它必须属于 `.duj`。

### 4.2 `.policy`：Execution Strategy

`.policy` 负责：

```text
device selection
CPU/GPU mapping
thread mapping
warp/block topology
SIMD
tiling
unrolling
fusion/fission
memory placement
memory space
layout
alignment
NUMA
prefetch
cache strategy
double buffering
buffer reuse
transfer scheduling
pipeline scheduling
sharding
implementation variant selection
specialization
kernel mapping
autotuning/search
```

一句话：

> `.policy` 决定“同一个计算怎样跑”。

### 4.3 `.target`：Machine Capability

`.target` 不定义应用算法，也不定义优化意图。

它回答：

> **这台机器究竟能做什么？**

例如：

```text
ISA
register model
address spaces
SIMD widths
warp / wavefront model
shared/local/global memory
atomics
synchronization
precision support
tensor/matrix units
alignment requirements
memory coherence
NUMA topology
transfer paths
device-visible memory
host-visible memory
```

所以：

```text
.duj
    WHAT

.policy
    HOW

.target
    MACHINE CAPABILITY
```

compiler / verifier 负责把三者连接起来。


---

## 5. Policy 不能成为第二语义源

必须始终满足：

```text
.duj -> semantic authority
.policy -> execution request
```

而不能：

```text
.duj + .policy -> jointly define application semantics
```

否则 DualJ 会退化成新的 two-language problem。

安全 `.policy` 必须满足一个重要原则：

> **删除 `.policy` 后，`.duj` 程序仍然具有完整且正确的应用语义。**

也就是说：

```text
program.duj
```

本身必须是完整程序。

`.policy` 只能：

```text
make it faster
make it use less memory
make it use another device
make it exploit a machine better
```

而不能：

```text
make an otherwise incomplete program correct
supply missing algorithmic rules
supply missing numerical tolerance
supply missing error behavior
```


---

## 6. AUTO 仍然必须存在

DualJ 不应该要求每个用户都写 `.policy`。

因此：

```text
.duj
   ↓
AUTO planner
   ↓
legal execution plan
```

必须是完整路径。

`.policy` 是：

```text
expert control
performance engineering
hardware specialization
```

而不是 correctness requirement。


---

## 7. `.policy` 可以 computationally powerful

“`.policy` 只管 HOW”不意味着：

```text
.policy = 一堆静态配置项
```

它长期完全可以具备：

```text
loops
conditions
capability queries
search
cost evaluation
profiling queries
autotuning
candidate plan generation
implementation family selection
```

例如概念上：

```text
for tile in candidate_tiles
    estimate_cost(tile)
end
```

或者：

```text
for device in available_devices()
    evaluate_cost(device)
end
```

这仍然属于 HOW。

区别在于：

```text
policy computation
```

计算的是：

```text
execution strategy
```

而不是：

```text
application result
```


---

## 8. `.policy` 不应该处理什么

以下内容默认不属于 `.policy`。

### 8.1 应用算法

错误示例：

```text
if physics_parameter > 1
    use_formula_A
else
    use_formula_B
end
```

如果公式选择本身决定物理模型，它必须属于 `.duj`。

### 8.2 业务规则

例如：

```text
if user_is_premium
    show_more_results
```

这是 application semantics。

### 8.3 错误行为

例如：

```text
if network_failed
    return_cached_value
```

如果“失败时返回旧数据”是用户可观察行为，就属于 `.duj`。

### 8.4 数值容差

`.policy` 不允许自己说：

```text
accuracy = 1e-3
```

如果原程序没有允许这个误差。

### 8.5 事务语义

例如：

```text
at_least_once
exactly_once
commit
rollback
retry semantics
```

如果它们改变外部可观察结果，必须由 application/protocol semantics 定义。


---

## 9. HOW fallback 与 WHAT fallback 必须分开

如果 `.policy` 请求：

```text
GPU
```

但 GPU 当前不可用，那么 runtime 可以：

```text
GPU plan unavailable
        ↓
select another semantically equivalent execution plan
        ↓
CPU
```

这属于 HOW fallback。

因为：

```text
GPU implementation
CPU implementation
```

都实现同一 `.duj` 语义。

但：

```text
GPU failed
    ↓
return approximate result
```

如果 source 没允许 approximation，就不是合法 HOW fallback。

同理：

```text
GPU failed
    ↓
skip the computation
```

也不是合法 HOW fallback。


---

## 10. 前几轮研究出的安全机制应如何重新归类

前几轮研究出的：

```text
PlanSafe
TransitionSafe
TraceSafe
ProbeSafe
PolicyView
TCB Manifest
Numerical Certificate
Dependence Certificate
Non-Interference Certificate
```

仍然有价值。

但它们的正确位置是：

```text
compiler / verifier / runtime internal machinery
```

不是：

```text
.policy application semantics
```

它们的作用是：

> **验证 `.policy` 产生的 HOW 是否仍然合法。**


---

## 11. Plan / Transition / Trace Safety

### 11.1 Plan Safety

`.policy` 产生一个 execution plan：

```text
GPU
tile 128x128
block 256
shared memory
double buffer
```

compiler 必须判断：

```text
该 plan 是否仍然实现 .duj
```

包括：

```text
alias legality
lifetime legality
numeric legality
target capability legality
memory legality
synchronization legality
```

### 11.2 Transition Safety

如果 runtime 支持：

```text
CPU -> GPU
GPU -> CPU
layout A -> layout B
```

那么状态迁移必须正确。

例如：

```text
AoS -> SoA
```

可能需要实际 data transform。

这依然是 execution system correctness，不是 application algorithm。

### 11.3 Trace Safety

即使：

```text
Plan A safe
Plan B safe
A -> B safe
B -> A safe
```

也不意味着：

```text
A -> B -> A -> B -> ...
```

可以无限发生。

runtime 必须避免：

```text
infinite migration
progress loss
unbounded adaptation overhead
```

这些属于 adaptive execution system 的正确性。


---

## 12. Probe / Autotuning Safety

Autotuning 也不能扩大 `.policy` 的职责。

`.policy` 可以请求：

```text
search execution candidates
```

但 runtime 不能因此随便把真实副作用程序执行十遍。

例如：

```duj
charge_card()
```

不能为了 benchmark：

```text
candidate A
candidate B
candidate C
```

而真实收费三次。

因此 autotuner 可能需要区分：

```text
offline benchmark
synthetic benchmark
snapshot replay
read-only shadow
live benchmark
```

这些属于 compiler/runtime 的执行安全机制，而不是 `.policy` 应用语义。


---

## 13. PolicyView

`.policy` 不需要拥有 arbitrary application introspection。

它应该看到的主要是：

```text
machine capabilities
legal execution facts
sizes / shapes where allowed
static program structure
profiling metrics
candidate implementations
cost model information
```

而不是默认看到：

```text
user secrets
account balance
private data
business state
```

PolicyView 是 verifier/runtime 的权限边界。

不是让 `.policy` 变成 security language。


---

## 14. Access / Escape / Effect / Topology 的正确定位

它们更适合作为：

> **compiler internal semantic/evidence dimensions**

而不一定都是 `.policy` surface syntax。

### Access

帮助判断：

```text
parallelize?
vectorize?
reorder?
place independently?
split across devices?
```

### Escape

Escape 不只是 lifetime。

它还决定某个 representation 是否仍然只是执行细节。

数据完全在 DualJ managed world 时：

```text
AoS
SoA
stack
heap
GPU VRAM
```

可能都只是 HOW。

一旦通过：

```text
FFI
raw pointer
ABI
MMIO
```

暴露出去，representation 可能成为 observable contract。

### Effect

帮助判断：

```text
can reorder?
can duplicate?
can speculate?
can fuse?
can run concurrently?
```

但 application-visible error/retry semantics 仍然属于 `.duj`。

### Topology

包括：

```text
serial
parallel
SIMD
GPU
pipeline
```

普通 `.duj` 不应该被迫硬写：

```text
spawn
cuda block
warp
numa node
```

除非应用本身确实要求显式并发语义。


---

## 15. 数值语义仍属于 `.duj`

例如长期方向：

```duj
numerics strict
```

或者：

```duj
numerics reproducible
```

或者未来其他显式 envelope。

`.policy` 可以利用这个 envelope。

但是：

> `.policy` 只能消费 numeric permission，不能创造 numeric permission。

例如：

```text
strict
    -> 禁止某些 reassociation

reproducible
    -> 要求 topology-independent result

relaxed
    -> 可以使用更多 algebraic rewrite
```


---

## 16. Target / Custom Hardware

`.policy` 可以请求：

```text
use tensor unit
```

但 `.target` 必须证明：

```text
tensor unit exists
supported dtype
supported shape
supported accumulation mode
required alignment
```

否则 policy request 必须：

```text
reject
or
safe AUTO fallback
```

用户自定义硬件同样必须：

```text
custom target
    declares capabilities
        ↓
target verifier
        ↓
compiler can reason about it
        ↓
.policy may map computation onto it
```

DualJ 应坚持：

> **capability-driven, not brand-driven.**


---

## 17. `.policy` 本体研究仍然没有完成

过去几轮研究**没有**真正决定 `.policy` 自己应该采用什么 programming model。

下面这些问题仍然开放：

```text
declarative vs imperative
constraint-based vs transform-based
schedule tree
dataflow representation
kernel representation
CPU abstraction
GPU abstraction
memory hierarchy
layout controls
composition
cost model
autotuning
versioning
extensibility
```

因此必须把后续研究拆成独立 Track B。


---

## 18. Track A 与 Track B

### Track A — `.duj ↔ .policy` Interaction

已经研究较深：

```text
semantic authority
policy erasure
legality
evidence
numeric constraint
access/escape
alias
target capability
verification
safe lowering
fallback boundary
```

这一条已经形成相对稳定的宪法。

### Track B — `.policy` Itself

这是后续真正需要进入的新研究领域：

```text
language model
syntax
schedule primitives
kernel model
GPU mapping
CPU mapping
memory controls
layout controls
policy composition
cost model
autotuning
policy libraries
target queries
diagnostics
extensibility
```

这条线目前远未完成。


---

## 19. `.policy` 本体研究必须回答的问题

下一阶段应该直接研究：

1. `.policy` 的核心执行 IR 是什么？
2. 什么是第一等 scheduling object？
3. 怎样表示 loop/kernel/dataflow？
4. CPU 与 GPU 是否共享统一模型？
5. 怎样表达 memory hierarchy？
6. 怎样表达 placement/layout？
7. 怎样表达 synchronization？
8. 怎样表达 tiling/fusion/unrolling？
9. 怎样表达 device mapping？
10. 怎样表达 target capability query？
11. 怎样表达 autotuning/search？
12. 怎样组合多层 policy？
13. 如何保持 diagnostics 可解释？
14. 如何允许专家下潜到接近 CUDA/C++？
15. 如何让普通用户完全不需要碰 policy？
16. policy 是否允许用户定义 transformation？
17. policy 是否需要图灵完备？
18. policy library 如何版本化？
19. machine-specific policy 与 portable policy 如何组合？
20. policy 如何描述 custom CPU/GPU/virtual device？


---

## 20. Policy Composition 仍是开放问题

长期可能存在：

```text
default policy
library policy
project policy
machine policy
user policy
function policy
```

必须研究：

```text
precedence
composition
override
constraint merging
conflict diagnostics
```

不能简单采用：

```text
last file wins
```

因为那会让执行策略难以审计和复现。


---

## 21. `.policy` 是否图灵完备仍未决定

一方面，policy 需要：

```text
loops
conditions
search
capability queries
```

另一方面，如果无限制图灵完备，它可能：

```text
难分析
难验证
难组合
难优化
容易变成第二门语言
```

因此此问题必须独立研究，不能因为“policy 可以计算”就提前冻结。


---

## 22. 什么已经相对稳定

经过目前研究，可以相对稳定地保留：

### F1

```text
.duj is the source-semantic authority.
```

### F2

```text
.policy is execution-only.
```

### F3

```text
.target is capability-only.
```

### F4

```text
policy may optimize, but cannot define correctness.
```

### F5

```text
policy may compute HOW, but not WHAT.
```

### F6

```text
safe policy must not enlarge the source numeric envelope.
```

### F7

```text
safe policy must not invent alias/capability assumptions.
```

### F8

```text
policy failure must not make a valid .duj program undefined.
```

### F9

```text
AUTO remains a complete correct execution path.
```

### F10

```text
compiler/verifier proves that requested HOW still realizes WHAT.
```


---

## 23. 什么明确没有冻结

以下内容仍保持 OPEN：

```text
.policy syntax
.policy IR
schedule representation
kernel representation
autotuning language
cost model
policy composition
policy precedence
policy library model
user-defined transform API
target DSL spelling
GPU abstraction spelling
CPU schedule abstraction
```

这些不能因为当前研究方便而提前冻结。


---

## 24. X Algorithm 研究真正带来的价值

X Algorithm 并没有告诉 DualJ：

> `.policy` 应该抄 X 的 pipeline DSL。

真正的价值在于，它证明大型生产系统会出现大量：

```text
manual concurrency
manual device mapping
manual memory placement
manual backend specialization
manual kernel specialization
manual hardware-specific optimization
```

这强化了 DualJ 的原始问题：

> **能否把执行工程从应用算法里系统性剥离，同时仍保持足够的硬件控制力？**

Phoenix 等系统尤其说明：

```text
同一个 semantic invariant
```

往往要在：

```text
different kernels
different GPU backends
different memory strategies
```

中反复人工维护。

DualJ 理想状态应是：

```text
semantic invariant
    defined once
        ↓
compiler evidence
        ↓
multiple legal execution plans
        ↓
.policy selects
```

`.policy` 不拥有 invariant。

它只选择怎样实现 invariant。


---

## 25. Candidate Isolation 的正确归类

Candidate Isolation 是：

```text
改变其他 candidate
不应影响当前 candidate score
```

这是 relational semantic property。

它属于：

```text
.duj / semantic contract
```

或者 compiler derived semantics。

`.policy` 只需要遵守它。

例如 `.policy` 请求某个高性能 attention kernel：

```text
request kernel X
```

compiler/verifier 判断：

```text
kernel X preserves isolation?
```

如果不能证明：

```text
reject
```

所以 relational verification 是 boundary/verifier problem，不是 `.policy` 自身应该承担的新应用功能。


---

## 26. Failure / Recovery 的正确重新归类

如果 failure handling 是 application-visible：

```duj
if timeout
    return cached_result
end
```

它属于 `.duj`。

如果只是：

```text
GPU unavailable
→ choose semantically equivalent CPU implementation
```

它属于 runtime execution fallback。

因此：

```text
Application Recovery -> .duj
Execution Recovery -> runtime / verifier
```

`.policy` 只表达：

```text
preferred HOW
```


---

## 27. 最终边界图

```text
┌──────────────────────────────────────────────────┐
│                     .duj                         │
│                                                  │
│  Algorithm                                       │
│  Mathematics                                     │
│  Application control flow                        │
│  Data semantics                                  │
│  Error semantics                                 │
│  Numeric semantics                               │
│  Application-visible effects                     │
│                                                  │
│                    WHAT                          │
└──────────────────────┬───────────────────────────┘
                       │
                       │ semantic facts
                       │ legality constraints
                       ▼
┌──────────────────────────────────────────────────┐
│             Compiler / Semantic Core             │
│                                                  │
│  type / ownership                                │
│  alias / access                                  │
│  escape                                          │
│  effects                                         │
│  numeric envelope                                │
│  dependence                                      │
│  legality                                        │
│  verification                                    │
└──────────────────────┬───────────────────────────┘
                       │
                       │ legal execution freedom
                       ▼
┌──────────────────────────────────────────────────┐
│                   .policy                        │
│                                                  │
│  Device mapping                                  │
│  SIMD                                            │
│  Threads                                         │
│  Tiling                                          │
│  Layout                                          │
│  Memory placement                                │
│  NUMA                                            │
│  GPU execution                                   │
│  Kernel mapping                                  │
│  Transfer                                        │
│  Prefetch                                        │
│  Autotuning                                      │
│                                                  │
│                     HOW                          │
└──────────────────────┬───────────────────────────┘
                       │
                       │ candidate execution plan
                       ▼
┌──────────────────────────────────────────────────┐
│                    .target                       │
│                                                  │
│  ISA                                             │
│  Memory model                                    │
│  SIMD                                            │
│  GPU/accelerator capabilities                    │
│  Atomics                                         │
│  Synchronization                                 │
│  Precision                                       │
│  Address spaces                                  │
│  Device topology                                 │
│                                                  │
│             MACHINE CAPABILITY                   │
└──────────────────────┬───────────────────────────┘
                       │
                       ▼
┌──────────────────────────────────────────────────┐
│              Compiler / Verifier                 │
│                                                  │
│  PlanSafe                                        │
│  Target-compatible                               │
│  Numeric-legal                                   │
│  Alias-safe                                      │
│  Transition-safe                                 │
│  Runtime-safe                                    │
│                                                  │
└──────────────────────┬───────────────────────────┘
                       │
                       ▼
                  EXECUTION
```


---

## 28. 下一阶段研究方向

接下来真正该研究的是：

> **如果 `.policy` 基本承担“CUDA 的 HOW 部分”，那么它怎样做到既有 CUDA/C++ 级控制力，又不把硬件细节重新污染进 `.duj`？**

建议优先研究顺序：

```text
1. policy execution object model
2. loop/kernel/dataflow representation
3. target capability query model
4. CPU scheduling primitives
5. GPU scheduling primitives
6. memory/layout/placement model
7. policy composition
8. diagnostics
9. bounded autotuning/search
10. user-defined transformation extension
```

在这些研究完成前，不冻结最终 `.policy` surface syntax。


---

## 29. 最终裁决

过去几轮研究没有改变 DualJ 的核心理念。

它只是帮助我们把核心理念说得更精确：

> **`.duj` 是长期保存的计算思想。**

> **`.policy` 是可随机器时代变化的执行工艺。**

> **`.target` 是机器事实。**

> **compiler/verifier 的职责，是证明某种执行工艺在某台机器上没有背叛计算思想。**

而前几轮真正研究清楚的是：

> **计算思想与执行工艺之间的授权边界。**

还没有真正研究完的是：

> **执行工艺本身应该使用怎样的一门语言、怎样的 IR、怎样的 scheduling model 和怎样的硬件控制体系。**

这两件事今后必须严格区分。

---

## 30. 给后续研究的一句话

```text
先不要问：

“.policy 还能不能负责更多？”

而要问：

“.policy 能否只负责 HOW，
但仍然拥有足够强的 CUDA/C++ 级执行控制力？”
```

如果答案最终是 YES，那么 DualJ 的双层设计才真正成立。
