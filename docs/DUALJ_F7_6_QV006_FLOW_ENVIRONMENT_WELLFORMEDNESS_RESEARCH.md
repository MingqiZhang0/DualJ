# DualJ F7-6R1：QV-006 flow environment well-formedness elimination research

日期：2026-08-27

## 1. Executive conclusion

**PROVEN**：当前生产 `FlowStateArena` 中，已发布的 `FlowStateId` 在该 arena
生命周期内永久指向同一份 immutable state content；ID dense、append-only、不会
rollback、clear、recycle 或复用。`SourceFlowEnvironment` 本身是可改写 handle，
但每次 `set` / `project` 只把 handle 改指向新 state，旧 state 的内容不变。

**PROVEN**：source-level predicate 不是单纯的 `f(environment content)`。精确输入为：

```text
WellFormed_source =
    f(materialized SourceFlowEnvironment content,
      authoritative TypeSemantics mapping or intrinsic-only mode)
```

生产 `FunctionAnalyzer` 的 arena 在 nominal formation 完成后创建，整个分析只使用
同一个已经冻结的 `SourceProgramTypeContext`。在这个受约束的生命周期内，
`(ArenaIdentity, StateID)` 隐含捕获了固定的 type authority，因而答案稳定。一般公共
API 则不满足这个简化：同一 environment 可用不同 type context 查询，而同一 context
的 `TypeUniverseId` 在 one-shot formation 前后不变；因此仅 raw `StateID`、甚至
`(arena, StateID, TypeUniverseId)` 都不是一般情形下的完整 key。

**MEASURED**：病理科学负载主要在反复检查相同 state。当前批次中：

- Full-KG：270 calls，267 repeats，98.89% hit，重复重算 12.586 ms；
- fdtd：2336 calls，2333 repeats，99.87% hit，重复重算 2.271 s；
- branchloop800：3200 calls，1600 repeats，50.00% hit，重复重算 621.1 ms；
- kg26x8：4858 calls，4853 repeats，99.90% hit，单次重复重算 5.718 s；
- 全部 shadow comparisons 的 mismatch 为 0。

**结论：GO TO F7-6R2**，但推荐的 R2 不是把 research map 直接变成 production
memo。推荐 **C：arena-bound validated-at-construction tri-state**：将 frozen type
authority 绑定到 production arena；在新/变更 fact 发布时作 O(1) 局部校验，利用
schema 结构证明唯一性和排序，随 immutable state 传播 derived validated bit；
`VERIFY` 仍可从 canonical environment 全量重算。公共/standalone/malformed state
保留 `unknown`，走 authoritative recomputation。这样同时消除 fdtd 的重复检查和
branchloop 中大量 unique 大 state 的 O(B²) uniqueness scan。

## 2. Git truth

**PROVEN**：开始编辑前 Git truth 为：

```text
branch  = feat/dualj-0.0.3
HEAD    = b9efe03177377407131ab4253905c10799446dff
HEAD^   = 25c6ed9391d6bb425df4ad80ad4a02a5b34961e7
subject = F7-6R0: reprioritize remaining frontend hotspots
```

tracked diff 与 cached diff 均为空。最终只计划一个 research/instrumentation/tests/doc
commit，不 push。

## 3. Frozen F7-6R0 basis

**PROVEN**：F7-4 validated artifact promotion / authoritative replay 架构保持冻结；
F7-5R2 维持 NO-GO；本 Gate 未重开二者。F7-6R0 的 frozen basis 是 Full-KG
DEFAULT/AUTO 约 315–349 ms、QV-006 约 16.5 ms，fdtd QV-006 约 3.52 s，
branchloop QV-006 斜率约 2.58、`R²≈0.999`。本报告的 current batch 重新测量用于
R1 economics，不改写 R0 历史事实。

## 4. Safety/WIP

**PROVEN**：编辑前创建了：

```text
/home/mingqi-zhang/dev/tmp/dualj-f7-6r1-20260827-144249/
```

目录保存 `HEAD`、`HEAD^`、branch、完整/short status、tracked/cached diff、stat、
numstat、recent log、worktree list，以及 NUL-safe untracked list。开始时共有 96 个
untracked paths；每个 path 有 SHA-256，另有完整 tar archive，archive SHA-256 为：

```text
513a27f4117d8278526e0caa51d1c586bfbdf731432116e02686fca09f42b586
```

**PROVEN**：没有修改、stage 或删除 protected WIP；本 Gate 新建的 research tool 和
本报告不属于开始时的 protected set。

## 5. Exact QV-006 call graph

### 5.1 生产路径

**PROVEN**：当前 source production exact path 是：

```text
analyzeStatement / analyzeBlock
  ├─ if: analyzeIf
  │    └─ then.normal + else.normal
  │         -> joinSourceNormalFlowsImpl
  ├─ match/handler alternatives
  │    └─ accumulated.normal + branch.normal
  │         -> joinSourceNormalFlowsImpl
  └─ loop fixed point
       ├─ probe iteration (record_=false)
       │    ├─ analyze condition/body
       │    ├─ continue/fallthrough -> backedge merge
       │    │    -> joinSourceNormalFlowsImpl
       │    └─ entry + back
       │         -> joinSourceFlowEnvironmentsImpl
       │              -> classify/equality and next probe
       └─ stable pass (record restored)
            ├─ re-analyze condition/body
            ├─ backedge merge -> joinSourceNormalFlowsImpl
            └─ exit + breaks -> joinSourceNormalFlowsImpl

joinSourceNormalFlowsImpl
  -> joinSourceFlowEnvironmentsImpl(lhs.environment, rhs.environment,
                                    typeContext)
       ├─ isSourceFlowEnvironmentWellFormedImpl(lhs, typeContext)  // check 1
       ├─ isSourceFlowEnvironmentWellFormedImpl(rhs, typeContext)  // check 2
       └─ same arena: lhs.structurallyJoin(rhs)
                       -> FlowStateArena::join(lhs, rhs)
```

