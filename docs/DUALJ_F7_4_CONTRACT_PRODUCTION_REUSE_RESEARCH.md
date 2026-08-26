# DUALJ F7-4R1 — Contract / Production Reuse Research

Gate: F7-4R1（research-only）。分支 `feat/dualj-0.0.3`。证据标签：
**PROVEN**（源码或 Git 事实）、**MEASURED**（归档测量）、
**INFERENCE**（由已证事实推导）、**HYPOTHESIS**（待下一 gate 验证）、
**UNKNOWN**（现有工件不足）。

## 1. Executive conclusion

对问题：

> Can DualJ safely avoid a material fraction of the contract/result double
> analysis without introducing a second semantic authority?

本研究的精确答案是：

**PARTIAL — GO only for authority-validated per-function flow/result artifact
promotion.**

**PROVEN**：不能直接删除 production pass，也不能把 contract pass 的 raw
`Frame`、`ValueInstanceId`、aggregate/assignment/provenance 状态或孤立的
`analyzeCall` 结果搬到第二遍。两遍虽然执行同一个 `Analyzer`，但 internal
callee 与本函数 parameter disposition 的权威来源不同；diagnostics、call
effects、cleanup 和 concrete value world 都是当前 caller `Frame` 的状态化
产物。

**INFERENCE**：存在一个不建立第二权威的窄架构：contract formation 仍完整
运行并形成唯一的 final canonical contract table；它可暂存每函数的
`SourceControlFlowFunctionResult` 与 `SourceFunctionResultAnalysis`，在全部
contract 发布后，用 final contract table 验证该函数实际观察过的 entry
disposition、callee resolution、construction/type/lexical lineage 与诊断模式。
完全相同才把整份函数 artifact 提升为 production output；任一坐标不一致就
执行现有 production flow + result replay。artifact 是最终权威的验证后缓存，
不是可参与 contract formation 的第二权威。

F7-4R0 的 Full-KG 成本显示该工作类的 plausible 净节省约 **170–220 ms**，
高于高证明负担门槛约 75 ms。因而只对这一明确命名的 work class
PARTIAL-GO；full-pass reuse、raw-state reuse 与 call-site memoization 均 NO-GO。

## 2. Git truth

**PROVEN**（resume 开始时）：repository
`/home/mingqi-zhang/dev/projects/DualJ`；branch `feat/dualj-0.0.3`；HEAD
`ef0434a8d06759986cb8cc6a273df34134b4bdd3`（`F7-4R0: reprofile post-F7
frontend costs`）。未提交的 tracked diff 恰为：

| 文件 | + | - |
|---|---:|---:|
| `include/DualJ/Tool/PerfDetail.h` | 67 | 0 |
| `lib/DualJ/Source/SourceResultProducer.cpp` | 50 | 1 |
| 合计 | 117 | 1 |

开始与续跑检查的 `git diff --check` 均干净。未 reset、clean、restore、stash、
rebase、amend 或 push。

## 3. Interrupted-request / resume note

**PROVEN**：本文件是从中断请求续写，不是重启研究。最近 rescue 为
`/home/mingqi-zhang/dev/tmp/dualj-f7-4r1-20260826-120858`。其中有 Git
快照 `HEAD.txt`、`branch.txt`、`status*.txt`、`diff*.txt`、`log.txt`、
`worktrees.txt`；94 个 untracked 文件的 `untracked-files.txt` 与
`untracked-sha256.txt`；Full-KG 三次、三个 control、6-pair/8-pair overhead
文件、full regression log，以及两个小型 `.duj` 诊断 fixture。rescue 中无
独立 notes 或 benchmark script；原始工件全程只读，未覆盖。

中断时代码 diff 已存在而最初 rescue 的 `diff*.txt` 仍为空，故本研究以
当前 +117/-1 diff 和 rescue measurements 的共同事实为准。没有重复运行
Full-KG、aggregate-800 或 full regression。

## 4. Frozen F7-4R0 evidence

