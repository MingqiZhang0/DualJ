# DualJ F7-6R3 — QV-006 Validated Flow-State Certificate Default-Enable Freeze

证据标签：**PROVEN**（源码、Git 或精确结构事实）/ **MEASURED**（本 Gate
最终树测量）/ **INFERENCE**（由已测事实推导）/ **HYPOTHESIS**（待验证解释）/
**UNKNOWN**（未取得资格证据）。

## 1. Executive decision

**GO — DEFAULT-ON GO。**

`DUALJ_FLOW_VALIDATION` 未设置时现在选择 `Validated`：兼容 frozen authority
时消费 arena-local certificate；`Unknown` 或不兼容时 authoritative full
recompute；`Invalid` 等价 canonical false。`REFERENCE` 永久保留，`VERIFY`
仍以 fast result 对独立 full oracle 做逐次比较。

**MEASURED**：540 个互不重复程序在 Release 完成 VERIFY 资格，10,466 次
canonical VERIFY recomputation、0 mismatch；两个 Debug 配置各加 36 程序/
112 次 comparison、0 mismatch。Release env-unset 与 VERIFY 回归均 61/61，
standalone lit 两模式均 56/4/0。fdtd 与 branchloop800 分别保持 -83.883% 与
-63.204% wall；Full-KG 没有回归。

## 2. Git truth

**PROVEN**：

```text
repository: /home/mingqi-zhang/dev/projects/DualJ
branch:     feat/dualj-0.0.3
start HEAD: 7c67ee9222ad0091557fa33a533e8057e17937af
            F7-6R2: derive flow-state validation at construction
rescue:     /home/mingqi-zhang/dev/tmp/dualj-f7-6r3-20260828-211723/
```

起点 tracked/cached diff 为空。R3 最终只改变 default selection、freeze tests、
qualification tools 与本文档；没有改 certificate architecture。

## 3. Frozen R2 basis

**PROVEN（frozen）**：R2 的结论是 `PASS + KEEP OPT-IN`。Environment content
仍是语义真值；certificate 只是 derived evidence；tri-state 是 `Unknown / Valid /
Invalid`；full WellFormed recomputation 是 canonical oracle；authority 必须是同一
immutable snapshot；cross-arena/public/standalone fail closed；实际 stored
canonical fact 而非 caller fact 被 local validator 验证。R3 未重开这些法则。

R2 冻结证据为：360 程序（280/80）三模式等价、1120 VERIFY comparisons、0
mismatch；61/61 VERIFY regression；standalone lit 56/4/0；正确 Full-KG、fdtd、
branchloop800 经济性已建立。

## 4. Safety/WIP

**PROVEN**：Gate 开始即建立 rescue，含 HEAD/parent/branch/status、tracked/cached
diff、stat/numstat/log/worktree、NUL-safe untracked 清单、逐路径 SHA-256 与 tar
归档。protected baseline 为 96 个 untracked paths；最终以 rescue 清单逐项复核
**96/96 SHA-256 unchanged**。它们不属于 R3，未被编辑、删除、移动、stage 或
commit。

## 5. Freeze invariant audit

**PROVEN（最终源码逐条审计）**：

| invariant | evidence | result |
|---|---|---|
| A. 无 complete proof 不发 `Valid` | `addState` 只有 empty、`set`、`project` 三个 publication 入口；join 复用或经 `set` | PASS |
| B. `Unknown` 不当 `Valid` | query switch 的 `Unknown` 必走 `fullRecompute(false)` | PASS |
| C. authority 不兼容不消费 | shared snapshot pointer equality；否则 certificate 强制视为 `Unknown` | PASS |
| D. 无 raw StateID 跨 arena 假设 | `sharesArenaWith` 先比较 arena pointer；research pair key 含 rhs arena | PASS |
| E. full oracle 独立可调用 | `recomputeSourceFlowEnvironmentWellFormed` 保留并 materialize 全环境 | PASS |
| F. `REFERENCE` 绕过 certificate | mode/`!allowCertificate` 分支直接 full recompute | PASS |
| G. `VERIFY` 独立 full recompute | fast answer 后再次 `fullRecompute(true)` 并 exact compare | PASS |
| H. `FORCE_UNKNOWN` complete fallback | `addState` 全部非 Unknown 降级；targeted suite 2433 assertions PASS | PASS |
| I. public/standalone 不可制造 `Valid` | 无 authority 的 arena empty/set 均 Unknown | PASS |
| J. cross-arena publication Unknown | `setCrossArena(..., publicationMustBeUnknown=true)` | PASS |
| K. stored-fact seam | `compactFact` → `materializeFact(slot,candidate)` → canonical validator → publish same `candidate` | PASS |

