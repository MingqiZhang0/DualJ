# DualJ F7-7R1：`FunctionAnalyzer::project` 重复全环境 scope projection 研究

状态词：`PROVEN` 表示由当前源码逐路径证明；`MEASURED` 表示由本 Gate 的 opt-in
仪表获得；`INFERENCE` 表示从已证明结构与测量推出；`HYPOTHESIS` 表示未来实现候选；
`UNKNOWN` 表示本 Gate 未建立充分证明。

## 1. Executive conclusion

**PROVEN + MEASURED — GO.** `FunctionAnalyzer::project` 的主导成本不是 cleanup，
也不是 membership lookup 的算法复杂度；它是对同一个 immutable arena state 反复执行
两次全 schema materialization、两次全 active-domain walk，再构造并比较一份 active bit
vector。`find()` 已经是 O(1)。

所有重型目标的主导调用都满足：

```text
source.sharesArenaWith(domain)
&& source.stateId() == domain.stateId()
```

因此它们的精确语义是：返回原 `source`，无 dropped binding、无 cleanup、无 diagnostic，
并保留同一 `StateID`。fdtd 为 1,178/1,178，branch800 为 3,200/3,200，五个大型
scientific workload 也全部命中。当前实现仍为 oracle；R1 没有生产 fast path。

**推荐唯一下一 Gate：**

```text
F7-7R2 — arena-local same-StateID no-op scope projection implementation
```

R2 只在 `same arena + same StateID` 时 O(1) 返回 `source`；其余一律进入当前完整
`FunctionAnalyzer::project`。这是比 memoization、hash table 或通用 prefix 假设更窄、
证明负担更低且已覆盖全部经济目标的架构。

## 2. Git truth

**MEASURED**：起始 branch 为 `feat/dualj-0.0.3`，起始 `HEAD` 为
`5c377c4691a15b99b42c93bc3d6913f9fb39428b`，subject 为
`F7-7R0: reprofile post-QV006 frontend hotspots`，`HEAD^` 为
`98a43d9cb4bfc9f0d30e84dca9ed8213df351deb`。起始 tracked tree clean。

## 3. Frozen R0 basis

**PROVEN（frozen input）**：DEFAULT/AUTO trace-off baseline 为 Full-KG 296.030 ms、
aggregate-800 881.380 ms、fdtd 443.695 ms、branchloop800 698.477 ms、heat zero
42.261 ms、heat neumann 43.579 ms。NEW-001 的 frozen project 成本为 Full 7.460 ms、
fdtd 334.974 ms、branch800 488.068–567.010 ms；branch slope 1.9895，
R²=0.99985。QV-011 保持 rank #2，本 Gate 未实现它。

## 4. Safety/WIP

**MEASURED**：编辑前创建只读 rescue：

```text
/home/mingqi-zhang/dev/tmp/dualj-f7-7r1-20260829-155913/
```

其中保存 `HEAD`、`HEAD^`、branch、两种 status、tracked/cached diff、stat、numstat、
recent log、worktree list、NUL-safe untracked set、每个 protected WIP 的 SHA-256 以及
只读 archive。起始 protected untracked set 有 96 个路径。本 Gate 未把这些路径作为编辑
目标，也不 stage 它们。提交前逐文件重算 96 个 SHA-256：missing=0、mismatch=0；rescue
archive 自身 `sha256sum -c` 为 OK。

## 5. Exact project call graph

**PROVEN**：生产代码中 `FunctionAnalyzer::project` 有八类、八处 call expression；
两个 backedge expression 属于同一 helper，但语义不同，不能合并。

| call site | caller | semantic purpose | source env | target/domain env | edge kind | frequency |
|---|---|---|---|---|---|---|
| result handler branch | `analyzeResultHandler` | handler arm 局部 scope 正常退出 | arm normal env | invocation `branchEntry` | `ScopeExit` | 每个 reachable handler arm 1 |
| if then | `analyzeIf` | then scope 正常完成 | then normal env | condition 后 `branchEntry` | `ScopeExit` | 每个 reachable then 1 |
| if else | `analyzeIf` | else scope 正常完成 | else normal env | 同一 `branchEntry` | `ScopeExit` | 每个 reachable explicit else 1 |
| discard block | `analyzeDiscard` | block-form discard scope 正常退出 | operand normal env | operand 前 `domain` | `ScopeExit` | 每个 reachable block discard 1 |
| fallthrough backedge | `backedge` | loop body 正常 fallthrough 回到 head | body normal env | loop `entry` | `LoopBackedge` | 每个 probe/stable reachable body 1 |
| continue backedge | `backedge` | matching `continue` 回到 head | abrupt environment | loop `entry` | `LoopBackedge` | 每个 matching continue、每个 probe/stable 1 |
| while false exit | `analyzeLoop` stable pass | two-clause while header scope 退出 | false successor | pre-header `exitDomain` | `Normal` | 每个 reachable two-clause while 1 |
| break exit | `analyzeLoop` stable pass | matching break 离开 body/header scope | abrupt environment | `entry` 或 pre-header `exitDomain` | `Break` | 每个 matching stable break 1 |

行号锚点为 `SourceControlFlowAnalysis.cpp:3349,3954,3968,4095,4131,4141,4393,4414`。
`SourceFlowEnvironment::project` 的生产直达者只有该 helper；它再直达私有
`FlowStateArena::project`。另有 unit tests 直接调用 public wrapper，不构成生产 bypass。