**MEASURED**（R0 冻结，不用 R1 的机器漂移替换）：Full-KG whole check
约 569.68 ms。contract formation 280.09 ms，其中 per-function flow
34.31 ms、result 237.92 ms；program flow 33.05 ms；production result
232.09 ms。两次 `Analyzer` body walk 约 **470.01 ms**；另有两份 flow
约 **67.36 ms**。

两 pass aggregate instantiation 各 374 次：contract 158.10 ms、production
152.71 ms。assignment 两 pass 合计 80.26 ms。R0 的“~470 ms double
analysis”是待分解结构，不是可删除预算。

## 5. Measurement methodology

R1 使用 opt-in `DUALJ_PERF_DETAIL` pass routing：每函数 wall snapshot、
syntax-kind visit、call、assignment、field access 与 aggregate instantiation
均按 `contractFormation` / `resultProduction` 分桶。计时 emit 前读取显式
`steady_clock` snapshot；没有使用会在 emit 后才析构写回的 RAII timer。

Full-KG 为 3 次 trace-on，报告中位；heat、scalar-call-800、aggregate-800
为已归档的单次 fingerprint/control，不能把单次绝对时间当稳定 benchmark。
overhead 使用归档 OFF/ON wall 样本。正确性使用已归档完整回归日志。

## 6. Contract-pass exact call graph

**PROVEN**：生产语义入口的 contract 路径为：

```text
analyzeDualJSourceProgramSemantics
  -> parseDualJSource
  -> SourceProgramTypeContext::formNominalTypes
  -> resolveSourceSyntaxLexically
  -> resolveSourceNominalConstructions
  -> formSourceCallableContracts
     -> formSourceCallableContractsCore
        -> AnalysisPassScope(contractFormation)
        -> ContractFormer::run
           -> ContractFormer::formContract(index)
              -> analyzeSourceFunctionControlFlowImpl
                 -> FunctionAnalyzer(..., FormationFlowAuthority,
                                     record.declared, ...).run
              -> analyzeDualJSourceFunctionResultImpl
                 -> Analyzer(authorities, FormationFlowAuthority,
                             one-function flowSet,
                             declaredOverride=record.declared, ...)
                    .analyzeSingle
                 -> analyzeFunction -> prepareFrame -> analyzeNode
                    -> analyzeCall -> FormationFlowAuthority
              -> projectBodyContract / checkConformance
              -> record.contract = declared-or-candidate; state=Complete
           -> publishCompleteContracts
```

内部调用的 demand edge 为
`FormationFlowAuthority::resolveInternal -> ContractFormer::resolveInternal`；
它可递归调用 `formContract(callee)`，不是 production table lookup。

## 7. Production-pass exact call graph

**PROVEN**：formation 完成后：

```text
completeContractsSpan
  -> SourceSemanticAuthorities effective{..., canonicalInternalCallables=complete}
  -> analyzeDualJSourceResults
     -> analyzeDualJSourceResultsImpl
        -> SourceResultProducerFlowAuthority(effective)
        -> analyzeSourceControlFlowImpl(whole parsed roots,
             declaredContracts=effective.canonicalInternalCallables)
           -> FunctionAnalyzer(..., final formed contract, ...).run
        -> AnalysisPassScope(resultProduction)
        -> Analyzer(effective, SourceResultProducerFlowAuthority,
                    whole-program flow,
                    declaredOverride=nullptr, ...).analyzeRoots
           -> analyzeFunction -> prepareFrame -> analyzeNode
              -> analyzeCall -> SourceResultProducerFlowAuthority
        -> SourceProgramResultAnalysis
  -> deriveCompilationUnitCheckStatus
  -> callEdges from production function.callEffects
  -> readiness / ReferenceProgramPreparation consumers
```

## 8. Input authority matrix

