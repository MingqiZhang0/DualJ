# DualJ F7-8R0：post-project-fast-path frontend reprofile

本文中的 `MEASURED` 是当前 `DEFAULT/AUTO` 二进制实测，`PROVEN` 是源码/构建/测试可直接证明，
`INFERENCE` 是由多组实测与调用图共同支持的解释，`HYPOTHESIS` 是留给下一 Gate 验证的设计假说，
`UNKNOWN` 表示本 Gate 没有用历史数替代当前证据。计时均为 wall-clock `ms`；除明确标为
`ENVELOPE`/`OVERLAPS` 的行外，不把父子 timer 相加。

## 1. Executive conclusion

**MEASURED — PASS / R0 COMPLETE。** F7-7 后 projection 已从生产热点图中消失。当前
trace-off 中位数为 Full-KG **338.747 ms**、aggregate-800 **995.199 ms**、fdtd
**131.429 ms**、branch800 **279.828 ms**。`branch800` 的主导 phase 已换成
`contract_result`；主 profile 为 **130.372 ms**，同一伸缩批的 N=800 端点为
**154.930 ms**。

**MEASURED + PROVEN。** `contract_result` 是 `analyzeFunction` 的 inclusive envelope；其中
真实主 stage 是 result body walk。新识别的精确内核 **NEW-CR-001** 是
`analyzeLoop` 每次调用 `saveConcreteIterationState`/`restoreConcreteIterationState` 对增长中
concrete frame 的保存/恢复。branch ladder 中 save+restore 为 **47.457 ms**，save slope
**2.05589**，但隔离 frame ladder 表明单次 save 随 binding 数约线性；近二次来自 N 个 loop
site 分别复制 O(N) frame，而不是单次快照隐藏 O(N²)。其 plausible removable 只有
**15–25 ms**，未达到 branch 的 75 ms bar。

**MEASURED。** QV-011 current exact four-validator assignment cluster 为 Full
**39.200 ms**、aggregate **407.026 ms**、kg26x8 **6,622.878 ms**；aggregate ladder
slope **2.03490**（R² **0.99964**）。它有 Full 约 32–35 ms、aggregate 340–370 ms、
kg 5.7–6.1 s 的 plausible saving，且证明边界可限定为 validated-at-construction aggregate
Copy entry artifact。因此 current rank #1 与唯一下一 Gate 是：

> **F7-8R1 — aggregate Copy entry four-validator revalidation research**

R0 没有实现 QV-011、没有优化 contract result，也没有重开任何 frozen campaign。

## 2. Git truth

**PROVEN**：开始与最终研究树的基线身份均为：

| field | value |
|---|---|
| repository | `/home/mingqi-zhang/dev/projects/DualJ` |
| branch | `feat/dualj-0.0.3` |
| starting HEAD | `c86c41657aeba6c5d8b6b29dc45fdd20f8bc2f85` |
| parent | `b104fb9e440f6ed661c4365a2c2cf79ab8b90f62` |
| subject | `F7-7R2: fast-path identical scope projection` |

所有 profile 的 identity 仍记录 starting HEAD；本 Gate 仅增加 opt-in instrumentation、研究工具与
本文，未产生 production optimization。没有 rebase/amend/push。

## 3. Frozen F7-3

**PROVEN / FROZEN**：aggregate/world validation asymptotic repairs 不重开。当前 QV-02/03/04、
QV-005 与 aggregate-instantiation timers 只用于 attribution；即使 parent envelope 在 aggregate/kg
很大，也不能把旧 family 重新包装成 Gate。

## 4. Frozen F7-4

**PROVEN / FROZEN**：authority-validated artifact promotion 默认开启。普通 workload 的
contract artifact 全部 promotion，production flow/result replay 为零；没有基于“结构相似”假设复用
result authority。

## 5. Frozen F7-5

**MEASURED / FROZEN NO-GO**：RS-009 research shadow 在 Full/aggregate/scalar800 均 0 mismatch，
但线性 overwrite lane 仅 **1.196/6.997/2.266 ms**。不因可观 scan volume 而重开：可消除墙钟太小。

## 6. Frozen F7-6

**MEASURED / FROZEN**：QV-006 certificate 在 Full/fdtd/branch800 为
270/2,336/3,200 次 valid hit、0 invalid hit；Schwarz 两例各 1,162 hits。旧 full recompute
pathology 没有回归。

## 7. Frozen F7-7

**MEASURED / FROZEN**：unset/default 仍是 FAST；same arena + same `StateID` 命中，其他情形
full fallback。当前 fdtd 1,178/1,178 hits，branch800 3,200/3,200 hits，heat 10 hits +
4 fallbacks。没有 persistent memory，也没有修改 projection architecture。

## 8. Safety/WIP

**PROVEN**：任何编辑前创建只读 rescue：

    /home/mingqi-zhang/dev/tmp/dualj-f7-8r0-20260830-094816

其中记录 HEAD/HEAD^/branch、两种 status、tracked/cached diff、stat/numstat、recent log、
worktree list、NUL-safe untracked path list 与所有 protected WIP 的 SHA-256。只读 archive SHA-256：

    513a27f4117d8278526e0caa51d1c586bfbdf731432116e02686fca09f42b586

开始时 tracked/cached diff 均为空。仓库原有 `1`、未跟踪 docs、`examples/.dualj-*`、多个
example/benchmark 文件全部视为 protected WIP；本 Gate 未编辑、未 stage 它们。

## 9. Binary identity

**PROVEN**：全部有效 evidence JSON 记录 binary 与每个 workload 的绝对路径、SHA-256、size、
repeat；缺少 required counter 会抛出 ERROR。driver 进一步要求同一批次所有 counter/promotion
键集合一致，不再以 0 补缺失项。

| field | value |
|---|---|
| binary | `/home/mingqi-zhang/dev/projects/DualJ/build-release-f73i1/bin/dualj` |
| SHA-256 | `f719cc603ba41a797c41b5c3489af5cca713c481016644d47172196d0f76e96e` |
| mtime | `2026-08-30 10:01:39.878893400 +0800` |
| build directory | `/home/mingqi-zhang/dev/projects/DualJ/build-release-f73i1` |
| git identity | `c86c4165…`, `feat/dualj-0.0.3` |

主证据位于 `/tmp/dualj-f7-8r0-final/`；并发启动造成资源争用的
`wall-aggregate-5.json`、`wall-scientific-5.json`、`wall-schwarz-3.json` 已明确判废，本文只用
带 `-sequential-` 的替代批次。

## 10. Benchmark methodology

