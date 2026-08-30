# DualJ F7-8R1：Aggregate Copy Entry 四级重验证研究

状态词严格使用 `PROVEN`、`MEASURED`、`INFERENCE`、`HYPOTHESIS`、`UNKNOWN`。本文只冻结研究结论；CURRENT 四个 validator 仍是语义 oracle，本文没有实现 validator skip、certificate、cache 或默认快路径。

## 1. Executive conclusion

**PROVEN — GO。** 对一个精确而狭窄的输入类，可以在不重做全局扫描的前提下导出 QV-011 的四个命题：该输入必须是同一 `Frame`/registry owner 在同一 generation 下、绑定同一已完成 nominal formation 且之后冻结的 `SourceProgramTypeContext`，并且从空世界开始只经 canonical validated construction/publication/Copy transition 产生。canonical Copy 从这样的 Valid source 生成 fresh `ValueInstanceId` 树，保持 authority、topology、type、value 四命题；任意 public/standalone、cross-authority、stale、部分构造或来源不明输入都必须 fail closed 到 CURRENT 全量链。

**MEASURED。** opt-in shadow 没有替代生产判定：Full 196/196、aggregate-800 801/801、kg26x8 3332/3332 个 QV-011 调用可识别，合计 17,316 次生产四-bit oracle 比较，0 mismatch；focused valid case 再增加 4 次，合计 17,320 次。六个 focused negative case 均无 witness、均 fallback。生产来源几乎全部是 declaration initialization，少量 result return；没有 assignment、construction field 或 field extraction 命中这三个样本。

**INFERENCE。** 最佳 R2 形状不是每 aggregate/ValueRecord 的 certificate，而是 `Frame` 私有、generation-bound 的 aggregate-world tri-state/witness。eligible 时一次 O(1) provenance check 可覆盖四个命题；任何不完整证明使状态回到 `Unknown` 并运行原链。预计 Full 可省 37–38 ms，aggregate-800 可省 390–400 ms，kg 总观察可省 6.35–6.50 s；aggregate-800 未来 wall 约 595–605 ms。QV-011 仍为 rank #1。

## 2. Git truth

**PROVEN。** 开工时：

- branch：`feat/dualj-0.0.3`
- HEAD：`e1658bf959022af199f1e7999cb03c64cf7b4c31`
- subject：`F7-8R0: reprofile post-project frontend hotspots`

三项均与 Gate 预期完全一致。没有 push、rebase、stash、clean、reset、amend 或工作树整体恢复。

## 3. Frozen R0 basis

**MEASURED（冻结 R0）。** DEFAULT trace-off wall：Full 338.747 ms、aggregate-800 995.199 ms、fdtd 131.429 ms、branch800 279.828 ms。QV-011 四级成本：

| workload | authority | topology | type | value | sum |
|---|---:|---:|---:|---:|---:|
| Full | 4.812 ms | 6.084 ms | 6.133 ms | 22.171 ms | 39.200 ms |
| aggregate-800 | 42.078 ms | 66.524 ms | 92.943 ms | 205.482 ms | 407.026 ms |
| kg26x8, n=1 exploratory | 796.434 ms | 1037.810 ms | 1214.854 ms | 3573.780 ms | 6622.878 ms |

aggregate ladder `N=50/100/200/400/800` 为 1.438/6.611/25.766/103.460/420.195 ms，log-log slope 2.03490，`R²=0.99964`；value-only slope 2.01601。R0 的 32–35 ms、340–370 ms、5.7–6.1 s 是 proof 前经济估计，不是承诺。

## 4. Safety/WIP

**PROVEN。** 开工前未跟踪 WIP 很大且属于用户。只读救援位于 `/home/mingqi-zhang/dev/tmp/dualj-f7-8r1-20260830-144310`，包含 branch/HEAD/parent/status/log/worktree、tracked diff、NUL-safe untracked 路径与 SHA-256 manifest，以及只读 `protected-wip.tar` 和校验文件。tar 校验通过；研究修改前以同格式重算未跟踪 SHA-256 manifest 并 `cmp`，结果为 0。本文和五个 instrumentation/test 修改之外，没有修改受保护文件。

## 5. QV-011 call graph

**PROVEN。** CURRENT 精确入口为：

```text
SourceResultProducer semantic operation
  -> source::copyAggregateValue(context, values, graph, source)
       -> isAggregateRegistryAuthoritativelyConsistent(context, graph)
       -> semantics::detail::copyAggregateValue(values, graph, source)
            -> isAggregateRegistryWellFormed(graph)
            -> isAggregateRegistryTypeCoherent(graph)
            -> isAggregateValueRegistryCoherent(values, graph)
            -> recursive canonical copy into fresh delta
```

production top-level sites 是 `SourceResultProducer.cpp` 的 field extraction（约 1825）、construction nominal field Copy（约 2184，经 `copyPrepareAndActivateNextAggregateFieldKernel`）、result return（约 2917）和 `applyCanonicalAssignment` 的 aggregate Copy（约 3922）。嵌套 aggregate Copy 是一次调用内部递归，不会为每个 nested child 重入四级链。

## 6. Call-site taxonomy

**PROVEN。** taxonomy：

| caller | semantic operation | Copy kind | construction origin | expected frequency |
|---|---|---|---|---:|
| `applyCanonicalAssignment` | ordinary assignment | whole aggregate Copy | assignment | program-dependent |
| `applyCanonicalAssignment` | variable declaration initialization | whole aggregate Copy | declaration initialization | aggregate campaign dominant |
| field extraction path | owned nominal field extraction | nested subtree Copy | field extraction | sparse |
| construction kernel | nominal RHS into aggregate field | nested subtree Copy | construction field | sparse |
| result return path | nominal function result transport | whole aggregate Copy | result return | small |
| recursive detail helper | nested children | internal recursive Copy | inherits one top-level call | no extra QV-011 |
| public `source::copyAggregateValue` | arbitrary caller-built spans | standalone Copy | standalone/other | not a production `Frame` guarantee |
| tests/internal utility | malformed/constructed spans | oracle exercise | standalone/other | test-only |

