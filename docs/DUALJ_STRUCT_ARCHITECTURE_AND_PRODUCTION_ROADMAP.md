# DualJ Struct 语义架构、生产路线与未来研究总纲

> **Historical research record — Historical Syntax Epoch: pre-0.0.1.**
> Code examples in this document may use pre-0.0.1 surface syntax (for
> example colon-typed `name : Type` declarations or the `result`-era
> handler spelling) and are **not** current executable DualJ authority.
> The current 0.0.1 language surface is defined by the DLR under
> `language-reference/source/docs/`.

**文档状态：Current Architecture / Production Roadmap / Research Boundary**  
**适用项目：DualJ**  
**文件类型：Markdown**  
**当前主线状态：Struct v0 Semantic Foundation — CODE GO**  
**后续主线：Struct v0 完成后恢复 Step 240**  

---

## 0. 文档目的

本文档整理 DualJ 当前关于 `Struct` 的完整研究结论、架构边界、生产实现路线、敌对审查结论，以及 Tensor Network / Quantum Computing 启发下的长期 `STRUCT-F` 研究方向。

本文档的目的不是一次性定义 DualJ 所有未来 aggregate 功能，而是：

1. 冻结当前足以进入 production 的 Struct v0 核心语义；
2. 明确哪些概念已经可以实现；
3. 明确哪些功能必须继续 Deferred；
4. 防止实现过程中因“先做出来再说”而破坏 DualJ 已冻结的：
   - `Binding`
   - `ValueInstance`
   - `StorageObject`
   - `OwnerCarrier`
   - `CleanupObligation`
   - `Place`
   - `Dependency`
   - `Copy / Move`
   - `Read / Mutate / Consume`
   - callable contract
   - structured control-flow
   - representation firewall
5. 为 future generic、regional borrow、partial extraction、self-relative aggregate、ABI/FFI、STRUCT-F 留出不会反向推翻 v0 的架构接口；
6. 给未来实现 Agent 提供明确的 Production Gate 与 Stop Line；
7. 在 Struct v0 完成后，能够无歧义地恢复 Step 240，而不是继续无限扩展 Struct。

---

# 1. Struct North Star

DualJ Struct 的核心定义：

> **A DualJ struct is a nominal semantic value whose components are accessed through logical places. A field place is not a binding, not a lifetime origin, and not a physical address. A field may hold a child ValueInstance whose ownership, cleanup, and dependency relations compose structurally with the aggregate. Whole-value Move transfers the aggregate ownership graph without reconstructing its fields; structural Copy creates a fresh graph only where each duplication and dependency transformation is legal. Physical layout is a realization choice constrained by source validity contracts, never the source of semantic identity.**

中文解释：

> **DualJ Struct 是一个 nominal semantic value。它的字段通过 logical place 访问。FieldPlace 不是 Binding，不是 lifetime origin，也不是物理地址。字段内部可以承载自己的 child ValueInstance；这些 child 的 ownership、cleanup 和 dependency 与 aggregate 结构性组合。Whole-value Move 迁移整个 aggregate ownership graph，而不是逐字段重建；structural Copy 只有在每个 child 的复制和 dependency transformation 都合法时，才构造 fresh aggregate graph。物理布局只是实现选择，不能反过来定义 source semantics。**

这条 North Star 是整个 Struct 架构的最高设计约束。

---

# 2. 当前 Struct v0 的严格范围

## 2.1 v0 允许

Struct v0 目标包括：

- nominal struct type；
- typed fields；
- nested structs；
- empty nominal struct；
- complete construction；
- named-field formation；
- initializer source order；
- staged construction；
- failure cleanup；
- whole-value publication；
- field Read；
- Copy field extraction；
- non-owning Read / Mutate access to Move fields；
- field replacement；
- whole aggregate Copy；
- whole aggregate Move；
- whole aggregate Consume through callable boundary；
- whole aggregate return；
- structural cleanup；
- layout-independent semantics；
- callable boundary 内的 field Read / Mutate；
- architecture-compatible future generic seam。

## 2.2 v0 明确禁止 / Deferred

以下不属于 Struct v0：

- field `MoveOut`；
- field `Consume`；
- partial Move；
- half-moved Struct；
- source-visible partial initialization；
- destructuring；
- custom destructor；
- throwing destructor；
- suspending destructor；
- custom implicit Copy；
- custom implicit Move；
- default field initializer；
- self-relative owner+view；
- general escaping field-derived view；
- general multi-root borrowed result；
- generic syntax；
- generic inference；
- trait system；
- methods；
- classes；
- inheritance；
- automatic equality；
- automatic hash；
- automatic ordering；
- stable ABI；
- `repr(C)`；
- FFI layout；
- public frozen shape；
- AoS / SoA source semantics；
- Tensor Network ownership authority；
- BDD/SAT/TN production checker；
- QPU semantic authority。

这些功能不是“永远不做”，而是当前不允许进入 Struct v0 production。

---

# 3. 四层结构必须永久分离

Struct 研究最终确认至少存在四套不同 topology：

```text
Source Aggregate Topology
    用户写出来的 nested Struct 结构

Semantic Relation Topology
    ownership / dependency / lifetime / cleanup / validity 关系

Analysis Decomposition Topology
    compiler 为分析选择的 partition / BDD / SAT / TN / tree decomposition

Physical Representation Topology
    AoS / SoA / scalarized / GPU / CPU / registers / layout
```

必须坚持：

```text
Source nesting
    !=
Semantic factorization
    !=
Analysis decomposition
    !=
Physical layout
```

任何一层都不得自动成为另一层的 authority。

---

# 4. Semantic Type Universe

这是 Struct Production Phase 1 的核心。

## 4.1 为什么现有 `MvmTypeKind` 不够

当前 builtin-only 阶段可能存在：

```cpp
enum class MvmTypeKind {
    Unit,
    Int64,
    Float64,
    Bool,
    VectorFloat64
};
```

以及：

```cpp
assignmentModeForType(MvmTypeKind)
requiresCleanupForType(MvmTypeKind)
```

