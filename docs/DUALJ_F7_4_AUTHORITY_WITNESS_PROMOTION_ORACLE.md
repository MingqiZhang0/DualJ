# DualJ F7-4R2A — Authority Observation Witness & Promotion Differential Oracle

## 1. Executive conclusion

**GO TO R2B.**

**PROVEN（当前实现边界）**：formation `Analyzer` 可观察到的所有 pass-varying
semantic authority read，均已通过 interface decorator 或集中式 own-contract
coordinate accessor 被 witness 捕获；其余输入由同一 pipeline 以同一只读 lineage
传入并已证明 immutable/shared。`Analyzer` 不再保存开放式
`SourceSemanticAuthorities` bag，因此新增 pass-varying authority 不能仅通过给该 bag
加成员而被既有 `Analyzer` 静默读取。

**MEASURED**：Full-KG 的 11/11 functions 同时满足 ordered witness validation、
normalized flow、normalized result、diagnostics 与 `callEffects` 等价；
`WitnessMatch == true && ArtifactEquivalent == false` 为 **0**。可组合的 production
flow 为 11/11。对应 production reference work 为 **266.912 ms gross**；轻量 witness
增量约 **18.179 ms / +3.335%**，结构性 retained estimate 为 **7,034,669 bytes**。
即便为未来 retention、root-only diagnostics 与 assembly/plumbing 再预留 5–15 ms，
plausible net 仍约 **234–244 ms**，明显高于 75 ms 门槛。

本 Gate 没有 promotion：production flow 与 production `Analyzer` 每次仍完整运行，
且最终 compiler output 仍完全来自 production reference。

## 2. Git truth

**PROVEN（Gate 起点）**：

```text
repository: /home/mingqi-zhang/dev/projects/DualJ
branch:     feat/dualj-0.0.3
HEAD:       d4657535a4938487c7e35f84960e41413effa520
parent:     ef0434a8d06759986cb8cc6a273df34134b4bdd3
subject:    F7-4R1: study contract production reuse
```

起点 tracked/cached diff 均为空。R2A rescue：

```text
/home/mingqi-zhang/dev/tmp/dualj-f7-4r2a-20260826-173547
```

## 3. Frozen R1 result

**PROVEN（frozen）**：R1 结论为：

> PARTIAL — GO only for authority-validated per-function flow/result artifact
> promotion.

R1 明确拒绝 full production-pass deletion、raw `Frame`、raw
`ValueInstanceId`、raw flow arena、standalone `analyzeCall` memoization、aggregate /
assignment / field / provenance memoization。R1 Full-KG 同形指纹为每 pass 11
functions、16,013 node visits、863 calls、697 assignments、1,912 field accesses、
374 aggregate instantiations；同形不是 authority equality。

## 4. Safety / WIP

**PROVEN**：rescue 保存了 HEAD/parent/branch/status、tracked/cached diff、stat、30
条 log、worktree list、完整 untracked set、95 个 protected-untracked SHA-256 以及
只读 tar archive。Gate 开始校验 95/95 通过。R2A 没有修改、移动、删除或 stage
protected WIP；最终复核见 §34。

## 5. Authority access census

当前两条精确调用图：

```text
formation
  formSourceCallableContracts
    -> formSourceCallableContractsCore
      -> ContractFormer::run
        -> ContractFormer::formContract
          -> analyzeSourceFunctionControlFlowImpl
            -> FunctionAnalyzer::run
               [FormationFlowAuthority]
          -> analyzeDualJSourceFunctionResultImpl
            -> Analyzer::analyzeSingle
              -> Analyzer::analyzeFunction
                -> Analyzer::prepareFrame
                -> Analyzer::analyzeCall
                   [FormationFlowAuthority + observed result authorities]
          -> projectBodyContract / checkConformance
        -> ContractFormer::publishCompleteContracts
```

