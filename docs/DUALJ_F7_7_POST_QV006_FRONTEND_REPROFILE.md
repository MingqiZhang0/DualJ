# DualJ F7-7R0 — Post-QV006 frontend reprofile

## 1. Executive conclusion

**MEASURED**：CURRENT DEFAULT/AUTO 的性能地图再次改变。Full-KG trace-off
墙钟为 **296.030 ms**（n=7，mean 308.228，287.452–340.268 ms）；fdtd 为
**443.695 ms**，branchloop800 为 **698.477 ms**。QV-006 的 270 / 2,336 /
3,200 次 DEFAULT 查询全部 certificate hit，fallback=0；对应本地 query/validation
时间仅 0.024 / 0.290 / 0.441 ms。

**MEASURED**：新浮出的首要 exact kernel 是 `FunctionAnalyzer::project` 调用的
`SourceFlowEnvironment` scope projection（本文编号 **NEW-001**）。它在 fdtd 为
334.974 ms，在 branchloop800 的两组独立 detail batch 为 488.068 / 567.010 ms，
在四个大型真实 scientific workload 为 154.032–326.142 ms。branch ladder 上该
kernel 的 log-log slope=**1.9895**、R²=**0.99985**；trace-off compiler wall
slope=**1.7351**、R²=**0.99722**。

**MEASURED**：QV-011 仍然 material，但降为第二候选。其 aggregate Copy 赋值
入口四个 canonical validator 的精确和为 Full-KG **37.049 ms**、aggregate-800
**365.110 ms**、kg26x8 **6,467.097 ms**（后者 n=1 / exploratory）；aggregate
ladder slope 约 **1.984**。它仍值得独立 Gate，但跨真实 scientific flow workloads
的覆盖不如 NEW-001。

**INFERENCE**：恰好一个下一 Gate 是：

> **NEXT GATE: F7-7R1 — `FunctionAnalyzer::project` repeated full-environment
> scope projection research**

R0 没有实现该优化，也没有实现 QV-011、改动 certificate/promotion、修改默认
模式或触碰 HPC/Array/SIMD/GPU/runtime numerical work。

## 2. Git truth

| item | value |
|---|---|
| expected/start HEAD | `98a43a84aaacd9b6f8909cd797c3191c2c8c2dd2` |
| start parent | `7c67ee9222ad0091557fa33a533e8057e17937af` |
| start subject | `F7-6R3: enable validated flow certificates by default` |
| branch | `feat/dualj-0.0.3` |
| start tracked state | clean |
| protected untracked paths | 96 |

**PROVEN**：开始状态与请求完全一致；所有性能样本的 JSON 都记录了 HEAD、branch、
workload SHA-256 和 binary identity。最终 commit truth 见 §45。

## 3. Frozen F7-3 basis

**PROVEN / FROZEN INPUT**：F7-3 把 aggregate/world validation 的病态复杂度从
18.83 s 经 0.80 s、0.59 s 降到约 0.540 s；QV-010 aggregate validation、shared
ephemeral scratch、post-I1/I2/I3 attribution 已冻结。本文只测当前 residual，不重开
F7-3 semantic architecture。

## 4. Frozen F7-4 basis

**PROVEN / FROZEN INPUT**：DEFAULT/AUTO 采用 formation artifact → final-authority
witness validation → eligible artifact promotion；否则 authoritative replay。
`DUALJ_ARTIFACT_PROMOTION=reference` 只用于 §13/§24 的 n=1 diagnostic，不进入
默认候选排名。

## 5. Frozen F7-5 NO-GO

**PROVEN / FROZEN INPUT**：RS-009 的 O(A·V) scalar overwrite scan 真实存在，
但 frozen economics 为 Full-KG 0.829 ms、aggregate-800 4.278 ms、heat 0 ms，
F7-5R2 为 NO-GO。CURRENT 粗 lane 仍只有 Full-KG 0.915 ms、aggregate-800
4.760 ms、heat 0，故不重跑 shadow campaign、不升级。

## 6. Frozen F7-6 default-on basis

**PROVEN / FROZEN INPUT**：QV-006 使用 arena-bound、frozen-authority、
validated-at-construction tri-state certificate；environment 是 semantic truth，canonical
full predicate 是 oracle。R3 最低 10,690 comparisons、mismatch=0 和 frozen release
qualification 不在 R0 重跑。

**MEASURED**：本 Gate 只确认 CURRENT DEFAULT：Full-KG 270/270 valid hits，fdtd
2,336/2,336，branchloop800 3,200/3,200；invalid=0、fallback=0。因此没有 F7-6
correctness/performance defect，也没有重开 architecture 的理由。

## 7. Safety/WIP

编辑前 rescue：

`/home/mingqi-zhang/dev/tmp/dualj-f7-7r0-20260829-101811/`

其中保存 HEAD/parent/branch/status、short status、diff/cached diff、stat/numstat、最近
10 个 commit、worktree list、NUL-safe untracked path list、逐文件 SHA-256，以及
59 MiB read-only `protected-wip.tar`。archive hash 已校验，96 个 protected WIP 路径
均未修改。原始 evidence JSON 也复制到其 read-only `evidence/` 子目录。

## 8. Measurement binary identity

| item | value |
|---|---|
| absolute binary | `/home/mingqi-zhang/dev/projects/DualJ/build-release-f73i1/bin/dualj` |
| SHA-256 | `dd9212680f518ef1b590399a1995c17cfe26343fed053d26c089331c46b5671f` |
| mtime | `2026-08-29 10:35:36.377542356 +0800` |
| size | 2,084,936 bytes |
| build directory | `/home/mingqi-zhang/dev/projects/DualJ/build-release-f73i1` |
| build config | `Release`, `-O3 -DNDEBUG`, LLVM 22.1.6 |

**PROVEN**：没有使用 PATH bare `dualj`。`tools/dualj_f7_7_reprofile.py` 强制 absolute
binary，清除继承的全部 `DUALJ_*`，缺少 required counter 时直接 ERROR，不把 missing
解释成 0。

## 9. Benchmark methodology

主排名全部为 CURRENT DEFAULT/AUTO、同一 binary、同一 `dualj check <workload>` 路径。
便宜 workload warmup=1/n=7，中型 warmup=1/n=5，fdtd/branch warmup=1/n=3；
kg26x8 因 47 s 级成本为 n=1 / exploratory。墙钟来自外层 monotonic clock，phase/
detail clocks 不当作 user wall。mode 比较采用 diagnostic n=1，并明确排除出 ranking。