以下语义没有调用 `FunctionAnalyzer::project`：declaration 本身；`return`；普通 function
exit；创建 `break/continue` abrupt record 的当下。`return` 与 function exit 各自直接
`bindings()` 全扫并生成 cleanup；`break/continue` 的 environment 在后续 loop 路由才投影。
当前 enum 没有 handler-specific cleanup edge；result handler 使用 `ScopeExit`。

## 6. Projection semantic definition

令同一 function arena 的 immutable schema 为 `U`；环境 `S`、目标 `D` 的 active set
分别为 `A_S`、`A_D`，fact maps 为 `F_S`、`F_D`。定义：

```text
R = { b in A_S ∩ A_D | type(F_S(b)) == type(F_D(b)) }
M = { b in A_S ∩ A_D | type(F_S(b)) != type(F_D(b)) }
X = A_S \ A_D
A = A_D \ A_S

ProjectEnv(S,D)(b) = F_S(b), b in R
                     F_D(b), b in M ∪ A
active(ProjectEnv)  = A_D
```

**PROVEN**：`R` 完整保留 source fact，包括 init、identity、absent causes、ownership、
lifetime root、capability validity；`M` 与 `A` 用 target fact 修复。对 `A` 依 target
BindingId 顺序记录 `MissingVisibleBinding`；对 `M` 记录 `EnvironmentTypeMismatch`。
`X` 按 source BindingId 升序删除，并逐个尝试 `DischargeCurrent` cleanup。

`Project(S,D,edge,span,record,typeAuthority)` 的 normalized environment 由 `S,D` 决定；
observable cleanup/diagnostic evidence 还由 `edge,span,record,typeAuthority` 决定。
同 arena/schema 是当前 caller invariant；跨 schema 的 repair `set()` 可抛出 internal
`invalid_argument`，不属于合法当前 flow。

## 7. Size-variable definitions

定义：`K=|U|`（immutable schema slots），`S=|A_S|`，`D=|A_D|`，`R=|R|`，
`M=|M|`，`X=|X|`，`A=|A|`，`W=D`（wanted lookup 数），`C` 为 `X` 中 cleanup
classifier 返回 guard 的 binding 数。

**PROVEN**：

```text
S = R + M + X
D = R + M + A
```

因此 `S=R+X` 只在 `M=0` 时成立。domain 可含 source 缺失 binding（`A>0`）；source
可含 domain 外 binding（`X>0`）。unreachable 没有 environment；uninitialized、moved、
consumed、expired 不改变 active membership，只改变 fact 与 `C`。

## 8. Exact current algorithm

**PROVEN**，与当前源码逐操作一致：

```text
result = source                                      // O(1) handle copy
domainFacts = domain.bindings()                      // scan K, allocate D
retained.reserve(D)
for wanted in domainFacts:                           // D, ascending BindingId
  retained.push(wanted.binding)
  present = source.find(wanted.binding)              // O(1)
  if absent: diagnose MissingVisibleBinding; result.set(wanted)
  else if type differs: diagnose EnvironmentTypeMismatch; result.set(wanted)

sourceFacts = source.bindings()                      // scan K, allocate S
for candidate in sourceFacts:                        // S, ascending BindingId
  if !domain.find(candidate.binding):                // O(1)
    cleanupOwnedCurrent(DischargeCurrent, edge, candidate, span)

result.project(retained)                             // active vector + publish
return result
```

前两个 materialization、`retained` vector 以及两次 active-domain loop 是 representation
artifact；repair diagnostics、drop classification 与精确 event ordering 是语义要求。

## 9. Complexity derivation

`SourceFlowSchema::slot` 通过 ordinal-index vector 定位，`find` 为 O(1)，examined max=1，
不是 linear scan。`bindings()` 的 `materialize` 总是遍历全部 `K` slots，故时间
`Θ(K+active)`、结果内存 `Θ(active)`。`FlowStateArena::project` 分配 `Θ(K/64)` active
words、处理 `D` retained IDs、比较 `Θ(K/64)` words；fact root 不复制。

无 repair 的精确模型：

```text
T = Θ(1)
  + Θ(K + D)          domain materialization
  + Θ(D)              wanted checks / retained gathering
  + Θ(K + S)          source materialization
  + Θ(S + X)          dropped checks / cleanup classify
  + Θ(K/64 + D)       publication
  = Θ(K + S + D)
  = Θ(K), because S,D <= K
```

repair 的 worst case 还包含 `set()` 的 active-word/root-page-vector copy，约
`(A+M)·Θ(K/P + K/64)`；正常测量中 `A=M=0`。所以 R0 的 Θ(B)-class 更准确地是每次
Θ(`K+S+D`)；重型 case 中 `K≈S≈D`。

## 10. Branch quadratic mechanism

**MEASURED**：

| N | calls | project ms | median S=D | max S=D | sum S=sum D=sum R | sum X |
|---:|---:|---:|---:|---:|---:|---:|
| 100 | 400 | 7.973 | 151 | 301 | 60,600 | 0 |
| 200 | 800 | 32.264 | 301 | 601 | 241,200 | 0 |
| 400 | 1,600 | 126.288 | 601 | 1,201 | 962,400 | 0 |
| 800 | 3,200 | 482.347 | 1,201 | 2,401 | 3,844,800 | 0 |

生成器的精确结构给出：

```text
calls(N) = 4N
K(N) = 3N + 1
sum S(N) = sum D(N) = 6N(N+1)
two materialization schema scans = 2*calls*K = 24N² + 8N
wanted+dropped active iterations = sum D + sum S = 12N² + 12N
```

