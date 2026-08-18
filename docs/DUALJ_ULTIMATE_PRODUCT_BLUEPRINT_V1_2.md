# DualJ 终极产品策划书 / 项目重启基线 v1.2

> **Historical research record — Historical Syntax Epoch: pre-0.0.1.**
> Code examples in this document may use pre-0.0.1 surface syntax (for
> example colon-typed `name : Type` declarations or the `result`-era
> handler spelling) and are **not** current executable DualJ authority.
> The current 0.0.1 language surface is defined by the DLR under
> `language-reference/source/docs/`.

> **日期：2026-08-09**  
> **项目：DualJ**  
> **源码后缀：`.duj`**  
> **执行策略文件：`.policy` / `*.duj.policy`（具体文件组织可演进，但语义边界不可改变）**  
> **状态：Product North Star + Restart Baseline / 长期目标基线**  
**v1.2 新增核心约束：Physics-First Ergonomics + Progressive Depth（低门槛、高上限）**  
> **用途：任何人或 AI 在不了解此前对话的情况下，只要完整阅读本文件，就应能够在不偏离目标的前提下继续、恢复或重启 DualJ 项目。**

---

# 0. 先读这一页：DualJ 到底是什么

DualJ 是一门面向科学计算、系统编程、高性能计算与长期可维护软件的通用编程语言。

它的核心不是“把 Julia、Rust、C++ 的语法拼在一起”，也不是“一个带优化配置文件的 HPC DSL”。

DualJ 的根本结构是：

```text
.duj
    = 计算思想 / 程序语义 / 算什么

.policy
    = 执行工艺 / 硬件适配 / 怎样算得更好

target / device contract
    = 机器能力的事实描述

compiler
    = 证明 policy 和 target 没有背叛 .duj
```

最重要的产品宣言是：

> **只要问题定义、理论、公式和可观察算法语义没有改变，`.duj` 就不应该因为硬件换代，甚至因为需要进行极端高性能优化而被迫改写。数据布局、存储位置、缓存利用、并行调度、SIMD、NUMA、GPU、专用 ISA，以及那些为了榨干特定硬件而会让 `.duj` 逐渐退化成 `.cpp`、CUDA 或汇编式代码的实现细节，应由 `.policy`、target layer 与 lowering/backend 吸收。**

同时：

> **这绝不意味着 `.duj` 本身不能高性能。没有任何 policy 时，DualJ AUTO 仍必须是正常、完整、安全、高性能的运行方式。Policy 是进一步下潜到极端硬件性能的通道，不是“让一门本来很慢的语言变快”的补丁。**

DualJ 的 `.duj` 还有另一条与性能同等级的重要产品原则：

> **`.duj` 的主要人体工学落点是理论物理与数值模拟。一个熟悉 MATLAB 或 Julia 的科研用户第一次读普通 `.duj` 时，应当感觉其基础难度与 Julia 接近：比 MATLAB 多一些现代语言能力，但新增能力应当主要体现为更清楚、更安全、更可验证，而不是更多编译器仪式。**

但这绝不意味着把 `.duj` 做成浅层科研 DSL：

> **DualJ 必须低门槛、高上限。科学家可以用接近 MATLAB / Julia 的认知成本开始写代码；专家则必须能够一路深入到大型科学软件、复杂泛型、系统编程、编译器、运行时和编辑器，而不需要为了“真正编程”逃回 C/C++。**

一句话：

> **Scientist-friendly, not scientist-limited. 以科学家的使用门槛为起点，而不是以科学家的常见需求为语言能力的终点。**


---

# 1. 本文件的权威角色

本文件是 **产品目标、长期架构边界、项目重启与继续开发的总基线**。

它不替代更底层的正式语义规范，但负责防止项目在长期开发中“技术上越做越多，产品上越走越偏”。

如果未来资料发生冲突，按以下优先级判断：

1. **DUJ-0001 Frozen constitutional core**：已冻结语言宪法，最高语义优先级。
2. **已经明确进入 normative / frozen candidate 的 DUJ-0003 规则**：当前 ownership / lifetime / assignment / CFG 核心。
3. **本文件**：产品 North Star、`.duj` / `.policy` / target 分工、自举与性能目标、语法稳定方向。
4. **正式语法规范 / EBNF（未来生成）**。
5. 研究 Draft、概念草案、示例代码、聊天中的探索性写法。
6. 临时原型、测试语法、compiler-internal MLIR 拼写。

若旧文档曾写：

> “Policy 不应成为图灵完备或不可出现 if/for”

则以本文件的新裁决为准：

> **禁止的是 Policy 成为第二个程序语义权威，而不是禁止 Policy 拥有计算能力。**

---

# 2. 不可改变的九条产品宪法

## P1. `.duj` 是唯一应用程序语义权威

`.duj` 决定：

- 问题定义；
- 理论与公式；
- 逻辑算法；
- 合法输入与输出关系；
- 逻辑数据结构；
- 控制流的程序意义；
- ownership / lifetime / mutation / failure 语义；
- 可观察资源释放语义；
- 数值语义 envelope；
- 任何会改变程序“算什么”的行为。

`.policy` 不得重新定义以上任何内容。

## P2. 删除所有 Policy，程序仍必须成立

删除全部 `.policy` 后，safe `.duj` 程序仍必须：

- 合法；
- 内存安全；
- 语义正确；
- 能编译；
- 能运行；
- 能用于完整自举；
- 保持高性能 AUTO 路径。

Policy 不是运行必需品。

## P3. AUTO 不是慢速 fallback

DualJ 必须明确区分：

```text
REFERENCE
    语义 oracle
    可以慢
    用于 differential verification

AUTO
    无 policy 的正常 DualJ
    正确 + 安全 + 高性能
    不允许存在结构性“高级语言税”

POLICY
    同一份 .duj
    由额外硬件知识、约束和专家控制进一步下潜
```

产品目标：

> **在项目声明的代表性 workload 上，AUTO 不应低于成熟 Julia 实现的性能区间，并应尽量逼近优秀 C++ 实现。**

这是一项严格的工程 benchmark gate，而不是声称“任意程序逐例数学上永远不慢于 Julia”。

任何明显低于成熟 Julia 的结构性性能退化，都应视为需要解释和修复的产品问题，而不能用“用户没写 policy”搪塞。

## P4. Policy 没有人为性能下限

“有了 Policy 速度无上限”的严格含义是：

> DualJ 不应因为语言设计而人为封死性能下潜通道。

Policy / target / lowering 最终可以控制或利用：

- alignment；
- layout；
- AoS / SoA；
- stack / heap / arena；
- allocation strategy；
- memory pool；
- tiling / blocking；
- loop fusion / interchange；
- unroll；
- SIMD；
- thread topology；
- work stealing；
- NUMA；
- CPU / GPU placement；
- GPU launch geometry；
- shared/local memory；
- prefetch；
- cache strategy；
- intrinsic；
- native instruction；
- custom ISA；
- specialized accelerator；
- programmable target；
- user-defined virtual CPU/GPU；
- autotuning；
- cost-model search；
- target-specific execution implementation。

最终性能仍受硬件、算法与物理约束，但语言不应成为人为瓶颈。

## P5. 极端性能工程优先离开 `.duj`

判断一个优化应该改 `.duj` 还是 `.policy`，始终执行 **Policy Necessity Test**：

> **如果为了这个优化必须修改 `.duj`，它是在表达新的理论/算法/程序语义，还是只是为了照顾某个硬件或榨取极端性能？**

若是前者：修改 `.duj`。

若是后者：不要污染 `.duj`，转向 policy / target / verified lowering / backend。

典型判定：

```text
新增物理修正项
→ .duj

改变数学模型或合法输入
→ .duj

真正换成另一个有不同可观察语义的算法
→ .duj

同一语义在新 GPU 上采用 warp-specialized kernel
→ policy / lowering

为了未来 SIMD 重排 layout 和循环
→ policy / lowering

为了 NUMA 改 placement
→ policy

为了新 ISA 使用专用指令
→ policy + target contract + verifier
```

## P6. Policy 可以计算，但不能拥有 Application Semantics

未来 Policy 可以拥有：

- condition；
- iteration；
- function；
- abstraction；
- capability query；
- search；
- cost model；
- autotuning；
- constraint construction；
- device selection；
- strategy composition。

真正的边界不是“Policy 有没有 if / for？”，而是：

> **Policy 在计算程序结果，还是在计算/选择怎样执行程序？**

允许：

```text
for tile_size in candidates
    estimate_cost(tile_size)
end
```

允许：

```text
for device in available_devices()
    evaluate_execution_cost(device)
end
```

如果下面这段循环本身定义物理模拟的意义：

```text
for particle in particles
    particle.position += particle.velocity * dt
end
```

它就必须属于 `.duj`。

一句话：

> **Policy 可以拥有 computation，但不能拥有 application semantics。**

## P7. Policy 可选择经过证明的实现，但不能成为替代算法的唯一来源

允许：

```text
.duj Semantic Algorithm
      ↓
compiler-known / library-known equivalent implementation families
      ↓
proof / guard / legality verification
      ↓
policy selects or constrains
      ↓
target/backend
```

例如某台机器出现专用指令 `PARTICLE_STEP`，Policy 可以请求使用它，但只有当 compiler / verifier 建立它与 `.duj` 语义在当前 numeric contract 下的合法等价关系时才可采用。

**Policy 不能私自把 `.duj` 的公式换成另一套公式。**

## P8. `.duj` 必须图灵完备，并最终能够自举

没有 Policy 的 `.duj` 必须足以表达一般计算。

长期至少要能舒适表达：

- 条件与循环；
- 递归；
- 函数；
- 用户定义类型；
- 泛型；
- 动态数据结构；
- 字符串 / Unicode；
- bytes；
- Option / Result 类代数数据类型；
- struct；
- enum / tagged union；
- recursive structure；
- maps / tables；
- trees / graphs；
- source span；
- arena-like structures；
- modules；
- file IO；
- process invocation；
- diagnostics；
- error propagation；
- large-codebase organization；
- runtime；
- compiler；
- editor。

“能算 Fibonacci”不构成产品级图灵完备证明。

DualJ 真正的资格考试是：

> **能不能舒服、可靠、高性能地实现自己。**

## P9. `.duj` 语法必须长期稳定

