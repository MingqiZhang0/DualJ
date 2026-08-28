# DualJ F7-6R2：QV-006 validated-at-construction 实现与最终资格审计

日期：2026-08-28

## 1. Executive decision

**PROVEN / MEASURED**：F7-6R2 实现正确，且在 QV-006 主导的科学与合成负载上有明确经济价值。最终决定为：

```text
PASS + KEEP OPT-IN
```

`DUALJ_FLOW_VALIDATION` 未设置时仍默认为 `REFERENCE`。本 Gate 不以减少 Gate 数为理由默认启用一套新的 construction-proof certificate 架构。

## 2. Git truth

**PROVEN**：最终化开始时：

```text
branch = feat/dualj-0.0.3
HEAD   = be092ff0cebcebc4e572c3a8455a97f4c2f72321
subject = F7-6R1: study flow environment validation reuse
```

开始时 tracked implementation diff 为 6 个文件、713 insertions、80 deletions；另有两个未跟踪 R2 工具。最终 commit 与包含文档/工具的最终 diff stat 在提交完成后的 Gate final report 中记录。

## 3. Frozen R1 basis

**PROVEN**：F7-6R1 研究文档 `DUALJ_F7_6_QV006_FLOW_ENVIRONMENT_WELLFORMEDNESS_RESEARCH.md` 保持冻结；本 Gate 没有重做 R1 研究。R1 已证明 production arena 的 immutable/dense `StateID`、完整 type-semantics authority 坐标、QV-006 的 canonical predicate、重复检查分布，以及 validated-at-construction tri-state 候选的 proof obligations。

**MEASURED（冻结背景）**：R1 的代表值包括 Full-KG 270 queries、fdtd 2336、branchloop800 3200；shadow mismatch 为 0。R2 重新测量生产实现，不把 R1 shadow 数字冒充 R2 结果。

## 4. Interruption/finalization note

**PROVEN**：核心实现、VERIFY/回归/性能证据在中断前已经基本完成。中断前最后一个 correctness hardening edit 把局部校验对象从 caller-side `fact` 改为：

```cpp
materializeFact(*slot, candidate)
```

即实际紧凑 candidate 的 canonical 物化结果。所有本文标为最终树的 correctness、A/B、counter 与 regression 证据均在该最后 seam 之后重新取得；中断前的大型证据仅作背景。

## 5. Safety/WIP

**PROVEN**：R2 rescue 位于：

```text
/home/mingqi-zhang/dev/tmp/dualj-f7-6r2-20260827-173233/
```

其中保存 Git truth、tracked/cached diff、status、96-path NUL-safe untracked list、逐路径 SHA-256 与 tar archive。最终化开始时重新执行 manifest 校验，96/96 全部 `OK`。Gate 新建的两个 R2 工具和本文不属于 rescue 的 96-path protected baseline。未 reset、restore、clean、stash、rebase、amend 或 push，也未 stage protected WIP。

## 6. Frozen validation authority

**PROVEN**：`SourceProgramTypeContext::formNominalTypes` 完成后创建 immutable `SourceFlowValidationAuthority`，复制 type-universe identity 与已形成 nominal `TypeSemantics`。`FlowStateArena` 持有 `shared_ptr<const ...>`，不持有可变 context 指针；builtin-only production 分析使用 immutable singleton authority。

证书可消费条件是 arena 持有的 authority 与查询 authority 的 shared snapshot identity 完全相同。identity 不匹配时证书不可用。

## 7. Tri-state representation

**PROVEN / MEASURED**：每个 arena 使用两个 dense side vectors：

```text
vector<FlowStateValidation>       // Unknown / Valid / Invalid
vector<FlowStateValidationOrigin> // construction provenance
```

两者当前各 1 byte/state；`FlowStateArena::State` 仍仅含 `DomainId + StateRootId`，`sizeof(State) == 8`。证书没有嵌入或膨胀 State。

## 8. Certificate-is-derived-evidence law