最终树 fit：project slope `1.97251`、R² `0.999910`；wall slope `1.66508`、
R² `0.996817`。二次项系数稳定在约 `0.00075 ms·N⁻²`。这就是 ~N² 的动态机制。

## 11. Call-site taxonomy

**MEASURED**，时间为 final profile 中 exclusive site attribution；`mean X=0` 的重型行
省略重复的零。

| workload / site | calls | total ms | mean S | mean D | mean X |
|---|---:|---:|---:|---:|---:|
| Full / if-then | 123 | 5.847 | 372.30 | 372.30 | 0 |
| Full / if-else | 1 | <0.001 | 1.00 | 1.00 | 0 |
| Full / fallthrough-backedge | 24 | 1.131 | 375.83 | 375.83 | 0 |
| fdtd / if-then | 1,167 | 339.181 | 2,252.41 | 2,252.41 | 0 |
| fdtd / if-else | 9 | 0.535 | 504.33 | 504.33 | 0 |
| fdtd / fallthrough-backedge | 2 | 0.561 | 2,266 | 2,266 | 0 |
| branch800 / if-then | 800 | 144.599 | 1,200.50 | 1,200.50 | 0 |
| branch800 / if-else | 800 | 140.301 | 1,200.50 | 1,200.50 | 0 |
| branch800 / fallthrough-backedge | 1,600 | 252.001 | 1,202.50 | 1,202.50 | 0 |
| spinor / if-then | 301 | 189.715 | 4,073.48 | 4,073.48 | 0 |
| spinor / if-else | 9 | 0.004 | 1 | 1 | 0 |
| spinor / fallthrough-backedge | 2 | 1.252 | 4,199 | 4,199 | 0 |
| optical / if-then | 521 | 308.917 | 3,817.02 | 3,817.02 | 0 |
| optical / if-else | 5 | 0.003 | 1 | 1 | 0 |
| optical / fallthrough-backedge | 2 | 1.093 | 3,854 | 3,854 | 0 |
| Schwarzschild spinor / if-then | 580 | 294.922 | 3,630 | 3,630 | 0 |
| Schwarzschild spinor / fallthrough-backedge | 2 | 1.036 | 3,630 | 3,630 | 0 |
| Schwarzschild lapse / if-then | 580 | 267.022 | 3,530 | 3,530 | 0 |
| Schwarzschild lapse / fallthrough-backedge | 2 | 0.902 | 3,530 | 3,530 | 0 |

## 12. Exact subkernel decomposition

**MEASURED**，exclusive siblings；`dropped loop` 含 cleanup classifier child，本表重型
`X=0`，所以 child 为 0。独立 median counter 相加有约 1% rounding/sampling 差。

| workload | parent ms | D materialize | wanted | S materialize | dropped walk | publication | cleanup/diag |
|---|---:|---:|---:|---:|---:|---:|---:|
| Full | 6.978 | 1.518 | 1.758 | 1.524 | 1.777 | 0.422 | 0 |
| fdtd | 340.277 | 76.345 | 87.754 | 74.560 | 83.520 | 17.790 | 0 |
| branch800 | 529.457 | 112.099 | 144.334 | 116.610 | 134.299 | 25.713 | 0 |
| spinor | 191.044 | 42.277 | 49.653 | 44.153 | 46.709 | 9.349 | 0 |
| optical | 310.006 | 68.777 | 78.070 | 70.679 | 77.010 | 14.873 | 0 |
| Schwarz spinor | 295.958 | 64.877 | 76.473 | 65.448 | 73.524 | 15.369 | 0 |
| Schwarz lapse | 267.873 | 59.051 | 68.796 | 59.450 | 66.869 | 14.117 | 0 |

## 13. Materialization cost

**MEASURED**：每次 project 恰有一次 `domain.bindings()` 与一次 `source.bindings()`。
fdtd 各 materialize 1,178 次、各输出 2,637,638 facts；branch800 各 3,200 次、各输出
3,844,800 facts。它们分别占 fdtd 44.1% 与 branch800 45.0% parent time。每次都创建
temporary vector。元素数可靠；allocator/capacity bytes 未测，故不伪造 byte estimate。

## 14. Membership lookup cost

**PROVEN + MEASURED**：wanted `find(source,b)` 调用数为 `sum D`；dropped
`find(domain,b)` 为 `sum S`。fdtd 各 2,637,638，branch800 各 3,844,800；每次 examined
恰为 1，max=1，复杂度 O(1)。改成 `unordered_map` 不解决架构问题。

## 15. Output-construction lower bound

**PROVEN**：当前 publication 为 `Θ(K/64+D)`，但并不复制 `R` facts；新 state 共享
旧 `StateRoot`。若 active words 未改变，当前 lower layer 已返回原 `StateID`。因此 normalized
projection 没有固有 `Ω(R)` fact-copy lower bound。

**PROVEN**：同 arena、同 `StateID` 的 case 的不可避免工作只有 O(1) identity check。
真实 drop case 的不可避免工作为 `Ω(X)` cleanup eligibility/event order；若用户随后
materialize output，消费端才有 `Ω(R)`。repair case 还不可避免地处理 `A+M` 与 diagnostics。

## 16. Projection geometry

重型 mandatory 中 fdtd、branch800、Full、spinor、optical、两种 Schwarzschild 均为
100% exact semantic no-op。heat 两例各 14 calls：10 no-op、2 drop-one、2 large-suffix。

