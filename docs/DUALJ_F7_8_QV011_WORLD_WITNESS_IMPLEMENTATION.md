# DualJ F7-8R2：QV-011 aggregate-world witness 实现、默认启用与 F7 campaign 冻结

日期：2026-08-31

证据标签：**PROVEN** 表示由最终源码、Git 或结构不变量证明；**MEASURED**
表示已冻结或本次最终树取得的测量；**INFERENCE** 表示由已测事实推导；
**EXTRAPOLATED** 表示由已测 scaling 外推而非直接测量；**DEFERRED** 表示有意
不在本 Gate 打开。

## 1. Executive decision

**PROVEN + MEASURED — PASS + DEFAULT-ON GO + COMPLETE。**

F7-8R2 在 Frame 内维护一个 owner/context/authority/generation-bound 的
aggregate-world validation witness。生产 Copy 在 witness 精确匹配时直接消费已导出的
all-four-valid 事实；任何不匹配都 fail closed 到完整 oracle。最终 post-default targeted
matrix、动态 61-target regression、standalone lit 与 focused oracle smoke 全部通过。

```text
F7-8R2 = PASS + DEFAULT-ON GO + COMPLETE
F7 FRONTEND OPTIMIZATION CAMPAIGN = COMPLETE + FROZEN
NEXT DEVELOPMENT PHASE = Type-System Expansion
```

不存在 F7-9，也没有在本提交中实现任何新类型。

## 2. Git truth and commit contract

**PROVEN**：finalization 起点为：

```text
repository = /home/mingqi-zhang/dev/projects/DualJ
branch     = feat/dualj-0.0.3
start HEAD = 4b9efe0d9c8e6932373d70d0f987c1d7ef0c45e7
subject    = F7-8R1: study aggregate Copy revalidation
start HEAD^ = e1658bf959022af199f1e7999cb03c64cf7b4c31
index      = empty
```

本 Gate 要求单一新提交，subject 为：

```text
F7-8R2: derive aggregate validation from world witness
```

最终 hash 由 post-commit truth 记录，不在提交自身中预言。禁止 amend 与 push。

## 3. Frozen R1 and qualification basis

**PROVEN / MEASURED（冻结输入）**：R1 已证明 QV-011 是 production aggregate
Copy entry 的四级重复校验：authority、topology、type coherence、value coherence。
Full、aggregate-800 与 kg26x8 的 canonical Frame call sites 对 all-four-valid witness
完全 eligible，shadow/VERIFY mismatch 为 0。R2 没有重新设计 witness，也没有重新
打开 profiling、Full/aggregate A/B、kg26x8 或 scaling。

**MEASURED（冻结）**：pre-default full qualification 为动态 `61/61`
`check-dualj-*` PASS；standalone 为 60 discovered、56 passed、4 unsupported、
0 failed。其首次 sandbox run 在 0 tests executed 前受 Python forkserver/
multiprocessing `PermissionError` 阻断；permitted environment 的同一命令通过。

## 4. Rescue and protected WIP

**PROVEN**：rescue 位于：

```text
/home/mingqi-zhang/dev/tmp/dualj-f7-8r2-20260830T173425+0800
```

救援中的 NUL-safe path list 恰含 96 个 protected paths；finalization 开始时以完整
文本 SHA-256 manifest 对当前工作树精确重算，结果 `missing=0`、`mismatch=0`；
`protected-wip.tar` checksum 为 OK，索引中 protected staged paths 为 0。
`untracked-sha256.nul` 因宿主 `sha256sum` capability 为零长度，未被当作权威证据。

## 5. Exact problem

**PROVEN**：Frame-owned `values + aggregateGraph` 在 production result analysis 中由
少量受控 mutation path 维护，但每次 eligible Copy 仍从头执行四个 whole-world
validator。validator 结果没有因 Copy 本身改变；重复成本随 world 增长，并在
aggregate-heavy 与 kg workload 中成为 material hotspot。

## 6. Canonical four-oracle boundary