```text
production reference（R2A 始终完整执行）
  completeContractsSpan
    -> SourceSemanticAuthorities effective
      -> analyzeDualJSourceResults
        -> analyzeDualJSourceResultsImpl
          -> analyzeSourceControlFlowImpl
            -> FunctionAnalyzer::run [SourceResultProducerFlowAuthority]
          -> Analyzer::analyzeRoots
            -> Analyzer::analyzeFunction
              -> Analyzer::prepareFrame
              -> Analyzer::analyzeCall
                 [SourceResultProducerFlowAuthority]
          -> SourceProgramResultAnalysis
      -> deriveCompilationUnitCheckStatus
      -> callEdges from function.callEffects
      -> reachability / ReferenceProgramPreparation
```

| Access site | Query | Formation source | Production source | Can differ? | Witness required? |
|---|---|---|---|---|---|
| `FunctionAnalyzer::analyzeCall` | internal callable | `FormationFlowAuthority -> ContractFormer::resolveInternal` | final `completeContractsSpan()` | yes: provisional/demand/failure/Complete | yes, every occurrence |
| `Analyzer::analyzeCall` | internal callable | same formation state machine | final table | yes | yes, every occurrence |
| both call analyzers | external callable | decorated shared external authority | same external authority | object lineage no; result could be embedding-defined | recorded defensively |
| flow `For` | flow iteration | decorated `SourceControlFlowAuthority::resolveIteration` | production flow authority | shared delegate but derived adapter | recorded |
| result `For` | result iteration | decorated `SourceIterationAuthority::resolve` | same authority | same object | recorded |
| result discard path | discardability | decorated `SourceDiscardabilityAuthority::query` | same authority | same object | recorded |
| flow entry | own parameter boundary ownership | `record.declared` or source modifier | final own contract table or source modifier | yes | actual consumed coordinate recorded |
| `Analyzer::prepareFrame` | own parameter boundary ownership | `declaredOverride` first | final table first | yes | actual consumed coordinate recorded |
| parameter provenance | own retained access | declared override/default | final table/default | yes | actual consumed coordinate recorded |
| `ContractFormer::resolveInternal` | formation state | current record state | final table has only Complete | yes | origin recorded |
| call application | result protocol, ownership, consume/copy/move, observable effects | pure derivation of resolved contract + Frame | same derivation under final contract + new Frame | derived from B/C | covered by authority witness plus whole-artifact oracle |
| lexical lookup | binding/callee/source identity | same `SourceLexicalResolutionResult` | same object lineage | no | lineage proof |
| type/field lookup | nominal/type lineage | same `SourceProgramTypeContext` | same object lineage | no | one per-function lineage token/mode proof |
| construction classification | call-like/nominal construction | same `SourceNominalConstructionResolution` | same object lineage | no | one per-function lineage token/mode proof |
| syntax completeness | diagnostic suppression/input completeness | same `SourceParseResult::complete()` | same parse lineage | no | per-function boolean retained |
| flow entry/environment | bindings, reachability, cleanup, loops | fresh formation flow arena | fresh production flow arena | yes, Frame/arena-local | normalized artifact oracle, never witness identity |
| diagnostics/config | syntax-complete and same analyzer code/mode | same compilation mode | same | no separate semantic mode exists | exact diagnostic oracle |

分类：lexical/type/construction/source syntax 是 A（immutable shared）；formation
state、internal contract timing、own contract coordinates 是 B（pass-varying）；
bindings/values/cleanup/control state 是 C（Frame-local）；call protocol/effects 是 D
（A/B/C 的派生）；diagnostic suppression 是 E；本次 census 没有遗留 F（UNKNOWN）。

## 6. Immutable vs pass-varying authorities

**PROVEN**：parse、lexical、type context、construction resolution 在
`analyzeDualJSourceProgram` / `analyzeDualJSourceProgramSemantics` 中各形成一次，
并以同一只读对象传给 formation 与 production。它们不是通过 digest 猜测相同，
而是 pipeline construction 保证同 lineage。

**PROVEN**：internal callable 与 own callable contract 不是同 authority。
Formation 可以观察 `AnalyzingWithProvisional`、无 provisional 的 cyclic demand、
或在 query 中 demand-form callee；production 只查询发布后的 canonical Complete
table。own parameter 在 formation 优先 `record.declared`，production 优先 final
internal table。值碰巧相同不能消除 origin 差别。

## 7. Witness architecture