| 输入 | contract pass | production pass | 判定 |
|---|---|---|---|
| parse / lexical | 同一 lineage，只读 | 同一 lineage，只读 | **PROVEN** 可共享，且已共享 |
| type context / construction resolution | 同一指针 lineage | 同一指针 lineage | **PROVEN** 可共享，且已共享 |
| internal callee authority | `FormationFlowAuthority`：formation state machine、Complete、provisional、自举 demand | `SourceResultProducerFlowAuthority`：只读 `completeContractsSpan()` | **PROVEN** 不同 |
| external / iteration | formation authority 委托 production authority | production authority | **PROVEN** 同一路由 |
| own parameter contract | `declaredOverride=record.declared`，否则 source modifier | `declaredOverride=null`; `ownDeclaredContract` 查 final internal table，失败才 source modifier | **PROVEN** 来源不同；值可相同但须验证 |
| flow input | 每函数当时形成 | 全程序 final-authority 形成 | **PROVEN** 容器与形成时点不同 |
| syntax completeness | `parsed.complete()` | `parsed.complete()` | 同值 |

关键点不是笼统的“context 不同”，而是 internal call resolution 和 parameter
entry disposition 的具体 owner 不同。

## 9. Output authority matrix

| 输出 | contract pass authority | production downstream authority | 可直接替代？ |
|---|---|---|---|
| formation record / canonical contract | `ContractFormer` 唯一形成与发布 | call resolution、readiness、preparation | 否；production artifact 不能反向形成 contract |
| flow facts | per-function `FunctionAnalyzer` under formation authority | production `Analyzer`、reference preparation 的 reachability/type facts | 仅经 final-authority validation 可整体提升 |
| result evidence / observations | contract projection input | public `SourceFunctionResultAnalysis` | 仅经整函数 validation 可整体提升 |
| diagnostics | formation 用于 state/conformance；流内 diagnostic 可能被分类 | compilation-unit status | 不能只凭 final type 重建 |
| provenance / call effects | contract projection 的 transitive effect 输入 | call edge、reachability、preparation | 不能孤立复用；可随验证后整函数 artifact 提升 |
| final bindings / aggregate / cleanup audit | contract 临时分析输出 | production function output | raw state 不可合并；整份输出可提升 |

## 10. Contract formation state machine

**PROVEN**：`Unanalyzed -> Declared -> Analyzing -> Complete`，或有声明时
`Declared -> AnalyzingWithProvisional -> Complete`。失败分为 `Incomplete`
（证据缺口）、`Invalid`（已知证据矛盾）、`Unavailable`（当前分析能力不支持）。

`resolveInternal` 在 `Complete` 使用 formed contract；在
`AnalyzingWithProvisional` 使用 `record.declared` 并置 `selfCallObserved`；在
无 provisional 的 `Analyzing` 置 `cyclicContractDemand` 并失败；对
`Unanalyzed/Declared` demand-form callee。provisional 被 body 使用后，最终
成功 contract 仍精确等于 declared contract；conformance 只验证、不改写。

## 11. Function formation / dependency order

**PROVEN**：`seed` 按 syntax preorder 建 record；`run` 按 record 顺序调用
`formContract`。依赖并非简单 source order：遇到未形成 callee 时，
`resolveInternal` 深度优先 demand-form callee，再回到 caller。因此 artifact
可否提升必须依据“该次分析实际观察的依赖 contract”，不能只依据函数序号。

## 12. Recursion / SCC status

**PROVEN**：当前没有 SCC 求解或 SCC fixed point。测试与源码明确：无完整
provisional 的 self/mutual recursive demand fail closed；带 declared
provisional 的 recursion 可分析并在最后做 exact conformance。`activeStack_`
只 push/pop，不提供 SCC inference。下一 gate 必须把 provisional/final
contract equality 放入 dependency fingerprint；不得假设递归节点稳定。

## 13. Analyzer / Frame state comparison

**PROVEN**：两次各调用一次新的 `Analyzer`，每个函数各构造新的 `Frame`。
`Frame` 拥有独立的 `bindings`、`bindingIndexByOrdinal`、`values`、`cleanup`、
`aggregateGraph`、`aggregateChildCleanup`、`provenance`、`callEffects`、
`diagnostics`、`constructions`、scope/counters、loop/control depth、flow pointer
和 structured assignment state。

`prepareFrame` 分别重新导入 lexical/flow diagnostics、重建 structured
assignment summary、注册参数并设置 entry ownership。contract pass 的
`ownDeclaredContract` 优先 `declaredOverride`；production 查 final internal
contract table。两次对象、生命周期和 mutation history 都独立。