同 arena 的生产 join **不调用** `joinDataflowEnvironments`，所以没有 production
output well-formedness check。cross-arena public path 在完成上述 source checks 后会回退
到 generic `joinDataflowEnvironments`，该 generic helper 自己还检查 lhs、rhs 和 output；
它不是正常 per-function production path。

### 5.2 所有 predicate entry

| Call site | Purpose | Inputs | Before/after join | Frequency |
|---|---|---|---|---:|
| `joinSourceFlowEnvironmentsImpl` lhs | fail-closed join precondition | lhs materialized facts + type authority | before join | 每个 join 1 次 |
| `joinSourceFlowEnvironmentsImpl` rhs | fail-closed join precondition；仅 lhs 为 true 时执行 | rhs materialized facts + same authority | before join | 每个 well-formed production join 1 次 |
| `isSourceFlowEnvironmentWellFormed` | public/test direct query | environment + explicit context | standalone | 按调用 |
| `isSourceFlowEnvironmentWellFormedIntrinsicOnly` | public/test direct query | environment + intrinsic mode | standalone | 按调用 |
| generic `joinDataflowEnvironments` | generic core input/output defense | core vectors | lhs/rhs before、result after | source cross-arena fallback 或 generic clients |

**直接回答**：每个正常 join 的两次 QV-006 是 **left environment 与 right environment
两个输入 preconditions**，不是 input/output，也不是 join 前后各一次。条件使用 `||`
短路，因此 malformed lhs 时 rhs 不会被检查。

### 5.3 Core predicate 的完整 call-site census

**PROVEN**：除 source wrapper 的一次 core 投影检查外，当前 repository 内所有生产
`isDataflowEnvironmentWellFormed` 调用如下；它们属于 generic semantics/MLIR 客户端，
不是同-arena `SourceControlFlowAnalysis` 每个 join 的额外 hidden calls。

| Caller | Checks | Purpose |
|---|---|---|
| `recomputeSourceFlowEnvironmentWellFormed` | materialized core input | source predicate 第一层 |
| `dataflowEnvironmentsHaveSameDomain` | lhs、rhs | domain comparison preconditions |
| `dataflowEnvironmentSubsumes` | general、specific | lattice order preconditions |
| `joinDataflowEnvironments` | lhs、rhs、result | generic join inputs/output |
| `guaranteedDataflowFixedPointIterationBudget` | environment | budget domain validity |
| `runDataflowFixedPoint` | entry | generic fixed-point entry validity；迭代中还经 same-domain/accumulate 间接检查 |
| `transferDataflowAssignment` | before、after | generic assignment input/output |
| `liftStraightLineEnvironmentToDataflow` | result | bridge construction output |
| `EnvironmentLattice::joinEnvironment` | incoming | MLIR lattice fail-closed input |

`classifyDataflowEnvironmentChange`、`dataflowEnvironmentsEquivalent`、
`accumulateDataflowEnvironment` 通过 same-domain/subsumes/join 间接触发上述检查。
unit tests 另有 direct predicate assertions；它们不是 production call graph。

## 6. Definition of B

**PROVEN**：

```text
B(E) = E.size()
     = active Domain 中 materialize 的 SourceBindingFlowFact 数
     = 当前 reachable program point 的 active BindingId 数
```

它不是 arena state count、schema size、全部 lexical declaration count，也不是一个
binding 内各 fact axes 的数量。当前 quadratic term 来自 core predicate 对每个
`i<j` 比较 `BindingId`，工作量是 `B(B-1)/2`，文中的 `B²` counter 是便于比较的
代理量。

- 增加 B：parameter introduction、declaration、implicit first assignment、branch/
  handler binder、loop binder 首次把 schema slot 激活；
- 不增加 B：assignment、move、ownership/capability/type refinement 等对已有 binding
  的 fact replacement；
- B 可以减少：离开 nested scope 后 `project` 丢弃 child/local/binder IDs；
- uninitialized、maybe-initialized、moved/consumed binding 仍计入 B；
- unreachable 没有 environment，以 `NoNormalFlow` 表示，因此不贡献 B；
- nested-scope binding 在其 scope 活跃时计入，离开时由 projection 删除；
- 排序有语义不变量：source predicate 要求严格递增 `BindingId`；schema 把 slot
  canonicalize 为该顺序；state interning **不** canonicalize content equality。

## 7. Predicate definition

令 `E=(f_0,...,f_{B-1})`，`sem_T(t)` 表示 context-first、intrinsic-fallback 的
authoritative type-semantics query。则：

```text
WellFormed_source(E, T) =
  (∀i. CoreFactWF(f_i.core))
∧ (∀i<j. f_i.binding != f_j.binding)
∧ (∀i∈[1,B). f_{i-1}.binding < f_i.binding)
∧ (∀i. (f_i.init == I) ↔ (f_i.absentCauses.bits == 0))
∧ (∀i. sem_T(f_i.type) exists)
∧ (∀i. sem_T(f_i.type).requiresCleanup
          ↔ f_i.ownership != NotApplicable)
∧ (∀i. f_i.capabilityValidity == ExpiredConsumedRoot
          → f_i.lifetimeRoot.kind == Exact)
```

其中 `CoreFactWF(f)` 的全部条件是：