参数传递和 call-result instantiation 使用 `instantiateAggregateResultValue`，不是 QV-011 Copy。Move 使用另一组 validator。promotion artifact 不复用为 Copy source；kg budget miss 触发一次 production Analyzer replay，因此 counters 覆盖 contract execution 加一次 replay。

## 7. Exact authority predicate

**PROVEN。** 令 `C` 为精确 `SourceProgramTypeContext`，`G` 为 `AggregateValueRecord` span：

```text
AuthorityValid(C,G) :=
  forall r in G,
    exists finalized descriptor d in C.nominalTypes
      d.instance == r.type.asNominal()
    and schema_C(d) exists
    and |schema_C(d)| == |r.children|
    and forall declaration-order i,
      r.children[i].field     == schema_C(d)[i].field
      r.children[i].type      == schema_C(d)[i].type
      r.children[i].semantics == schema_C(d)[i].semantics
```

`schema_C` 对每个 declared field 调用 `C.typeSemantics(field.type)`。空 graph 为 true。false 表示至少一个 root 不是该 context 的 finalized nominal，字段数/顺序/`FieldId`/type/`TypeSemantics` 不同，或 field type semantics 不可解析。它不检查 ValueRecord 存在、graph 唯一性/环，也不比较 arena 或 registry owner。

## 8. Exact topology predicate

**PROVEN。** `TopologyValid(G)` 精确要求：所有 aggregate parent `ValueInstanceId` 全局唯一；每条 record 内 child 不等于 parent、`FieldId` 不重复、child value 不重复；任一 child value 在所有 parent 间最多有一个 owner；沿“当前 aggregate parent 被哪个 record 当 child 拥有”的 owner 链无环。

它不要求 child 有 ValueRecord，不要求 nominal child 有 aggregate record，不拒绝 orphan ValueRecord，不规定 registry 顺序，不要求单一 root，也不解释 `FieldPath`。wrong field declaration/order由 authority 捕获；缺 nominal child aggregate record由 type 捕获。

## 9. Exact type predicate

**PROVEN。** `TypeValid(G)` 要求每个 aggregate record root type 是 nominal；对每个 child：若 child type nominal，则 `G` 中必须存在以该 child value 为 parent 的 aggregate record，且其 root type 等于 child type；若 child type builtin，则不得存在这样的 aggregate record。实现用按 `(parent,input-index)` 排序的索引，保留 malformed duplicate-parent 世界的“首个 input record”语义。

它不比较 declared schema/field order/`TypeSemantics`，也不要求对应 ValueRecord 存在。ownership、capability、cleanup、active/publication 状态不在命题内。

## 10. Exact value predicate

**PROVEN。** `ValueValid(V,G)` 首先要求所有 `ValueRecord.value` 唯一；然后对 `G` 中每个 aggregate parent 和每个 child，`V` 中必须恰有一个相同 `ValueInstanceId` 的 ValueRecord，且 `ValueRecord.type` 与 graph carrier type 完全相等。

它扫描整个 ValueRecord world，但不遍历存储对象，不检查 allocation/noalias、ownership relations、provenance、cleanup obligation、active/complete/publication state 或 scalar payload facts。独立负例已证明 `authority=true, topology=true, type=true, value=false`：缺 parent/child ValueRecord、重复 ValueRecord、或 ValueRecord type 错误。

## 11. Validator ordering

**PROVEN。** CURRENT 顺序固定为 authority → topology → type → value。四个 standalone bool validator 各自在任意 span 上建立自身前提；later validator 不在语义上假定 earlier success。因此顺序不是内存安全依赖，而是：source boundary 先 fail-closed 拒绝错误 authority/schema；随后保留既有 short-circuit；便宜/结构性检查通常先于最大 value join；内部 first-failure/timing 可观测性保持稳定。生产对失败只返回 `nullopt`，最终用户 diagnostic 是 generic，仍不能在 R1 重排。

## 12. Authority identity/revision

**PROVEN。** nominal identity 来自 process-unique、无复用的 `TypeUniverse` allocation，并携带 `TypeUniverseId` domain；原始 nominal ID 不能脱离 owner/domain解释。`SourceProgramTypeContext` 不可 copy/move，nominal formation 是 one-shot，finalized descriptors 在 CURRENT pipeline 后只读。没有 CURRENT API 在同一 context lifetime 内替换 finalized schema。

**INFERENCE。** `TypeUniverseId` 单独不是 revision。可复用性的完整 authority 坐标必须含精确 context lifetime（或其 immutable aggregate-authority snapshot）及其 TypeUniverse domain，并只在 nominal formation 成功/冻结后建立。若未来允许 schema 在身份不变时变化，witness 必须额外绑定 authority generation；R2 不得假造不存在的 revision。

## 13. Topology invariants

**PROVEN。** parent existence 是“每个 graph record 自己定义一个 parent”，而不是要求 parent 被另一个节点引用；child existence 属于 value/type。cross-parent aliasing 被单-owner拒绝；cycles 被 owner-chain拒绝；siblings 的 field 和 child value 唯一；root 数量与 ordering 不受限制。nested consistency 分为 topology 的无环/单-owner和 type 的 nominal child record matching。malformed `FieldPath` 不是 registry validator 输入。

当前 fast body 的显式成本：parent sort `O(A log A)`；每 record sibling pair work `O(Σk_r²)`；child-owner sort `O(E log E)`；每 aggregate parent owner lookup `O(A log E)`；color/owner walk `O(A)`。

## 14. Type invariants

**PROVEN。** graph carrier 的 aggregate/builtin kind 与 nested aggregate record存在性一致，nested nominal identity相等；root 必须 nominal。field declaration order、field type 和 frozen `TypeSemantics` 由 authority 而不是 type validator 建立。会使 type predicate 失效的事件包括 record root 改 builtin、child type kind/type 改变、nominal child record增删/改 type、builtin child ID 变成 aggregate parent；单纯 cleanup/provenance/ownership变化不会。

## 15. Value invariants

