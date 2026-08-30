# DualJ F7-7R2：same-StateID scope projection identity fast path

状态词：`PROVEN` 表示由最终源码和不变量逐路径证明；`MEASURED` 表示由已冻结或本轮最终树测量得到；`INFERENCE` 表示从证明和测量推出；`HYPOTHESIS` 表示后续 Gate 候选；`UNKNOWN` 表示当前证据不足。

## 1. Executive decision

**PROVEN + MEASURED — PASS + DEFAULT-ON GO。** 生产 fast path 只接受同一 arena 中完全相同的 immutable `StateID`，命中后直接返回 `source`；所有其他输入仍执行 R2 前完整的 `FunctionAnalyzer::project`。最终树 targeted mode matrix、unset 61-target regression、unset standalone lit、instrumentation-overhead 和 protected-WIP 检查均通过。F7-7 / NEW-001 campaign 完成。

## 2. Git truth

**MEASURED**：起始 branch 是 `feat/dualj-0.0.3`；committed start `HEAD` 是 `b104fb9e440f6ed661c4365a2c2cf79ab8b90f62`，subject 为 `F7-7R1: study repeated scope projection`，`HEAD^` 是 `5c377c4691a15b99b42c93bc3d6913f9fb39428b`。finalization 开始时 staged set 为空。R2 要求单一提交 `F7-7R2: fast-path identical scope projection`，其 parent 必须仍是上述 R1 commit；最终 commit hash 由 post-commit truth 记录，不在提交自身中预言。

## 3. Frozen R1 basis

**PROVEN（frozen input）**：R1 已证明重复 scope projection 的主成本来自同一 immutable state 上的全 schema/materialization、wanted/dropped walk 与 publication，而不是 lookup 复杂度。R1 选择的唯一 R2 架构是 arena-local same-StateID identity no-op；本轮没有重跑 R1 research，也没有改变该选择。

## 4. Safety/WIP

**MEASURED**：rescue 位于 `/home/mingqi-zhang/dev/tmp/dualj-f7-7r2-20260829T150025Z/`。其中的 NUL-safe SHA-256 baseline 含 96 个 protected paths；finalization 文档编辑前复核为 `paths=96, missing=0, mismatch=0`，archive checksum 为 OK。它们不属于 R2 stage set。

## 5. Exact implementation

**PROVEN**：完整生产 eligibility law 只有：

```cpp
source.sharesArenaWith(domain) &&
source.stateId() == domain.stateId()
```

FAST 命中立即 `return source`。检查发生在 source copy、`domain.bindings()`、`source.bindings()`、TypeSemantics/cleanup query、repair、dropped scan、cleanup 和 state publication 之前。没有 cache、map、prefix assumption、lexical delta、新 state、新 certificate 或 persistent memory。

## 6. Arena firewall

**PROVEN**：`FlowStateId` 只在 arena 内有意义，故 `sharesArenaWith` 是 `&&` 左操作数，先于 raw `StateID` 比较。任何跨 arena 的数值碰撞都不能命中。

## 7. Same-StateID semantic proof

**PROVEN**：同一 arena 的 immutable `StateID` 唯一确定 schema 中 active set 和全部 flow facts。若 source 与 domain 是同一 state，则 wanted set 已完整存在且类型相同，drop set 为空，repair set 为空；authoritative projection 的语义结果就是 source。

## 8. State-identity preservation

**PROVEN**：命中返回原 handle，而不是重建语义相等的新 state，因此原 arena、原 raw `StateID`、facts 和 provenance 全部精确保留。永久测试同时冻结 no-op `set` 和 projection eligibility 不改变 state identity。

## 9. Cleanup proof

**PROVEN**：同 state 意味着 active(source) 与 active(domain) 完全相同，所以 `source - domain` 为空；没有 dropped binding，因而不存在 cleanup classification 或 cleanup emission。VERIFY 对 eligible case 要求 authoritative cleanup delta 精确为零，否则 forensic abort。

## 10. Diagnostic proof