1. 若 `declaredDomain` 存在，则 `type == Rational`，并且
   `ClassificationTypestate{init, exactClassPossibilities}` 合法：mask 枚举值在范围内；
   `Uninitialized` 当且仅当 active mask 为 `None`，其余 init 必须有非 `None` mask；
2. 若 `declaredDomain` 不存在，则 `exactClassPossibilities == None`；
3. `init == Uninitialized` 时 `identity == None`；
4. `init ∈ {Initialized, MaybeInitialized}` 时 identity 不能是 `None`；
5. identity 为 `Exact` 时必须实际包含 `ValueInstanceId`；`Choice`、`Unknown` 合法。

**PROVEN**：predicate 不验证 lexical declaration membership、source declaration table、
`ValueInstanceId` registry membership、source span/witness presence、binding 名称、source
scope compatibility 或 diagnostic sink。它验证的是已编码 flow facts 自洽性、ID 唯一/
顺序、absence/init、type semantics/ownership、capability lifetime-root coherence。

## 8. Complete semantic input census

| Read dependency | 分类 | 稳定性与结论 |
|---|---|---|
| `BindingId`, `SemanticType`, `InitState`, `IdentityState` | A | state content；发布后 immutable |
| `declaredDomain`, `exactClassPossibilities` | A | state content；发布后 immutable |
| `absentCauses`, `ownership`, `capabilityValidity`, `lifetimeRoot` | A | state content；发布后 immutable |
| materialized binding order/size | A + B | state root/domain/schema materialize 的 canonical content；arena metadata append-only |
| `SourceProgramTypeContext::typeSemantics` / `TypeUniverse` | D | nominal semantics authority；formation 后稳定，formation 前后可变化 |
| `intrinsicTypeSemantics` fallback 或 intrinsic-only mode | D | immutable process code/table |
| lexical/source authority | C | 不读取 |
| function-local context | E | 除所选 type authority 外不读取 |
| analysis phase/mode | F | 不直接读取；phase 仅决定 type authority 是否已冻结 |
| diagnostics/counters/prior queries | G | authoritative predicate 不读取 |
| 未解析读取 | H | 无 |

**PROVEN**：`WellFormed_core=f(core environment content)`；
`WellFormed_source=f(source environment content, complete TypeSemantics mapping/mode)`。
`TypeUniverseId` 是 identity domain，不是 mutation epoch。生产 arena 生命周期通过 pipeline
顺序固定 mapping；一般 API 若要 memo，必须显式捕获 frozen mapping/epoch，不能只把
context pointer 或 ID 当作内容版本。

## 9. FlowStateArena identity semantics

| 问题 | 结论 |
|---|---|
| state 发布后 immutable？ | **PROVEN YES**；page/root/domain/state 均 append-only |
| ID 在 arena 生命周期内稳定？ | **PROVEN YES** |
| ID 会复用、rollback、clear、recycle？ | **PROVEN NO** |
| 同一 arena 内两个不同 state 得到同一 ID？ | **PROVEN NO** |
| content equality → same ID？ | **PROVEN NO**；arena 不是 general content interner |
| same ID → 相同 bit/semantic content？ | **PROVEN YES** |
| state 跨 functions/analyses 共享？ | **PROVEN NO**；每个 `FunctionAnalyzer` 有自己的 arena |
| raw ID 跨 arenas 唯一？ | **PROVEN NO** |

`addPage`、`addRoot`、`addDomain`、`addState` 只追加 vector，ID 即插入 index。`set`
no-op、`project` no-op、join 返回已有 lhs/rhs 时可能保留 ID，但相同新 content 没有统一
intern lookup。故本文使用“immutable arena state”，不再误称“content-interned state”。

## 10. Environment immutability

**PROVEN**：`SourceFlowEnvironment` 是可变 handle，不是 immutable C++ object。
`set` 与 `project` 会就地更新其 `state_` 字段；但是它们通过 arena 创建新 page/root/
domain/state 后替换 ID，从不改写旧 state 背后的内容。copy/clone handle 继续持有旧 ID，
其观察不变。

`primaryStatic_` 是 arena side metadata：某 schema slot 首次发布为 active state 前写入，
此后只读；旧 inactive states 不 materialize 该 slot。审计未找到 publish 后修改 state
content 的路径。

## 11. State construction census

| Constructor/update path | Produces new StateID? | Can publish malformed state now? |
|---|---:|---|
| empty/start | 初始 ID 0 | empty 本身 well-formed |
| parameters | 每次有效 `set` 是 | transformation 可形成合法 state，但发布点不验证 |
| declaration / implicit first assignment | 是 | 同上 |
| assignment / exact-class refinement | changed 时是 | 同上 |
| copy / move source+destination | 每个 changed step 是 | helper 预期保持 invariant，但发布点不验证 |
| ownership / disposition / capability update | changed 时是 | 同上 |
| branch/handler binder | 是 | 同上 |
| branch result / merge join | differing facts 时是；可能返回 lhs/rhs | malformed inputs 被 join precondition 拒绝 |
| loop probe/head/backedge | 由 `set`、`project`、join 形成 | 与相应 primitive 相同 |
| `project` scope exit | active domain 变化时是 | 保留输入 facts；输入 malformed 则仍可能 malformed |
| copy/clone/snapshot | 否，复用 ID | 精确保留原状态 |
| arena `addState` | 是 | private append primitive 自身不验证 content |
| public standalone vector constructor | 是，拥有 private arena | **YES**；supported API 可发布 malformed fact |
| error/unreachable | 无 state；`NoNormalFlow` / diagnostics | 不适用 |

**PROVEN**：现状尚未“well-formed by construction”。测试使用 supported standalone
constructor 创建 `Initialized + IdentityState::none()`，authoritative 返回 false；不需要
破坏 private arena internals。