`AuthorityObservationWitness` 按 function 保存 ordered
`SourceAuthorityObservation`。每项拥有 normalized query input、semantic result、
function/query span、phase 和 formation origin。`SourcePromotionCandidate` 仅在
`DUALJ_F7_R2A=oracle` 保留 formation flow/result；`witness` 模式只记录并最终向
canonical authority 重查。报告只在显式设置 `DUALJ_F7_R2A_REPORT`（文件路径或
`stderr`）时输出；仅开启研究 mode 不改变 compiler stdout/stderr。

```text
formation actual query
  -> decorator / centralized coordinate accessor
  -> append ordered observation (evidence only)
  -> normal formation semantics

publish ONE final contract table
  -> validator independently repeats query against final authority
  -> compare normalized semantic result
  -> production reference still runs
  -> compare normalized artifacts
```

Witness 不回答 semantic query，也不向 Analyzer 提供旧答案；final table 始终是
ONE authority。

## 8. Query taxonomy

有限 taxonomy：

```text
ResolveInternalCallable
ResolveExternalCallable
ResolveFlowIteration
ResolveResultIteration
QueryDiscardability
OwnParameterBoundaryOwnership
OwnParameterRetainedAccess
```

internal origin 另有：`Complete`、`Provisional`、
`CyclicWithoutProvisional`、`DemandFormedComplete`、
`DemandFormationFailed`、`AlreadyFailed`、`Missing`。这些状态不与 contract
payload 合并。

## 9. Normalization rules

禁止比较 pointer、allocator address、capacity、raw flow arena、raw
`ValueInstanceId` 或两个 fresh Frames 的 ordinal coincidence。

使用 source/semantic coordinates：`CallableSymbolId`、`LexicalCallableId`、
source span、parameter index、external spelling、semantic type、canonical callable
identity、contract semantic equality、enum status。结果 oracle 对 two-world
`ValueInstanceId`、`StagingId`、`CleanupScopeId`、synthetic non-lexical
`BindingId` 建立双射；lexical `BindingId` 必须精确相等。flow 的 exact
`IdentityState` 与 loop target 也用双射。construction pointer 归一为 syntax span
及 nominal target name/span/state。

## 10. Contract semantic identity / digest

**PROVEN**：没有 hash object bytes，也没有创建第二 contract 定义。现有
`CanonicalCallableContract::operator==` 已比较 parameter/result types、parameter
contracts、result contract、lifetime dependencies、capability retentions、callable
uses、observable semantics、completion、transfer 及 semantic result protocol；
`CallableResolution` 还比较 status、message 和 resolved callable identity。
R2A 直接使用该 canonical semantic equality，因此不需要不透明 digest。

## 11. Observation ordering

Witness 是 sequence，不是 set。每次 query 都保留 occurrence 和 source span；
validation 按原序逐项重查。重复 query 不去重。internal query 记录 query 前 state
所决定的 origin，因此在分析中发生的 demand/provisional 状态演化不会被 final
table 的静态结果掩盖。

## 12. Contract formation state machine

**PROVEN**：

```text
Unanalyzed -> Declared -> Analyzing -> Complete
                         -> AnalyzingWithProvisional -> Complete

failure: Incomplete | Invalid | Unavailable
```

`Complete` 使用 formed contract；`AnalyzingWithProvisional` 使用 declared
contract；`Analyzing` without provisional 设置 cyclic demand 并 fail closed；
`Unanalyzed/Declared` 可 demand-form callee。R2A 只有“query 前已经 Complete”能
match。即使 provisional 与 final 的 visible fields 完全相等也 mismatch。

## 13. Recursion / provisional cases

**MEASURED**：

| Case | Witness matches / functions | Artifact matches | Promotable | Verdict |
|---|---:|---:|---:|---|
| direct recursion, no provisional | 0/1 | 0/1 | 0 | formation incomplete/fail closed |
| direct recursion, declared provisional | 0/1 | 1/1 | 0 | `Provisional` != final `Complete` |
| caller before later callee | 1/2 | 2/2 | 1 | demand-timing caller fail closed |
| caller after callee Complete | 2/2 | 2/2 | 2 | positive timing control |
| mutual recursion, no provisional | 0/2 | 1/2 | 0 | fail closed |
| mutual recursion, declared provisionals | 0/2 | 1/2 | 0 | current body formation incomplete; fail closed |
| invalid missing call | 0/1 | 1/1 | 0 | formation not Complete |

