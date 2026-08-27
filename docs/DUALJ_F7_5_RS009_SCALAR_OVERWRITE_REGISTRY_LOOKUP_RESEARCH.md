# DualJ F7-5R1 — RS-009 Scalar Overwrite Value-Registry Lookup Research

## 1. Executive conclusion

**MEASURED — NO-GO TO F7-5R2.** 当前 DEFAULT/AUTO（F7-4 promotion 保持默认）
下，RS-009 的线性形态真实存在，但历史经济归因不成立：Full-KG 的权威
`ValueRecord` scan 为 **0.829 ms**，不是历史 `applyCanonicalAssignment`
粗计时的约 80 ms；aggregate-800 为 **4.278 ms**，不是约 775 ms。
heat 24x24 的 relevant scalar overwrite、lookup、scan time 全为 **0**。

**PROVEN**：安全候选是 Frame-owned、带 hole sentinel 的
`ValueInstanceId -> registry ordinal` dense table；registry 仍是唯一语义权威，
ordinal 不依赖 `ValueRecord*` 稳定性。**MEASURED**：primary protocols 至少
77,142 次 `LinearLookup == ShadowIndexedLookup` 比较，0 mismatch；61 个
`check-dualj-*` 与 standalone lit 也在 mismatch fail-fast 模式下通过。

**MEASURED**：O(A·V) scaling 成立（两个独立 ladder 的 `R²` 分别为
0.9932、0.9967），但斜率仅约 0.28 ns/record；最大刻意 workload 扫描
16,012,000 records 也只有 5.499 ms（mandatory 3-run median）。Full-KG
plausible net 约 0.40 ms，远低于 20 ms GO 信号且低于 10 ms NO-GO 条件。

## 2. Git truth

- **PROVEN**：branch `feat/dualj-0.0.3`。
- **PROVEN**：starting HEAD
  `07a3e4c8e214b996bd31c8dec098b7b7223dc517`。
- **PROVEN**：parent
  `acb4cb23d4dcf5098499c440b5dff2c27de290c2`。
- **PROVEN**：starting subject
  `F7-4R2C: enable validated artifact promotion by default`。
- **PROVEN**：开始时 tracked diff、cached diff、stat、numstat 全为空；仅有既有
  untracked WIP。
- **PROVEN**：F7-4 文件与 promotion 语义/测试未修改。

## 3. Frozen F7-4 baseline

**PROVEN（冻结输入，不以本轮机器漂移替换）**：Full-KG DEFAULT/AUTO
约 0.32 s，forced REFERENCE 约 0.61 s；heat 24x24 REFERENCE 约 0.07 s，
PROMOTION 约 0.05 s。永久 reference mode 仍为
`DUALJ_ARTIFACT_PROMOTION=reference`。

**MEASURED（本轮当前树，trace-off protocol median n=7）**：Full-KG
DEFAULT/AUTO 为 277.23 ms。本轮没有打开或改写 F7-4 promotion，也没有把
该机器批次数字重新冻结为 F7-4 baseline。

## 4. Safety / protected WIP

- **PROVEN**：任何编辑前 rescue 建于
  `/home/mingqi-zhang/dev/tmp/dualj-f7-5r1-20260827-094103/`。
- **PROVEN**：其中含 HEAD/parent/branch、完整 status、tracked/cached diff、
  stat/numstat、30 条 log、worktree porcelain、NUL-safe untracked 清单、逐文件
  SHA-256 与完整 `untracked-files.tar.gz`。
- **PROVEN**：95 个 protected untracked files 在最终编辑后逐一
  `sha256sum -c`，95 OK、0 mismatch；未修改 protected WIP。
- **PROVEN**：未使用任何 forbidden command，未 push。

## 5. Exact RS-009 call graph

**PROVEN**：ordinary scalar assignment 的当前 production path 为：