**PROVEN**：driver 总是用绝对 binary，先清除所有 inherited `DUALJ_*`，再按请求设置 research
control。primary mode 是 current DEFAULT/AUTO；没有用 forced-reference 数参与排名。cheap workload
warmup 1 + n=7；aggregate/spinor/optical n=5；Schwarz n=3；kg26x8 n=1 exploratory。
profile 为 warmup 1 + n=3（kg n=1），使用每个 counter 的中位数。斜率是
`log(time)=a+b*log(N)` 的 OLS，报告 b 与 R²。

**MEASURED**：trace-off、detail profile、branch ladder、aggregate ladder、contract-frame ladder、
RS-009 shadow 均是独立批次；profile wall 只用于校验该 profile 的内部占比，trace-off wall 才是
当前 wall baseline。

## 11. Instrumentation overhead

新增 timer 只位于每函数 `analyzeFunction` 六个真实 stage 边界；没有给 node hot loop 加 clock，
没有 default persistent state。

| workload | OFF median | ON median | overhead |
|---|---:|---:|---:|
| Full, n=7 pair | 322.739 | 320.840 | -0.59% |
| aggregate, n=7 pair | 1,064.955 | 1,114.788 | +4.68% |
| branch800, n=7 pair | 316.053 | 322.712 | +2.11% |
| fdtd, initial n=7 pair | 156.097 | 164.329 | +5.27% |
| fdtd, refined n=15 pair | 141.421 | 144.590 | **+2.24%** |

**MEASURED — PASS**：fdtd 初批仅高 0.27 percentage point，按规则 refine 一次；扩大到 15 个
交错 pair 后为 2.24%。四个代表 workload 最终均 <=5%。

## 12. Current trace-off walls

| workload | n | median | mean | min | max |
|---|---:|---:|---:|---:|---:|
| Full-KG 6x4 | 7 | **338.747** | 333.034 | 293.915 | 396.114 |
| aggregate-800 | 5 | **995.199** | 998.132 | 959.511 | 1,049.322 |
| fdtd | 7 | **131.429** | 132.902 | 127.724 | 139.558 |
| branch100 | 7 | 12.793 | 12.907 | 12.267 | 13.546 |
| branch200 | 7 | 28.116 | 28.447 | 26.750 | 31.833 |
| branch400 | 7 | 79.177 | 79.833 | 77.165 | 84.915 |
| branch800 | 7 | **279.828** | 295.475 | 261.506 | 348.327 |
| gray_scott | 7 | 223.181 | 219.869 | 202.130 | 244.285 |
| heat zero | 7 | 45.098 | 46.226 | 40.756 | 51.264 |
| heat neumann | 7 | 50.136 | 54.653 | 44.994 | 75.803 |
| scalar-call-800 | 7 | 27.570 | 28.189 | 25.722 | 32.056 |
| field/aggregate-heavy | 7 | 36.475 | 36.968 | 33.787 | 39.536 |
| nominal cleanup-heavy | 7 | 2.963 | 3.039 | 2.630 | 3.627 |
| spinor GPE | 5 | 443.072 | 441.704 | 424.382 | 458.208 |
| optical-lattice GPE | 5 | 367.133 | 362.742 | 336.773 | 397.782 |
| Schwarz spinor | 3 | 1,315.824 | 1,320.817 | 1,271.246 | 1,375.381 |
| Schwarz lapse | 3 | 1,215.629 | 1,211.841 | 1,187.285 | 1,232.608 |
| kg26x8 exploratory | 1 | 57,864.630 | 57,864.630 | 57,864.630 | 57,864.630 |

## 13. Current phase profile

下表是 detail batch 中位数。parse/lexical/nominal construction/contract formation 是 top-level
`EXCLUSIVE` phases；contract flow/result 是 contract formation 的 children；result body 又是
contract result child。不要横向求和父子项。

| workload | parse EXCL | lexical EXCL | nominal construction EXCL | contract formation ENV | contract flow child | contract result child | production flow/result actually executed |
|---|---:|---:|---:|---:|---:|---:|---:|
| Full | 10.948 | 7.266 | 0.878 | 290.277 | 14.798 | 264.214 | 0.007 / 0.004 |
| aggregate | 4.027 | 2.004 | 0.161 | 979.115 | 4.127 | 935.973 | 0.002 / 0.003 |
| fdtd | 27.777 | 24.707 | 1.788 | 75.754 | 39.669 | 28.159 | 0.003 / 0.004 |
| branch800 | 19.285 | 18.377 | 1.783 | 221.516 | 31.147 | 130.372 | 0.002 / 0.001 |
| spinor | 79.258 | 77.463 | 7.723 | 245.231 | 117.148 | 95.643 | 0.004 / 0.003 |
| optical | 66.303 | 64.156 | 6.099 | 223.525 | 103.091 | 88.285 | 0.003 / 0.003 |
| heat | 8.420 | 5.013 | 0.715 | 23.045 | 14.391 | 7.643 | 0.002 / 0.002 |

`aggregate_instantiation_total_ns`、aggregate Copy/QV/freshness/commit、field scan、call/binding
lookup 均为 contract-result/body 内的 `ENVELOPE` 或 child。promotion validation/assembly/root-only
diagnostics 是 promotion report 的独立 bookkeeping；普通 workload 无 replay。`program_assembly_ns`
是 post-production exclusive 小项。

## 14. Artifact promotion current state

**MEASURED**：Full 11/11、aggregate 2/2、fdtd 3/3、branch 1/1 callable promoted；全部
`production_flow_executions=0`、`production_result_executions=0`。Full validation **1.041 ms**、
assembly **0.043 ms**、root-only diagnostics **0.000219 ms**；retained accounted bytes
7,854,143。kg 受 budget 限制实际 replay 一个大型 callable，因此 contract 与 production result
各约 29 s；该 n=1 profile 的 aggregate/QV/LS counters 是两次实际执行的总量，已标为
`ENVELOPE/OVERLAPS`，没有伪装成单 pass。

## 15. Flow certificate current state

**MEASURED**：所有 primary query 均 certificate-valid；Full 270、fdtd 2,336、branch 3,200、
spinor 604、optical 1,044、heat 16、Schwarz 各 1,162、kg 4,858。invalid hit、unknown
fallback 与 authoritative recompute 均为 0。QV-006 已从秒级 pathology 变成 O(1) query，继续 P3。

## 16. Projection fast-path current state

| workload | queries | fast hits | fallbacks | fast/fallback time |
|---|---:|---:|---:|---:|
| fdtd | 1,178 | 1,178 | 0 | 0.031 / 0 ms |
| branch800 | 3,200 | 3,200 | 0 | 0.089 / 0 ms |
| heat | 14 | 10 | 4 | ~0 / 0.538 ms |