`.duj` 一旦进入正式语言基线，除非发现以下问题，否则不得随意修改：

- soundness 缺陷；
- 语义无法表达；
- 严重且不可消除的歧义；
- 实际不可实现；
- 与更高层冻结宪法直接冲突。

禁止为了“看起来更原创”、流行语法趋势、parser 实现方便、后端变化、某代硬件或一次 benchmark 而反复修改 `.duj`。

`.policy` 与 target DSL 可以更积极演进，但必须版本化，并保持 `.duj` 语义边界不变。

---

## P10. `.duj` 必须低门槛、高上限：Progressive Depth

DualJ 不通过“删掉高级能力”来降低门槛，而通过 **让高级能力按需显现** 来降低门槛。

必须同时成立：

```text
初学/科研用户：
    不需要理解完整 ownership calculus
    不需要手写 lifetime / noalias / alignment
    不需要先学系统编程才能做数值模拟
    普通代码的认知复杂度应接近 Julia

高级用户：
    可以深入类型系统
    可以写大型模块化软件
    可以写复杂泛型与数据结构
    可以表达必要的 effect / access / resource contract
    可以进行系统编程
    可以写 compiler / runtime / editor
    可以在明确边界进入 unsafe / FFI

性能专家：
    不需要把硬件细节污染进 .duj
    可以通过 policy / target / verified lowering 继续向硬件极限下潜
```

核心原则：

> **复杂语义不等于复杂语法。Compiler 内部可以极其严谨，普通 `.duj` 不应因此要求用户亲手扮演 borrow checker、alias analyzer 或 backend engineer。**

同时：

> **简单语法也不等于浅语言。任何为了 self-host、compiler、editor、runtime、系统软件所需要的真正 Programming Depth，最终都必须能在 `.duj` 内部表达。**

禁止两种极端：

```text
极端 A：
    像某些系统语言一样，
    简单数值程序也被迫暴露大量机器/ownership 仪式。

极端 B：
    像某些科研 DSL 一样，
    入门很简单，但稍微深入就撞到语言天花板，
    最终只能逃到 C/C++ extension。
```

DualJ 必须走第三条路：

```text
低门槛
    ↓
科学计算
    ↓
大型科研软件
    ↓
通用 Programming
    ↓
系统 Programming
    ↓
Compiler / Runtime / Editor
    ↓
Self-host
```

整条链都属于 `.duj`。

---

# 3. DualJ 与 Julia / C++ / Rust 的关系

DualJ 明显受到 Julia 的科学计算体验启发：

- 代码像人在写算法；
- 数学表达自然；
- `function ... end` 风格；
- `if / for / end`；
- 数组是一等对象；
- 易写性和高性能都重要。

但 DualJ 不是 Julia clone。

DualJ 也借鉴 Rust / Swift 等语言对 ownership、lifetime、move/copy 与资源安全的研究，但不照搬 Rust 的源码负担或“mutable 必然 exclusive”的模型。

DualJ 的 `.duj` 人体工学首先以 **理论物理与数值模拟** 为主要落点。对熟悉 MATLAB / Julia 的用户，普通科研代码不应出现显著的认知断层；新增的语言能力必须优先表现为“有帮助的能力”，而不是“为了编译器而存在的负担”。

这条人体工学要求只约束 `.duj` 的默认使用体验，不限制 `.duj` 的 Programming Depth。DualJ 仍然必须是一门能够深入到 compiler、runtime、editor 和系统软件的通用语言。

C++ 是当前第一代 bootstrap / implementation language，也是长期重要性能参照；但 DualJ 不应该让用户为了极端性能把主算法写成第二份 C++。

LLVM/MLIR 是当前可替换 backend，不是 DualJ 的语言身份。长期架构必须允许 MLIR/LLVM backend、custom native backend、virtual CPU/GPU backend 和 future backend 共存。

---

# 4. `.duj` 源语言的稳定视觉方向

DualJ 的原则不是“看起来必须和 Julia 不一样”，而是：

> **熟悉的地方尽量熟悉，创新集中在 DualJ 真正新增的语义。**

因此保留 Julia 式科学计算骨架：

```duj
function name(...)
    ...
end

if condition
    ...
else
    ...
end

for x in iterable
    ...
end

A[i]
f(x)
return value
```

不为了原创改成 `fn / proc / done / endif / endfor`。

---

# 5. DualJ 类型语法：当前稳定方向

DualJ 不直接采用 Julia 的 `x::Vector{Float64}` / `Vector{Float64}`。

当前稳定产品方向是：

```duj
x: Float64
x: Vector<Float64>

function norm(x: Vector<Float64>) -> Float64
    ...
end
```

统一视觉规则：

```text
name: Type
Generic<T>
function(...) -> ReturnType
```

长期可自然扩展为：

```duj
Matrix<Complex<Float64>>
Result<Value, Error>
Map<String, Symbol>
```

---

# 6. 局部 Binding 与赋值语法

当前 Surface Syntax MVM v0 的产品级方向：

## 6.1 首次赋值可建立局部 binding

```duj
x = 1.0
y = x + 2.0
```

如果当前 lexical scope 中不存在 `x`：创建 local binding，RHS 推断类型，立即 Initialized。

如果已经存在 `x`：对现有 binding assignment / reinitialization。

## 6.2 显式类型 + 初始化

```duj
x: Float64 = 1.0
```

## 6.3 显式未初始化 Binding

```duj
x: Float64
```

它不是注释或占位符，而是：

```text
Binding exists
Type = Float64
InitState = Uninitialized
cause = NeverInitialized
```

例如：

```duj
function choose(flag: Bool) -> Float64
    x: Float64

    if flag
        x = 1.0
    else
        x = 2.0
    end

    return x
end
```

允许。

而：

```duj
function bad(flag: Bool) -> Float64
    x: Float64

    if flag
        x = 1.0
    end

    return x
end
```

在 CFG join 后为 MaybeInitialized，必须被语义检查拒绝。

## 6.4 moved-from 后再次赋值是 reinitialization

```duj
A = make_vector()
B = A
# A moved/uninitialized

A = make_vector()
# A valid again
```

第二次 `A = ...` 不是新声明，而是原 Binding 的 reinitialization。

---

# 7. Scope 方向

DualJ 不应照搬 Julia 历史上的复杂 soft-scope 行为。

目标是清晰、静态、词法作用域。

```text
function
    lexical scope

if / else
    nested lexical scope

for
    nested lexical scope
```

如果外层已有 binding，内层赋值更新该 binding。

如果一个名称只在 branch 内首次出现，则默认是 branch-local，不应自动神秘提升到函数作用域。

这使 name resolution 和 initialization dataflow 职责分离。

---

# 8. `!` 的长期方向

DualJ 允许：

```duj
function normalize!(x)
    ...
end
```

函数名末尾 `!` 是合法 spelling。

长期候选方向是把 Julia 的 mutation naming convention 升级为真正可检查语义信号。

但当前 MVM 不允许仅凭 `!` 推导 noalias、exclusivity、Consume 或 ownership transfer。

---

# 9. Source Contract 与 Numeric Contract

以下 spelling 作为长期稳定方向保留：

```duj
requires condition
ensures condition
```

`requires` 是程序本身的合法输入域，和 Policy 的 `guard` 不是同一个层次。

数值语义长期方向：

```duj
numerics strict
numerics reproducible
numerics fast
```

核心规则：

> **Policy 不能自行扩大 Numeric Envelope。**

MVM 第一阶段可只实现 `strict`。

---

# 10. 当前未冻结的 Surface Syntax

以下能力是长期必须支持的，但具体 spelling 暂不因原型方便而提前冻结：

- `struct` 最终语法；
- `enum` / tagged union；
- module / import；
- trait / interface 或同等抽象；
- pattern matching；
- error propagation；
- generic constraints；
- closure；
- explicit Shared；
- read-only / mutable view；
- ref / borrow 的用户侧 spelling；
- lifetime public contract；
- concurrency；
- async；
- device declaration；
- custom ISA declaration；
- policy 复杂控制流的最终 concrete grammar。

所有新语法必须通过一个问题：

> **“这套设计能否自然写一个十万到五十万行的 DualJ 编译器和编辑器？”**

---

# 11. DUJ-0003 当前必须保持的语义基线

## 11.1 Identity 分层

必须区分：

```text
Binding
ValueInstance
StorageObject
View / dependent projection
```

它们不是同一实体。

## 11.2 Move 与 Copy

Move 保持同一 ValueInstance，改变 owner carrier，源 binding moved/uninitialized。

Copy 创建新的 ValueInstance。

但：

```text
new ValueInstance
≠ DistinctBackingStorage proof
≠ NoAlias proof
```

## 11.3 普通 assignment 由类型决定 Copy / Move

绝不允许根据 runtime size、vector length、capacity、allocation size、optimization level、CPU/GPU、device placement 或 policy 决定赋值语义。

当前 MVM：

```text
Float64          → Copy
Int64            → Copy
Bool             → Copy
Vector<Float64>  → Move
```

## 11.4 Mutation ≠ Exclusive ≠ NoAlias

普通 borrow 首先保证 lifetime safety。

单线程、确定 sequencing 下，may-alias Read/Mutate 甚至重叠 Mutate 可以合法，只是不能自动获得 noalias fast path。

`NoAlias` / `DistinctBackingStorage` 必须来自 source contract、static proof、runtime guard 或显式 unsafe assumption。

## 11.5 Escape 不是 AccessMode

AccessMode 至少：

```text
Read
Mutate
Consume
```

Escape 属于独立 lifetime effect 维度。

## 11.6 TopologyEffect 是独立维度

至少需要区分：

```text
ContentOnly
MayChangeShape
MayReplaceStorage
```

## 11.7 Cleanup 语义

逻辑资源结束点属于程序语义。

```text
logical cleanup ≠ 必须立即 physical free
```

## 11.8 Self-assignment

Vector 等 Move 类型的 `A = A` 不得 double cleanup；当前核心模型通过 staging 保持 same ValueInstance 且无重复 cleanup。

---

# 12. CFG / Dataflow 当前基线

当前抽象状态：

```text
InitState:
    Uninitialized
    Initialized
    MaybeInitialized

IdentityState:
    None
    Exact(V)
    Choice(...)
    Unknown
```

关键点：

