# DualJ F7-4R2B — Authority-Validated Artifact Promotion

## 1. Executive decision

**PASS + KEEP OPT-IN.**

**PROVEN**：在最终树上，authority-validated per-function flow/result artifact
promotion 已实现并以 fail-closed 方式工作：只有 witness 与最终 authority 匹配、
owning artifact 完整保留、且 retention accounting budget 允许的 candidate 才会被
promote；其余一律回退到 authoritative replay，程序输出与 reference 完全一致。

**MEASURED**：Full-KG probe（`examples/fullkg_probe_6x4.duj`，11 functions）在
`promotion` 模式下 11/11 promote，production flow/result function executions 均
为 0；同机同二进制 interleaved A/B 测得 wall median **0.61 s → 0.31 s**（净省约
300 ms，约 **49.2%**，约 **1.97x**）。

**MEASURED（控制负载）**：aggregate-800 1.83 s → 0.93 s；heat 0.06 s → 0.04 s；
scalar-call-800 0.03 s → 0.02 s。

默认执行模式保持 REFERENCE（opt-in）；唯一建议的下一 Gate 为
**F7-4R2C — default-enable/freeze authority-validated artifact promotion**。

## 2. Git truth

**PROVEN**：

```text
repository: /home/mingqi-zhang/dev/projects/DualJ
branch:     feat/dualj-0.0.3
start HEAD: dcdd087baf1c501b73c5794cfce07211a5d4c9db
            (F7-4R2A: prove artifact promotion eligibility)
parent:     d4657535a4938487c7e35f84960e41413effa520
            (F7-4R1: study contract production reuse)
```

R2B rescue（起点快照，tracked diff 为空时取得）：

```text
/home/mingqi-zhang/dev/tmp/dualj-f7-4r2b-20260826-201710
```

## 3. Frozen R2A proof basis

**PROVEN（frozen，来自 F7-4R2A）**：

- formation `Analyzer` 可观察到的所有 pass-varying semantic authority read 均被
  authority observation witness 捕获；`Analyzer` 不保存开放式
  `SourceSemanticAuthorities` bag。
- Full-KG 11/11 functions 满足 ordered witness validation、normalized flow、
  normalized result、diagnostics 与 `callEffects` 等价；
  `WitnessMatch && !ArtifactEquivalent` 为 0；可组合 production flow 为 11/11。
- 对应 production reference work 为 266.912 ms gross；轻量 witness 增量约
  18.179 ms / +3.335%；结构性 retained estimate 为 7,034,669 bytes；plausible
  net 约 234–244 ms，高于 75 ms 门槛。

R2B 不重新打开 R2A 结论；R2B 只在其之上做真实 promotion。

## 4. Interruption / finalization note

**PROVEN**：R2B 主体实现与大部分验证在中断前完成（credits 耗尽）。中断点之后存在
一笔尚未验证的最终小改动：在
`lib/DualJ/Source/SourceCallableContractFormation.cpp` 与
`lib/DualJ/Source/SourceProgramReadiness.cpp` 中，把 R2A
report/evaluation 的执行条件从「`promotionResearch != nullptr`（且 mode 非
Disabled）」收紧为额外要求 `executionMode == Reference`（2 files，+6/-2），防止
R2A 评估机器在 R2B promotion/verify 执行中运行。

本次 finalization 对该改动做了源码审计（见 §6 与 §8）并在**精确最终树**上做了
最小重验证（见 §25–§29）；没有重启 Gate，没有重做架构研究，没有无必要地重跑完整
性能 campaign（见 §30 的处置说明）。

## 5. Safety / WIP

**PROVEN**：rescue 保存了 HEAD/branch/parent/status、tracked/cached diff、log、
worktree list、完整 untracked set、**95 个 protected-untracked SHA-256** 以及
只读 tar archive。

**PROVEN（finalization 时复核）**：以 rescue 的 SHA-256 清单为权威对当前工作树
逐一校验，**95/95 全部一致**；R2B 全过程未修改、删除、移动、重命名、stage 或
commit 任何 protected untracked WIP。

## 6. Promotion architecture

**PROVEN（代码路径）**：

1. contract formation 阶段为每个 function 建立 `SourcePromotionCandidate`，录制
   authority observation witness，并在 formation 到达 `Complete` 后由
   `retainOwningArtifacts` 把 owning flow/result artifact `std::move` 进
   candidate（所有权转移，受 budget 约束，见 §11）。