```text
SourceSyntax.cpp::Parser::statement
  bindingName + '=' + expressionValue
  -> SourceSyntaxNode{SourceSyntaxKind::Assignment}
  -> Analyzer::analyzeNode
  -> Analyzer::analyzeAssignment
     -> analyzeNode(RHS)                         # RHS first
     -> requireUniform
     -> lexicalResolution(... AssignmentTarget)
     -> SourceLexicalResolutionKind::LocalBinding + BindingId
     -> Analyzer::applyCanonicalAssignment
        -> findNamedBindingById(destination BindingId)
        -> destination.fact.identity.exactValue()  # old ValueInstanceId
        -> non-nominal initialized destination
        -> Copy:
           copyAssignOverwritingInitializedDestination
             -> retireOldDestinationForOverwrite
                -> findValueRecordForScalarOverwrite
                   -> findValueRecordLinearForScalarOverwrite
                      -> for ordinal in [0, frame.values.size())
                         if records[ordinal].value == sought: first match
             -> copyAssignIntoUninitialized
                -> same authoritative linear lookup for source ValueInstanceId
             -> fresh ValueInstanceId + ValueRecord delta
           -> appendCopiedValue
           -> destination BindingFact = fresh identity
        -> Move:
           moveAssignOverwritingInitializedDestination
             -> retireOldDestinationForOverwrite          # old destination
             -> moveAssignIntoUninitialized
                -> moveBindingIdentityIntoUninitialized    # source lookup
             -> SAME source ValueInstanceId
             -> retire old cleanup + rehome moved cleanup
           -> updateMovedSource
```

**PROVEN**：exact files/functions/loops：syntax 位于
`lib/DualJ/Source/SourceSyntax.cpp:930-951`；dispatch 位于
`SourceResultProducer.cpp:2975-2981`；RHS/lexical resolution/commit 位于
`SourceResultProducer.cpp:4120-4218`；assignment authority 位于
`SourceResultProducer.cpp:3562-3971`；authoritative loop 位于
`include/DualJ/Semantics/SemanticState.h:255-290`；retirement predicate 位于
`:617-679`；Copy composition 位于 `:691-736`；Move composition 位于
`:749-843`。

## 6. Exact definition of V

**PROVEN**：对 RS-009 的一次 lookup，

```text
V := frame.values.size()
   := lookup 时当前 Frame-owned IndexedValueRegistry 中
      canonical ValueRecord 的数量
```

V 包含当前或历史注册的 scalar temporary、parameter witness、local/call result、
Copy result、aggregate parent 与 aggregate child 的 `ValueRecord`；它不是 live
binding 数、scope 数、cleanup 数或 aggregate graph record 数。

- 增加 V：`IndexedValueRegistry::push_back` 或 `insert(end, range)` 成功提交。
- 减少 V：普通语义没有 element erase；但 representative branch/loop analysis 的
  `restoreConcreteIterationState` 可用旧快照整体替换 registry，丢弃 speculative
  suffix，所以跨 rollback boundary 的 V 可以下降。
- cleanup retirement 不减少 V；它只改变 cleanup obligation active/carrier。
- registry 在两个 restore boundary 之间 append-only；Frame destruction 清空全体。
- ordering 是 canonical publication order，不按 ID 排序；restore 保留快照顺序。

一次 scan 的实际 examined count 是 first match 的 ordinal + 1；worst case V。
ordinary non-self Copy/Move overwrite 各有两个 exact lookup，所以 worst-case 为
`2V` examined per overwrite。

## 7. Current registry structure

**PROVEN**：`Frame::values` 是 `IndexedValueRegistry`，authority records 为
`std::vector<ValueRecord> records_`；已有 production side index
`std::vector<ValueInstanceId> identities_` 仅证明 uniqueness/回答 contains，不能
返回 record ordinal。`ValueRecord = {ValueInstanceId value, SemanticType type,
optional<StorageObjectId> storage}`。

**PROVEN**：mutation API 只有：

- `tryPushBack/push_back`：unique-check 后 canonical append；
- `tryAppend/insert(end, ...)`：batch duplicate/current duplicate 检查后 append；
- owner copy/move assignment：snapshot save/restore；
- 无 exposed mutable iterator/span，无 record overwrite、erase、swap API。

**PROVEN**：`records_` append 可 reallocate；snapshot restore 可替换整个 vector。
因此任何长期保存的 `ValueRecord*` 都不稳定。

## 8. Lookup key

**PROVEN**：key 是旧 destination 或 source `BindingFact.identity.exactValue()`
得到的 **`ValueInstanceId`**，不是 `BindingId`、`Place`、ownership root 或
provenance root。

形式化关系：

```text
LinearLookup(Frame, ValueInstanceId)
    -> optional<(ValueRecord value-copy, registry ordinal)>
```

