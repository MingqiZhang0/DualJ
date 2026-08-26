# DualJ F7-4R2C — Default-Enable & Freeze Authority-Validated Artifact Promotion

证据标签：**PROVEN**（源码/Git 事实）/ **MEASURED**（本 Gate 归档测量）/
**INFERENCE**（由实测推导）/ **HYPOTHESIS**（待证假设）/ **UNKNOWN**。

## 1. Executive decision

**GO — DEFAULT-ON GO。**

authority-validated artifact promotion 现在是默认执行路径：

```text
unset / AUTO  ->  validate -> promote / replay-on-miss   (DEFAULT)
reference     ->  完整原始 production 分析               (永久可强制)
verify        ->  AUTO + 独立 REFERENCE + 差分比较        (回归可用)
```

**MEASURED 摘要**：扩展语料 179 输入 + 320 个确定性生成程序共 **499 次 VERIFY
执行，0 mismatch**；valid 语料 promotion rate **98.2%**；Full-KG probe 同批
interleaved A/B **0.61 s → 0.32 s（净省 ~290 ms，1.91x）**；ΔRSS 全部负载
+8%~+15%（数 MB 级）；miss-heavy / 零预算最坏开销 **+1.6%**；61/61 回归目标
与 standalone lit（56/4/0）在默认启用后的最终树上全绿。

## 2. Git truth

**PROVEN**：

```text
repository: /home/mingqi-zhang/dev/projects/DualJ
branch:     feat/dualj-0.0.3
start HEAD: acb4cb23d4dcf5098499c440b5dff2c27de290c2
            (F7-4R2B: promote authority-validated function artifacts)
rescue:     /home/mingqi-zhang/dev/tmp/dualj-f7-4r2c-20260826-211024
```

起点 tracked/cached diff 为空；rescue 含 HEAD/parent/branch/status/diff/log/
worktree 快照、95 个 protected untracked 文件清单与 SHA-256、只读 tar 归档；
`evidence/` 子目录归档了本 Gate 全部测量脚本与原始 TSV/log。

## 3. Frozen R2B basis

**PROVEN（frozen）**：F7-4R2B 结论 PASS + KEEP OPT-IN。12 条冻结实现法则
（单一 contract 权威、witness 仅证据、final-authority validation、miss→replay、
budget 穷尽→replay 而非编译失败、禁 raw Frame/ValueInstanceId 复用、整函数
artifact 为 promotion 单位、REFERENCE 独立可执行、VERIFY 差分、root-only 诊断
保留、下游派生保留）在 R2C 未被重新打开；源码审计未发现正确性缺陷（§6）。

R2B 冻结证据：Full-KG probe 11/11 promoted、production flow/result executions
0/0、verify_mismatches=0；wall 0.61→0.31 s；47-case VERIFY 0 mismatch。

## 4. Safety / WIP

**PROVEN**：95 个 protected untracked WIP 全程未修改/删除/移动/重命名/stage/
commit；最终以 rescue SHA-256 清单逐一复核 **95/95 一致**（§35）。R2C 唯一改动
的未跟踪文件是 `unittests/DualJ/Source/ArtifactPromotionTest.cpp`（R2B 已提交，
本次为 tracked 修改）——它不在 protected 集合内。

## 5. Qualification methodology

- 二进制：`build-release-f73i1`（Release，gcc 15.2.0，Ninja）；性能/RSS 全部
  同批 interleaved，禁止跨批比较。
- RSS：`/usr/bin/time -v` 的 Maximum resident set size；每负载 × 3 模式交错，
  fullkg/heat/scalar800/aggregate800 各 5 次，kg26x8 各 3 次；报告中位与
  min/max，不声称字节级精度。
- 语料：仓库内 173 个既有 `.duj`（只读）+ 6 个外部/构造负载 = **179 输入**；
  另有固定种子（20260826）生成器产出 **320 个小程序**。
- 每个语料输入跑 REFERENCE / PROMOTION / VERIFY 三模式，比较 exit/stdout/
  stderr，收集 promotion 报告计数。