每个 JSON manifest 保存 workload absolute path、SHA-256、size、binary identity、mode、
warmup/repeat、所有 raw samples、median/mean/min/max、counter/phase median。最终主证据：

- `wall-final-primary-7.json`
- `wall-final-medium-5.json`
- `wall-final-heavy-3.json`
- `wall-final-kg26x8-n1.json`
- `profile-final-primary-3.json`
- `profile-scientific-3.json`
- `profile-kg26x8-n1.json`
- `scaling-branchloop-wall-5.json`
- `scaling-branchloop-profile-3.json`
- `scaling-aggregate-profile-3.json`

## 10. Instrumentation overhead

detail OFF/ON 按 iteration 交替，均先 warmup：

| workload | pairs | OFF median ms | ON median ms | overhead |
|---|---:|---:|---:|---:|
| Full-KG | 6 | 280.583 | 291.739 | +3.98% |
| aggregate-800 | 6 | 936.899 | 960.634 | +2.53% |
| fdtd | 6 | 457.135 | 453.370 | -0.82% |
| branchloop800 | 6 | 727.118 | 751.005 | +3.29% |
| heat zero（首轮） | 6 | 37.875 | 41.383 | +9.26% |
| heat zero（扩展复核） | 12 | 37.637 | 38.857 | +3.24% |
| heat neumann（扩展复核） | 12 | 39.438 | 39.073 | -0.92% |

**MEASURED**：首轮 heat 超过 5%，故没有直接采信该六对结果；扩展到 12 对后两种
heat 均低于 5%。另外单独收集 trace-only n=7 coarse phases，避免用 detail 墙钟替代
user wall。高频查找只加窄 timer/counter，default disabled 时不取 clock。

## 11. Current trace-off walls

| workload | n | median ms | mean ms | min–max ms |
|---|---:|---:|---:|---:|
| Full-KG 6x4 | 7 | **296.030** | 308.228 | 287.452–340.268 |
| aggregate-800 | 5 | **881.380** | 886.348 | 871.690–914.862 |
| fdtd scalar24x24 | 3 | **443.695** | 439.795 | 427.826–447.864 |
| gray-scott scalar24x24 | 5 | **162.385** | 163.707 | 159.322–168.670 |
| heat zero scalar24x24 | 7 | **42.261** | 40.492 | 35.646–42.459 |
| heat neumann zero-step | 7 | **43.579** | 43.363 | 39.985–48.625 |
| branchloop800 | 3 | **698.477** | 720.189 | 698.101–763.990 |
| scalar-call-800 | 7 | **25.004** | 25.025 | 23.176–27.538 |
| field-heavy control | 7 | **35.482** | 37.338 | 29.891–49.137 |
| cleanup-bearing nominal | 7 | **2.573** | 2.660 | 2.338–3.208 |
| wave scalar32 | 7 | **4.526** | 4.424 | 3.908–4.975 |
| spinor GPE scalar12x12 | 5 | **527.346** | 534.126 | 517.901–561.242 |
| GPE/optical lattice scalar16x16 | 5 | **539.992** | 542.448 | 531.100–555.167 |
| Schwarzschild spinor 10x12 | 5 | **1,334.383** | 1,337.510 | 1,314.103–1,366.077 |
| Schwarzschild lapse 10x12 | 5 | **1,242.016** | 1,249.656 | 1,229.008–1,268.998 |
| kg26x8 | 1 exploratory | **47,495.053** | 47,495.053 | single-run |

## 12. Current phase profile

所有值为 detail batch median ms；phase 是互斥 coarse regions，但内部 detail 子项可为
INCLUSIVE/ENVELOPE。`control_flow`/`result_production` 接近 0 表示 DEFAULT promotion
没有 replay，并不表示 contract formation 内没有 flow/result work。

| workload | parse | lexical | contract formation | contract flow | contract result | production flow/result | total phase |
|---|---:|---:|---:|---:|---:|---:|---:|
| Full-KG | 10.073 | 6.100 | 276.052 | 21.819 | 246.411 | 0.006 / 0.004 | 297.966 |
| aggregate-800 | 3.186 | 1.711 | 890.529 | 4.168 | 847.498 | 0.002 / 0.003 | 898.613 |
| fdtd | 21.326 | 21.490 | 400.336 | 370.820 | 23.807 | 0.003 / 0.003 | 454.139 |
| branchloop800 | 18.984 | 19.141 | 826.472 | 614.170 | 127.540 | 0.002 / 0.001 | 875.011 |
| heat zero | 8.475 | 4.978 | 23.081 | 14.250 | 8.048 | 0.002 / 0.002 | 42.182 |
| gray-scott | 30.717 | 26.735 | 101.241 | 49.995 | 40.201 | 0.004 / 0.003 | 175.575 |

**OVERLAP LAW**：`contract_formation` 包含 `contract_flow`/`contract_result`；
`flow_branch_ns` 包含 branch body 内的 `flow_project_ns`；probe/stable body、backedge
也是 parent envelope。本文从不把这些 parent+child 相加。最终排名优先 exact removable
subkernel，无法消除 overlap 时显式写 ENVELOPE。

## 13. Artifact promotion state

| workload | witness match/miss | promoted/replayed | production flow/result | validation ms |
|---|---:|---:|---:|---:|
| Full-KG | 11 / 0 | 11 / 0 | 0 / 0 | 0.802 |
| aggregate-800 | 2 / 0 | 2 / 0 | 0 / 0 | 0.340 |
| fdtd | 3 / 0 | 3 / 0 | 0 / 0 | 1.077 |
| branchloop800 | 1 / 0 | 1 / 0 | 0 / 0 | 0.882 |
| heat zero | 2 / 0 | 2 / 0 | 0 / 0 | 0.317 |
| gray-scott | 4 / 0 | 4 / 0 | 0 / 0 | 2.195 |
| kg26x8 n=1 | 10 / 1 | 10 / 1 | 1 / 1 | 17.236 |

**MEASURED**：主 workload 的 default path 没有意外 replay。kg26x8 的一个 function
因既有 retention budget 被 dropped 后 authoritative replay；因此该 n=1 的 34.148 s
aggregate envelope 含 contract+production 两套实例化，必须按 ENVELOPE 解读。

forced artifact Reference n=1 只作诊断：Full-KG 567.919 ms、fdtd 845.699 ms、
branchloop800 1,394.446 ms，production analysis 与 contract analysis 各执行一次；不进入
DEFAULT 排名。

## 14. Flow certificate state