这可以描述 builtin family，却不能成为完整 semantic type universe。

绝对禁止：

```cpp
enum class MvmTypeKind {
    ...
    Struct
};
```

因为：

```text
State
Position
SimulationState
HamiltonianParameters
```

不是同一个类型。

Struct 是**类型类别**，不是 nominal type identity。

---

# 5. Type 的三层身份

必须分开：

```text
TypeDeclarationIdentity
    !=
SemanticType
    !=
RepresentationPlan
```

## 5.1 `TypeDeclarationIdentity`

代表 source 中某一个 nominal type declaration。

例如：

```duj
struct State
    ...
end
```

`State` declaration 有自己的强 identity。

它不是：

- `"State"` 字符串；
- `MvmTypeKind::Struct`；
- `MLIR::Type`；
- `LLVM::StructType`；
- physical layout；
- field offset；
- policy object。

## 5.2 `SemanticType`

代表程序真正使用的语义类型。

概念上：

```text
SemanticType
    Builtin(BuiltinTypeKind)
    Nominal(NominalTypeInstance)
```

Builtin 与 nominal 必须属于同一个 semantic type universe。

不能形成：

```text
Builtin Type System
+
Struct Type System
```

两套长期并行的语义 authority。

## 5.3 `RepresentationPlan`

负责：

- physical layout；
- alignment；
- storage placement；
- AoS；
- SoA；
- scalarization；
- SIMD；
- CPU；
- GPU；
- MLIR representation；
- LLVM representation；
- ABI realization；
- FFI realization。

它不能决定 nominal identity。

---

# 6. Generic seam

Struct v0 不实现 generic syntax。

但是架构必须从第一天区分：

```text
type declaration
```

与：

```text
instantiated semantic type
```

未来：

```duj
State<Float64>
State<Int64>
```

应该可以共享：

```text
TypeDeclarationIdentity(State)
```

但拥有不同 instantiated `SemanticType`。

因此禁止把：

```text
declaration == semantic instance
```

永久写死。

一个合理的未来 seam：

```text
NominalTypeInstance {
    declaration: TypeDeclarationId
    typeArguments: [...]
}
```

v0 可以让 `typeArguments` 为空，但模型必须留出这一层。

---

# 7. Type Namespace

Struct v0 建议采用独立 Type Namespace。

即：

```text
type names
    !=
value names
    !=
callable names
```

类型声明首先形成：

```text
TypeDeclarationIdentity
```

而不是 ordinary runtime value。

Constructor resolution 也不应在 v0 被强行建模成 ordinary function identity。

---

# 8. Two-Phase Type Formation

为了允许 forward nominal reference，类型形成必须至少分两阶段。

推荐：

```text
Phase 1:
    predeclare nominal TypeDeclarationIdentity

Phase 2:
    resolve field schemas

Phase 3:
    validate by-value representability / recursion

Phase 4:
    derive TypeSemantics
```

因此允许：

```duj
struct A
    b: B
end

struct B
    x: Float64
end
```

但如果：

```duj
struct A
    b: B
end

struct B
    a: A
end
```

两者都是 by-value embedding，则形成无限大小，必须拒绝。

---

# 9. By-Value Recursive Type Rule

v0 没有正式 indirection type，因此：

```text
direct by-value recursion
mutual by-value recursion
```

都必须 Reject。

形式上：

> 对 nominal declarations 构造 by-value embedding graph；任何包含 nominal type 的 cycle / SCC 均非法。

未来如果存在：

```text
Box<T>
Ptr<T>
Ref<T>
Handle<T>
```

等明确 indirection edge，则它们可能打断 by-value recursion。

但 indirection semantics 不属于当前 Struct v0。

---

# 10. Empty Nominal Struct

Empty Struct 合法。

例如：

```duj
struct A
end

struct B
end
```

必须满足：

```text
A != B
A != Unit
B != Unit
```

即使未来：

```text
sizeof(A) == 0
sizeof(B) == 0
```

也不能因为 physical storage coincidence 合并 semantic type identity。

这是 Representation Firewall 的重要压力测试。

---

# 11. Strong Type IDs

新的 type IDs 必须沿用 DualJ strong-ID discipline。

建议概念：

```text
TypeDeclarationId
NominalTypeInstanceId
```

必须与：

```text
BindingId
ValueInstanceId
StorageObjectId
CleanupScopeId
StagingId
```

完全不同。

不能隐式转换：

```text
uint64_t -> TypeDeclarationId
BindingId -> TypeDeclarationId
ValueInstanceId -> TypeDeclarationId
```

numeric payload相同不代表 semantic identity相同。

---

# 12. TypeSemantics 与 TypeIdentity 分离

两个不同 nominal type 即使拥有完全相同 properties，也不能被视为同一类型。

例如：

```duj
struct A
    x: Float64
end

struct B
    x: Float64
end
```

即使：

```text
AssignmentMode(A) == Copy
AssignmentMode(B) == Copy

RequiresCleanup(A) == false
RequiresCleanup(B) == false
```

仍然：

```text
A != B
```

因此：

```text
SemanticType identity
```

和：

```text
TypeSemantics properties
```

是不同问题。

---

# 13. TypeSemantics Query

未来不再依赖：

```text
assignmentModeForType(MvmTypeKind)
```

作为整个 universe 的 authority。

推荐：

```text
typeSemantics(SemanticType).assignmentMode
typeSemantics(SemanticType).requiresCleanup
```

但这些 query 禁止接受：

- runtime size；
- target CPU；
- GPU；
- policy；
- optimization level；
- alignment；
- memory placement；
- profitability；
- current representation。

Copy / Move 是 source type semantics。

---

# 14. Builtin Behavior 必须完全保持

Struct Phase 1 的迁移必须保证：

```text
Float64:
    Copy
    no cleanup

Int64:
    Copy
    no cleanup

Bool:
    Copy
    no cleanup

VectorFloat64:
    Move
    cleanup required

Unit:
    保持当前冻结行为
```

Semantic Type Universe Bridge 的用户可见行为应该是：