## 12. Why QV-006 exists

**PROVEN**：历史和当前调用语义均表明 QV-006 是 compiler-internal defensive invariant，
不是合法用户程序的独立 semantic diagnostic。它在 CFG dataflow 和 source flow 引入时
作为 fail-closed precondition，防止 malformed internal fact 进入 join/transfer。

用户的 uninitialized、possible-move 等错误是合法可表达的 flow facts，随后由专门的
source diagnostics 处理；它们通常仍满足 `WellFormed(E)`。因此“invalid program”不等于
“malformed environment”。

## 13. Diagnostic semantics

**PROVEN**：predicate 本身只返回 bool，不 emit diagnostic、不选 span、不写 message。

- public direct query：返回 false；
- `joinSourceFlowEnvironmentsImpl`：返回 `std::nullopt`；
- `joinSourceNormalFlowsImpl`：将失败映射为 `NoNormalFlow`，不立即诊断；
- loop 若因此不能满足 fixed-point invariant，后续可能在 loop span 产生
  `FixedPointInvariantFailure`，message 为
  `finite source loop state did not converge monotonically`；
- branch merge 的 well-formed failure 本身没有专属 user diagnostic；projection/type
  等后继路径仍可能产生各自诊断。

未来 acceleration 必须保持 lhs-first 短路、false/nullopt 路径、诊断发生位置与顺序。
derived cached false 不能绕过同一 fail-closed 行为。

## 14. Purity proof

**PROVEN（给定完整输入）**：recompute 函数只做 deterministic value reads 和纯比较；
不读取/写入 diagnostic sink，不依赖调用顺序、previous queries、mutable counters、source
traversal order 或 analysis mode。因此：

```text
same materialized environment content
and same authoritative TypeSemantics mapping/mode
  -> same WellFormed result
```

**DISPROVEN（environment-only 的一般陈述）**：nominal `SemanticType` 是否有
`TypeSemantics`、是否 `requiresCleanup` 来自 `SourceProgramTypeContext`。同一 context 在
one-shot `formNominalTypes` 前后 mapping 可变，identity 不变。只有 production flow 的
“formation 先完成、arena 后创建、context 以后不再变”顺序把该外部坐标冻结。

## 15. State-ID memoization hypothesis

**PROVEN**：以下受约束候选是 exact：

```text
CacheKey   = (FlowStateArena lifetime, FlowStateId)
CacheValue = derived WellFormed bool
Precondition:
  arena is permanently bound to one already-frozen TypeSemantics authority
```

arena-local storage使 arena identity/lifetime 隐含在 owner 中。不得使用 process-global
cache，也不得在 arenas 间仅用 raw ID。

**NO-GO（一般 public API）**：没有 frozen-authority precondition 的 state-ID memo。若
要覆盖该 API，key 还必须包含 complete type-semantics revision/mode；当前没有公开 revision
coordinate，故继续 authoritative recompute 更安全。

## 16. Construction-invariant hypothesis

**PROVEN**：当前实现还没有 construction proof；public constructor 和 unchecked private
publish primitive 是反例。**HYPOTHESIS**：production arena 可通过以下 proof obligations
建立更强 invariant：

| Operation | Input precondition | Transformation | Output proof obligation |
|---|---|---|---|
| empty | frozen authority | no facts | vacuous WF |
| insert binding | prior validated state；schema slot inactive | activate one canonical slot | validate complete new fact；schema proves no duplicate/order |
| update fact | prior validated state；same binding/static slot | replace one fact | validate complete changed fact；unchanged facts inherit |
| move | validated source state | sequential source/dest updates | each derived fact validated；intermediate state also valid |
| merge/join | both inputs validated；same domain/authority | per-slot fact join | validate each changed result；unchanged page inherits |
| branch | validated branch outputs | projection + join | reduce to project/join proofs |
| loop backedge/head | validated entry/backedge | projection + join/classify | reduce to primitives；fixed-point algorithm unchanged |
| project | validated input | remove active slots only | subset preserves all per-fact properties/order/uniqueness |
| intern/addState | all referenced content validated | append immutable metadata | publish validated bit only after proof succeeds |
| copy/snapshot | any state | retain same ID | preserve exact tri-state |
| unreachable/error | no environment | `NoNormalFlow` | no state invariant needed |
| standalone/unbound state | none | supported arbitrary facts | publish `unknown`，full recompute on query |

只要任一 production constructor 绕过 validated publish，full elimination 不成立，必须回退
authoritative check。R2 应以这种 fail-closed tri-state 设计作为验收条件。

## 17. Candidate comparison

| Candidate | Proof burden | Runtime | Memory | malformed/diagnostics | Maintenance/future fields |
|---|---|---|---|---|---|
| A arena-local memo after first full check | medium；需 frozen authority | repeated state O(1)，unique 仍 O(B²) | dense byte 或 sparse map | cached false 可保持；首查仍发现 | predicate 新字段自动进入首查，较安全 |
| B pure well-formed by construction | highest；每条 constructor closure | 理想 O(1) query | bit/state | 必须保留 unsupported/standalone fallback | 新字段必须加入所有 preservation proofs |
| C validated-at-construction tri-state | high but bounded；结构+局部 fact proof | production update O(1)/changed fact，query O(1) | 1 byte/state 或 2 bits/state | `unknown` 全量重算；false/diagnostic路径保持 | central fact validator + canonical VERIFY 最稳健 |
| research `map<authority, vector<Entry>>` | differential only | 非生产，含 clocks/map | 大 Entry，仅测量 | authoritative 始终控制返回 | 不可直接推广 |