| workload | queries | valid hits | invalid | fallback | query/local validation ms |
|---|---:|---:|---:|---:|---:|
| Full-KG | 270 | 270 | 0 | 0 | 0.024 |
| fdtd | 2,336 | 2,336 | 0 | 0 | 0.290 |
| branchloop800 | 3,200 | 3,200 | 0 | 0 | 0.441 |
| heat zero/neumann | 16 / 16 | 16 / 16 | 0 | 0 | 0.004 / 0.003 |
| gray-scott | 24 | 24 | 0 | 0 | 0.006 |
| kg26x8 n=1 | 4,858 | 4,858 | 0 | 0 | 0.770 |

forced flow Reference n=1 把 Full-KG/fdtd/branch 分别变为 293.440 / 3,130.553 /
2,253.785 ms，其中 canonical full recomputation 为 11.890 / 2,624.752 /
1,429.485 ms。**DIAGNOSTIC ONLY**：这证明 F7-6 的 saving 仍在，也证明 NEW-001
不是 certificate artifact——Reference 下 `project` 仍为 6.074 / 363.304 /
538.990 ms。

## 15. Updated LS census

下表为 CURRENT Full-KG；timer 为 EXCLUSIVE helper/scan region，mean=max/calls 来自精确
examined counter。未激活不是 missing=0，而是 profile 中 required key 存在且值为 0。

| ID | exact helper | calls | examined | mean | max | ns | class |
|---|---|---:|---:|---:|---:|---:|---|
| LS-001 | `findScope` | 0 | 0 | 0 | 0 | 0 | DORMANT / P3 |
| LS-002 | `findDeclaration` | 292 | 5,917 | 20.26 | 65 | 21,469 | ACTIVE+CHEAP / P3 |
| LS-003 | `findDeclarationForBinding` | 2,289 | 629,184 | 274.87 | 441 | 568,246 | ACTIVE+CHEAP / P3 |
| LS-004 | `findCallable` | 336 | 1,821 | 5.42 | 11 | 11,174 | BOUNDED/HARMLESS / P3 |
| LS-005 | `findMathematicalOccurrence` | 0 | 0 | 0 | 0 | 0 | DORMANT / P3 |
| LS-006 | `lexicalDeclarationAt` | 430 | 97,144 | 225.92 | 441 | 342,576 | ACTIVE+CHEAP / P3 |
| LS-007 | field parent world scan | 1,912 | 4,689,652 | 2,452.75 | 3,934 | rowspan | ACTIVE+MATERIAL / P2 |
| LS-008 | field child world scan | 1,912 | 4,696,432 | 2,456.29 | 3,940 | **11,029,383 combined** | ACTIVE+MATERIAL / P2 |
| LS-009 | `findAggregateChild` | 1,912 | 432,084 | 225.99 | 384 | 260,906 | ACTIVE+CHEAP / P3 |
| LS-010 | `ownsCleanup` lane | active | UNKNOWN | — | — | observe ENVELOPE 0.347 ms | ACTIVE+CHEAP / P3 |
| LS-011/012 | call resolve helpers | 863 sites | bounded | — | — | resolve ENVELOPE 2.520 ms | ACTIVE+CHEAP / P3 |
| LS-013 | `findCallerBinding` | 5,160 | 18,696 | 3.62 | 11 | 140,871 | BOUNDED/HARMLESS / P3 |
| LS-014 | construction resolution | active | UNKNOWN | — | — | phase ENVELOPE 0.7–1.2 ms | ACTIVE+CHEAP / P3 |
| LS-015–022 | remaining type/runtime helpers | bounded/off check path | UNKNOWN | — | — | ~0 | BOUNDED/DORMANT / P3 |

Representative cross-workload LS economics：

| workload | LS-003 calls/examined/max/ns | LS-006 calls/examined/max/ns | LS-007+008 ms | LS-009 calls/examined/max/ns | LS-013 calls/examined/max/ns |
|---|---|---|---:|---|---|
| Full-KG | 2,289 / 629,184 / 441 / 0.568 ms | 430 / 97,144 / 441 / 0.343 ms | **11.029** | 1,912 / 432,084 / 384 / 0.261 ms | 5,160 / 18,696 / 11 / 0.141 ms |
| aggregate-800 | 801 / 322,802 / 803 / 0.302 ms | 802 / 323,606 / 804 / 1.875 ms | 7.983 | 800 / 640,800 / 1,600 / 0.270 ms | 0 |
| Schwarzschild spinor | 3,630 / 6,593,895 / 3,631 / 4.356 ms | 3,630 / 6,593,895 / 3,631 / 12.378 ms | 0 | 0 | bounded |
| kg26x8 n=1 | 48,201 / 72,847,844 / 2,601 / 232.885 ms | 5,126 / 6,765,340 / 2,601 / 81.121 ms | **2,427.429** | 43,128 / 89,499,860 / 3,328 / 105.414 ms | 103,936 / 377,216 / 11 / 3.435 ms |

**MEASURED**：当前最高 linear scan 仍是 LS-007/008。它在 Full-KG 只有 11.029 ms，
但在 kg26x8 n=1 达 2.427 s；不是下一 Gate，因为覆盖窄且 NEW-001/QV-011 的
cross-workload economics 更强。

## 16. Updated RS census

| ID | exact kernel | complexity | calls/dynamic work | current elapsed/scaling | status |
|---|---|---|---|---|---|
| RS-001 | `deriveProvenance` | O(V+M+P+C)/derive | field path dependent | contained in field lane | ACTIVE+CHEAP / P3 |
| RS-002 | `snapshotAbstractBindings` | O(B·lookup) | Full-KG 11 / 70,877 examined | sub-ms | ACTIVE+CHEAP / P3 |
| RS-003 | `prepareFrame` | O(F·(D+Diag)) | Full-KG 11 / 4,851 historical-stable | sub-ms | ACTIVE+CHEAP / P3 |
| RS-004 | cleanup pre-kernel | O(C²) | cleanup control C small | ~0 | DORMANT / P3 |
| RS-005 | retire marking | O(9C) | current lanes cold | ~0 | DORMANT / P3 |
| RS-006 | env equality/classify/join | O(iterations·B) to O(iterations·B²) by helper | branch800 join 1.349 ms, `sameEnvironment` 0.062 ms | ACTIVE+CHEAP / P2 |
| RS-007/008 | bounded structural helpers | bounded | no material activation | ~0 | BOUNDED/HARMLESS / P3 |
| RS-009 | scalar overwrite registry lookup | O(A·V) | Full 308, aggregate 799, heat 0 | frozen scan 0.829/4.278/0 ms | RESOLVED-AS-NEGLIGIBLE / P3 |