**MEASURED（264-program corpus，654 calls）**：240 no-op (36.70%)；342 drop-one
(52.29%)；24 small suffix (3.67%)；36 large suffix (5.50%)；12 all-drop/other
(1.83%)；interval/scattered 为 0。strict non-empty retained-prefix 630/654 (96.33%)。

## 17. Lexical-scope geometry

**PROVEN**：lexical builder 在 DFS source visitation 中以 `nextBinding_++` 分配有效
assignable declaration；parameters/outer declarations 先于 child-scope declarations；schema
随后 sort/dedup BindingId。当前 structured exit 的 child bindings 因而在当时 active
BindingId 序列尾部。

**MEASURED**：corpus 的 414 个 dropping calls 中，390 个是 strict non-empty suffix
(94.20%)；其余 24 个的 retained set 为空，因 instrumentation 的 strict non-empty 定义
不计为 suffix。没有 scattered counterexample。**UNKNOWN**：未来 language feature、
repair/cross-schema path 是否保持此律；因此不把 prefix 当通用 production invariant。

## 18. Domain identity

`StateID` 标识 arena 内完整 state（domain + root）；`DomainId` 标识一个 arena-local active
bit record，但相同 set 不保证 interning 到同一 ID；`LexicalScopeId` 是 static source scope，
不含 flow facts；span 只是 diagnostic/edge coordinate。

重型调用全部 same `DomainId`，且更强地全部 same `StateID`。推荐 fast path 使用
`arena identity + StateID`，不依赖单独 `DomainId`：同 DomainId 的两个 state 理论上可有
不同 type fact，当前 algorithm 会在该异常上诊断/repair，故 DomainId-only key 不完整。

## 19. Source-state identity

**MEASURED**：source/target/pair 都在每个 `FunctionAnalyzer` 的 arena 内统计；arena 不跨
函数聚合。fdtd 仅 3 个 source states，branch800 为 1,600；大型 scientific 为 1–3。
raw StateID 从不跨 arena 解释。

## 20. Repeat-rate matrix

| workload | calls | unique source | unique target | unique pair | repeated pair % |
|---|---:|---:|---:|---:|---:|
| Full-KG | 148 | 3 | 3 | 3 | 97.97 |
| fdtd | 1,178 | 3 | 3 | 3 | 99.75 |
| branch100 | 400 | 200 | 200 | 200 | 50.00 |
| branch200 | 800 | 400 | 400 | 400 | 50.00 |
| branch400 | 1,600 | 800 | 800 | 800 | 50.00 |
| branch800 | 3,200 | 1,600 | 1,600 | 1,600 | 50.00 |
| spinor | 312 | 3 | 3 | 3 | 99.04 |
| optical GPE | 528 | 2 | 2 | 2 | 99.62 |
| Schwarzschild spinor | 582 | 1 | 1 | 1 | 99.83 |
| Schwarzschild lapse | 582 | 1 | 1 | 1 | 99.83 |

## 21. Edge-kind semantics

**PROVEN**：`SourceCleanupFlowEdgeKind` 是 cleanup action 的可观察字段。当前值为
`Normal, Return, Break, Continue, LoopBackedge, ScopeExit`。project caller 使用
`ScopeExit`、`LoopBackedge`、`Normal`、`Break`；相同 dropped fact 在不同 edge 上得到
不同 action evidence，因此 edge 是 effect key 的一部分。结构 environment 不读取 edge。

## 22. Diagnostic/span semantics

**PROVEN**：missing/type mismatch diagnostic 使用 call-site `exitSpan`，按 target BindingId
升序 append；probe 的 `record_=false` 抑制它们。span 不影响 normalized environment，
却影响 diagnostic 内容和完整 cache key。environment-pair cache 若不重放正确 span/order，
即不等价。same-StateID case 证明 `A=M=X=0`，故 diagnostic/cleanup 都为空，span/edge 可安全
从 fast key 移除。

## 23. Cleanup semantics

对每个 `b∈X`，用唯一 frozen `SourceProgramTypeContext::typeSemantics(type(b))` 分类。
semantics 缺失、`requiresCleanup=false`、`Uninitialized`、`Borrowed`、`NotApplicable` 均无
event；其余产生 `DischargeCurrent`，guard 由 `MaybeInitialized` 与 `MaybeOwned` 的两位组合
决定。classifier 不 mutate flow fact；`cleanup()` 只在 `record_` 时 append action，无用户
diagnostic、无 failure。unknown type semantics fail closed 为“无 guard”，不是猜 cleanup-free。

## 24. Cleanup ordering

**PROVEN**：`source.bindings()` 按 schema/BindingId 升序返回，project 以该顺序 append
cleanup。它是 declaration/source visitation order，不是 reverse declaration order。公共
`result_.cleanup` vector 使顺序可观察；未来任何 delta plan 必须保留此 canonical 升序。

## 25. Move/uninitialized/expired cases

**PROVEN + MEASURED**：set membership 与这些状态正交。

| dropped fact | behavior |
|---|---|
| initialized cleanup-free | remove；无 cleanup |
| initialized cleanup-bearing owned | remove；`Always` cleanup |
| uninitialized | remove；无 cleanup |
| moved/consumed source binding | 通常为 uninitialized + absent cause；remove；无 cleanup |
| maybe initialized/owned | remove；条件 guard |
| expired alias capability | remove；capability validity 不参与 guard，仍由 type/init/ownership 决定 |