**PROVEN + MEASURED**：同 state 不可能出现 domain-visible/source-missing 或同 BindingId 不同 type，因此 identity hit 不会诊断。same-arena type-mismatch 和 missing-active-state 测试均冻结为不同 `StateID`、eligibility=false；五模式 source-control-flow matrix 重跑全部 source-level diagnostic assertions。冻结 264-program corpus 又比较了三模式完整 semantic stderr，因此诊断 kind、span、顺序和 exit behavior 保持一致。

## 11. Certificate compatibility

**PROVEN**：fast path 不创建或推导 validation certificate；返回 source 同时保留 source 的 exact `StateID` 和已有 certificate。测试记录 no-op 前后的 certificate `stateId` 与 validation 值完全相同。

## 12. Fixed-point proof

**PROVEN + MEASURED**：probe/stable/ordinary 中 eligibility law 相同。命中返回 authoritative projection 已会返回的同一 immutable state，并且不产生 cleanup/diagnostic side effect，因此 fixed-point equality、iteration count 和 abrupt-flow routing不变。targeted suite 的 generated loop cases、fixed-point certificates 和所有 modes 均通过。

## 13. Fallback architecture

**PROVEN**：不满足 eligibility 时，FAST 不执行第二套算法；它直接进入 R2 前 authoritative full `FunctionAnalyzer::project`，包括 materialization、repair、drop scan、TypeSemantics cleanup classification 和 publication。没有 widened condition 或部分 fast repair。

## 14. REFERENCE mode

**PROVEN + MEASURED**：`DUALJ_PROJECT_MODE=reference` 独立执行 authoritative full projection，完全绕过 identity early return。unknown value 也 fail-safe 到 REFERENCE。targeted matrix 中 explicit reference 与 unknown→reference 均 PASS。

## 15. FAST mode

**PROVEN + MEASURED**：`DUALJ_PROJECT_MODE=fast` 使用 exact identity predicate；eligible 返回 source，noneligible 使用 authoritative fallback。targeted matrix 中 explicit FAST PASS。

## 16. VERIFY mode

**PROVEN + MEASURED**：eligible identity case 同时执行 authoritative full projection，比较 arena/state identity、完整 bindings 以及 cleanup/diagnostic delta；匹配后仍返回 source。noneligible case 只执行 authoritative fallback，因为此时 FAST 本身按定义就是该 fallback。

## 17. VERIFY isolation

**PROVEN**：VERIFY 的 authoritative recomputation 只由 mode 选择触发，不污染 FAST eligibility，不产生 persistent state，也不替换 reference implementation。FAST 和 unset production path 不承担 VERIFY recomputation。

## 18. Forensic mismatch behavior

**PROVEN**：eligible comparison 若不匹配，程序输出 `DUALJ_PROJECT_VERIFY_MISMATCH`，包含 function、call site、phase、edge、arena identities、source/domain/fast/reference state IDs、function/exit spans、cleanup 和 diagnostic counts，然后 abort。mismatch 不会静默降级。

## 19. Cross-arena collision test

**MEASURED**：永久 environment-law case 构造两个 arena 中 raw `StateID` 相等但 bindings 不同的状态；`sharesArenaWith=false` 且 identity eligibility=false。没有 cross-arena equal raw `StateID` hit。

## 20. Same-domain/different-state test

**MEASURED**：测试在同一 arena/domain 中改变一项 fact，确认 domain identity 相同但 `StateID` 不同，eligibility=false。任何 different `StateID` 均不能命中。

## 21. Semantic-equal/different-state test

**MEASURED**：测试先改变 fact 再恢复，使 bindings 语义相等但 immutable history 得到不同 `StateID`；即使 domain 相同、bindings 相等，eligibility 仍为 false。fast path 不做结构等价扩张。

## 22. Real-drop fallback

**MEASURED**：`projectionModeLawsHold` 的 `dropping_projection` 产生真实 branch-local drop；FAST 计为 1 个 fallback，而不是 identity hit，最终 normal environment 已删除 local。

## 23. Cleanup-bearing fallback

**MEASURED**：同一 `dropping_projection` 对 branch-local `String` 精确产生 1 个 `DischargeCurrent / ScopeExit` cleanup。explicit REFERENCE、FAST、VERIFY 和 unset mode matrix 全部通过，证明 cleanup-bearing case 保持 authoritative 行为。