## 14. ValueInstance identity boundary

**PROVEN**：每个新 `Frame` 从 `nextValue=1` 开始，`newValue(frame)` 只在该
frame 铸造 ID。`values`、aggregate parent/child IDs、cleanup、provenance、
binding identity 与 call actual roots 全属于这一 concrete evaluator world。

所以两个 fresh Frame 中数值相同的 `ValueInstanceId{n}` 没有跨 pass 身份。
禁止把 raw ID 或含 raw ID 的局部事实拼入另一 Frame。安全候选必须是：

1. source-relative / symbol-relative normalized artifact；或
2. 不与第二个 Frame 合并，而是把完整的已验证 per-function output 整体提升。

## 15. Control-flow duplication

**PROVEN**：contract 每函数调用
`analyzeSourceFunctionControlFlowImpl`；production 调用 whole-program
`analyzeSourceControlFlowImpl`。二者最终都是 `FunctionAnalyzer::run`，并形成
新的 `FlowStateArena`、entry facts、flow points、before/after environments、
cleanup actions、loop fixed points 与 diagnostics。

syntax span/kind、lexical binding 与控制拓扑是 immutable skeleton；entry
ownership、call effects、environment、reachability、cleanup 与 diagnostics
依赖 declared/final contract authority。故“flow skeleton”是 **PARTIAL reuse
candidate**，raw semantic flow state 不是。最有价值的形式不是独立 skeleton
cache，而是把 formation flow 与同一次 result analysis 一起做 final-authority
validation 后整体提升。

## 16. `analyzeCall` decision classification

| 决策/事实 | 类别 | 同计算？ | 同意义？ | 同 authority？ | reusable？ |
|---|---|---|---|---|---|
| call-like construction classification | syntax/lexical independent | 是 | 是 | 是（shared constructions） | 已共享 immutable fact |
| lexical callee record / symbol | syntax/lexical independent | 是 | 是 | 是（shared lexical） | 已共享 |
| child evaluation order / acknowledgement spelling | syntax independent | 是 | 是 | 是 | skeleton 可共享 |
| continuation、argument normals/type/root/witness | caller-Frame-dependent | 常同形 | 依路径而定 | 否 | raw 不可复用 |
| internal resolution | callee-contract-dependent | 同 API 形状 | final value可能相同 | formation state vs final table | 仅记录+验证后随整函数提升 |
| exact sqrt/output/approx predicate | type-context independent predicate；输入来自 Frame | 常同 | 输入相同才同 | 混合 | predicate 已共享；结果不可裸缓存 |
| callerState / cleanup observation | caller-Frame、ownership-dependent | 同代码 | world-local | 否 | 不可复用 |
| acknowledgement checks | contract + syntax + observed args | 同代码 | 输入相同才同 | callee/frame 混合 | 不可孤立复用 |
| `applyCanonicalCallSite` | callee-contract、caller-Frame、ownership-dependent | 同代码 | stateful | 否 | 必须 replay 或整函数提升 |
| diagnostic mapping/suppression | diagnostic-dependent | 同代码 | syntax/authority/path 相同才同 | pass output owner 不同 | 不可由 final type 重建 |
| binding/cleanup commit | caller-Frame-dependent | 同代码 | world-local mutation | 否 | 不可复用 |
| `recordAppliedCallEffect` | effect-dependent | 同代码 | actual root 与 application 决定 | Frame-local | 仅随整函数 artifact 提升 |
| result protocol/completion/type | callee-contract-dependent | 常同 | final contract 相同才同 | 必须验证 | 不作 standalone authority |
| owned aggregate result instantiation | ownership + caller-Frame-dependent | 同代码 | fresh-world mutation | 否 | 不可 raw 复用 |

结论：**same computation != reusable semantic result**。最小安全复用单位不是
call site，而是通过完整 input-authority fingerprint 的函数 artifact。

## 17. Aggregate-instantiation role comparison