**MEASURED**：projection 不再 material。branch ladder 的 fast-work slope **0.95314**（R²
0.99713），N=800 仅 0.0815 ms；heat 的 4 个非 identity input 正常走 frozen full fallback，
不是 regression。

## 17. Updated LS census

每格为 `calls / examined / mean / max / ms`；0 表示当前实测 dormant。

| workload | LS-003 | LS-006 | LS-007+008 | LS-009 | LS-013 |
|---|---|---|---|---|---|
| Full | 2289 / 629184 / 274.9 / 441 / 0.636 | 430 / 97144 / 225.9 / 441 / 0.393 | 1912 accesses / 9,386,084 / 4,908.0 / 3,940 / **12.043** | 1912 / 432084 / 226.0 / 384 / 0.322 | 5160 / 18696 / 3.62 / 11 / 0.159 |
| aggregate | 801 / 322802 / 403.0 / 803 / 0.312 | 802 / 323606 / 403.5 / 804 / 2.475 | 800 / 7,043,200 / 8,804.0 / 8,797 / **8.768** | 800 / 640800 / 801.0 / 1600 / 0.422 | 0 |
| fdtd | 2268 / 2,579,847 / 1137.5 / 2271 / 1.694 | 2268 / 2,579,847 / 1137.5 / 2271 / 3.689 | 0 | 0 | 2488 / 2488 / 1 / 1 / 0.080 |
| branch800 | 2401 / 2,886,002 / 1202.0 / 2402 / 1.846 | 2401 / 2,886,002 / 1202.0 / 2402 / 9.156 | 0 | 0 | 0 |
| spinor | 4201 / 8,838,901 / 2104.0 / 4204 / 6.231 | 4201 / 8,838,901 / 2104.0 / 4204 / 14.199 | 0 | 0 | 0 |
| optical | 3855 / 7,440,149 / 1930.0 / 3857 / 5.828 | 3855 / 7,440,149 / 1930.0 / 3857 / 14.257 | 0 | 0 | 512 / 512 / 1 / 1 / 0.012 |
| kg n=1 | 48201 / 72,847,844 / 1511.3 / 2601 / 278.445 | 5126 / 6,765,340 / 1319.0 / 2601 / 88.637 | 43128 / 1,869,149,156 / 43,336.0 / 33,260 / **2,840.847** | 43128 / 89,499,860 / 2075.7 / 3328 / 126.482 | 103936 / 377216 / 3.63 / 11 / 3.505 |

分类：LS-007/008 `ACTIVE+MATERIAL/P1`；LS-003/006 在 scientific 仍 active 但 <15 ms，
`ACTIVE+CHEAP/P2-P3`；LS-009、LS-013 `ACTIVE+CHEAP/P3`；未触发项 dormant。当前最贵
linear scan 仍是 LS-007/008。

## 18. Updated RS census

| ID | exact current role | current evidence | classification |
|---|---|---|---|
| RS-006 | flow join/environment comparison family | join Full 0.046、fdtd 0.410、branch 0.708、spinor 0.115、optical 0.212、kg 0.895 ms；branch ladder `sameEnvironment` 0.023 ms | ACTIVE+CHEAP / P3 |
| RS-009 | scalar overwrite registry lookup/retire/source scans | Full 308 overwrites, 2.768M examined, max 5,291, 1.196 ms；aggregate 799, 15.980M, max 11,198, 6.997 ms；scalar800 799, 5.113M, max 3,998, 2.266 ms | FROZEN NO-GO / P3 |

RS-009 shadow lookup+maintenance 为 Full 0.019+0.537、aggregate 0.059+0.758、scalar800
0.048+0.112 ms，全部 0 mismatch。即便 shadow lookup 快，索引维护会吞掉显著比例，原 NO-GO
结论更强而不是更弱。

## 19. Updated QV census

| ID | Full | aggregate | fdtd | branch800 | kg n=1 | current status |
|---|---:|---:|---:|---:|---:|---|
| QV-005 authoritative aggregate schema consistency | 20.745 ms / 850 calls | 83.086 / 1,607 | 0 | 0 | 3,400.974 / 13,786 | ACTIVE child, `OVERLAPS` aggregate family; F7-3 frozen |
| QV-006 validated-at-construction query | 270 hits | 0 | 2,336 hits | 3,200 hits | 4,858 hits | RESOLVED / P3 |
| QV-007 cleanup wellformedness | 0 | 0 | 0 | 0 | 0 | DORMANT / P3 |
| QV-011 assignment four-validator cluster | **39.200 ms** | **407.026** | 0 | 0 | **6,622.878** | ACTIVE+MATERIAL / P0 |

**MEASURED**：QV-011 在 spinor、optical、heat、两种 Schwarz 均 0/dormant；它是
aggregate/KG family 的 current structural winner，不是所有 scientific workload 的通用成本。

## 20. Updated LM census

| ID | exact kernel | Full | aggregate | fdtd | branch800 | spinor / optical | kg | status |
|---|---|---:|---:|---:|---:|---:|---:|---|
| LM-001 | indexed registry end-append/merge commit `ENVELOPE` | 9.869 | 11.299 | 0 | 0 | 0 / 0 | 4,342.340 | mandatory materialization, F7-3/4 boundary / P2 |
| LM-002 | result concrete-iteration frame save+restore | 1.254 | 0 | 0.090 | 39.697 primary; 47.457 ladder | 0.239 / 0.280 | 21.406 | NEW-CR-001 exact subkernel / P2 |

LM-001 kg 是 contract+one production replay aggregate-instantiation 的 parent-side commit total；不能把
全部当作可消除。LM-002 branch dynamic count 为 800 save + 800 restore，其他 ordinary loop 通常只有
1 次。

## 21. New hotspot census

| ID | exact kernel | measured signal | complexity | decision |
|---|---|---|---|---|
| NEW-CR-001 | `saveConcreteIterationState` + `restoreConcreteIterationState` full concrete frame at every result-analysis loop site | branch ladder N=800 47.457 ms；save slope 2.05589 | per site O(frame records), ladder campaign O(N²) | real but below branch economic bar；rank #3 |
| QV-011 | aggregate Copy entry authority→topology→type→value revalidation | 39.200 / 407.026 / 6,622.878 ms | each Copy O(A+E+V) to O(M log M+E log E+V log V) helpers; campaign ~O(N²) | rank #1 / next research Gate |
| LS-007/008 | field parent/child whole-world scans | Full 12.043, aggregate 8.768, kg 2,840.847 ms | O(accesses·world) | rank #2；lowest proof burden, narrow coverage |