- U → None；
- I / Maybe 对应 Exact / Choice / Unknown；
- CFG join 必须保守；
- phi / merge 不能凭空创造新的语义对象；
- fixed point 必须稳定；
- 静态 CFG 中 Copy 不能在每次 solver revisit 时制造新的动态 identity；
- 抽象 Copy destination 可成为 `Initialized + Unknown`；
- Move 可保留 abstract identity。

---

# 13. `.duj`、Policy、Target、Compiler 的职责边界

## `.duj`

稳定，长期保存：理论、公式、应用算法、逻辑 control flow、逻辑数据结构、source contracts、numeric envelope、ownership/lifetime/failure semantics。

## `.policy`

允许更快演进：execution requests、constraints、strategy search、verified implementation selection、hardware-specific tuning、layout / placement / schedule、target-specific micro-implementation、autotuning / cost model、capability-based selection。

它可以很复杂，但永远没有权力重新定义 `.duj` 的程序含义。

## Target / Device Contract

描述机器“有什么”和“能做什么”。长期至少需要：

- Capability Contract；
- Execution Model；
- Memory Model；
- Instruction Semantic Contract；
- Synchronization Model；
- Lowering / Legalization Interface；
- Verification Evidence；
- Execution / Simulation Interface。

CPU / GPU 不应是封闭 enum，而更适合作为 capability profile。

## Compiler

Compiler 是权威裁判：

```text
.duj semantic authority
        ↓
legal transformations
        ↓
policy requests
        ↓
device capabilities
        ↓
proof / guard / verification
        ↓
Verified Execution Plan
        ↓
backend
```

Compiler 必须能解释每一个重要优化与拒绝原因。

---

# 14. Safe Policy、Guard、Proof、Unsafe

长期保持三种安全策略语义：

## `prefer`

尽量采用；无法实现可以忽略；必须 explain。

## `prove`

必须静态证明；证明不了则当前 policy 配置失败，但 `.duj` 程序本身仍合法。

## `guard`

允许运行时检查：true → optimized fast path；false → safe AUTO fallback。

## `unsafe`

`unsafe` 不是“快速模式”。它表示：

> **证明责任从 compiler 转移给 programmer。**

所有 unsafe assumptions 必须可审计、可列出、不能隐藏。

---

# 15. Policy 的长期能力模型

旧思路曾想把 `.policy` 限制成很弱的声明文件。该限制已经废弃。

新原则：

```text
Policy 可以图灵强
但必须语义受限
```

是否让 `.policy` 单独成为完整通用语言暂不作为硬要求。

硬要求是：

```text
.duj                 → Turing-complete
.duj + policy system → Turing-complete / self-host capable
policy alone         → 当前不作独立要求
```

Policy engine 本身最终必须可以由 DualJ 实现。

---

# 16. 为什么极端 HPC 不应该污染 `.duj`

长期失败模式是：

```text
数学
+
硬件结构
+
cache
+
SIMD
+
GPU warp
+
编译器 workaround
+
某代 ISA 历史包袱
```

全部混入同一个源码。

DualJ 的目标是：

```text
稳定层：
    .duj
    理论 / 算法语义 / 数学模型

演化层：
    policy
    target
    lowering
    backend
```

因此未来极端实现需要 tile、warp mapping、double-buffered shared memory、async copy、register blocking、bank-conflict avoidance、vendor matrix instruction 或 target-specific launch geometry 时，默认应进入 execution layer，而不是把科学代码改写成 CUDA/C++ 风格硬件说明书。

---

# 17. 性能产品目标

## 17.1 AUTO

- 无 policy 即可作为正常生产模式；
- 不要求用户懂编译器内部；
- 不要求用户懂目标 CPU/GPU；
- 不要求手工写 ownership noise；
- 在代表性 workload 上至少达到成熟 Julia 性能区间；
- 尽量逼近优秀 C++；
- 所有明显差距必须可 explain。

首轮 benchmark 不应只调用 BLAS 自欺欺人。

需要 compiler 自己负责优化的 workload，例如 SAXPY、elementwise polynomial、stencil、reduction、alias stress、parser/tokenization、small-object、tree/graph traversal、editor text processing。

## 17.2 POLICY

目标不是固定倍数，而是逐层下潜：

```text
high-level policy
    ↓
layout / placement / scheduling
    ↓
SIMD / cache / threading
    ↓
GPU / NUMA / heterogeneous
    ↓
intrinsic / custom ISA
    ↓
programmable hardware target
```

## 17.3 REFERENCE

独立、慢、简单、可信，用作 semantic oracle、differential test、regression、bootstrap verification、AUTO/POLICY 对照。

---

# 18. 图灵完备与自举：真正的资格考试

第一个正式资格任务：

> **用 DualJ 写 DualJ 自己的编译器。**

它同时验证：

1. `.duj` 是否足够强；
2. `.duj` 是否适合大型真实软件；
3. AUTO 是否足够高性能；
4. ownership / lifetime 是否能承受 compiler workload；
5. Policy 是否能在不污染 compiler algorithm 的前提下显著优化；
6. target abstraction 是否可跨硬件；
7. DualJ 是否真正开始摆脱永久依赖 C++。

---

# 19. Bootstrap 等级

## Bootstrap-0

C++20 reference/bootstrap compiler 能编译最小 DualJ。**这是当前阶段。**

## Bootstrap-1

用 DualJ 编写 lexer、parser、AST、部分 semantic frontend，由 Stage-0 C++ compiler 编译。

## Bootstrap-2

DualJ compiler 主体由 DualJ 编写，并可编译自己的源代码。

## Bootstrap-3

```text
compiler source.duj
        ↓
compiler N
        ↓
compiler N+1
        ↓
compiler N+2
```

验证 compiler behavior、test suite、generated programs、ownership/lifetime diagnostics、policy verification 与 source semantic behavior 等价。

不默认要求 binary bitwise identical，除非正式加入 reproducible-build contract。

## Bootstrap-4

核心生态同样由 DualJ 自己维护：compiler、policy engine、device verifier、simulator、runtime、core standard library、editor。

---

# 20. 自举必须在无 Policy 时成立

必须成立：

```text
compiler.duj
    ↓ AUTO
working DualJ compiler
```

不能变成必须依赖 `magic.policy` 才正确自举。

Policy 可以让编译器更快、更少 allocation、更好 cache locality / SIMD / NUMA / parallelism，并利用 GPU/custom CPU/ISA，但没有 Policy 时 self-host chain 仍必须正确可运行。

---

# 21. Compiler 自举同时是 `.duj + .policy` 协作测试

编译器的应用语义留在 `.duj`：

```text
lexer
parser
AST
name resolution
type checking
ownership analysis
dataflow
IR construction
optimization legality
codegen semantics
policy verifier semantics
```

性能工程可以进入 Policy：

```text
AST arena layout
token-buffer alignment
hash-table layout
parallel compilation scheduling
incremental cache placement
SIMD lexer
NUMA allocation
work stealing
string scanning intrinsics
backend traversal layout
```

理想实验是 `compiler.duj` 始终不动，依次测试 AUTO、x86-64、AMD/Zen、Intel、ARM、GPU-assisted、future-custom-CPU 等策略。

---

# 22. 第二个大资格任务：用 DualJ 写编辑器

Self-host compiler 之后，正式进入一个真正可长期使用的 DualJ editor。

编辑器核心算法属于 `.duj`：

- rope / piece-table 类文本模型；
- syntax tree；
- incremental parser；
- undo tree；
- search；
- file model；
- rendering model；
- diagnostics；
- completion；
- go-to-definition；
- refactor；
- compiler integration。

Policy 可以优化：

- text-node layout；
- arena；
- small-object allocation；
- cache-aware tree；
- SIMD UTF decode；
- SIMD search；
- background thread topology；
- incremental parse scheduling；
- render buffer placement；
- GPU text rendering；
- prefetch；
- NUMA；
- IO strategy。

---

# 23. Editor 为什么是第二个资格考试

Compiler 主要压数据结构、parser、graph、CFG、递归、大量小对象、diagnostics 与 batch throughput。

Editor 主要压 Unicode、text buffer、event loop、incremental update、latency、long-running stability、fragmentation、filesystem、concurrency、rendering 与 huge files。

两者组合证明：

```text
Compiler
    → DualJ 能构建自己

Editor
    → DualJ 能承载真实长期交互式系统软件，
      并让 Policy 对低延迟性能产生真实价值
```

---

# 24. Programmable Hardware Target 长期路线

DualJ 的 target 不应固定为 `CPU | GPU`，而应是经过验证的 Device Contract。

一个设备只要满足 DualJ Hardware Contract，并通过所需 verification，就可以成为 target。

长期对象包括 real/simulated CPU/GPU、custom ISA、DSP、NPU、FPGA-like device、research accelerator、future architecture 与 research VM。

核心理念：

> **capability-driven，而不是 brand-driven。**

Compiler / Policy 查询的是 FP64、vector width、memory hierarchy、synchronization、atomics、custom native operation、alignment、execution width、supported lowering、verification level 等能力，而不是把厂商品牌写死在语言逻辑中。

---

# 25. Device Verification

Capability 至少区分：

```text
declared
verified
assumed
unverified
```

Custom ISA / native op 必须有 instruction semantic contract，并处理 FP semantics、NaN、infinity、subnormal、FMA、overflow、rounding、memory effects、synchronization 与 side effects。

不能只因为“结果看起来差不多”就成为合法 lowering。

---

# 26. IR / Compiler 分层长期目标

```text
IR-0 AST
    保留源码结构与 location

IR-1 Semantic IR / HIR
    typed values
    logical containers
    effects
    logical ownership
    source mutation
    numeric envelope
    SemanticId

IR-2 Safety / Flow MIR
    CFG
    liveness
    access
    escape/lifetime
    alias
    ownership transfer
    bounds
    effect ordering

IR-P Policy IR
    execution requests / constraints

IR-E Verified Execution Plan
    已经被证明或 guard 的执行决策

Backend IR
    MLIR / LLVM / custom target
```

禁止过早把一切 lowering 成裸 pointer，然后再试图重建 ownership 语义。

---

# 27. 当前 Compiler Implementation Policy

当前第一代实现语言：C++20。

原则：