**PROVEN**：以下四个 oracle bodies 语义未改：

1. `isAggregateRegistryAuthoritativelyConsistent`；
2. `isAggregateRegistryWellFormed`；
3. `isAggregateRegistryTypeCoherent`；
4. `isAggregateValueRegistryCoherent`。

public `dualj::source::copyAggregateValue` 永远按冻结的 authority → topology → type →
value short-circuit chain 执行完整 oracle。malformed public/standalone input 不能提供
或消费 witness，也没有新的 public trust 参数。

## 7. One all-four witness

**PROVEN**：每个 concrete Frame 只有一个：

```text
AggregateWorldValidationWitness = Unknown | Valid
```

它表示四个 predicate 的统一 `{true,true,true,true}` 事实，不缓存单独 predicate bit，
不允许 partial-valid，不附着到 `ValueRecord`、aggregate、Copy result、callable artifact
或 storage。最终测试观测 `sizeof(AggregateWorldValidationWitness) == 48 B`。

## 8. Owner and Frame lifetime law

**PROVEN**：owner 是嵌入 Frame 的 `AggregateWorldOwnerIdentity` 地址。Frame 的 copy
constructor、copy assignment、move constructor、move assignment 全部 deleted；Frame
在 `analyzeFunction` 中构造一次，其 owner token 的地址覆盖 witness 与所有
`ConcreteIterationState` snapshot 的完整消费期。snapshot 仅保存 provenance pointer，
不拥有、复制或再造 owner。

## 9. Context, frozen authority, and domain law

**PROVEN**：permit 同时绑定 exact `SourceProgramTypeContext*`、其 immutable
`flowValidationAuthority().get()` 与 `context.identity().value()` authority domain。
三者任何一个不匹配都使 witness ineligible 并执行 public full oracle。空 world 只有在
nominal formation 成功且 frozen authority 非空时才可建立 Valid。

## 10. Exact input-span law

**PROVEN**：private permit 还绑定 `values.data()/size()` 与
`aggregateGraph.data()/size()`。消费时必须与当前 spans 完全一致；陈旧 pointer、size
或不同 world 均不能命中。这不是 `noalias` 或 storage-stability 保证，只是一次调用的
exact provenance firewall。

## 11. Generation law

**PROVEN**：每个 predicate-relevant mutation 严格执行：

```text
old witness -> Unknown -> generation + 1 -> publish complete delta
            -> only then re-establish Valid when locally proved
```

permit generation 必须等于当前 Frame generation。没有 wrap、rewind、跨 generation
重用或 optimistic validity window。

## 12. Exhaustion law

**PROVEN + MEASURED**：当 generation 已为 `UINT64_MAX` 时，下一次 mutation
把 Frame 标为 exhausted，witness 保持 Unknown，不执行 `max -> 0`。之后所有
VALIDATED/VERIFY Copy 均 fail closed 到完整 oracle。focused `max-1` seam 证明唯一
允许的 `max-1 -> max` 后，下一 transition saturation，hits=0、fallbacks=queries。

## 13. Save/restore fresh-generation law

**PROVEN + MEASURED**：save 记录 world、context、generation、exhaustion 与 witness
provenance。restore 是 live Frame 上的新 publication：先 invalidate/bump，再安装完整
saved world；只有 saved witness 对同一 owner/context/authority/domain 精确有效且 live
generation 成功前进时，才把证明翻译到新的 generation。restore 从不恢复旧 generation。
targeted production case观测 preserving restore，unknown restore 为 0。

## 14. Mutation-path closure

**PROVEN**：最终源码对全部 predicate-relevant `values`/`aggregateGraph` mutation
逐条审计：scalar append 使用 preserving helper；aggregate formation、construction
field Copy、field extraction Copy、return Copy、assignment Copy 与 parent publication
均在 atomic delta 前 invalidate/bump、完整 commit 后 re-establish；iteration restore
遵守 §13。没有旁路 mutation publication。

## 15. Private permit firewall