**MEASURED**：R0 Full-KG 两 pass 各 374 次，约 158.10/152.71 ms；R1 三次
仍每 pass 精确 374 次。**PROVEN**：`instantiateOwnedResult` 在当前 Frame
生成 fresh identities，验证 prospective `values`/`aggregateGraph`，提交
graph/cleanup/provenance。相同次数只表示同一 source workload 被模拟两遍；
产物是 pass-local Frame mutation，不是跨 Frame abstract fact。

aggregate 操作不能单独复用。若整个 function artifact 被提升，则不创建第二
Frame，也就不需要第二次实例化；这不是把 aggregate IDs 搬到另一世界。

## 18. Assignment role comparison

**MEASURED**：Full-KG 每 pass 697 assignments；R1 中位计时 contract
43.60 ms、production 42.34 ms。aggregate-800 每 pass 1600，单次计时
431.96/456.49 ms。

**PROVEN**：assignment 读取并修改 binding identity/init、value registry、
cleanup、aggregate graph/child cleanup 和 provenance；它是 pass-local
stateful simulation，不能以“同一 source assignment”作为复用 key。RS-009
仍是独立 backup target，本 gate 未实施。

## 19. Field / provenance comparison

**PROVEN**：field access 解析当前 Frame 的 concrete parent/child world；
provenance 记录 parameter/local/derived root，并被 contract projection 与 call
effect root mapping 消费。Full-KG 每 pass 1912 field accesses 的动态同数不
产生 cross-pass identity。两者不可孤立复用；仅能随完整、未拆解的
per-function artifact 提升。

## 20. Diagnostic authority

问题：“production diagnostics 能否在不 replay relevant analysis 的情况下
重建？”答案是 **NO，不能一般性重建**。diagnostics 依赖 flow completeness、
caller Frame 的 init/ownership/cleanup、call kernel 失败顺序、syntaxComplete
抑制、result protocol 与 expectation。final type/result 不包含这些因果事实。

例外不是“重建”，而是提升一份已经由同一个 Analyzer 产生、且 final
authority fingerprint 验证相同的完整 diagnostics artifact；否则必须 replay。

## 21. Call-effect authority

问题：“production call effects 能否在不做 caller-local Frame simulation 的
情况下重建？”答案是 **NO**。`recordAppliedCallEffect` 读取成功
`CallSiteApplication`、argument ownership、actual roots、retentions 与
observable contract；actual roots 属于 caller Frame。production call edges
只从 production `function.callEffects` 形成，随后驱动 reachability 与
ReferenceProgramPreparation。

同样，唯一例外是整份 validated function artifact 的原样提升；不能从 callee
contract 或 syntax 单独合成 call effects。

## 22. Readiness / downstream consumers

**PROVEN**：`deriveCompilationUnitCheckStatus` 分类 production syntax、nominal、
lexical、program、function diagnostics 与 formation diagnostics；
`SourceProgramSemanticAnalysis::findFunctionAnalysis` 暴露 production function
analysis；call edge 收集遍历 production `callEffects`；reachability 使用这些
edges；`ReferenceProgramPreparation` 使用 production `controlFlow` 的 flow
points/before-after facts，并要求 call-edge evidence。故只保留 contract/result
type 而跳过 production side effects 会破坏已存在的 readiness authority。

## 23. Dynamic pass fingerprint

**MEASURED**（Full-KG 三次一致）：

| 指纹 | contract | production | diff |
|---|---:|---:|---:|
| analyzed functions | 11 | 11 | 0 |
| node visits | 16,013 | 16,013 | 0 |
| call sites | 863 | 863 | 0 |
| assignments | 697 | 697 | 0 |
| field accesses | 1,912 | 1,912 | 0 |
| aggregate instantiations | 374 | 374 | 0 |

每个非零 `SourceSyntaxKind` ordinal 的 visit 亦逐项相同。此 fingerprint 是
“同形工作”的强证据，不是 authority-equivalence 证明；计时不同且未收集
callee contract digest、diagnostic digest、effect digest 或 Frame-normalized
state digest。

## 24. Full-KG pass-diff matrix