1. 先写正确、可审计的 C++ reference 实现；
2. 性能不足时优先 algorithm / data structure / layout / portable C++；
3. 再进入 intrinsics / SIMD / compiler builtins；
4. 再进入 LLVM/MLIR lowering；
5. 只有确有必要才进入 target-specific handwritten assembly。

Assembly 必须是 target-specific leaf、有隔离接口、尽可能保留 C++ reference path，且不能重新定义语言语义或自行授权 ownership/lifetime/noalias。

---

# 28. 当前项目真实实现状态（2026-08-09）

## Repo / Toolchain

```text
repo:
    /home/pc/dualj-dev/DualJ

LLVM:
    /home/pc/dualj-dev/llvm-project
    /home/pc/dualj-dev/llvm-project/build

branch:
    feat/duj-dialect-bootstrap
```

最近一次确认：工作区在 commit `933813b` 后 clean。

## 28.1 语义文档状态

```text
DUJ-0001
    FROZEN constitutional core

DUJ-0002
    Research Draft J
    NOT FROZEN

DUJ-0003
    MVM Normative Core v0
    SEMANTIC FROZEN CANDIDATE
    NOT FINAL FROZEN

I0 Documentation Consolidation
    COMPLETE
```

Backend fact / noalias integration：HOLD。

新的通用 `!duj.fact`：禁止继续扩张。

## 28.2 I2-A：Straight-Line Ownership State Kernel

已完成并提交。

能力包括 pure C++20、IR-independent、scalar Copy、Vector Move、overwrite、cleanup、self-assignment、moved binding reinitialization、use diagnostics、identity/storage/cleanup invariant checks。

```text
d6046fe implement DUJ-0003 I2-A ownership state kernel
```

## 28.3 I2-B：CFG Init / Identity Dataflow

已完成并提交：

```text
075d115 implement DUJ-0003 I2-B CFG dataflow
```

## 28.4 I2-B2：MLIR DataFlowSolver Adapter

已完成：

```text
9893331 integrate DUJ-0003 dataflow with MLIR solver
```

## 28.5 Abstract Assignment Transfer

已完成：

```text
f63f1dd add DUJ-0003 abstract assignment transfer
```

关键原则：静态 MLIR op 不能在 solver 每次 revisit 时伪造 dynamic fresh ValueInstanceId。因此 scalar Copy destination 可抽象为 `Initialized + Unknown`，Vector Move 则保留 abstract identity。

## 28.6 Binding IR

当前 compiler-internal IR：

```mlir
%a = duj.binding.declare : !duj.binding<"f64">
%b = duj.binding.declare : !duj.binding<"f64">
duj.binding.assign %a, %b : !duj.binding<"f64">
```

关键设计：SSA handle 表示 binding identity；numeric `BindingId` 留在 analysis 内部；`ValueInstanceId` 不进入 textual MLIR；只有统一 `duj.binding.assign`；不创建 `duj.copy` / `duj.move`；mode 由 type semantics 决定。

```text
8cdad3e add DUJ-0003 binding assignment IR
```

## 28.7 MLIR Assignment → Dataflow Bridge

已完成并提交。

真实验证：

```text
f64 assignment
    → Copy
    → destination I/Unknown

vector_f64 assignment
    → Move
    → source U/None
    → destination preserves Exact identity
```

失败路径：missing mapping、BindingId collision、IR/semantic type mismatch 均拒绝。

```text
933813b wire DUJ-0003 assignment IR into dataflow
```

最近提交链：

```text
933813b wire DUJ-0003 assignment IR into dataflow
8cdad3e add DUJ-0003 binding assignment IR
f63f1dd add DUJ-0003 abstract assignment transfer
9893331 integrate DUJ-0003 dataflow with MLIR solver
075d115 implement DUJ-0003 I2-B CFG dataflow
d6046fe implement DUJ-0003 I2-A ownership state kernel
```

---

# 29. 当前最重要的事实：FIRST FREE-CODE TEST 尚未达成

当前 compiler-internal 语义链已经接通：

```text
I2-A concrete ownership
        ↓
I2-B CFG domain
        ↓
abstract assignment transfer
        ↓
duj.binding IR
        ↓
SSA handle ↔ BindingId
        ↓
MLIR DataFlowSolver
```

但真正 `.duj source → lexer/parser/AST → 上述语义链` 尚未完成。

曾经提出过 `fn main(a: f64) { let b: f64 }` 临时方案，**已明确作废**。

之后短暂纠正成 Julia 原样 `a::Float64 / Vector{Float64}`，也不是当前 DualJ 目标。

必须继续遵守本文件的 Surface Syntax 方向。

---

# 30. 立即下一步：Surface Syntax MVM v0 EBNF

不要立刻为赶 `.duj` demo 再造临时 parser 语法。

下一步是：

> **将本文件已确定的 Surface Syntax 压成最小、可实现、可扩展、可测试的 EBNF 与 lexical rules。**

第一版至少明确：identifier、`!` 末尾规则、keywords、newline/semicolon、comment、literals、`function/end`、parameter、`name: Type`、`Generic<T>`、`-> ReturnType`、`x = expr`、`x: T = expr`、`x: T`、`if/else/end`、`for/in/end`、call、indexing、arithmetic precedence、`return`、scope、source location、parse errors。

---

# 31. 第一次真正 `.duj` 测试应该证明什么

FIRST FREE-CODE TEST 必须是诚实路径：

```text
user-written .duj
    ↓
DualJ lexer/parser
    ↓
AST / source bindings
    ↓
compiler-internal binding IR
    ↓
DUJ-0003 transfer
    ↓
DataFlowSolver
    ↓
accept / reject
```

不能用 regex 假装完整 parser 后绕过 AST，不能直接构造 semantic environment 而不反映 source binding，不能只测试语法成功，也不能绕过 DUJ-0003。

只有 `.duj` 文件真正进入已存在 semantic core，才能宣布 `FIRST FREE-CODE TEST`。

---

# 32. 从 MVM 到通用语言的能力闭合

为了最终写自己的 compiler，后续必须逐步加入：

## Data

`String`、Unicode、Byte/UInt8、`Vector<T>`、tuple/product types、`Option<T>`、`Result<T,E>`、struct、enum/tagged union、recursive data、maps/tables。

## Language

user-defined types、generics、modules/imports、error propagation、pattern matching 或等价能力、closures、recursion、deterministic evaluation order、library abstraction、controlled FFI、file/process IO。

## Compiler-scale

source spans、symbol tables、AST、IR、CFG、graphs、arenas、diagnostics、incremental data structures。

这些是 self-host 前的真实能力需求，不是 optional decoration。

---

# 33. 第一个重大产品 Gate：DualJ Compiler

当语言能力足够后，必须停止继续堆“看起来很酷”的功能，开始写：

```text
DualJ compiler in DualJ
```

通过标准：

- lexer/parser 用 DualJ；
- AST / name resolution 用 DualJ；
- type system / semantic analysis 用 DualJ；
- ownership / dataflow 关键部分用 DualJ；
- policy parser / verifier 能逐步迁移；
- AUTO 可以完成 self-build；
- Policy 只能优化，不是 correctness requirement；
- stage N / N+1 / N+2 行为一致；
- test suite 全过；
- diagnostics 关键行为一致。

达到这里才可以说 DualJ 真正开始“脱离 C++ 篱下”。

---

# 34. 第二个重大产品 Gate：DualJ Editor

Self-host compiler 之后，正式进入 DualJ editor。

目标不是炫技文本框，而是长期可用、可逐步演进成 IDE 的真实软件。

通过它验证 Unicode、file IO、long-running memory behavior、low latency、incremental parsing、compiler integration、async/background work、rendering、policy-driven performance 与 large-file scaling。

---

# 35. 未来 DualJ 生态闭环

```text
DualJ
  ├─ compiler
  ├─ editor / IDE
  ├─ core standard library
  ├─ runtime
  ├─ policy engine
  ├─ target/device verifier
  ├─ simulator
  ├─ package/build tooling
  └─ programmable hardware descriptions
```

核心部分全部可以用 DualJ 自己维护。

最终 C++ / MLIR / LLVM 仍可以存在，但不再是语言存在的唯一前提。

---

# 36. 兼容性与版本策略

## `.duj`

高稳定。Breaking syntax change 极少；breaking semantic change 更少；每次 breaking change 必须有正式原因并提供 migration tooling；绝不因为后端或硬件变化而 breaking。

## `.policy`

可演进，但必须版本化。允许随着新硬件、新 capability、新 scheduling、新 accelerator、新 optimizer 更快更新，但旧 `.duj` 不能因此失去语义意义。

## Target Contract

必须 versioned。新增 capability 时老 target 不应无故失效；未验证 capability 不得偷偷被当成事实；compiler explain report 必须说明 target decision。

---

# 37. CLI 长期方向

```text
duj check file.duj
duj build file.duj
duj run file.duj

duj build file.duj --policy file.duj.policy

duj explain file.duj
duj explain-policy file.duj --policy file.duj.policy

duj emit-ir file.duj --stage=semantic
duj emit-ir file.duj --stage=safety
duj emit-ir file.duj --stage=exec
duj emit-ir file.duj --stage=llvm

duj emit-asm file.duj
```

当前内部工具如 `standalone-opt` / `standalone-translate` 不是最终用户语言体验。

---

# 38. Explainability 是一等产品功能

未来用户应能问：

```text
为什么这里 Copy？
为什么这里 Move？
为什么 A moved-from？
为什么此处 MaybeInitialized？
为什么两个参数仍 may-alias？
为什么 noalias 没有成立？
为什么 vectorization 没发生？
为什么 guard 生成 fallback？
为什么 policy request 被拒绝？
为什么选这个 device？
为什么没有用 native instruction？
```

Compiler 应回答源码级解释。

---

# 39. 测试哲学

每个核心功能至少要有：

1. Positive semantic test；
2. Negative semantic test；
3. Regression test；
4. Differential test（能做时）；
5. Invariant test；
6. Compiler explain test；
7. AUTO vs REFERENCE；
8. POLICY vs AUTO；
9. cross-target test（后期）。

对于 semantic changes，永远优先：

```text
先定义行为
→ adversarial cases
→ pure semantic model
→ integration
→ backend
```

而不是先生成 LLVM 再解释为什么应该是对的。

---

# 40. 性能测试哲学

不要用“调用外部高度优化库”掩盖语言/编译器问题。