所有 cases 的 implication mismatch 均为 0。当前无 SCC/fixed-point contract
solver，R2A 没有为 recursion 特化。

## 14. Own-contract dependency

Flow 的 `parameterIsConsumed`、result 的 `prepareFrame` 以及 parameter lifetime
provenance 分别读取 effective boundary ownership / retained access。R2A 在这些
实际 accessor 上记录读到的 coordinate，不记录“猜测的 dispositions vector”。
`Analyzer` 不再持有整个 authority bag，只持有 discard/iteration interfaces 与
窄化 final-own-contract span；own-contract 的实际可消费字段必须经过 recorder。
未来若 Analyzer 消费 result protocol 或 callable-level flag，必须新增集中 accessor
与 query kind，否则无法取得该数据。

## 15. Flow authority

Formation 的 `analyzeSourceFunctionControlFlowImpl` 与 production 的
`analyzeSourceControlFlowImpl` 最终都调用 `FunctionAnalyzer::run`，但 authority
timing 和 arena 不同。Oracle 精确比较 callable/span/completeness、normal/abrupt
flows、所有 flow points 的 before/after environments、cleanup actions、loop
fixed points、diagnostics 与 reachability；arena/root 数字不参与相等。

Full-KG、heat、scalar-call-800、aggregate-800 的 matched functions 全部 flow
equivalent。raw arena promotion 仍被禁止；批准的是 owning per-function flow
artifact 经 authority validation 后整体移动。

## 16. Whole-program flow composition

Production `SourceControlFlowAnalysisResult::functions` 的 root ordering 逐项映射到
formation candidates，以 `LexicalCallableId` 找到 candidate，再执行完整 normalized
flow comparison，并验证 candidate index 严格递增。

**MEASURED**：Full-KG 11/11、三个 controls 各 2/2 均
`whole_program_flow_composable=1`。错误/递归中不可形成完整 candidate 的 cases
会返回 false，不作宽松拼装。

Production 的 root-level function sequence 仍应由 production lexical/syntax
lineage决定；未来 `Assemble` 不是把全部 formation functions 无条件塞进 program
container。root 外 program diagnostics 也必须继续单独生成。

## 17. Function artifact normalization

`SourceFunctionResultAnalysis` oracle 覆盖：name/span、discipline、expectation、
coverage、exit observations、evidence、expectation check、diagnostics、final
bindings、construction executions/state/finalization/publication、aggregate graph、
child cleanup、cleanup obligations/counts、semantic value count、provenance、
`callEffects`。所有 world-local identities 使用 two-world bijection。

**MEASURED**：所有 witness-matched functions 均 normalized result equivalent；
没有需要 raw Frame identity 才能比较的字段。

## 18. Diagnostic oracle

Function diagnostics 比较 deterministic order、kind/category、source span、message
和 `resultOrigin`；flow diagnostics比较 kind/span/message/binding。不能仅比较
error count。matched cases 全绿。

Formation incomplete/invalid cases无论 artifacts 偶然相等与否均不 promotable。
`programDiagnostics` 没有 formation per-function counterpart；未来 R2B 必须保留
root-only production diagnostic scan，不能把 per-function promotion解释成删除整个
`Analyzer::analyzeRoots`。

## 19. Call-effect oracle

Oracle 比较每条 effect 的 span、resolved callable、observable semantics、所有
parameter ownership/access/shape/storage/argument ownership，以及 retentions 的
access/retirement/source parameter/source argument ownership。actual roots 使用
two-world value bijection，不比较 raw numeric ID。

**PROVEN**：`SourceProgramReadiness.cpp` 的 call-edge collection 是对
`function.callEffects` 的 deterministic projection；matched normalized callEffects
可产生同 caller/callee/span edges。R2A 未把 candidate 喂给 downstream。

## 20. Hidden production side-effect audit