```text
0 change
```

只是 compiler architecture 从 builtin-only 正式变成 nominal-ready。

---

# 15. `FieldId`

Field 不能由字符串或 offset 充当 semantic identity。

应该存在 declaration-scoped semantic `FieldId`。

例如：

```duj
struct S
    x: Float64
end
```

`x` 的真正 identity 不是：

```text
"x"
```

也不是：

```text
offset 0
```

而是类似：

```text
FieldId(S_declaration, field_0)
```

Field name 是 source spelling。

FieldId 才是 semantic projection identity。

---

# 16. Field Schema / FieldPlace / Field ValueInstance

三者必须严格区分：

```text
FieldSchema
    类型声明中的逻辑字段定义

FieldPlace
    某个具体 aggregate value 上的 projection location

Field ValueInstance
    当前这个 FieldPlace 中实际存在的 child semantic value
```

例如：

```text
State.psi schema
```

不等于：

```text
FieldPlace(StateV17, psi)
```

也不等于：

```text
child ValueInstance V42
```

这是 Struct 中最容易被混淆的三层。

---

# 17. Generalized Place

Struct 需要把当前“binding-only place”推广为：

```text
Place = Root + ProjectionPath
```

概念上：

```text
BindingPlace(BindingId)
FieldPlace(parent ValueInstance, FieldId)
NestedFieldPlace(...)
IndexPlace(...)
future ViewPlace(...)
future DerefPlace(...)
```

v0 首先需要：

- Binding；
- Field；
- nested Field projection。

Index / View / Deref 可以逐步接入。

---

# 18. Place 不是 Lifetime Origin

这是长期硬规则：

```text
Place != Dependency
```

Place 回答：

> 现在从哪里取得 value？

Dependency 回答：

> 哪个 ValueInstance 必须继续存活，我才能安全使用当前 capability？

例如：

```text
state.psi
```

这个 FieldPlace 可以长期存在。

但里面的 child value：

```text
V42
```

被 replacement 后：

```text
V42 -> dead
V43 -> new child
```

旧 borrow如果依赖 V42，就必须失效。

FieldPlace 本身没有因此消失。

---

# 19. Place Capabilities

推荐把 Place capabilities 明确拆开：

```text
Read
Mutate
Replace
MoveOut
```

这些不是一个线性强弱 enum。

特别是：

```text
Mutate != Replace
Replace != MoveOut
MoveOut != Consume
```

一个 field 可以：

```text
Read = yes
Mutate = yes
Replace = yes
MoveOut = no
```

这正是 Struct v0 Move-field 的主要状态。

---

# 20. Projection 不得放大 Authority

对任意：

```text
ParentPlace -> FieldPlace
```

projection只能：

- 保留权限；
- 缩小权限；

不能产生父 place 没有的能力。

例如：

```text
Read parent
```

不能通过 projection 获得：

```text
Mutate field
```

同样：

```text
Mutate parent
```

也不自动意味着：

```text
MoveOut field
```

---

# 21. `AssignmentMode(Type) != MoveOutCapability(Place)`

这是 Struct v0 最重要的区分之一。

假设：

```text
VectorFloat64
AssignmentMode = Move
```

这只说明：

> 当一个该类型 owning value 被用于普通 assignment 时，赋值语义是 Move。

它不意味着：

```text
state.psi
```

这个 FieldPlace可以被 MoveOut。

因此 v0：

```text
Field MoveOut = false
```

即使 field type是 Move-semantic。

---

# 22. Move-Semantic Field v0 行为

对于：

```duj
struct State
    psi: Vector<Float64>
end
```

允许：

```text
Read state.psi
```

允许：

```text
Mutate state.psi
```

如果 parent access允许 Mutate。

允许：

```text
Replace state.psi
```

如果 parent access允许 Replace，且 dependency/lifetime检查通过。

禁止：

```text
MoveOut state.psi
```

禁止：

```text
Consume state.psi
```

禁止：

```text
implicit partial Move
```

---

# 23. Copy Field Extraction

对于 Copy field：

```duj
struct Point
    x: Float64
end
```

读取：

```duj
a = p.x
```

可以产生 fresh Copy value。

概念上：

```text
child Vx
    Copy
fresh Vx'
```

source field child仍然存在。

---

# 24. Move Field Self-Assignment

一个很重要的敌对案例：

```duj
state.psi = state.psi
```

如果 `psi` 是 Move-semantic field，v0 必须 Reject。

原因：

RHS想获得 owning value，需要：

```text
MoveOut(FieldPlace)
```

但 v0 Field MoveOut = false。

不能因为：

```text
source place == destination place
```

就偷偷把它特殊化为 no-op。

这会破坏：

```text
AssignmentMode(Type) != MoveOutCapability(Place)
```

---

# 25. Copy Field Self-Replacement

对于 Copy field：

```duj
state.energy = state.energy
```

允许：

```text
1. Read / Copy old child
2. create fresh child Vnew
3. retire old child Vold
4. install Vnew into same FieldPlace
```

parent aggregate `ValueInstance` 不变。

---

# 26. Aggregate ValueInstance

每个 Struct instance 有自己的 aggregate `ValueInstance`。

例如：

```text
State aggregate:
    parent V17
```

Owned embedded field可以有自己的 child ValueInstances：

```text
State V17
├─ psi    -> V42
├─ energy -> V43
└─ time   -> V44
```

不能把整个 Struct 仅仅理解成：

```text
one bag of bytes
```

---

# 27. Field as OwnerCarrier

Owned child conceptually由：

```text
Field(parentV, FieldId)
```

承担 ownership carrier。

例如：

```text
CleanupObligation(V42)
carrier = Field(V17, psi)
```

不是：

```text
Binding(state)
```

这很重要，因为 whole Struct Move时 source binding改变，但 field carrier仍然可以逻辑保持：

```text
Field(V17, psi)
```

---

# 28. Whole Struct Move

Whole Move 必须：

```text
preserve aggregate ValueInstance
preserve child ValueInstances
preserve internal dependency graph
preserve internal cleanup identities
```