`contract_result`、aggregate instantiation、result body/call 都保留为 `ENVELOPE`，不作为可实施 Gate
名称。

## 22. Contract-result attribution

**PROVEN call graph**：

    SourceCallableContractFormation::analyze
      -> analyzeSourceFunctionControlFlowImpl                 [contract_flow]
      -> analyzeDualJSourceFunctionResultImpl                 [contract_result]
         -> Analyzer::analyzeSingle
            -> Analyzer::analyzeFunction
               -> prepareFrame
               -> analyzeNode(function body)                  [result body]
               -> unresolved/normal exit aggregation
               -> analyzeFunctionResultExitObservations + expectation/evidence
               -> snapshotAbstractBindings/snapshotBindings
               -> SourceFunctionResultAnalysis assembly

formation 对返回的 result artifact 做 caller-side projection 在 `contract_result` timer 之外。因此 timer
是每函数 result analysis 的 `INCLUSIVE ENVELOPE`，六个新 stage 是互斥 siblings；body 内的 call、
assignment、aggregate、field、LM timers 又是 children。

| workload | executions | prepare | body | exit aggregation | evidence/check | snapshot | assembly | parent contract_result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Full | 11 | 1.150 | **262.368** | 0.034 | 0.008 | 0.237 | 0.005 | 264.214 |
| aggregate | 2 | 0.128 | **935.615** | 0.007 | 0.004 | 0.107 | 0.001 | 935.973 |
| fdtd | 3 | 3.051 | **19.904** | 0.006 | 0.006 | 4.873 | 0.003 | 28.159 |
| branch800 | 1 | 2.505 | **122.851** | 0.001 | 0.002 | 5.172 | 0.001 | 130.372 |
| spinor | 3 | 9.963 | **68.734** | 0.005 | 0.005 | 16.380 | 0.004 | 95.643 |
| optical | 2 | 8.728 | **64.417** | 0.004 | 0.004 | 15.013 | 0.003 | 88.285 |
| heat | 2 | 0.289 | **6.775** | 0.003 | 0.004 | 0.541 | 0.002 | 7.643 |

**MEASURED**：真实 dominant category 是 result-expression/body walk，不是 return aggregation、
evidence、assembly。branch body 内可进一步定位到 LM-002、assignment 与 required node walk；
aggregate/Full body 内则定位到 aggregate Copy/QV family。

## 23. Contract-result scaling

### Branch ladder（自然暴露 mixed growth）

| metric, N=100→800 | values ms | slope | R² |
|---|---|---:|---:|
| trace-off wall | 12.793, 28.116, 79.177, 279.828 | 1.48471 | 0.98946 |
| contract result | 3.375, 9.596, 31.879, 154.930 | 1.82933 | 0.99083 |
| result body | 2.966, 8.748, 29.395, 146.431 | 1.86259 | 0.99142 |
| LM-002 save | 0.622, 1.975, 8.441, 44.297 | 2.05589 | 0.99379 |
| LM-002 restore | 0.036, 0.099, 0.497, 3.160 | 2.17225 | 0.98464 |
| result snapshot | 0.177, 0.504, 1.391, 5.999 | 1.67086 | 0.99190 |

### Isolated frame ladder（固定一个 loop）

生成 N=100/200/400/800/1200 个 persistent scalar bindings + 2 controls；每个程序恰有 1 loop、
0 branch、0 explicit return。manifest 记录文件绝对路径/SHA-256、binding/loop/branch/return counts。

| metric | 100, 200, 400, 800, 1200 ms | slope | R² |
|---|---|---:|---:|
| trace-off wall | 3.130, 3.851, 6.258, 9.630, 15.494 | 0.63851 | 0.96650 |
| contract result | 0.212, 0.373, 0.811, 2.122, 4.709 | 1.23609 | 0.97911 |
| result body | 0.123, 0.226, 0.495, 1.355, 2.936 | 1.26628 | 0.98203 |
| LM-002 save（1 call） | 0.010, 0.033, 0.062, 0.104, 0.155 | 1.05988 | 0.96641 |
| result snapshot | 0.042, 0.092, 0.229, 0.742, 1.683 | 1.47498 | 0.98836 |

**INFERENCE**：branch campaign 的近二次 LM-002 是 N 个独立 loop site × 增长中的 O(N) frame；
单次 save 本身近线性。`contract_result` 的 ~1.83 是 LM-002、snapshot、declaration/assignment scan
与必要 AST walk 的 mixed envelope，不是 body 被 production 权威等价地重复执行。

## 24. QV-011 current attribution

实际短路顺序由源码固定为 authority→topology→type→value。四项是互斥 validator timers；
subtree copy、publication/insert、provenance 是后续 siblings。whole assignment Copy 是 parent
`ENVELOPE`。

| exact lane | Full | aggregate800 | kg26x8 n=1 | relation |
|---|---:|---:|---:|---|
| authority validation | 4.812 | 42.078 | 796.434 | EXCLUSIVE validator 1 |
| topology validation | 6.084 | 66.524 | 1,037.810 | EXCLUSIVE validator 2 |
| type validation | 6.133 | 92.943 | 1,214.854 | EXCLUSIVE validator 3 |
| value validation | 22.171 | 205.482 | 3,573.780 | EXCLUSIVE validator 4 |
| **four-validator exact sum** | **39.200** | **407.026** | **6,622.878** | rank value |
| subtree copy | 2.416 | 11.903 | 999.520 | after validation |
| publication/insert | 0.429 | 3.048 | 65.037 | not a validator |
| provenance | 2.263 | 13.001 | 506.834 | sibling after Copy |
| whole assignment Copy | 45.603 | 440.351 | 8,413.606 | ENVELOPE; do not add children |

aggregate N=50/100/200/400/800：four-validator 1.438/6.611/25.766/103.460/
420.195 ms，slope **2.03490**, R² **0.99964**，calls 精确为 N。value-only slope
2.01601。QV-011 相对 frozen pre-F7-7 的 37.049/365.110/6,467.097 ms 略高，排名信号没有消失。

## 25. Aggregate current attribution