**PROVEN（源码 census）**：`FunctionAnalyzer` 与 result `Analyzer` 的 semantic
writes 都进入 returned flow/function/program artifacts；外部写只有 opt-in perf/
research counters。没有 semantic global cache、mutable contract table、side
registry 或 readiness accumulator 被 production result walk 隐式修改。

`deriveCompilationUnitCheckStatus`、call-edge collection、reachability 与
`ReferenceProgramPreparation` 在 production artifact 之后执行，是 deterministic
downstream derivation。readiness 的 process-unique analysis instance ID 在该后续
阶段生成，不属于 per-function Analyzer side effect；R2B 必须照常执行该阶段。

因此：

```text
ObservableProductionEffect
  = returned per-function/program artifacts
  + retained root-only program diagnostics path
  + deterministic downstream derivation
```

## 21. Shadow promotion candidate

`SourcePromotionCandidate` 保存 function/callable/source identity、formation
complete flag、ordered witness、可选 owning flow/result artifact、formation timing
与 structural byte estimate。它只在 `DUALJ_F7_R2A=oracle` 构造；production
reference 完成后才比较。没有任何 `if (match) skip production` 分支。

## 22. Match / miss semantics

Match 要求：formation Complete、无 unsupported/unknown dependency、immutable
lineage mode 一致、ordered observations 全部由 final authority 重查相等、flow /
result / diagnostics / callEffects 全等。任一点 UNKNOWN、unsupported、missing、
ambiguous 或 unnormalized 即 NOT PROMOTABLE。

Miss 输出 function/name/call site/query kind/subject/origin/final status 与原因，例如：

```text
query=ResolveInternalCallable call_site=5:9 subject=internal:1
mismatch=formation_origin=Provisional final_status=0
```

## 23. Completeness-by-construction design

维持完整性的机制不是只靠本次人工列表：

1. flow 的 internal/external/iteration 全部是 `SourceControlFlowAuthority` 的 pure
   virtual methods；formation decorator 必须实现 interface，新增 pure virtual query
   会导致编译失败，直到 observer route 被处理；
2. discardability/iteration 同样通过 pure virtual authority decorators；
3. result `Analyzer` 不再保存开放式 `SourceSemanticAuthorities` bag，而只获得上述
   narrow interfaces 与 own-contract span；新增 bag member 无法被既有 Analyzer
   静默读取；
4. own-contract 的实际 coordinate access 集中在 recorder-aware helpers；
5. shared type/construction/lexical 输入由 pipeline 以同一 const lineage传入；
6. differential invariant `WitnessMatch -> ArtifactEquivalent` 是完整性后盾：任何
   未捕获依赖会在 corpus/regression 中表现为 critical artifact mismatch。

这提供“接口新增编译失败 + 窄化可达面 + differential oracle”三层防线。人工
census 证明 current revision，结构约束负责后续维护。

## 24. Memory model

估算按 owning containers 的 object/capacity、flow persistent arena schema/pages/
roots/domains/states、flow lookup、nested construction/aggregate/call-effect vectors、
witness strings/query vectors 与 canonical contract semantic element counts计算。
不使用 RSS，也不把 allocator metadata 声称为精确值；contract public spans 只能
给 semantic element count，故数值标为 **structural estimate / lower bound**。

| Workload | Retained structural bytes | Notes |
|---|---:|---|
| Full-KG | 7,034,669 | 11 functions；main 6,499,075 |
| heat 24x24 | 7,117,628 | 2 functions |
| scalar-call-800 | 4,269,466 | 2 functions |
| aggregate-800 | 5,106,064 | 2 functions |

Full-KG witness 有 2,622 observations；main witness 4,091,472 bytes，显示逐 call
保留完整 canonical contracts 是主要 memory 项。R2B 可在不改变语义的前提下做
interned canonical semantic value/digest representation，但 final equality仍必须
使用 canonical contract authority。

未来 policy：累计 candidate estimate 超预算即不保留后续 candidate；validation
unknown 或 allocation policy miss 只导致 replay，绝不能导致 compilation failure。

## 25. Full-KG per-function results

时间为本次同进程 `PerfDetail`；ms。`gross` = production flow + production result。

