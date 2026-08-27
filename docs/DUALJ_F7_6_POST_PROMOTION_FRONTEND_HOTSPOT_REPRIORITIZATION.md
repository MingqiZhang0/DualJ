# DualJ F7-6R0 — Post-Promotion Frontend Hotspot Reprioritization

Gate: F7-6R0（研究/测量专用；未实施任何优化）。分支 `feat/dualj-0.0.3`。

证据等级：**PROVEN**（源码直读 / Git 事实）/ **MEASURED**（本 Gate 实测）/
**INFERENCE**（由实测推导）/ **HYPOTHESIS**（未证假设）/ **UNKNOWN**。

---

## 1. Executive conclusion

**MEASURED**：F7-4 default-on 之后，Full-KG probe 的 DEFAULT/AUTO 编译时间
几乎全部收敛到 **contract formation 单一权威分析通道**；production 双分析的
第二遍已被 artifact promotion 整体消除（11/11 promoted，0 replayed，
production flow/result executions = 0/0，`control_flow`+`result_production`
两个相位合计 ≈ 0.02 ms）。promotion 自身机制（witness validation 1.06 ms +
assembly 0.017 ms + root-only diagnostics 0.0003 ms）合计约 **1.1 ms**，可忽略；
witness 录制开销在相位对比中低于噪声（contract_formation 319.87 ms promotion
vs 314.46 ms reference，同批差 +5.4 ms；另一批 275.86 vs 276.57，−0.7 ms）。

**MEASURED**：当前真正支配剩余 frontend 时间的不是任何历史线性搜索标签，而是
三个结构性家族，按负载族分别主导：

1. **aggregate 结果实例化家族**（F7-3 已优化过的 n² 族 exact-equivalent 实现）：
   Full-KG 188.5 ms（detail 批，约占 detail 总计 54%），agg800 597.4 ms，
   kg26x8 41.7 s（含 replay 侧）。其中 QV3-04 单validator Full-KG 65.3 ms。
2. **QV-011（本 Gate 新编号）：whole-aggregate Copy 赋值道的每次全注册表
   再验证簇**——`detail::copyAggregateValue` 入口三验证
   （`isAggregateRegistryWellFormed` O(M log M + E log E) +
   `isAggregateRegistryTypeCoherent` + `isAggregateValueRegistryCoherent`
   O(V log V)）+ 包装层 QV-005。Full-KG 36.3 ms（trio，含其它 copyAggregateValue
   调用点），agg800 **452.2 ms**（trio）/ 571.3 ms（整 nominal lane），
   kg26x8 6.02 s；agg ladder 斜率 2.05（R²=1.000）。
3. **QV-006 flow 环境良构检查**（每次 join 2× O(B²)）：Full-KG 16.5 ms，
   但在 branch/loop-heavy 真实科学代码上灾难性主导——fdtd 24x24（仓库内真实
   WIP 科学负载）**3.52 s / 86% 的 contract flow**，branchloop 合成负载
   n=800 时 1.51 s（log-log 斜率 **2.58**，R²=0.999），gray_scott 12.8 ms。

**MEASURED**：历史候选大面积失效——RS-009（Full-KG 标量覆盖写内核总计
1.45 ms，其中 scan ~0.9 ms）、LS-013（位于 call kernel 内，kernel  envelope
仅 0.40 ms，5160 调用 / 18,696 examined）、LM-001（0 次中间插入，merge 含于
commit 12.2 ms）、LM-002（Full-KG save 1.36 ms）、QV-007（C≈0，冷）。

**裁定**：存在达到 GO 阈值的候选。恰好一个下一 Gate（§28）：
**F7-6R1 — QV-006 flow 环境良构检查的开销消除研究（research-only）**；
QV-011 为指定备份项。**F7-5R2 维持 NO-GO**（§34-10）。

## 2. Git truth

**PROVEN**：

```text
repository: /home/mingqi-zhang/dev/projects/DualJ
branch:     feat/dualj-0.0.3
start HEAD: 25c6ed9391d6bb425df4ad80ad4a02a5b34961e7
            (F7-5R1: study scalar overwrite registry lookup)
parent:     07a3e4c8e214b996bd31c8dec098b7b7223dc517
rescue:     /home/mingqi-zhang/dev/tmp/dualj-f7-6r0-20260827-102310
```

起始 tracked/cached diff 为空；rescue 含 HEAD/parent/branch/status/diff/stat/
numstat/log/worktree 快照与 95 个 protected untracked 文件的清单 + SHA-256。

本 Gate 的 production 改动**仅为 opt-in 插桩**（`DUALJ_PERF_DETAIL` 门控，
trace-off 逐字节行为不变）：

- `include/DualJ/Tool/PerfDetail.h`：新增计数器/计时器与 emit；
- `lib/DualJ/Source/SourceResultProducer.cpp`：assignment lane 拆分计时
  （nominal/aggregate Copy/Move/scalar self/init/overwrite）、aggregate Copy
  kernel/insert/provenance 子计时、LM-002 save/restore 计时、LS-009 调用点
  计数、provenance 扫描 examined 计数；
- `lib/DualJ/Source/SourceControlFlowAnalysis.cpp`：flow fixed-point 窄计时
  （iteration eval/backedge/join/wellformed/same-env/classify/stable pass +
  loop 迭代计数）；
- `lib/DualJ/Source/CallableInvocation.cpp`：LS-013 calls/examined 计数；
- `include/DualJ/Semantics/AggregateValueSemantics.h`：`findAggregateRecord`/
  `findAggregateChild` 增加可选 `examined` 出参（默认 nullptr，既有调用点
  行为不变）；`detail::copyAggregateValue` 入口验证/子树复制拆分计时。

无语义变化；未触碰 F7-4/F7-5 文件语义；未优化任何热点。

## 3. Frozen F7-4/F7-5 basis

**PROVEN（冻结输入，不以本批数字替换）**：

- F7-4：DEFAULT/AUTO = authority-validated artifact promotion（fail-closed
  replay）；REFERENCE = `DUALJ_ARTIFACT_PROMOTION=reference`；VERIFY =
  `=verify`。Full-KG 冻结批次 0.61 s → 0.32 s。本 Gate 未重开 F7-4。
- F7-5R1：RS-009 O(A·V) 真实但 Full-KG scan 0.829 ms、aggregate-800
  4.278 ms、heat 0 ms；Full-KG plausible net ~0.40 ms → **NO-GO TO F7-5R2
  （冻结）**。本 Gate 未实现 RS-009 production index，未把旧粗 assignment
  计时器重新包装成优化目标。

## 4. Safety / WIP

- **PROVEN**：任何编辑前 rescue 建于
  `/home/mingqi-zhang/dev/tmp/dualj-f7-6r0-20260827-102310/`（git-state.txt、
  untracked-list.txt、untracked-sha256.txt）。