## 24. Repair-diagnostic fallback

**PROVEN + MEASURED**：missing-visible 与 same-arena type-mismatch 几何都要求不同 state，故 eligibility=false。authoritative code仍按 domain BindingId 顺序分别发出 `MissingVisibleBinding` 或 `EnvironmentTypeMismatch` 并以 domain fact repair。permanent helper cases冻结 predicate，source-level diagnostic assertions和 264-program semantic-stderr equivalence 冻结可观察行为。

## 25. Abrupt-flow coverage

**MEASURED**：既有 suite 覆盖 continue backedge、break exit、return、discard、nested loop、cleanup-bearing loop 和 handler/branch paths；五种 project modes 以及 F7-6 validation modes均运行相同测试集合并 PASS。

## 26. Probe/stable coverage

**PROVEN + MEASURED**：project call instrumentation区分 ordinary/probe/stable；fast predicate在 phase 分派后不变，VERIFY 保留完整 oracle。mandatory VERIFY evidence包含 loop probe/stable executions，最终 fixed-point tests PASS。

## 27. Generated 264-program corpus

**MEASURED（frozen）**：seed `770071`，264 programs，228 valid / 36 invalid。REFERENCE、FAST、VERIFY 三模式的 exit、stdout 和 semantic stderr 全部精确等价。654 projection queries 中 FAST 为 216 hits / 438 authoritative fallbacks；VERIFY mismatch 0。生产 fast/fallback source 在 corpus 后未改变，因此没有重跑。

## 28. Full-KG A/B

**MEASURED（frozen）**：REFERENCE `318.531 ms`，FAST `310.918 ms`，delta `-7.613 ms / -2.39%`，speedup `1.024x`。148/148 identity hits，fallback 0，VERIFY 148，mismatch 0。

## 29. fdtd A/B

**MEASURED（frozen）**：REFERENCE `526.528 ms`，FAST `138.367 ms`，speedup `3.805x`。最终 binary overhead run再次观测 1178/1178 hits、fallback 0、mismatch 0；没有把该小样本诊断 run替代冻结 A/B。

## 30. Branch ladder A/B

**MEASURED（frozen）**：branch800 REFERENCE `905.236 ms`，FAST `296.390 ms`，delta `-608.846 ms / -67.26%`，speedup `3.054x`。3200/3200 hits，fallback 0，VERIFY mismatch 0。

## 31. Branch scaling result

**MEASURED（frozen）**：reference project slope `1.88686`；identity fast-work slope `0.90850`，`R²=0.99413`；FAST whole-compiler wall slope `1.27632`。projection 已不再保持原近二次主导形态。

## 32. Scientific matrix

**MEASURED（frozen）**：fdtd `3.805x`、spinor `1.393x`、optical-lattice GPE `1.828x`、Schwarzschild spinor `1.229x`、Schwarzschild lapse `1.182x`；五个 heavy scientific targets 均 100% identity hit。

## 33. Heat control

**MEASURED（frozen）**：两个 heat workload 各 10 fast hits / 4 genuine-drop authoritative fallbacks，whole wall 约中性、无 material regression。它们同时证明 default FAST 不会吞掉真实 drop。

## 34. Fallback/adversarial economics

**MEASURED + INFERENCE**：heat 的 4/14 genuine-drop 和 corpus 的 438/654 noneligible queries 均走原 oracle，说明 mixed geometry 不依赖“prefix”或高 hit-rate 假设。fallback 成本没有优化，也没有额外 persistent lookup；经济收益只来自 exact identity workloads。

## 35. Fast-hit/fallback counters

**PROVEN + MEASURED**：detail-only counters区分 queries、fast hits、fast fallbacks、reference executions、VERIFY executions/mismatches、fast ns 和 fallback ns。final overhead runs观测 Full-KG `148/148/0`、fdtd `1178/1178/0`、branch800 `3200/3200/0`、heat zero `14/10/4`（queries/hits/fallbacks），mismatch 均为 0。

## 36. Memory