**INFERENCE**：C 是最强综合候选。A 对 fdtd 很好，但 branchloop 每个 state 只跨角色
复用一次，剩余 unique checks 仍保持相同指数；C 利用 schema 已经结构化保证 order/
uniqueness，能去掉 unique state 的 quadratic scan。

## 18. Unique/repeated state counts

时间为 Release build、`n=3` median；kg26x8 为 practical `n=1`。`total B` / `unique B`
分别是所有检查与每个 cache key 首查时的 B 之和。

| Workload | Calls | Unique keys | Repeats | Hit rate | total B / unique B | total B² / unique B² | authoritative / repeated time |
|---|---:|---:|---:|---:|---:|---:|---:|
| Full-KG | 270 | 3 | 267 | 98.89% | 100606 / 751 | 37765770 / 281253 | 12.689 / 12.586 ms |
| heat_zero | 16 | 5 | 11 | 68.75% | 3484 / 2317 | 2011456 / 1340965 | 0.535 / 0.201 ms |
| heat_neumann | 16 | 5 | 11 | 68.75% | 3484 / 2317 | 2011456 / 1340965 | 0.569 / 0.160 ms |
| gray_scott | 24 | 4 | 20 | 83.33% | 23208 / 2324 | 53777636 / 5377770 | 10.405 / 9.230 ms |
| fdtd | 2336 | 3 | 2333 | 99.87% | 5261666 / 2268 | 11922903446 / 5134758 | 2272.219 / 2271.228 ms |
| branchloop100 | 400 | 200 | 200 | 50.00% | 60600 / 30300 | 12181000 / 6090500 | 6.248 / 3.148 ms |
| branchloop200 | 800 | 400 | 400 | 50.00% | 241200 / 120600 | 96722000 / 48361000 | 36.526 / 18.667 ms |
| branchloop400 | 1600 | 800 | 800 | 50.00% | 962400 / 481200 | 770884000 / 385442000 | 198.084 / 101.154 ms |
| branchloop800 | 3200 | 1600 | 1600 | 50.00% | 3844800 / 1922400 | 6155528000 / 3077764000 | 1243.340 / 621.092 ms |
| aggregate-800 | 0 | 0 | 0 | n/a | 0 / 0 | 0 / 0 | 0 / 0 |
| kg26x8 (`n=1`) | 4858 | 5 | 4853 | 99.90% | 12311610 / 10141 | 31214108818 / 25704905 | 5722.302 / 5717.657 ms |

**MEASURED**：Full-KG/fdtd/kg26x8 是极少数大型 state 的高频重检；branchloop 是许多
unique 大型 state，每个恰好被检查两次。

checks-per-key histogram（bucket 为最终调用次数）：

| Workload | 1 | 2 | 3–4 | 5–8 | 9–16 | >16 |
|---|---:|---:|---:|---:|---:|---:|
| Full-KG | 0 | 1 | 0 | 0 | 0 | 2 |
| heat_zero / heat_neumann（各自） | 2 | 2 | 0 | 0 | 1 | 0 |
| gray_scott | 0 | 2 | 0 | 0 | 2 | 0 |
| fdtd | 0 | 1 | 0 | 0 | 1 | 1 |
| branchloop100/200/400/800 | 0 | 200/400/800/1600 | 0 | 0 | 0 | 0 |
| kg26x8 | 0 | 1 | 0 | 0 | 0 | 4 |

上述 normal workloads 的 `true_count == calls`、`false_count == 0`；aggregate-800
两者均 0。malformed certificate 的 false 证据单列在 §22。

## 19. Pair recurrence

| Workload | left checks / role repeats | right checks / role repeats | pairs | unique / repeated pairs |
|---|---:|---:|---:|---:|
| Full-KG | 135 / 132 | 135 / 132 | 135 | 3 / 132 |
| fdtd | 1168 / 1165 | 1168 / 1165 | 1168 | 3 / 1165 |
| gray_scott | 12 / 8 | 12 / 8 | 12 | 4 / 8 |
| branchloop800 | 1600 / 0 | 1600 / 0 | 1600 | 1600 / 0 |
| kg26x8 | 2429 / 2424 | 2429 / 2424 | 2429 | 5 / 2424 |

**PROVEN**：branchloop 的 50% state hit 来自同一 state 在不同 join role 各出现一次，
而不是 left 序列或 right 序列内部 recurrence；pair 全部唯一。因此 pair memo 不解决该
病理，也不应改变 predicate 的 per-environment identity。

## 20. Shadow memo architecture

research-only mode 由以下双门控启用：

```text
DUALJ_PERF_DETAIL=1 DUALJ_QV006_RESEARCH=1
```

arena-local table 按 `authority -> dense StateID vector` 保存 tri-state。每次调用顺序为：

1. fresh authoritative full recomputation；
2. lookup shadow；
3. 首查时再做一次独立 full recomputation，以第二次结果 seed shadow；
4. 后续查用已缓存结果与步骤 1 的 fresh authoritative 比较；
5. 返回值永远是 authoritative，不是 cache。

**PROVEN**：normal mode 不创建/访问 shadow；没有 skip production predicate，没有更改
join、arena interning、fixed point 或 diagnostic semantics。

## 21. Differential evidence

**MEASURED**：Full-KG、heat×2、gray_scott、fdtd、branchloop100/200/400/800、
aggregate-800、kg26x8、360-program generated corpus、61 个 `check-dualj-*` targets 和
定向 unit test 中均为：

```text
qv006_shadow_mismatches = 0
```

若不等，oracle 输出 `arena`、`state`、authority、B、call site、cached、authoritative，
随后 `abort()`。目标 0 达成。