- **PROVEN**：未使用任何 forbidden command（无 reset --hard / clean /
  restore / checkout -- / stash / rebase / amend / push / add . / add -A）。
- protected WIP 95 个文件全程只读；最终 SHA-256 复核见 §30。
- 生成负载全部在 rescue 目录下（`workloads/`），未触碰 `examples/` 既有文件。

## 5. Methodology

- **MEASURED 口径**：二进制 `build-release-f73i1/bin/dualj`（Release +
  asserts 配置，gcc，Ninja；本 Gate 在同一棵树原地重建）。
- 三套互不混用的计时口径：
  1. trace-off wall（`perf_counter` 包裹子进程，1 warmup + n=7，中位/mean/
     min/max）——真实用户体验；
  2. `DUALJ_PERF_TRACE=1` 相位（n=3 中位）——相位级归因；
  3. `DUALJ_PERF_DETAIL=1` 计数器/区段（n=3 中位）——精确内核归因。
- promotion 计数/计时：`DUALJ_ARTIFACT_PROMOTION_REPORT=stderr`
  （promoted/replayed/production_*_executions/validation_ns/assembly_ns/
  root_only_diagnostics_ns/replay_*）。
- REFERENCE 仅作诊断对照，全部显式标注 `[ref]`。
- 机器负载漂移（MEASURED）：同二进制同模式不同批次 Full-KG wall 在
  314–349 ms 间漂移；所有归因结论用**同批**内部计时器，跨批只比结构比率。
- 插桩开销（MEASURED，交错 A/B 6 对，detail OFF→ON wall）：Full-KG
  +2.17%（pair 中位 +4.21 ms），agg800 +2.42%，branchloop +1.57%，
  heat_zero −5.21%（噪声）；均在 <5% 阈值内，归因可信。
- 负载（§8 全覆盖）：A Full-KG probe 6x4（仓库既有，只读）；B
  aggregate-800 = Cell ladder `cell_calls_800.duj`（F7-3I1 生成器同形，
  含 50/100/200/400/800 ladder）；C `heat_zero_step_scalar_24x24.duj`；
  D `heat_equation_2d_neumann_scalar24x24_zero_step.duj`；E scalar-call-800
  （F7-4R0 同形 ladder 200/400/800）；F assignment-heavy
  `assignment_heavy_a2000_p1000.duj`（F7-5R1 生成器，seed 7509）；G
  field/aggregate-heavy 控制 `field_heavy_w8_n2000.duj`（2000 次宽 struct
  字段读）；H call-heavy 控制 `nested_call_d400.duj`（400 层嵌套调用）；
  I branch/loop-heavy 控制 `branch_loop_heavy_n{100,200,400,800}.duj`
  （每单位 1 if + 1 while）。G/H/I 为本 Gate 新建确定性生成器
  （`rescue/gen_controls.py`，SHA-256 manifest），**PERFORMANCE_DIAGNOSTIC_ONLY**。
- 补充真实负载（仓库既有 WIP，只读）：`gray_scott_2d_neumann_scalar24x24.duj`、
  `fdtd_2d_tez_dielectric_scattering_scalar24x24.duj`、
  `schwarzschild_full_kg_two_component_hartree_rabi_26x8.duj`（kg26x8）。

## 6. Current DEFAULT/AUTO baseline

**MEASURED（trace-off wall，最终二进制，n=7，1 warmup）**：

| workload | median ms | mean ms | min–max ms |
|---|---:|---:|---:|
| Full-KG | 349.02 | 346.82 | 334.67–357.92 |
| aggregate-800 | 1024.47 | 1038.14 | 975.69–1118.43 |
| heat_zero 24x24 | 45.55 | 45.54 | 44.11–47.93 |
| heat_neumann zero-step 24x24 | 47.11 | 46.96 | 44.70–48.67 |
| scalar-call-800 | 27.03 | 26.84 | 25.59–28.26 |
| assignment-heavy a2000 | 42.77 | 42.40 | 40.24–44.32 |
| field-heavy w8 n2000 | 37.03 | 37.60 | 36.33–39.90 |
| nested-call d400 | 16.87 | 16.93 | 15.79–18.26 |
| branch-loop n400 | 434.52 | 429.66 | 394.91–445.35 |

同批交错 A/B 的 OFF 臂（抗漂移参考）：Full-KG 314.78 ms、agg800 1039.78 ms、
heat_zero 52.73 ms、branchloop 428.31 ms。第一轮（插桩前二进制）Full-KG
中位 314.21 ms。**F7-6 批次基线：Full-KG DEFAULT/AUTO ≈ 315–349 ms**
（漂移区间；不替换任何 F7-4/F7-5 冻结数字）。

## 7. Phase profile（MEASURED，trace n=3 中位，ms）

| 相位 | Full-KG | agg800 | heat_zero | heat_neumann | scalar800 | assignheavy | fieldheavy | nestedcall | branchloop |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| load | 0.14 | 0.09* | 0.18* | 0.15* | 0.20* | 0.17* | 0.09* | 0.07* | 0.14* |
| parse | 12.52 | 4.0* | 9.88* | 9.78* | 5.20* | 7.05* | 5.44* | 1.88* | 11.03* |
| type_formation | 0.01 | 0.01* | ~0 | ~0 | ~0 | ~0 | 0.01* | 0.01* | ~0 |
| lexical_resolution | 7.95 | 2.5* | 5.92* | 6.98* | 2.63* | 3.15* | 2.32* | 1.22* | 7.65* |
| construction_resolution | 1.20 | 0.25* | 0.85* | 0.86* | 0.24* | 0.37* | 0.44* | 0.09* | 0.97* |
| contract_formation | 319.87 | 934.52 | 25.98 | 25.80 | 14.91 | 27.14 | 22.92 | 6.88 | 380.51 |
| control_flow | 0.01 | 0.002 | 0.003 | 0.002 | 0.002 | 0.003 | 0.002 | 0.35 | 0.002 |
| result_production | 0.01 | 0.003 | 0.003 | 0.002 | 0.002 | 0.002 | 0.002 | 0.34 | 0.001 |
| **total** | **347.84** | **943.17** | **45.60** | **45.99** | **24.34** | **40.84** | **37.95** | **12.46** | **400.86** |

（* = 取自同负载第一轮同口径批次，结构相同；全表跨两批但每列内部一致。）

**关键结构（MEASURED）**：所有 promote 全命中的负载中 `control_flow` 与
`result_production` 相位 ≈ 0（promotion 后这两个相位只剩 assembly move）。
**contract_formation 占 total 的 92%（Full-KG）至 99%（agg800/branchloop）**。
nestedcall（401 个小函数）是唯一 control_flow/result_production 非零的负载
（0.35/0.34 ms —— 401 次 assembly move），仍 <6%。