**PROVEN**：`AggregateWorldValidationPermit` 不可 default construct、copy 或 move；其
constructor 为 private，只 friend `FrameAggregateWorldValidationAccess`。该 access class
的定义仅存在于 `SourceResultProducer.cpp`。public API 无法伪造 permit；test 只可使
既有 private permit 的 owner/generation/context 坐标失配，以证明 fallback。

## 16. REFERENCE, VALIDATED, and VERIFY

**PROVEN**：

| environment | execution |
|---|---|
| unset / empty | VALIDATED |
| `reference` | REFERENCE |
| `validated` | VALIDATED |
| `verify` | VERIFY |
| any unknown spelling | REFERENCE |

REFERENCE 始终执行 public full chain。VALIDATED 仅在 exact permit match 时执行冻结的
post-validation Copy body，否则 full fallback。VERIFY 对 eligible call 独立执行全部四个
predicate（不 short-circuit）、逐 bit 比较并在 mismatch 时输出 provenance 后 abort；
noneligible call 是 fallback-only，不冒充 independent comparison。

## 17. Copy semantic boundary

**PROVEN**：优化只分离 registry validation 与原 post-validation Copy body。Copy 仍为
fresh `ValueInstanceId` law：fresh parent、递归 fresh children、每个 fresh identity 一个
`ValueRecord` delta、原 carrier ordering/cleanup/provenance 语义不变。没有引入 noalias、
storage、payload allocation 或 runtime representation 保证；Move 未改变。

## 18. F7-4 artifact-promotion boundary

**PROVEN + MEASURED**：witness 不进入 retained artifact 或 retention accounting，
不修改 promotion authority、64 MiB budget、replay 或 default。kg26x8 在所有 QV-011
mode 中保持：retained callables 10、budget drop 1、replay 1、production flow execution
1、production result execution 1、retained bytes 556436；witness retained-artifact delta
为 0。

## 19. Namespace boundary

**PROVEN**：私有实现统一位于
`dualj::source::aggregate_world_validation_detail`。最终修复没有引入 generic
`dualj::source::detail` 污染或与既有 source detail symbols 冲突。

## 20. Qualification instrumentation and driver

**PROVEN**：detail-only counters 区分 queries、witness checks/hits、fallbacks、
REFERENCE、VERIFY eligible executions、四 predicate comparisons、fallback-only、
mismatches、generation/restore transitions、origin 与 sizes。qualification driver 清除
继承的 `DUALJ_*`，同一 binary 串行执行，记录 binary/workload identity，并把 semantic
stderr 与 instrumentation records 分离。它不改变 production decision。

## 21. Same-binary semantic equivalence

**MEASURED（冻结最终 matched A/B）**：Full-KG 与 aggregate-800 的 REFERENCE /
VALIDATED 运行均保持 exit identical、stdout identical、semantic stderr identical。
VERIFY mismatch 为 0。不存在为了性能结果而归一化 semantic output 的步骤。

## 22. Full-KG matched A/B

**MEASURED**：同二进制 interleaved pre-default A/B：

```text
REFERENCE = 240.092 ms
VALIDATED = 211.011 ms
delta     = -29.080 ms
speedup   = 1.138x
hits/fallbacks = 196 / 0
```

这是 R2 的 matched baseline。不得与另一 batch/compiler state 的 338.747 ms 做严格
A/B，也没有制造 `338.747 -> 211.011 ms` 的 claim。

## 23. Aggregate-800 matched A/B

**MEASURED**：同二进制 interleaved pre-default A/B：

```text
REFERENCE = 787.032 ms
VALIDATED = 474.679 ms
delta     = -312.353 ms
speedup   = 1.658x
hits/fallbacks = 801 / 0
```

F7-8R0 的 995.199 ms 是更早 batch/compiler state 的冻结历史值，不是 R2 matched
REFERENCE baseline。最终结果不是预测的 595–605 ms，而是实测 474.679 ms。

## 24. QV-011 scaling