- 原始数据：`rescue/evidence/`（r2c-rss.tsv、r2c-budget-sweep.tsv、
  r2c-corpus-results.tsv、r2c-gen-results.tsv、r2c-missheavy.tsv、r2c-perf.tsv
  等）。

## 6. Frozen semantic invariants（源码 freeze 审计）

**PROVEN（最终树源码逐条审计）**：

| 不变量 | 依据 | 结论 |
|---|---|---|
| 无 witnessMatch 不 promote | `promoteEligible = witnessMatch && retentionAvailable && artifacts`；assembly 双重检查 | 成立 |
| 无 witness miss 不 replay | `analyzeFunctionOrPromote` else 分支必走 `analyzeFunction` 并计数 | 成立 |
| 无 budget miss 不 replay | budget miss → `retentionAvailable=false` → witnessMatch=false → replay | 成立 |
| 无 raw Frame 跨 pass 关系 | 仅整份 `SourceControlFlowFunctionResult`/`SourceFunctionResultAnalysis` 移动 | 成立 |
| 无 raw ValueInstanceId 身份假设 | VERIFY normalizer 使用 two-world bijection；无 ID remap | 成立 |
| 无 production semantic side cache | candidate 仅存于 promotionResearch state，只被 assembly 消费 | 成立 |
| 诊断权威不变 | `diagnoseOutsideCallable` 无条件运行；VERIFY 逐条比较诊断 | 成立 |
| readiness 权威不变 | 下游派生消费同一 program 结果；等价性有测试断言 | 成立 |
| REFERENCE 独立 | `produceSourceProgramWithArtifactPromotion` 对 Reference 直接走原实现 | 成立 |

无任一冻结不变量为假，无需中断 Gate。

## 7. Execution modes

**PROVEN（`sourcePromotionExecutionMode()`）**：

- `DUALJ_ARTIFACT_PROMOTION=reference` → REFERENCE（永久 escape hatch）；
- `DUALJ_ARTIFACT_PROMOTION=verify` → VERIFY；
- `DUALJ_ARTIFACT_PROMOTION=auto|promotion` 或未设置 → **PROMOTION（默认）**；
- 未识别值 fail-safe 到默认 Promotion（promotion 自身 fail-closed 到 replay）；
- 旧研究变量 `DUALJ_F7_R2B`（reference/promotion/verify）在稳定变量未设置时
  保持 R2C 前语义（含未识别值→Reference）；budget/report 同理：
  `DUALJ_ARTIFACT_PROMOTION_BUDGET_BYTES` / `DUALJ_ARTIFACT_PROMOTION_REPORT`
  优先，`DUALJ_F7_R2B_BUDGET_BYTES` / `DUALJ_F7_R2B_REPORT` 向后兼容。

## 8. RSS methodology

**MEASURED 口径**：GNU `time -v` Maximum RSS（KB）；`dualj check`；trace-off；
同批交错；样本量见 §5。RSS 是进程峰值，含 parse/lexical/contract formation 等
全部阶段，不是 promotion 独占分配。

## 9. RSS results

**MEASURED（中位 KB；n=5，kg26x8 n=3）**：

| workload | REFERENCE | PROMOTION | ΔRSS | VERIFY |
|---|---:|---:|---:|---:|
| fullkg probe | 31,412 | 35,260 | **+3.8 MB (+12%)** | 39,092 |
| heat 24x24 | 27,920 | 30,744 | **+2.8 MB (+10%)** | 36,844 |
| scalar-call-800 | 15,716 | 18,028 | **+2.3 MB (+15%)** | 20,392 |
| aggregate-800 | 18,820 | 20,392 | **+1.5 MB (+8%)** | 24,924 |
| kg26x8 | 255,068 | 278,400 | **+22.8 MB (+9%)** | 302,020 |

min/max 散布每格 ≤±1.5%（除标定噪声外）。无灾难性增长；全部 ΔRSS 为个位数
MB（kg26x8 为 255 MB 基线上的 +22.8 MB）。按 §10 验收政策 A： modest 且相对
性能收益可接受。

## 10. Accounting-vs-RSS comparison

**MEASURED**：