Corpus 有 5,586 initialized drops、24 uninitialized drops、24 moved drops；显式 unit fact
`ExpiredConsumedRoot + MaybeInitialized + MaybeOwned` 投影为空，并分类为
`CurrentValueAndOwnedCleanupResponsibilityPresent`。expired source fact 不是正常 source
语法独立构造能力，故由现有 fact-level test 建证，而非伪造 grammar。

## 26. Nominal cleanup types

**MEASURED**：corpus 的 `Holder { String label }` nominal case 产生 12 个 nominal cleanup
candidates；总 cleanup candidates/emitted 均为 48。intrinsic Int64 controls cleanup-free。
nominal classification 使用既有 frozen type authority，没有第二权威。

## 27. Abrupt-flow behavior

`return` 直接全环境 cleanup 后形成 `Return` abrupt，project 不参与。`break/continue` 首先
携带当时 environment；stable/probe route 随后分别以 `Break` 或 `LoopBackedge` project。
unreachable/`NoNormalFlow` 没有 environment，reachable guard 阻止 project。相同结构 pair
若有 `X>0`，edge 可改变 cleanup evidence；若 same-StateID，则 `X=0`，effects 恒空。

## 28. Probe/stable behavior

**MEASURED**：fdtd 为 ordinary/probe/stable `14/582/582`；branch800 为
`1600/800/800`；spinor `18/147/147`；optical `10/259/259`；两种 Schwarzschild 均
`0/291/291`。probe `record_=false` 不记录 effects；stable 记录。它们经常是同一 StateID，
不是仅结构相似。fast path 返回同一 ID，不改变 probe iteration 或 stable pass。

## 29. Branch multiplier explanation

branch control 每个 N unit 有一个 `if` 与一个 simple loop：then + else 各 1 次普通
projection，loop 的 probe fallthrough backedge + stable fallthrough backedge 各 1 次；合计
`2N+2N=4N`。branch merge 自身不另调 project；join 在投影之后。branch-local declaration
scope exit 由 arm projection 覆盖。

## 30. No-op rate

**MEASURED**：Full、fdtd、branch ladder、spinor、optical、Schwarzschild 均 100%；heat
为 10/14=71.43%；corpus 为 240/654=36.70%。mandatory 合计 6,550/6,558=99.88%
same-StateID；corpus same-StateID 216/654=33.03%。这些 case 的 authoritative output 全部
复用 source StateID。

## 31. Small-drop histogram

Corpus 的 `X` buckets：0=240，1=342，2–4=36，5–16=0，17–64=1，>64=35。
因此 `X=1–4` 占所有 calls 57.80%，占 dropping calls 91.30%。exclusive `X/S` buckets：
0=240，(0,1%]=12，(1,5%]=12，(5,25%]=114，(25,50%]=216，>50%=60。
重型经济目标的 `X=0`，并非 small nonzero drop。

## 32. Candidate A memoization

**NO-GO as primary.** Pair repeat 在 fdtd/scientific 很高，但 branch 始终只有 50%；其余
2N unique pairs 仍各付 Θ(N)，残余仍 Θ(N²)。加入 site/phase/edge/span 的 complete effect
key 后，fdtd 1,178 calls 有 1,178 unique keys，branch800 3,200/3,200。memoization 还需
effect replay、arena-local lifetime 与 O(unique pairs) memory；same-StateID check 更简单且
覆盖相同经济目标。

## 33. Candidate B delta projection

**HYPOTHESIS — viable fallback, not next Gate.** 对 repair-free exit，可从 source root 出发，
只查/cleanup ordered `X`，并发布 target DomainId，目标复杂度 O(X)+O(1) state publication。
现有 root sharing 支持此方向，但预计算 plan 与 publication API 尚未独立实现/验证；R1 不
productize。

## 34. Candidate C prefix projection

**PARTIAL GO / universal NO-GO.** 当前 lexical geometry 强烈支持 suffix drop，但 universal
prefix 还依赖 builder/feature 边界，且 all-drop、repair、未来 capture 需定义。它不需要用于
本轮经济胜出；若未来实现，只能以 eligible scope plan + oracle fallback 进入。

## 35. Candidate D precomputed lexical delta

**HYPOTHESIS — semantically natural.** `SourceLexicalScopeRecord::declarations` 已按 source
顺序保存 declaration IDs，可在 function-local resolution product 中预计算每个 exit 的
ordered BindingIds 与 destination scope coordinate。flow facts/cleanup guard 必须运行时从
source + frozen type authority 取得；不能缓存 cleanup 结论。

## 36. Candidate E structural sharing

**PROVEN already present.** FlowStateArena 的 projected state 共享 old `StateRoot`，只新建
Domain/state metadata。为消除 no-op 成本不需要重写 arena。进一步 persistent-domain
representation 是高风险架构改造，不列为 R2。

## 37. Candidate F hybrid

**HYPOTHESIS**：长期最强形态是 `same-StateID O(1)`，再接 precomputed ordered lexical
drop plan，最后 generic oracle fallback。R1 只把第一层提升为下一 Gate；其余不借同一
commit 扩大证明面。

## 38. Complete semantic-input census