**MEASURED（冻结）**：authoritative Reference validator-time slope 为 `2.0422`；
VALIDATED witness-check slope 为 `0.9936`，`R²=0.999994`。eligible Copy-entry 的
authority/topology/type/value validator residual 分别为 `0/0/0/0`。

## 25. VERIFY workload accounting

**MEASURED（冻结）**：

| workload | eligible executions | predicate-bit comparisons | fallback-only | mismatch |
|---|---:|---:|---:|---:|
| Full-KG | 196 | 784 | 0 | 0 |
| aggregate-800 | 801 | 3204 | 0 | 0 |
| kg26x8 | 3332 | 13328 | 0 | 0 |

eligible execution 与 independent predicate-bit comparison 是两个不同计数；后一列严格
为前者的四倍。

## 26. Fallback overhead

**MEASURED（冻结）**：强制 Unknown、因而完整 fallback 的 matched overhead 为
Full `-0.85%`、aggregate `+0.54%`。两项均接受；fallback 保留 oracle，不是第二套
partial algorithm。

## 27. Detail instrumentation overhead

**MEASURED（冻结）**：VALIDATED detail instrumentation overhead 为 Full
`+3.49%`、aggregate `-2.02%`，均接受。生产 trace-off A/B 仍是 wall verdict 的
主要证据。

## 28. Exploratory kg26x8

**MEASURED（冻结 exploratory n=1，不升级为稳定统计）**：

```text
REFERENCE = 48.408 s
VALIDATED = 40.346 s
saving    = 8.062 s
percent   = 16.65%
speedup   = 1.200x
queries/hits/fallbacks = 3332 / 3332 / 0
```

origin 为 declaration initialization 3328、result return 4，其余全部 0。该 finalization
没有重跑 kg26x8。

## 29. Post-default targeted mode qualification

**MEASURED（最终树）**：aggregate-world witness test 在 unset 环境按 VALIDATED
通过并产生 witness hits、fallback=0、mismatch=0；explicit `reference` 与 `verify`
通过；unknown spelling 精确选择 REFERENCE。owner、generation、context fault、
FORCE_UNKNOWN、VERIFY fallback-only 与 exhaustion cases 由现有 `check-dualj-source-results`
target 覆盖。每次 focused run 均报告 `witness_bytes=48`。

## 30. Post-default 61-target regression

**MEASURED（最终树，权威 DEFAULT production test）**：从当前 Ninja build graph
动态枚举恰好 61 个唯一 `check-dualj-*` targets，在 `DUALJ_QV011_MODE` unset 下单次
执行，Ninja exit 0：

```text
61 / 61 PASS
```

没有从中断 transcript 推断 PASS；这是本次取得的可见最终结果。

## 31. Post-default standalone

**MEASURED（最终树）**：首次 sandbox run 在 test execution 前因 Python
forkserver `PermissionError: Operation not permitted` 失败。完全相同的 unset/default
命令在 permitted environment 重跑一次：

```text
Total Discovered Tests: 60
Passed:      56
Unsupported:  4
Failed:       0
```

没有修改 multiprocessing 或测试配置。

## 32. Final oracle smoke

**MEASURED（最终树）**：61-target suite 自然包含 focused witness target 与既有
aggregate validation equivalence target。后者通过 pinned 400 comparisons 与 deterministic
random 280,000 comparisons；public malformed API 仍走 full oracle，default VALIDATED
不能消费 malformed/stale permit，VERIFY mismatch 保持 0。没有为 count inflation 重跑
280,000 corpus。

## 33. Default-on decision

**PROVEN + MEASURED — GO**：unset→VALIDATED；explicit reference/validated/verify
保持；unknown→REFERENCE fail-safe。matched A/B、scaling、fallback overhead、detail
overhead、VERIFY、pre/post-default regression、standalone 与 oracle smoke 全绿，因此
default switch 保留，不需要回退为 opt-in。

## 34. Historical Full-KG chronology

以下来自不同 campaign/batch，只有各自标注的同协议比较才是严格 A/B：