没有冻结 invariant 失败，不触发 default-on stop 条件。

## 6. Heat counter discrepancy resolution

**PROVEN/MEASURED**：矛盾来自 **stale executable selection + missing-counter
coercion**，不是 heat 语义或 counter reset。

- `$PATH` 的 `dualj` 解析为 `/home/mingqi-zhang/.local/bin/dualj`，时间戳
  `2026-08-25 01:00:37 +0800`，早于 R2；对指定 zero-step heat 成功返回，但连
  一条 `DUALJ_PERF_DETAIL`/`qv006_*` 记录都不含。把缺失 key 以 `.get(key, 0)`
  展示就得到报告中的 0/0/0。
- 明确使用最终树 `build-release-f73i1/bin/dualj` 后，同一源、同一 `check`、
  `DUALJ_FLOW_VALIDATION=verify` 得到 `qv006_queries=16`、Valid hits=16、VERIFY
  recomputes=16、mismatches=0。
- 三个现存 heat 源都为 16；artifact promotion 显式 `promotion` 为 16，显式
  `reference`/`verify` 因 production pass 也执行而为 32。不存在成功分析却为 0
  的最终树路径。

因此 R2 的 16 是正确 final-tree measurement；0 是旧 installed binary 未提供
counter 字段后被采样器默认化的 artifact。

## 7. Stable execution modes

**PROVEN**：稳定内部 escape hatch 保持 `DUALJ_FLOW_VALIDATION`：

```text
unset                    -> Validated
reference / REFERENCE    -> Reference
validated / VALIDATED    -> Validated
verify / VERIFY          -> Verify
unrecognized value       -> Reference (fail-safe)
```

显式 `validated` 为向后兼容研究/诊断入口，没有删除。

## 8. Default-mode semantics

**PROVEN**：unset 只改变 compiler implementation strategy，不改变 `.duj`
semantics。源程序无法观察 mode；legality、diagnostic、stdout、stderr 与 exit 均
由同一 canonical semantics 决定。

DEFAULT 路径是：compatible certificate answer，或 authoritative fallback。
Certificate 永远不是 semantic truth。

## 9. Reference escape hatch

**PROVEN/MEASURED**：`DUALJ_FLOW_VALIDATION=reference` 永久可强制。Freeze test
在一个已知 compatible `Valid` state 上证明 certificate hit 不增加、
`qv006_full_recomputes` 精确增加 1；整套 reference process 中
`qv006_full_recomputes == qv006_queries`，fast hit 与 unknown-fallback 均为 0。

## 10. VERIFY independence

**PROVEN/MEASURED**：已知 compatible `Valid` query 在 VERIFY 中同时使 Valid
hit 与 `qv006_verify_recomputes` 各增加 1，而普通 full-recompute counter 不增加；
比较的是 materialized canonical oracle，不是 certificate alias。任何不等会输出
function/arena/state/B/provenance/site/fast/reference 后 abort。

## 11. FORCE_UNKNOWN

**PROVEN/MEASURED**：`DUALJ_FLOW_VALIDATION_FORCE_UNKNOWN=1` 在 central
`addState` 将所有可派生 `Valid`/`Invalid` 降为 `Unknown`。完整 targeted suite
在 `Validated + FORCE_UNKNOWN` 下 2433 assertions PASS；fast Valid/Invalid hits
均为 0，所有 query authoritative recompute，语义结果不变。

## 12. Frozen authority

**PROVEN**：`SourceProgramTypeContext::formNominalTypes` 完成后构造 immutable
`SourceFlowValidationAuthority`，复制 finalized nominal `TypeSemantics` 与 universe
identity。`FlowStateArena` 以 `shared_ptr<const ...>` 拥有该 snapshot；certificate
消费要求 snapshot pointer 完全相同。

## 13. Authority lifetime