Frame context 是 key domain 的隐含部分；不同 Frame 可以从数值 1 重新 mint。

## 9. Lookup uniqueness

**PROVEN**：current production registry 的 cardinality 是 zero-or-one；对一个
well-formed initialized current binding，assignment kernel 期望 exactly one。

- 两个 logically distinct ValueInstances 在同一 Frame 不可共享
  `ValueInstanceId`。
- 一个 current registry 中的 `ValueInstanceId` 不可有两个 `ValueRecord`；
  `tryPushBack/tryAppend` fail/abort 防止重复。
- aggregate parent/child 在 `AggregateValueRecord` 中有关系边，但每个 identity
  在 value registry 仍恰好一个 `ValueRecord`，不是多个语义 record。
- registry entry 不会改变它代表的 ID。
- arbitrary span 若有 duplicate，`isValueRegistryWellFormed` 在 lookup 前拒绝。

**PROVEN**：issued ID 不保证有 record（失败 proposal、失败 Copy/staging、rollback
均会留下 hole），所以“每个 issued ID 恰好一个 record”是假；正确不变量是：
current registry 内 ID 唯一，且每个 reachable exact current binding identity 必须
解析到恰好一个 coherent record。

## 10. ValueInstance minting census

**PROVEN**：concrete evaluator 唯一 mint primitive 是
`Analyzer::newValue(Frame&) -> ValueInstanceId{frame.nextValue++}`；下表覆盖所有
transitive call sites。

| Site | Fresh ValueInstance? | New ValueRecord? | Registry mutation | Notes |
|---|---|---|---|---|
| `registerOwnedValue` | YES | YES | `push_back` | literals、binary/temporary、builtin owned call result |
| `instantiateOwnedResult` nominal | YES, recursive | YES per identity | batch append | caller-side aggregate call result |
| `registerParameter` scalar | YES | YES | `push_back` | parameter witness/root |
| `registerParameter` nominal | YES, recursive | YES per identity | batch append | aggregate parameter witness |
| scalar field Copy extraction | YES | YES | `push_back` | fresh terminal Copy |
| aggregate field Copy extraction | YES, recursive | YES per identity | batch append | nested Copy subtree |
| aggregate construction Copy field activation | YES | YES delta | batch append | child/subtree identities |
| aggregate parent proposal/publication | candidate YES | only on publish | `push_back(parentRecord)` | rejected candidate leaves hole |
| builtin result staging Copy | candidate YES | kernel-side staged result authority | no second caller append here | rejected stage leaves hole |
| builtin/aggregate result Move | NO | NO | none | SAME V, carrier changes |
| nominal result Copy | YES, recursive | YES per identity | batch append | fresh graph |
| exact-class assignment/absorption Copy | YES | YES | `appendCopiedValue` | fresh class-carrying record |
| scalar Copy init/overwrite/self-assign | YES | YES | `appendCopiedValue` | fresh destination V |
| scalar Move init/overwrite/self-assign | NO | NO | none | SAME V |
| aggregate Copy assignment | YES, recursive | YES per identity | batch append | fresh parent/children |
| aggregate Move assignment | NO | NO | none | SAME graph/records |
| known-fresh iteration binding | YES | YES | `push_back` | local-root element |

**PROVEN**：`SourceControlFlowAnalysis` 的 abstract `ValueInstanceId` facts 不写入
该 concrete registry，不能与本 census 混为同一个 authority。

## 11. Registry lifecycle

**PROVEN**：`nextValue` 从 1 单调递增，Frame-local，不回退、不复用。snapshot
只保存 `values` 等 concrete state，明确不保存 ID counters；rollback 后先前
消费的 ID 形成 holes。aggregate recursive mint 也共用同一个 counter。

**PROVEN**：publication order 可以与 numerical ID order 不同（nested aggregate
post-order/canonical rotation），故 record ordinal 与 ID 没有 arithmetic
contract。cleanup、provenance 与 aggregate child state 的更新不改 value record。

## 12. Move analysis

**PROVEN**：scalar Move：source record lookup 成功后，source binding 变
Uninitialized/MovedFrom，destination binding 安装同一 `ValueInstanceId`；cleanup
carrier 从 source binding 转给 destination。没有 fresh ID、没有新 record，
registry ordinal 不变。