| # | Function | form flow | form result | prod flow | prod result | Obs | Witness bytes | Match | Gross saved |
|---:|---|---:|---:|---:|---:|---:|---:|---|---:|
| 1 | `zeroCell` | 0.083 | 0.084 | 0.085 | 0.057 | 0 | 104 | yes | 0.142 |
| 2 | `density` | 0.061 | 0.049 | 0.069 | 0.033 | 18 | 25,974 | yes | 0.102 |
| 3 | `addScaled` | 0.041 | 0.099 | 0.046 | 0.087 | 38 | 51,874 | yes | 0.133 |
| 4 | `rk4Combine` | 0.075 | 0.196 | 0.070 | 0.186 | 92 | 103,884 | yes | 0.256 |
| 5 | `kgRhs` | 0.066 | 0.108 | 0.059 | 0.107 | 66 | 103,494 | yes | 0.167 |
| 6 | `chargeUp` | 0.031 | 0.032 | 0.027 | 0.022 | 12 | 13,084 | yes | 0.049 |
| 7 | `chargeDown` | 0.025 | 0.029 | 0.023 | 0.019 | 12 | 13,084 | yes | 0.042 |
| 8 | `spatialDiff2` | 0.033 | 0.083 | 0.040 | 0.073 | 20 | 26,004 | yes | 0.113 |
| 9 | `localEnergy` | 0.072 | 0.073 | 0.060 | 0.240 | 62 | 52,234 | yes | 0.300 |
| 10 | `absFloat` | 0.031 | 0.027 | 0.025 | 0.022 | 2 | 1,734 | yes | 0.047 |
| 11 | `main` | 36.125 | 237.613 | 30.165 | 235.395 | 2,300 | 4,091,472 | yes | 265.561 |
| **sum** | 11/11 | **36.645** | **238.392** | **30.669** | **236.242** | **2,622** | — | **11/11** | **266.912** |

R1 的“dominant main authority-stable”假设由 oracle 直接证实，不再由 operation
counts 推断。

## 26. Heat / scalar / aggregate controls

| Workload | Functions | Witness matches | Artifact matches | Misses | Hypothetical gross ms | Retained bytes |
|---|---:|---:|---:|---:|---:|---:|
| Full-KG | 11 | 11 | 11 | 0 | 266.912 | 7,034,669 |
| heat 24x24 | 2 | 2 | 2 | 0 | 21.711 | 7,117,628 |
| scalar-call-800 | 2 | 2 | 2 | 0 | 9.099 | 4,269,466 |
| aggregate-800 | 2 | 2 | 2 | 0 | 890.847 | 5,106,064 |

所有 workload 的 whole-program flow 都为 100% composable。R2A 不报告
end-to-end speedup，因为 shadow mode 仍完整执行 production。

## 27. Error / recursion controls

23 个 targeted assertions 覆盖 stable calls、branch、aggregate construction、
direct recursion、declared provisional、demand-before/Complete-before、mutual
recursion 与 missing-call diagnostic。失败态 candidate 全部 fail closed；
provisional visible payload 相同仍 miss。没有隐藏 fallback weakening。

## 28. Differential oracle results

Oracle levels：

1. ordered final-authority witness equality；
2. normalized flow equality；
3. normalized function result equality；
4. exact diagnostics + normalized callEffects；
5. ordered whole-program flow composition，并由 matched callEffects 推导相同
   call-edge inputs。

四个 workload 的全部 functions 同时通过 Level 1–4；Level 5 flow composition
全部通过。R2A 没有把 shadow artifact 送入 readiness，因此 downstream execution
仍以 production reference 为准。

## 29. `WitnessMatch -> ArtifactEquivalent` evidence

**MEASURED**：规定四 workload、stable generated corpus、recursion/provisional/
demand/error controls 中：

```text
WitnessMatch == true && ArtifactEquivalent == false: 0
```

任一未来反例必须使 R2B promotion hard fail/replay，并使 differential test失败；
不得更新 oracle 去忽略 mismatch。

## 30. Overhead