**PROVEN/MEASURED**：新增 cleanup-bearing `Holder { String label }` 测试。局部
`SourceProgramTypeContext` 形成并分析后离开作用域；escaped
`SourceControlFlowFunctionResult` 仍能 materialize byte-equivalent bindings，debug
info 仍显示 frozen authority 与正确 `Valid`（FORCE_UNKNOWN 时正确为 Unknown）。
没有 dangling mutable-context dependency。

## 14. Nominal TypeSemantics qualification

**PROVEN/MEASURED**：同一测试确认 `Holder` 派生
`AssignmentMode::Move + requiresCleanup=true`，其 parameter flow ownership 是
context-derived。随后以同一源码新建 context；new nominal instance 与旧 instance
不同，旧 arena certificate 不被消费，full oracle 对 foreign nominal identity
返回 false。两个 Debug 配置亦通过此测试。

## 15. Public/standalone

**PROVEN/MEASURED**：public vector constructor 无 frozen authority，empty 与后续
publication 都是 `StandaloneUnknown`/Unknown。Standalone malformed state 先
Unknown，再 authoritative false；从未获得 production `Valid`。

## 16. Cross-arena

**PROVEN/MEASURED**：不同 arena 即使 raw `FlowStateId` 相同也不相容；join 的两侧
先在 `allowCertificate=false` 下 full recompute，derived cross-arena publication
通过 `setCrossArena` 强制 Unknown。测试确认无 certificate crossing 与无语义漂移。

## 17. Incompatible authority

**PROVEN/MEASURED**：certificate query 先构造 requested frozen authority，再以
shared pointer identity 比较 arena authority；不等即 Unknown。Builtin-only 跨
context 测试 authoritative true，foreign nominal 测试 authoritative false；二者
均证明不能消费旧 certificate。

## 18. Invalid certificate

**PROVEN/MEASURED**：supported bound mutation 把 initialized fact 的 identity
变为 `None`。实际 compact/materialized candidate 被证明 `Invalid`；Validated
直接得到 canonical false，VERIFY 再 full recompute 并一致。REFERENCE 与
FORCE_UNKNOWN 则 full recompute false。join 的 lhs-first short circuit、`nullopt`、
`NoNormalFlow` 与后续 diagnostics/fixed-point 路径未修改。

## 19. Unknown fallback

**PROVEN/MEASURED**：standalone、cross-arena、incompatible authority 与
FORCE_UNKNOWN 都到 authoritative full recompute；uncertainty 没有映射成 true 或
false。Mode counter freeze test 对已知 Unknown 精确观察 fallback/full counter。

## 20. Canonical stored-fact seam

**PROVEN**：`FlowStateArena::set` 的顺序保持：

```text
caller SourceBindingFlowFact
  -> compactFact(slot, fact) as candidate
  -> materializeFact(slot, candidate)
  -> isSourceBindingFlowFactWellFormedCanonical(actual candidate)
  -> publish that same candidate
```

Full oracle 的 `environment.bindings()` 通过同一 `materializeFact(State,slot)` 路径
观察存储内容。没有 constructor 在验证另一个对象后发布 `Valid`。

## 21. Future-field safety

**PROVEN/INFERENCE**：compact round-trip tests 覆盖 dynamic identity、lifetime
root、witnesses、ownership、capability validity、exact-class domain 与 static
override。未来新增字段若未进入 compact/materialize/canonical validator，对齐测试
与 VERIFY 会 fail；任何未完整证明的新 publication path 必须先发布 Unknown。

## 22. Configuration matrix

**MEASURED**：

| build | configuration | targeted modes | result | extra corpus |
|---|---|---|---|---|
| `build-release-f73i1` | Release, `-O3 -DNDEBUG` | default, reference, unrecognized→reference, validated, verify, force-unknown | PASS | 540 distinct |
| `build-gate-g-off` | Debug, assertions on, exact backend OFF | same freeze matrix | PASS | 36 programs, 28/8, 112 comparisons |
| `build-gate-g-on` | Debug, assertions on, FLINT backend ON | same freeze matrix | PASS | 36 programs, 28/8, 112 comparisons |

**UNKNOWN**：仓库和现有 build cache 均无 ASan/UBSan 配置或 sanitizer option；未为
R3 构造新 exotic toolchain，因此 sanitizer qualification 不作 PASS 声明。

## 23. Expanded corpus

**MEASURED**：Release 共有 **540 个 SHA-256 不重复程序**：

