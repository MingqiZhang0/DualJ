# DUALJ F7-4R0 — Post-F7 Whole-Compiler Reprofile & Debt Re-Ranking

Gate: F7-4R0（研究/测量专用）。分支 `feat/dualj-0.0.3`。
本 gate **未实施任何优化**；production 改动仅为 opt-in 插桩（4 个文件），
外加本文档。

证据等级：**PROVEN**（源码直读）/ **MEASURED**（终端实测）/
**INFERENCE**（由实测推导）/ **HYPOTHESIS**（未证假设）/ **UNKNOWN**。

---

## 1. Executive conclusion

Full-KG check 当前约 **570 ms**（内部计时器口径；本批次 trace-off wall
中位 0.72 s，机器负载漂移见 §4–§5）。其中：

- **双分析结构（contract formation + result production 两次完整
  function-body 分析）合计约 470 ms，占 check 的 ~82.5%**，是当前最大
  结构性成本项。QV-010 立方病理消失后，这个 2× 常数因子从"被立方项
  掩盖"变为"主导剩余成本"。
- aggregate instantiation 家族（QV 验证 + scratch + copy + prepare +
  commit）329 ms，占 ~57.8%，已全部为 n² 族的 exact-equivalent 实现。
- 最大非聚合单项：`applyCanonicalAssignment` 路径（**80.3 ms**,
  Full-KG），含每次赋值 O(V) 级别的 registry 扫描；在 aggregate-800
  对照负载上高达 775 ms。
- 结论：**NO SINGLE P0**（旧立方病理意义上）。最大单项是结构性的
  double analysis；它需要的是研究（能否复用/共享分析产物），不是又一刀
  算法替换。

**推荐下一 gate（恰好一个）：F7-4R1 —— contract/result 双分析产物复用
可行性研究（research-only）。** 详见 §21–§22。

## 2. Git truth

**PROVEN**（rescue 目录 `~/dev/tmp/dualj-f7-4r0-20260826-113550/`）：

- 起始 HEAD `229f8c62f90b1ec24ae533b784636c32558f118d`（F7-3I3），
  分支 `feat/dualj-0.0.3`，与预期一致。
- 起始时 tracked tree 干净（0 字节 diff 存档）；94 个受保护未跟踪 WIP
  文件已只读归档 + SHA-256 校验（`untracked-wip.tar.gz`,
  `untracked-sha256.txt`），全程未动。
- 禁用命令使用：0。

## 3. Frozen F7-3 baseline

Full-KG Release check：18.83 s（F7-2 冻结基线）→ 0.80 s（I1）→
0.59 s（I2 同形态）→ **0.540 s**（I3 交错对照，matched protocol）。
总加速 ~35×。F7-3 未改变语言语义、事务边界、独立 validator 契约、
fail-closed 行为、Struct v0 法则。

**术语修正（gate §5 要求）**：F7-3I3R 的 "38 ms theoretical ceiling"
应正名为 **"sorting-duplication-only modeled ceiling"**（窄模型上限）——
该模型只覆盖重复排序本身，未计入每次调用减少的分配次数与缓存局部性；
I3 实测净节省 47–50 ms 超出该窄上限，不构成矛盾，也不存在真正的
"理论上限"。本文档此后不再使用旧术语。

## 4. Measurement methodology

- 二进制：`build-release-f73i1`（Release，`DUALJ_EXACT_ALGEBRAIC_BACKEND=
  ON`，gcc 15.2.0，Ninja；I1–I3 同一棵树原地重建）。
- 计时口径：**内部 steady_clock 计时器**（DUALJ_PERF_TRACE 相位 +
  DUALJ_PERF_DETAIL 区段，nanosecond）用于相对归因；**GNU time
  wall/user**（纯命令形态，无 wrapper）用于真实时间。两者不混用。
- 运行协议：trace-off 每负载 1 warmup + 5 次实测取中位；trace-on 3 次
  取中位；开销验证为 6 对交错 OFF/ON。
- 机器负载说明（MEASURED）：本机 wall 随负载漂移（Full-KG 本批次
  0.65–0.84 s；I3 批次 0.54 s）。所有归因结论基于同批次内部计时器，
  不跨批次比较绝对 wall。