**PROVEN。** value predicate 是 carrier-to-ValueRecord 的全世界 total join：ValueRecord ID unique，并覆盖所有 graph parent/children且 type一致。额外 scalar-only/orphan ValueRecord 可存在，只要 ID 唯一；这说明“orphan ValueRecord”不是该 validator 缺陷。dominant work 是对 `V` 排序并为 `A+E` carriers 查询。

## 16. Current complexity model

**PROVEN。** 令 `A=|G|`，`E=Σ children`，`V=|values|`，`D_c` 为 context descriptors 数，`F=E` 为本 graph schema fields：

```text
T_authority = O(A*D_c + E*D_c + E)   // current linear descriptor/type lookup
T_topology  = O(A log A + Σ k_r² + E log E + A log E + A)
T_type      = O(A log A + E log A)
T_value     = O(V log V + (A+E) log V)
T_QV011     = sum of the four, subject to short-circuit
```

`D_c` 在 v0 context vectors 上体现线性 lookup；这不是宣称所有未来实现的紧 bound。value 在三个 benchmark 均最大：Full 22.171 ms、aggregate 205.482 ms、kg 3573.780 ms。

## 17. Aggregate quadratic mechanism

**PROVEN + MEASURED。** 第 `i` 次 declaration Copy 看见累积世界：`V_i=v0+αi`、`A_i=a0+βi`、`E_i=e0+γi`，共有 `C=N` 次：

```text
T_campaign(N) = Σ(i=1..N) [
  T_authority(A_i,E_i,D_c) + T_topology(A_i,E_i)
  + T_type(A_i,E_i) + T_value(V_i,A_i,E_i)]

Σ V_i log V_i ~= (α/2) N² log N + lower-order terms
```

有限 ladder 上 log 因子和其他 join 使 slope 略高于 2，观测为 2.03490；value-only 2.01601 与方程一致。结论只针对 QV-011 campaign，不声称 whole compiler 是 `O(N²)` 或未来 whole compile 成 `O(N)`。

## 18. Construction-path census

**PROVEN。** production `Frame` 的 `IndexedValueRegistry` 私有 append、用 index 即时拒绝 duplicate Value ID；aggregate graph 是 TU-private `Frame` vector，CURRENT 只 append canonical delta 或进行完整 snapshot restore。路径分类：

- scalar creation：unique ValueRecord append；不改变 graph。
- aggregate result/parameter instantiation：递归构建完整 delta，对 merged values/graph 运行 topology/type/value/authority 后 all-or-none append。
- aggregate construction：children 先成为 complete graph/value entries；parent 在 `Constructing -> CompleteUnpublished` 验证 prospective world，publication 再验证并发出单一 atomic delta。
- canonical Copy：验证 source world，递归 mint fresh parent/child IDs，复制 exact carrier metadata，发出 complete delta。
- Move：同一 ValueInstance，独立 validator cluster，不进入 QV-011。
- assignment/declaration/result/field Copy：使用上述 canonical Copy delta 后同步 append。
- cleanup/provenance/ownership/binding transition：不改四个命题读取的字段。
- save/restore：完整复制/恢复 values 与 graph；future evidence 必须一同精确恢复或变 Unknown。
- public/tests：可手工构造任意 span，不具备 construction authority。

## 19. Publication boundary

**PROVEN。** struct v0 parent 依次经历 `Constructing -> CompleteUnpublished -> Published`。parent 的 `CompleteUnpublished` construction state 不在 registry 中；`publishAggregateConstruction` 成功并由 caller all-or-none append 后才有 parent graph/value record。QV-011 在正常 assignment/result/field source 上看到的是完整 registry records。

细微例外：正在构造 parent 之前，已经 canonical Copy/instantiate 的 nominal child 可以作为完整、有效 graph subtree 存在于 Frame，虽尚未被 eventual parent 拥有；失败 cleanup 不改变这四个结构命题。因此“所有 QV-011 inputs 都是完整 records”是 PROVEN，“所有 records 都已经是某个 parent 的最终 Published 后代”不是必要条件。witness 可在 validated atomic append 成功时更新，不能给 partial parent 加 Valid。

## 20. Mutability census

**PROVEN。** 逐字段 census：

| object/field | CURRENT classification | predicate relevance |
|---|---|---|
| `ValueRecord.value` | immutable after append | value uniqueness/join key |
| `ValueRecord.type` | immutable after append | value carrier equality |
| `ValueRecord.storage` | mutable bookkeeping/ownership state | none of four |
| `AggregateValueRecord.value` | immutable after append | topology/type/value parent key |
| `AggregateValueRecord.type` | immutable after append | all except topology |
| `children[].field` | immutable after append | authority + sibling topology uniqueness |
| `children[].value` | immutable after append | topology/type/value |
| `children[].type` | immutable after append | authority/type/value |
| `children[].semantics` | immutable after append | authority only |
| `IndexedValueRegistry.records_` | private append-only | value world |
| `IndexedValueRegistry.index_` | derived bookkeeping | enforces unique append; not oracle input |
| `Frame.aggregateGraph` | TU-private append/snapshot restore discipline | all four; raw vector representation is mutable |
| cleanup/provenance/ownership/bindings | mutable semantic/bookkeeping state | none of four |
| finalized nominal descriptor instance/fields | immutable after one-shot formation | authority |

production append 后没有 relevant element mutation path。`IndexedValueRegistry` 的 index 是 derived bookkeeping，append-only；cleanup/provenance/ownership/binding storage 虽可变但不被四个 predicates 读取。`SourceProgramTypeContext` finalized nominal descriptors 在 formation 后只读。

**UNKNOWN/风险边界。** C++ record/vector 类型本身 publicly mutable，public helper 接受 caller spans；`Frame.aggregateGraph` 的表示仍是 raw mutable vector，只因 TU-private production code discipline 才无 mutation path。R2 必须把所有 predicate-relevant mutation 收口到私有 helper/generation 更新；不能仅凭类型系统声称不可变。

## 21. Invalidation matrix