- **MEASURED（F7 baseline）**：同一 tracked Full-KG source 为 18.83 s。
- **MEASURED（post-F7-3）**：同一 source 约 0.80 s，证明 aggregate/world validator
  asymptotic repair 的主收益；另一个 harness 后续约 0.59 s。
- **MEASURED（F7-8R0 historical）**：338.747 ms，来自更早 batch/compiler state。
- **MEASURED（F7-8R2 matched）**：240.092 ms REFERENCE → 211.011 ms VALIDATED。

不存在对 338.747 ms 的 fabricated strict comparison。

## 35. Historical aggregate chronology

- **MEASURED（earliest F7-2）**：Cell-400 为 5.963 s；scaling 约
  `N^2.8` 到 `N^3`。
- **EXTRAPOLATED, NOT MEASURED**：由上述 Cell-400 与 scaling 推出 Cell-800
  约 40–50 s。
- **MEASURED（post-F7-3 reconstructed Cell-800）**：约 1.9 s。
- **MEASURED（later class）**：约 1.0 s class；F7-8R0 冻结值 995.199 ms 属于
  更早 batch/compiler state。
- **MEASURED（F7-8R2 matched current）**：787.032 ms REFERENCE →
  474.679 ms VALIDATED。

因此不得把早期外推端点与当前约 475 ms 结果描述为直接 measured pair；40–50 s
class 是 extrapolation，不是 Cell-800 直接测量。

## 36. F7 campaign ledger

| Gate | problem | evidence | mechanism | performance impact | proof boundary | status |
|---|---|---|---|---|---|---|
| F7-3 | aggregate/world validators 的 pathological scaling | oracle differential、ladder 与同源 Full-KG | O(S log S)-class validators、shared validation scratch | Full-KG 18.83 s → 0.80 s；reconstructed Cell-800 约 1.9 s | predicate exact equivalence；不改变 Copy/storage | COMPLETE |
| F7-4 | contract formation 后 production 重复 flow/result semantic analysis | authority witness、promotion/REFERENCE/VERIFY、budget/replay tests | final-authority-validated whole-function artifact promotion；miss/budget→replay | Full probe约 0.61 s → 0.31 s（1.97x）；default promotion 后保留 fail-closed replay | artifact/authority exact；retained-byte accounting 不是 RSS hard cap | COMPLETE + DEFAULT-ON |
| F7-5 | scalar overwrite registry lookup 是否值得索引 | 77,142 shadow comparisons、scaling、exact timer | 只研究 Frame-owned dense ordinal table，未生产实现 | Full exact scan 0.829 ms、plausible net约0.40 ms | RS-009 only；不泛化到其他 scans | COMPLETE + NO-GO |
| F7-6 | flow environment well-formedness 被重复重算 | corpus、VERIFY recomputation、cross-authority tests | frozen-authority validated-at-construction certificate；Unknown fallback | fdtd -83.883%、branchloop800 -63.204%；Full无回归 | canonical stored fact、arena/authority bound；public/standalone fail closed | COMPLETE + DEFAULT-ON |
| F7-7 | 同一 immutable state 的 scope projection 重做 materialization/drop/repair | 264-program corpus、mode matrix、projection scaling | same arena + exact same StateID no-op early return | fdtd 3.805x、branch800 3.054x；Full 1.024x | identity case only；其他 geometry 走原 oracle | COMPLETE + DEFAULT-ON |
| F7-8 | Frame aggregate world 每次 Copy 重跑四 validator | R1 shadow、matched A/B、VERIFY、scaling、post-default qualification | Frame-owned generation-bound all-four aggregate-world witness | Full 1.138x、aggregate 1.658x、kg exploratory 1.200x | private exact permit；public full oracle；no partial cache | COMPLETE + DEFAULT-ON |

## 37. F7-3 proof boundary and status

**PROVEN / MEASURED**：F7-3 修复 aggregate/world validation 的 asymptotic behavior，
以 frozen oracle differential 保持 predicate 等价。它没有授予后续 Copy 绕过 oracle 的
权限；F7-8 的 world witness 是独立、generation-bound 的 derived evidence。状态：
**COMPLETE**。