只迁移 aggregate ownership responsibility。

概念：

```text
Binding a -> owns State V17
```

Move后：

```text
Binding a -> unavailable
Binding b -> owns SAME State V17
```

内部：

```text
V42, V43, V44
```

不被复制，不被重建。

---

# 29. Structural Copy

Copy aggregate与 Move完全不同。

Copy必须：

```text
fresh parent V
+
fresh copies of child values where required
+
legal dependency transformation
+
fresh cleanup obligations for newly created owned ValueInstances
```

不能简单写：

```text
memcpy
```

也不能只写：

```text
for field in fields:
    copy bytes
```

未来 dependent aggregate尤其需要重新建立 dependency graph。

---

# 30. Copy 的 Dependency Transformation

例如未来存在：

```text
owner V1
view V2 -> V1
```

如果 structural Copy 合法，正确结果更像：

```text
owner V1'
view V2' -> V1'
```

而不能误成：

```text
owner V1'
view V2' -> V1
```

除非 source contract明确要求 external dependency继续指向 old origin。

因此 Copy 是：

> fresh identity allocation + legal dependency lifting。

这也是 self-relative owner+view 目前 Deferred 的根本原因之一。

---

# 31. Aggregate AssignmentMode

v0 推荐：

- 所有 fields 都是 ordinary Copy，并且 structural Copy无需特殊 dependency rebasing：
  - aggregate可以是 Copy-semantic；
- 只要存在 Move-semantic child 或 structural Copy未被证明合法：
  - aggregate assignment是 Move-semantic。

但不能仅凭：

```text
requiresCleanup == true
```

直接推导 Move。

AssignmentMode仍然属于 TypeSemantics。

---

# 32. Whole-Value Availability Collapse

这是 Struct v0 很重要的 theorem candidate。

因为 v0 禁止：

- partial initialization publication；
- field MoveOut；
- field Consume；
- half-moved Struct；

因此，一个 source-visible、正常存活的 complete Struct不会产生任意 field presence subset。

即不会出现：

```text
field a live
field b moved
field c live
```

这种长期 source-visible state。

正常状态可以坍缩为：

```text
aggregate complete
```

或：

```text
aggregate unavailable / maybe unavailable
```

这意味着 Struct v0 不需要为了 field availability组合爆炸而引入 BDD / SAT / Tensor Network。

---

# 33. Construction：Complete + Staged + Atomic Publication

Struct v0 construction必须遵守：

```text
evaluate field initializers
    ->
stage produced values
    ->
validate complete aggregate
    ->
publish once
```

Source不能观察：

```text
half-created Struct
```

也不能在 construction中途拿到 field place。

---

# 34. Initializer Evaluation Order

named field initializers按 source-written order求值。

例如：

```duj
S(
    a = f(),
    b = g(),
    c = h()
)
```

顺序：

```text
f()
g()
h()
```

不能按 declaration order重排，也不能由 optimizer任意交换 observable effects。

---

# 35. Construction Failure

如果：

```text
f0 succeeds
f1 succeeds
f2 fails
```

则：

- aggregate未发布；
- f0/f1 produced owned values仍属于 construction staging；
- cleanup只清理已成功产生且责任仍在当前 construction domain中的 values；
- cleanup按 reverse successful activation order。

即：

```text
cleanup f1
cleanup f0
```

f2从未成功激活，无 obligation。

---

# 36. Construction 不回滚 Prior Effects

如果 field initializer：

```text
f0()
```

已经产生外部 observable effect，后面 f2失败：

这些已发生 effect不能回滚。

Construction failure只负责：

```text
owned resource cleanup
```

不是 transaction rollback。

---

# 37. Whole-Value Publication

只有所有 fields合法后才：

```text
create / publish aggregate V
```

然后把 staged child responsibility迁入 aggregate内部 ownership domain。

Source-visible世界中不会出现：

```text
S exists, but field c missing
```

---

# 38. Field Replacement

Field replacement：

```duj
state.psi = rhs
```

推荐固定 protocol：

```text
1. evaluate RHS completely
2. RHS value enters staging owner
3. reacquire / revalidate target FieldPlace
4. verify authority / lifetime / replacement legality
5. retire old child ValueInstance
6. install / transfer new child into field
7. discharge staging responsibility
8. result = Unit
```

关键：

```text
RHS first
```

且：

```text
revalidation before retire old
```

---

# 39. Strong Pre-Commit Property

如果 RHS成功，但 target revalidation失败：

```text
old target remains unchanged by assignment commit
new staged value is cleaned
```

注意：

RHS自身如果已经通过 alias修改 target，那属于 RHS的正常 effect，不回滚。

---

# 40. Replacement Preserves Parent Identity

Field replacement必须：

```text
parent aggregate V = same
```

例如：

```text
State V17
psi: V42
```

替换后：

```text
State V17
psi: V99
```

旧 V42结束。

新 V99成为 child。

---

# 41. Borrow + Replacement

如果：

```text
view depends on child V42
```

并且：

```text
state.psi = rhs
```

会终止 V42，那么只要 view还活着且要求 V42继续有效：

replacement必须 Reject。

不能为了完成 replacement偷偷延长旧 child lifetime。

---

# 42. Borrow + Whole Move

完全不同：

```text
view depends on child V42
state whole Move
```

Whole Move保留：

```text
parent V17
child V42
```

只换 aggregate外部 owner carrier。

因此只要 validity domains不被 representation move破坏，borrow可以继续合法。

这证明：

```text
Binding
Place
Dependency
OwnerCarrier
```

必须分开。

---

# 43. `.=` Child Mutation

未来如果存在：

```duj
state.psi .= rhs
```

其语义应与 replacement不同。

`.=`：

```text
preserve parent V
preserve child V
mutate payload / state of child
```

而：

```duj
state.psi = rhs
```

是：

```text
preserve parent V
retire child Vold
install child Vnew
```

当前 v0没有必要立即实现 `.=` surface，但架构不能把 replacement与mutation合并。

---

# 44. Cleanup Authority