**PROVEN（CURRENT 路径）/INFERENCE（future evidence action）。** `INVALIDATES` 指旧 Valid evidence 不再可用，不等于新世界必然 invalid。

| mutation/event | authority | topology | type | value |
|---|---|---|---|---|
| canonical empty world | PRESERVES | PRESERVES | PRESERVES | PRESERVES |
| unique scalar ValueRecord append | PRESERVES | PRESERVES | PRESERVES | PRESERVES |
| arbitrary ValueRecord append | PRESERVES | PRESERVES | PRESERVES | REQUIRES LOCAL RECHECK |
| erase/replace ValueRecord | PRESERVES | PRESERVES | PRESERVES | INVALIDATES |
| validated aggregate instantiation delta | PRESERVES | PRESERVES | PRESERVES | PRESERVES |
| validated child aggregate Copy delta | PRESERVES | PRESERVES | PRESERVES | PRESERVES |
| atomic parent publication delta | PRESERVES | PRESERVES | PRESERVES | PRESERVES |
| validated assignment/result/field Copy delta | PRESERVES | PRESERVES | PRESERVES | PRESERVES |
| arbitrary graph record append | REQUIRES LOCAL RECHECK | REQUIRES LOCAL RECHECK | REQUIRES LOCAL RECHECK | REQUIRES LOCAL RECHECK |
| graph record erase/replace | INVALIDATES | INVALIDATES | INVALIDATES | INVALIDATES |
| mutate parent/child ID | PRESERVES | INVALIDATES | REQUIRES LOCAL RECHECK | INVALIDATES |
| mutate root/child type | INVALIDATES | PRESERVES | INVALIDATES | INVALIDATES |
| mutate field/order/`TypeSemantics` | INVALIDATES | REQUIRES LOCAL RECHECK | PRESERVES | PRESERVES |
| canonical Move / binding ownership change | PRESERVES | PRESERVES | PRESERVES | PRESERVES |
| provenance/cleanup/storage transition | PRESERVES | PRESERVES | PRESERVES | PRESERVES |
| exact snapshot save + evidence copy | PRESERVES | PRESERVES | PRESERVES | PRESERVES |
| restore without matching evidence | UNKNOWN | UNKNOWN | UNKNOWN | UNKNOWN |
| context/schema replacement after witness | INVALIDATES | PRESERVES | PRESERVES | PRESERVES |
| copied registry under new owner/no provenance | UNKNOWN | UNKNOWN | UNKNOWN | UNKNOWN |
| public/test manual assembly | UNKNOWN | UNKNOWN | UNKNOWN | UNKNOWN |

## 22. Copy semantics boundary

**PROVEN。** `Copy -> fresh ValueInstance` 保持。QV-011 只证明 source world 的 logical carrier registry 有效；它不证明或要求物理 allocation、storage disjoint、noalias。canonical Copy 为每个 logical parent/child mint fresh `ValueInstanceId`，但不同 ValueInstance 仍不推出不同 storage。future witness 只允许避免 source registry 重验证，不允许复用 source ValueInstance 或改变 copied output construction。

## 23. Move semantics boundary

**PROVEN — OUT OF SCOPE。** Move 保持同一个 `ValueInstance`，`moveAggregateValue` 运行独立 topology/type/value 等检查并执行所有权/cleanup规则；它不经过 source QV-011 的四个 timer/入口。Move 后 graph/value carrier 不变，因此对已有 witness 是结构 PRESERVES，但 R2 不得借本 Gate 改 Move validator。

## 24. Struct-v0 boundary

**PROVEN。** 证明保持 nominal struct identity、declaration-order RHS evaluation、atomic parent publication、parent/child ValueRecord graph、whole Copy/Move、nested `FieldPath` read、nominal params/results、consuming params/calls。field mutation、field MoveOut、methods、general consume expr、generics、layout/ABI、policy ownership 都是 deferred；它们不是本证明假设，未来引入时必须显式使 witness `Unknown` 或扩展 transition proof。

## 25. Construction proof coverage

**PROVEN。** 对 CURRENT authority-controlled construction classes，四项均为 A（fully proven at construction），但建立点不同：

| predicate | establishment point |
|---|---|
| authority | source instantiation/publication wrapper 对 merged/prospective graph 的 context schema check；Copy source check + exact schema clone |
| topology | instantiation merged check；construction finalization/publication prospective check；Copy fresh disjoint tree law |
| type | 同一 merged/prospective check；Copy exact carrier type clone与完整 nested delta |
| value | 同一 merged/prospective check；`IndexedValueRegistry` uniqueness + Copy 每个 fresh carrier 恰好一个 ValueRecord |

这不推广到 public arbitrary span。CURRENT construction 重复扫描本身提供 oracle 事实；R2 的任务是把每个建立点转成局部 transition proof，而不是把“canonical”当魔法标签。

## 26. Local-vs-global proof

**PROVEN。** 若旧世界四项 Valid，新 delta 满足：所有新 Value ID 与旧/新间 disjoint；每个新 graph parent唯一；每 child 单 owner且 fresh；delta 内无环；root/child schema 来自同一 frozen context；nominal child record在 delta中完整；每 carrier 在 delta有唯一同型 ValueRecord，则 union 仍四项 Valid。局部检查可以由 allocator/index、descriptor-derived construction和canonical recursive builder共同建立，无需重扫旧世界。

关键是“fresh/disjoint”必须由 owner-bound ID allocator 和 registry uniqueness gate证明；仅看 raw number 不够。任何不能给出这些局部 facts 的入口直接使 evidence Unknown。

## 27. Monotonicity

**PROVEN（受约束单调性）。** 四 predicates 对任意 append 都不单调，但对上述 valid local append 单调：Valid old + locally valid/disjoint canonical delta -> Valid union。publication 和 canonical Copy 属于此类；cleanup/provenance addition不在 predicates 输入中，直接 preserves。删除、替换、ID/type/schema mutation破坏单调性并失效 witness。

## 28. Malformed-input firewall