**PROVEN**：Move self-assignment 用 staging carrier 两次验证同一 record，最终
仍是同一 V/ordinal；whole aggregate Move 也保持 parent、children、graph 与
value records 全部不变，只 rehome external cleanup carrier。未来 index 必须满足：

```text
Move(V) -> same V -> same registry ordinal
```

## 13. Copy analysis

**PROVEN**：scalar Copy 总是通过 `newValue` 创建 fresh V，返回 fresh
`ValueRecord` 并 append；old/new 不合并。Copy self-assignment 同样 fresh。

**PROVEN**：struct Copy 与 nested aggregate Copy 为 parent/每个 child mint fresh
identity，`createdValues` 对每个 fresh identity 恰好一个 record；nested parent
同时出现在 graph parent/owner child edge 时会 deduplicate value-record emission。
每个 fresh V 获得 fresh ordinal/shadow entry。

## 14. Scalar overwrite decomposition

**PROVEN**：顺序为：RHS evaluation → uniform/authority check → lexical
Binding resolution → current destination `BindingFact` → type/mode check → old
record lookup → cleanup retirement validation → source record lookup → Copy
fresh/Move SAME-V transition → binding/cleanup commit → provenance append（Copy）或
source moved-state update（Move）→ diagnostics on failure。

**MEASURED**：RS-009 只等于 exact record scan timer，不等于
`applyCanonicalAssignment` 全计时。Full-KG scalar-overwrite timer 0.972 ms 中
scan 0.829 ms；全部 assignment timer 38.673 ms。aggregate-800 scalar-overwrite
timer 4.648 ms 中 scan 4.278 ms；全部 assignment timer 374.816 ms。历史数字把
粗 assignment timer 当作 RS-009，因而高估两个数量级。

## 15. Aggregate boundary

**PROVEN**：whole aggregate assignment 在 `source.type.asNominal()` 分支提前
处理并返回，不进入本轮 scalar scope。aggregate Copy/Move/retirement 有独立 graph、
child obligation 与 coherence kernels；aggregate Move 内仍存在自己的 span-based
value-record scan，但不属于已测 scalar RS-009，R1 没有扩张目标。

**PROVEN**：field read 可按 terminal mode 创建 scalar/aggregate Copy，或提供
borrowed SAME-V observation；这些操作增加/读取 registry，但 field 本身不是
Binding。nested `FieldPath` 不触发 general field overwrite。

## 16. Field vs Binding boundary

**PROVEN**：parser 的 ordinary assignment target 只接受 Identifier、
MathematicalVariable/Element/IterationReference；`FieldAccess` 不是
`bindingName`/ordinary assignment target。quantity element/iteration mutation 进入
独立 fail-closed unavailable lane。当前没有 general field mutation 语义。

未来 lookup index 只回答 `ValueInstanceId -> ValueRecord ordinal`，不得将 Field
映射成 Binding、不得授予 field mutation/MoveOut 权限。

## 17. Cleanup dependencies

**PROVEN**：record lookup 后只读取 `record.type` 验证 destination/source type。
随后 cleanup 读取/mutate：`CleanupObligation.value`、`scope`、`carrier`
(`BindingId|StagingId`) 与 `active`。Copy-no-cleanup 要求旧 V 没有 obligation；
Move-cleanup 要求恰好 active、carrier 匹配，先 retire old、再 rehome moved V。

**PROVEN**：value registry record 本身从不因 cleanup retirement 删除或修改；
future indexed lookup 若返回同一 ordinal/record，cleanup 行为与 bit/semantic
结果相同。aggregate child cleanup 仅在独立 aggregate lane。

## 18. Provenance dependencies

**PROVEN**：scan 不读 provenance，scan order 不参与 provenance derivation。
Copy append fresh `ValueLifetimeProvenance::localRoot`; parameter/call/aggregate
paths各自建立 frozen root；Move 保持 V，因而不新建/合并 provenance identity。
rollback 将 provenance 与 registry 同快照恢复。

## 19. Diagnostic dependencies

**PROVEN**：one coherent match 继续 success；none/type mismatch/invalid registry
均使 kernel 返回 `nullopt`，上层仍在原 assignment span 发出同一个
`AssignmentTransferUnavailable` 与原消息（例如
`canonical Copy overwrite rejected state`）。理论 multiple 在 arbitrary span 的
well-formedness gate 前置拒绝；production owner 根本不能构造 duplicate。