2. production assembly 之前，
   `produceSourceProgramWithArtifactPromotion`
   （`lib/DualJ/Source/SourceArtifactPromotionOracle.cpp`）先以最终 authority
   运行 `validateSourcePromotionCandidates`（final-authority validation）。
3. 通过验证且 eligible 的 candidate 在 assembly 中被 promote（见 §13/§15）；
   否则 replay（见 §7）。

## 7. Reference / replay architecture

**PROVEN**：REFERENCE 模式（默认）直接走既有
`detail::analyzeDualJSourceResultsImpl`，与 R2A 之前的行为一致。PROMOTION/VERIFY
模式下，任何未通过 validation 的 candidate 都在 assembly 中逐 root 回退到
authoritative replay（flow 走 `analyzeSourceFunctionControlFlowImpl`，result 走
`analyzeFunction`），replay 次数计入 `replayedFunctions` 与
`productionFlowFunctionExecutions` / `productionResultFunctionExecutions`。

**PROVEN**：witness miss → authoritative replay 在单元测试（witness-miss mixed
用例）与 CLI（§16）上均被证明；没有任何 witness miss 未 replay。

## 8. REFERENCE / PROMOTION / VERIFY modes

**PROVEN**：执行模式由环境变量 `DUALJ_F7_R2B` 选择：

- 未设置 / 其他值 → **Reference**（默认，零行为变化）；
- `promotion` → **Promotion**：validate 后 promote/replay；
- `verify` → **Verify**：在 Promotion 结果之外另跑完整 reference，并做
  normalized 全量比较（见 §24）。

报告由 `DUALJ_F7_R2B_REPORT` 显式开启（`stderr` 或文件路径）；未设置时不产生任何
研究输出（**PROVEN**：`emitSourcePromotionExecutionReport` 首行即返回）。

R2A differential-oracle 评估（`evaluateSourcePromotionCandidates` 及其报告）仅在
`mode != Disabled && executionMode == Reference` 时运行——这正是中断前最终
+6/-2 guard 的语义；finalization 源码审计确认该 guard：

- A. 只阻止 legacy R2A candidate evaluation/reporting 在 R2B PROMOTION/VERIFY
  激活时执行——**成立**；
- B. 不改变 witness recording、final-authority validation、promote
  eligibility、promoted artifact ownership、replay、root diagnostics、下游
  readiness——**成立**（这些路径均不经过该 guard）；
- C. REFERENCE + 显式 R2A research mode 保持可用——**成立**，并由
  `check-dualj-authority-witness-promotion-oracle`（23 assertions，最终树
  PASS）证明；
- D. R2B 正常输出在无显式 report sink 时无研究报告——**成立**（见上）。

## 9. Fast eligibility

**PROVEN**：`validateSourcePromotionCandidates` 对每个 candidate 计算
`witnessMatch` 与 `promoteEligible`，并在 miss 时记录确定性 `fastMissReasons`
（首条进入报告）。eligibility 的合取条件为：

```text
witnessMatch && retentionAvailable
&& formationFlow.has_value() && formationResult.has_value()
```

`witnessMatch` 要求：witness 无 unsupported dependency、formation 到达
`Complete`、retention 可用、function 是 authoritative production root、root 不含
嵌套 callable result 入口、syntax completeness 与 lineage mode
（type-context / construction-authority presence）一致，且逐条
`validateObservation` 通过最终 authority。

## 10. Candidate ownership / lifetime

**PROVEN**：candidate 拥有其 promoted artifact 的唯一所有权：formation 时
`std::move` 进 candidate；assembly 时命中即 `std::move` 进 program 结果并立即
`reset()`，每个 artifact 恰好移动一次、只被消费一次。budget miss 时释放重内存的
ordered evidence（witness observations），仅保留确定性 miss 记录。

## 11. Retention accounting budget

**PROVEN（语义）**：每个 candidate 的保留成本按
`witnessBytes + retainedFlowBytes + retainedResultBytes`（结构性估算）计入；
仅当 `required <= budget && accounted <= budget - required` 时保留，否则
`droppedByBudget = true`、`candidatesDroppedByBudget++`、确定性 miss。budget 由
`DUALJ_F7_R2B_BUDGET_BYTES` 设置，默认 64 MiB；REFERENCE 模式下 budget 视为无
界（研究用）。非法 budget 字符串解析失败时 fail closed 为 0（全部 replay）。

## 12. NOT a proven RSS hard ceiling

**Explicit statement**：retention accounting 是对 retained artifact 字节数的
**确定性结构性估算**（MEASURED as computed by the estimators），用于可复现的
promote/replay 决策。它**不是**经过验证的 RSS 硬上限：未做任何 RSS 对照测量，
估算不含 allocator 行为、碎片或进程其余部分。任何「内存封顶」主张都是
**HYPOTHESIS**，需要独立 Gate 验证。