| 维度 | 动态结果 | 语义解释 |
|---|---|---|
| function/node shape | 完全相同 | 同一 syntax bodies 被走两遍 |
| calls/assign/field/aggregate count | 完全相同 | 同形路径，不代表 state identity |
| per-function time | main/function 11 主导；两 pass 有漂移 | 非等价信号，只是 cost location |
| flow authority | 未做 digest；源码证明来源不同 | 必须下一 gate 验证 |
| callee resolution | 未做 digest | **UNKNOWN** on dynamic trace |
| diagnostics/effects | 未做 normalized digest | **UNKNOWN** on dynamic trace |
| raw ValueInstance IDs | 数值可能同序 | 明确不是 cross-pass identity |

## 25. R0–R4 reuse classification

| Class | artifact/work | 结论 |
|---|---|---|
| R0 | parse、lexical、type context、construction resolution | **PROVEN reusable；already shared** |
| R1 | source-relative control/node skeleton | **PARTIAL candidate**；安全但单独收益未证且可能小 |
| R2 | raw `Frame` / flow arena / `ValueInstanceId` state 跨世界拼接 | **NO-GO** |
| R3 | standalone `analyzeCall`、aggregate、assignment、field/provenance result memo | **NO-GO**；key 等价于完整 Frame + authority |
| R4 | `{flow, SourceFunctionResultAnalysis, dependency fingerprint}` 整函数 promotion | **PARTIAL-GO**；final validation + replay fallback 必需 |

## 26. Candidate architecture comparison

| 架构 | authority 风险 | 预期收益 | 决策 |
|---|---|---:|---|
| 直接删除 production Analyzer | diagnostics/effects/flow 丢失 | 高 | 拒绝 |
| raw Frame transplant / ID remap | world identity、cleanup、provenance 易错 | 高 | 拒绝 |
| call-site memoization | cache key 近似整个 caller world；形成第二 authority | 中 | 拒绝 |
| 只缓存 syntax/flow skeleton | 安全边界窄 | 低/UNKNOWN | 可作 R4 内部组件，不单立 gate |
| final-authority-validated per-function promotion | contract table 仍唯一；mismatch replay | 170–220 ms plausible | **PARTIAL-GO** |

R4 最小设计：formation 记录每函数 entry disposition vector、每个 internal/
external resolution 的 canonical identity + contract semantic digest、lineage
tokens、syntax completeness 与 analyzer mode；formation 完成后对 final table
验证；成功则 move flow/result artifact，失败则走当前 production 路径。validation
绝不能接受 caller-provided“等价”声明。

## 27. Circularity analysis

contract 是 contract-pass result evidence 的输出，而 production 又以 final
contract 为输入，故在 formation 未结束前宣称 artifact 可复用会循环论证。

R4 通过严格时序消除循环：

```text
formation（artifact 只记录，不被消费）
  -> publish the one final contract table
  -> validate recorded inputs against that table
  -> promote exact artifact OR replay production
```

artifact 不参与形成自身 contract，不改变 formation demand order；final table
是唯一 callable authority。递归 provisional 若与 final digest、解析状态、entry
disposition 任一点不同就 replay。formation `Incomplete/Invalid/Unavailable`
默认不可提升，除非未来证明一个更严格的诊断等价规则。

## 28. Artifact memory model

R4 不应保留 raw `Frame.values`。候选 owning artifact 只含已经存在的
`SourceControlFlowFunctionResult`（arena、flow points、environments、cleanup、
loops、diagnostics）与 `SourceFunctionResultAnalysis`（observations/evidence、
diagnostics、bindings snapshot、construction/aggregate/cleanup audit、provenance、
callEffects）及小型 normalized fingerprint。

**INFERENCE**：formation 当前构造这些对象后丢弃；暂存会提高 formation 到
promotion 之间的 peak memory，但 promotion 使用 move，不再构造第二份。
**UNKNOWN**：Full-KG peak bytes 尚无测量。下一 gate 必须设 memory ceiling，
按函数选择性保留，并允许因预算直接 replay；不得为了命中率保留 raw registry
或复制 aggregate world 两份。

## 29. Conservative / plausible / optimistic savings