| exact timer | Full | aggregate800 | kg n=1 | relation/status |
|---|---:|---:|---:|---|
| aggregate instantiation total | 169.201 | 453.715 | 39,277.252 | ENVELOPE；kg 含 contract+replay |
| prepare | 15.734 | 20.104 | 8,451.819 | child |
| prospective copy | 15.629 | 34.648 | 5,505.247 | child |
| scratch build | 26.063 | 54.537 | 5,957.743 | exact materialization child |
| QV-02 / QV-03 / QV-04 | 12.749 / 20.130 / 60.141 | 44.695 / 77.306 / 168.502 | 2,537.562 / 3,374.644 / 10,344.936 | validation children, F7-3 frozen |
| QV-005 | 20.745 | 83.086 | 3,400.974 | cross-lane attribution; OVERLAPS parent |
| QV-006-like instantiation check | 15.278 | 41.177 | 2,494.737 | child; not flow certificate pathology |
| commit / LM-001 | 9.869 | 11.299 | 4,342.340 | mandatory child envelope |
| freshness value / graph | 8.525 / 5.999 | 7.556 / 10.536 | 5,190.300 / 3,189.051 | child |
| QV-011 assignment cluster | 39.200 | 407.026 | 6,622.878 | outside instantiation sibling within result body |

**PROVEN**：aggregate-instantiation parent 本身不合格作为 Gate；当前最清楚、未被 frozen F7-3
覆盖的 removable exact cluster 是 QV-011 Copy entry revalidation。

## 26. Flow post-projection profile

| workload | contract flow ENV | join child | project total child | project fast | fixed-point/iteration observation |
|---|---:|---:|---:|---:|---|
| Full | 14.798 | 0.046 | 0.013 | 0.004 | 12 loop analyses |
| fdtd | 39.669 | 0.410 | 0.091 | 0.031 | 1 loop; 1,178 identity projections |
| branch800 | 31.147 | 0.708 | 0.244 | 0.089 | 800 independent loop analyses |
| spinor | 117.148 | 0.115 | 0.024 | 0.008 | 1 large loop |
| optical | 103.091 | 0.212 | 0.040 | 0.014 | 1 large loop |
| heat | 14.391 | 0.120 | 0.539 | ~0 | 4 full fallbacks dominate projection child |

**INFERENCE**：flow 余量现在主要是 required control-flow/body evaluation，不是 project、join、
same-environment 或 QV-006。R0 没有足够 exact removable child 来把 flow envelope升级为 Gate。

## 27. Branch scaling

| metric | 100→800 ms | slope | R² |
|---|---|---:|---:|
| trace-off wall | 12.793→279.828 | **1.48471** | 0.98946 |
| contract formation | 7.500→258.970 | 1.70160 | 0.99151 |
| contract flow | 2.745→34.005 | 1.22297 | 0.99184 |
| contract result | 3.375→154.930 | 1.82933 | 0.99083 |
| parse | 3.023→21.747 | 0.93866 | 0.98878 |
| lexical | 1.324→21.528 | 1.34244 | 0.98265 |
| join | 0.069→0.736 | 1.13094 | 0.98729 |
| same environment | endpoint 0.023 | small | — |
| project FAST work | 0.011→0.082 | **0.95314** | 0.99713 |

**MEASURED answer**：当前批次总 wall slope 不是 frozen F7-7 的 1.276，而是 **1.485**；差异
来自批次/机器噪声及当前 ladder。因果排名很清楚：contract result body（尤其 N×frame-copy）、
contract flow、lexical growth 与 parse 共同决定；旧 project Θ(N²) 已不存在。若仅研究性地消除
NEW-CR-001 plausible 15–25 ms，branch800 trace wall residual 约 **255–265 ms**；本 Gate 选择的
QV-011 对 branch dormant，预测 branch wall 不变。

## 28. fdtd remaining-cost profile

当前 trace wall 131.429 ms；profile source 349,139 bytes、3 functions、38,527 result node visits。

| current contributor | ms | % trace wall | exact/dynamic kernel | complexity | plausible removable |
|---|---:|---:|---|---|---:|
| contract flow | 39.669 | 30.2% | 3 function flow analyses; project only 0.091 | O(AST + flow facts) ENV | no proven >=30 ms child |
| parse | 27.777 | 21.1% | one 349 KB source parse | O(bytes/tokens) | UNKNOWN, required work |
| lexical | 24.707 | 18.8% | source lexical resolution | O(nodes + active scans) | <10 ms currently evidenced |
| result body | 19.904 | 15.1% | 3 semantic body walks, 38,527 visits | O(AST + semantic operations) ENV | no authority-equivalent duplicate |
| result snapshot | 4.873 | 3.7% | 3 function-final binding snapshots | O(frame records) | low single-digit |

**MEASURED answer**：剩余 ~0.14 s 由 flow + parse + lexical + required result walk 分摊；没有新的
30–50 ms exact removable kernel。projection 0.091 ms、QV-006 O(1)、join 0.410 ms 都不是答案。

## 29. Heat control

trace-off heat-zero **45.098 ms**、heat-neumann **50.136 ms**。profile heat：parse 8.420、
lexical 5.013、contract flow 14.391、contract result 7.643 ms。14 次 projection 中 10 identity
hits、4 authoritative fallback 共 0.538 ms；QV-011/field scan dormant。结果与 F7-7 的“heat
approximately neutral”一致，没有为 heat 构造虚假优化机会。

## 30. Full-KG top five

以下选 exact leaf/cluster，避免把 `contract_result`、result call 或 aggregate-instantiation parent 与
children 重复列入；百分比用 trace-off 338.747 ms。

| rank | exact kernel | ms | % | complexity/calls | plausible removable | proof risk |
|---:|---|---:|---:|---|---|---|
| 1 | QV-011 four validators | **39.200** | 11.6% | 192 Copy entries; max V=3,933 | **32–35 ms** | medium |
| 2 | QV-005 authoritative schema consistency | 20.745 | 6.1% | 850 calls / 171,046 records | frozen; no new claim | high/frozen |
| 3 | LS-007/008 parent+child world scans | 12.043 | 3.6% | 1,912 accesses / 9.386M examined | 8–9 ms | low–medium |
| 4 | parser | 10.948 | 3.2% | 121,105-byte source | UNKNOWN; required | high scope |
| 5 | LM-001 commit/materialization | 9.869 | 2.9% | 374 commits | <=3 ms without new proof | high lifetime |

Full 的唯一清晰 >=20 ms plausible exact candidate 是 QV-011。

## 31. Aggregate top five

百分比用 trace-off 995.199 ms；所有 aggregate-family child 与 parent `OVERLAPS`，表内不求和。

| rank | exact kernel | ms | % | complexity/calls | plausible removable | proof risk |
|---:|---|---:|---:|---|---|---|
| 1 | QV-011 four validators | **407.026** | 40.9% | 800 calls; ~quadratic campaign | **340–370 ms** | medium |
| 2 | QV-005 schema consistency | 83.086 | 8.3% | 1,607 calls / 1.28M records | frozen; no new claim | high/frozen |
| 3 | aggregate scratch build | 54.537 | 5.5% | 0.64M parents + 2.56M child-owner entries | mostly mandatory; <=15 ms hypothesis | high |
| 4 | LM-001 commit | 11.299 | 1.1% | 800 commits | <=3 ms | high lifetime |
| 5 | LS-007/008 world scans | 8.768 | 0.9% | 800 accesses / 7.043M examined | 6–7 ms | low–medium |