## 22. Malformed-state evidence

**PROVEN / MEASURED**：supported `SourceFlowEnvironment(vector<...>)` test API 可安全
构造 malformed state。使用：

```text
init = Initialized
identity = IdentityState::none()
```

连续查询两次：authoritative 第一次 false、第二次 fresh recompute 仍 false；shadow
cached false 与两次 authoritative 一致，mismatch 0。未修改 private arena internals。

**MEASURED**：generated corpus 中 80 个 legal-syntax invalid programs 由普通 flow
diagnostics 拒绝，但其 1120 次 well-formed checks 全部 true。这进一步证明 user-invalid
flow 不等于 malformed internal state。

## 23. Cache lifetime

**PROVEN**：安全上界不长于 arena lifetime；production 中也可更短地绑定到 function
analysis lifetime。安全选择排序：

1. arena/state metadata 内的 tri-state；
2. arena-owned dense side vector；
3. function-local map（仅当 key 含 arena/authority contract）。

拒绝 global/static cache、跨 arena raw ID cache，以及在 type authority 可能变化时存活的
side table。result 以 shared ownership 保持 arena 存活；arena 析构即自然失效。

## 24. Cross-arena identity

**PROVEN / TESTED**：两个独立 standalone arenas 可同时产生相同 raw `StateID`，但一个
state 含 `BindingId{7001}/Int64`，另一个含 `BindingId{7002}/Float64`，内容不同。

```text
ArenaA.StateID(k) == ArenaB.StateID(k)
does NOT imply semantic equality
```

因此 raw `StateID` 单独不是 key。若 cache 嵌入 arena，则 owner 已隐式提供 identity，
无需保存 pointer；若 side table 跨 arena，必须显式包含 arena lifetime identity。

## 25. Memory model

**PROVEN**：每个 arena 的 state IDs 从 0 dense append，hole ratio 为 0；但“被 QV-006
查询的 IDs”可以很 sparse。候选成本：

| Representation | Cost | 评价 |
|---|---:|---|
| bit/state | 1 bit，但只能表达 bool | 缺少 `unknown`，不适合 standalone/fallback |
| packed tri-state | 2 bits/state | 最小，但读改写复杂 |
| `vector<uint8_t>` tri-state | 1 byte/state | 推荐基线，dense/local/simple |
| bit embedded with immutable state metadata | 通常 1 byte/padding 内 | 最佳 locality，需检查 layout |
| `unordered_map<StateID,bool>` | 数十 bytes/entry | IDs dense，不合算 |

实测 states / 一字节 dense capacity 量级：Full-KG 854 states（shadow checked range 1500
bytes，因多 arenas/vector growth），fdtd 4539 states（4537 bytes），branchloop800 6403
states（8194 bytes）。research `Qv006ResearchEntry` 还保存 roles/histogram，实际分别约
30.1 KiB、90.8 KiB、163.9 KiB；这不是 production proposal。

| Workload | states created | 1 byte/state upper model | research checked-range capacity |
|---|---:|---:|---:|
| Full-KG | 854 | 854 B | 1500 B |
| heat_zero / heat_neumann（各自） | 3475 | 3475 B | 2326 B |
| gray_scott | 4649 | 4649 B | 4647 B |
| fdtd | 4539 | 4539 B | 4537 B |
| branchloop100/200/400/800 | 803/1603/3203/6403 | 同数 bytes | 1026/2050/4098/8194 B |
| aggregate-800 | 1605 | 1605 B | 0 B（无 query） |
| kg26x8 | 10271 | 10271 B | 20278 B（多 arena/replay） |

## 26. Full-KG economics

**MEASURED**：current batch `n=3`：

```text
authoritative QV-006 median = 12.689 ms
repeat recomputation median = 12.586 ms
shadow lookup region median = 0.009 ms total
shadow insertion region     = 0.002 ms total
normal trace-off wall       = 270.751 ms median
detail wall                 = 272.165 ms median
shadow wall                 = 274.208 ms median
```

shadow timers 包含 research clocks/counters/map，不当作 production cost。它们只说明
dense lookup 成本远小于重算。**HYPOTHESIS**：simple memo 的 plausible net 约 12.5 ms；
对当前 wall 约 4.6%。这与 frozen R0 的“约 13–15 ms”方向一致，但 current batch 本身
不应声称 15 ms。

## 27. fdtd economics

**MEASURED**：current batch `n=3`：2336 calls、3 unique、2333 repeated，最大
`B=2266`；总 `B²=11,922,903,446`，首查仅 `5,134,758`。authoritative median
2.272219 s，其中 repeated 2.271228 s；shadow lookup raw region 约 0.222 ms total，
insertion约 0.003 ms。

**结论**：simple arena-local memo 会移除当前批次几乎全部 QV-006，plausible net 约
2.27 s。R0 的 3.52 s 是 frozen older batch；不能把当前 hit ratio 机械乘到旧计时后
冒充 current measurement。无论用哪个批次，科学 workload 的 substantial criterion
均明确满足。

## 28. branchloop scaling

对 `n=100,200,400,800` 的 current QV-006 median 做 log-log fit：

| Model | n100 → n800 | slope | R² |
|---|---:|---:|---:|
| current authoritative | 6.248 → 1243.340 ms | 2.535 | 0.99976 |
| repeated/gross memo saving | 3.148 → 621.092 ms | 2.531 | 0.99983 |
| simple memo residual unique work | 3.100 → 622.247 ms | 2.539 | 0.99964 |
| total B² proxy | 12.18M → 6155.53M | 2.994 | 1.00000 |
| construction validation events model | 200 → 1600 | 1.000 | 1.00000 |