- 工作负载：Full-KG（`examples/fullkg_probe_6x4.duj`，tracked）、
  heat 24x24 控制（`examples/.dualj-scaling/sources/
  heat_zero_step_scalar_24x24.duj`，受保护 WIP，仅运行）、aggregate
  ladder 200/400/800（F7-3I1 重建生成器，归档于 rescue）、scalar-call
  ladder 200/400/800（本 gate 新建同形生成器
  `gen_scalar_ladder.py`，归档于 rescue；**PERFORMANCE_DIAGNOSTIC_ONLY**）。

## 5. Instrumentation overhead（MEASURED）

本 gate 新增：analysis-pass 标记与路由计数（contract vs production）、
LM-001 提交侧 merge 量计数、field-access 世界扫描粗计时。交错 A/B
（6 对，wall）：

| 负载 | OFF 中位 | ON 中位 | 中位开销 | 逐对中位差 |
|---|---|---|---|---|
| Full-KG | 0.690 s | 0.710 s | +2.9 % | −10 ms |
| aggregate-800 | 1.920 s | 1.960 s | +2.1 % | +40 ms (+2.1 %) |

均 <5 % 阈值；归因可信。I2/I3 时代同基础设施开销亦 <5 %。

## 6. Whole-check phase breakdown（Full-KG，trace-on 中位 3 次，ms）

| 相位 | ms | 占 check |
|---|---:|---:|
| load | 0.14 | 0.0 % |
| parse | 10.78 | 1.9 % |
| type_formation | 0.01 | 0.0 % |
| lexical_resolution | 6.79 | 1.2 % |
| construction_resolution | 1.25 | 0.2 % |
| contract_formation | 280.09 | 49.2 % |
| control_flow | 33.05 | 5.8 % |
| result_production | 232.09 | 40.7 % |
| residual（call-edge 收集、readiness、驱动收尾） | 5.49 | 1.0 % |
| **total** | **569.68** | 100 % |

闭合度 99.0 %（residual 1.0 % < 5 % 要求）。全部为 EXCLUSIVE 相位
（PerfTrace 相位互不嵌套；result_production 不嵌套于
contract_formation）。

## 7. Contract-formation breakdown（Full-KG, ms, MEASURED）

| 子项 | ms | 占 contract_formation |
|---|---:|---:|
| 每函数 flow 分析（contract_flow_ns 合计） | 34.31 | 12.3 % |
| 每函数 result 分析（contract_result_ns 合计，含聚合实例化） | 237.92 | 85.0 % |
| formation 机制残差（record/声明/demand/diagnostic 处理） | 7.86 | 2.8 % |
| **contract_formation 相位合计** | **280.09** | 100 % |

函数数：11（contract_functions=11；analysis_function_runs_contract=11）。
main 一个函数占 contract result 分析的 ~225 ms（F7-2 已知集中性，
本次复核仍成立：per-function 记录中 function=11 占绝对主导）。

## 8. Result-production breakdown（Full-KG, ms, MEASURED）

| 子项 | ms |
|---|---:|
| result_production 相位 | 232.09 |
| 其中：aggregate instantiation（production pass） | 152.71 |
| 其中：call 分析其他段（args/observe/resolve/kernel，两pass合计口径拆分见 §9–§10） | 见下 |
| 其中：assignment 分析（result_assign_ns，两 pass 合计） | 80.26 |
| 其中：field-access 世界扫描（LS-007/LS-008） | 16.57 |

注意口径：result_call_ns / result_assign_ns / field 扫描计时器跨越两个
pass 累计（MEASURED 合计值）；pass 级精确拆分仅对 aggregate
instantiation 做了（§10）。call 分析合计 360.17 ms，其中 result 段
329.67 ms ≈ aggregate instantiation 311.10 + commit 18.07 = 329.17
（闭合，差 <0.2 %），args 26.89 ms，resolve/observe/kernel 合计
~2.2 ms。

## 9. Contract vs result duplicate-work map（§11 四问）

- **A. 两次分析各做什么**（PROVEN，源码）：contract pass
  （`ContractFormer::formContract` → `analyzeDualJSourceFunctionResultImpl`）
  对每个函数做 每函数 flow 分析 + 完整 Analyzer result 走查，产出
  contract；production pass（`analyzeDualJSourceResultsImpl` →
  程序级 control_flow + `Analyzer::analyzeRoots`）对同一批函数体再做
  完整 Analyzer result 走查，产出程序级结果/诊断/call effects。
- **B. 语义上真正不同的工作**：产出 authority 不同——contract pass 产出
  每函数 contract（供 production 解析 callee 语义）；production pass
  产出最终诊断与程序结果。输入侧：production 消费 contract pass 的
  成形 contract（declared/provisional 差异存在）。