- frozen R2 deterministic corpus：360，seed 760061，280 valid / 80 invalid；
- readily available repository corpus：180（仅排除一次极重 kg26x8），121 exit-0 /
  55 exit-4 / 4 exit-9；
- 两组交叉 SHA-256 重复为 0，总计 401 valid / 139 invalid。

Repo corpus 对 reference/default/verify 比较 exit/stdout/semantic stderr；R2 corpus
对 reference/validated/verify 比较同样三元组。所有 comparison exact-equivalent。

## 24. Flow-stress corpus

**MEASURED**：R2 每族 40 例覆盖 `nested_if`、`sequential_if`、`nested_loop`、
`while`、`early_return`、`branch_local`、`possible_uninitialized`、`possible_moved`、
`multi_binding`。Targeted suite 另含 256 generated branches、160 generated loops、
180 fixed-point certificates、729 join-law certificates，以及 Copy/Move、nominal
cleanup、project、join existing lhs/rhs、derived join、handler、continue/backedge。

## 25. VERIFY mismatch result

**MEASURED**：Release generated 1120 + repository 9346 = **10,466** independent
canonical comparisons，mismatch=0。两个 Debug subset 各 112，跨配置合计
**10,690 comparisons，0 mismatch**。Unit/regression/lit 中的额外 VERIFY query 未
计入这个下界。

## 26. Default-unset output stability

**MEASURED**：180-program repository corpus 的 env-unset/default 对 forced
REFERENCE 的 exit/stdout/stderr 逐字节相同；包含 valid/invalid、Full-KG、fdtd、
heat、aggregate/struct、recursion、Move/Consume 与 nominal/cleanup families。
branchloop800 A/B 亦 exact-equivalent。Full-KG/fdtd/branchloop unset 的 deterministic
query/hit/publication/memory counts与 explicit `validated` 相同；只计时 ns 有噪声。

## 27. Full regression

**MEASURED（最终 default switch 后）**：`check-dualj-*` target 枚举仍为 61。
env unset **61/61 PASS**；`DUALJ_FLOW_VALIDATION=verify` **61/61 PASS**。

## 28. Standalone lit

**MEASURED**：沙箱内 10-worker multiprocessing 因 forkserver bind 的
`PermissionError: [Errno 1] Operation not permitted` 失败，属于环境权限而非 compiler
test failure。以同一 lit 命令在允许环境重跑：env unset 与 VERIFY 均 60
discovered、**56 passed / 4 unsupported / 0 failed**。

## 29. Full-KG final A/B

**MEASURED**：`examples/fullkg_probe_6x4.duj`，同一 Release binary，warmup 1，
interleaved n=7：

| mode | median | mean | min–max |
|---|---:|---:|---:|
| forced REFERENCE | 282.952 ms | 285.593 ms | 274.238–300.455 ms |
| DEFAULT/unset | 267.478 ms | 267.533 ms | 260.687–272.902 ms |

Δ = **-15.475 ms / -5.469%**；输出 exact-equivalent。没有 normal-workload
regression；不把这批小幅收益解释成稳定的新优化效应。

## 30. fdtd final A/B

**MEASURED**：`fdtd_2d_tez_dielectric_scattering_scalar24x24.duj`，warmup 1，
interleaved n=3：

| mode | median | mean | min–max |
|---|---:|---:|---:|
| forced REFERENCE | 2732.676 ms | 2732.483 ms | 2725.314–2739.459 ms |
| DEFAULT/unset | 440.418 ms | 456.554 ms | 431.762–497.482 ms |

Δ = **-2292.257 ms / -83.883%**；输出 exact-equivalent。

## 31. branchloop800 final A/B

**MEASURED**：frozen `branch_loop_heavy_n800.duj`，warmup 1，interleaved n=3：

| mode | median | mean | min–max |
|---|---:|---:|---:|
| forced REFERENCE | 1947.246 ms | 1956.376 ms | 1941.705–1980.177 ms |
| DEFAULT/unset | 716.505 ms | 720.051 ms | 710.385–733.263 ms |

Δ = **-1230.741 ms / -63.204%**；输出 exact-equivalent。

## 32. Memory/layout

**PROVEN/MEASURED**：`FlowStateArena::State` 仍为 **8 bytes**；两个 dense side
vectors 各 1 byte/state，certificate logical **2 bytes/state**。当前 detail sample：