**MEASURED**：simple memo 减少常数约一半，但残余 unique-state QV-006 指数没有改善。
**HYPOTHESIS**：validated-at-construction 把 QV validation 本身变为 O(number of changed
facts)，本 corpus 的 modeled validation-event slope 为 1.0。**INFERENCE**：全 compiler
wall 不会变成 O(n)，而会暴露 R0 已测的 backedge/other flow 大约 2.04–2.14 项；R1 没有
production candidate，因此不能把这个 overall slope 说成实测。

## 29. heat control

**MEASURED**：两种 heat 都只有 16 calls、11 repeats；QV-006 分别约 0.535 ms 与
0.569 ms，gross removable 约 0.201 ms 与 0.160 ms。即使完全消除也不会显著改善 heat。
其主要成本仍是 probe body walk、stable body walk、concrete result walk，全部超出本 Gate。

## 30. Generated corpus

新增 deterministic research harness：

```text
tools/dualj_f7_6_qv006_research.py
seed = 760061
```

9 个 family：nested if、sequential if、while、branch-local declarations、multiple
bindings、early return、possible-uninitialized、possible-moved、nested loops；每类 40，
共 360 programs。结果：280 valid、80 invalid、0 unexpected verdict、560 joins、1120
comparisons、720 unique keys、400 repeats、0 mismatch；实际最大 B=4。manifest SHA-256：

```text
4127cad316079c268dc01b77845d860c7a58d8ea9f81890b7a3b34d921f8abda
```

## 31. Regression

**MEASURED**：从 build target help 枚举并运行当前全部 61 个 `check-dualj-*` targets，
同时开启 shadow fail-fast oracle；命令 exit 0。定向
`DualJSourceControlFlowTests` 结果：

```text
SOURCE_CONTROL_FLOW_ANALYSIS_TESTS_PASS assertions=2393 ...
```

没有 semantic、diagnostic、branch/loop 或 fixed-point regression。

## 32. Standalone lit

**MEASURED**：沙箱内首次因 Python multiprocessing forkserver socket 被系统拒绝
（`PermissionError: [Errno 1] Operation not permitted`），不是 test failure；同一命令在
获准的沙箱外环境复跑：

```text
Total Discovered Tests: 60
Unsupported: 4
Passed: 56
Failed: 0
```

## 33. Future-field safety

**PROVEN design requirement**：cache 永远是 derived evidence，environment state 永远是
semantic authority。不得设计手工 fingerprint 或维护一份容易遗漏的新字段清单。

推荐 C 把完整 per-fact validation 集中到一个 canonical helper；任何 constructor 只有
在该 helper 认可新/变更 fact、且 schema/domain structural invariant 成立后才能发布
`validated=true`。未来 predicate 读取新 state field 时：

1. canonical full recomputation 自动成为 VERIFY oracle；
2. 相关 constructor 未更新前只能发布 `unknown`，不能乐观继承 true；
3. debug/VERIFY 可从 canonical environment 全量重算并 hard-fail mismatch；
4. public/standalone path 永远可回退 full recomputation。

这比缓存 content fingerprint 更 future-proof，也不让 cached bool 成为 authority。

## 34. Conservative/plausible/optimistic savings

下表是 candidate economics，不把 instrumentation clock cost 当 production cost：

| Workload | Conservative | Plausible | Optimistic | 说明 |
|---|---:|---:|---:|---|
| Full-KG | 11.5 ms | 12.5 ms | 12.6 ms | simple memo；validated construction 可接近 full 12.7 ms |
| fdtd | 2.15 s | 2.27 s | 2.272 s | simple memo 已覆盖 99.87%；construction 略强 |
| branchloop800 | 0.58 s | 0.62 s | 0.621 s | simple memo；construction 的 QV ceiling 接近 full 1.24 s |
| gray_scott | 8.5 ms | 9.2 ms | 9.23 ms | small control |
| heat | <0.15 ms | 0.16–0.20 ms | 0.20 ms | 不构成 material speedup |
| kg26x8 (`n=1`) | 5.4 s | 5.7 s | 5.718 s | 含该 workload 已知 replay overlap |

Conservative 预留 branch/memory/cache bookkeeping；plausible 对重复重算向下取整；
optimistic 不超过 measured gross removable。production R2 必须重新 A/B timing。

为完整展示 `gross removable - lookup - population`，下表另用 research shadow region
作为 lookup/insertion **保守上界**。这些 region 本身含 `steady_clock`、counter 与 research
Entry bookkeeping，绝不是 production lookup 的可直接计费值；因此该“raw net”只用于
证明 cache economics 的数量级，不用于上表 plausible estimate。

| Workload | Gross repeated recompute | Raw lookup | Raw insertion | Raw upper-bound net |
|---|---:|---:|---:|---:|
| Full-KG | 12.586 ms | 0.009 ms | 0.002 ms | 12.575 ms |
| heat_zero | 0.201 ms | 0.001 ms | 0.003 ms | 0.197 ms |
| heat_neumann | 0.160 ms | 0.001 ms | 0.002 ms | 0.157 ms |
| gray_scott | 9.230 ms | 0.002 ms | 0.003 ms | 9.225 ms |
| fdtd | 2271.228 ms | 0.222 ms | 0.003 ms | 2271.003 ms |
| branchloop100 | 3.148 ms | 0.012 ms | 0.010 ms | 3.126 ms |
| branchloop200 | 18.667 ms | 0.027 ms | 0.021 ms | 18.619 ms |
| branchloop400 | 101.154 ms | 0.069 ms | 0.074 ms | 101.011 ms |
| branchloop800 | 621.092 ms | 0.185 ms | 0.192 ms | 620.715 ms |
| aggregate-800 | 0 | 0 | 0 | 0 |
| kg26x8 (`n=1`) | 5717.657 ms | 0.382 ms | 0.017 ms | 5717.258 ms |