| class | dependency | normalized env | effects / representation |
|---|---|---|---|
| A | source content | required | cleanup facts required |
| B | target content | required | diagnostic repair facts required |
| C | arena identity/schema | operational invariant | StateID/certificate required |
| D | lexical scope identity | not directly read | plan/attribution coordinate |
| E | cleanup edge kind | no | action field |
| F | frozen TypeSemantics | no | cleanup guard |
| G | source span | no | diagnostic/action span |
| H | cleanup state/fact | already in S | guard/event |
| I | function-local result sink | no | append order / prior length |
| J | analysis phase / `record_` | no | probe suppresses effects |
| K | mutable external state | no semantic external state | arena allocation history affects fresh StateID |
| L | unknown | none found in complete source walk | none for same-StateID case |

归纳式：

```text
NormalizedEnv = f(S facts, D facts, same-schema invariant)
Effects = f(S, D, edge, span, record, frozen TypeSemantics, append order)
State identity/certificate = f(normalized result, arena, source certificate,
                               repair publication history)
```

## 39. Purity analysis

normalized structural result 是 pure：同完整 `S,D` 得同 facts。effect sequence 在给定
edge/span/record/type authority 时也是 deterministic，但不是可忽略副作用，cache 必须按
原位置 replay；probe 与 stable 不同。fresh StateID allocation 不是数学 pure。same-StateID
case 无 publication、无 effects，且返回原 ID，因此三方面均可 O(1) 等价。

## 40. Research shadow architecture

`DUALJ_PROJECT_RESEARCH=1` 开启 opt-in census；`DUALJ_PROJECT_SHADOW=1` 再开启 shadow。
authoritative current project 先完成。shadow 独立按 target order 选择 source facts，规范化
retained facts，并记录 expected dropped cleanup action/order 与 zero diagnostic condition；
随后比较 authoritative facts/actions/diagnostics。任何 mismatch `abort()`。shadow 从不回答
production query，research bookkeeping/timing 不计入 authoritative parent envelope。

same-StateID candidate 的 shadow result 就是 source facts；由 `sameStateIdentity` 与
authoritative `outputStateReused` 交叉证明 candidate eligibility。

## 41. Shadow mismatch evidence

**MEASURED**：mandatory 6,558 cases + corpus 654 = 7,212 projection cases；每个 case 各
比较 structural、cleanup、diagnostic evidence，合计 21,636 comparisons；所有 mismatch=0。
same-StateID candidate eligible 6,766 cases，0 mismatch；其余 446 在未来 R2 设计中走
authoritative fallback。

最终 evidence binary SHA-256 为
`10158c5a86d427950f272e20184949e8f75120ca8602d9b6ce81a9b9844cf925`。
`/tmp/dualj-f7-7r1-final/` 下 `mandatory-profile.json`、`mandatory-shadow.json`、
`branch-ladder.json`、`instrumentation-overhead.json`、`adversarial-profile.json`、
`scope-corpus/summary.json` 的 SHA-256 依次为
`ac54715ca909bb987e9d01c1d9a0208952149eedf4b26cdfcafb087f16af6a8b`、
`879f0de8e234ed7ce53af86259304a2e8e8a0dde1e1e823af4e399dad71aa109`、
`cad36cce1454415fa9e68d1b01aefe85ff3a589a73d0d465c9703c8271d51251`、
`11e18eaa2841b7a74e720bcfcb4bc0366ef19cdb089874219d0abc9f34186128`、
`1a62eaed7310e551419fc2a828f65c51a68cc777171a6655cbb4859ddc64c86d`、
`2ef1b036a0a418d8579022553bc960953eda0e8bb68c5e7230286fe37ad24b86`。

## 42. Generated scope corpus

固定 seed `770071`，22 families × 12 = 264 programs；228 expected-valid、36
expected-invalid，observed 全符合，failures=[]。覆盖 nested scope、branch local/sequential、
while/nested loop、break/continue、early return、unreachable、shadowed names、uninitialized、
moved/consume、nominal/intrinsic cleanup、多声明、empty scope、大小 outer/inner。nested depth
增长到 13，sibling branch 数增长到 13。manifest SHA-256：
`4e54bf32013fa63dbc9e5d6df89c0a3377d51272c6dc1fe0cc4618950d597175`。

## 43. Adversarial geometry cases

**MEASURED**：

| control | calls | project ms | median S/D/X | max S/D/X | sum X |
|---|---:|---:|---|---|---:|
| A large, X=0 (branch800) | 3,200 | 482.347 ladder median | 1201/1201/0 | 2401/2401/0 | 0 |
| B large, X=1 | 1 | 0.052 | 218/217/1 | same | 1 |
| C large, X=4 | 1 | 0.052 | 221/217/4 | same | 4 |
| D X≈S/2 | 1 | 0.066 | 217/109/108 | same | 108 |
| E X≈S | 1 | 0.075 | 217/1/216 | same | 216 |
| F depth=13 | 13 | 0.024 | 8/7/1 | 14/13/1 | 13 |
| G siblings=13 | 26 | 0.016 | 2/2/0 | 2/2/0 | 0 |

## 44. Branch scaling

见 §10。当前 final profile 从 7.973 → 482.347 ms，slope 1.97251。same-StateID fast
path 把每次从 Θ(K) 变为 O(1)，且 calls=4N，故 candidate aggregate 为 Θ(N)，不改变
branch/join/fixed-point 次数。

## 45. fdtd attribution