Cleanup权威对象是：

```text
CleanupObligation(ValueInstance)
```

而不是 binding。

Move改变 carrier，但 obligation仍跟随同一个 V。

Copy产生 fresh V，所以产生新的 cleanup obligation。

---

# 45. CleanupScope / CleanupDomain

Cleanup obligation还必须知道：

```text
responsibleCleanupScope
```

因为：

```text
ValueInstance live
```

不意味着：

```text
current exiting scope负责 cleanup
```

例如 return transfer：

```text
local carrier
    ->
return-slot carrier
    ->
caller
```

callee不能再 cleanup returned V。

---

# 46. Dynamic LIFO Cleanup

同一 cleanup domain 中：

```text
active obligations
```

按：

```text
reverse successful activation order
```

cleanup。

这个规则比“按变量声明倒序”更一般，能覆盖：

- temporaries；
- conditional initialization；
- staged values；
- partial construction；
- transfer；
- failure unwind。

---

# 47. Cleanup Re-Home Ordering Law

为了让 aggregate field replacement / construction与 dynamic LIFO一致，需要：

## Same-domain transfer

如果 obligation仅改变 carrier，但 responsible cleanup domain不变：

```text
activation position preserved
```

## Cross-domain transfer

如果责任从一个 cleanup domain转入另一个：

```text
same CleanupObligation
same ValueInstance
new destination-domain activation at transfer point
```

这不是创建第二 obligation。

只是 responsibility re-home。

---

# 48. Construction Cleanup Re-Home

Construction成功后：

```text
ConstructionDomain
    ->
AggregateInternalCleanupDomain
```

child obligations按successful initializer order transfer。

因此 aggregate内部最终cleanup仍然是：

```text
reverse successful initializer order
```

---

# 49. Field Replacement Cleanup Re-Home

replacement中：

```text
Vnew
```

最初属于 staging domain。

commit：

```text
Vnew -> Field(parentV, FieldId)
```

同时进入 aggregate internal cleanup domain，并成为该 domain 当前最新 activation。

因此新 child正常拥有最新 cleanup position。

---

# 50. Ownership Independence != Cleanup Independence

未来 aggregate factorization必须记住：

即使两个field region ownership/dependency上看似独立：

```text
{a,b}
{c,d}
```

如果原 activation order是：

```text
a
c
b
d
```

cleanup应为：

```text
d
b
c
a
```

把两个 region拆成独立 owner后，各自 cleanup可能无法保持原全局顺序。

因此：

> ownership factorization 不自动推出 cleanup factorization。

这条是 future destructive factorization 的重要 barrier。

---

# 51. Struct != One StorageObject

逻辑 Struct `ValueInstance` 可以映射到：

```text
0 StorageObjects
1 StorageObject
many StorageObjects
```

例如：

- empty nominal；
- scalarized aggregate；
- split fields；
- CPU/GPU混合；
- SoA；
- future compressed representation。

因此绝不能冻结：

```text
one Struct = one StorageObject
```

---

# 52. Representation Firewall

Source semantics不能依赖：

- field offset；
- padding；
- ABI layout；
- AoS；
- SoA；
- MLIR type identity；
- LLVM StructType identity；
- device placement。

必须支持：

```text
same SemanticType
different RepresentationPlan
```

以及：

```text
different nominal SemanticType
same coincidental physical layout
```

---

# 53. MLIR / LLVM Firewall

MLIR / LLVM只做 lowering / representation consumer。

禁止：

```text
MLIR Type -> creates DualJ nominal semantic identity
```

正确方向：

```text
DualJ SemanticType
    ->
MLIR representation
    ->
LLVM representation
```

Builtin adapter可以：

```text
MLIR f64
    ->
SemanticType::Builtin(Float64)
```

但 nominal identity必须来自 DualJ TypeUniverse。

---

# 54. Public Shape / ABI / Resilience

以下必须分开：

```text
public nominal identity
field visibility
construction visibility
exhaustive destructuring permission
shape freeze
physical ABI
FFI layout
```

公开一个 nominal type：

```text
public State
```

不等于：

```text
field set forever frozen
```

更不等于：

```text
physical layout frozen
```

未来如果需要 stable ABI，应通过显式 contract单独打开。

---

# 55. Callable Boundary：Field Read

对于：

```duj
inspect(state.psi)
```

如果 callee只要求 `Read`：

应该合法。

Call argument不是必须拥有 source `BindingId`。

一个 FieldPlace可以：

```text
observe child ValueInstance V42
```

然后构造：

```text
ArgumentValue(V42)
```

ordinary call建立call-bounded borrow。

Field仍然不是 Binding。

---

# 56. Callable Boundary：Field Mutate

如果：

```duj
mutate(state.psi)
```

callee contract要求 `Mutate`：

只有在 parent projection authority允许 Mutate时合法。

Projection不得放大 access。

---

# 57. Callable Boundary：Field Consume

如果：

```duj
consume(state.psi)
```

v0必须 Reject。

原因：

```text
Consume
```

要求 ownership transfer。

而 ownership transfer from field需要：

```text
MoveOut(FieldPlace)
```

v0禁止 Field MoveOut。

---

# 58. Whole Struct Consume

相反：

```duj
consume(state)
```

如果 callable contract明确要求 Consume：

可以合法 transfer整个 parent aggregate ownership graph。

source binding变 unavailable。

callee获得 SAME parent `ValueInstance`。

内部 child graph保持。

---

# 59. Whole Struct Return

return一个 Move-semantic Struct：

```text
local aggregate carrier
    ->
return/result carrier
    ->
caller
```

parent V保持不变。

callee cleanup scope不再负责该 aggregate。

---

# 60. Function Returning Copy Field

例如：

```duj
function energy(s: State) -> Float64
    return s.energy
end
```

如果 `energy` 是 Copy field：

可以产生 fresh independent result。

不需要 field lifetime逃逸。

---

# 61. Escaping Field-Derived View v0 禁止

危险例子：

```duj
function getpsi(s: State)
    return view(s.psi)
end
```