| workload | accounted retained bytes | ΔRSS(PROMOTION) |
|---|---:|---:|
| fullkg probe | 7,849,757 | +3.8 MB |
| heat 24x24 | 7,289,788 | +2.8 MB |
| scalar-call-800 | 4,422,754 | +2.3 MB |
| aggregate-800 | 5,449,832 | +1.5 MB |
| kg26x8 (64 MiB) | 554,290（main 被 budget 丢弃） | +22.8 MB |

**INFERENCE**：二者同量级但无固定数学关系——aggregate 的 ΔRSS 小于
accounting（retained artifact 替代了 reference 本要 transient 分配的部分），
kg26x8 的 ΔRSS 大于 accounting（被丢弃 candidate 的 witness/formation 瞬态
成本仍发生在 formation 期）。**不主张任何换算公式**；两侧均有界且温和。

## 11. Budget sweep

**MEASURED**（promotion；fullkg n=3，kg26x8 n=1）：

| workload | budget | promoted | replayed | accounted | RSS med KB | wall med |
|---|---:|---:|---:|---:|---:|---:|
| fullkg | 0 | 0 | 11 | 0 | 34,624 | 0.59 s |
| fullkg | 1 MiB | 10 | 1 | 554,290 | 35,592 | 0.60 s |
| fullkg | 8 MiB | 11 | 0 | 7,849,757 | 35,496 | 0.32 s |
| fullkg | 64 MiB | 11 | 0 | 7,849,757 | 35,420 | 0.31 s |
| fullkg | 1 TiB | 11 | 0 | 7,849,757 | 35,368 | 0.33 s |
| kg26x8 | 0 | 0 | 11 | 0 | 275,152 | 61.7 s |
| kg26x8 | 1 MiB | 10 | 1 | 554,290 | 278,496 | 63.5 s |
| kg26x8 | 8 MiB | 10 | 1 | 554,290 | 278,444 | 63.5 s |
| kg26x8 | 64 MiB | 10 | 1 | 554,290 | 278,648 | 64.1 s |
| kg26x8 | 1 TiB | 11 | 0 | 67,383,397 | 275,468 | 32.1 s |

**MEASURED 观察**：kg26x8 的 `main` 单函数 accounting 估算 ~66.9 MB，超过
64 MiB 默认 → 确定性 budget miss → replay（输出正确）；提到 1 TiB 后 11/11
promote，wall 64.1→32.1 s，而 peak RSS 反而略降（278.6→275.5 MB，单样本）。

## 12. 64 MiB threshold evaluation

**决定：KEEP 64 MiB（DEFAULT-ON，阈值保留）。**

依据（MEASURED/INFERENCE）：

- 64 MiB 覆盖全部既有测量负载（最大 accounting 7.85 MB），仅 kg26x8 级别的
  超大单函数确定性 miss，且 miss 路径正确、开销 ≤0.8%、RSS 有界；
- §11 规定不得凭单样本调阈值；1 TiB 下 RSS 不升反降只是 n=1 观察
  （HYPOTHESIS：retained 替代 transient），不足以改默认；
- 阈值是 retention accounting 旋钮，**不是 "64 MiB RAM ceiling"**——它不约束
  进程真实 RSS。

## 13. Expanded corpus

**MEASURED**：**179 个输入**（examples 顶层、`.dualj-scaling/sources`、
`unittests/DualJ/Source/Fixtures`、`test/DualJ/Inputs`、外加 scalar-800/
aggregate-800/r2b-mixed/r2b-recursion/两个 miss-heavy 构造负载）。全部为仓库
既有或确定性构造，无灌水重复；protected examples 全程只读。

valid/invalid 分布：exit 0 = **120**，exit 4 = **53**，exit 9 = **6**。

## 14. Promotion rate

**MEASURED**：

| 子集 | promoted | replayed | rate |
|---|---:|---:|---:|
| 语料 valid-only（exit 0） | 771 | 14 | **98.2%** |
| 语料 invalid（exit≠0） | 40 | 320 | 11.1% |
| 科学/性能子集（23 文件） | 145 | 2 | **98.6%** |
| 生成语料 valid-only | 695 | 48 | 93.5% |