## 8. Promotion / replay 计数（MEASURED，DUALJ_ARTIFACT_PROMOTION_REPORT）

| workload | promoted | replayed | prod flow exec | prod result exec | validation ms | assembly ms | root diag ms | replay flow/result ms |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Full-KG | 11 | 0 | 0 | 0 | 1.06 | 0.017 | 0.0003 | 0/0 |
| agg800 | 2 | 0 | 0 | 0 | 0.50 | 0.007 | 0.0003 | 0/0 |
| heat_zero | 2 | 0 | 0 | 0 | 0.35 | 0.005 | 0 | 0/0 |
| heat_neumann | 2 | 0 | 0 | 0 | 0.35 | 0.004 | 0 | 0/0 |
| scalar800 | 2 | 0 | 0 | 0 | 0.35 | 0.007 | 0 | 0/0 |
| assignheavy | 1 | 0 | 0 | 0 | 0.21 | 0.005 | 0 | 0/0 |
| fieldheavy | 1 | 0 | 0 | 0 | 0.27 | 0.006 | 0.0004 | 0/0 |
| nestedcall | 401 | 0 | 0 | 0 | 0.83 | 0.72 | 0 | 0/0 |
| branchloop | 1 | 0 | 0 | 0 | 0.55 | 0.004 | 0 | 0/0 |

**MEASURED**：本负载族全部 100% promote、0 replay；promotion 机制总成本
（validation+assembly+root diag）Full-KG 约 1.1 ms（0.3%），最大为
nestedcall 的 1.55 ms（按函数数缩放，~3.9 µs/函数）。kg26x8 的 `main` 在
64 MiB 默认预算下确定性 budget miss → replay（F7-4R2C 冻结行为；其
production 相位非零即来源于此，见 §16）。

## 9. Updated linear-search census（MEASURED；Full-KG 为默认主列）

| ID | Calls（Full-KG） | Examined | Time | % wall | 当前分类 |
|---|---:|---:|---|---|---|
| LS-001 findScope | 0 | 0 | — | 0 | DORMANT |
| LS-002 findDeclaration | 292 | 5,917 | 含 lexical 相位 | <0.1 | BOUNDED/HARMLESS |
| LS-003 findDeclarationForBinding | 2,289 | 629,184 | 亚毫秒级（envelope：含于 result walk） | <1 | ACTIVE+CHEAP |
| LS-004 findCallable | 11* | ~16* | — | ~0 | BOUNDED/HARMLESS |
| LS-005 findMathematicalOccurrence | 0 | 0 | — | 0 | DORMANT |
| LS-006 lexicalDeclarationAt | 430 | 97,144 | 亚毫秒 | <1 | ACTIVE+CHEAP |
| LS-007 field parent inWorld scan | 1,912（与 LS-008 合并计时） | 4,689,652* | 合计 8.5–10.1 ms | ~2.9 | **ACTIVE+MATERIAL（小）** |
| LS-008 field child inWorld scan | 同上 | 4,696,432* | 同上 | 同上 | **ACTIVE+MATERIAL（小）** |
| LS-009 findAggregateChild | 1,912 | 432,084 | 未单独计时；envelope 为 field 路径残差 | <1 | ACTIVE+CHEAP |
| LS-010 ownsCleanup | 含 observe 路径 | — | result_call_observe_ns envelope 0.60 ms | <0.2 | ACTIVE+CHEAP |
| LS-011/012 resolve* | 863 调用点 | 有界 | result_call_resolve_ns 2.82 ms 含之 | ~0.8 | ACTIVE+CHEAP |
| LS-013 findCallerBinding | 5,160 | 18,696（avg 3.6） | kernel envelope 0.40 ms | 0.1 | **ACTIVE+CHEAP（降级）** |
| LS-014 findConstruction | — | — | construction_resolution 相位 1.20 ms | 0.3 | ACTIVE+CHEAP |
| LS-015/016 type 侧 | — | — | type_formation 0.01 ms | ~0 | BOUNDED/HARMLESS |
| LS-017–LS-022 | 有界 | — | — | ~0 | BOUNDED/HARMLESS / NOT ON CHECK PATH（LS-019/020） |

（* examined 为第一轮批次值；promotion 下单 pass，计数约为历史两 pass 的一半。）

**MEASURED**：当前最贵的线性搜索是 **LS-007/LS-008 field 世界扫描**
（Full-KG 8.5–10.1 ms；kg26x8 上 2.54 s，见 §16）。历史 "LS-013 含于
call args 26.9 ms" 的归因被推翻：args envelope（当前 16.9 ms）是**参数表达式
求值**，LS-013 本体所在的 kernel envelope 只有 0.40 ms。

## 10. Updated RS/QV/LM census（MEASURED）

| ID | Complexity | Calls（Full-KG） | Time（Full-KG） | Scaling 证据 | 当前分类 |
|---|---|---:|---:|---|---|
| RS-001 deriveProvenance | O(V+M+P+C)/次 | 1,912 derives | 含 field 路径；未单列 | — | ACTIVE+CHEAP（当前负载族） |
| RS-002 snapshotAbstractBindings | O(B·(D+B)) | 11 snapshot calls / 70,877 examined | 亚毫秒 | — | ACTIVE+CHEAP |
| RS-003 prepareFrame scan | O(F·(D+Diag)) | 11 / 4,851 | 亚毫秒 | — | ACTIVE+CHEAP |
| RS-004 cleanup 内核前置 | O(C²) | 冷（C≈0） | ~0 | — | DORMANT（当前负载族） |
| RS-005 退休标记 | O(9·C) | result_assign_retire_ns=0 | 0 | — | DORMANT |
| RS-006 flow 环境比较家族 | O(B²)/迭代 | 含 join/classify | 含 §13 | branchloop 斜率 2.58 | **ACTIVE+MATERIAL（与 QV-006 同族）** |
| RS-007/008 | 有界 | — | — | — | BOUNDED/HARMLESS |
| RS-009 标量覆盖写 registry 扫描 | O(A·V) | 308 overwrites / 616 lookups | scan ~0.9 ms；scalar overwrite 内核总 1.45 ms | F7-5 冻结 | **RESOLVED-AS-NEGLIGIBLE（NO-GO 维持）** |
| QV-005 authoritative 一致性 | O(M·(alloc+k)) | 850（全 lane 合计） | 23.6 ms（全 lane；其中实例化道 17.9 = aggregate_qv06_ns） | agg 斜率 2.05 | **ACTIVE+MATERIAL** |
| QV-006 flow 环境良构 | O(B²)/检查 | 270 checks（Full-KG） | 16.5 ms（Full-KG）；fdtd **3.52 s**；branchloop n800 1.51 s | **斜率 2.58（R²=0.999）** | **ACTIVE+MATERIAL（P0-class）** |
| QV-007 cleanup 良构 | O(C²) | C≈0 | ~0 | — | DORMANT（当前负载族） |
| QV-008/009 | O(S²)/O(R²) | 函数级 | 未观测到 | — | UNKNOWN→ACTIVE+CHEAP（当前负载族） |
| QV-010 | — | — | — | — | RESOLVED（F7-3，保留 lineage） |
| **QV-011（新）** aggregate 赋值道全注册表再验证簇 | 每 whole-aggregate Copy：O(M log M + E log E + V log V) | 192（Full-KG）/ 800（agg800） | trio：Full-KG 36.3 ms / agg800 **452.2 ms** / kg26x8 6.02 s | **agg 斜率 2.05（R²=1.000）** | **ACTIVE+MATERIAL（P0-class，新发现）** |
| LM-001 中间插入 | O(V) memmove | 0 次中间插入；374 merge / 2.12M elements | 含 commit 12.2 ms | — | DORMANT（F7-4R0 结论复核成立） |
| LM-002 Frame 快照 | O(state) | 7 save + 7 restore | 1.47 ms | branchloop save 斜率 2.14（n800 36.5 ms） | ACTIVE+CHEAP（Full-KG）/ LATENT（loop-heavy） |