## 38. F7-4 proof boundary and status

**PROVEN / MEASURED**：F7-4 删除 authority-equivalent duplicate semantic analysis，
仅 promotion 完整 validated artifact；任何 witness/budget miss 都 authoritative replay。
F7-8 witness 不进入 promotion artifact。状态：**COMPLETE + DEFAULT-ON**。

## 39. F7-5 proof boundary and status

**MEASURED**：RS-009 的 O(A·V) 形态存在，但绝对成本远低于 Gate threshold；历史粗
assignment attribution 高估两个数量级。未实现索引。状态：**COMPLETE + NO-GO**。

## 40. F7-6 proof boundary and status

**PROVEN / MEASURED**：certificate 只证明 immutable arena state 在 frozen authority
下的 canonical well-formedness；Unknown/incompatible 必须 full recompute，Invalid 是
canonical false。状态：**COMPLETE + DEFAULT-ON**。

## 41. F7-7 proof boundary and status

**PROVEN / MEASURED**：只有 same arena + same immutable StateID 可命中；没有 prefix、
semantic equality 或 guessed drop geometry 扩张。其他 case 保留 materialization、repair、
cleanup 与 diagnostics oracle。状态：**COMPLETE + DEFAULT-ON**。

## 42. F7-8 proof boundary and status

**PROVEN / MEASURED**：只对 canonical Frame-owned world 的 exact all-four-valid state
签发 private permit；world、owner、context/authority/domain、generation 或 spans 任何
不精确即 fallback。状态：**PASS + DEFAULT-ON GO + COMPLETE**。

## 43. Intentionally deferred performance work

**DEFERRED**：

- LS-007/008 field parent/child whole-world lookup scans；
- NEW-CR-001 / LM-002 concrete iteration Frame save/restore；
- ordinary AST/result walks；
- mandatory materialization/commit；
- narrow small scans。

这些项目没有被打开为新 Gates。现有证据显示其覆盖窄、plausible saving 小、属于必要
工作或需要更高 proof/memory/lifetime 成本；没有当前证据支持继续 frontend
optimization campaign。

## 44. Reopen rule

**PROVEN policy**：仅在以下任一条件出现时重新评估 frontend performance：

1. correctness regression；
2. 新的 material workload；
3. language evolution 改变 economics；
4. 出现 materially larger hotspot。

不得仅因候选仍存在而自动创建 F7-9。

## 45. Next development phase

```text
NEXT DEVELOPMENT PHASE: Type-System Expansion
```

本提交不实现 `Int8/16/32`、任何 `UInt*`、`Float32`、`Char`、`Enum` 或 `Array`；
只记录 phase handoff。

## 46. Final file scope

**PROVEN**：legitimate R2 scope 仅含 witness production implementation、qualification
instrumentation、qualification driver、tests、CMake test registration 与本文档。没有
unrelated language work、runtime/HPC work、promotion redesign、new architecture 或新类型。

## 47. Explicit non-actions

**PROVEN**：finalization 没有 profiling，没有重跑 Full/aggregate A/B、kg26x8 或
scaling，没有重新设计 witness，没有增加 architecture，没有启动 F7-9，没有实现类型，
没有修改 protected WIP，没有 amend，也没有 push。

## 48. Final status

**PASS + DEFAULT-ON GO + COMPLETE。** Frame owner/context/authority/generation-bound
witness 是 derived evidence；public Copy 与所有 mismatch 仍由完整四-oracle chain 决定。
post-default 61/61 与 standalone 56/4/0 已取得权威证据。

```text
F7-8R2 = PASS + DEFAULT-ON GO + COMPLETE
F7 FRONTEND OPTIMIZATION CAMPAIGN = COMPLETE + FROZEN
NEXT DEVELOPMENT PHASE = Type-System Expansion
NO F7-9
NO PUSH
```