**MEASURED**：旧 RS-006/QV-006 attribution 已被拆开；CURRENT dominant 不是 equality、
join 或 wellformed，而是新编号 NEW-001 scope projection。

## 17. Updated QV census

| ID | exact predicate | complexity | Full-KG | aggregate-800 | fdtd/branch | status |
|---|---|---|---:|---:|---:|---|
| QV-005 | authoritative aggregate schema consistency | O(M·schema derive) per call | 20.594 ms | 75.178 ms | 0 | ACTIVE+MATERIAL child/overlap / P2 |
| QV-006 | certificate query + local construction validation | O(1) query; fallback oracle retained | 0.024 ms | 0 | 0.290 / 0.441 ms | RESOLVED production pathology / P3 |
| QV-007 | cleanup wellformedness | O(C²) | ~0 | ~0 | ~0 | DORMANT / P3 |
| QV-008/009 | function structural validators | theoretical O(S²)/O(R²) | no material timer | UNKNOWN→ACTIVE+CHEAP | no material evidence | P3 |
| QV-010 | F7-3 aggregate/world family | optimized shared scratch | see aggregate envelope | see aggregate envelope | dormant | RESOLVED architecture / P3 |
| QV-011 | aggregate Copy entry revalidation | per Copy O(M log M+E log E+V log V) | **37.049 ms** | **365.110 ms** | 0 | ACTIVE+MATERIAL / P1 |

QV-005/QV-010 child timers与 aggregate-instantiation parent 有 overlap，不能与 parent
相加。QV-011 assignment lane 是独立 entry cluster，见 §20。

## 18. Updated LM census

| ID | exact movement | dynamic work | elapsed | scaling/status |
|---|---|---|---|---|
| LM-001 | indexed registry append/merge commit | Full 374 commits/2,123,754 values；agg 800/3,520,400；kg 6,254/344,110,826 | commit ENVELOPE 8.910 / 9.981 / 3,400.117 ms | no middle insertion observed；mandatory materialization，P2 |
| LM-002 | flow frame save/restore snapshot | Full 0.991+0.072 ms；fdtd 0.049+0.006；branch 35.765+2.446 | branch save ladder slope 2.1095, R² 0.9945 | LATENT branch-only / P2 |

LM-002 在 branch800 是 noticeable，但 gross 约 38 ms、低于 NEW-001 488–567 ms，
且 frame preservation 是 fixed-point semantic state，plausible removable 约 15–25 ms。

## 19. New hotspot census

| ID | exact kernel | theoretical complexity | current economics | class |
|---|---|---|---|---|
| **NEW-001** | `FunctionAnalyzer::project` → `SourceFlowEnvironment::project` | 每调用至少 Θ(B)，现有 wanted/dropped lookup 与 materialization；4N calls 且 B=Θ(N) 时 Θ(N²) | Full 7.460；fdtd 334.974；branch800 488–567；scientific 154–326 ms | **ACTIVE+MATERIAL / P0** |
| NEW-002 | root/readiness/program assembly fixed overhead | O(functions+edges) | primary workloads <0.12 ms program assembly；promotion assembly 0.035–0.051 ms | BOUNDED/HARMLESS / P3 |

**PROVEN（源码）**：`project` 复制 `source`，materialize `domain.bindings()`，逐 wanted
执行 `find(source, binding)`，再 materialize `source.bindings()`、逐 dropped 执行
`find(domain, binding)`，最后构建 retained projection。它不是 QV-006、join equality、
snapshot 或 diagnostics。

## 20. QV-011 current attribution

QV-011 exact call chain：aggregate assignment Copy → `source::copyAggregateValue` →
authoritative schema consistency → `semantics::detail::copyAggregateValue` → topology / type /
value-registry coherence → subtree copy。计时保持原 short-circuit 顺序；disabled 时不取 clock。

| component | Full-KG ms (192 assignment calls) | aggregate-800 ms (800) | kg26x8 ms (3,328) | meaning |
|---|---:|---:|---:|---|
| authority/type-context consistency | 4.503 | 38.325 | 780.488 | canonical authority check |
| topology/world registry wellformedness | 5.812 | 59.347 | 1,044.869 | uniqueness, ownership graph, acyclicity |
| aggregate registry type coherence | 5.814 | 80.876 | 1,081.326 | graph carrier/type consistency |
| value registry coherence | 20.921 | 186.563 | 3,560.408 | full value-world uniqueness/type lookup |
| **four-validator exact sum** | **37.049** | **365.110** | **6,467.097** | QV-011 rank value |
| subtree copy | 2.207 | 10.971 | 1,038.083 | necessary output construction + freshness |
| publication insert | 0.392 | 2.747 | 63.221 | post-kernel |
| provenance copy | 2.150 | 11.233 | 486.676 | post-kernel |
| whole assignment Copy ENVELOPE | 42.924 | 394.581 | 8,277.772 | contains preceding child work |

**PROVEN**：仍存在每次 whole-aggregate Copy 对当前完整 aggregate/value registries 的
canonical revalidation。Full max aggregate/value records 为 383/3,933；aggregate-800
为 1,599/8,795；kg 为 3,327/33,253。cleanup-obligation consistency 不在该 entry
cluster 上执行（不是 missing；exact dynamic count=0），single-owner consistency 属于
topology predicate。publication/commit 不是 validator，不能并入 QV-011 saving。

## 21. Aggregate-instantiation current attribution

| component | Full-KG ms | aggregate-800 ms | kg26x8 ms n=1 | relation |
|---|---:|---:|---:|---|
| total | **158.251** | **417.557** | **34,147.939** | INCLUSIVE ENVELOPE；kg 含 contract+one replay |
| prepare | 15.248 | 18.175 | 6,424.868 | child |
| prospective copy | 14.124 | 30.390 | 4,395.244 | child |
| scratch build | 23.403 | 49.919 | 5,071.843 | child |
| QV-01/02/03/04/05/06 | 0.789/12.003/19.417/55.498/0.017/15.524 | 1.368/40.081/80.516/152.339/0.036/36.982 | 213.900/2,216.900/4,043.938/9,142.513/0.797/2,324.375 | validator children; do not add to total |
| commit | 8.910 | 9.981 | 3,400.117 | child, materialization |
| schema derive/formation | 0.069/0.270 | 0.101/0.343 | 2.514/14.301 | child |
| freshness value/graph | 8.369/5.713 | 7.012/9.411 | 3,828.154/2,534.743 | child |

**INFERENCE**：CURRENT aggregate family 的大头是 required prospective/output
construction 加上仍重复的 validation/scratch；不是一个可安全整体删除的 kernel。
QV-011 是 family 外更精确、removable economics 更清楚的 assignment entry cluster；
F7-3 已优化的 QV-010 子谓词不应被宽泛重开。