低 promote 率集中在 invalid 程序——语义上正确（fail closed），对 default-on
经济性无负面影响（§16）。

## 15. Replay/miss distribution

**MEASURED**（179 语料 function 级 miss 原因，按出现次数；report 行覆盖
promotion+verify 两次运行，比例为准）：

| 类别 | 次数 | 占比 |
|---|---:|---:|
| formation 未到 Complete（含 recursion/invalid/demand-before-Complete） | 300 | ~90% |
| root 含嵌套 callable result 入口 | 16 | ~5% |
| 非 authoritative production root | 10 | ~3% |
| `OwnParameterBoundaryOwnership` 权威不匹配（consuming 参数函数） | 4 | ~1% |
| retention accounting budget miss | 2 | <1% |

生成语料（199 miss）：formation-incomplete 134、own-parameter-boundary 65。

**已刻画限制（INFERENCE，不属 R2C 修复范围）**：带 `consuming` 参数的函数
（如 `struct_rectangle.duj` 的 `area`）系统性 replay——formation 观察到的
own-parameter boundary 坐标与 final 权威不同，witness 正确拒绝。这是
fail-closed 机制按设计工作的实例，不是缺陷。

## 16. Miss-heavy overhead

**MEASURED（interleaved A/B，中位）**：

| workload | 构成 | REFERENCE | PROMOTION | 开销 |
|---|---|---:|---:|---:|
| recursion_heavy（41/41 replay） | 40 个自递归函数 | ~0.00 s | ~0.00 s | 低于计时分辨率（<10 ms，~0%） |
| demand_heavy（40/41 replay） | 40 层 demand-before-Complete 链 | ~0.00 s | ~0.00 s | 同上 |
| fullkg 零预算（11/11 replay） | budget=0 | 0.610 s | 0.620 s | **+10 ms (+1.6%)** |
| aggregate-800 零预算 | budget=0 | 1.910 s | 1.920 s | **+10 ms (+0.5%)** |
| kg26x8 自然 budget miss | 64 MiB，main replay | 62.46 s | 62.97 s | **+0.8%**（区间重叠，噪声级） |

零预算作为退化默认（§18）：行为 = REFERENCE + 有界记账开销，实测 ≤1.6%。
远低于「不可默默接受 20–50%  slowdown」的红线。

## 17. Invalid-program differential

**MEASURED**：59 个 invalid 输入（exit 4/9 家族）在 REFERENCE / PROMOTION /
VERIFY 下 exit code 全同、stdout/stderr **逐字节相等**；VERIFY 0 mismatch。
诊断数量、顺序、kind、span、message 无漂移。

## 18. Generated/randomized differential

**MEASURED**：确定性生成器（固定种子 20260826，`rescue/evidence/r2c-gen.py`）
产出 **320 个小程序**，覆盖函数/嵌套调用/分支/循环/Int64/Float64/聚合构造/
字段/赋值/consuming/早退/无效调用/缺返回路径/直接与相互递归。结果：247
valid、60 exit-4、13 exit-9；**320/320 VERIFY 0 mismatch**；ref/verify exit
code 分歧 0；promoted 765 / replayed 199。

## 19. VERIFY mismatch result

**MEASURED**：本 Gate 共 **499 次 VERIFY 执行**（语料 179 + 生成 320），
`verify_mismatches = 0`，无 exit/输出分歧。加上 R2B 冻结的 47+1 次，累计
547 次 VERIFY 执行 0 mismatch。未为凑零而增加任何比较例外。

## 20. Performance methodology

**MEASURED 口径**：同机同二进制（`build-release-f73i1/bin/dualj`），interleaved
7 对（kg26x8 3 对），`/usr/bin/time` wall/user/sys，`dualj check`，
`DUALJ_F7_R2B=reference|promotion` 显式对照（默认切换不影响该显式路径——
切换只改 unset 解析，§7）。脚本与原始数据归档于 rescue/evidence
（r2c-perf.sh / r2c-perf.tsv）。

## 21. Full-KG performance