以 R0 稳定口径分解：

| 分区 | Full-KG | 状态 |
|---|---:|---|
| formation result walk | 237.92 ms | 必须执行，形成 contract |
| formation per-function flow | 34.31 ms | 必须执行，给 formation Analyzer |
| production result walk | 232.09 ms | R4 命中函数可省 |
| production program flow | 33.05 ms | R4 命中函数可省 |
| final validation / artifact plumbing | 5–20 ms | **HYPOTHESIS** overhead |
| artifact construction | 已包含 formation 成本；额外 fingerprint 小 | 不能报成 0，待测 |
| mismatch replay | 0–265 ms | unresolved，按命中率 |

- **Conservative**：仅 skeleton 或低命中，净省 **0–30 ms**。
- **Plausible**：Full-KG dominant main 与大部分 authority-stable函数命中，
  gross 190–240 ms，扣 validation/plumbing 后净省 **170–220 ms**。
- **Optimistic**：11 个函数的 production flow/result 全命中，
  232.09 + 33.05 - ~10 = **约 255 ms**。

这不是把 470 ms 称为 removable；formation 一遍及 projection 必须保留。
plausible 下限高于约 75 ms，故 R4 值得下一 gate；若命中证明失败，回到
RS-009。

## 30. Full-KG / heat / scalar / aggregate controls

**MEASURED**（R1 archived trace-on；Full-KG 为三次中位，其余单次）：

| workload | total ms | contract formation ms | production flow ms | production result ms | pass fingerprint |
|---|---:|---:|---:|---:|---|
| Full-KG | 631.33 | 301.04 | 39.13 | 261.28 | 11 fn；863 call；697 assign；1912 field；374 agg，各 pass 同数 |
| heat 24x24 | 58.46 | 21.64 | 12.83 | 6.73 | 2 fn；636 call；579 assign；0 field/agg，各 pass 同数 |
| scalar-call-800 | 30.03 | 13.19 | 3.74 | 5.58 | 2 fn；801 call；1600 assign；0 field/agg，各 pass 同数 |
| aggregate-800 | 1949.95 | 961.57 | 3.82 | 974.58 | 2 fn；801 call；1600 assign；800 field/agg，各 pass 同数 |

R1 Full-KG aggregate time 三次中位：contract **167.34 ms**，production
**173.60 ms**；aggregate-800 单次 451.40/481.40 ms。controls 证明重复工作
随 operation class 变化：scalar call 本身很便宜，aggregate 与 assignment
world simulation 主导大负载。

Trace overhead（wall，归档原始样本）：Full-KG 6 组 ON 中位 0.665 s、OFF
中位 0.655 s，简单未配对中位差 +1.5%。aggregate-800 的初始 6 组 ON
均值 2.077 s、OFF 均值 1.977 s（+5.1%；中断时摘要按其配对口径记为约
+5.8%），因此追加 8 个 interleaved pairs：

```text
ON : 1.82 2.00 1.80 1.77 1.84 1.78 1.77 1.81
OFF: 2.00 1.78 1.90 1.88 1.78 1.80 1.67 1.86
```

ON/OFF 简单中位为 1.805/1.830 s（-1.4%）；中断代理记录的两种预定配对
摘要约为 **-2.7% / -1.1%**。无论采用哪一归约，追加样本没有正 overhead，
证明初始 +5.x% 是 wall noise，而不是 instrumentation regression。R1 不用
这些 wall 数字替代内部 timer 的 pass attribution。

## 31. Future proof obligation

下一 gate 必须同时证明：

1. normalized input fingerprint 完整覆盖 entry disposition、每次 callee
   resolution、type/construction/lexical lineage、syntax completeness 与 analyzer
   mode；
2. artifact 不参与 contract formation，仅在 final table 发布后验证；
3. promotion 与 replay 的 diagnostics（kind/span/message/order/origin）、flow、
   result observations/evidence、bindings、aggregate/cleanup summaries、provenance、
   call effects 与 readiness disposition 完全一致；
4. mismatch、recursion、incomplete/invalid source、nested callable、host call、
   nominal construction、consume/borrow、nontrivial result protocol 均 fail closed
   到 replay；