**PROVEN**：certificate 只是不变量的派生证据，不是 semantic authority。状态内容与 frozen type semantics 才是 authority：

- `Valid` 可直接回答 true，但只允许由完整 construction proof 产生；
- `Invalid` 是对实际 canonical stored content 的精确 false 证明；
- `Unknown` 必须回退 canonical full recomputation；
- authority 不兼容时即使 side vector 存在 `Valid`，查询也把它视为 `Unknown`。

## 9. Canonical full oracle

**PROVEN**：`recomputeSourceFlowEnvironmentWellFormed` 保留为 semantic oracle。它从 `environment.bindings()` 物化完整 canonical environment，检查 core environment、严格递增 BindingId 顺序，以及每个 source fact 的 canonical validator。

VERIFY 总是同时取得 certificate answer 与该 oracle answer；不一致时输出 function、arena、state、B、provenance、validation、call site、fast/reference 后 abort。

## 10. Canonical per-fact validator

**PROVEN**：`isSourceBindingFlowFactWellFormedCanonical` 集中实现所有逐 fact 条件：core fact 合法性、init/absence 对偶、type semantics 存在、cleanup/ownership 对偶，以及 expired capability 的 exact lifetime root 要求。full oracle 与 construction publication 共用该 helper。

## 11. Canonical stored-fact seam

**PROVEN**：`FlowStateArena::set` 的顺序是：

```text
caller fact
  -> compactFact(slot, fact) = candidate
  -> materializeFact(slot, candidate)
  -> canonical per-fact validation
  -> page.facts[offset] = candidate
  -> addState(..., derived validation, provenance)
```

校验证书的对象与实际发布 candidate 的 canonical 语义是同一个对象。`materializeFact(state, slot)` 读取 stored dynamic fact 后也委托同一个 `materializeFact(slot, dynamic)` 重载；full oracle 因此观察完全相同的表示。

## 12. Future-field safety

**PROVEN（architecture）**：constructor 不维护字段级白名单或 caller-object fingerprint。新增/改变 canonical fact 表示时，publication 仍先 compact、再从 candidate 完整物化、再调用统一 canonical validator；不会因为 compaction、canonicalization 或未来 caller-only 临时表示差异而给另一个对象签发证书。

**INFERENCE**：未来扩展 semantic predicate 时仍必须更新 canonical validator，这是普通语义维护义务；一旦更新，full oracle 与所有局部 publication 自动共享新规则，不需要逐 constructor 重写验证字段清单。

## 13. Global BindingId uniqueness/order proof

**PROVEN**：arena schema 在构造时排序并去重 BindingId，建立每个 BindingId 到唯一 `FlowSlot` 的映射。domain 仅是该 schema 的 active bit subset；materialization 严格按 slot 顺序迭代。因此：

- active state 不可能包含重复 BindingId；
- materialized order 严格递增；
- insert/update 只能写唯一 canonical slot；
- project 只能删除 active slots，不能打乱顺序。

这些 global 条件由结构证明，不需要每次 O(B²) 重扫。

## 14. Central publication architecture

**PROVEN**：所有新 `FlowStateId` 最终只能通过 private `addState` 发布。它同步 append State、validation 与 origin，应用 FORCE_UNKNOWN，并更新 counters。外部 API 无法直接给任意 State 标为 Valid。

## 15. Empty proof

**PROVEN**：有 frozen authority 的 production arena 的 empty domain 无 facts，逐 fact 与 order/uniqueness 条件真空成立，因此发布 `Valid/Empty`。无 authority 的 standalone empty arena 发布 `Unknown/StandaloneUnknown`。

## 16. Insert proof

**PROVEN**：前态必须为 `Valid`、authority 必须存在、目标 slot 原先 inactive；schema 证明唯一性/顺序，实际 candidate 的 canonical materialization 通过完整 fact validator 后才发布 `Valid/Insert`。否则发布 `Invalid` 或 `Unknown`。

## 17. Update proof