fdtd：1,178 calls；3 unique source、3 target、3 pairs；median/max `S=D=2266`；
`sum S=sum D=2,637,638`；`X=0`；no-op=100%；same-StateID=100%；repeat pair=99.75%；
cleanup candidates=0。final parent 340.277 ms 的 22.4% 是 D materialization、25.8%
wanted、21.9% S materialization、24.5% dropped rediscovery、5.2% publication，cleanup 与
diagnostic 均 0。这解释 frozen ~334.974 ms：几乎全是重复证明“什么也没离开”。

## 46. Scientific workload matrix

| workload | project ms | calls | median S | median X | no-op % | repeat pair % |
|---|---:|---:|---:|---:|---:|---:|
| fdtd | 340.277 | 1,178 | 2,266 | 0 | 100 | 99.75 |
| spinor GPE | 191.044 | 312 | 4,199 | 0 | 100 | 99.04 |
| optical-lattice GPE | 310.006 | 528 | 3,854 | 0 | 100 | 99.62 |
| Schwarzschild spinor | 295.958 | 582 | 3,630 | 0 | 100 | 99.83 |
| Schwarzschild lapse | 267.873 | 582 | 3,530 | 0 | 100 | 99.83 |

## 47. Full-KG control

Final research profile 为 148 calls、6.978 ms，全部 same-StateID/no-op。它不是优化目标；
R2 每 call 只增加 pointer/ID guard 并立即返回，预期 overhead 可忽略，同时消除约 7 ms。

## 48. Heat control

两例各 14 calls，project 0.785/0.854 ms；10 same-StateID no-op，4 真实 drop，其中两个
drop 1、两个 drop 576。fast path 只覆盖 10，另 4 完整 fallback。不声明 heat acceleration。

## 49. Memory economics

same-StateID candidate：每 projection O(1) stack temporaries、无 cache entry、无 per-scope、
per-state、per-function persistent memory。pair memoization 为 O(unique pairs)；lexical delta
为 O(scopes + total ordered drop BindingIds)；structural sharing 已由 arena root/page 提供。
未伪造 byte count。

## 50. Lifetime/invalidation

推荐 candidate 没有持久状态，因此没有 invalidation。identity comparison 只在当前
`FunctionAnalyzer`/arena lifetime 内进行。未来 lexical plan 若实现，应由 lexical result
或 FunctionAnalyzer/function analysis 所有，绝不 process-global。

## 51. Cross-arena law

raw `StateID` arena-local。R2 条件必须先 `sharesArenaWith(domain)`，再比较 `StateID`；
不能把 raw ID 放入跨 arena cache。R1 census 也按 analyzer 聚合，未跨 arena 混淆。

## 52. Type-authority law

same-StateID 证明 source 与 target 是同一完整 state，无 type repair、无 drop，因此无需新
type query。fallback 继续用唯一 frozen `SourceProgramTypeContext`。任何未来 ordered-drop
实现仍必须调用同一 authority 做 cleanup guard，不得预计算第二语义权威。

## 53. Certificate compatibility

same-StateID fast path 返回现有 state/certificate，完全不 publication，故天然满足
F7-6：complete proof 保持 `Valid`，`Unknown` 仍为 `Unknown`，不新增 certificate code。
future delta publication 必须沿现有 subset law；R1 未修改 certificate architecture。

## 54. Fixed-point/state-identity proof

flow equality/join 先观察 arena/StateID identity，再必要时比较 semantics；join 可复用已有
state。任意旧 memoized StateID 可能改变 internal identity fast path，未经证明不安全。

推荐 candidate 返回的正是 current full project 在 no-op 时保留的 source StateID；不改变
probe iterations、stable pass、backedge、join、convergence 或 flow-point identity。不得返回
“semantically equal but older”的别的 StateID。

## 55. Publication behavior

mandatory 中 6,550 same-StateID calls 全部 `outputStateReused`；heat 的 8 个真实 drop calls
中 8 个（两 workload 各 4）发布新 state。corpus 240 semantic no-op 全部 reuse，414 drop
calls 全部 new。current lower `project` active words 相同则 reuse，否则共享 root、创建
Domain/state。R2 no-op specialization精确保持该行为。

## 56. Conservative/plausible/optimistic model

模型不把 instrumentation overhead 算作 production cost；交错 A/B overhead 为 Full
+0.35%、fdtd +3.81%、branch -2.15%、heat +0.20%，均 <5%。

| workload | frozen/current project | conservative saving | plausible | optimistic | residual source |
|---|---:|---:|---:|---:|---|
| fdtd | 334.974 / 340.277 | 300 | 330 | 339 | 1,178 O(1) guards |
| branch800 | 488–567 / 482.347 | 440 | 490 | 560 | 3,200 O(1) guards |
| spinor | 154 frozen / 191.044 | 135 | 150 | 190 | 312 guards |
| optical | 269 frozen / 310.006 | 220 | 265 | 309 | 528 guards |
| Schwarz workloads | 269–326 frozen / 268–296 | 230 | 275 | 325 | 582 guards |

这是相同 binary、相同语义的结构模型，不是 R1 production result。R2 必须实测。

## 57. QV-011 comparison

QV-011 frozen plausible 为 Full 30–33 ms、aggregate 300–330 ms、kg 5.6–5.9 s，proof
risk medium。NEW-001 的 refined candidate proof 更窄：无 cache、无 representation rewrite，
且对 fdtd/branch/五个 scientific workload 各有 135–560 ms 机会，并把 branch asymptotic
从 Θ(N²) 降到 Θ(N)。因此 NEW-001 仍排在 QV-011 之前；不保护 sunk cost，而是由新的
same-StateID 证据继续胜出。

## 58. GO/NO-GO