**PROVEN。** public standalone registry、manual test registry、foreign context、部分 construction、externally supplied spans、stale snapshot、另一 owner/context 的 witness 都不能获得 production eligibility。研究 shadow 的 witness 仅由栈上 exact `(context pointer, values.data/size, graph.data/size, origin)` scope 产生，`standaloneOther` 永不 eligible；它没有持久化，也不控制返回值。

R2 firewall 必须更强：token 私有不可伪造，绑定 owner lifetime+generation+authority；不匹配即 `Unknown` 并从 authority 开始跑全链。

## 29. Standalone/public API

**PROVEN。** `source::copyAggregateValue` 与 detail validators 是 header public functions，接受任意 caller-built spans；现有 tests 正是这样构造 duplicate、missing、cycle、foreign authority 等 worlds。因此 construction witness 绝不能改变 public API 的默认语义，也不能作为 caller 可传 bool。只有 `SourceResultProducer::Frame` 内部 private overload 能消费可信 token；public API 永远全量 oracle。

## 30. Provenance coordinates

**INFERENCE（R2 requirement）。** 最小完整 key：

```text
exact Frame/registry-owner lifetime identity
+ monotonic aggregate-world generation
+ exact post-formation SourceProgramTypeContext lifetime
+ its TypeUniverse domain (or immutable authority snapshot identity)
+ state == Valid
```

generation 在每个 predicate-relevant mutation前后更新；snapshot 保存完整 key/state，restore 必须原样恢复或置 Unknown。指针只在 lifetime 封闭、不可外部伪造时可作 identity；raw ValueInstance/Nominal IDs、`TypeUniverseId` 单独、span data pointer 单独都不够。

## 31. Candidate A tri-state

**INFERENCE。** `Unknown/Valid/Invalid` 每 world 一个 state，另带 provenance。CURRENT production 的 fast-use只需 `Valid`；`Unknown` fallback；`Invalid` 可用于 debug/failed transaction，但不能替代 validator diagnostic，实际可省略。优点是最小、all-or-none、短路简单；缺点是无法表达 partial proof。由于所有 viable canonical transition 同时保持四项，all-or-none 正合适。

## 32. Candidate B four-predicate certificate

**INFERENCE。** 四 bits 加 provenance 能表达 `authority Valid, value Unknown` 等 staged 状态，但 R2 没有需要这种中间态的高价值 production path。它扩大 transition/invalidation state space，并迫使证明 partial skip 的 first-unproven ordering。理论上 fail-closed 可行，实践不推荐首版；四个 bits 也不是语义 authority。

## 33. Candidate C construction authority

**INFERENCE。** “完全由 canonical validated authority 产生”比缓存四个答案更结构化，但若只是一个 broad tag 会隐藏新增 mutation path，危险。可取的版本是把它具体化为 private owner+generation state machine，并为每个 transition编写 proof/update；此时它实质上是 Candidate A 的来源证明，而非另一语义 authority。

## 34. Candidate D validated snapshot

**INFERENCE。** immutable snapshot + exact authority witness 天然安全，mutation 产生新 generation/snapshot。CURRENT Frame 使用 mutable vectors 与 save/restore copies，而非 persistent immutable world；为 QV-011 改成 snapshot architecture 代价过大。snapshot 只适合作为 save/restore 的 evidence carriage law，不是推荐主形状。

## 35. No-second-authority law

**PROVEN（design law）。** witness/state/cache `!=` semantic authority。CURRENT authority/topology/type/value functions始终独立可执行，是 REFERENCE/VERIFY oracle。derived evidence 只陈述“同一 propositions 已由可信 transition 建立且未失效”；任何 uncertainty、version mismatch 或 provenance mismatch 都执行完整原链。

## 36. Fail-closed architecture

**INFERENCE。** future decision：

```text
if privateWitness.state == Valid
   && owner/context/generation exactly match current Frame snapshot:
    use derived all-four answer; run canonical Copy
else:
    authority -> topology -> type -> value; only success may establish Valid
```

不允许 `Unknown => true`，不允许 malformed call 自行携带 Valid，不允许发生 mutation 后晚更新 generation。validator failure不自动写 Valid；transaction rollback要么恢复旧 witness，要么 Unknown。

## 37. Short-circuit preservation

**PROVEN/INFERENCE。** CURRENT 四函数独立，纯 bool，理论上可从 first unproven predicate继续执行；但 partial skip 会改变内部计时/first-failure路径并增加证明面。推荐 R2 仅 all-four Valid skip 或 all-four fallback，完整保留 authority→topology→type→value。若未来引入 partial bits，必须先证明 skipped earlier predicate 必为 true、generic diagnostics与 first-failure contract不变，再从第一个 Unknown 开始；R2 不需要它。

## 38. Diagnostics/observability

**PROVEN。** validators 返回 bool，不发用户 diagnostics、不返回 failure category、不修改 registry。`copyAggregateValue` 将任意 failure 映射到 `nullopt`，上层发 generic failure。哪个 validator 先失败对最终语言 diagnostic不可见，但 short-circuit、perf counters和测试中的 first-failure index属于内部可观测行为，所以 R1 不改顺序；VERIFY mismatch 必须 hard fail。

## 39. Validator purity

**PROVEN。** topology/type/value 是 read-only，并只分配/填充局部 scratch/index；authority read-only访问 `SourceProgramTypeContext` 并临时构造 schema。没有 cache/state mutation。authority依赖外部 context，但 formation 后冻结；其 lifetime/identity因此必须进入 provenance。

## 40. Research shadow

**MEASURED。** `DUALJ_PERF_DETAIL=1` 且 `DUALJ_QV011_RESEARCH=1` 才启用。instrumentation增加 origin counters/timers和栈上 exact-snapshot eligibility scope；eligible shadow预测四项全 true，再独立调用四个 CURRENT predicates比较，任何 false立即 `abort`。随后生产原 authority→detail chain仍完整运行并唯一控制结果。origin timer复用同一时钟区间，没有为每个 validator增加第二组 clock reads。

## 41. Negative shadow cases