## 13. Ordered flow assembly

**PROVEN**：flow 组装按 `parsed.roots` 顺序逐 root 进行：命中则把 candidate 的
`formationFlow` 移动进 `controlFlow.functions`，miss 则现场 replay；程序顺序即
root 顺序，promotion 不改变次序。

## 14. Root-only diagnostic preservation

**PROVEN**：root-only diagnostics 路径（`diagnoseOutsideCallable`）在任何模式下
都对每个非 function root 完整运行；promotion 激活时仅额外计时
（`rootOnlyDiagnosticsNs`）。诊断等价性被单元测试断言（root-only diagnostic
用例，reference 等价且诊断保留）并被 CLI invalid 用例证明：exit code 相同
（4/4），stdout/stderr 逐字节相等（§26/§29）。

## 15. Result assembly

**PROVEN**：result 组装经 `analyzeFunctionOrPromote`：candidate eligible 且
`flowPromoted` 且 `formationResult` 存在 → promote（`promotedFunctions++`）；
否则 → replay（`replayedFunctions++`，
`productionResultFunctionExecutions++`）。嵌套 function 节点与
outside-callable 诊断路径同样经由该入口，行为一致。

## 16. Mixed promotion/replay

**PROVEN**：CLI 混合用例（`/tmp/r2b-mixed.duj`：`caller` 对 `callee` 形成
demand-before-Complete）在最终树上：`callee` promote（hit），`caller` witness
miss（`formation did not reach Complete`）并 replay；程序输出与 reference 逐字节
相等（exit 4/4，stdout/stderr equal）。单元测试中 mixed demand-before-Complete
用例同样证明只有 miss 被 replay。

## 17. Downstream derivation

**PROVEN**：下游（`analyzeDualJSourceProgram` 与
`analyzeDualJSourceProgramSemantics`）统一调用
`produceSourceProgramWithArtifactPromotion`，readiness/语义路径与 contract
路径使用同一 promotion 入口；下游派生（program semantics、readiness）因此消费
同一份 promoted/replayed program 结果。

## 18. callEffects / readiness

**PROVEN**：VERIFY 的 normalized 比较覆盖 `callEffects`
（`sameNormalizedResult` 含 callEffects 等价判定），47/47 用例无 mismatch
（§25）。readiness 等价由 `check-dualj-artifact-promotion` 内 readiness 断言
（reference/promotion readiness 诊断逐条一致）与
`check-dualj-source-program-readiness` 等回归目标保持。

## 19. Recursion / provisional / error behavior

**PROVEN（fail closed）**：递归用例（`/tmp/r2b-recursion.duj`）在 reference 与
promotion 下 exit code 相同（9/9）、stdout/stderr 逐字节相等——递归/provisional
contract 不 promote，回退 replay。cyclic contract demand 下 formation 不到达
`Complete` → witness miss → replay（§9 条件）。VERIFY 中任何 normalized 差异都
导致报告 + `std::logic_error` 抛出（fail loud，不静默）。

## 20. Zero-budget behavior

**PROVEN（最终树）**：`DUALJ_F7_R2B=promotion` +
`DUALJ_F7_R2B_BUDGET_BYTES=0` 运行 Full-KG probe：`promoted=0`,
`replayed=11`, `budget_dropped=11`,
`production_flow_executions=11`, `production_result_executions=11`，输出与
reference 逐字节相等。零预算 = 纯 reference 行为加确定性 miss 记账。

## 21. Partial-budget behavior

**PROVEN**：单元测试证明 partial budget 下按确定性前缀保留（accounting 顺序即
candidate 顺序）：预算内的 promote、超预算的 replay，结果与 reference 等价。大
网格 Full-KG（26x8）在默认 64 MiB 下自然出现同类混合：`main`（22120 条
observation）确定性 budget miss 并 replay，其余 10/11 promote，VERIFY
mismatch 为 0。

## 22. Full-KG hit table

**MEASURED（最终树，`examples/fullkg_probe_6x4.duj`，VERIFY）**：