要测 compiler 自己负责的 loop、alias、bounds、allocation、vectorization、layout、code size、compile time、generated assembly、cache behavior、latency、throughput。

长期基准至少对比：

```text
Julia
C++ -O3
DualJ REFERENCE
DualJ AUTO
DualJ POLICY
```

结果必须解释“差距来自哪里”。

---

# 41. 绝对禁止的架构漂移

以下情况出现时应立即停止实现并回到设计层：

- 为某个 backend 改 `.duj` 的数学语义；
- Policy 开始承载应用领域算法；
- 无 Policy 变成明显慢速模式；
- Copy / Move 由对象大小决定；
- Mutate 自动当成 NoAlias；
- 新 ValueInstance 自动当成 distinct storage；
- LLVM / MLIR 成为 source semantic authority；
- 为第一版方便把 DualJ 写成 `fn {}` / `let`；
- 为了“更像 Julia”随意换回 `x::T / Vector{T}`；
- 为极端 HPC 把 `.duj` 写成 C++/CUDA/assembly 风格硬件脚本；
- Safe policy 直接翻译成 LLVM assumption；
- 未证明的 noalias / alignment / target capability 偷偷成为 optimizer fact；
- 为赶进度直接实现通用 `!duj.fact`。

---

# 42. 研究与实现节奏

推荐永久工作流：

```text
Design / theorem / semantics
        ↓
adversarial examples
        ↓
pure reference model
        ↓
unit tests
        ↓
IR representation
        ↓
dataflow / integration
        ↓
backend
        ↓
performance
```

重大新层不应一开始就“边写 parser 边决定语言是什么意思”。

---

# 43. DUJ-0004 进入规则

当前仍处于 DUJ-0003 整合与 Source Surface 收敛阶段。

不要因为现有语义链已接通就随意宣布 `DUJ-0003 Final Frozen`。当前不是。

当真正进入 DUJ-0004 时，第一句话必须是：

> **现在进入 DUJ-0004，只思考，不编码。**

先研究，后实现。

---

# 44. 当前开发协作协议（给未来 AI / 人类）

用户的 WSL 是权威环境。不要声称拥有直接 WSL 访问。

每次开发遵守：

```text
AI 给一步
（通常修改 + git diff --check + build/test）

→ 用户在 WSL 执行

→ 用户贴完整输出

→ AI 只根据真实输出判断

→ 再给下一步
```

不要一次扔巨大多阶段实施。

不要自动 reset / restore / clean / stash / rebase。Dirty 时先 inspect。

---

# 45. 当前仓库继续开发时的第一检查

重启项目后先确认：

```text
repo:
    /home/pc/dualj-dev/DualJ

branch:
    feat/duj-dialect-bootstrap

expected HEAD around:
    933813b
```

然后运行：

```text
git status --short
git log -6 --oneline
```

不要假设文件没有变化。

---

# 46. 当前下一阶段建议路线

严格顺序：

```text
1. Surface Syntax MVM v0 EBNF
2. lexer/parser/AST 最小真实路径
3. FIRST FREE-CODE TEST
4. scalar executable path
5. control flow + CFG source integration
6. Vector<T> / indexing / mutation
7. reference execution path
8. AUTO codegen
9. general language features required by self-host
10. policy engine
11. verified target/device contract
12. compiler self-host
13. editor
14. ecosystem self-host
```

不要为了 programmable hardware 的宏大远期方向跳过 Source Language，也不要为了赶 self-host 一次实现完整 Julia/Rust/C++。

---

# 47. MVM 当前范围与长期范围必须分开

当前 MVM 可以只支持：

```text
Float64
Int64
Bool
Vector<Float64>
function
locals
return
if
for
+ - * /
1D indexing
element mutation
```

这只是开发切片，不是 DualJ 的长期语言上限。

长期目标是通用、自举、系统级、科学计算级语言。

---

# 48. “第一眼像 Julia，真正用起来是 DualJ”

期望用户体验：

```text
第一眼：
    有 Julia 的亲缘感
    科学计算很自然

写一会：
    x: T
    Generic<T>
    -> T
    contracts
    ownership
    policy
    explainability
    明显不是 Julia

深入：
    可验证 execution policy
    programmable targets
    self-host
    extreme hardware tuning
    是完全不同的语言架构
```

---

# 49. DualJ 的最终“身份测试”

如果未来有人提议一个功能或重构，必须问：

1. 它改变 `.duj` 算什么吗？
2. 它只是改变怎样执行吗？
3. 它是否把硬件时代细节污染进 `.duj`？
4. 删除所有 Policy 后程序是否仍完整？
5. AUTO 是否仍是高性能一等路径？
6. 它是否让 `.duj` 更难自举？
7. 它是否让 compiler/editor 难以自然实现？
8. 它是否把 backend 偶然特性提升成语言语义？
9. 它是否错误混淆 ownership / alias / storage identity？
10. 它是否让 Policy 变成第二个 application program？

只要任何答案触碰宪法，应暂停实现。

---

# 50. 最终目标图

```text
                         DualJ Source
                         program.duj
                              │
                              │ “WHAT”
                              ▼
                    Source Semantic Authority
                              │
                   ┌──────────┴──────────┐
                   │                     │
                   ▼                     ▼
          ownership / lifetime       numeric contract
          effects / failure          legal input/output
                   │                     │
                   └──────────┬──────────┘
                              ▼
                     Semantic / Safety IR
                              │
                     legality / proof
                              │
              ┌───────────────┴────────────────┐
              │                                │
              ▼                                ▼
          AUTO planner                      .policy
          compiler best effort             “HOW”
              │                                │
              │                capability/search/tuning/
              │                layout/schedule/placement
              │                                │
              └───────────────┬────────────────┘
                              ▼
                     Verified Execution Plan
                              │
                    Device / Target Contract
                              │
              ┌───────────────┼────────────────┐
              ▼               ▼                ▼
           LLVM/MLIR       Custom CPU       Future Device
              │               │                │
              └───────────────┴────────────────┘
                              ▼
                            Execute
```

关键方向永远单向：

```text
.duj constrains policy
policy cannot redefine .duj
```

---

# 51. 最后的项目宣言

DualJ 想解决的，不只是“怎么再造一门更快的语言”。

它要解决的是一个长期存在的矛盾：

```text
人类希望长期保存：
    理论
    公式
    算法思想
    程序意图

机器世界不断变化：
    CPU
    GPU
    cache
    SIMD
    NUMA
    memory
    ISA
    accelerator
    compiler
```

传统做法经常让两者混成同一份源码，因此每一代硬件都会把过去的“高性能代码”变成新的历史包袱。

DualJ 的答案是：

> **让 `.duj` 尽可能成为长期保存的计算思想，让 `.policy` 成为随机器时代更新的执行工艺，让 target 描述机器事实，让 compiler 负责证明执行工艺没有背叛计算思想。**

而 DualJ 自己必须证明这个理念不是口号。

它的第一场考试是：

> **用 DualJ 写 DualJ 编译器，并在无 Policy 的 AUTO 模式下完成真正自举；随后通过不同 Policy 在不同 target 上压出性能，而不改 compiler.duj 的算法语义。**

第二场考试是：

> **用 DualJ 写一个真实编辑器，用长期运行、Unicode、大文件、增量解析、低延迟、渲染和并发工作负载检验 `.duj` 的软件工程能力，以及 Policy 的真实性能上限。**

当 compiler、editor、runtime、policy engine、device verifier、simulator 和 core stdlib 都能够由 DualJ 自己维护时，DualJ 才真正完成从“借助 C++/LLVM 诞生”到“能够独立延续自身”的转变。

---

# 52. 给未来继续项目的人或 AI 的一句话

如果你只记住一件事，请记住：

> **不要为了让当前机器跑得更快，就让 `.duj` 逐渐变成另一份 C++。只要计算思想没有改变，优先保持 `.duj` 不动，让 Policy、Target 和经过验证的 Lowering 去追逐硬件时代。与此同时，AUTO 必须本身就足够强——DualJ 不允许把高性能变成只有专家写 Policy 才能获得的特权。**

但还必须同时记住第二件事：

> **不要为了让 `.duj` 对科研用户友好，就把它做成浅层 DSL。DualJ 的目标是低门槛、高上限：MATLAB / Julia 用户可以轻松进入，而同一门 `.duj` 必须最终足以编写 DualJ 自己的 compiler、runtime 和 editor。**

---

# 53. Physics-First Ergonomics：理论物理是 `.duj` 的主要人体工学落点

DualJ 的默认语言体验，应以理论物理、计算物理和数值模拟的真实工作流作为主要人体工学基准。

这里的“主要落点”不是说 DualJ 只服务物理，而是：

> **当语言设计在“编译器内部方便”和“科研用户自然表达”之间发生冲突时，只要不破坏安全、可实现性和长期 Programming Depth，优先保护科研用户的表达自然度。**

首要参考用户：

```text
MATLAB user
Julia user
theoretical physicist
computational physicist
scientific programmer
HPC researcher
```

他们第一次接触普通 `.duj` 时，理想反应应该是：

> “哦，这个语法难度和 Julia 差不多。比 MATLAB 多了一些现代能力，但这些新增能力是在帮我，而不是让我替编译器打工。”

不希望出现的反应：

> “为什么写一个矩阵演化之前，我要先理解半套 borrow checker、allocator、SIMD、cache、lifetime annotation？”

---

# 54. Physics Ergonomics Gate

每一批新的 `.duj` surface syntax 在冻结前，都必须经过 **Physics Ergonomics Gate**。

至少用真实或接近真实的数值物理任务进行审查：

- ODE 时间演化；
- PDE finite difference；
- Schrödinger equation；
- Gross–Pitaevskii equation；
- classical Hamiltonian dynamics；
- Ising / lattice model；
- Monte Carlo；
- Floquet evolution；
- BdG；
- eigenproblem；
- sparse linear algebra；
- FFT；
- tensor contraction；
- root finding；
- optimization；
- parameter sweep；
- stochastic trajectory；
- data fitting；
- uncertainty / ensemble simulation。

每个样例至少问：