**MEASURED。** focused suite 含 foreign authority、topology-only defect、type-only defect、value-only defect、copied registry/no witness、stale snapshot 六个 ineligible case。结果：eligible +0、fallback +6、shadow comparisons +0、mismatch 0；前四个 malformed world被生产原validators拒绝，后两个仍有效但因provenance不匹配而经全链后接受。另一个 valid exact snapshot为eligible +1、四次比较、0 mismatch。

## 42. Authority adversarial cases

**PROVEN + MEASURED。** corpus覆盖 foreign `SourceProgramTypeContext`、unfinalized/invalid descriptors、wrong field count/order/ID/type/`TypeSemantics`、同 shape 不同 nominal authority。两个 context 可分配相同local ordinal，但完整 nominal identity携带不同 process-unique `TypeUniverse` domain；public mint path无法构造“完整raw identity相同而owner不同”，这正是owner firewall，不应通过截断ID伪造测试。registry copy即使字节相同也因缺 owner-bound witness fallback。stale span snapshot case因 data/size不匹配 fallback。valid topology/type/value但 wrong authority 的 first failure 是 authority。

## 43. Topology adversarial cases

**MEASURED。** pinned cases覆盖 duplicate parent、self child、duplicate sibling field/value、cross-parent child owner、owner cycle、远距重复、permuted valid order。missing child ValueRecord不是 topology defect；orphan ValueRecord被允许；wrong field/order通常 topology可过而 authority失败；nominal nested record缺失由 type失败。CURRENT QV-011 first failure在 authority先过后才是 topology。

## 44. Type adversarial cases

**MEASURED。** cases覆盖 non-nominal root、nominal child missing aggregate record、nested record wrong nominal type、builtin child masquerading as aggregate parent，以及 malformed duplicate-parent first-match两种顺序。cleanup/ownership type incompatibility不属于此 predicate；schema field type错误先由 authority失败，不能伪称 type validator独立覆盖。

## 45. Value adversarial cases

**MEASURED。** isolated cases明确得到 `(authority,topology,type,value)=(true,true,true,false)`：duplicate ValueRecord、missing parent、missing child、parent ValueRecord wrong type、child ValueRecord wrong type，以及 scrambled registry order variants。这证明 dominant value validator不是其他三项的蕴含结果。

## 46. Differential corpus

**MEASURED。** fixed seeds `0xF73001/2/3/11/12`，5×4000=20,000 worlds；structured branch生成 1–4 valid aggregates再做 0–2 mutation，chaos branch构造 duplicate-heavy arbitrary registries。production、frozen reference和scratch-aware production逐 bit比较，另比较 chain result/first failure：280,000 reported comparisons，0 mismatch。50 pinned worlds产生400 comparisons，其中11个 all-true、39个 malformed/adversarial（312 reported comparisons）。就 QV-011 四 bits 而言，random corpus含160,000个 production/scratch-vs-reference predicate comparisons；随机输出未把 valid/malformed分桶，不能把280,000伪称全是 malformed。

## 47. Production-call distribution

**MEASURED。** 当前 research build、shadow off：

| workload/origin | calls | authority ms | topology ms | type ms | value ms |
|---|---:|---:|---:|---:|---:|
| Full / declaration initialization | 192 | 4.851609 | 6.631836 | 6.106089 | 23.417516 |
| Full / result return | 4 | 0.002014 | 0.001685 | 0.000954 | 0.003385 |
| aggregate-800 / declaration initialization | 800 | ~46.91 | ~70.85 | ~115.23 | ~224.01 |
| aggregate-800 / result return | 1 | microsecond-class | microsecond-class | microsecond-class | microsecond-class |
| kg26x8 / declaration initialization, shadow run | 3328 | 703.122330 | 955.872619 | 994.836598 | 3430.242527 |
| kg26x8 / result return, shadow run | 4 | microsecond-class | microsecond-class | microsecond-class | microsecond-class |

Full total 196、aggregate total 801、kg total 3332。三个 workload 的 assignment、construction field、field extraction、standalone origin均为0。aggregate这次分量受单次运行/主机扰动，不替代冻结 R0 数字；origin结论稳定。所有昂贵样本均来自 authority-controlled Frame registries。

## 48. Eligibility rates

**MEASURED。** proposed exact-snapshot shadow：

| workload | eligible | fallback | rate | comparisons | mismatch |
|---|---:|---:|---:|---:|---:|
| Full | 196 | 0 | 100% | 784 | 0 |
| aggregate-800 | 801 | 0 | 100% | 3204 | 0 |
| kg26x8 | 3332 | 0 | 100% | 13328 | 0 |

这不是对所有程序100%的承诺。public/standalone、stale/cross-owner和任何未来未知 mutation必须 fallback；本表只说明三个经济 workload 的实际调用分布支持该架构。

## 49. Output-validity proof

**PROVEN。** source Valid + canonical Copy：每个 source aggregate/child按原声明顺序复制相同 nominal/type/`TypeSemantics`，所以 authority保持；fresh IDs 与旧世界及 delta 内其他节点 disjoint，递归树单-owner且无环，所以 topology保持；nominal child同步生成匹配 aggregate record、builtin不生成，所以 type保持；每个 fresh carrier同步生成唯一同型 ValueRecord，所以 value保持。delta union 的 disjoint law再由 allocator/index关闭全局碰撞。

此证明不涉及 storage/noalias，并只适用于 CURRENT canonical builder；任意 caller自行组装 output不继承 witness。

## 50. Inductive proof attempt

**PROVEN（限定 universe）。** Base：空 values/graph 四项 vacuously Valid，context已成功 formation。Step：unique scalar append保持；validated instantiation delta保持；construction child和atomic parent publication保持；canonical Copy delta保持；Move/cleanup/provenance/binding不改输入；exact save/restore携带同一 state。由归纳，完全经这些 private transitions产生的 authority-controlled complete registry为 Valid。

证明不是全局 universal：raw mutable graph/public span形成反例入口，所以 eligibility必须限定 owner/private transition set。把未知入口置 Unknown 后，没有未关闭的 eligible mutation hole。