## 32. fdtd top five

这些是互斥 top-level/stage siblings；`result body` 没有再和其 children 同列。

| rank | exact stage/kernel | ms | % | calls/dynamic size | plausible removable | proof risk |
|---:|---|---:|---:|---|---|---|
| 1 | contract flow `ENVELOPE` | 39.669 | 30.2% | 3 functions | no exact >=30 ms child | high |
| 2 | parse | 27.777 | 21.1% | 349 KB | UNKNOWN | high scope |
| 3 | lexical resolution | 24.707 | 18.8% | one program | <10 ms evidenced | medium |
| 4 | contract result body `ENVELOPE` | 19.904 | 15.1% | 38,527 nodes | no duplicate pass | high semantic |
| 5 | result snapshot | 4.873 | 3.7% | 3 final frames | low single-digit | medium |

## 33. Branch top five

用同一 scaling profile N=800 endpoint，百分比仍对 trace-off 279.828 ms；五项互不以父 timer 重复。

| rank | exact kernel | ms | % | calls/dynamic size | plausible removable | proof risk |
|---:|---|---:|---:|---|---|---|
| 1 | NEW-CR-001 LM-002 save+restore | **47.457** | 17.0% | 800+800 growing frames | **15–25 ms** | medium–high |
| 2 | contract flow `ENVELOPE` | 34.005 | 12.2% | 800 loop sites | no exact >=20 ms child | high |
| 3 | result assignment | 23.463 | 8.4% | loop-body assignments | <=8 ms hypothesis | high semantic |
| 4 | parse | 21.747 | 7.8% | 216,782-byte generated source | UNKNOWN | high scope |
| 5 | lexical resolution | 21.528 | 7.7% | generated declarations/scopes | <=8 ms evidenced | medium |

没有 exact candidate 达到 75 ms plausible branch saving。dominant parent `contract_result` 不能当作
removable 155 ms。

## 34. Scientific matrix

### Candidate matrix（current measured ms）

| candidate | Full | aggregate | fdtd | branch800 | spinor | optical | Schwarz spinor | Schwarz lapse | kg |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| QV-011 four validators | **39.200** | **407.026** | 0 | 0 | 0 | 0 | 0 | 0 | **6,622.878** |
| LS-007/008 field world scan | 12.043 | 8.768 | 0 | 0 | 0 | 0 | 0 | 0 | **2,840.847** |
| NEW-CR-001 LM-002 save+restore | 1.254 | 0 | 0.090 | 39.697 | 0.239 | 0.280 | 0.241 | 0.225 | 21.406 |
| RS-006 join | 0.046 | 0 | 0.410 | 0.708 | 0.115 | 0.212 | 0.204 | 0.236 | 0.895 |
| QV-006 certificate | 270 hits | 0 | 2,336 hits | 3,200 hits | 604 hits | 1,044 hits | 1,162 hits | 1,162 hits | 4,858 hits |

### Spinor top five

| rank | exclusive stage | ms | % of 443.072 wall | calls/dynamic size | plausible removable / risk |
|---:|---|---:|---:|---|---|
| 1 | contract flow ENV | 117.148 | 26.4% | 3 functions | no exact large child / high |
| 2 | parse | 79.258 | 17.9% | 1.343 MB | UNKNOWN / high scope |
| 3 | lexical | 77.463 | 17.5% | one program | <15 ms evidenced / medium |
| 4 | result body ENV | 68.734 | 15.5% | 132,333 visits | no duplicate authority / high |
| 5 | result snapshot | 16.380 | 3.7% | 3 frames | <10 ms / medium |

### Optical-lattice GPE top five

| rank | exclusive stage | ms | % of 367.133 wall | calls/dynamic size | plausible removable / risk |
|---:|---|---:|---:|---|---|
| 1 | contract flow ENV | 103.091 | 28.1% | 2 functions | no exact large child / high |
| 2 | parse | 66.303 | 18.1% | 0.970 MB | UNKNOWN / high scope |
| 3 | result body ENV | 64.417 | 17.5% | 102,387 visits | no duplicate authority / high |
| 4 | lexical | 64.156 | 17.5% | one program | <15 ms evidenced / medium |
| 5 | result snapshot | 15.013 | 4.1% | 2 frames | <10 ms / medium |

Schwarz 的 top phases 同样是 flow 366.783/356.084、lexical 349.082/302.474、parse
273.633/282.993、result body 172.857/150.039 ms；没有 QV-011 或 field-scan activity。

## 35. Allocation/copy attribution

| workload | result call ENV | result assignment ENV | aggregate instantiation ENV | assignment Copy ENV | scratch build | commit |
|---|---:|---:|---:|---:|---:|---:|
| Full | 201.738 | 46.805 | 169.201 | 45.603 | 26.063 | 9.869 |
| aggregate | 472.750 | 446.381 | 453.715 | 440.351 | 54.537 | 11.299 |
| kg n=1 | 47,465.404 | 8,800.649 | 39,277.252 | 8,413.606 | 5,957.743 | 4,342.340 |

这些列包含多层 overlap：call 可包含 callee result/aggregate instantiation，assignment Copy 包含 QV-011
和 subtree insert，aggregate instantiation 包含 scratch/QV/commit/freshness。**不能求和**。精确
copy attribution 表明 Copy parent 的主要 removable child 是 QV-011 validators；subtree copy、fresh
ID、scratch 与 commit 是实际产物构造，不能仅凭计时假定可删除。R0 未引入 allocator、arena、PMR、
pool、cache 或 index。

## 36. Body-walk duplication

`nodekind_*` component 的动态访问审计如下：

| workload | contract result visits | production result visits | result runs contract/production |
|---|---:|---:|---:|
| Full | 16,013 | 0 | 11 / 0 |
| aggregate | 5,614 | 0 | 2 / 0 |
| fdtd | 38,527 | 0 | 3 / 0 |
| branch800 | 32,806 | 0 | 1 / 0 |
| spinor | 132,333 | 0 | 3 / 0 |
| optical | 102,387 | 0 | 2 / 0 |
| kg n=1 | 164,781 | 164,333 | 11 / 1 |