**PROVEN**：record order没有 first/last-match语义。即使 generic helper 保留
first-match，duplicate 在到达它前已拒绝。R1 shadow mismatch 只在 opt-in research
mode fail-fast；default diagnostics 不变。

## 20. Existing O(V) implementation

**PROVEN**：exact loop 是 `records_[0..V)` canonical-order comparison：

```cpp
for (std::size_t ordinal = 0; ordinal < records.size(); ++ordinal)
  if (records[ordinal].value == sought)
    return {records[ordinal], ordinal};
```

Key comparison是 `ValueInstanceId ==`；结果是 found record value-copy + ordinal，
未找到为 `nullopt`。Copy/Move non-self overwrite 通常执行 old destination 与 source
各一次，即 `O(V) + O(V)`；self Copy 一次；Move self stage/reinstall 两次。

## 21. Instrumentation methodology

**PROVEN**：`DUALJ_PERF_DETAIL=1` 加
`DUALJ_RS009_RESEARCH=1` 才启用；default 不构建 shadow、不读 clock、不写 counters。
收集：overwrite count、lookup count、records examined、mean/max scan、registry
size sum/max、lookup ns、scalar-overwrite ns、role breakdown、5-bucket histogram、
shadow lookup/maintenance ns、found/comparison/mismatch、shadow capacity/population。

**MEASURED**：mandatory attribution n=3 median；trace-off compiler total 为
1 warmup + n=7 median；scaling 每点 n=3 median。详细 tracing 对 Full-KG/
aggregate-800 wall 影响约 +0.3%/+0.2%，但对微型 scalar/heavy workloads 因每次
clock/summary 明显放大；因此 baseline wall 与 attribution total 分列，不以
instrumented micro wall 当正常用户体验。

Histogram：Full-KG 616 lookup 中 6 个在 `(32,128]`，610 个 `>512`；
aggregate-800/scalar-800 的 1598 个 lookup 全部 `>512`。

## 22. Dynamic operation counts

| Workload | Scalar overwrites | Lookups | Records examined | Mean registry / lookup | Max registry |
|---|---:|---:|---:|---:|---:|
| Full-KG | 308 | 616 | 2,768,017 | 4,531.1 | 5,291 |
| aggregate-800 | 799 | 1,598 | 15,980,000 | 10,001.0 | 11,198 |
| heat 24x24 | 0 | 0 | 0 | 0 | 0 |
| heat Neumann 24x24 zero-step | 0 | 0 | 0 | 0 | 0 |
| scalar-call-800 | 799 | 1,598 | 5,112,801 | 3,200.0 | 3,998 |
| assignment-heavy | 2,000 | 4,000 | 16,012,000 | 4,004.0 | 6,003 |
| low-V | 20 | 40 | 940 | 23.5 | 43 |

## 23. Full-KG cost attribution

**MEASURED**：trace-off compiler wall 277.23 ms；paired attribution total
278.10 ms；scan 0.829 ms；scalar-overwrite assignment 0.972 ms；all assignment
38.673 ms。scan 是 scalar-overwrite assignment 的 85.3%、paired compiler 的
0.30%、all assignment 的 2.14%。shadow lookup 0.016 ms，shadow maintenance
0.411 ms。

## 24. aggregate-800 cost attribution

**MEASURED**：trace-off compiler wall 820.82 ms；paired attribution total
822.24 ms；scan 4.278 ms；scalar-overwrite assignment 4.648 ms；all assignment
374.816 ms。scan 是 scalar-overwrite assignment 的 92.0%、paired compiler 的
0.52%、all assignment 的 1.14%。shadow lookup 0.043 ms，maintenance 0.391 ms。

## 25. heat/heatmap cost attribution

**MEASURED**：`heat_zero_step_scalar_24x24.duj` trace-off compiler wall
40.57 ms（paired 41.08 ms）；scalar overwrites 0，RS-009 lookups 0，records
scanned 0，scan time 0，compiler fraction 0%，predicted saving 0。

**MEASURED**：第二个 workload
`heat_equation_2d_neumann_scalar24x24_zero_step.duj` wall 36.64 ms（paired
36.48 ms），同样 0/0/0/0。两者有大量 declarations/assignment syntax，但没有
对 initialized scalar binding 的 relevant overwrite。