## 11. LS-007/008/009 field family（MEASURED）

| workload | field accesses | parent examined | child examined | scan ns（LS-007+008） | LS-009 calls | LS-009 examined |
|---|---:|---:|---:|---:|---:|---:|
| Full-KG | 1,912 | 4,689,652 | 4,696,432 | 8.50–10.08 ms（两批） | 1,912 | 432,084（avg 226） |
| agg800 | 800 | 3,521,200 | 3,522,000 | 6.23–8.72 ms | 800 | 640,800（avg 801） |
| heat ×2 | 0 | 0 | 0 | 0 | 0 | 0 |
| fieldheavy | 2,000 | 36,000 | 45,000 | 0.24–0.26 ms | 2,000 | 4,000（avg 2） |
| kg26x8（detail 单跑） | — | — | — | **2.54 s** | — | — |

**MEASURED**：promotion 后 field 世界扫描只剩单 pass，Full-KG 从历史的
16.6 ms（两 pass）降到 8.5–10.1 ms，占总 wall ~2.9%——仍是**当前最贵的
线性搜索**，但绝对值低于 10 ms 细分阈值；agg ladder 上斜率 1.93。kg26x8 规模
下它重新变得显著（2.54 s）。LS-009 examined 量级与 LS-007/008 的 1/10 相当，
envelope 微小。**裁定：field lookup 家族在当前主负载上 ACTIVE+MATERIAL（小），
在 kg26x8 级负载上 MATERIAL；不单独立 Gate，记入 QV-011/field 组合的
跨负载证据。**

## 12. LS-013 call/binding family（MEASURED）

- 总 call 处理 envelope（result_call_ns，Full-KG 222.5 ms）分解：args 16.9 /
  resolve 2.8 / observe 0.6 / **kernel 0.40** / result 201.1 ms。
- **LS-013 `findCallerBinding` 位于 kernel 内**（`CallableInvocation.cpp:26`，
  由 `validateAuthorityContinuity` 每 DirectSource 参数调用）：Full-KG 5,160
  调用 / 18,696 examined（avg 3.6）；heat 1,728/1,728（avg 1.0）；nestedcall
  798/798。kernel envelope 全部负载 ≤1.1 ms。
- **裁定：历史 "call args 26.9 ms 内的 LS-013" 归因不成立**——args 计时器
  包裹的是参数表达式求值（`analyzeNode` per argument），不是 binding 查找。
  LS-013 降级为 ACTIVE+CHEAP / BOUNDED（callerState 在非 consume 路径只含
  authority bindings）。无需独立优化。
- result_call_resolve_ns（含 LS-011/012 resolve* 与 contract 解析）Full-KG
  2.82 ms，agg800 6.05 ms——有界小项。

## 13. Flow family（MEASURED；QV-006/RS-006）

新窄计时器（全部为 inclusive envelope；`flow_join_ns` 内含
`flow_wellformed_ns`（每 join 2 次 O(B²) 检查）；`flow_iteration_eval_ns` 与
`flow_stable_pass_ns` 内含嵌套 loop/if 的 join）：

| workload | contract_flow | iter eval | stable pass | join | 其中 wellformed | backedge | same env | classify | loop calls / iterations |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Full-KG | 43.01 | 14.37 | 17.26 | 16.57 | 16.51 | 0.68 | 0.002 | ~0 | 12 / 12 |
| agg800 | 7.79* | ~0 | ~0 | 0 | 0 | ~0 | — | — | 0 |
| heat_zero | 16.89 | 6.02 | 7.00 | 0.76 | 0.62 | 0.11 | 0.04 | ~0 | 1 / 1 |
| heat_neumann | 16.50* | 6.08* | 7.09* | 0.77* | 0.63* | 0.12* | — | — | 1 / 1 |
| branchloop n400 | 384.20 | 1.71 | 37.06 | **219.26** | **218.77** | 35.42 | 0.04 | ~0 | 400 / 400 |
| fdtd 24x24（detail 单跑） | 4,085.1 | 2,230.9 | 1,835.2 | **3,521.5** | **3,517.8** | 0.35 | ~0 | 0 | 1 / 1 |
| gray_scott 24x24（detail 单跑） | 79.8 | 27.5 | 26.9 | 12.8 | 12.8 | 0.31 | ~0 | 0 | 1 / 1 |
| kg26x8（detail 单跑，含 replay） | 4,702.3 | 2,983.8 | 3,065.8 | 7,610.0 | 7,604.1 | — | — | — | — |

**MEASURED 结论**：
- F7-4 消除了 production 侧第二遍 flow（Full-KG 历史两pass 67.4 ms → 单pass
  ~37–43 ms；ref 对照 control_flow 相位 35.4–38.1 ms 验证了被消除的部分）。
- **QV-006 是当前 flow 内唯一超线性项**：branchloop log-log 斜率 2.58
  （join/wellformed），fdtd 上 2,336 次良构检查 = 3.52 s（占该负载 detail 总计
  ~82–86%）。Full-KG 上 join/wellformed 16.5 ms 低于 20 ms 细分阈值，但
  scaling 风险为全 census 最高。
- heat 的 flow 成本**不是** QV-006（join 仅 0.76 ms），而是 **fixed-point
  结构本身的 body 重执行**：1 次 probe 迭代（iter eval 6.0 ms）+ 1 次 stable
  pass（7.0 ms），即同一 ~580 语句 loop body 被 flow 走查约 2 遍，再加
  result 阶段 representative concrete 走查（contract_result 8.6 ms）。