| function | observations | accounted bytes | eligible | promoted |
|---|---|---|---|---|
| zeroCell | 0 | 7,423 | yes | flow+result |
| density | 18 | 31,408 | yes | flow+result |
| addScaled | 38 | 66,706 | yes | flow+result |
| rk4Combine | 92 | 143,812 | yes | flow+result |
| kgRhs | 66 | 138,444 | yes | flow+result |
| chargeUp | 12 | 18,613 | yes | flow+result |
| chargeDown | 12 | 18,613 | yes | flow+result |
| spatialDiff2 | 20 | 40,977 | yes | flow+result |
| localEnergy | 62 | 82,950 | yes | flow+result |
| absFloat | 2 | 5,344 | yes | flow+result |
| main | 2,300 | 7,295,467 | yes | flow+result |

汇总：`retained=11 witness_matches=11 promoted=11 replayed=0
production_flow_executions=0 production_result_executions=0
verify_comparisons=1 verify_mismatches=0`；peak accounted 7,849,757 bytes。

## 23. Control workload hit table

**MEASURED（VERIFY corpus，中断前运行；最终 guard 不影响该路径，见 §30）**：

| workload | functions | promoted | replayed | production executions |
|---|---|---|---|---|
| fullkg_probe_6x4 | 11 | 11 | 0 | 0 / 0 |
| heat_zero_step_scalar_24x24 | 2 | 2 | 0 | 0 / 0 |
| scalar_calls_800 | 2 | 2 | 0 | 0 / 0 |
| cell_calls_800 (aggregate-800) | 2 | 2 | 0 | 0 / 0 |

43 个 fixture 用例同样全部 VERIFY 通过（合计 47 例，§25）。

## 24. VERIFY oracle

**PROVEN**：VERIFY 模式对同一份输入分别产生 promotion 结果与完整 reference
结果，并做 normalized 全量比较：syntax diagnostics、program
diagnostics、lexical diagnostics、whole-program flow（normalized）、function
results（normalized，含 diagnostics 与 `callEffects` 等价）、program success
disposition。任一差异 → 记录 mismatch reasons、emit 报告、抛出
`std::logic_error`（fail loud）。

## 25. 47-case VERIFY result

**MEASURED（中断前）**：43 个 source fixture + 4 个性能 workload 共 **47 次
VERIFY 执行，`verify_comparisons=47`，`verify_mismatches=0`**（证据：
`/tmp/dualj-f7-4r2b-verify-corpus-results.tsv` 与
`/tmp/dualj-f7-4r2b-verify-corpus-report.log`）。

**MEASURED（最终树，post-final-edit）**：Full-KG probe VERIFY 重跑：
`verify_comparisons=1 verify_mismatches=0`，输出与 reference 逐字节相等。

## 26. Program-level differential results

**MEASURED**：output stability 套件（8 例：valid / invalid / run / fullkg /
aggregate / recursion / mixed / zero_budget）对 reference 与 promotion 的 exit
code、stdout、stderr 做逐字节比较（run 例对执行时间做归一化）：中断前 **8/8
全等**；最终树上重跑同样 **8/8 全等**（§29）。

## 27. Regression evidence

**MEASURED（pre-final-edit）**：32-target 回归矩阵在中断前通过。

**MEASURED（post-final-edit，最终树）**：对最终树运行了全部 `check-dualj-*`
目标（61 个，32-target 矩阵的超集），全部 PASS；其中直接相关目标包括
`check-dualj-artifact-promotion`（25 assertions）、
`check-dualj-authority-witness-promotion-oracle`（23 assertions）、
`check-dualj-callable-contract-formation`、`check-dualj-source-results`、
`check-dualj-source-program-readiness`、`check-dualj-source-control-flow`。

（32-target 矩阵的原始运行为 pre-final-guard；最终树结论以本次 61 目标超集运行
为准。）

## 28. Standalone lit

**MEASURED（pre-final-edit）**：standalone lit：56 passed / 4 unsupported / 0
failed。

**MEASURED（post-final-edit，最终树）**：standalone lit 在最终树上重跑：
56 passed / 4 unsupported / 0 failed。

## 29. Output stability

**MEASURED（post-final-edit，最终树）**：

```text
valid        ref_exit=0  promotion_exit=0  stdout_equal=1 stderr_equal=1
invalid      ref_exit=4  promotion_exit=4  stdout_equal=1 stderr_equal=1
run          ref_exit=0  promotion_exit=0  stdout_equal=1 stderr_equal=1
fullkg       ref_exit=0  promotion_exit=0  stdout_equal=1 stderr_equal=1
aggregate    ref_exit=0  promotion_exit=0  stdout_equal=1 stderr_equal=1
recursion    ref_exit=9  promotion_exit=9  stdout_equal=1 stderr_equal=1
mixed        ref_exit=4  promotion_exit=4  stdout_equal=1 stderr_equal=1
zero_budget  ref_exit=0  promotion_exit=0  stdout_equal=1 stderr_equal=1
```