- **C. 明显重复的工作**（MEASURED）：同一批 11 个函数体、同样的
  32026 节点访问总量（两遍各 16013）、同样的 863 个聚合调用点各实例化
  一次（每 pass 374 次 instantiateAggregateResultValue）、flow 分析同样
  跑两遍（34.3 + 33.1 ms）。两遍的逐节点工作高度同构。
- **D. 结果 authority 是否不同**：是（B）。这意味着"直接跳过一遍"不是
  显然合法的——需要 authority 级别的等价性研究。
- **E. 直接复用可能性**：**UNKNOWN**——这正是 §22 推荐研究 gate 的对象。

## 10. Aggregate vs non-aggregate split（MEASURED）

Full-KG aggregate instantiation（新增 pass-scoped 计数器）：

| pass | 调用次数 | 时间 |
|---|---:|---:|
| contract formation | 374 | 158.10 ms |
| result production | 374 | 152.71 ms |
| other（非两 pass） | 0 | 0 |
| **合计** | **748** | **310.81 ms**（+commit 18.07 → 329 ms，57.8 % check） |

两 pass 几乎 50/50。pass 标记 RAII 在双 pass 边界接线
（`formSourceCallableContractsCore` / `analyzeDualJSourceResultsImpl`
的 result_production 块），无重复执行、无语义改变。

非聚合侧（两 pass 合计，由总量减去聚合得到）：~159 ms，其中
assignment 分析 80.3 ms、field 世界扫描 16.6 ms、call args 26.9 ms、
其余（节点走查、标识符读取、evidence 等）~35 ms（INFERENCE 残差）。

## 11. Full-KG top-15 操作（MEASURED, ms）

| # | 操作 | ms | 占 check |
|---|---|---:|---:|
| 1 | aggregate instantiation 总量（两 pass） | 311.10 | 54.6 % |
| 2 | contract-pass result 分析（含聚合） | 237.92 | 41.8 % |
| 3 | result_production 相位（含聚合） | 232.09 | 40.7 % |
| 4 | QV3-04（scratch-aware 值↔图一致性） | 108.87 | 19.1 % |
| 5 | assignment 分析（result_assign_ns） | 80.26 | 14.1 % |
| 6 | scratch_build | 48.57 | 8.5 % |
| 7 | QV3-03（类型一致性查找） | 39.62 | 7.0 % |
| 8 | flow 分析两遍合计 | 67.36 | 11.8 % |
| 9 | QV3-06（authoritative schema 一致性） | 29.06 | 5.1 % |
| 10 | prepare（其中 QV3-07 freshness 27.26） | 29.40 | 5.2 % |
| 11 | prospective copy | 28.34 | 5.0 % |
| 12 | call args 段 | 26.89 | 4.7 % |
| 13 | QV3-02（拓扑良构） | 24.03 | 4.2 % |
| 14 | commit（含 LM-001 merge + provenance dedup） | 18.07 | 3.2 % |
| 15 | field-access 世界扫描（LS-007/LS-008） | 16.57 | 2.9 % |

（#2/#3 与 #1 含包含关系——inclusive 口径已标注；其余为 exclusive
区段。）

## 12. Heat control（MEASURED）

heat 24x24（约 3000 行纯标量源码）：trace-on total 67.9 ms；parse 8.8 /
lexical 5.0 / contract 29.1 / control_flow 14.0 / result_production 7.2；
aggregate 调用 0。含义：纯源码规模成本 ~68 ms 量级；Full-KG 的 570 ms
中约 500 ms 是结构性的（聚合结果实例化 + 赋值分析随世界增长）。
contract > result 的不对称在 heat 上同样存在（contract 含每函数 flow +
contract 成形机制）。

## 13. Aggregate control（MEASURED）

Cell ladder（trace-off wall/user 中位，本批次）：200 → 0.150/0.140 s；
400 → 0.600/0.580 s；800 → 2.060/2.040 s（机器负载高于 I3 批次，
相对结构不变）。trace-on agg800：total 1710 ms；aggregate 827 + commit
20；**assignment 分析 775.5 ms**（每次 `acc = acc + cN.a` 覆盖写都付出
O(V) 级 registry 扫描）；field 扫描 12.1 ms。该负载把 assign 路径放大到
与实例化同量级——证明 §11#5 不是 Full-KG 特例。

## 14. Scalar control（MEASURED）