**PROVEN**：本轮只运行 `dualj check`，未运行 numerical solver；数值执行时间
为 **N/A / 未测**，不能归因给 RS-009。

## 26. Scalar control

**MEASURED**：scalar-call-800 trace-off wall 18.38 ms；scan 1.459 ms，
scalar-overwrite assignment 1.805 ms，all assignment 2.522 ms；scan/overwrite
80.8%。paired detail total 26.06 ms 受 research per-event clocks/emit 放大，不能
用来宣称 default regression。

low-V control：20 overwrites、40 lookups、940 examined、scan 1.836 µs；
trace-off wall 0.272 ms。

## 27. Assignment-heavy workload

**MEASURED**：`assignment_heavy_a2000_p1000.duj` 有 2,000 overwrites、
4,000 lookups、16,012,000 examined、max V=6,003；scan 5.499 ms，
scalar-overwrite assignment 6.494 ms，trace-off wall 29.04 ms。它证明形态可被
放大，但 2,000 次 overwrite/16M compare 的 gross ceiling 仍只有约 5.5 ms。

## 28. Scaling experiment

生成器固定 seed 7509。padding 与 A 分别变化；报告 actual examined/max V，
不把 source 参数名误称为精确 registry size。

| A | padding | lookups | examined | max V | scan median ms |
|---:|---:|---:|---:|---:|---:|
| 800 | 10 | 1,600 | 1,317,580 | 1,623 | 0.396 |
| 800 | 50 | 1,600 | 1,445,500 | 1,703 | 0.442 |
| 800 | 100 | 1,600 | 1,605,400 | 1,803 | 0.489 |
| 800 | 250 | 1,600 | 2,085,100 | 2,103 | 0.580 |
| 800 | 500 | 1,600 | 2,884,600 | 2,603 | 0.781 |
| 800 | 1,000 | 1,600 | 4,483,600 | 3,603 | 1.296 |
| 50 | 100 | 100 | 25,150 | 303 | 0.009 |
| 100 | 100 | 200 | 60,500 | 403 | 0.020 |
| 250 | 100 | 500 | 226,550 | 703 | 0.068 |
| 500 | 100 | 1,000 | 703,300 | 1,203 | 0.207 |
| 1,000 | 100 | 2,000 | 2,406,800 | 2,203 | 0.668 |

**MEASURED**：fixed-A800 regression `lookup_ns ~ records_examined`：slope
0.278 ns/record、`R²=0.993193`；fixed-padding100：0.283 ns/record、
`R²=0.996724`。这确认 empirical `T_scan ~ A*V`，但不是经济 GO。

## 29. Shadow index

**PROVEN**：R1 shadow 是 `researchOrdinalByValue_[raw ID] -> ordinal`，
`max(size_t)` 表示 hole。只在 research env 下由 registry 的 centralized
`push_back/tryAppend` 更新；snapshot copy/move/restore 自动携带 table。

权威流程严格是：先 linear scan 得到 `linear`，再独立 dense lookup 得到
`shadow`，比较 found/ordinal（ordinal 又验证 record identity），最后返回
**linear record copy**。shadow 从不进入 semantic mutation。

## 30. Linear == indexed evidence

**MEASURED**：mandatory 3-run protocols 23,556 comparisons，scaling 3-run
52,320，corpus 1,266，合计至少 **77,142**，mismatch 0。另有 smoke/sample
比较未计入该下限。

**MEASURED**：61 个 `check-dualj-*` 与 standalone lit 在 research mismatch
立即 `abort()` 的 fail-fast 模式下完成，未触发 mismatch。所需 invariant：

```text
LinearLookup(key).found    == ShadowLookup(key).found
LinearLookup(key).ordinal  == ShadowLookup(key).ordinal
records[ordinal].value     == key
```

## 31. Generated corpus

**MEASURED**：`tools/dualj_f7_5_rs009_research.py`，seed 7509，生成 340 个
SHA-256 manifest-backed programs：80 scalar、60 branch、50 loop、40 nested call、
40 aggregate Copy（含 nested）、20 scalar Move、10 aggregate Move、10 consume
syntax/invalid external path、20 early return、10 invalid assignment。