**PROVEN**：ordinary DEFAULT promotion 没有 contract-result + production-result 双走；production
visits 为零。contract flow 与 contract result 都遍历 source body，但前者建立 stable flow/abrupt state，
后者建立 typed result/ownership/provenance/cleanup facts，是语义不同的 passes，不是 authority-equivalent
duplicate。kg 的一份 production walk 是 artifact budget drop 后实际 replay，成本巨大但属于 frozen F7-4
memory/authority policy，不可从结构近似推出可删除。diagnostics 的 root-only pass 是微秒级，不构成第三次
material body walk。

## 37. Root/readiness/final assembly

普通 `dualj check` 不进入 execution-readiness request，`readiness_ns=0` 是真实 dormant，不是缺失计数器。
`program_assembly_ns` 为 Full 0.016、aggregate 0.014、fdtd 0.025、branch 0.002、spinor 0.010、
optical 0.008、heat 0.011、kg 0.182 ms。promotion root-only diagnostics Full 0.000219 ms；
result analysis assembly 各 workload <=0.007 ms。三类均 P3，不能解释当前墙钟。

## 38. Top-three candidates

最终排名恰好三项：

| Rank | ID | exact kernel | Full ms | aggregate ms | fdtd ms | branch ms | scientific coverage | plausible saving | proof risk |
|---:|---|---|---:|---:|---:|---:|---|---|---|
| 1 | **QV-011** | aggregate Copy entry authority→topology→type→value revalidation | **39.200** | **407.026** | 0 | 0 | kg **6,622.878**；其余 scientific dormant | Full 32–35；agg 340–370 ms；kg 5.7–6.1 s | medium；需 construction authority + fail-closed boundary |
| 2 | **LS-007/008** | field parent/child whole-world lookup scans | 12.043 | 8.768 | 0 | 0 | kg **2,840.847**；其余 dormant | Full 8–9；agg 6–7 ms；kg 1.9–2.2 s | low–medium；index lifetime/memory |
| 3 | **NEW-CR-001** | per-loop concrete result-frame save/restore | 1.254 | 0 | 0.090 | **39.697** primary / 47.457 ladder | 0.225–0.280 ordinary; kg 21.406 | branch 15–25 ms | medium–high；result/cleanup lifetime |

架构风险：QV-011 中等且边界清楚；LS index 中等、维护面跨 registry；NEW-CR-001 中高，容易改变
representative-iteration isolation。memory risk：QV-011 low–medium（小型 provenance/certificate metadata
假说）；LS medium（索引容量/失效）；NEW-CR-001 medium–high（COW/delta/snapshot lifetime）。

## 39. Economic models

数字是对 exact gross 的研究预算，不是承诺的实现结果。

| candidate/workload | current gross | unavoidable residual | required bookkeeping | conservative saving | plausible saving | optimistic saving |
|---|---:|---:|---:|---:|---:|---:|
| QV-011 Full | 39.200 | 3–6 | 1–3 | 26 | **32–35** | 37 |
| QV-011 aggregate | 407.026 | 25–50 | 8–20 | 285 | **340–370** | 395 |
| QV-011 kg | 6,622.878 | 400–700 | 100–300 | 4,800 | **5,700–6,100** | 6,400 |
| LS-007/008 Full | 12.043 | 2–3 | 1–2 | 6 | **8–9** | 10 |
| LS-007/008 aggregate | 8.768 | 1–2 | 1–2 | 4 | **6–7** | 7.5 |
| LS-007/008 kg | 2,840.847 | 300–600 | 150–400 | 1,500 | **1,900–2,200** | 2,400 |
| NEW-CR-001 branch ladder | 47.457 | 12–25 | 3–8 | 8 | **15–25** | 35 |

QV-011 bookkeeping 表示未来 Gate 必须研究的 construction-time validation witness/失效边界；不是 R0
已经选择的数据结构。LS 的 residual 是实际 lookup + index maintenance。NEW-CR-001 必须保留每个 loop
representative iteration 与 callable-final registry 的隔离，因此 gross 不能全删。

## 40. P0/P1/P2/P3 classification

| priority | families | rationale |
|---|---|---|
| **P0** | QV-011 exact assignment validator cluster | Full tens ms + aggregate hundreds ms + kg seconds；可限定研究边界 |
| **P1** | LS-007/008 | kg seconds、proof burden 最低，但 Full <10 ms plausible、覆盖窄 |
| **P2** | NEW-CR-001；parse/lexical/flow/result envelopes；LM-001；QV-005 attribution | material/latent 或 required work；未达到当前 exact economic/proof bar |
| **P3** | RS-006/009；QV-006/007；LS-003/006/009/013；joins/project；root/readiness/assembly | frozen resolved/no-go、dormant 或 cheap |

## 41. Historical hotspots resolved

| family | old status | current status | why changed |
|---|---|---|---|
| F7-3 validation family | dominant aggregate/world asymptotics | FROZEN; remaining children attribution only | asymptotic repairs completed；parent no longer valid Gate name |
| F7-4 duplicate production analysis | production replay candidate | RESOLVED on ordinary DEFAULT | promotion makes production flow/result executions 0 |
| RS-009 | suspected scalar overwrite winner | FROZEN NO-GO | current exact 1.196/6.997/2.266 ms |
| QV-006 | fdtd/branch seconds | RESOLVED / P3 | certificate hits O(1), no authoritative recompute |
| F7-7 projection | fdtd/branch dominant Θ(N²) | RESOLVED / P3 | identity fast work <0.1 ms, slope 0.953 |
| QV-011 | historical rank #2 | **CURRENT rank #1** | current 39.200/407.026/6,622.878 ms |
| LS-007/008 | largest surviving linear scan | CURRENT rank #2 | 12.043 Full, 2.841 s kg；coverage still narrow |
| contract-result family | branch hint ~139.7 ms ENV | current ENV 130.372–154.930；exact NEW-CR-001 rank #3 | decomposition isolates body + frame snapshots; removable economics below bar |

应永久忽略（除 correctness defect）：F7-3/F7-4 redesign、RS-009、QV-006 production pathology、
F7-7 project fast path、LS-013、root/readiness/final assembly。它们不是“昨天的 #2 自动升 #1”。

## 42. Current highest linear scan

**MEASURED**：仍是 **LS-007/008 field parent/child world scans**。Full 1,912 accesses 检查
9.386M records、12.043 ms；aggregate 7.043M、8.768 ms；kg contract+replay 检查 1.869B、
2,840.847 ms。它是最贵 linear scan，但不因该称号自动晋升；Full saving 未到 10 ms、科学覆盖窄。

## 43. Current highest structural cost