scalar_calls_800（1602 个标量返回调用点，同形对照）：trace-on total
27.6 ms；aggregate 调用 0；wall 中位 0.03 s。含义：通用 call/result 机制
本身在近两千调用点下几乎免费；聚合结构（而非调用次数）是全部差异。

## 15. Updated linear-search census（静态 audit 重跑 + 动态复核）

静态工具重跑（MEASURED）：`tools/dualj_linear_search_audit.py` →
120 文件、**83 个候选**（43 key-scan-loop / 17 lookup-def /
19 std-algo / 4 byid-call）。该工具只做发现；确认后的 census 沿用
LS-001..LS-022 编号（保留 lineage），当前状态（Full-KG 动态证据 +
源码复核）：

| ID | 现状 | 当前 Full-KG 证据 | 新优先级 |
|---|---|---|---|
| LS-001 findScope | STILL ACTIVE（静态 O(S)） | 0 调用（沿用 F7-2 计数器，本批仍为 0） | P3 dormant |
| LS-002 findDeclaration | STILL ACTIVE | 284 调用 / 5796 examined（~20/次） | P3 harmless |
| LS-003 findDeclarationForBinding | STILL ACTIVE | 4578 调用 / 1.26M examined；估计 1–3 ms | P2 |
| LS-004 findCallable | STILL ACTIVE | 317 / 1702 | P3 harmless |
| LS-005 findMathematicalOccurrence | STILL ACTIVE | 0 调用 | P3 dormant |
| LS-006 lexicalDeclarationAt | STILL ACTIVE | 860 / 194K examined；亚毫秒级 | P2 |
| LS-007 field parent inWorld scan | STILL ACTIVE | **实测（新计时器）与 LS-008 合计 16.6 ms** | P1-（material） |
| LS-008 field child inWorld scan | STILL ACTIVE | 同上；child examined 9.39M | P1-（material） |
| LS-009 findAggregateChild | STILL ACTIVE | 含于 field 路径；O(M)/段 | P2 |
| LS-010 ownsCleanup scan | STILL ACTIVE | call 参数路径；量级小 | P2 |
| LS-011/LS-012 resolve* | STILL ACTIVE | 有界（F=11） | P3 harmless |
| LS-013 findCallerBinding | STILL ACTIVE | 含于 call args 26.9 ms 内；未单独计时 | P2 |
| LS-014 findConstruction | STILL ACTIVE | construction_resolution 相位 1.25 ms | P3 |
| LS-015/016 type 侧 | STILL ACTIVE | type_formation 0.01 ms | P3 |
| LS-017–LS-022 | STILL ACTIVE | 有界/冷路径 | P3 |
| RS-001 deriveProvenance | STILL ACTIVE | 3824 derives；含于 field/assign 路径 | P2 |
| RS-002 snapshotAbstractBindings | STILL ACTIVE | 22 调用 / 141754 examined；亚毫秒 | P3（本负载族） |
| RS-003 prepareFrame scan | STILL ACTIVE | 22 / 9702 | P3 |
| RS-004 cleanup 内核 O(C²) 前置 | STILL ACTIVE | 含于 assign 路径（见新增 RS-009） | P1- |
| RS-005 退休标记 | STILL ACTIVE | result_assign_retire_ns = 0（未触发） | P3（本负载族） |
| RS-006 flow 环境比较 O(B²) | STILL ACTIVE | flow 合计 67.4 ms（两遍） | P1 |
| RS-007/RS-008 | STILL ACTIVE | 有界 | P3 |
| **RS-009（新增）** 标量覆盖写赋值路径的每次赋值 O(V) registry 扫描 | **ACTIVE，新发现** | `retireOldDestinationForOverwrite` 与 `copyAssignIntoUninitialized` 内对 valueRegistry 的线性查找（`SemanticState.h` 内核体内）；实测 assign 合计 80.3 ms（Full-KG）/ 775.5 ms（agg800） | **P0-class 单项候选** |

注：RS-009 的计时归属 `applyCanonicalAssignment` 粗计时器
（`result_assign_ns`，retire 子计时器为 0）；其内部子项未再细分
（coarse-to-fine 原则）。QV-007（isCleanupRegistryWellFormed O(C²)）
亦在该路径上，C 在当前负载族中接近 0。

## 16. Updated algorithmic-debt ranking