## 22. Field scan family

LS-007/008 的 Full-KG 1,912 accesses 检查约 9.39M world records，耗时 11.029 ms；
aggregate-800 为 7.983 ms；kg26x8 因 contract+one replay 共 43,128 accesses，检查
约 1.869B records，耗时 2,427.429 ms。LS-009 自身 Full/aggregate/kg 只有
0.261/0.270/105.414 ms。**MEASURED**：最贵的是 parent+child world scan，不是
`findAggregateChild`。

## 23. Call/binding lookup

Full-KG `result_call_ns`=187.527 ms 是 ENVELOPE，主要含 aggregate result
instantiation，不能归因给 lookup。精确 LS-013 只有 0.141 ms；LS-011/012 所在 resolve
envelope 2.520 ms；LS-003 0.568 ms。scalar-call-800 总墙钟 25.004 ms，没有出现新的
call lookup hotspot。历史“高 call count ⇒ 高成本”归因继续被否定。

## 24. Flow post-QV006 profile

| exact region | Full-KG | fdtd | branch800 | heat zero | gray-scott | relation |
|---|---:|---:|---:|---:|---:|---|
| contract flow ENVELOPE | 21.819 | 370.820 | 614.170 | 14.250 | 49.995 | parent |
| **NEW-001 project** | **7.460** | **334.974** | **567.010** | 0.481 | 1.897 | exact region sum；overlaps parent body/branch envelopes |
| probe condition/body | 0.011 / 8.196 | 0.004 / 175.023 | 0.965 / 2.303 | 0.002 / 5.439 | 0.004 / 16.266 | sibling envelopes；body contains project calls |
| stable condition/body | 0.011 / 8.545 | 0.003 / 180.593 | 1.068 / 2.013 | 0.002 / 5.464 | 0.004 / 16.180 | sibling envelopes；body contains project calls |
| stable backedge | 0.647 | 0.295 | 139.393 | 0.212 | 0.301 | contains project where applicable |
| join | 0.048 | 0.687 | 1.349 | 0.130 | 0.013 | exact helper region |
| env equality | 0.001 | <0.001 | 0.062 | 0.036 | <0.001 | exact helper region |
| QV-006 query/local | 0.024 | 0.290 | 0.441 | 0.004 | 0.006 | exact helper region |
| LM-002 save/restore | 0.991/0.072 | 0.049/0.006 | 35.765/2.446 | 0.043/0.004 | 0.102/0.010 | exact region |
| result materialization | 1.888 | 4.242 | 4.216 | 1.476 | 6.224 | exact tail region |

**MEASURED**：QV-006 之后，flow 的最高 nonlinear/structural cost 是 NEW-001；
RS-006 equality/join、LM-002 和 diagnostics 都不是 fdtd 的主因。branch parent timer
因嵌套 branch 可超过 wall，明确标 ENVELOPE，绝不相加。

## 25. Branchloop scaling

trace-off compiler wall（warmup=1，n=5）：

| N | median ms | mean ms | min–max ms |
|---:|---:|---:|---:|
| 100 | 20.156 | 20.418 | 19.906–21.179 |
| 200 | 57.608 | 58.327 | 56.081–61.956 |
| 400 | 194.947 | 203.996 | 194.105–222.951 |
| 800 | 739.514 | 742.771 | 724.720–767.621 |

| metric | N=100→800 | slope | R² |
|---|---:|---:|---:|
| trace-off total wall | 20.156→739.514 ms | **1.7351** | **0.99722** |
| contract flow (detail) | 10.014→524.142 ms | 1.9120 | 0.99942 |
| NEW-001 `project` | 7.863→488.068 ms；calls 400→3,200 | **1.9895** | **0.99985** |
| stable backedge ENVELOPE | 2.277→119.914 ms | 1.9120 | 0.99922 |
| LM-002 save | 0.457→34.516 ms | 2.1095 | 0.99452 |

答案：QV-006 删除后 total compiler wall 的 dominant observed exponent 是约 **1.74**，
而支配 residual flow 的 exact kernel 是近 **O(N²)** 的 `project`。total 尚未线性。

## 26. fdtd post-QV006 profile

fdtd trace-off wall=443.695 ms。detail batch 的 top contributors：

| rank | kernel/region | ms | % of 443.695 wall | complexity | plausible removable |
|---:|---|---:|---:|---|---:|
| 1 | **NEW-001 `FunctionAnalyzer::project`** | **334.974** | **75.5%** | calls·Θ(B)，本 workload 1,178 calls | 250–300 ms |
| 2 | contract result（independent coarse phase） | 23.807 | 5.4% | O(source/result work) | <5 ms known |
| 3 | lexical resolution（independent phase） | 21.490 | 4.8% | source-size linear-ish | <8 ms |
| 4 | parse（independent phase） | 21.326 | 4.8% | source-size linear | <5 ms |
| 5 | result materialization | 4.242 | 1.0% | output size | <2 ms |

probe/stable body 175.023/180.593 ms 和 nested branch 694.967 ms 是包含 NEW-001 的
ENVELOPE，不列为独立可加项。QV-006 仅 0.290 ms，join 0.687 ms，LM-002 0.055 ms。

**INFERENCE**：若下一研究证明 projection state 可在保持 cleanup/type diagnostics 的
前提下复用或增量化，fdtd 从约 444 ms 降到 **145–195 ms plausible**；保守约 220 ms，
optimistic 约 130 ms。这里是经济模型，不是已实现速度。

## 27. Heat/heatmap profile

trace-only coarse phase（n=7；避免 detail 对小 workload 的噪声）：

| workload | trace-off wall | trace-only total | contract formation | parse | lexical |
|---|---:|---:|---:|---:|---:|
| heat zero | 42.261 | 34.164 | 19.104 | 7.421 | 4.078 |
| heat neumann zero-step | 43.579 | 35.283 | 20.062 | 7.521 | 4.270 |

detail 的 formation 内部分解：

| workload | contract flow | probe body ENVELOPE | stable body ENVELOPE | project | result walk | aggregate/field/QV/promotion validation |
|---|---:|---:|---:|---:|---:|---:|
| heat zero | 14.250 | 5.439 | 5.464 | 0.481 | contract result 8.048 | 0 / 0 / QV006 0.004 / 0.317 |
| heat neumann | 14.646 | 5.489 | 5.576 | 0.530 | contract result 7.616 | 0 / 0 / QV006 0.003 / 0.273 |