`git diff --check`：clean。

## 30. Performance methodology

**MEASURED**：同机、同二进制（`build-release-f73i1/bin/dualj`，Release）、
interleaved A/B，每 workload 7 对 reference/promotion（`dualj check`，
`/usr/bin/time` 记录 wall/user/sys），脚本
`/tmp/dualj-f7-4r2b-ab.sh`，原始数据 `/tmp/dualj-f7-4r2b-ab.tsv`。

**最终 guard 的处置（INFERENCE，附 PROVEN 依据）**：性能 campaign 运行于最终
+6/-2 guard 之前。源码审计（§8）证明该 guard 仅包裹 R2A
evaluation/reporting 调用；R2A research mode 未设置时两个版本在
promotion/verify 快路径上执行相同指令序列（guard 条件在两种版本中均为假）。
因此不重跑完整 campaign，保留既有测量作为 Gate 性能证据。

## 31. Reference vs promotion A/B

**MEASURED（7 对 interleaved，wall 秒）**：

| workload | reference median | promotion median |
|---|---|---|
| fullkg_probe_6x4 | 0.61 | 0.31 |
| aggregate-800 | 1.83 | 0.93 |
| heat (zero-step 24x24) | 0.06 | 0.04 |
| scalar-call-800 | 0.03 | 0.02 |

## 32. Full-KG actual speedup

**MEASURED**：Full-KG probe wall median 0.61 s → 0.31 s，净省约 **300 ms**
（约 **49.2%** reduction，约 **1.97x**）。单次内部计时分解（中断前记录）：
reference 合计 642.0 ms vs promotion 合计 334.1 ms，省 307.9 ms，与 wall 测量
一致。该结果落在 R2A plausible net 区间（234–244 ms + 余量）之上，经济性成立。

## 33. Memory / accounting result

**MEASURED**：Full-KG probe peak accounted retained = **7,849,757 bytes**
（11 candidates），与 R2A 结构性估算（7,034,669 bytes）同一量级；budget 记账
单调、确定性，peak 跟踪正确，budget miss 路径确定性地释放重证据并保留 miss
记录。

**UNKNOWN / NOT PROVEN**：真实 RSS 变化（见 §12——accounting 不是 RSS 上限）。

## 34. Remaining risks

- **UNKNOWN**：真实 RSS/堆效应未测量；accounting 估算可能偏离实际占用。
- **INFERENCE**：promotion 正确性证据集中在 11-function Full-KG probe、4 个
  性能 workload 与 43 个 fixture；更大语料下的 miss 分布未系统刻画。
- **PROVEN 但需注意**：`promotedGrossFormationEstimatedSavingNs` 依赖可选计时
  输入，在当前构建下报告为 0；它仅是报告字段，不影响 promote/replay 决策与
  正确性。
- 大 witness（如 26x8 的 `main`，22120 条 observation）在默认预算下确定性
  miss——行为正确（replay），但默认 64 MiB 预算对超大 function 偏紧。

## 35. Default-on decision

**KEEP OPT-IN。** 默认执行模式保持 REFERENCE；`DUALJ_F7_R2B=promotion|verify`
显式启用。

- 实现正确性：**PROVEN**（§20–§29）。
- 经济性：**MEASURED** 成功（§31–§32）。
- default-on 就绪度：**HYPOTHESIS**——正确性与经济性证据充分，但 RSS 效应
  未测量（§33）、语料覆盖有限（§34），不足以在本 Gate 内冻结默认行为。

## 36. Next gate

**F7-4R2C — default-enable/freeze authority-validated artifact promotion**：
评估并（若通过）冻结 promotion 为默认执行模式，含 RSS 对照测量与更大语料的
miss 分布刻画。

## 37. Explicit non-actions

- 未重启 F7-4R2B，未重做架构研究。
- 未触碰任何 protected untracked WIP（95/95 SHA-256 不变）。
- 未切换默认执行模式。
- 未做任何 RS-009 / QV / root-level semantic bug 工作。
- 未重跑完整性能 campaign（依据 §30 的审计结论）。
- 未 push；未做 `git add .` / `git add -A`；恰好一个 commit，逐路径 stage。

## 38. Final status

**PASS + KEEP OPT-IN.** F7-4R2B 完成：authority-validated artifact promotion
实现正确（fail-closed、VERIFY 0 mismatch、输出稳定）、性能收益 MEASURED 成立
（Full-KG ~1.97x / ~300 ms），默认保持 opt-in，下一 Gate 为 F7-4R2C。