320 个 expected-valid check OK；20 个 expected-invalid 以 deterministic diagnostics
拒绝；633 overwrites、1,266 lookups/comparisons、0 mismatch。consume 的 production
contract authority 另由全回归现有 declared-contract tests 覆盖；生成的 CLI case
刻意覆盖 unresolved external invalid path，不伪造 Consume contract。

## 32. Candidate index comparison

| Candidate | Correctness / invalidation | Complexity | Memory/cache | Determinism / burden | Verdict |
|---|---|---|---|---|---|
| A. sorted vector `(ValueInstanceId, ordinal)` | safe, no pointers; centralized append/restore | lookup O(log V), insertion/merge O(V) | compact ~16V, good locality | deterministic, moderate | viable fallback |
| B. dense table indexed by ID | safe with hole sentinel; snapshot-safe | lookup O(1), append amortized O(1) | ~8·(maxID+1), best locality | deterministic, simplest lookup | safest technical candidate |
| C. `unordered_map<ID, ordinal>` | safe ordinals; rehash internal only | expected O(1) | nodes+buckets, poor locality | lookup deterministic result but allocator/hash burden | inferior here |
| D. ordered map | safe ordinals | O(log V) insert/lookup | ~48–64 bytes/node | deterministic, high pointer chasing | inferior to A |
| E. `ID -> ValueRecord*` | **unsafe** on vector realloc/restore | O(1) | 8 bytes/key | pointer invalidation proof fails | reject |
| F. binding -> V -> ordinal chain | binding may unbind/move; temps/children lack Binding | chain O(1) only with B/C | extra tables | scattered updates, conflates identities | reject |

**INFERENCE**：技术排名 B > A > C > D > F > E；经济结论仍 NO-GO，故不应
仅因 B 技术最安全就启动 production implementation。

## 33. Dense-ID proof/disproof

**PROVEN**：IDs 在 Frame 内 monotonic、never reused、registry identities unique；
但失败 mint 与 snapshot rollback 形成 holes，nested publication order 也可与 ID
order不同。因此：

```text
ordinal = ValueInstanceId - constant   # DISPROVEN
```

带 sentinel 的 dense table 可正确表示 zero/one record；不能把 numerical
correspondence 当语义 contract。跨 Frame 同 raw ID 可重复，所以 table 必须
Frame-owned。

## 34. Invalidation model

对 viable derived index：

- creation：随空 `IndexedValueRegistry` 建立；
- insertion：只在 `tryPushBack/tryAppend` 成功后写 `ID -> new ordinal`；
- record mutation：当前不存在；
- element erase：当前不存在；
- rollback/invalidation：registry snapshot copy/move/restore 连同 index 原子替换；
- vector reallocation：ordinal 不失效；
- destruction：随 Frame/registry 销毁。

**PROVEN**：源层 publication call sites 虽多，但 registry mutation API 已集中，
未来若维护 index 不应在每个 mint site 手写同步。

## 35. Memory model

公式：A 约 `capacity * (sizeof(ValueInstanceId)+sizeof(ordinal))`；B 为
`capacity * sizeof(ordinal)`；C 约 nodes 24–40 bytes + key/value 16 bytes +
buckets约 `8/lf` bytes/entry；D 常见约 48–64 bytes/node（均为估计，不冒充 RSS）。

**MEASURED**：R1 B-shadow 的最大 capacity：Full-KG 25,458 entries，按 8-byte
ordinal 约 198.9 KiB；aggregate-800 16,384 entries，128 KiB；heat 即使 0 lookup
也维护到 8,192 entries，64 KiB。这说明无 lookup 的 workload 仍付内存/维护成本。

**INFERENCE**：对 Full-KG 当前 V≈5,291，A 的 16V logical payload 约 82.7 KiB；
C 粗估约 210–300 KiB，D 约 248–331 KiB。B locality 最好但受 max issued ID/hole
密度影响。

## 36. Future VERIFY design

若未来因新证据重开（本 Gate 不建议）：

```text
NORMAL:    dense ordinal lookup -> registry[ordinal]
REFERENCE: canonical linear lookup
VERIFY:    indexed lookup + independent linear lookup
           assert same found, ordinal, ValueInstanceId, type, storage
```

registry 永远是 authority；index disagreement 必须 fail-fast。REFERENCE/VERIFY
只改变 lookup strategy/oracle，不改变 assignment/cleanup/provenance diagnostics。