5. peak memory 有 ceiling，禁用 cache 时路径逐字等价；
6. 没有 raw ValueInstance ID 与另一 Frame 合并。

## 32. Differential oracle design

同一输入在同一二进制内运行 A/B：A 强制 replay，B 开启 R4 promotion。
oracle 应 normalized-serialize 并比较：formation records/contracts；program
diagnostic streams；每函数 coverage/discipline/expectation/evidence/observations；
bindings 的 source/binding-relative state；aggregate graph 的 source-relative
topology（不比较跨分析 raw ID 数值）；cleanup/provenance/call effects；flow
points 与 before/after facts；call edges、unit status、readiness 与 preparation
结果。另记录每函数 hit/miss reason 与 saved ns。

套件必须包含现有 30-target matrix、pinned aggregate equivalence 280000 random
comparisons、递归/declared provisional、所有 diagnostic family、以及随机小程序。
任何 mismatch 都是 hard failure，不允许“最终类型相同”替代完整 oracle。

## 33. GO / PARTIAL-GO / NO-GO

**PARTIAL — GO only for authority-validated per-function flow/result artifact
promotion.**

NO-GO：full-pass deletion、raw Frame/ValueInstance reuse、standalone flow semantic
state reuse、call/aggregate/assignment memoization。R1 只批准研究到实现/证明该
named artifact；没有批准默认启用或改变语义权威。

## 34. Recommended next gate

恰好一个：**F7-4R2 — authority-validated per-function artifact promotion oracle
and opt-in prototype**。

先实现强制 replay A/B oracle、fingerprint 与 miss fallback，再做 opt-in
prototype；以 Full-KG plausible saving >=75 ms、0 differential mismatch、peak
memory ceiling 为 go/no-go 条件。不要同时夹带 RS-009。

## 35. Explicit non-actions

本 gate 未实现 contract/result reuse；未删除任何 pass；未优化 assignment、
QV、flow、field 或 provenance；未实现 RS-009；未改语言语义、contract
projection、readiness 或 runtime；未运行新的长 benchmark/完整 regression；
未 push。

## 36. Safety / WIP evidence

**PROVEN**：当前两份代码修改只是 opt-in research instrumentation：新增
pass-routed counters、node-kind counts、per-function manual snapshot；没有语义
算法改动。trace-off 的 counters/timers 经过既有 `enabled()`/no-op 路径。

rescue 的 94 个 protected untracked 文件在 resume 时执行原
`untracked-sha256.txt` 校验，94/94 OK。rescue 后出现且用户明确保护的
`docs/DUALJ_HPC_R0_BULK_DATA_EFFECTS_REPRESENTATION_MACHINE_EXECUTION_CONSTITUTION.md`
在 resume 基线的 SHA-256 为
`b09fd79143666023c5a81d67d992c37938c6b7efd3e26e4f8fef206e560479e3`；最终
提交前须复核。除本文档外，未修改/暂存任何 protected WIP。

回归使用归档 `measurements/f741-regression-full.log`：Ninja 42 work edges
自然完成，覆盖用户所述完整 30-target matrix；36 条 PASS summary，包括
contract formation 2394 assertions、program readiness 695、callable invocation
1346、flow 2385、aggregate equivalence 209 assertions + 400 pinned + 280000
random comparisons，未见 FAILED/error。没有重跑。

trace-off stability：中断代理已报告检查完成；rescue 保留 OFF wall samples 与
trace-off full regression，但没有独立 byte-comparison log，故“独立输出逐字
对照工件”标为 **UNKNOWN**。结构审计与 trace-off full regression 为本 gate
实际使用的安全证据。

## 37. Final status

研究闭环：source authority boundary、Frame/ValueInstance boundary、flow、
`analyzeCall`、aggregate/assignment/provenance、diagnostics/call effects、动态
fingerprint、cost model 与 proof oracle 均已归档。代码仍为 research-only
instrumentation。最终状态为：

**PARTIAL — GO only for authority-validated per-function flow/result artifact
promotion.**