**MEASURED**：heat top three compilation costs 是 contract formation、parse、lexical。
formation 中 probe/stable 两次 mandatory body walk 合计约 10.9–11.1 ms，但互为语义
所需的 fixed-point probe/stable pass，当前没有被证明的 ≥10 ms removable exact
kernel。CURRENT heat/heatmap **没有值得开独立 Gate 的 frontend hotspot**。

## 28. Full-KG top 5

以下按 independent coarse region / exact removable kernel 排；child overlap 明示：

| rank | exact cost | ms | % wall | complexity | calls/work size | plausible removable net | proof burden |
|---:|---|---:|---:|---|---|---:|---|
| 1 | aggregate result instantiation | 158.251 ENVELOPE | 53.5% | output + validators, mixed near quadratic | 374；2.12M value copies | family only 20–40 ms HYPOTHESIS | high / problem too broad |
| 2 | **QV-011 four-validator assignment cluster** | **37.049** | 12.5% | 192×O(M log M+E log E+V log V) | 192 calls；max V=3,933 | **30–33 ms plausible** | medium |
| 3 | contract flow residual | 21.819 ENVELOPE | 7.4% | mixed | 12 loops/123 branches | <10 ms after overlap | high |
| 4 | LS-007/008 field world scans | 11.029 | 3.7% | O(accesses·world) | 1,912 / 9.39M examined | 7–9 ms | low–medium |
| 5 | parse | 10.073 | 3.4% | O(source bytes/tokens) | source-sized | <3 ms | low |

`contract_result` 246.411 ms、`result_call` 187.527 ms、QV-005/QV-010 children
不另列，因为它们与 aggregate-instantiation parent overlap。**MEASURED**：唯一具有
≥20 ms 清晰 Full-KG plausible saving 的 exact kernel 是 QV-011。

## 29. Aggregate-800 top 5

| rank | cost | ms | relation/economics |
|---:|---|---:|---|
| 1 | aggregate result instantiation | **417.557 ENVELOPE** | 800 calls；required copy + validation/scratch；不能与 children 相加 |
| 2 | **QV-011 assignment validators** | **365.110 exact** | 800 full-registry revalidations；plausible saving 300–330 ms |
| 3 | non-QV011 assignment publication/provenance/subtree residual | ~29.47 | whole assignment 394.581 minus validator sum；大部为必要 copy/publication |
| 4 | LS-007/008 field scans | 7.983 | 7.04M examined；plausible 5–7 ms |
| 5 | scalar overwrite lane / parse | 4.760 / 3.186 | RS-009-containing lane；ACTIVE+CHEAP |

QV-04 152.339、QV-03 80.516、QV-005 75.178、scratch 49.919 ms 是 rank 1 的
overlapping child attribution，不伪装为 independent costs。

## 30. Scientific workload matrix

统一为 ms；0 表示 required counter 存在且 inactive/dormant，UNKNOWN 才表示未测。
branch `project` 采用与 ladder 同 batch 的 488.068；括号中 567.010 是另一 primary
detail batch。

| candidate | Full-KG | aggregate | fdtd | gray-scott | heat | branchloop | spinor GPE | optical GPE | Schwarzschild spinor/lapse | kg26x8 n=1 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **NEW-001 project** | 7.460 | 0 | **334.974** | 1.897 | 0.481–0.530 | **488.068 (567.010)** | **154.032** | **269.178** | **326.142 / 268.605** | 841.140 |
| QV-011 validators | 37.049 | **365.110** | 0 | 0 | 0 | 0 | 0 | 0 | 0 / 0 | **6,467.097** |
| aggregate instantiation | 158.251 ENV | 417.557 ENV | 0 | 0 | 0 | 0 | 0 | 0 | 0 / 0 | **34,147.939 ENV** |
| LS-007/008 field scan | 11.029 | 7.983 | 0 | 0 | 0 | 0 | 0 | 0 | 0 / 0 | **2,427.429** |
| QV-006 query/local | 0.024 | 0 | 0.290 | 0.006 | 0.003–0.004 | 0.441 | 0.102 | 0.176 | 0.347 / 0.156 | 0.770 |
| LM-002 save+restore | 1.063 | 0 | 0.055 | 0.112 | 0.047–0.051 | 38.211 | 0.223 | 0.150 | 0.146 / 0.122 | UNKNOWN |

**MEASURED**：真实 non-aggregate scientific workloads 的共同 removable candidate 是
NEW-001；QV-011 对这些 workload dormant，只在 KG/aggregate family 爆发。

## 31. Allocation/copy attribution

| workload | value records copied | graph records copied | child edges copied | scratch value/parent/owner entries | commit ms |
|---|---:|---:|---:|---:|---:|
| Full-KG | 2,123,754 | 128,570 | 1,028,560 | 2,123,754 / 128,570 / 1,028,560 | 8.910 |
| aggregate-800 | 3,520,400 | 640,000 | 2,560,000 | 3,520,400 / 640,000 / 2,560,000 | 9.981 |
| kg26x8 n=1 | 344,110,826 | 19,297,434 | 154,379,472 | 344,110,826 / 19,297,434 / 154,379,472 | 3,400.117 |

**MEASURED**：movement/allocation pressure 在 KG 上 material；但 current infrastructure
没有可靠的 exact allocation/bytes counter，故 allocations/bytes=**UNKNOWN**，不从 record
count 伪造 byte 数。R0 不做 arena/PMR/pooling/small-vector/allocator 改写。

## 32. Root/readiness/program assembly

primary workload 的 `program_assembly_ns` 均 <0.12 ms，promotion assembly
0.035–0.051 ms，root-only diagnostics 约 0；Full-KG program call graph 0.012 ms。
**MEASURED**：没有 10–20 ms stable fixed overhead，NEW-002 为 BOUNDED/HARMLESS。

## 33. Top-3 scaling candidates

| candidate | realistic ladder | endpoints | slope | R² | interpretation |
|---|---|---:|---:|---:|---|
| **NEW-001 project** | branch N=100/200/400/800 | 7.863→488.068 ms | **1.9895** | **0.99985** | near O(N²) |
| **QV-011 validators** | aggregate N=50/100/200/400/800 | ~1.585→380.277 ms | **1.9840** | **0.99981** | near O(N²) dynamic campaign |
| aggregate instantiation ENVELOPE | same aggregate ladder | 1.954→441.307 ms | **1.9609** | **0.99958** | mixed validation/copy near O(N²) |