1. 与 Julia / MATLAB 相比，代码长度是否无意义膨胀？
2. 物理公式是否仍然肉眼可见？
3. ownership / lifetime 机制是否遮挡了物理逻辑？
4. 普通用户是否被迫理解 backend 概念？
5. 是否需要无意义的 type ceremony？
6. 数学索引、数组、循环、函数是否自然？
7. compiler 能否自动推断大多数普通 access / ownership 行为？
8. AUTO 是否无需额外性能 annotation？
9. 删除所有 policy 后是否仍是完整科研程序？
10. 加入极端 policy 后 `.duj` 是否仍可保持不动？

核心判定：

> **物理公式必须比语言机制更显眼。**

如果一个原本 Julia 十几行就能自然表达的物理 kernel，在 DualJ 中因为 ownership ceremony 变成几十行，则默认视为语言设计失败，需要重新审查；不能用“安全语言本来就这样”作为免责理由。

---

# 55. Progressive Depth Principle：低门槛不是删功能，而是隐藏非必要复杂度

DualJ 的学习曲线应是渐进展开，而不是“第一天就把全部语言暴露出来”。

推荐的用户认知层级：

```text
Level 1 — Scientific Core
    variables
    literals
    arrays
    indexing
    arithmetic
    functions
    if / for
    basic types
    numerical libraries

Level 2 — Serious Scientific Software
    explicit types
    modules
    contracts
    generics
    structured errors
    reusable APIs
    data structures

Level 3 — Advanced Programming
    user-defined algebraic data
    recursive structures
    iterators
    closures
    sophisticated generic abstractions
    explicit resource-sensitive APIs
    concurrency models
    controlled FFI

Level 4 — Systems / Compiler Author
    explicit effects where needed
    access contracts where inference is insufficient
    ownership-sensitive library boundaries
    runtime interfaces
    compiler IR / CFG / graph structures
    low-level resource control
    explicit unsafe boundaries

Separate Axis — Performance Engineering
    .policy
    layout
    SIMD
    NUMA
    GPU
    ISA
    custom hardware
```

最关键的规则：

> **Level 4 的存在不能增加 Level 1 的日常负担。**

---

# 56. Programming Depth 与 Execution Depth 必须是两条独立轴

DualJ 必须避免把“高级编程”和“硬件调优”混为一谈。

```text
                Programming Depth (.duj)
                        ↓
                simple equations
                numerical models
                large scientific software
                generic libraries
                compiler
                runtime
                editor
                operating/system-level components
                self-host


Execution Depth (.policy / target)
AUTO → layout → cache → SIMD → threads → NUMA → GPU → ISA → custom hardware
```

因此：

```text
“我要写一个复杂 compiler”
    → .duj 更深

“我要让同一个 compiler 在新 CPU 上更快”
    → policy 更深
```

又例如：

```text
“我要实现新的求解算法”
    → .duj

“我要把已有求解算法在 GPU 上做极端 tile/warp 优化”
    → policy
```

这两条轴必须正交。

---

# 57. `.duj` Complexity Budget

任何新 `.duj` feature 都必须回答三个问题。

## 57.1 它是否表达真实程序语义？

如果是，则有资格进入 `.duj`。

例如：

- function contract；
- numeric semantics；
- error behavior；
- ownership-sensitive resource semantics；
- explicit concurrency semantics；
- algorithmic data structure。

## 57.2 它是否能被 compiler 可靠推断？

如果普通场景能推断，则默认不要求用户手写。

典型例子：

```text
Read / Mutate / Consume
simple lifetime relation
obvious local ownership
ordinary type inference
```

必要时可以为：

- public API；
- FFI；
- low-level library；
- ambiguous case；
- explicit audit boundary；

提供更深 annotation。

## 57.3 它是否只是 execution/hardware detail？

如果是，默认不要进入 `.duj`。

例如：

```text
alignment(64)
AVX width
warp count
cache tile
NUMA node
GPU block size
prefetch distance
specific register allocation
```

优先进入：

```text
policy
target
verified lowering
backend
```

---

# 58. “复杂语义 ≠ 复杂语法”是正式设计要求

DualJ 内部可以拥有非常复杂的模型：

```text
Binding
ValueInstance
StorageObject
OwnerCarrier
LifetimeDependency
AccessMode
TopologyEffect
IdentityState
CFG lattice
Evidence
Guard Certificate
Verified Execution Plan
```

但普通科研代码仍然应该能够写：

```duj
B = A
```

而不是：

```text
move_unique_owned_value_with_lifetime_rebase(...)
```

Compiler 的职责之一，就是 **用更复杂的内部模型换取更简单的用户模型**。

所以：

```text
内部严谨度 ↑
        ↓
用户需要亲自处理的机械复杂度 ↓
```

这是 DualJ 的核心优势，而不是矛盾。

---

# 59. `.duj` 必须足够深：明确禁止“科研 DSL 天花板”

Physics-first 只规定默认人体工学，不规定能力天花板。

DualJ 最终必须能够直接实现：

```text
compiler
runtime
editor
package/build tools
policy engine
device verifier
simulator
scientific libraries
system libraries
large interactive applications
```

因此 `.duj` 长期必须能够承载至少这些能力类别：

```text
rich user-defined types
generic programming
recursive data
modules
abstraction
error handling
resource management
concurrency
IO
process/system interfaces
FFI
unsafe escape boundary
incremental data structures
large codebase organization
```

如果某个能力是“真正编程”所需，而不是硬件调优所需，就不能因为“我们主要服务科学家”而把它驱逐到 C++ 或 Policy。

DualJ 不接受这种失败模式：

```text
简单科研代码很好写
        ↓
一旦要写 compiler / editor
        ↓
必须切换 C++ / Rust
```

那会制造新的 two-language problem。

---

# 60. 新功能的“净收益”准入原则

一个新 `.duj` 语法不应该仅仅因为“有用”就被加入。

它必须满足：

```text
用户获得的语义 / 安全 / 可维护性收益
>
增加的日常认知成本
```

倾向值得进入 `.duj` 的例子：

```text
x: Float64
requires ...
ensures ...
numerics strict
structured error semantics
module / generic / user type
```

因为它们直接改善程序意义、API、诊断、可维护性或科学语义。

倾向不应进入普通 `.duj` 的例子：

```text
@align(64)
@simd_width(512)
@numa_node(1)
@cuda_block(256)
@prefetch_distance(...)
```

即使这些非常有性能价值，也主要属于 execution layer。

---

# 61. MATLAB / Julia 用户迁移体验目标

## MATLAB 用户

理想路径：

```text
变量
数组
索引
矩阵
循环
函数
数值库
```

都保持低认知距离。

DualJ 比 MATLAB 多出的主要能力应让用户感受到：

```text
更清楚的类型
更好的 diagnostics
更可靠的资源安全
更明确的 API contract
更可控的数值语义
更强的大型项目能力
```

而不是：

```text
更繁重的机器管理
```

## Julia 用户

应很快识别：

```text
function ... end
if / for / end
科学计算表达
数组与函数风格
```

同时逐步看到 DualJ 自己的：

```text
x: T
Generic<T>
-> T
contracts
ownership safety
numeric contract
policy separation
```

目标是：

> **第一眼有 Julia 的亲缘感，深入之后发现它是一套更强调长期语义、资源安全、可验证执行策略和自举能力的语言。**

---

# 62. 编译器与编辑器是 Progressive Depth 的双重资格考试

## Compiler Gate

编译器证明：

```text
.duj 不是浅层数值 DSL
```

如果 DualJ 能用自己的 `.duj` 自然实现：

```text
lexer
parser
AST
type checker
ownership analysis
dataflow
IR
optimizer
policy verifier
device model
codegen
```

则说明 Programming Depth 足够。

同时不同 policy 在不修改 `compiler.duj` 的情况下优化：

```text
token layout
arena
SIMD lexer
parallel scheduling
NUMA
string scan
```

证明 `.duj + policy` 分工成立。

## Editor Gate

编辑器证明：

```text
DualJ 不只是 batch compiler / HPC kernel language
```

它测试：

```text
Unicode
long-running state
latency
incremental algorithms
UI/event loop
large files
memory behavior
background concurrency
rendering
```

同时 Policy 可以测试：

```text
SIMD UTF/search
arena layout
thread scheduling
GPU rendering
IO strategy
cache placement
```

因此：

```text
Compiler
    = Programming Depth + self-host + policy collaboration

Editor
    = general software depth + real-world latency + policy performance ceiling
```

---

# 63. Surface Syntax 的“双样例冻结法”

今后任何准备冻结的 `.duj` 语法，都必须同时通过两套样例。

## A. Physics Corpus

检查：

```text
是否自然
是否接近 Julia/MATLAB 认知成本
公式是否清楚
是否无 ownership ceremony
```

## B. Compiler Corpus

检查：

```text
是否支持复杂数据结构
是否支持模块化
是否可读
是否可扩展
是否不会很快撞到语言上限
```

只通过 A：

```text
可能是一个好用但浅的 DSL
```

只通过 B：

```text
可能是一个强但科研用户不想写的系统语言
```

DualJ 必须同时通过 A 和 B。

---

# 64. 更新后的语言身份

DualJ `.duj` 的最终定位不是：

```text
“给物理学家用的简单语言”
```

也不是：

```text
“编译器作者用的复杂系统语言”
```

而是：

> **一门以理论物理/数值模拟为默认人体工学标尺、以 Julia 级别入门复杂度为目标、但拥有完整通用 Programming Depth 并最终能够 self-host 的语言。**

英文内部定位可使用：

> **Scientist-friendly, not scientist-limited. Low floor, high ceiling, full programming depth.**

中文：

> **门槛低，但内容绝不浅；以科学家的使用门槛为起点，而不是以科学家的常见需求为终点。**

这条与以下原则同级：

```text
.duj semantic authority
AUTO high performance
policy absorbs extreme hardware complexity
self-host
surface syntax stability
```

---

# 65. v1.2 最终检查表

未来任何人或 AI 在继续 DualJ 前，都应能回答：

```text
1. .duj 是否仍然是唯一 application semantic authority？
2. 没有 policy 是否仍能正确运行、自举并保持高性能？
3. 极端硬件优化是否优先进入 policy / target？
4. policy 是否没有偷走应用算法？
5. .duj 普通科学代码的难度是否仍接近 Julia？
6. MATLAB 用户是否能以较低门槛迁移？
7. 是否避免了无意义 ownership/lifetime ceremony？
8. .duj 是否仍能继续向 compiler/runtime/editor 深入？
9. 是否出现“科研 DSL 天花板”？
10. 是否把 Programming Depth 和 Execution Depth 混在一起？
11. 新语法是否通过 Physics Corpus？
12. 新语法是否通过 Compiler Corpus？
13. 物理公式是否仍比语言机制更显眼？
14. Level 4 高级能力是否无意增加 Level 1 的负担？
15. compiler/editor 两个终极资格任务是否仍然可达？
```