**MEASURED**：最大 surviving exact nonlinear/structural frontend cost 是 **QV-011**；aggregate
ladder slope 2.03490，aggregate 407.026 ms、kg 6.623 s。branch 内最大的 structural parent 是
`contract_result`，但其 exact scalable child NEW-CR-001 gross 47.457 ms、plausible 15–25 ms；parent
不是 removable cost。aggregate-instantiation 也是 ENVELOPE，不胜过 exact QV-011。

## 44. GO/NO-GO candidates

| candidate | decision | reason |
|---|---|---|
| QV-011 | **GO / rank #1** | 跨 Full+aggregate+kg economics，dangerous exponent，bounded research boundary |
| LS-007/008 | GO-capable but not selected | proof burden最低、kg强；Full/coverage较弱且 index memory/lifetime 面更宽 |
| NEW-CR-001 | NO-GO as next Gate | exponent real但 branch plausible仅15–25 ms，未过75 ms bar |
| broad contract-result optimization | NO-GO | parent ENVELOPE，不是精确问题 |
| broad aggregate-instantiation optimization | NO-GO | parent ENVELOPE且 F7-3 frozen |
| RS-009/QV-006/project | permanent ignore | frozen NO-GO/resolved，无 regression |

结论：frontend optimization 应继续 **一个** bounded Gate，然后重新量测；不是因为 F7 系列必须继续，
而是 QV-011 当前确实超过 Full/aggregate/KG economic bars。

## 45. Exactly one next Gate

> **F7-8R1 — aggregate Copy entry four-validator revalidation research**

精确问题是：在 `source::copyAggregateValue` assignment entry 上，已经由受控 construction path 产生的
aggregate/value registries，是否能携带足够 authority，使 authority→topology→type→value 四级全量
revalidation 被安全地证明冗余，同时对 public/standalone/malformed/cross-authority input 永远 fail closed。
R1 只研究 authority、invalidations、fallback oracle、memory 与 economics；R0 没有实现它。

### 45.1 Direct questions

1. Current DEFAULT Full-KG wall？**338.747 ms trace-off median。**
2. Current aggregate-800 wall？**995.199 ms。**
3. Current fdtd wall？**131.429 ms。**
4. Current branch800 wall？**279.828 ms。**
5. 什么替代 projection 成为 branch dominant？**`contract_result` result-body envelope；精确 exposed child 是 NEW-CR-001 frame snapshot。**
6. Exact current `contract_result` cost？**主 profile 130.372 ms；scaling 同批 N=800 为 154.930 ms。**
7. Exact scaling？**branch ladder slope 1.82933/R² 0.99083；隔离 frame ladder slope 1.23609/R² 0.97911。**
8. exact dominant subkernel？**result body；其中最大已分离 exact removable suspect 是 `saveConcreteIterationState`/restore。**
9. Current QV-011 Full？**39.200 ms。**
10. Current QV-011 aggregate？**407.026 ms。**
11. Current QV-011 kg？**6,622.878 ms，n=1，含 contract+实际 production replay。**
12. QV-011 值得独立 Gate？**是，current rank #1。**
13. Current highest linear scan？**LS-007/008。**
14. Current highest structural/nonlinear cost？**exact QV-011；branch-specific parent 是 contract result。**
15. fdtd top three？**contract flow 39.669、parse 27.777、lexical 24.707 ms。**
16. branch top three exact non-parent costs？**LM-002 47.457、contract flow 34.005 ENV、result assignment 23.463 ms。**
17. Full top five？**QV-011 39.200、QV-005 20.745、LS-007/008 12.043、parse 10.948、LM-001 commit 9.869 ms。**
18. aggregate top five？**QV-011 407.026、QV-005 83.086、scratch 54.537、commit 11.299、LS-007/008 8.768 ms。**
19. 有 material repeated body/result walk？**ordinary DEFAULT 没有；kg 有一次 budget-authorized replay，不可假定 authority-equivalent。**
20. 有 >=20 ms plausible Full saving？**有，QV-011 32–35 ms。**
21. 有 >=50 ms plausible fdtd/scientific saving？**fdtd/普通 GPE 没有；kg 的 QV-011 有 5.7–6.1 s。**
22. 有 >=75 ms plausible branch saving？**没有；NEW-CR-001 仅 15–25 ms。**
23. best cross-workload economics？**QV-011。**
24. lowest proof burden？**LS-007/008，但 memory/index维护面不为零。**
25. 应永久忽略的旧热点？**RS-009、QV-006旧 pathology、project Θ(N²)、F7-3/F7-4 broad redesign、LS-013、root/readiness/assembly。**
26. F7 frontend 是否继续？**是，只继续一个 QV-011 research Gate，随后重新排名。**
27. EXACTLY ONE NEXT GATE？**F7-8R1 — aggregate Copy entry four-validator revalidation research。**

## 46. Explicit non-actions

未实现 QV-011；未修改 Copy/validator production semantics；未优化/合并 contract flow/result；未修改
LM-002 snapshot；未添加 cache/index/certificate；未改变 artifact promotion budget/default；未重开
F7-3/4/5/6/7；未改 projection、flow fixed point、cleanup、diagnostics、readiness；未做 runtime/HPC、
Array/SIMD/GPU、allocator/PMR/pooling；未运行旧 F7-6/F7-7 大 corpus；未 push。

## 47. Regression

**MEASURED — PASS**：从 final build graph 自动枚举恰好 **61** 个唯一 `check-dualj-*`
targets，同一个 `cmake --build ... --target <61 targets> -j2` command exit 0：**61/61 PASS**。
这包含 default/reference/unrecognized/validated/verify/force-unknown flow/project mode matrix；没有重跑
F7-6/F7-7 大 qualification corpus。构建只出现仓库既有 compiler warnings。

## 48. Standalone lit

**MEASURED — PASS**：sandbox 首次运行在 0 tests executed 前因 Python multiprocessing
forkserver `PermissionError: Operation not permitted` 失败，分类为 environment failure。完全相同的
`cmake --build build-release-f73i1 --target check-standalone -j2` 在 permitted environment 重跑：

    Total Discovered Tests: 60
      Unsupported: 4
      Passed: 56

即 **56 passed / 4 unsupported / 0 failed**。

## 49. Final status

**Technical R0 result: PASS.** 61/61、standalone 56/4/0、Python syntax、`git diff --check`、
binary build 与 protected-WIP `sha256sum --quiet -c` 全部通过。Current winner 是 **QV-011**；
exactly one next Gate 是 **F7-8R1 — aggregate Copy entry four-validator revalidation research**。
R0 production semantics 未改变；只加入 opt-in stage attribution、证据 driver 严格化、deterministic
frame-ladder generator 与本文。Final Git completion 在 single R0 commit 后的 Gate final report 中记录；
未 push。