**MEASURED（re-baseline，n=7）**：REFERENCE 中位 **0.61 s**（mean 0.61，
[0.59, 0.63]）；PROMOTION 中位 **0.32 s**（mean 0.32，[0.30, 0.34]）。
净省 **~290 ms（47.5%），~1.91x**。高于 150 ms 观察线，远高于 75 ms 门槛。

## 22. Control workload performance

**MEASURED（n=7）**：aggregate-800 1.87→0.96 s（**省 910 ms，48.7%，
1.95x**）；heat 0.07→0.05 s（省 20 ms，1.40x）；scalar-call-800 0.03→0.02 s
（省 10 ms，1.50x）。

## 23. Large workload performance

**MEASURED（kg26x8，n=3）**：62.46→62.97 s（-0.8%，区间重叠）——64 MiB 下
`main` budget miss，收益不可达但无实质惩罚。研究性 1 TiB 运行显示该负载存在
64.1→32.1 s 的潜在空间（单样本，HYPOTHESIS，供未来预算政策参考）。

## 24. Default-on economics

**INFERENCE（基于 MEASURED）**：promotable 负载收益 ~1.9x/数百 ms；valid
语料命中率 98%+；miss-heavy 路径开销 ≤1.6%；自然 budget miss ≤0.8%；invalid
程序正确性逐字节保持。优化「经常显著受益、未命中时代价有界且微小」——
default-on 经济性成立。

## 25. Default-mode implementation

**PROVEN**：改动集中在 `sourcePromotionExecutionMode()` /
`sourcePromotionRetentionBudgetBytes()` / `emitSourcePromotionExecutionReport()`
（`lib/DualJ/Source/SourceArtifactPromotionOracle.cpp`）+ 头文件注释；稳定命名
`DUALJ_ARTIFACT_PROMOTION*` 优先，legacy `DUALJ_F7_R2B*` 保留向后兼容。未动
witness、validation、assembly、replay、诊断或 readiness 任何路径。

**PROVEN（连带修复）**：`AuthorityWitnessPromotionOracleTest.cpp` 现在显式设置
`DUALJ_ARTIFACT_PROMOTION=reference`——R2A shadow oracle 需要 reference 执行
模式（否则 assembly 会消费它要检查的 retained artifact）。这是研究 harness 的
正确对齐，不是生产缺陷：R2B 的 final guard 本就要求 R2A 评估只在 Reference
下运行。

## 26. Reference escape hatch

**PROVEN（永久能力）**：`DUALJ_ARTIFACT_PROMOTION=reference`（或 legacy
`DUALJ_F7_R2B=reference`）强制完整原始 production 分析：不创建 promotion
state、不录制 witness、不做 validation/assembly，行为与 R2B 之前逐字节一致
（freeze 测试 B 断言 `promotionResearch == nullptr` 且输出等价）。用途：调试、
回归 bisect、语义 oracle、VERIFY 的对照侧、未来编译器演化。

## 27. VERIFY architecture

**PROVEN（保持 R2B 强度）**：`DUALJ_ARTIFACT_PROMOTION=verify` 执行 AUTO
路径 + 同一二进制内独立完整 REFERENCE + normalized 全量比较（syntax/program/
lexical 诊断、whole-program flow、function result 含 callEffects、success
disposition）；任何差异 fail loud（报告 + `std::logic_error`）。未削弱任何
normalizer。回归覆盖：R2B targeted target、R2A oracle target 与 freeze 测试 E
均保持强制独立 reference 比较能力；扩展语料战役脚本归档于
rescue/evidence 可重放。

## 28. Output stability

**MEASURED（默认切换后，DEFAULT unset vs forced REFERENCE，8 例）**：
valid/invalid/run/fullkg/aggregate/recursion/mixed/budget_miss 全部 exit 相同、
stdout/stderr 逐字节相等（run 例归一化 execution-time 行）。**8/8**。

## 29. Regression

**MEASURED（默认启用后的最终树）**：全部 `check-dualj-*` 目标 **61/61 PASS**
（含修复后的 oracle 目标；目标数未变，R2C 未新增独立 target，freeze 测试并入
既有 `check-dualj-artifact-promotion`，断言数 25 → **36**）。