如果其中任何关键答案变成“否”，项目应立即暂停扩张并重新校正。

---

# 66. 最终一句话（v1.2）

> **DualJ 要让理论物理学家像使用 Julia / MATLAB 一样自然地开始编程，却不把他们困在一门浅语言里；同一门 `.duj` 必须能够一路深入到大型科学软件、系统编程、编译器、运行时和编辑器。与此同时，任何只是为了追逐极端硬件性能而出现的复杂度，都应尽量被 `.policy`、target 和 verified lowering 吸收，而不是反过来污染计算思想本身。**

这就是 DualJ v1.2 的完整产品边界。

---

# 67. 终极目标扩展：Minimal-Trust Bootstrap 与“装上就能站起来”的 DualJ

本节记录 2026-08-11 确认的长期终极方向。它**扩展**前述 self-host / target / policy 路线，但**不改变当前研究优先级，也不授权现在跳过 Source Language、Function Result、Contract IR、self-host 前置研究去实现裸机、汇编 seed 或自适应 runtime**。

DualJ 的终极目标不应停留在：

```text
DualJ can compile itself.
```

而应进一步达到：

> **在一个受支持的机器环境中，只要安装 DualJ language package，就能够启动、编译、运行、检查、优化和继续构建 DualJ 程序，而不要求用户预先安装 C++ compiler、手工搭建 LLVM/MLIR toolchain，或依赖一个庞大的 C++ DualJ compiler 才能“出生”。**

长期内部口号：

> **Install DualJ. Run DualJ. No external compiler required.**

更严格的架构表述：

> **DualJ should be able to grow a complete DualJ environment from a minimal, transparent, auditable machine-specific bootstrap root.**

当前 C++20 compiler 因而被正式视为：

```text
Stage-0 Research / Reference / Bootstrap Compiler
```

而不是永久的语言本体。

理想演化：

```text
Generation 0
C++ research / reference compiler
        ↓
Generation 1
DualJ self-hosted compiler
C++ only as historical bootstrap seed/oracle
        ↓
Generation 2
DualJ-native toolchain
compiler / policy engine / build tools / core stdlib / editor
主要或全部由 .duj 实现
        ↓
Generation 3
Minimal-Trust Bootstrap
不需要一个外部 C++ compiler 才能启动完整 DualJ
        ↓
Generation 4
Self-Adapting DualJ Environment
DualJ 自己理解当前机器并让 AUTO / policy 形成合法执行计划
```

C++ 可以继续作为：

- historical oracle；
- differential verification reference；
- bootstrap archaeology artifact；
- regression comparison implementation。

但长期正常开发链和终端用户安装链不应以它为必需前提。

---

# 68. “Any Machine, Any Workshop” 原则

长期产品体验目标：

> **只要一台机器实现或携带 DualJ 所需的 Bootstrap / Target Contract，用户安装一个 DualJ package 后，就能够在该机器上建立可运行的 DualJ 环境。**

这里的 “any machine” 不是魔法意义上的“完全未知 ISA 无需任何入口即可自动理解”。机器至少必须提供一个可执行的最小根：

```text
machine-specific bootstrap seed
或
firmware / platform-provided DualJ Bootstrap Contract
```

例如：

```text
bootstrap/x86_64
bootstrap/aarch64
bootstrap/riscv64
bootstrap/<future ISA>
```

或未来由硬件/firmware 原生暴露一个标准 bootstrap interface。

一旦最小根成立，后续尽可能由 DualJ 自己完成：

```text
minimal bootstrap
    ↓
portable/bootstrap representation
    ↓
DualJ Stage 1
    ↓
DualJ Stage 2
    ↓
full compiler
    ↓
policy engine
    ↓
stdlib / tools / editor
```

最终用户不应被迫处理：

```text
Where is clang?
What is LLVM_DIR?
Which MLIR build do I need?
Which CMake/Ninja combination is required?
How do I build the bootstrap compiler manually?
```

这些可以存在于开发内部，但不应成为成熟 DualJ 的用户出生仪式。

---

# 69. Machine Environment Contract：机器不是品牌字符串，而是一组能力

DualJ 不应把机器抽象成：

```text
CPU == "Vendor X Model Y"
GPU == "Vendor Z Model W"
```

品牌/型号可以用于 diagnostics、workaround database 或 profiling metadata，但不应成为 execution semantics 的主要 authority。

长期应建立：

```text
MachineEnvironmentContract
```

它描述“当前机器是什么、有什么、能做什么”，而不是“它叫什么”。

建议至少分层：

```text
MachineEnvironmentContract
│
├── NativeInstructionContract
├── ABIContract
├── AddressSpaceContract
├── MemoryCapabilityMap
├── ExecutionModel
├── SynchronizationModel
├── DeviceCapabilityGraph
├── OS / Firmware Service Contract
├── Object / Executable Format Contract
└── Verification Evidence / Provenance
```

它应与现有 Target / Device Contract 统一，而不是形成第二套相互竞争的硬件本体。

## 69.1 NativeInstructionContract：机器的“母语”

用户所说的机器 “mother language” 在正式规范中不应理解为 C/C++/Rust 等高级语言，而应理解为机器原生执行契约，例如：

```text
ISA
instruction extensions
register file
endianness
pointer/address width
calling convention
stack convention
object layout constraints
atomic instruction support
vector/SIMD model
exception/interrupt entry model（若该层可见）
```

对人类 UI，可以显示：

```text
Machine native language:
    x86-64 + AVX2 + AVX-512F
```

但规范内部应使用类似：

```text
NativeInstructionContract
```

而不是把 “mother language” 作为正式类型名。

---

# 70. Memory Capability Map：地址不是权限，值也不是地址

DualJ 长期必须坚持：

```text
Binding
    !=
ValueInstance
    !=
StorageObject
    !=
Address
```

地址只是某个具体 execution target 上 storage 的一种表示，不是程序语义中 ValueInstance 的本体。

因此“程序启动后看看哪里能当 memory address 写变量”不能实现为：

```text
从地址 0 开始试写
哪里不崩就认为可用
```

这种行为在现代虚拟内存、MMIO、共享映射、权限页、设备内存和裸机环境下既不安全也不可靠。

正确方向是建立：

```text
MemoryCapabilityMap
```

每一个可用 storage/address-space region 由权威平台接口、OS、firmware、runtime 或 target contract 授权，并附带 capability。

长期可描述：

```text
AddressSpace / MemoryRegion
    readable_by
    writable_by
    executable
    host_visible
    device_visible
    coherent_with
    atomic_capabilities
    alignment
    page/granularity
    capacity
    latency_class
    bandwidth_class
    numa_locality
    persistence
    transfer_cost
    protection/authority
```

普通 `.duj`：

```duj
x: Float64 = 1.0
```

只定义：

```text
x 的 application-semantic value / binding
```

它不应该默认定义：

```text
x 必须在 stack
x 必须在 heap
x 必须在 GPU VRAM
x 必须在地址 0x...
```

这些主要属于 execution layer。

因此长期结构应为：

```text
.duj
    定义值和程序含义
        ↓
semantic facts
        ↓
AUTO / .policy
    请求 storage / placement / layout
        ↓
MachineEnvironmentContract
    给出实际合法 memory capabilities
        ↓
Verifier
    证明/guard/fallback
        ↓
physical placement
```

普通 safe DualJ 程序不能因为“知道一个数字形式的地址”就自动获得读写权。

极低层 raw-address / MMIO / bare-metal 能力必须通过明确的 capability / unsafe authority 暴露，并可审计。

---

# 71. Bootstrap Discovery 与 Full Runtime Discovery 必须分层

为了避免 bootstrap root 失控膨胀，机器发现应分成至少两个阶段。

## 71.1 Bootstrap Discovery

目标：只回答“怎样把 DualJ 生出来”。

最小信息类似：

```text
native ISA / execution mode
basic ABI
pointer/address width
minimal writable memory authority
minimal executable memory or loader authority
minimal syscall / firmware service boundary
bootstrap representation support
```

它必须尽可能小、简单、可审计。

## 71.2 Full Runtime Discovery

由已经站起来的 DualJ runtime/toolchain 进一步构建完整：

```text
MachineEnvironment
```

包括：

```text
CPU topology
cache hierarchy
SIMD/vector capabilities
NUMA
memory domains
GPU / accelerator capabilities
atomics
precision support
synchronization
filesystem/process/network/timer services（按平台权限）
device topology
transfer paths
```

不要为了让 bootstrap seed “万能”而把完整 runtime hardware discovery 全塞进汇编 seed。

---

# 72. Policy 必须真正“计算执行策略”，而不是另一个配置文件

DualJ 的 `.policy` 长期不应退化为：

```text
threads = 16
gpu = true
```

这些可以是某些简单 policy 的 surface，但不是能力上限。

冻结方向仍然是：

```text
Policy can be computationally powerful,
but semantically subordinate.
```

长期抽象：

```text
policy(
    machine_capabilities,
    program_semantic_facts,
    legal_transformations,
    cost/profiling evidence
)
    ↓
candidate execution plan
```

Policy 可以根据机器 capability **计算**：

- device selection；
- memory-space selection；
- placement；
- layout；
- tiling；
- SIMD width/strategy；
- thread topology；
- NUMA placement；
- GPU launch geometry；
- buffer reuse；
- transfer schedule；
- specialization；
- prefetch/cache strategy；
- target-specific implementation selection；
- autotuning / bounded search；
- fallback hierarchy。

但它仍然不能：

- 改 `.duj` 的输入输出语义；
- 修改 Copy/Move/Borrow/Consume；
- 扩大 numeric envelope；
- 伪造 noalias；
- 使合法 `.duj` 因优化失败而变成 UB；
- 把 unknown machine capability 当作已证明 capability。

合法流程：

```text
.duj semantic facts
        +
MachineEnvironmentContract
        +
.policy computation
        ↓
Candidate Execution Plan
        ↓
Verifier
   ┌────┴────┐
   │         │
 legal    illegal/unproved
   │         │
   ▼         ▼
execute   safe fallback / policy rejection
```