aggregate trace/detail total 6.831→950.764 ms，slope=1.7987、R²=0.99570；QV-04 child
slope=1.9944、R²≈0.99999。理论复杂度与测量 economics 分开：上述 slope 是该 realistic
generator 的 observed scaling，不把单 helper 复杂度夸成全 compiler 复杂度。

## 34. Economic models

### NEW-001

| scenario | current gross | unavoidable residual + new bookkeeping | expected net saving | cost/risk |
|---|---|---|---|---|
| conservative fdtd / branch | 335 / 488 ms | 120 / 170 ms | 200 / 300 ms | medium implementation, high semantic proof |
| plausible fdtd / branch | 335 / 488 ms | 45–85 / 60–110 ms | **250–300 / 380–430 ms** | low–medium memory, maintainability medium |
| optimistic fdtd / branch | 335 / 488 ms | 20 / 30 ms | 310 / 455 ms | requires strong reusable projection invariant |

scientific plausible saving：spinor 110–130 ms、optical GPE 200–230 ms、Schwarzschild
220–280 ms；Full-KG 仅 4–6 ms。证明必须覆盖 dropped owned cleanup、missing/type
diagnostics、arena/state identity、probe/stable pass 与 abrupt edges。

### QV-011

| scenario | Full-KG saving | aggregate-800 saving | kg26x8 n=1 saving | residual/bookkeeping |
|---|---:|---:|---:|---|
| conservative | 25 ms | 270 ms | 5.0 s | retain broad oracle checks/fail-safe |
| plausible | **30–33 ms** | **300–330 ms** | **5.6–5.9 s** | 4–8 ms Full residual + 1–3 ms bookkeeping |
| optimistic | 35 ms | 350 ms | 6.2 s | nearly all repeated full-world validation removed |

proof risk=medium：需证明 append/publication/rollback 期间的 authority/topology/type/value
predicate 与 canonical oracle 精确等价；memory likely low–medium；implementation cost medium。

### Other candidates

- aggregate-instantiation family：gross 很大，但大量为必需 output construction；plausible
  Full saving 20–40 ms 仍是 **HYPOTHESIS**，exact boundary/proof burden high，不能据此开
  “optimize aggregate”宽 Gate。
- LS-007/008：Full saving 7–9 ms，kg 1.5–2.1 s；proof burden 是候选中最低，但
  cross-workload coverage 窄、维护一个 field index 有 memory/authority cost。
- LM-002：branch saving 15–25 ms，Full ~1 ms；未达到 scientific 100 ms threshold。

## 35. P0/P1/P2/P3 classification

| priority | candidates | state |
|---|---|---|
| **P0** | NEW-001 exact scope projection | ACTIVE+MATERIAL；cross-workload scientific ≥100 ms；pathological scaling |
| **P1** | QV-011；aggregate-instantiation residual research boundary | ACTIVE+MATERIAL；QV-011 exact，aggregate family仍有 UNKNOWN removable split |
| **P2** | LS-007/008；QV-005 child；LM-001 movement；LM-002 snapshots；RS-006 residual equality/join；parse/lexical | ACTIVE+MATERIAL-small 或 LATENT；不胜出 |
| **P3** | LS-001–006/009–022（除上述）；RS-001–005/007–009；QV-006–010 frozen/resolved/dormant；NEW-002 | ACTIVE+CHEAP / DORMANT / RESOLVED / BOUNDED |

## 36. Historical hotspots now resolved

| Candidate | old status | current status | reason changed |
|---|---|---|---|
| QV-010 / F7-3 family | unique P0 pathological aggregate validation | RESOLVED architecture；residual child attribution only | F7-3 indexed/shared scratch rewrote map |
| production duplicate analysis / F7-4 | near second full frontend pass | RESOLVED default path | authority-witness promotion：primary workloads replay=0 |
| RS-009 | suspected scalar overwrite target | RESOLVED-AS-NEGLIGIBLE / NO-GO | exact scan economics 0.829/4.278/0 ms |
| QV-006 | fdtd 3.52 s、branch 1.51 s P0 | RESOLVED production pathology | certificate hits 100%，0.290/0.441 ms |
| QV-011 | backup P0, historical Full ~42/agg ~450 ms | CURRENT P1：37.049/365.110 ms | still material but NEW-001 beats cross-workload coverage |
| LS-007/008 | Full ~10 ms，kg ~2.54 s | CURRENT P2：11.029 ms，kg 2.427 s | economics stable；narrow workload family |
| LS-013 | call-envelope suspect | P3 0.141 ms exact | high call count not high time |
| RS-006 | flow comparison family with QV-006 | P2 cheap residual | join/equality only 1.349/0.062 ms branch800 |
| LM-002 | latent branch snapshot | P2 latent，38.211 ms branch | visible after QV006 but not top threshold |

## 37. Current highest linear scan

**LS-007/LS-008 field parent/child world scans**：Full-KG 11.029 ms；kg26x8
2,427.429 ms n=1。LS-003/006/009/013 均明显更低。

## 38. Current highest non-linear cost

跨 scientific flow workload 是 **NEW-001**：branch ladder slope 1.9895，fdtd 334.974 ms。
在 aggregate-only ladder 上 QV-011 为 365–380 ms、slope 1.984；二者都是实测，不能
仅凭复杂度符号排序。NEW-001 因覆盖和 scientific importance 胜出。

## 39. Current highest scientific-workload cost

kg26x8 n=1 的最高 family 是 aggregate instantiation 34.148 s ENVELOPE（含一个 budget
replay），其次 QV-011 6.467 s、LS-007/008 2.427 s；这是 exploratory single-run。
排除该 aggregate/budget 特例后，真实大型 flow scientific matrix 的共同最高 exact
removable kernel 是 NEW-001：154–326 ms。

## 40. GO/NO-GO candidates

| candidate | threshold evidence | verdict |
|---|---|---|
| NEW-001 | fdtd 335 ms；4 scientific 154–326 ms；near O(N²) | **STRONG GO** |
| QV-011 | Full plausible 30–33 ms；aggregate plausible 300–330 ms；kg seconds | **GO，rank #2** |
| LS-007/008 | Full <10 ms plausible；kg >100 ms plausible but narrow | GO-capable niche evidence，not selected |
| aggregate-instantiation broad family | gross high，exact removable boundary UNKNOWN | NO-GO as broad Gate；needs exact subkernel first |
| LM-002 | branch plausible <25 ms | NO-GO |
| heat double walk | no proven ≥10 ms removable kernel | NO-GO |
| RS-009 / QV-006 / F7-3/F7-4 | frozen resolved/no-go | NO-GO / do not reopen |