交错测量使用同一 binary、`DUALJ_PERF_TRACE=1`：轻量 witness 每 workload 8
pairs；完整 oracle 3 pairs。

| Workload / mode | Baseline mean ms | Mode mean ms | Delta |
|---|---:|---:|---:|
| Full-KG witness-only | 545.050 | 563.229 | +3.335% |
| aggregate-800 witness-only | 1,792.372 | 1,851.604 | +3.305% |
| Full-KG full oracle | 579.475 | 2,203.562 | +280.269% |
| aggregate-800 full oracle | 1,740.185 | 2,896.358 | +66.440% |

轻量 witness 达到 `<5%` 目标。full oracle 的 deep normalization 是 test/research
cost，不是 future promotion fast path；其高成本被明确分离，没有伪装成 speedup。

## 31. Updated cost model

Full-KG 分区：

| Partition | ms | Status |
|---|---:|---|
| formation flow + result | 275.037 | must execute to form contracts |
| safely promotable production flow | 30.669 | measured, 11/11 matched |
| safely promotable production result | 236.242 | measured, 11/11 matched |
| lightweight witness record + final validation | ~18.179 end-to-end delta | measured 8-pair means |
| retention / root diagnostics / assembly plumbing | 5–15 | conservative implementation allowance |
| mismatch replay | 0 for Full-KG; unbounded by workload | authoritative fallback |

- conservative（gross - 45 ms safety allowance）：约 **222 ms**；
- plausible（measured witness + 5–15 ms plumbing）：约 **234–244 ms**；
- optimistic（witness representation interned，total overhead ~18–21 ms）：约 **246–249 ms**。

这些数字只移除 matched production function work，不把 formation 的约 256 ms
称为 removable。即使只考虑 dominant `main`，gross 仍为 265.561 ms。

## 32. GO / NO-GO for R2B

成功条件 A–M 均满足：authority census完成；capture有可维护 enforcement；无 raw
identity；final authority独立重查；flow/result/diagnostics/callEffects oracle green；
无未计 side effect；recursion/provisional fail closed；memory已估算且可设计 ceiling；
regression green；trace-off stable；plausible net >75 ms。

结论：**GO TO R2B**。

对六个关键问题的直接回答：

1. 每个 relevant pass-varying observation 都能 capture 或被证明 immutable 吗？
   **YES（当前 reachable Analyzer boundary，且有 interface/narrow-access enforcement）。**
2. 是否出现 witness match 但 artifact mismatch？**NO，0 cases。**
3. Full-KG 实际可 promotion functions？**11/11。**
4. 可安全 promotion 的 production work？**266.912 ms gross。**
5. promotion 仍值得 >=75 ms net 吗？**YES，plausible 234–244 ms。**
6. **GO TO R2B。**

## 33. Next gate

恰好一个下一 Gate：

**F7-4R2B — implement fail-closed authority-validated per-function artifact
promotion with memory ceiling and authoritative replay fallback.**

R2B 必须默认/可控地保留 production equivalence oracle，先实现 memory budget、
root-only program diagnostics 与 ordered flow assembly；任何 miss 运行当前完整
production path。RS-009 不与 R2B 混合。

## 34. Explicit non-actions

R2A 未跳过 production `Analyzer`，未使用 formation result 作为 compiler result，
未删除 production flow/result walk，未改变 contract formation、diagnostics、
readiness 或 semantic authority，未缓存 raw Frame/Value IDs，未实现 flow/QV/
RS-009/assignment/aggregate optimization，未建立 persistent semantic cache，未
push。

## 35. Final status

**MEASURED validation**：31-target matrix（原 30 targets + 新 oracle target）全
绿；新 target 23 assertions 全绿；standalone lit 发现 60 tests，56 passed、4
unsupported、0 failed。research disabled 和 oracle-shadow 两种模式下，valid
check、invalid check、Full-KG、aggregate、recursion 的 exit/output 均与 unset
reference byte-equal；`run` 仅归一化固有 execution-time 行后 byte-equal。

最终 source audit 结论：R2A 建立的是 observation evidence 与 differential proof
machinery，不是第二 semantic authority。最终 commit/WIP checksum/hash 由提交前
审计补入 Gate final report。