- kg26x8 的 flow_* 计数器含 replay 侧（main budget miss → production 重跑），
  因此 join 7.61 s > contract_flow 4.70 s——两条 pass 合计口径。

## 14. QV-005（MEASURED）

`isAggregateRegistryAuthoritativelyConsistent`（O(M) + 每记录 schema 派生分配）
当前跨全部调用点计时（新 `qv005_*`，含实例化道既有 `aggregate_qv06_ns`
envelope 作为子集）：

| workload | qv005 calls | records examined | qv005 总 ms | 其中实例化道（qv06） | 赋值/构造道（差值） |
|---|---:|---:|---:|---:|---:|
| Full-KG | 850 | 171,046 | 23.6 | 17.9 | ~5.7 |
| agg800 | 1,607 | 1,280,001 | 113.2 | 52.7 | ~60.4 |
| fieldheavy | 11 | 1 | 0.000 | 0 | ~0 |

**MEASURED**：历史 ~29 ms（两 pass）已拆分：实例化道 17.9 ms（F7-3 已优化
版本）+ **赋值道 ~5.7 ms（Full-KG）/ ~60.4 ms（agg800）——后者属于 QV-011
簇**（§15/§16）。QV-005 本体复杂度 O(M)+分配；其 agg 斜率 2.05 来源于"每
assignment/实例化 × 全注册表"的调用结构，不是单次检查内部。

## 15. scratch / copy / commit（MEASURED，Full-KG / agg800，ms）

| 子项 | Full-KG | agg800 | 性质判定 |
|---|---:|---:|---|
| scratch_build | 28.45 | 74.56 | **混合**：F7-3I3 共享 scratch 的构建；部分是后续验证的必需输入，部分可复用性未知 → UNKNOWN 残余 |
| prospective copy | 17.92 | 54.00 | 语义必需的副本构造（产物本身） |
| prepare（含 freshness 17.5 / 29.0 子项） | 18.61 | 32.61 | freshness 为逐调用全注册表扫描家族 |
| commit（含 LM-001 merge 2.12M/3.52M elements） | 12.18 | 20.67 | 必需提交 + merge 搬运 |
| QV3-04 scratch-aware 一致性 | **65.26** | **207.19** | 每调用一致性验证（F7-3 已优化形态） |
| QV3-03 类型一致性 | 22.60 | 105.85 | 同上 |
| QV3-02 拓扑良构 | 14.56 | 53.26 | 同上 |
| 赋值道 aggregate Copy kernel 内三验证（QV-011） | 36.34 | **452.24** | **每次赋值重验证全注册表；冗余性高（INFERENCE）** |
| 赋值道 provenance 追加 | 2.58 | 21.41 | 每值 O(P) 扫描（17.6M examined @agg800）；部分冗余 |
| 赋值道 registry insert | 0.49 | 4.84 | 必需提交 |

**MEASURED/INFERENCE**：并非所有 copy 都是债务——prospective copy 与 commit
是语义输出构造；但 QV-011 三验证与 provenance 追加的 O(P) 扫描是"对只追加
未改前缀的重复全量工作"，属于**冗余临时工作**候选（证明负担见 §26）。

## 16. New hotspots（MEASURED/PROVEN）

本 Gate 新识别/精确定名：

- **QV-011 — aggregate 赋值道全注册表再验证簇**（PROVEN 源码路径 +
  MEASURED 分解）：`applyCanonicalAssignment` nominal lane（`SourceResultProducer.cpp:3700+`）
  → `source::copyAggregateValue`（`SourceAggregateSemantics.h:136`，内含 QV-005）
  → `semantics::detail::copyAggregateValue`（`AggregateValueSemantics.h:834+`）
  入口三验证 `isAggregateRegistryWellFormed`（O(M log M + E log E)，含排序与
  多次分配）+ `isAggregateRegistryTypeCoherent` + `isAggregateValueRegistryCoherent`
  （O(V log V) 排序），**每次 whole-aggregate Copy 赋值全量重跑**。Full-KG
  192 次调用 36.3 ms（trio）；agg800 800 次 452.2 ms（斜率 2.05，R²=1.000）；
  kg26x8 6.02 s。对比：同一 kernel 内真正的递归子树复制仅 2.6 ms（Full-KG）/
  18.4 ms（agg800）。**历史 "assignment 80.3 ms envelope" 的精确内核就是它，
  不是 RS-009**——RS-009 冻结教训的第二次实例化（粗计时器 ≠ 内核）。
- **flow 环境良构在 branch-heavy 真实科学代码上的主导地位**（fdtd：
  QV-006 = 3.52 s / ~86% contract flow）。旧 census 记 QV-006 为 "latent"，
  本 Gate 首次在仓库内真实负载上测得其主导。
- **kg26x8 的 replay 放大**：main budget miss → production 重跑
  （result_production 相位 28.8 s，detail 批），其内 instantiation 与 flow
  成本再现一次；这是 F7-4R2C 已刻画的冻结行为，非新缺陷，但它使 QV-006/
  QV-011/LS-007 在该负载上双倍显影。

## 17. Full-KG ranking（MEASURED，按 plausible removable net 排序）

当前 DEFAULT/AUTO Full-KG（trace total 347.84 ms 批次；detail 批计数一致）
剩余 frontend 成本前五：

| # | 项 | ms | 性质 | plausible removable |
|---|---|---:|---|---|
| 1 | aggregate 实例化家族合计 | 188.5 | 结构性（F7-3 n² 族形态）；内部最大单项 QV3-04 65.3 | 见 §23，不确定 |
| 2 | **QV-011 赋值道再验证簇**（nominal lane 48.5 中的 trio+lane-QV-005） | ~42.0 | 每次赋值全注册表重验证 | **~30–36 ms** |
| 3 | flow 分析合计（join/QV-006 16.6 + stable 17.3 + iter-eval 14.4，envelope 互叠） | 43.0 | 每 join 2×O(B²) + body 重执行 | ~15–25 ms |
| 4 | call args 参数求值 envelope | 16.9 | 逐节点表达式求值（非查找） | 小 |
| 5 | parse 12.5 / field 世界扫描 LS-007/008 10.1 / lexical 8.0 | ~30.6 | 线性输入规模成本 + 唯一大线性扫描 | 小–中 |

参考对照（[ref] 标签，诊断用途）：forced REFERENCE total 646.0 ms，其中
control_flow 38.1 + result_production 260.7 —— **F7-4 消除的部分 ≈ 299 ms**，
与冻结结论一致。

## 18. aggregate-800 ranking（MEASURED）

agg800（trace total 943.2 ms / wall ~1024 ms）：