**PROVEN**：production fast path 只比较已有 arena pointer 与整数 ID 并返回已有 handle；persistent memory cost 为 0。没有 cache、map、memo、certificate、state 或 retained history。

## 37. Instrumentation overhead

**MEASURED（final binary, FAST, interleaved detail-off/on）**：1 warmup；fdtd 与 branch800 各 7 pairs，median overhead 分别 `+4.142%`、`+1.937%`。Full-KG 与 heat zero 的首批 7 pairs 分别为 `+13.595%`、`+14.370%`，按规则只增加一次 pair count；15-pair复核分别为 `-0.197%`、`+1.781%`。四项最终判定均 `<=5%`，短样本高值归类为调度噪声；trace-off A/B仍是主要 production wall evidence，detail nanosecond attribution 可用。

## 38. Full regression

**MEASURED（post-default-on exact final production tree）**：从 build system 自动枚举 61 个 `check-dualj-*` targets，在 `DUALJ_PROJECT_MODE` unset 下逐一执行，`61/61 PASS`。这不是先前 explicit FAST run 的替代描述。

## 39. Standalone lit

**MEASURED（post-default-on）**：unset mode 的首次 sandbox run 在 0 tests executed 前因 Python multiprocessing/forkserver `Operation not permitted` 失败，分类为 environment failure；同一命令在 permitted environment 重跑：60 discovered，56 passed，4 unsupported，0 failed。

## 40. Output equivalence

**MEASURED**：冻结 A/B/corpus 与 final overhead qualification均保持 exit、stdout 和 semantic stderr equivalence；264-program corpus尤其覆盖 228 valid 与 36 invalid。没有 output mismatch 或 VERIFY marker。

## 41. Flow-artifact equivalence

**PROVEN + MEASURED**：eligible VERIFY比较同 arena、exact `StateID`、完整 bindings、零 cleanup delta和零 diagnostic delta；匹配后返回 source，故 certificate/provenance identity也保留。mandatory + corpus 共 `7212` 次 VERIFY-mode projection executions，其中 `6766` 次是 eligible identity fast-vs-authoritative comparisons，`446` 次是 authoritative fallback-only cases，mismatch `0`。不能把全部 7212 称为 comparisons；对 noneligible case，FAST 按定义就是 authoritative fallback。

## 42. Remaining risks

**PROVEN**：raw `StateID` 仍是 arena-local，未来修改绝不能移除或后置 arena firewall。**INFERENCE**：fallback 仍保留原全 projection 成本，mixed/drop-heavy workload不会获得同等收益。**MEASURED**：短 pair 的 detail overhead 对轻 workload有明显调度噪声，但增加一次样本后均低于阈值。**UNKNOWN**：post-project-fast-path 的全前端新主导候选尚未重测，本 Gate 不猜测或实现它。

## 43. Default-on decision

**PROVEN + MEASURED — GO**：unset→FAST；`reference`→REFERENCE；`fast`→FAST；`verify`→VERIFY；unrecognized→REFERENCE。final source audit、targeted matrix、unset 61/61、unset lit、overhead 与 protected WIP 均通过，因此不需要退回 opt-in，也不需要 F7-7R3。

## 44. Exactly one next Gate

**HYPOTHESIS / NOT STARTED**：唯一下一 Gate 是 `F7-8R0 — post-project-fast-path frontend reprofile and next-candidate selection`。performance map 已改变，不自动选择 QV-011；本 session 不启动 F7-8R0。

## 45. Explicit non-actions

**PROVEN**：本 Gate 没有重跑 R1、264-program corpus 或大型 Full-KG/fdtd/branch/scientific/heat A/B；没有 lexical delta、QV-011、prefix optimization、memoization、cache、certificate redesign、artifact-promotion change、FlowStateArena redesign、runtime/HPC；没有 push。

## 46. Final status

**PASS + DEFAULT-ON GO。** Exact law：same arena AND same immutable `StateID` means nothing changed, dropped, repaired, cleaned, diagnosed or published；therefore return source。Everything else still executes the old oracle。F7-7 / NEW-001 campaign = COMPLETE。