## 35. GO/NO-GO

**GO TO F7-6R2**。逐项判定：

| Criterion | R1 result |
|---|---|
| A complete semantic key proven | **YES，限 production arena + frozen authority；一般 API 明确排除** |
| B exact-equivalent cache/construction route | **YES as architecture/proof obligations；R2 尚需实现验证** |
| C shadow mismatches 0 | **YES** |
| D diagnostic differences | **0 observed；authoritative 始终控制 R1** |
| E scientific removable cost | **YES：fdtd 2.27 s current，kg26x8 5.72 s one-run** |
| F branchloop scaling model materially improves | **YES for construction candidate；simple memo NO** |
| G memory small/bounded | **YES：dense tri-state O(states)，几 KiB** |
| H normal regression | **none observed；research mode opt-in** |

这不是 R2 completion，也不授权 production elimination。

## 36. Recommended R2 architecture

推荐顺序：

1. 为 production `FlowStateArena` 构造时绑定 immutable/frozen type-semantics authority；
2. 与每个 immutable state metadata 同寿命保存 `Unknown / Valid / Invalid` tri-state；
3. schema/domain 结构负责 BindingId uniqueness 和 strict ordering，不再逐 state O(B²)
   证明；
4. `set` 只验证 changed fact，project/copy 继承，join 验证每个 derived changed fact；
5. standalone/unbound/malformed state 保持 `Unknown` 并 authoritative recompute；
6. production query 只有在 derived `Valid/Invalid` 具有完整 provenance 时使用它；
7. `VERIFY` 可随时从 canonical materialized environment 重算并比较；
8. 保持 lhs-first short-circuit、false/nullopt、fixed point、diagnostic order 完全不变。

**INFERENCE**：`vector<uint8_t>`/embedded tri-state 优于 map；最终是否利用 padding 由 R2
layout measurement 决定，不在 R1 强行选择。

## 37. Exactly one next Gate

**唯一下一 Gate：F7-6R2 QV-006 validated-at-construction / arena-local derived
validation implementation and A/B verification。**

由于 QV-006 达成 GO，不切换到 QV-011。只有未来 R2 证伪本 proof contract 或 economics
显著回落时，才按 R0 规则把 QV-011 aggregate assignment revalidation research 作为后继；
本 Gate 未做任何 QV-011 工作。

## 38. Explicit non-actions

- 未让 cache 成为 production authority；
- 未跳过 normal authoritative checks；
- 未改变 join、`FlowStateArena` semantics、environment interning、fixed-point、branch/loop；
- 未改变 diagnostics、binding facts、`ValueInstance`、ownership、source spans 或 error order；
- 未做 QV-011、F7-5R2、runtime/HPC 工作；
- 未重开 F7-4；
- 未开始 F7-6R2 implementation；
- 未使用 forbidden Git commands、未 `git add .` / `git add -A`、未 push。

## 39. Final status

### Direct answers

1. **What EXACTLY does `isDataflowEnvironmentWellFormed` validate?**
   **PROVEN**：core fact 的 declared-domain/classification、init/identity coherence，以及
   全部 BindingId 唯一；source wrapper 另验证严格 ID 顺序、init/absence-cause 等价、
   type semantics 存在、cleanup/ownership 等价、expired consumed root 必有 exact
   lifetime root。完整公式见 §7。
2. **What is B?** **PROVEN**：当前 reachable point 的 active materialized binding/fact
   count，即 `environment.size()`；不是 lexical total 或 arena size。
3. **Complete semantic inputs?** **PROVEN**：materialized environment content + complete
   authoritative `TypeSemantics` mapping/mode。
4. **State intern 后 immutable？** **PROVEN YES**；严格说 arena 不做 content interning，
   但 publish 后 state immutable。
5. **StateID arena lifetime 内 unique/stable？** **PROVEN YES**。
6. **raw StateID 跨 arena 可复用？** **PROVEN YES**，且已用不同内容同 ID 测试。
7. **多少 calls 是 repeated-state checks？** Full-KG 267/270；fdtd 2333/2336；
   branchloop800 1600/3200；全表见 §18。
8. **hit rate？** Full-KG 98.89%；fdtd 99.87%；branchloop800 50.00%。
9. **shadow disagreement？** **MEASURED NO，0 mismatches**。
10. **simple memo 会移除 fdtd 多数约 3.52 s 吗？** **YES by recurrence**；current batch
    实测 removable 约 2.27 s。3.52 s 是 frozen R0 older batch，不混写为 current 值。
11. **最佳是 memo 还是 validation-at-construction？** fdtd 单看 memo 足够；全 workload
    最佳是 C 的 validation-at-construction tri-state hybrid，因为它也消除 branchloop
    unique-state quadratic scan。
12. **current Full-KG plausible saving？** 约 12.5 ms。
13. **current fdtd plausible saving？** 约 2.27 s。
14. **candidate 下 branchloop scaling？** simple memo 残余 slope 2.539；construction
    validation-event model slope 1.000，overall compiler 预计暴露约 2.04–2.14 的其他项，
    后者是 INFERENCE、非 production measurement。
15. **GO / NO-GO？** **GO TO F7-6R2**，采用 §36 的 constrained hybrid architecture。

**最终法则**：environment state 继续是 semantic truth；well-formed predicate 继续是
canonical validation；tri-state/cache 只能是 arena-lifetime derived evidence。任何 proof
缺口都必须回退 authoritative recomputation。