| # | 项 | ms | 斜率（log-log） |
|---|---|---:|---:|
| 1 | **QV-011 nominal Copy 赋值道**（kernel 544.0 = trio 452.2 + lane-QV-005 ~60 + subtree 18.4；+ insert 4.8 + provenance 21.4） | **571.3** | 2.03–2.05（R²≥0.999） |
| 2 | aggregate 实例化（call result 道）：qv04 207.2 + qv03 105.8 + scratch 74.6 + copy 54.0 + qv02 53.3 + qv06 52.7 + prepare 32.6 + freshness 29.0 + commit 20.7 | 597.4 | 2.01 |
| 3 | scalar overwrite 道（RS-009 所在） | 7.2 | 1.88 |
| 4 | field 世界扫描 | 8.7 | 1.93 |
| 5 | parse/lexical/flow | ~10 | ~1.0 |

（#1 与 #2 分别归属 assignment 与 call-result 两条 envelope，不重叠；
合计 1168 ms > trace total，因 detail 批 wall 膨胀 + 批次差异，比率可信。）

## 19. heat / heatmap ranking（MEASURED）

两个 heat 24x24 负载（wall 45.6 / 47.1 ms，trace total 42.5–45.6 / 44.0–46.0 ms）：

| # | 项 | ms（zero / neumann） | % wall | 算法原因 |
|---|---|---:|---:|---|
| 1 | **flow fixed-point body 重执行**（iter-eval 6.0/6.1 + stable 7.0/7.1；join/QV-006 仅 0.76/0.77） | ~13.0 / ~13.2 | ~28% | 单个大 loop body（~580 语句）probe+stable 两遍 flow 走查 |
| 2 | parse | 9.9 / 9.8 | ~21% | 纯源码规模线性（~3000 行） |
| 3 | contract result walk（representative concrete） | 8.6 / 8.3 | ~18% | 同 body 第三遍（concrete）走查；call 1.3 + assign 0.25 + 逐节点残差 ~7 |
| 4 | lexical_resolution | 5.9 / 7.0 | ~14% | 线性 |
| 5 | promotion 机制 | ~0.36 | <1% | 可忽略 |

**MEASURED 裁定**：heat/heatmap 编译由"**同一函数体的多遍走查结构**"
（flow probe + flow stable + concrete result）+ 线性前端（parse/lexical）
支配；RS-009、aggregate、field、QV 家族全部 ≈ 0（F7-5 的 heat 结论在更细
粒度下复核成立）。heat ladder（8x8→24x24，按 cells 拟合）：total 斜率 1.04、
flow 1.13、parse 1.05、result 1.15——**全部近似线性，无渐进病理**。

## 20. scalar / control ranking（MEASURED）

- scalar-call-800（wall 27.0 ms）：contract formation 14.9（flow 5.0 +
  result 6.6）；parse 5.2；call 机制本身 1.9 ms / 801 调用点——**通用
  call/result 机制廉价**（F7-4R0 结论复核成立）。
- assignment-heavy a2000（wall 42.8 ms）：parse 7.1 + lexical 3.2 +
  contract 27.1（flow 5.0 + result 10.8）；scalar overwrite 内核 5.5 ms /
  2000 次（含 RS-009 scan）；**无量级惊喜**。
- field-heavy（wall 37.0 ms）：2000 字段读，field 扫描仅 0.24 ms（V 小）；
  assign overwrite 4.5 ms；成本主体是 parse 5.4 + result walk 8.7 + flow 3.3。
- nested-call d400（wall 16.9 ms）：401 函数全部 promoted；assembly 0.72 +
  validation 0.83 ms 按函数数缩放可见但小；prepare_frame_scan 401 调用 /
  321,602 examined（O(F·D)，亚毫秒-低毫秒级）。
- **branch-loop n400（wall 434.5 ms）——本 Gate 最意外的合成负载**：
  flow 384.2 ms（82–88%），其中 QV-006 wellformed 218.8 ms；n=800 时
  flow 1.94–2.15 s / total 2.2–2.4 s。

## 21. Scaling experiments（MEASURED；log-log 斜率，R²）

| ladder | 指标 | 斜率 | R² | 端点值 |
|---|---|---:|---:|---|
| agg（n=50..800） | trace total | 1.87 | 0.996 | 6.6→1163.6 ms |
| agg | aggregate 实例化 | 2.01 | 0.999 | 2.0→533.3 ms |
| agg | **赋值 nominal Copy 道** | 2.03 | 1.000 | 1.8→505.6 ms |
| agg | **QV-011 trio** | **2.05** | 1.000 | 1.3→407.6 ms |
| agg | qv005 全 lane | 2.05 | 1.000 | 0.3→98.8 ms |
| branchloop（n=100..800） | trace total | 2.14 | 0.996 | 25.7→2406.0 ms |
| branchloop | contract flow | 2.31 | 0.998 | 16.7→2147.7 ms |
| branchloop | **flow join / wellformed（QV-006）** | **2.58** | 0.999 | →1510.1 ms |
| branchloop | flow backedge | 2.04 | 1.000 | →141.3 ms |
| branchloop | lm002 save | 2.14 | 0.999 | →36.5 ms |
| heat（cells=64..576） | trace total | 1.04 | 0.998 | 4.8→63.6 ms |
| heat | contract flow | 1.13 | 0.999 | 1.2→21.1 ms |
| scalar-call（200..800） | trace total | 1.00 | 0.991 | 5.3→29.4 ms |
| assign（a50..a1000 p100） | trace total | 0.62 | 0.940 | 1.8→12.1 ms |

**判读（INFERENCE）**：agg 族是"调用数 × 全注册表"的干净 O(n²)（大常数
来自排序/分配）；branchloop 的 2.58 来自"join 数 O(n) × 每 join O(B²)、
B=O(n)"的 O(n³) 路径（部分被收敛早停稀释）；QV-006/QV-011 都是**真实渐近
病理**而非大常数。heat/scalar/assign 族线性或亚线性，无病理。

## 22. Inclusive / exclusive timer discipline

本 Gate 全部 envelope 关系（防重复计数）：

- `result_call_ns` = args + resolve + observe + kernel + result + 残差；
  `result_call_result_ns` 内含 `aggregate_instantiation_total_ns`。
- `result_assign_ns` ⊃ nominal lane ⊃ aggregate Copy ⊃ kernel ⊃
  （trio 验证 + lane QV-005 + subtree）；`assign_scalar_overwrite_ns` 内含
  RS-009 scan。标量三道（self/init/overwrite）+ nominal + 前段残差 =
  result_assign_ns。