## 30. Standalone lit

**MEASURED（默认启用后的最终树）**：60 discovered，**56 passed /
4 unsupported / 0 failed**。

## 31. Remaining risks

- **UNKNOWN**：RSS 仅在 5 个负载族上刻画；更大或更异质负载的 ΔRSS 未测量。
- **MEASURED 限制**：kg26x8 级超大单函数在 64 MiB 默认预算下确定性 miss
  （正确性无损，性能机会留存；是否调阈需更多样本，§12）。
- **INFERENCE**：consuming-参数函数系统性 replay（§15）；若未来要提升命中率
  需独立 Gate 研究 own-boundary 坐标差异，不在本 Gate。
- **HYPOTHESIS**：1 TiB 下 kg26x8 RSS 不升反降（n=1）；不作为结论。
- 生成语料为小程序；未覆盖大型生成程序。

## 32. Frozen defaults

```text
DEFAULT/AUTO   = validated artifact promotion（实现策略；fail-closed replay）
REFERENCE      = DUALJ_ARTIFACT_PROMOTION=reference（永久，完整语义 oracle）
VERIFY         = DUALJ_ARTIFACT_PROMOTION=verify（AUTO + 独立 REFERENCE 差分）
budget         = 64 MiB accounting（保留；非 RSS 上限）
legacy         = DUALJ_F7_R2B* 继续接受（向后兼容）
freeze tests   = check-dualj-artifact-promotion，36 assertions（§32 A–F 全覆盖）
```

措辞纪律（§37）：final canonical contracts 仍是唯一语义权威；promotion 是在
authority validation 之后复用一份已算出的 artifact；replay 是权威回退；
REFERENCE 是语义 oracle。**promotion 不是语义权威。**

## 33. GO/NO-GO

逐条对照 §34 GO 标准：

| 标准 | 结果 |
|---|---|
| A. 扩展语料无 VERIFY mismatch | **499 执行 0 mismatch（MEASURED）** |
| B. 无 witnessMatch 外 promotion | 计数恒等 promoted≤matches；源码不变量（PROVEN） |
| C. 无 miss 不 replay | replayed==misses 恒等（MEASURED） |
| D. invalid 诊断等价 | 59 invalid 输入逐字节相等（MEASURED） |
| E. Reference 永久可强制 | escape hatch + freeze 测试 B（PROVEN） |
| F. RSS 已刻画且可接受 | +8~15%，数 MB 级（MEASURED） |
| G. budget 确定性 fail-safe | sweep 全档确定性（MEASURED） |
| H. miss-heavy 开销可接受 | ≤+1.6%（MEASURED） |
| I. Full-KG 净益 >75 ms | ~290 ms（MEASURED） |
| J. 目标负载收益显著 | 1.91x/1.95x（MEASURED） |
| K. check-dualj 全绿 | 61/61（MEASURED） |
| L. standalone lit 通过 | 56/4/0（MEASURED） |
| M. 默认输出==强制 reference | 8/8（MEASURED） |
| N. protected WIP 不变 | 95/95（PROVEN） |

**GO — DEFAULT-ON。**

## 34. Next gate

恰好一个：**F7-5R1 — RS-009 标量覆盖写赋值路径每次赋值 O(V) registry 扫描的
exact-equivalent 索引化**（F7-4R0/R1 识别的最强备份项；Full-KG ~80 ms、
aggregate-800 ~775 ms 量级，与已冻结的 promotion 架构正交）。

## 35. Explicit non-actions

未做：RS-009；QV 优化；witness 架构重设计/压缩/interning；新 SCC/递归逻辑；
persistent cache；root-level 语义 bug 修复；语言改动；provider/HPC 工作；
无关清理；protected WIP 触碰；`git add .`/`-A`；push。未删除或遮蔽 reference
实现；未为凑 VERIFY 零失配增加比较例外；未调默认预算。

## 36. Final status

**GO — DEFAULT-ON GO。** authority-validated artifact promotion 已成为默认
执行路径并冻结：REFERENCE 永久可强制、VERIFY 保持独立差分、miss 一律
authoritative replay。`.duj` 语义不变。