## 51. Counterexamples

**PROVEN。** “只要 validators 上次成功就永远复用”有反例：caller可在 mutable vector中改 child type/ID、增 duplicate、换 context或持有stale snapshot。“所有 nominal IDs形同即同 authority”也错误。“Copy fresh ValueInstance implies noalias”错误。“所有 QV-011 source都能由 public API识别 canonical”错误。

没有找到 CURRENT production private path在不经过可收口 transition 的情况下修改 predicate-relevant fields。**UNKNOWN。** 未来新增 field mutation/general consume/serialization import 的更新律；R2 应以默认 Unknown 使这些未来改动安全失败，而不是依赖文档纪律。

## 52. Memory economics

**INFERENCE。** 推荐 metadata 预计每 active Frame/world或保存 snapshot约24–32 B：owner/context identity（可由 enclosing object隐含或一个 pointer）、`uint64_t generation`、state/tag和padding。精确 `sizeof` 在 R2 implementation前是 UNKNOWN。目标：0 B/aggregate、0 B/ValueRecord、0 B/Copy persistent；Copy只做 O(1) lookup和已有delta临时内存。

四-bit certificate可同样塞入一个 byte但proof复杂度更高；per-record证书会变成 `O(A+V)` retained bytes，明确拒绝。immutable snapshot architecture可能增加vector/owner结构，经济性不合格。

## 53. F7-4 budget interaction

**INFERENCE。** witness应属于 Analyzer/Frame transient state，不进入 promoted callable artifact，retained bytes增量目标为0。即使极保守按32 B×kg 11个 callable/frames计也仅352 B，远低于64 MiB budget，不会改变一次production replay的promotion eligibility。R2必须实测 retained accounting；若把证书附到每 ValueRecord或序列化artifact，则本结论失效并应NO-GO。

## 54. Full-KG economics

**INFERENCE，基于冻结 MEASURED。** Copy envelope 45.603 ms，validators 39.200 ms，硬下界 residual 6.403 ms。100% eligibility和O(1) world metadata下：conservative saving 35 ms，plausible 37–38 ms，optimistic约39.0 ms；future wall约300.7–301.7 ms（不含运行噪声）。相比R0的32–35 ms，proof和hit rate允许上调，但必须由R2 A/B重测确认。

## 55. Aggregate economics

**INFERENCE，基于冻结 MEASURED。** Copy envelope 440.351 ms，validators 407.026 ms，mandatory Copy residual至少33.325 ms。100% eligibility下：conservative 370 ms、plausible 390–400 ms、optimistic约406 ms；未来 wall约595–605 ms（optimistic约589 ms）。这比R0 625–655 ms-class更积极，原因是R1证实所有801调用eligible且不需要per-record certificate；仍不把407.026 ms全额当可兑现收益。

## 56. KG economics

**INFERENCE，基于 exploratory MEASURED。** Copy envelope 8413.606 ms，validators 6622.878 ms，mandatory residual至少1790.728 ms。conservative saving 5.9 s、plausible 6.35–6.50 s、optimistic约6.60 s，探索性总wall从57.865 s降至约51.37–51.52 s。3332 calls包含contract execution和budget miss导致的一次production replay；收益是两次语义执行的总观察，不可归因于单 pass。n=1 whole-wall不是稳定统计。

## 57. Scaling model

**INFERENCE。** 推荐 state machine在每个 canonical append做constant-size generation/state bookkeeping，Copy entry eligibility check为 `O(1)`，因此 N次 QV-011 validation bookkeeping campaign目标为`O(N)`；四个全局 validators不再对eligible call扫描累积world。mandatory recursive Copy、ValueRecord/graph append及其他编译器工作仍按自身复杂度存在，不能宣称whole aggregate compile为`O(N)`。

shadow overhead验证其只能qualification opt-in：Full paired batch（1 warmup、5 pairs）off median 0.32 s、shadow 0.35 s，+9.4%；aggregate off 1.02 s、shadow 1.44 s，+41.2%。这是因为shadow故意再跑四个validators，不是candidate lookup成本。kg只做了一次约58.4 s shadow practical run，不与冻结57.865 s作正式overhead比较。

## 58. VERIFY design

**INFERENCE（R2 specification）。** 三模式：`REFERENCE` 永远全链；`VALIDATED` 只在exact witness match时O(1)派生true，否则全链；`VERIFY` 对eligible call先得到derived vector `(true,true,true,true)`，再独立执行 authority/topology/type/value，逐bit和eligibility/provenance比较，任何 mismatch hard fail，生产结果仍按oracle。ineligible malformed call只跑full oracle，不计独立comparison。VERIFY/timers必须opt-in，默认关闭。

## 59. GO/NO-GO

**PROVEN/MEASURED/INFERENCE — GO。** A–F 已通过source/path/provenance/firewall审计；G 有bounded world witness；H 17,320 valid comparisons 0 mismatch；I 39 pinned malformed worlds、20,000 deterministic mixed worlds和focused negatives保持oracle；J 三工作负载100%；K aggregate plausible≥250 ms；L Full plausible≥20 ms；M kg multi-second；N metadata bounded且不进入retained artifact。

GO限定于下一 Gate 的 private all-four witness implementation+VERIFY qualification。任何 R2 中发现未计入 mutation、stale evidence、nonzero mismatch、需要全world rescanning来维护证据、或 retained memory非bounded，立即回到NO-GO/full fallback。

## 60. Recommended implementation architecture

**INFERENCE。** 推荐名称：`Frame-owned generation-bound aggregate-world validation witness`。

1. 在 `SourceResultProducer::Frame` 私有持有 all-four `Unknown/Valid` state、monotonic generation和exact context binding；不暴露给public API。
2. 所有 ValueRecord/aggregate graph predicate-relevant mutation集中到少数 private transition helpers；helper要么用已证明local law从Valid保持Valid，要么先置Unknown。
3. empty Frame在nominal formation完成后可Valid；现有full validator成功可建立Valid；canonical instantiation/publication/Copy append用disjoint/local facts传播Valid。
4. save/restore原样携带generation/state/context binding；不匹配或来源不明置Unknown。
5. QV-011 internal overload只接受不可伪造Frame-owned evidence，exact owner/context/generation匹配才all-four skip；public/standalone永远原链。
6. 不实现per-record certificate、四-bit partial skip或第二semantic authority。