**PROVEN**：前态必须为 `Valid`；未变 slots 继承其证明，唯一 changed slot 对实际 candidate 重新完整验证。通过后发布 `Valid/Update`，失败发布 `Invalid/Update`；前态非 Valid 时不乐观恢复，发布 `Unknown`。

## 18. Project proof

**PROVEN**：project 只从 active set 删除 slots，保留相同 root/facts。`Valid` 输入的任何 order-preserving subset 仍满足全部逐 fact、唯一性与顺序条件，因此可发布 `Valid/Project`；非 Valid 输入只能发布 `Unknown/Project`。

## 19. Copy/snapshot proof

**PROVEN**：环境 copy/snapshot 复用相同 arena + immutable StateID，不创建 state，也不重签证书。content、validation 与 provenance 完全相同。

## 20. Move/intermediate-state proof

**PROVEN**：move/copy/ownership/capability 变换最终都通过 `set`。多步变换的每个 intermediate StateID 都独立对其实际 changed candidate 做局部验证；没有“只验证最终态、暂时发布未证明 Valid 中间态”的窗口。

## 21. Join existing lhs/rhs

**PROVEN**：same-arena join 先查询双方 well-formedness。相同 StateID 直接返回 lhs；若逐 slot join 最终与 rhs 相等则返回 rhs。两条路径都复用已验证的 immutable state，不创建或重签状态；provenance counters 记录 existing-lhs/rhs 选择。

## 22. Join derived proof

**PROVEN**：same-arena derived join 从已验证 lhs 开始，每个 changed slot 计算 core/absence/ownership/lifetime/capability join fact，再经 `set(..., JoinDerived)` 对实际 compacted candidate 完整验证。每个发布的 intermediate state 均独立有证据；任一局部结果 malformed 即产生 `Invalid`，后续 fail closed。

## 23. Branch/handler proof

**PROVEN**：branch、match/handler 的合流不拥有旁路 publication primitive；它们只组合 project、same-arena join、copy/return-existing，因此 proof 化约到 §§18、21、22。

## 24. Loop/fixed-point proof

**PROVEN**：loop probe、backedge、head join、stable pass 与 scope projection 沿用原 fixed-point 算法，仅通过 set/project/join 产生状态。certificate 不参与 lattice equality、iteration count 或 termination decision；它只加速 join 前的 well-formedness query。

## 25. Unknown fallback

**PROVEN / MEASURED**：`Unknown` 在 VALIDATED/VERIFY 中调用 canonical full recomputation，保持 fail-closed。最终定向 FORCE_UNKNOWN 测试全部通过，证明即使强制所有可证明状态降级为 Unknown，authoritative 结果仍不变。

## 26. Invalid certificate

**PROVEN / MEASURED**：对 bound production-style state 注入 `Initialized + IdentityState::none()` 的 supported mutation 后，实际 candidate 的 validator 精确发布 `Invalid`；well-formed query authoritative false。FORCE_UNKNOWN 下该 publication 降级为 Unknown，再 full recompute 得到 false。`Invalid` 从不被当作诊断本身，只保持原 false/nullopt 控制行为。

## 27. Public/standalone boundary

**PROVEN / MEASURED**：public `SourceFlowEnvironment(vector<fact>)` 与默认 standalone 构造没有 frozen authority，初始与后续 publication 始终 Unknown。standalone malformed state 因而走 full oracle 并返回 false；没有从 arbitrary public fact 取得 Valid 的路径。

## 28. Cross-arena boundary

**PROVEN / MEASURED**：cross-arena join 的输入检查设置 `allowCertificate=false`，双方都 full recompute；输出 candidate 即使写入 lhs arena，也通过 `setCrossArena(..., publicationMustBeUnknown=true)` 强制发布 `Unknown/CrossArenaUnknown`。raw StateID 或 arena-local certificate 从不跨 arena 消费。

## 29. Incompatible authority behavior

**PROVEN / MEASURED**：query authority 与 arena snapshot 指针不等时 certificate 被视为 Unknown 并 full recompute。最终测试用第二个独立 formed context 查询第一 arena：不能消费第一 certificate，但 builtin facts 在 canonical recomputation 下仍可正确返回 true。若 type semantics 不支持实际 fact，则同一路径返回 false。