**GO to the narrow same-StateID implementation.** A–K criteria满足：语义/输入/cleanup/
diagnostic/identity 已闭合；7,212 shadow cases 0 mismatch；fdtd plausible ≥200 ms；branch
≥300 ms 且 scaling 改善；memory bounded 为零；Full/heat overhead 是 O(calls) identity check。

**NO-GO**：generic pair memoization、DomainId-only fast path、universal prefix projection、
R1 内 production acceleration。

## 59. Recommended implementation architecture

R2 的唯一 production change 应概念上为：

```text
Project(S,D,edge,span):
  if S.sharesArenaWith(D) && S.stateId() == D.stateId():
    return S
  return authoritativeFullProject(S,D,edge,span)
```

首个条件必须保留 arena firewall。fast path 前不 materialize、不查 TypeSemantics、不产生
event。fallback 保持当前 helper 原样。VERIFY 模式同时执行 fast 与 authoritative full
project，比较 normalized facts、exact StateID reuse、cleanup/drop order、diagnostic kind/span/
order；mismatch hard fail。VERIFY 不重复向用户发 diagnostics。

## 60. Exactly one next Gate

```text
F7-7R2 — arena-local same-StateID no-op scope projection implementation
```

不把 lexical delta、memoization 或 generic prefix 混入该 Gate。

## 61. Explicit non-actions

未替换 production `project()`；未 memoize production result；未改 `SourceFlowEnvironment`、
`FlowStateArena`、fixed-point、cleanup、diagnostic、scope/binding lifetime、abrupt flow、
certificate、artifact promotion；未实现 QV-011；未添加 field index；未触碰 runtime/HPC；
未 push；未重开 F7-6 资格化。

## 62. Regression

**MEASURED**：从 final `ninja -t targets all` 自动枚举恰好 61 个唯一
`check-dualj-*` targets，同一 `cmake --build ... --target <61 targets> -j2` command exit 0：
61/61 PASS。专门的 `check-dualj-source-control-flow` 六个 validation mode 也全绿，
2434–2436 assertions。

## 63. Standalone lit

沙箱内首次在 Python multiprocessing forkserver bind 时得到 `PermissionError: Operation
not permitted`，测试尚未开始；获准在沙箱外重跑完全相同命令：60 discovered，56 passed，
4 unsupported，0 failed。

## 64. Final status

**F7-7R1：PASS + COMPLETE；NEW-001 narrow GO。** 当前 full project 永久保留为 research/
VERIFY oracle。R1 只提交 opt-in instrumentation、shadow/corpus tools、fact-level proof test 与
本研究文档。

### Direct questions

1. `Project(S,D,...)`：输出 active set 等于 `D`；同 type intersection 保留 `S` fact；
   missing/type mismatch 用 `D` fact repair；`S\D` 删除并按序 cleanup。
2. environment 完整输入：`S,D` facts + same arena/schema invariant；representational ID 还含
   arena/publication/certificate state。
3. effects 完整输入：`S,D,edge,span,record/phase,frozen TypeSemantics` 与 append order。
4. 当前 Θ(B)-class：两次 Θ(K) materialize + Θ(D)+Θ(S)+Θ(K/64+D) publication。
5. branch 方程：`calls=4N`，`K=3N+1`，schema scans=`24N²+8N`，active walks=
   `12N²+12N`；measured slope 1.97251。
6. fdtd 1,178；branch800 3,200。
7. fdtd `S=D=2266,X=0`；branch800 median `1201/1201/0`、max `2401/2401/0`；完整
   distributions 见 §10、§31、§46。
8. no-op：fdtd/branch/heavy scientific 100%；heat 71.43%；corpus 36.70%。
9. corpus `X=1–4`：57.80% all calls，91.30% dropping calls；heavy targets 为 0%，因为 X=0。
10. retained 通常为 prefix：corpus strict 96.33%，但不宣称 universal law。
11. dropped 通常为 suffix：dropping calls strict 94.20%；all-drop 需单独定义。
12. lexical exit 可预计算 ordered drop list：当前 builder 支持，属于下一阶段 hypothesis；
    cleanup guard 必须运行时算。
13. exact source-target pair repeat：fdtd 99.75%，branch ladder 50%，scientific 99.04–99.83%。
14. simple memoization不能修 branch scaling：2N unique pairs 仍各 Θ(N)。
15. normalized projection structurally pure；fresh StateID publication 不是数学 pure。
16. cleanup effects deterministic，但带 edge/span/phase/order，不能只按 env pair cache。
17. span 不影响 env，影响 diagnostic/cleanup evidence。
18. 返回任意旧 StateID 可影响 equality/join/convergence；推荐 path 只返回 current oracle
    本来也返回的 source ID。
19. same-StateID case 不可避免 O(1)；真实 exit 至少 Ω(X) cleanup/event；repair 至少
    Ω(A+M)。
20. fdtd frozen 334.974 ms 中 plausible 可移除约 330 ms。
21. branch800 frozen 488–567 ms 中 plausible 可移除约 490 ms，范围 440–560 ms。
22. 最佳 tradeoff：arena-local same-StateID identity no-op + generic full fallback。
23. shadow 从未 mismatch。
24. 264 generated programs、corpus 654 projection cases；连同 mandatory 共 7,212 cases /
    21,636 evidence comparisons。
25. 是，NEW-001 refined candidate 仍胜 QV-011。
26. **GO TO F7-7R2 implementation**，精确名称见 §60。