| 条目 | 旧级别 | 新状态 | 当前证据 |
|---|---|---|---|
| QV-010（prospective 世界 + 六验证器） | **P0** | **RESOLVED** | F7-3I1+I3；指数 n².8–3 → n² 族；保留 lineage |
| QV-001..004（= QV3-01/02/03/05 家族） | P0 组件 | **RESOLVED**（REDUCED 至 O(N log N) + 共享 scratch） | 三路 oracle 绿 |
| QV-005（= QV3-06 authoritative 一致性） | P1 | STILL ACTIVE | 实测 29.1 ms；O(M·k·T)+每记录分配 |
| QV-006（flow 环境良构 O(B²)） | P1 | STILL ACTIVE（latent） | flow 67.4 ms 合计 |
| QV-007（cleanup 良构 O(C²)） | P2 | STILL ACTIVE | 含 assign 路径；C≈0 于当前负载 |
| LM-001（IndexedValueRegistry 中间插入） | P1 | **DOWNGRADED → P3** | 见 §17 |
| LM-002（Frame 快照） | P2 | **NOT ACTIVE ON FULL-KG（实质意义）** | 见 §18 |
| LS-013 | P1 | P2 | 含于 args 26.9 ms |
| RS-009（新） | — | **P0-class 候选** | §15 |

当前排序（按 Full-KG 实测）：(1) 双分析结构 ~470 ms（结构性，
非单项）；(2) QV3-04 108.9 ms；(3) RS-009 assign 路径 80.3 ms；
(4) flow 67.4 ms（QV-006/RS-006 家族）；(5) scratch_build 48.6 ms；
(6) QV3-03 39.6 ms；(7) QV3-06/QV-005 29.1 ms；(8) QV3-07
freshness 27.3 ms；(9) copy 28.3 ms；(10) commit 18.1 ms。

## 17. LM-001 dynamic behavior（MEASURED + PROVEN）

- 新计数器：748 次 merge commit（= 聚合实例化提交次数），merged
  elements 合计 4,247,508（= Σ 合并后索引长度）。
- 聚合提交路径全部是 `insert(end, …)` → `tryAppend`（尾部合并，
  无中间 memmove）；`push_back`/`tryPushBack` 路径只接收
  `newValue(frame)` 新鲜铸造的 id，而 R0 已 PROVEN frame 内铸币严格
  单调递增 → lower_bound 必落在 end() → **中间插入 0 次**（静态证明 +
  动态路径一致）。
- 合并工作量（4.25M 元素搬运）含于 commit 18.1 ms 内，非独立显著项。
- 结论：worst-case O(V) 中间插入在当前负载族不可达；LM-001 降级为
  P3 dormant。不改代码。

## 18. LM-002 dynamic behavior（MEASURED）

`saveConcreteIterationState` 家族：22 次快照调用、141,754 元素 examined
（既有 F7-2 计数器，本次复测同量级）。绝对成本亚毫秒级。
**NOT ACTIVE ON FULL-KG（实质意义）**；保持 P3，不深入。

## 19. Flow debt status（MEASURED）

flow 合计 67.4 ms（contract 内每函数 34.3 + 程序级 control_flow 33.1），
占 check 11.8 %。QV-006/RS-006 的 O(B²) 环境比较在该族内，但 67 ms
量级下不细分（coarse-to-fine 阈值：>10 % 才细分——它恰好在线内，
记录为 P1 latent，不在本 gate 深入）。两遍 flow 本身是双分析结构的
一部分（~33 ms 的潜在重复）。

## 20. Current architecture lower-bound model（HYPOTHESIS / cost model，
非承诺）

不可压缩部分（MEASURED）：load+parse+type+lexical+construction+residual
≈ 24.5 ms；至少一遍完整分析必须存在。

- **保守**（只做 exact-equivalent 机械胜项：RS-009 assign 扫描索引化
  ~80→~5 ms、QV3-04 常数项 ~109→~70 ms、scratch/copy 合并 ~20 ms）：
  Full-KG ≈ **430 ms**。
- **可信**（再消除 flow 双跑与部分分析共享）：≈ **300 ms**。
- **乐观**（完整单遍分析复用 + 上述全部）：≈ **250–260 ms**。

全部为成本模型外推，不是承诺；任何一项都需要各自 gate 的等价性证据。

## 21. Candidate scoring