## 37. Conservative/plausible/optimistic savings

Full-KG 以 measured gross scan 0.829 ms 为绝对 ceiling：

- **conservative**：约 0.2 ms net（计入 index lookup、maintenance、cache/snapshot
  copy overhead）；
- **plausible**：`0.829 - 0.016 - 0.411 = 0.402 ms`；
- **optimistic**：约 0.81 ms（几乎只扣 indexed lookup，忽略 maintenance；不是
  production promise）。

aggregate-800 plausible：`4.278 - 0.043 - 0.391 = 3.844 ms`；assignment-heavy
plausible：`5.499 - 0.113 - 0.152 = 5.234 ms`。maintenance timer 含 per-insertion
clock，因此是 research upper-cost indicator；即使乐观忽略它，Full-KG 也 <1 ms。

## 38. Heatmap compilation verdict

**MEASURED — NO.** 两个 heat/heatmap-style 24x24 compiler workloads 的
RS-009 scalar overwrite lookup 都为 0；F7-5R2 不会 materially 加速其 compilation。
这不是 numerical execution 结论；solver runtime 未运行、未优化。

## 39. GO / NO-GO

**NO-GO TO F7-5R2.** A–G semantic/safety 条件均可满足，shadow mismatch 0，
scaling 也证明 O(A·V)；但 economic condition I 失败：Full-KG plausible net
约 0.40 ms（<10 ms），heat 0，aggregate-heavy net约 3.84 ms，最大刻意 case
约 5.23 ms，未形成 major scaling pathology。implementation/memory/maintenance
复杂度超过当前收益。

## 40. Recommended F7-5R2 architecture

**NO PRODUCTION F7-5R2 SHOULD BE STARTED.** 若未来 workload/规模变化导致本结论
被新 Gate 重开，唯一建议形态是：在 `IndexedValueRegistry` 内 centralized
维护 Frame-owned dense `ValueInstanceId -> ordinal` table，hole sentinel，所有
semantic state 仍读取 `records_[ordinal]`，禁止 raw pointers、禁止 arithmetic
ordinal、禁止 index 成为 ownership/cleanup/provenance authority。

## 41. Exactly one next Gate

**INFERENCE — exactly one:** `F7-6R0 — remaining frontend hotspot
reprioritization research`。目标是基于 post-F7-4 DEFAULT/AUTO 的 exact timers
重新排序剩余 frontend candidates；不启动 F7-5R2，不把 RS-009 粗 assignment
计时重新包装成机会。

## 42. Explicit non-actions

未实现 production indexed lookup；未替换 authoritative linear scan；未改变
ValueInstance minting、Binding/Place、Move/Copy、cleanup、provenance、aggregate、
diagnostic 或 field mutation semantics；未优化 QV/flow；未建 persistent cache；
未做 HPC/Array/SIMD/GPU；未运行或优化 heat numerical execution；未修改 F7-4
promotion；未开始 F7-5R2；未 push。

## 43. Final status

**COMPLETE / NO-GO.** 61/61 `check-dualj-*` green；standalone lit：60
discovered、56 passed、4 unsupported、0 failed；generated corpus 340 programs；
primary recorded shadow comparisons ≥77,142、mismatch 0；protected WIP 95/95
SHA-256 unchanged。

直接问题答案：

1. 精确线性搜索：当前 Frame `IndexedValueRegistry::records_` 的 canonical
   `ValueRecord` 序列。
2. V：lookup 时 `frame.values.size()`，不是 live binding/cleanup 数。
3. key：Frame-local `ValueInstanceId`。
4. uniqueness：current registry 内唯一；issued IDs 可有 zero-record holes，跨
   Frame raw ID 可重复。
5. 无 raw pointer 可维护吗：YES，保存 stable ordinal。
6. shadow 曾不同意 linear 吗：NO，0 mismatch。
7. 当前 Full-KG RS-009：0.829 ms。
8. 当前 aggregate-800 RS-009：4.278 ms。
9. 当前 heat/heatmap compiler RS-009：0 ms。
10. F7-5R2 会 materially 加速 heat/heatmap compilation 吗：NO。
11. safest candidate：Frame-owned dense ID-to-ordinal table with hole sentinel。
12. 决策：**NO-GO TO F7-5R2**。