| workload | logical bytes | capacity bytes | embedded State bytes |
|---|---:|---:|---:|
| Full-KG | 1,708 | 2,322 | 8 |
| fdtd | 9,078 | 16,396 | 8 |
| branchloop800 | 12,806 | 19,584 | 8 |
| heat zero-step | 6,950 | 8,200 | 8 |

这些是 certificate vector logical/capacity accounting，不是 RSS。R3 未改变 layout，
因此保留 R2 的 RSS 限制与措辞。

## 33. Default-on economics

**MEASURED/INFERENCE**：Full-KG 无回归；fdtd 与 branchloop800 保持巨大收益；
local validation cost 在同批 detail 中分别约 0.044 ms / 0.246 ms / 0.289 ms，
相对移除的 O(B²) full recomputation 极小。GO 的正常负载、目标收益与 construction
cost 三项经济标准全部满足。

Final-tree certificate query counts：Full-KG 270 Valid / 0 Unknown，fdtd 2336 /
0，branchloop800 3200 / 0；显式 validated 与 unset/default 的结构性 counts 一致。

## 34. Freeze tests

**PROVEN/MEASURED**：`check-dualj-source-control-flow` 在同一 target 中永久运行：

1. unset/default == Validated；
2. explicit Reference full recomputes；
3. unrecognized value fail-safe == Reference；
4. explicit Validated fast path；
5. VERIFY independent recompute + zero mismatch；
6. Validated + FORCE_UNKNOWN complete fallback。

同一 suite 固定 Unknown、Invalid、standalone、cross-arena、incompatible authority、
canonical stored candidate、State=8、certificate=2、derived-not-authority、nominal
authority lifetime。Release 每进程 2431–2433 assertions 全绿；两个 Debug 配置同样
全绿。

## 35. Remaining risks

- **UNKNOWN**：ASan/UBSan 未资格化；现有工程无 sanitizer 配置，本 Gate 未构造
  新 toolchain。
- **MEASURED 限制**：Debug corpus 是 36-program deterministic subset，不是全 540。
- **MEASURED 限制**：kg26x8 未在 R3 重复 campaign；保留 R2 practical n=1
  52.43 s→49.09 s 背景，不外推当前 R3 wall。
- **INFERENCE**：小型生成语料不能替代长期 real-world evolution；永久 VERIFY 与
  Reference escape hatch 是维护机制。

## 36. Final default state

```text
DEFAULT/AUTO = Validated certificate answer or authoritative fallback
REFERENCE    = DUALJ_FLOW_VALIDATION=reference
VERIFY       = fast path + independent canonical full recomputation
FORCE_UNKNOWN= test/research-only complete fallback exercise
```

`recomputeSourceFlowEnvironmentWellFormed` 保留并维护，不因 default-on 被删除或
alias 到 certificate。

## 37. GO/NO-GO

**GO — DEFAULT-ON GO。** Frozen audit、heat reconciliation、expanded corpus、nominal
authority/lifetime、fallback/Invalid/cross-arena、Release/Debug、61-target、lit、output
stability 与 economics 全部满足。Protected WIP 已按 rescue SHA-256 完成 96/96
最终复核。

## 38. Exactly one next Gate

恰好一个：**F7-7R0 — post-QV006 frontend reprofile and next-candidate selection**。

不预先承诺 QV-011；QV-006 default-on 后 profile 已再次改变，下一候选必须以新的
post-R3 measurement 选择。

## 39. Explicit non-actions

未做：certificate/arena/frozen-authority/canonical-validator redesign；join 或
fixed-point optimization；QV-011；F7-5R2；F7-4 change；heat optimization；runtime/
HPC；kg26x8 campaign；新 language semantics；protected WIP 修改；`git add .`/
`git add -A`；push；删除 Reference/full oracle。

## 40. Final status

**PASS + DEFAULT-ON GO。** Certificate 已足够“boring”成为正常 production source-
flow validation strategy：它只记录“这个 exact immutable flow state 已在这个 exact
frozen semantic authority 下被证明”；任何缺证或不兼容仍回到 canonical truth。

未来维护法则：canonical WellFormed predicate 改变时，canonical per-fact validator、
construction proof 与 VERIFY oracle 必须同步；任何尚未证明的新 publication path
必须发布 `Unknown`。