| Candidate | Full-KG ms | % | 增长 | 语义风险 | 预期收益 | 证明负担 | 优先级 |
|---|---:|---:|---|---|---|---|---|
| 双分析复用（contract/result 单遍化或产物共享） | ~470（结构） | 82.5 % | 随程序规模线性×2 | **高**（authority 等价性未证） | 上限 ~235 ms | 高（需研究 gate） | **推荐研究目标** |
| RS-009 assign 路径每次赋值 O(V) 扫描 | 80.3 | 14.1 % | ~n²（赋值数×世界） | 低（F7-3 已有 exact-equivalent 范式 + oracle 模式） | ~70 ms | 中 | 强 P1 |
| QV3-04 常数项（指针解引用查找） | 108.9 | 19.1 % | n² log n 族 | 低 | ~30–40 ms | 中 | P1 |
| QV-006/RS-006 flow 环境 | 67.4 | 11.8 % | 未知（B 有界时线性化） | 中 | ~30 ms（含双跑去重） | 中 | P1 |
| scratch_build 与 prospective copy 合并遍历 | 48.6+28.3 | 13.5 % | n² 族 | 低 | ~20–30 ms | 低-中 | P1 |
| QV3-07 freshness | 27.3 | 4.8 % | n² 族 | 低-中（fail-closed 边界） | ~20 ms | 中 | P2 |
| QV3-06（QV-005） | 29.1 | 5.1 % | 线性×T | 低 | ~15–20 ms | 低 | P2 |
| LS-007/LS-008 field 世界扫描 | 16.6 | 2.9 % | 访问数×V | 低 | ~12 ms | 低 | P2 |
| commit（LM-001 merge + provenance dedup） | 18.1 | 3.2 % | n² 族 | 低 | ~8 ms | 低 | P2 |
| parse/lexical/construction | 18.8 | 3.3 % | 线性 | — | 小 | — | P3 |
| LM-002 快照 | <1 | — | — | — | — | — | P3 |

## 22. Recommended next gate（恰好一个）

**F7-4R1：双分析产物复用可行性研究（research-only）**。

理由：它是唯一 >100 ms 级的剩余结构项（两 pass 合计 470 ms，其中
production pass 的 232 ms 与 contract pass 的 237.9 ms result 分析走查
同批函数体、同批节点、同批调用点）。任何单项算法优化（包括 RS-009
的 80 ms）都小于它的一半。但它不能被直接"优化"：两遍的产出
authority 不同（§9-B/D），能否共享需先回答 contract 形成能否保留
production 所需产物、或 production 能否消费 contract 走查的增量结果
——这是研究问题，不是实现问题。F7-4R1 的产出应是 GO/NO-GO + 若 GO
的最小证明边界设计。

备选（若 F7-4R1 NO-GO）：RS-009 assign 路径的 exact-equivalent 索引化
（F7-3 范式直接适用，~70 ms，低风险）。

## 23. Explicit non-actions

未做：任何优化；双分析删除/合并；RS-009 索引化；QV3-04 常数优化；
QV3-06/QV3-07 变更；scratch/copy 合并；flow 环境去重；cache 或
persistent index；proof-boundary 改动；container redesign；root-level
semantic authority parity 问题（独立 correctness gap，明确不在本
gate 范围，未混入）。插桩全部为 opt-in，trace-off 行为与 I3 逐字节
一致（见 §24）。

## 24. Safety/WIP evidence

- rescue：`~/dev/tmp/dualj-f7-4r0-20260826-113550/`（git 快照、
  WIP 归档+校验、78 个测量工件、scalar 生成器与负载、静态 audit
  JSON）。
- 94 个受保护 WIP：集合与校验和全程不变（提交前复核：
  `untracked-files.txt` diff 为空，94/94 SHA-256 OK）。
- trace-off 稳定性：6 个代表程序（valid check / invalid check /
  run × 2 / Full-KG check / Cell-100 check）stdout/stderr/exit code
  与 I3 基线逐字节一致（run 的固有 `execution time:` 行除外，
  F7-2 已记录其 wall 依赖性）。
- 正确性：等价 oracle（3 路径 + 链级，400 pinned + 280000 随机比较，
  0 mismatch）、30 个回归目标 + check-standalone lit（56 通过 /
  0 失败）全绿；`git diff --check` 干净。
- 禁用命令：0；无破坏性编辑；无 push。

## 25. Final status

F7-4R0 完成。当前 Full-KG（内部计时口径 569.7 ms）的 99% 已闭合归因：
双分析结构 82.5 %、aggregate 家族 57.8 %（与前者交集为逐 pass 的
实例化）、最大非聚合单项 assign 路径 80.3 ms。旧 P0（QV-010）已
RESOLVED 并保留 lineage；LM-001/LM-002 凭动态证据降级；新增 RS-009。
**答案：NO SINGLE P0**；最佳下一步是 F7-4R1 双分析复用研究。
未优化任何代码；未 push。