- `qv005_ns`（全 lane）⊃ `aggregate_qv06_ns`（实例化道）；差值 = 赋值/构造道。
- `contract_flow_ns` 内：`flow_join_ns` ⊃ `flow_wellformed_ns`；
  `flow_iteration_eval_ns` / `flow_stable_pass_ns` 内含嵌套 if/loop 的 join
  计时（沿 loop 嵌套树的 inclusive envelope）。branchloop/fdtd 无嵌套 loop，
  各 envelope 不互叠（join 219.3 + stable 37.1 + iter-eval 1.7 + backedge
  35.4 ≈ 293.5 ≤ flow 384.2，残差 ~90 ms 为 if 分支分析/arena set 搅动等）。
- `aggregate_prepare_ns` 内含 freshness 子计时；实例化子项合计略高于
  total（±5%），以 envelope 标注。
- `contract_formation` 相位（trace）与 `contract_flow_ns + contract_result_ns`
  （detail）在不同 run 测得，不跨模式做闭合。
- promotion report 的 `validation_ns` 不在任何 PERF_TRACE 相位内（位于
  contract_formation 与 control_flow 之间的相位空白）；`assembly_ns` 与
  control_flow/result_production 相位重叠（F7-4 已知陷阱，本 Gate 遵守）。

## 23. Candidate economic models

**QV-011（aggregate 赋值道再验证簇）**：

| 负载 | gross（trio + lane QV-005） | unavoidable residual（INFERENCE：每次赋值至少一次新记录子集验证 + 提交） | plausible removable net |
|---|---:|---:|---:|
| Full-KG | ~42 ms（trio 36.3 + ~5.7） | ~3–6 ms | conservative ~20 / **plausible ~30–36** / optimistic ~40 ms |
| agg800 | ~512 ms | ~20–40 ms | **plausible ~450 ms** |
| kg26x8 | ~6.0 s（+replay 侧再现） | — | 秒级 |

实现路径（HYPOTHESIS，非本 Gate 产出）：注册表 append-only  epoch 增量验证
或 mutation-epoch 缓存 + rollback 失效；证明负担中等（快照/rollback 正确性 +
exact-equivalence oracle，F7-3/F7-5 范式可直接借用）。

**QV-006（flow 环境良构）**：

| 负载 | gross | plausible removable net |
|---|---:|---:|
| Full-KG | 16.5 ms | ~13–15 ms |
| fdtd 24x24（真实科学 WIP） | **3.52 s** | **~3.3 s**（良构检查为纯防御性 predicate；INFERENCE） |
| branchloop n800 | 1.51 s | ~1.4 s |
| gray_scott 24x24 | 12.8 ms | ~11 ms |
| kg26x8 | 7.6 s（含 replay 侧） | 秒级 |

实现路径（HYPOTHESIS）：`isDataflowEnvironmentWellFormed` 是环境内容的纯
谓词，而环境由 `FlowStateArena` intern（state-ID 相等即内容相等，已有 O(1)
短路证据）——按 (arena, stateID) memoize 或构造函数级不变量证明；证明负担
中低。

**QV3-04 / scratch / qv03（实例化道）**：gross Full-KG 65.3/28.5/22.6 ms；
已是 F7-3 exact-equivalent 形态，进一步削减需要跨调用共享/增量化的新研究；
plausible removable 不确定（UNKNOWN），证明负担较高。

**flow body 重执行（heat 主导项）**：gross heat ~13 ms；probe/stable/concrete
三遍走查的合并属结构性研究；plausible heat ~6–9 ms（~15–20% wall），但不达
Full-KG 20 ms 线。

**LS-007/008 field 扫描**：gross Full-KG 8.5–10.1 ms；plausible ~7 ms；
不达线；kg26x8 2.54 s 记入跨负载证据。

## 24. Cross-workload comparison（MEASURED 摘要矩阵，ms）

| 候选 | Full-KG | agg800 | heat×2 | fdtd | gray_scott | branchloop400 | kg26x8 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 实例化家族 | 188.5 | 597.4 | 0 | 0 | 0 | 0 | 41,749（含 replay） |
| QV-011 赋值道 | 48.5 | 571.3 | 0 | 0 | 0 | 0 | 8,788（lane） |
| flow 合计 | 43.0 | 7.8 | 16.9/16.5 | 4,085 | 79.8 | 384.2 | 4,702（+replay 侧 7,610 join） |
| 其中 QV-006 wellformed | 16.5 | 0 | 0.6/0.6 | **3,517.8** | 12.8 | **218.8** | 7,604 |
| LS-007/008 field | 10.1 | 8.7 | 0 | 0 | 0 | 0 | 2,541 |
| parse+lexical | 20.5 | 6.5 | 15.8/16.8 | 56.2* | 76.7* | 18.7 | 284.8 |
| promotion 机制 | 1.1 | 0.5 | 0.36 | ~0.5 | ~0.4 | 0.6 | — |

（fdtd/gray_scott parse+lexical 由相位行得出；kg26x8 为 detail 单跑口径。）

## 25. Current P0/P1/P2/P3 classification

- **P0-class（达 GO 阈值的 ACTIVE+MATERIAL）**：
  - **QV-006** flow 环境良构 O(B²)/join——真实科学负载主导（fdtd 86%），
    最差斜率 2.58；
  - **QV-011** aggregate 赋值道再验证簇——Full-KG 唯一单项 ≥20 ms
    plausible（~30–36 ms），agg800 ~45%。
- **P1（material 但证据/经济性不足或不达线）**：QV3-04（65.3 ms 但已优化
  形态，残余收益 UNKNOWN）；scratch_build；flow body 重执行（heat 主导，
  不达 Full-KG 线）；LS-007/008（Full-KG ~10 ms，kg26x8 2.5 s）。
- **P2**：call args envelope、parse/lexical（线性）、prepare/freshness、
  commit、provenance 追加 O(P) 扫描、LM-002（loop-heavy 上 LATENT）。
- **P3 / 降级 / 关闭**：LS-001/002/004/005/006/010/011/012/014–022
  （bounded/cheap/dormant）；**LS-013（kernel 0.40 ms，降级）**；
  RS-001/002/003/004/005/007/008；LM-001（0 中间插入复核）；QV-007（C≈0）；
  **RS-009（冻结 NO-GO 复核成立）**；QV-010（RESOLVED，保留 lineage）。

## 26. Top candidate proof burden

- **QV-006**：需证明 memoized/构造保证的良构性与逐次重查 predicate 全等
  （含 arena 内容寻址语义无 hole、join/set 产物封闭）；oracle 方案直接
  （shadow 重查 + fail-fast，F7-5 范式）。风险：**中低**。
- **QV-011**：需证明 append-only 区间的验证结果可随 epoch 复用、rollback/
  restore 正确失效、跨 Frame 不串扰；验证器本身是 exact-equivalent 排序版，
  谓词纯。风险：**中**。