如果 public contract只能表示：

```text
view of parameter 0
```

而不能表示：

```text
view of parameter 0.field psi.current child ValueInstance
```

那么 caller之后：

```duj
state.psi = anotherPsi
```

可能错误地认为 returned view仍有效。

因此 v0：

> **从 whole-Struct parameter 内部 field 派生的 borrowed/view result，不允许 escape callable boundary。**

这不是永久否定，而是 Contract Core projection-lifetime能力未冻结前的硬 stop-line。

---

# 62. Self-Relative Owner+View

例如：

```text
Struct
├─ owner buffer
└─ view into same owner
```

这种 aggregate Copy / Move需要处理：

- rebasing；
- stable address；
- layout；
- representation move validity；
- dependency rewrite。

当前明确 Deferred。

不能在 v0“看起来能跑”就开放。

---

# 63. Whole-Value Availability Collapse 的意义

v0保守地禁止 partial Move后，Struct availability analysis保持简单。

这意味着：

- 不需要 field-level move bitmap成为 source semantics；
- 不需要 arbitrary fieldwise typestate；
- 不需要 BDD；
- 不需要 TN；
- 不需要 SAT作为 Struct v0安全 authority。

未来 partial Move如果开放，这个定理会失效。

---

# 64. 为什么 Partial Move 会带来真正复杂度

假设未来：

```duj
if cond
    move(a)
else
    move(b)
end
```

真实 reachable states：

```text
(a moved, b live)
(a live, b moved)
```

逐字段 product abstraction只能得到：

```text
a = MaybeMoved
b = MaybeMoved
```

它丢失：

```text
exactly one moved
```

这种 correlation。

因此 partial Move + branching才是未来 BDD/SAT/TN relational analysis真正有意义的第一批场景之一。

---

# 65. STRUCT-F 的定位

STRUCT-F 是：

> Aggregate Factorization / Semantic Interface Research

它不是 Struct v0 production blocker。

它研究 future complex aggregate analysis，而不是当前基础语义。

---

# 66. STRUCT-F 的核心问题

真正值得研究的问题不是：

> “哪些 fields 有 edge？”

而是：

> **对于某一个 operation，一个 aggregate region要想被独立分析，另一侧最少需要提供什么 semantic information？**

这称为：

```text
operation-specific / direction-sensitive boundary protocol
```

暂不冻结正式用户术语。

---

# 67. Schema / State / Operation 三分

未来 factorization必须区分：

```text
Schema decomposition
Current semantic coupling
Operation coupling
```

一个 Struct schema的field独立，不代表当前 child values没有dependency。

当前 state没有dependency，也不代表某个 operation不会创建新的dependency。

---

# 68. Analysis Compressibility / Operational Separability / Resource Splittability

这三件事必须严格分开：

```text
Analysis Compressibility
    relation能不能被小表示压缩

Operational Separability
    某个operation能不能局部判定

Resource Splittability
    能不能真的拆成两个independent owned values
```

不能用：

```text
low rank
```

自动推出：

```text
safe split
```

---

# 69. Nominal Boundary Protocol

因为 `ValueInstanceId` 可以不断 fresh生成，未来 boundary interface不能假设普通 finite-state。

真正重要的是：

```text
identity equality / alias / dependency pattern
```

而不是具体数字：

```text
V42
V9001
```

因此 future研究可能更适合：

- nominal sets；
- orbit-finite states；
- register automata；
- finite support。

Boundary interface可能是：

```text
finite behavioral control
+
few ValueInstance identity registers
```

而不是一个简单 scalar rank。

---

# 70. Directional Boundary

DualJ dependency很多天然有方向：

```text
view -> owner
cleanup B before A
caller owner -> callee owner
```

因此 future interface至少要区分：

```text
L -> R information
R -> L information
```

不能定义一个万能对称：

```text
SemanticBondDimension
```

然后认为所有关系都像 Schmidt cut。

---

# 71. Minimal Contextual Interface

future可以定义：

给定 cut：

```text
L | R
```

和 operation `o`。

如果两个 R-side states：

```text
r1
r2
```

对于所有合法 L context都产生相同 legality和observable post-state，则 L不需要区分它们。

这样可以按 future behavior quotient成：

```text
minimal boundary classes
```

这类思想与 Myhill–Nerode / communication complexity有成熟先行，因此不能单独 claim novelty。

DualJ真正可能有价值的是与：

- ValueInstance；
- OwnerCarrier；
- ordered cleanup；
- lifetime；
- directional capability；

组合。

---

# 72. Tensor Network 在 STRUCT-F 中的位置

Tensor Network只应该是：

```text
analysis representation / solver backend
```

而不是：

```text
source semantic authority
```

可能用于：

- factor elimination；
- exact Boolean relation contraction；
- decomposition planning；
- slicing；
- boundary summarization；
- counterexample search。

不能决定：

```text
Move legal
borrow legal
cleanup legal
```

除非结果由独立 semantic certificate验证。

---

# 73. Stabilizer / Gottesman-Knill 启发

最值得借的不是 Pauli，而是：

> 找一个常见操作封闭、可高效 exact维护的子理论；只有离开该子理论时才升级到更昂贵representation。

future Struct analyzer可以：

```text
Structural exact lane
    ->
restricted relational lane
    ->
BDD/SAT/TN exact lane
    ->
certified over-approx
    ->
whole-value conservative fallback
```

而不是所有 Struct都默认Tensor化。

---

# 74. Exact / Over-Approx / Under-Approx

future analyzer必须区分：

## Exact

```text
Rhat = R
```

可以证明 legality。

## Certified Over-Approx

```text
R subset Rhat
```

如果所有 `Rhat` states都安全，则真实状态安全。

可能产生 false rejection，但不能产生 unsafe permission。

## Under-Approx

```text
Rhat subset R
```

适合找真实 counterexample。

但“没找到坏状态”不能证明 safe。

## Uncertified Approximation

例如普通 numerical low-rank truncation：

```text
Rhat approximately R
```

只能做 heuristic，不能授权 safety。