## 30. REFERENCE

**PROVEN**：未设置或设置为未知值时默认为 REFERENCE。每次 query 运行 canonical full oracle；certificate 仍在 construction 时派生，以便同一 binary 的显式 VALIDATED/VERIFY A/B，但不控制 REFERENCE 返回值。

## 31. VALIDATED

**PROVEN**：authority compatible 时 Valid/Invalid 直接回答；Unknown full recompute。最终代表负载的 Valid hits / Unknown fallbacks：

| workload | Valid hits | Invalid hits | Unknown fallbacks | full recomputes |
|---|---:|---:|---:|---:|
| Full-KG 6x4 | 270 | 0 | 0 | 0 |
| fdtd | 2336 | 0 | 0 | 0 |
| branchloop800 | 3200 | 0 | 0 | 0 |
| heat | 16 | 0 | 0 | 0 |
| aggregate800 | 0 | 0 | 0 | 0 |

## 32. VERIFY

**MEASURED**：最终树上 Full-KG/fdtd/branchloop800 分别执行 270/2336/3200 次 certificate hit 与同数 canonical verify recomputation，三者 mismatch 均为 0。360-program corpus 有 1120 次 verify recomputation、0 mismatch。定向套件、61-target regression 与 standalone lit 均在 VERIFY 下通过。

## 33. FORCE_UNKNOWN

**PROVEN / MEASURED**：`DUALJ_FLOW_VALIDATION_FORCE_UNKNOWN=1` 在 `addState` 最终发布点把任何非 Unknown 结果降级为 Unknown。`VALIDATED + FORCE_UNKNOWN` 定向套件 2413 assertions 全部通过，覆盖 Valid 路径、malformed fallback、join/project/copy 与边界行为。

## 34. Diagnostics/short-circuit preservation

**PROVEN / MEASURED**：join 仍按 lhs 后 rhs 的 `||` 短路顺序检查；false 仍映射为 `nullopt`/`NoNormalFlow`，certificate 不产生用户 diagnostic。360 corpus 比较 return code、stdout 和移除 `DUALJ_PERF_DETAIL` 行后的完整 stderr，REFERENCE/VALIDATED/VERIFY byte-equivalent；所有 A/B workload 的 ordinary stdout/stderr signature 也等价。

## 35. Construction provenance counters

**MEASURED（VALIDATED detail 单跑）**：

| workload | states Valid / Invalid / Unknown | local validations | local validation ns | validated query ns |
|---|---:|---:|---:|---:|
| Full-KG 6x4 | 830 / 0 / 24 | 819 | 51,777 | 12,381 |
| fdtd | 4537 / 0 / 2 | 4534 | 230,052 | 110,228 |
| branchloop800 | 4803 / 0 / 1600 | 4802 | 328,486 | 172,456 |
| heat | 3473 / 0 / 2 | 3467 | 230,772 | 1,349 |
| aggregate800 | 1605 / 0 / 0 | 1603 | 88,203 | 0 |

Unknown publication 数不是 Unknown query 数：例如 branchloop 的 1600 个 standalone/public-boundary states 没有进入其 3200 个 production well-formed queries；全部 query 都命中 Valid。

## 36. Generated 360-program corpus

**MEASURED**：冻结 seed `760061`、9 families × 40 = 360 programs；280 valid、80 invalid，分布不变；failures 0。REFERENCE/VALIDATED/VERIFY 的 verdict、stdout 与 semantic stderr 全部等价；manifest SHA-256：

```text
ef7a4ec8a35b901b96afd67349e83ad8e55bc776d1e6a09bb83cf3ec4520c447
```

VALIDATED：1120 Valid hits、0 Unknown fallback；VERIFY：1120 recomputes、0 mismatch。

## 37. Full-KG 6x4 A/B