- 两者均不得改变任何 accept/reject 语义与诊断；均可在 VERIFY/shadow 模式下
  先建 oracle 证据。

## 27. GO / NO-GO candidates

| 候选 | Full-KG plausible | 科学/聚合负载收益 | 判定 |
|---|---:|---|---|
| **QV-006** | ~13–15 ms（单独不达 20 ms 线） | **fdtd ~3.3 s（~86%）、branchloop n800 ~1.4 s、gray_scott ~11 ms、kg26x8 秒级** | **GO 候选（§28 第二臂：重要科学负载实质改善）** |
| **QV-011** | **~30–36 ms（达 20 ms 线）** | agg800 ~450 ms（~45%）、kg26x8 秒级 | **GO 候选（第一臂 + 第二臂）** |
| QV3-04/scratch/qv03 | UNKNOWN（已优化形态） | agg 族显著但路径不明 | NO-GO（证据不足，需先研究） |
| flow body 重执行 | heat ~6–9 ms | heat ~15–20% | NO-GO（不达线，记入未来候选） |
| LS-007/008 | ~7 ms | kg26x8 2.5 s | NO-GO（单独不达线） |
| RS-009 | 0.40 ms | — | **NO-GO 维持（冻结）** |

## 28. Exactly one next Gate

**INFERENCE — 恰好一个：F7-6R1 — QV-006 flow 环境良构检查开销消除研究
（research-only）。**

理由（§27 评分规则：当前绝对时间 / scaling 风险 / 语义与实现复杂度 /
跨负载收益）：

1. **最大的真实负载支配**：fdtd_2d_tez_dielectric_scattering_scalar24x24
   （仓库内真实科学 WIP 负载）detail 总计 ~4.3 s 中 QV-006 占 3.52 s
   （~82–86%）；branchloop 合成负载证明斜率 2.58 的渐近病理；kg26x8 上
   7.6 s（含 replay 侧）。
2. **最低证明风险路径**：良构性是 interned arena 状态的纯谓词，
   memoization/构造不变量 + shadow oracle 是 F7-3/F7-5 已验证的范式。
3. QV-011 为**指定备份**（若 F7-6R1 NO-GO，则 QV-011 研究 gate：
   Full-KG ~30–36 ms + agg800 ~450 ms，同样达双臂阈值）。
4. heat 的多遍走查结构（§19）与本 Gate 范围外的实例化道残余（QV3-04）
   记入未来候选，均不在 F7-6R1 内。

## 29. Explicit non-actions

未做：任何 production 优化；F7-5R2（RS-009 index）；F7-4 重开或改动；
container redesign；map/index 插入；flow 算法重写；QV/LS 实现；HPC/Array/
SIMD/GPU；runtime 数值优化；root-level 语义修复；protected examples/WIP 修改；
`git add .` / `git add -A`；push。插桩全部 `DUALJ_PERF_DETAIL` opt-in，
trace-off 行为不变（§5 A/B 验证 + §30 回归）。

## 30. Regression

**MEASURED（最终树，含全部插桩）**：

- 全部 **61 个 `check-dualj-*` 目标**：ninja 整体退出码 0；输出全文无
  failure（日志归档 `rescue/evidence/check-dualj-all.log`）。目标数与冻结
  基线一致（61；本 Gate 未新增独立 target）。
- F7-4 默认 promotion 行为未变（未触碰 promotion/witness/validation/
  assembly/replay 路径；§8 计数与 F7-4 冻结语义一致）。

## 31. Standalone lit

**MEASURED**：`check-standalone`：60 discovered，**56 passed /
4 unsupported / 0 failed** —— 与冻结基线逐数字一致。

## 32. Final status

F7-6R0 **COMPLETE**。post-F7-4 DEFAULT/AUTO 的剩余 frontend 时间已按精确
内核重新归因与排序；旧排序（QV-005 29 ms / LS-013 26.9 ms envelope /
RS-009 / scratch_build 等）全部重测，历史假设大面积失效（§9–§15）。
新增 QV-011 编号；QV-006 从 latent 升级为实测 P0-class。恰好一个下一 Gate：
F7-6R1（QV-006，research-only），QV-011 为指定备份。protected WIP 95/95
SHA-256 复核一致（提交前最终核验见 git truth 附录）。未 push。

---

## 附录 A：直接问题回答（§34）

1. **当前 DEFAULT/AUTO Full-KG wall**：≈ 315–349 ms（交错 A/B OFF 臂
   314.78 ms 中位；n=7 顺序批 349.02 [334.67–357.92]；漂移已标注）。
2. **Top five 剩余 frontend 成本**：① aggregate 实例化家族 188.5 ms；
   ② QV-011 赋值道再验证 ~42 ms；③ flow 分析 43.0 ms（含 QV-006 16.5）；
   ④ call args 求值 envelope 16.9 ms；⑤ parse 12.5 / field 扫描 10.1 /
   lexical 8.0。
3. **F7-4 后消失/可忽略的历史热点**：production 第二遍整体（~299 ms）；
   RS-009（scan 0.9 ms）；LS-013（kernel 0.40 ms）；LM-001/LM-002；
   QV-007；field 扫描减半（16.6→~10 ms，单 pass）。
4. **当前最贵线性扫描**：LS-007/008 field 世界扫描（Full-KG ~10.1 ms；
   kg26x8 2.54 s）。
5. **当前最贵非线性/结构成本**：Full-KG 上为实例化道 QV3-04（65.3 ms）；
   全局（跨负载）为 **QV-006**（fdtd 3.52 s、斜率 2.58）与 **QV-011**
   （agg800 452 ms、斜率 2.05、kg26x8 6.0 s）。
6. **heat/heatmap 编译支配项**：flow fixed-point body 重执行（~13 ms，
   ~28%）> parse（~10 ms）> concrete result walk（~8.5 ms）> lexical（~6–7 ms）。
7. **aggregate-800 支配项**：QV-011 赋值道（571 ms）与实例化道（597 ms），
   两者均 O(n²)。
8. **是否存在 ≥20 ms plausible Full-KG 优化**：**是——QV-011
   （plausible ~30–36 ms）**；QV-006 在 Full-KG 单独 ~13–15 ms 不达线，
   但在重要科学负载（fdtd）上收益 ~3.3 s。
9. **单一最佳下一 Gate**：**F7-6R1 — QV-006 flow 环境良构检查开销消除
   研究**（QV-011 为指定备份）。
10. **F7-5R2 是否维持 NO-GO**：**是，维持 NO-GO。** 本 Gate 以更细的
    lane 分解再次确认：Full-KG 标量覆盖写内核总计 1.45 ms（scan ~0.9 ms），
    assignment envelope 的大头是 nominal aggregate Copy 道的 QV-011 验证簇，
    与 RS-009 无关。