---

# 75. Information Loss Cannot Pretend Recovery

如果 compiler从：

```text
Exact relation
```

coarsen成：

```text
coarse summary
```

丢失相关性，之后把 coarse summary转换成BDD/TN：

不能声称：

```text
exact relation recovered
```

只有：

- 重新从 authoritative semantic facts计算；
- 或保留足够 recovery evidence；

才能恢复 exact precision。

这与 DualJ Representation Research 的 loss/recovery原则一致。

---

# 76. Local-to-Global No-Go

future overlapping regional analysis不能只验证pairwise consistency。

例如：

```text
x = y
y = z
z != x
```

每两个region overlap都可以局部兼容，但不存在global assignment。

因此：

```text
pairwise consistency
    !=
global consistency
```

future decomposition必须区分：

```text
acyclic / join-tree cover
```

与：

```text
cyclic overlap
```

cyclic decomposition需要global certificate。

---

# 77. Borrowed Regional Factor

STRUCT-F 最可能优先落地的用户能力不是 partial Move，而是：

```text
borrowed regional capability
```

例如函数只需要：

```text
State.energy
State.time
```

compiler可以证明并借出受限 region。

Parent仍是唯一 owner。

所以：

- 不拆 parent identity；
- 不拆 cleanup；
- 不产生 half-moved Struct；
- 不产生第二 owner universe。

这是比 destructive split更安全的第一步。

---

# 78. Place-Anchored vs Value-Anchored Region

future region必须区分：

## Place-Anchored

代表：

```text
这些 logical projections
```

field replacement后仍指向该 projection的新 child。

## Value-Anchored

代表：

```text
当前这些 child ValueInstances
```

某 child被replace后，相应 dependency失效。

不能用一个模糊：

```text
FactorView
```

把两者合并。

---

# 79. Destructive Owned Factorization

future如果真的：

```text
consume S
    ->
A + B
```

至少要证明：

- parent identity正确终止；
- child ownership重新安置；
- type closure；
- lifetime closure；
- cleanup schedule closure；
- residual boundary obligations合法。

原 parent终止后，如果以后重新组合：

```text
join(A, B)
```

应该产生 fresh parent `ValueInstance`。

不能“复活”旧 parent identity。

---

# 80. Bonded Factorization

未来split不一定产生完全独立 factors。

更一般：

```text
S
    ->
Factor A
+
Residual Boundary Protocol
+
Factor B
```

Boundary protocol可能包含：

- external lifetime root；
- cleanup coordination；
- capability；
- identity support；
- future legal transition。

只有当 protocol可以proof-erase成：

```text
Unit
```

才是真正 independent split。

---

# 81. STRUCT-F 不阻塞 Struct v0

这是当前明确决议。

Struct v0只需要保留未来 seam：

- child `ValueInstance`；
- semantic `FieldId`；
- Place / Dependency分离；
- explicit cleanup responsibility；
- Type Universe；
- representation firewall。

不实现：

- TN；
- BDD；
- SAT aggregate checker；
- nominal automaton；
- regional protocol；
- destructive factorization。

---

# 82. Struct Production Roadmap

当前生产路线：

## Phase 1 — Semantic Type Universe Bridge

状态：

```text
GO NOW
```

目标：

```text
MvmTypeKind
    从“整个semantic universe”
    降级为builtin descriptor

SemanticType
    成为统一类型入口
```

严格不加入Struct syntax。

---

## Phase 2 — Nominal Declarations

实现：

- root/module-level nominal declarations；
- `TypeDeclarationId`；
- two-phase formation；
- forward reference；
- field schema；
- by-value recursion rejection；
- empty nominal type。

---

## Phase 3 — Generalized Place

实现：

- `FieldId`；
- FieldPath；
- nested projection；
- field Read；
- access propagation；
- layout-independent Place。

---

## Phase 4 — Aggregate Ownership

实现：

- aggregate `ValueInstance`；
- child ValueInstances；
- `Field(parentV, FieldId)` owner carrier；
- whole Copy；
- whole Move；
- cleanup hierarchy。

---

## Phase 5 — Complete Construction

实现：

- named staged formation；
- initializer order；
- construction staging；
- failure cleanup；
- atomic publication。

---

## Phase 6 — Field Replacement

实现：

- RHS-first；
- revalidation；
- dependent-borrow rejection；
- retire old child；
- install new child；
- cleanup-domain integration。

---

## Phase 7 — Callable Field Boundary

实现：

- field Read argument；
- field Mutate argument；
- field Consume rejection；
- Copy field result；
- escaping field-derived view rejection。

---

## Phase 8 — Surface Polish

再决定：

- exact constructor spelling；
- ergonomic diagnostics；
- source declaration syntax polish。

不允许借这个阶段偷偷加入Deferred能力。

---

# 83. Phase 1 明确 Stop Line

第一批 production implementation 严禁：

```text
MvmTypeKind::Struct
Struct parser
constructor
FieldId production
FieldPlace production
aggregate runtime payload
Field OwnerCarrier
partial Move
field Consume
destructuring
self-relative owner+view
escaping field view
custom destructor
generic syntax
trait system
ABI / repr / FFI
AoS/SoA semantics
Tensor Network
BDD
SAT ownership checker
QPU
policy type authority
backend noalias authority
Step 240
```

第一刀只做 Type Universe Bridge。

---

# 84. Struct 最终 Production Completion Gate

在宣布：

```text
STRUCT v0 COMPLETE
```

之前至少要求：

1. Semantic Type Universe通过；
2. nominal declarations通过；
3. two-phase formation通过；
4. recursion rejection通过；
5. FieldId通过；
6. Generalized Place通过；
7. nested field projection通过；
8. aggregate ValueInstance通过；
9. child ownership通过；
10. whole Copy / Move通过；
11. complete construction通过；
12. failure cleanup通过；
13. field replacement通过；
14. callable field Read / Mutate通过；
15. Move field Consume明确reject；
16. escaping field-derived view明确fenced；
17. self-relative aggregate明确fenced；
18. physical layout仍非source semantic；
19. adversarial matrix `RED = 0`；
20. 全部现有 regression通过；
21. 新Struct tests全部通过；
22. git diff / repository cleanliness通过；
23. Production implementation record完成；
24. authoritative Struct constitution完成。