**MEASURED**：正确冻结 workload 是 `examples/fullkg_probe_6x4.duj`，不是 `schwarzschild_full_kg_smoke_10x6.duj`。Release same-binary，1 warmup，7 次交错：

| mode | median ms | mean ms | min–max ms |
|---|---:|---:|---:|
| REFERENCE | 295.247 | 302.332 | 283.511–327.910 |
| VALIDATED | 294.736 | 297.764 | 274.930–320.478 |

absolute delta = −0.511 ms；percent = −0.173%。**MEASURED**：本批 wall 为 noise-level neutral；detail 内 canonical full validation 为 11.976 ms，而 Validated query 为 0.012 ms，但其它阶段/系统噪声遮蔽了 wall saving。错误 10x6 的 2213.681/2243.994 ms 不在本报告中充当 Full-KG。

## 38. fdtd A/B

**MEASURED**：1 warmup，3 次交错：

| mode | median ms | mean ms | min–max ms |
|---|---:|---:|---:|
| REFERENCE | 2758.694 | 2755.273 | 2730.504–2776.621 |
| VALIDATED | 437.610 | 436.497 | 433.498–438.383 |

absolute delta = −2321.084 ms；percent = −84.137%。detail：REFERENCE full validation 2.241 s；VALIDATED 2336 Valid hits、0 fallback，query 0.110 ms。

## 39. branchloop scaling/A-B

**MEASURED**：branchloop800 使用 F7-6R0 冻结 source（SHA-256 `0ff6ee798597cd41fc9ccc2e9fdf33e63dc8ab22ca73b2a89e55ca611347ac28`），1 warmup，3 次交错：

| mode | median ms | mean ms | min–max ms |
|---|---:|---:|---:|
| REFERENCE | 1988.342 | 1993.010 | 1962.568–2028.119 |
| VALIDATED | 716.947 | 718.647 | 713.800–725.194 |

absolute delta = −1271.395 ms；percent = −63.942%。detail：REFERENCE full validation 1.260 s；VALIDATED 3200 Valid hits、0 fallback，query 0.172 ms。

**MEASURED（冻结 R1，不在 R2 重跑）**：n=100..800 的 authoritative QV slope 为 2.535，construction validation-event model slope 为 1.0。R2 只刷新 n=800 A/B，没有生成新的 scaling fit。

## 40. gray_scott

**MEASURED（轻量控制）**：1 warmup、3 次交错，202.476 ms → 191.494 ms，delta −10.981 ms（−5.424%）；mean 200.711 → 193.158 ms。24 Valid hits、0 fallback。样本少，作为方向性控制，不声称稳定的 whole-wall 百分比。

## 41. heat control

**MEASURED**：1 warmup、3 次交错，46.653 ms → 43.174 ms，delta −3.479 ms（−7.458%）；ranges 明显重叠，按 noise-level control 解释。16 Valid hits、0 fallback；REFERENCE full validation 0.511 ms，证明 QV-006 不是 heat 的主要成本。

## 42. aggregate control

**MEASURED**：`cell_calls_800.duj`（SHA-256 `6df5503985bd2318ee726bef1181881eafb4564a661d1242cd7d032c3e03e646`），1 warmup、3 次交错，945.233 ms → 933.206 ms，delta −12.026 ms（−1.272%）；ranges 高度重叠。该 workload 的 QV-006 queries 为 0，变化只能是噪声/正交成本，不能归因于 certificate。

## 43. kg26x8 status

**MEASURED（practical n=1 only）**：未 warmup、未重复：REFERENCE 52.43 s，VALIDATED 49.09 s，均 check OK；max RSS 276240/276312 KiB。该负载受长运行与系统负载影响，本 Gate 不由 n=1 推导稳定 R2 百分比。R1 的 QV evidence 保持冻结背景。

## 44. Memory/layout

**PROVEN / MEASURED**：`State=8 bytes`；certificate 是 2 logical bytes/state 的两个 dense side vectors。final counters：