## 41. Exactly one next Gate

    NEXT GATE:
        F7-7R1 — FunctionAnalyzer::project repeated full-environment
        scope projection research

- exact kernel：`FunctionAnalyzer::project` / `SourceFlowEnvironment::project`；
- measured cost：fdtd 334.974 ms，branch800 488.068–567.010 ms，scientific
  154.032–326.142 ms；
- workloads：fdtd、branch ladder、spinor GPE、optical-lattice GPE、Schwarzschild
  spinor/lapse；
- scaling：kernel slope 1.9895，R² 0.99985；
- plausible saving：fdtd 250–300 ms，branch 380–430 ms，scientific 110–280 ms；
- proof risk：high but bounded to scope projection semantics；必须保留 cleanup discharge、
  missing/type diagnostics、abrupt-edge 与 fixed-point equivalence；
- why it beats #2：QV-011 虽有更低 proof burden 和 30–33 ms Full saving，却对 fdtd、
  branch、heat、四个大型 non-aggregate scientific workloads 全部 dormant；NEW-001 对
  多个真实 scientific workload 逐一越过 100 ms threshold，并有 near-quadratic ladder。

本结论只授权 R1 research；不预先选择 cache/index/certificate/data structure，更不在 R0
实施。

## 42. Explicit non-actions

未实现 QV-011；未添加 field index/cache；未改 flow fixed-point/project semantics；未改
result-production design；未改 artifact promotion/certificate/default mode；未修语言语义；
未做 allocator/arena/PMR/pooling；未触碰 HPC/Array/SIMD/GPU 或 heat runtime；未启动
R1；未 push。

## 43. Regression

**PASS**：自动枚举并运行全部 **61** 个 `check-dualj-*` targets，command exit=0。
targeted `DUALJ_FLOW_VALIDATION=verify` 对 Full-KG、fdtd、branchloop800 三例均 `check OK`。
这不是 F7-6 540-program corpus 重资格化。

## 44. Standalone lit

首次沙箱内运行在测试开始前因 Python `multiprocessing` forkserver bind 被
`PermissionError: Operation not permitted` 阻止；相同 command 获准在沙箱外重跑：

    Total Discovered Tests: 60
      Unsupported: 4
      Passed: 56

即 **56 passed / 4 unsupported / 0 failed**。

## 45. Final status

Technical R0 result：**PASS**。Current winner：**NEW-001**。Rank #2：**QV-011**。
Exactly one next Gate：**F7-7R1 — `FunctionAnalyzer::project` repeated
full-environment scope projection research**。R0 未实现任何 production optimization。

### Final ranking

时间均为 ms；ENV=ENVELOPE，不能与 child 相加。

| Rank | ID | exact kernel | Full-KG ms | aggregate ms | fdtd ms | branch ms | heat ms | plausible removable | proof risk |
|---:|---|---|---:|---:|---:|---:|---:|---|---|
| 1 | **NEW-001** | full-environment scope projection | 7.460 | 0 | **334.974** | **488.068–567.010** | 0.481–0.530 | scientific 110–300 ms | high |
| 2 | **QV-011** | aggregate Copy entry four-validator cluster | **37.049** | **365.110** | 0 | 0 | 0 | Full 30–33；agg 300–330 ms | medium |
| 3 | AGG-ENV | aggregate result instantiation | 158.251 ENV | 417.557 ENV | 0 | 0 | 0 | Full 20–40 HYPOTHESIS | high/unknown boundary |
| 4 | LS-007/008 | field parent/child world scans | 11.029 | 7.983 | 0 | 0 | 0 | Full 7–9；kg 1.5–2.1 s | low–medium |
| 5 | LM-002 | frame snapshot save/restore | 1.063 | 0 | 0.055 | 38.211 | 0.047–0.051 | branch 15–25 ms | medium |

### Direct questions

1. CURRENT DEFAULT/AUTO Full-KG wall：**296.030 ms median**（n=7）。
2. Full-KG top five independent costs：aggregate instantiation 158.251 ms ENV；QV-011
   37.049 ms；contract flow 21.819 ms ENV；LS-007/008 11.029 ms；parse 10.073 ms。
3. 最贵 linear scan：**LS-007/008 field world scan**。
4. 最贵 non-linear/structural cost：跨 flow/scientific 为 **NEW-001 projection**；aggregate
   family 中为 QV-011/instantiation。
5. QV-011 Full-KG exact：**37.049 ms**。
6. QV-011 aggregate-800 exact：**365.110 ms**。
7. QV-011 是否仍值得 Gate：**是，但排名 #2，不是本次唯一 next Gate**。
8. fdtd 剩余约 0.44 s：**334.974 ms 在 scope projection**；其后是 contract result
   23.807、lexical 21.490、parse 21.326 ms。
9. branchloop800：由 **NEW-001 projection 488–567 ms** 支配。
10. branch scaling exponent：trace-off total **1.7351**；dominant project **1.9895**。
11. heat top three：contract formation约 19–20 ms、parse约 7.5 ms、lexical约 4.1–4.3 ms；
    没有 ≥10 ms proven removable kernel。
12. aggregate-heavy top three：aggregate instantiation 417.557 ms ENV、QV-011 365.110 ms、
    non-validator assignment copy/publication residual约 29.47 ms。
13. kg26x8 top three（**n=1 exploratory**）：aggregate instantiation 34.148 s ENV、QV-011
    6.467 s、LS-007/008 2.427 s。
14. ≥20 ms plausible Full-KG optimization：**有，QV-011 约 30–33 ms**。
15. ≥100 ms plausible scientific optimization：**有，NEW-001 在多个 workload 达标**；
    LS-007/008 在 kg 特例也达标但覆盖窄。
16. cross-workload economics 最佳：**NEW-001**。
17. proof burden 最低：**LS-007/008**；在两个 GO 主候选中 QV-011 低于 NEW-001。
18. 彻底不值得再看：**RS-009、QV-006 production pathology、QV-010/F7-3、重复
    production/F7-4、LS-013**，除非出现 correctness defect。
19. F7 是否仍有大 frontend optimization：**有；NEW-001 达 strong GO**。
20. EXACTLY ONE NEXT GATE：**F7-7R1 — `FunctionAnalyzer::project` repeated
    full-environment scope projection research**。

### Commit/push truth

R0 修改仅包括 opt-in `PerfDetail` instrumentation、reproducible benchmark tool 和本文。
默认 disabled 路径无 semantic/default/order change。Final commit subject：
`F7-7R0: reprofile post-QV006 frontend hotspots`。
The final commit hash and post-commit Git truth are recorded in the Gate final report.
**Pushed: NO**。