## 61. Exactly one next Gate

**PROVEN（选择唯一后继）。**

> **F7-8R2 — Frame-owned generation-bound aggregate-world validation witness implementation**

该 Gate 实现上述 exact private state machine、fail-closed fallback和REFERENCE/VALIDATED/VERIFY qualification；不同时启动LS-007/008。

## 62. Explicit non-actions

**PROVEN。** R1没有跳过任何生产validator，没有实现certificate/cache/default fast mode，没有改Copy/Move/ValueInstance/storage semantics，没有改validator顺序或diagnostic，没有实现LS-007/008，没有触碰F7-6/F7-7、runtime/HPC、promotion policy或64 MiB budget，没有push。research shadow只有双环境变量opt-in。

## 63. Regression

**MEASURED。** focused build/test通过：`check-dualj-aggregate-validation-equivalence` 与 `check-dualj-source-results`；shadow-enabled aggregate equivalence为 `PASS assertions=220 pinned-comparisons=400 random-comparisons=280000`。从 CMake help 精确枚举61个unique `check-dualj-*` targets，以一次 `cmake --build ... --target <61 targets> -j2` 全部执行成功；normal aggregate oracle为 `PASS assertions=209 pinned-comparisons=400 random-comparisons=280000`。编译只有既有unused/nodiscard warnings；MLIR测试显示的三条`error:`是预期negative diagnostics，target成功。

## 64. Standalone lit

**MEASURED。** `cmake --build build-release-f73i1 --target check-standalone -j2` 首次在sandbox内因lit的10-worker `multiprocessing` socket权限得到`PermissionError`，未执行测试；在permitted environment用完全相同命令重跑成功：60 discovered，**56 passed / 4 unsupported / 0 failed**，0.53 s。没有改测试或降并发来规避失败。

## 65. Final status

**R1 status：PASS + COMPLETE；GO TO F7-8R2。** 全量61 targets与standalone lit已绿。直接回答36问：

1. authority精确证明每个aggregate record的nominal root属于同一finalized context，且children逐声明顺序精确匹配其field/type/`TypeSemantics` schema。
2. topology精确证明parent唯一、siblings field/value唯一、child非self、child单owner且owner graph无环。
3. type精确证明root nominal，nominal child有同型aggregate record，builtin child不是aggregate parent。
4. value精确证明ValueRecord ID全局唯一，且每个graph parent/child恰有一个同型ValueRecord。
5. 当前顺序是source authority firewall、既有fail-closed/short-circuit与内部观测契约的组合；不是later validator的内存安全依赖。
6. 三个benchmark均由value主导：22.171/205.482/3573.780 ms。
7. `Σ(i=1..N) T_value(v0+αi,...)` 的主项 `Σ V_i log V_i ≈ (α/2)N²logN`，加其他累积join，产生约2.03490 slope。
8. inputs由declaration/assignment Copy、result return、nominal construction-field Copy、owned field extraction构造；nested Copy只在一次调用内部；params/call-result走Instantiate。
9. production mutation来自unique scalar append、instantiation、construction/publication、Copy delta、snapshot restore；Move/cleanup/provenance/ownership不改四命题字段；public/test可任意组装。
10. 精确失效关系见第21节；graph ID/type/schema mutation与ValueRecord增删改是关键，bookkeeping transitions preserve。
11. 正常QV-011看完整registry records；construction child可在eventual parent publication前独立完整存在，所以不把“已被最终parent拥有”当前提。
12. 可以，public header API可接收arbitrary spans；因此永远fallback/full validate。
13. 在CURRENT one-shot finalized context lifetime内足够稳定，但`TypeUniverseId`单独不是revision，不能跨lifetime裸复用。
14. key需要exact Frame/owner lifetime + aggregate-world generation + exact frozen context lifetime/TypeUniverse domain + Valid state。
15. 可以；对限定canonical transitions，四项都可由valid old world和local validated/disjoint delta归纳保持。
16. canonical Copy可传播全部四项。
17. 不可；malformed/public/stale/cross-authority没有private matching witness，只能Unknown/fallback。
18. exact proof+provenance匹配才derived true；其余从authority开始完整运行四个oracle。
19. 理论上在exact earlier proof及contract保持时安全；R2不采用，选择all-four skip或all-four fallback。
20. 用户diagnostic不区分failure；内部short-circuit、timer和test first-failure是order-sensitive，必须保持。
21. 最佳是Frame-owned generation-bound all-four tri-state/witness（Candidate A + concrete construction-authority transition proof）。
22. 预计24–32 B/Frame或saved snapshot，0 B/aggregate、0 B/ValueRecord、0 B/Copy persistent；exact `sizeof`待R2。
23. 不应有material影响：目标retained artifact增量0；极保守352 B也远低于64 MiB。
24. Full eligibility 196/196 = 100%。
25. aggregate eligibility 801/801 = 100%。
26. kg eligibility 3332/3332 = 100%。
27. valid shadow comparisons共17,320：生产17,316 + focused valid 4。
28. focused negative 6个均fallback；pinned malformed/adversarial 39 worlds、312 reported comparisons；random mixed/adversarial corpus另有280,000 reported comparisons但未按malformed分桶。
29. 没有mismatch。
30. Full plausible saving 37–38 ms。
31. aggregate plausible saving 390–400 ms。
32. kg plausible saving 6.35–6.50 s（contract+production replay总观察）。
33. expected aggregate wall约595–605 ms。
34. 是，QV-011仍是rank #1；它只惠及Full/aggregate/KG类，不是普适speedup。
35. GO TO F7-8R2，限定为exact witness architecture implementation。
36. 唯一下一Gate是 **F7-8R2 — Frame-owned generation-bound aggregate-world validation witness implementation**。