| workload | logical bytes | capacity bytes | embedded state bytes |
|---|---:|---:|---:|
| Full-KG 6x4 | 1708 | 2322 | 8 |
| fdtd | 9078 | 16396 | 8 |
| branchloop800 | 12806 | 19584 | 8 |
| heat | 6950 | 8200 | 8 |
| aggregate800 | 3210 | 4100 | 8 |

`logical bytes` 与 `capacity bytes` 是 side-vector accounting，不是 RSS。单次 `/usr/bin/time`：fdtd RSS 65136 → 65124 KiB；branchloop800 55180 → 54140 KiB；kg26x8 276240 → 276312 KiB。差值很小且含运行噪声，不作为内存收益声明。

## 45. Regression

**MEASURED**：从 final build target help 枚举 61 个唯一 `check-dualj-*` phony targets，在 `DUALJ_FLOW_VALIDATION=verify` 下同一命令执行，exit 0：61/61 PASS。预期负向 MLIR diagnostics 不构成目标失败。

## 46. Standalone lit

**MEASURED**：沙箱内首次在 Python multiprocessing forkserver 建立本地 endpoint 时得到 `PermissionError: [Errno 1] Operation not permitted`，测试尚未运行；这明确是环境失败，不是 compiler failure。在获准环境中重跑同一 VERIFY 命令：

```text
Total Discovered Tests: 60
Passed: 56
Unsupported: 4
Failed: 0
```

## 47. Output stability

**MEASURED**：360 corpus 的三模式输出/诊断 byte-equivalent；所有 interleaved A/B workload 的 return code、stdout SHA-256、stderr SHA-256 等价；61 targets 与 lit 无新增失败。certificate mode 不改变用户可见输出。

## 48. Remaining risks

**INFERENCE**：剩余风险不是已知 correctness mismatch，而是新架构的 freeze 风险：

- 今后修改 canonical predicate 时必须保持统一 helper 完整；
- 今后若新增 publication primitive，必须经过 `addState` 且明确证明 Valid 或降级 Unknown；
- 更广平台/编译器/长期 soak 尚未形成一个独立 default-on freeze Gate；
- Full-KG whole-wall 收益本批被噪声遮蔽，虽然 fdtd/branchloop economics 很强；
- RSS 与 kg26x8 n=1 证据不适合做精细百分比结论。

## 49. Default-on decision

**PROVEN / MEASURED / INFERENCE**：

- implementation correctness：PASS；
- economic success：PASS，fdtd −84.1%、branchloop800 −63.9%；
- default-on readiness：KEEP OPT-IN。

理由是 certificate 架构刚完成 construction proof 与 final seam hardening；再经过一个专门 freeze/default-enable Gate 比在 R2 内静默翻转默认值更稳健。

## 50. Exactly one next Gate

```text
F7-6R3: freeze and default-enable validated flow-state certificates
```

**PROVEN scope decision**：这是唯一下一 Gate。它只做冻结、跨配置资格验证与默认开关决策；不启动 QV-011。

## 51. Explicit non-actions

**PROVEN**：本 Gate 未重启 F7-6R2 架构设计，未重做 R1 research，未启动 QV-011，未重开 F7-4/F7-5R2，未做 runtime/HPC 工作，未默认启用 validated mode，未反复运行 kg26x8，未 push，未修改 protected WIP。

## 52. Final status

**PROVEN / MEASURED**：

1. 每个最终 production Valid certificate 都可追溯到对实际 canonical stored fact 的完整 construction proof。
2. 没有未证明 state 获得 Valid。
3. 没有 certificate 跨不兼容 arena/type authority 被消费。
4. VERIFY mismatch 总数为 0。
5. Full-KG/fdtd/branchloop800 的 Valid-hit / Unknown-fallback 分别为 270/0、2336/0、3200/0。
6. R2 correctness：PASS。
7. R2 economics：PASS。
8. default：KEEP OPT-IN。
9. exactly one next Gate：F7-6R3 freeze/default-enable。

最终 commit subject 为 `F7-6R2: derive flow-state validation at construction`；其 hash 在提交完成后的 Gate final report 中记录。pushed = NO。