---

# 85. 当前 Adversarial Matrix

| Case | v0 裁决 |
|---|---|
| empty nominal Struct | PASS |
| two empty Structs same layout | distinct types |
| empty Struct vs Unit | distinct |
| nested all-Copy Struct | PASS |
| mixed Copy + Move fields | whole aggregate Move-semantic |
| Move field self-assignment | REJECT |
| Copy field self-replacement | PASS |
| active field borrow + whole Move | PASS if validity preserved |
| active field borrow + replacement | REJECT |
| failure at initializer 0 | no child cleanup |
| failure after initializer n | reverse successful staged cleanup |
| RHS mutates target before commit | RHS effect stays, target reacquired |
| forward nominal reference | PASS |
| mutual by-value recursion | REJECT |
| nested field read | PASS |
| nested field replacement | PASS |
| whole Struct Consume | PASS with contract |
| field Consume | REJECT |
| whole Struct return | PASS |
| field Read call argument | PASS |
| field Mutate call argument | PASS if authority permits |
| function returns Copy field | PASS |
| function returns escaping field view | REJECT / Deferred |
| self-relative owner+view | Deferred |
| different layouts same nominal type | same semantic type |
| same layout different nominal types | different semantic types |
| MLIR-only nominal creation | forbidden |
| policy changes Copy/Move | forbidden |

当前人工敌对审查结论：

```text
RED = 0
```

剩余项均属于：

```text
GREEN
explicit REJECT
or fenced DEFERRED
```

---

# 86. 何时恢复 Step 240

当前研发顺序正式固定：

```text
Struct v0
    ↓
Semantic Type Universe
    ↓
Nominal Types
    ↓
Generalized Place
    ↓
Aggregate Ownership
    ↓
Construction / Failure
    ↓
Field Replacement
    ↓
Callable Field Boundary
    ↓
Final Struct Adversarial Audit
    ↓
STRUCT v0 COMPLETE
    ↓
Resume Step 240
```

重要：

> STRUCT-F / Tensor Network / Quantum-inspired aggregate factorization 不属于 Step 240 前必须完成的范围。

也就是说：

```text
Struct v0 semantic core complete
```

就足以恢复 Step 240。

不需要等待：

- partial Move；
- generics；
- ABI；
- FFI；
- self-relative aggregate；
- TN；
- regional factorization。

---

# 87. Struct 完成后的明确口令

当最终 Struct production gate全部通过时，应明确记录：

```text
DualJ Struct v0:
    PASS / FROZEN

Struct semantic foundation:
    CLOSED

Deferred advanced aggregate research:
    STRUCT-F

Next mainline:
    STEP 240
```

届时不再继续扩 Struct范围。

---

# 88. 最终设计纪律

Struct 实现过程中始终遵守：

### 1. 不制造第二语义 authority

不能同时存在：

```text
old MvmTypeKind semantics
+
new SemanticType semantics
```

长期并行。

过渡adapter只能单向，不能产生不同答案。

### 2. Unknown 不是 permission

Unknown type不能默认：

```text
Copy
no cleanup
Unit
```

Unknown dependency不能默认：

```text
safe
```

Unknown representation不能授权：

```text
Move / noalias
```

### 3. Policy 不改变语义

policy只能选择合法 realization。

它不能：

- 把 illegal Move变legal；
- 把 Move改Copy；
- 延长 lifetime；
- 改 cleanup timing；
- 创造nominal identity。

### 4. Backend 不改变语义

MLIR / LLVM不能决定：

- type identity；
- Copy / Move；
- ownership；
- cleanup；
- field semantics。

### 5. Optimization failure不能变semantic failure

representation optimization无法实现时：

```text
fallback
```

而不是修改 source semantics。

### 6. Safe analysis precision不足只能保守退化

```text
lack of proof
    ->
reject / conservative fallback
```

不能：

```text
lack of proof
    ->
permission
```

---

# 89. 当前最终状态

截至本文档：

```text
Struct Architecture:
    GREEN

Semantic Type Universe:
    GREEN

Generalized Place:
    GREEN

Aggregate Ownership:
    GREEN

Construction / Failure:
    GREEN

Cleanup Hierarchy:
    GREEN

Representation Firewall:
    GREEN

Callable Field Read / Mutate:
    GREEN

Field MoveOut:
    REJECT v0

Escaping Field Projection:
    DEFERRED / FENCED

Self-Relative Owner+View:
    DEFERRED / FENCED

Partial Move:
    DEFERRED / FENCED

Custom Destructor:
    DEFERRED / FENCED

Generic Struct:
    architecture-compatible, syntax DEFERRED

ABI / repr / FFI:
    DEFERRED

STRUCT-F:
    long-term research, non-blocking

Struct Semantic Foundation Production:
    CODE GO

Immediate Production Task:
    Semantic Type Universe Bridge

After Struct v0 Completion:
    Resume Step 240
```

---

# 90. 最后一句

DualJ Struct v0 的目标不是成为“功能最多的 Struct”。

它的目标是先建立一个：

```text
nominally correct
identity-safe
ownership-safe
lifetime-safe
cleanup-safe
representation-independent
future-extensible
```

的 aggregate semantic core。

Struct v0 故意不开放 partial Move、self-relative owner+view、escaping field projection、custom destructor 等高复杂度能力，是为了让：

```text
ValueInstance
OwnerCarrier
Place
Dependency
Cleanup
Type Universe
```

这些真正的语言地基先完全闭合。

一旦这套 core production 完成并通过最终 adversarial audit：

> **停止扩 Struct，恢复 Step 240。**

Advanced aggregate factorization、regional borrowing、nominal boundary protocols、BDD/SAT/TN analysis 等，则进入独立的 `STRUCT-F` 长期研究线，不再阻塞 DualJ runtime 主线。