这应成为 `.duj / .policy` 分离最强的真实证明之一。

---

# 73. Policy 应能够优化 DualJ 自己

终极 self-host 之后，DualJ 自身必须成为 `.duj + .policy` 的主要压力测试。

例如：

```text
compiler.duj
compiler.policy
```

`compiler.duj` 拥有：

```text
lexing
parsing
AST/HIR
name resolution
type checking
ownership/lifetime checking
IR construction
optimization legality
code generation semantics
policy verification semantics
```

`compiler.policy` 可以控制：

```text
SIMD lexer scanning
AST arena layout
parallel module compilation
incremental cache placement
NUMA strategy
work stealing
IR traversal scheduling
buffer reuse
backend specialization
```

但 `compiler.policy` 永远不能为了“更快”修改 DualJ 的语言规则。

同理未来：

```text
editor.duj
editor.policy
```

Policy 可以优化 rope/chunk layout、indexing、background parsing、render scheduling、search SIMD、cache placement，但不能改变 editor 的 application behavior。

最终理想状态甚至包括：

> **DualJ 使用 policy 优化自己 bootstrap、编译自己、编辑自己和构建下一代 DualJ 的过程。**

---

# 74. Capability-Based Unknown Hardware：问“会什么”，而不是“叫什么”

长期 policy 与 compiler 不应依赖封闭品牌枚举。

理想 policy 逻辑应围绕 capability：

```text
if target satisfies:
    FP64
    atomic64
    local memory >= X
    required synchronization
    required vector/parallel model
then
    candidate strategy A
else
    candidate strategy B
```

因此未来一个今天不存在的 GPU、CPU、FPGA-like accelerator 或用户自定义 virtual processor，只要实现统一 capability/interface contract 并通过一致性验证，就可以成为一等 target。

这一点与现有长期方向严格一致：

```text
user-defined simulated CPU/GPU/custom device
        ↓
capability contract
        ↓
compiler / runtime / policy
        ↓
lowering / schedule / execution / trace / verification
```

不得以设备名称/品牌作为合法性 proof。

---

# 75. Adaptive Compiled Program：编译完成后仍可合法适配机器

DualJ 长期可以支持一种自适应 executable/package，而不是只存在“完全固定 AOT”与“全部 JIT”两个极端。

可能的 package：

```text
program.dujpkg
│
├── semantic manifest
├── compatibility / capability requirements
├── portable executable IR or bootstrap representation
├── verified policy representation
├── generic native variants
├── optional target-specific variants
└── cached local specialization
```

程序启动时：

```text
minimal loader
    ↓
read MachineEnvironmentContract
    ↓
select compatible verified native variant
    or
perform permitted specialization
    ↓
verify resulting plan remains inside .duj semantics
    ↓
cache local specialization if allowed
    ↓
execute
```

这里的关键不是“自修改代码很酷”，而是：

> **已经编译的 DualJ 程序仍可以基于机器 capability 选择或生成不同 execution realization，只要所有 realization 都被证明保持同一 `.duj` application semantics。**

不能允许运行时 machine discovery 成为绕过 semantic verification 的后门。

---

# 76. LLVM/MLIR 的长期定位：强 backend，而非出生前提

当前及中期应继续充分利用 MLIR/LLVM。

它们在优化、target coverage、codegen 和工程成熟度上非常有价值。

但终极 Minimal-Trust Bootstrap 不应把以下命题设为永恒前提：

```text
No LLVM installation
    =>
DualJ cannot exist.
```

长期可以形成：

```text
                     compiler.duj
                          │
             ┌────────────┴────────────┐
             ▼                         ▼
     Production Backend        Bootstrap Backend
             │                         │
         MLIR / LLVM          tiny correct native path
             │                         │
       high optimization         bootstrap correctness
```

Bootstrap backend 的目标不是第一天达到 LLVM 优化质量，而是：

```text
correct
small
transparent
auditable
deterministic enough to verify
capable of building the next compiler stage
```

之后完整 Stage-1/Stage-2 可以重新启用更强 backend。

因此长期原则：

> **LLVM/MLIR may be a powerful DualJ backend; they should not have to remain the metaphysical prerequisite for DualJ to be born.**

---

# 77. Minimal Trust Bootstrap：真正需要信任的非 DualJ 部分应持续缩小

终极 bootstrap 的价值不是“汇编越多越底层”。

目标恰恰相反：

> **尽量减少必须信任的非 DualJ 代码。**

理想形态可能是：

```text
bootstrap_x86_64.S
bootstrap_aarch64.S
bootstrap_riscv64.S
```

每个都只是 target-specific leaf/root，规模尽可能小、接口明确、可人工审计。

它们不应重新实现完整：

```text
parser
type checker
ownership system
policy verifier
optimizer
stdlib
editor
```

而只是提供足够能力让更高级的 portable bootstrap / DualJ Stage-1 出生。

长期要警惕：

```text
“为了摆脱 C++，把整个 C++ compiler 手翻成几十万行汇编”
```

这不是 Minimal Trust Bootstrap，而是把维护成本放大。

---

# 78. Safe Machine Introspection 与 Bare-Metal Authority 边界

DualJ 可以最终运行在 OS-hosted、runtime-hosted、simulated 和 bare-metal 环境，但必须严格区分 authority。

## 普通 safe environment

机器能力来自：

```text
OS/runtime/driver/target contract
```

程序只能使用被授予的 memory/device capability。

## Bare metal / privileged runtime

可以看到更多：

```text
physical memory map
firmware tables
MMIO regions
interrupt model
device registers
```

但这些也必须通过明确 authority 进入语言/runtime，而不是把任意整数当合法地址。

极低层 unsafe 的含义仍然是：

> **证明责任被显式转移，而不是语义规则被关闭。**

所有 privileged/raw-address assumptions 必须可审计、可 explain、可定位来源。

---

# 79. Machine Discovery / Policy / Storage 的三层权威边界

长期必须避免出现三个常见错误。

## 错误 A：机器检测决定 application semantics

禁止：

```text
if machine has GPU
    改变计算问题本身
```

机器只能改变合法 execution realization。

## 错误 B：Policy 直接声明任意地址合法

禁止：

```text
policy says 0x1234 writable
=> compiler believes it
```

Memory authority 必须来自 Machine/Platform Contract 或显式 unsafe proof obligation。

## 错误 C：Storage identity 被当成 Value identity

禁止：

```text
same address => same ValueInstance
fresh address => semantically independent value
```

仍然坚持：

```text
ValueInstanceId
    !=
StorageObjectId
    !=
Address representation
```

这条对未来 CPU↔GPU transfer、NUMA migration、persistent mapping、remote/device memory 都非常关键。

---

# 80. Ultimate Machine-Adaptive Acceptance Gates

在未来宣布“DualJ 已实现真正 machine-adaptive / minimal-trust bootstrap”之前，至少需要真实证明：

```text
1. clean supported machine 上不预装 C++ compiler，也能启动 DualJ；
2. bootstrap root 的 machine-specific 非 DualJ 部分规模明确、可审计；
3. Stage-1 → Stage-2 self-host chain 成立；
4. AUTO 无 policy 仍正确、安全、可运行；
5. .policy 能读取/使用受限的 machine capability 信息并真正产生不同执行计划；
6. policy failure 不改变 .duj 合法性，能安全 fallback/reject；
7. 同一 .duj 在至少两类显著不同机器能力上保持相同 application semantics；
8. MemoryCapabilityMap 不允许 blind probing / arbitrary-address authority；
9. capability-based device selection 不依赖品牌字符串作为 correctness condition；
10. 一个 compiled/package program 能根据 machine contract 合法选择不同 native realization；
11. explain 工具能给出 machine facts → policy decision → verifier decision → execution plan 的因果链；
12. custom/simulated target 可以通过统一 capability contract 被系统识别；
13. internal ValueInstance / Storage / Address 三层身份没有被混合；
14. LLVM/MLIR 可以继续作为 production backend，但不是唯一 bootstrap 生存条件；
15. compiler 自己能够作为 .duj + .policy self-application workload；
16. 整个过程中 .duj 始终是唯一 application semantic authority。
```

只有通过这些 gate，才有资格使用类似：

> **DualJ can install, understand its machine, grow its own toolchain, and legally adapt execution to that machine without surrendering program semantics.**

这样的产品表述。

---

# 81. 与当前路线的关系：这是终极约束，不是当前抢跑许可

本节新增目标必须反过来约束当前架构，但不能打乱当前严谨研发节奏。

当前仍应坚持：

```text
research semantics first
        ↓
pure semantic/reference model
        ↓
adversarial tests
        ↓
IR/dataflow integration
        ↓
real .duj source path
        ↓
REFERENCE / AUTO
        ↓
minimal real Policy
        ↓
self-host
        ↓
DualJ-native toolchain
        ↓
minimal-trust bootstrap
        ↓
full machine-adaptive environment
```

现在的 C++ 实现越类型安全、分层清晰、语义 authority 明确，未来越容易被 DualJ 自己逐层替换。

现在不应为了终极目标：

- 把 C++ 全部手写成 assembly；
- 提前实现 bare-metal runtime；
- 跳过 source/frontend；
- 让 policy 获得 application semantics；
- 把 target capability 直接塞进普通 `.duj` 科学代码；
- 把任意地址暴露成普通 safe value；
- 为未来未知机器制造未经验证的万能 abstraction。

真正的长期要求是：

> **今天的架构不要把 DualJ 永久锁死在 C++、LLVM、某个 vendor、某个地址模型或某一种机器执行方式上。**

---

# 82. 更新后的终极一句话

DualJ 的终极目标现在可以表述为：

> **`.duj` 只定义程序是什么；`.policy` 在经过验证的机器能力上计算程序应如何执行；DualJ 自己能够从极小、可审计的机器根启动完整工具链，理解当前机器的原生执行、地址空间、内存与设备能力，并在不背叛 `.duj` 语义的前提下为这台机器形成最合适的执行世界。**

英文内部定位：

> **Write semantics once. Let policy adapt execution to the machine. Let DualJ grow itself from a minimal trusted root.**

这不是当前版本的短期功能承诺，而是 DualJ 的长期架构北极星。
