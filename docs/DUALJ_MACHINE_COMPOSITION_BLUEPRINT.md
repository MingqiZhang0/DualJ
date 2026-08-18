# DualJ Machine Composition
## Persistent Domains / Sub-CPUs / Memory Regions / Domain Lock / Safe Tunnels / Coupled Parallel Computation

**Status:** Long-term Product & Architecture Blueprint Draft  
**Project:** DualJ  
**Scope:** Machine composition, persistent execution domains, hardware-backed resource partitioning, safe cross-domain communication, GUI parallel orchestration, and `.policy` integration.

---

# 0. 文档定位

这份文档记录 DualJ 关于 **Machine Composition（机器组合 / 机器重构）** 的长期设计思想。

它不是当前 `A ? B! ? C` Result Alternatives 的实现规范，也不意味着这些功能应立刻开始编码。

它的目标是把目前已经形成的一整套思路完整保存下来，避免未来遗失最重要的设计边界。

核心愿景是：

> DualJ 不只允许用户“写程序”。
>
> DualJ 还允许用户把一台真实或模拟计算机当成可组织、可划分、可命名、可保护、可连接、可长期保存的计算资源。
>
> 用户可以像管理文件夹一样管理自己的计算域，但 Domain 本身不是文件夹。
>
> 用户可以划分 CPU、内存、地址空间、Sub-CPU、设备资源，并把它们组织成长期存在的 Execution Domains。
>
> 不同 Domain 默认彼此隔离；跨 Domain 数据流必须通过显式、可审计、可关闭、可恢复的 Safe Tunnel。
>
> 所有这些“机器如何执行程序”的决定属于 `.policy`，而不是 `.duj` 的应用语义。

---

# 1. 最核心的 DualJ 宪法边界

Machine Composition 必须服从 DualJ 已有的核心原则：

```text
.duj
    WHAT

.policy
    HOW
```

`.duj` 定义：

- 程序真正计算什么；
- 函数与数据的语义；
- 哪个计算需要哪个权威数据；
- 数据依赖；
- 数值结果；
- 应用层控制流；
- 应用层可观察结果。

`.policy` 定义：

- 在哪一个 CPU / Sub-CPU 上运行；
- 是否分成多个 Execution Domain；
- 内存放在哪里；
- 使用哪个 NUMA node；
- 是否固定虚拟地址；
- 是否使用专门 Progress Sub-CPU；
- 是否开启 Safe Tunnel；
- 哪些数据可以穿 Tunnel；
- Tunnel 使用什么 buffer；
- Tunnel 如何等待和推进；
- cache / bandwidth / affinity / scheduling；
- 是否要求 HARD Domain Lock；
- 如何实现并行；
- 如何实现跨设备或跨 Domain 的数据传输。

因此：

> 删除 `.policy` 后，`.duj` 的程序含义必须仍然成立。

AUTO 或 Reference 模式必须能够找到一种合法执行方式，哪怕性能更低。

---

# 2. Machine Composition 的总体愿景

用户打开 DualJ 后，不只是看到：

```text
Projects
Code
Terminal
```

还可以进入：

```text
Machine
```

Machine 是一个独立的一等工作区。

概念结构：

```text
DualJ Machine
│
├── Hardware
│   ├── Physical CPUs
│   ├── GPUs
│   ├── NUMA Nodes
│   ├── Memory
│   ├── Cache
│   ├── Devices
│   └── Capability Report
│
├── Sub-CPUs
│
├── Memory Regions
│
├── Execution Domains
│
├── Safe Tunnels
│
├── Backup Domains / Vaults
│
├── Simulated Devices
│
├── Parallel Workspaces
│
└── Runtime / Profiling
```

用户不是在写一堆：

```text
sched_setaffinity
mbind
cgroup
cpuset
resctrl
mmap
futex
```

而是直接操作：

```text
Domain
Sub-CPU
Memory Region
Safe Tunnel
```

底层平台相关的复杂工作由 DualJ Machine 后台实现。

---

# 3. Execution Domain 是什么

Execution Domain 是一个：

> **长期存在、具有永久身份、代表一组命名机器资源和执行用途的持久对象。**

它不是：

```text
Folder
Process
Thread
Temporary Allocator
Build Artifact
Project Directory
One-time Runtime Option
```

它也不是：

```text
“某次运行使用 CPU 0-7”
```

这种瞬时配置。

例如用户创建：

```text
Floquet
```

以后：

```text
Floquet
```

成为这台 DualJ Machine 中一个长期存在的对象。

它可以拥有：

```text
Floquet
├── Sub-CPU
├── Memory Regions
├── Domain Lock Policy
├── Safe Tunnel Definitions
├── Current Hardware Binding
├── Runtime History
├── Benchmark History
├── Backup Policy
└── Persistent Identity
```

---

# 4. Domain 像文件夹一样管理，但本质不同

用户体验应类似：

```text
New Domain
Rename
Open
Pin
Duplicate Configuration
Export
Delete
Properties
```

用户可以在侧栏看到：

```text
Execution Domains

Floquet
Scattering
MonteCarlo
Data Analysis
Background
```

这种长期性非常重要。

用户应该感觉：

> “Floquet 是我这台机器里长期存在的一块计算区域。”

而不是：

> “Floquet 是我每次运行都重新填写的一组 flags。”

但是：

> Domain 不是文件夹。

文件夹组织文件。

Domain 组织：

- 计算资源；
- 内存；
- 处理器；
- 安全边界；
- 通信能力；
- 运行策略。

---

# 5. Persistent Identity

每个 Domain 应拥有永久 ID。

例如：

```text
DomainID:
    domain_7f3a...

Canonical Name:
    Floquet

Display Name:
    Floquet

Created:
    2026-08-17
```

内部引用必须优先使用：

```text
DomainID
```

而不是名称。

这样用户重命名：

```text
Floquet
→
Floquet Main
```

不会破坏：

- policy 引用；
- benchmark history；
- Tunnel；
- Memory Region；
- Sub-CPU；
- backup；
- hardware binding。

---

# 6. Domain 不随进程消失

关闭 DualJ IDE、不运行程序、重新编译、切换项目或重启机器，都不删除 Domain。

Domain 消失的正常情况只有：

```text
user explicitly deletes it
```

或者：

```text
persistent storage is truly lost/corrupted beyond recovery
```

因此 Domain Registry 必须按长期用户数据对待。

---

# 7. Domain Registry

逻辑模型应是：

```text
Persistent Machine Registry
```

内部可以使用：

```text
database
journal
manifest
checksum
snapshot
transaction
schema version
```

但这些是 backing storage。

用户看到的是一等对象：

```text
ExecutionDomain
SubCPU
MemoryRegion
SafeTunnel
```

而不是文件夹本身。

---

# 8. Domain Collection 与资源嵌套

GUI 可以允许：

```text
Physics
├── Floquet
├── Scattering
└── MonteCarlo
```

其中 `Physics` 可以只是 `Collection / Group`。

不要因为 GUI 像文件夹，就让所有 Domain 默认形成资源继承关系。

真正的资源 containment 必须显式建立。

---

# 9. Sub-CPU

Sub-CPU 是：

> 用户创建的长期逻辑处理器对象。

统一候选：

```text
ProcessorTarget
├── PhysicalCPU
├── PhysicalGPU
├── HardwareBackedSubCPU
├── ScheduledSubCPU
├── SimulatedCPU
└── UserDefinedProcessor
```

---

# 10. Hardware-backed Sub-CPU

例：

```text
FloquetCPU

Backing:
    Hardware CPU 0-7

Mode:
    Exclusive
```

如果平台能真正 enforce exclusive CPU partition，则 UI 才能显示“exclusive hardware-backed”。

---

# 11. Scheduled Sub-CPU

例如：

```text
FloquetCPU
    70%

AnalysisCPU
    30%
```

这不是两个物理 CPU。

UI 必须显示：

```text
Scheduled Sub-CPU
Shared Physical Backing
```

不能伪造物理隔离。

---

# 12. Simulated Sub-CPU

模拟 CPU/GPU 与真实处理器使用同一 target/device 抽象。

用户可创建现实不存在的拓扑：

```text
CustomCPU
├── SubCPU A
├── SubCPU B
└── ControlCPU
```

模拟 backend 优先保证语义和可审计性，不冒充真实 benchmark。

---

# 13. Sub-CPU 递归划分

例如：

```text
PhysicsCPU
├── FloquetCPU
│   ├── DriveCPU
│   ├── SolverCPU
│   └── AnalysisCPU
│
└── ScatteringCPU
```

若：

```text
PhysicsCPU = CPU 0-15
```

则所有 child 必须满足：

```text
Resources(child) ⊆ Resources(parent)
```

---

# 14. Exclusive / Shared / Scheduled / Simulated

Sub-CPU 必须明确模式：

```text
exclusive
shared
scheduled
simulated
```

两个 sibling 不能同时 exclusive 占用同一硬件资源。

---

# 15. Memory Region

Memory Region 是长期命名的逻辑内存区域。

例如：

```text
FloquetState
FloquetWorkspace
FloquetOutput
ScatteringState
SharedConstants
```

它也应有永久 ID。

---

# 16. Progressive Memory Control

普通用户：

```text
Name: FloquetState
Size: 16 GiB
```

高级：

```text
NUMA: Node 0
Alignment: 2 MiB
Huge pages: preferred
```

专家：

```text
Virtual Address: 0x600000000000
Mode: Fixed
```

---

# 17. 地址种类必须明确

GUI 必须区分：

```text
Virtual Address
Physical Address
Device Address
GPU Address Space
Simulated Address
```

不能把虚拟地址伪装成真实 DRAM 物理地址。

---

# 18. Managed vs Fixed Address

## Managed

只要求：

```text
16 GiB
```

每次启动实际 VA 可以不同。

## Fixed

要求：

```text
0x600000000000
```

若冲突：

```text
STATUS: ADDRESS CONFLICT
```

不能偷偷换地址。

---

# 19. Physical Address Expert Mode

真正 physical-address control 是 target capability。

普通桌面 user-space 环境不应假装拥有这一能力。

Bare metal、privileged runtime、simulated CPU 等以后可以支持。

---

# 20. Domain 的资源组成

```text
ExecutionDomain
├── ComputeSet
├── MemoryRegions
├── ResourcePolicy
├── Isolation
├── Communication Policy
└── Work Binding
```

---

# 21. Persistent Identity 与 Current Realization

永久保存：

```text
Floquet
12 dedicated threads
16 GiB local memory
```

当前运行可能映射：

```text
CPU 0-11
NUMA 0
VA 0x6A...
```

下次运行可能改变实际 binding，但 Domain identity 不变。

---

# 22. Exact Hardware Requirement

若用户 `require exact cores 0..11`，硬件不可用时：

```text
Domain remains
STATUS: UNBOUND
```

不能偷偷改成别的 cores。

---

# 23. Hardware Change

换 CPU/GPU/RAM 后 Domain 仍存在，只可能变成：

```text
NEEDS_REBIND
UNBOUND
PARTIALLY_AVAILABLE
CONFLICT
```

---

# 24. Domain Lock

核心不变量：

> 一个 Domain 中运行的程序，默认只能访问自己拥有或被明确授权共享的资源。

默认不能：

- 写其他 Domain private memory；
- 改其他 Domain registry；
-改其他 Domain CPU binding；
-读写其他 Domain private files；
-使用其他 Domain devices；
-解锁自己；
-修改全局 Machine authority。

---

# 25. Capability-first

使用：

```text
default DENY
explicit GRANT
```

而不是“默认全开 + blacklist”。

---

# 26. HARD Lock 不是 allocator 分区

如果真要承诺 A 的程序 bug 不直接写坏 B，HARD 模式最终必须有真实 OS/hardware isolation backing。

候选包括：

```text
separate address spaces
worker process isolation
private mappings
filesystem sandbox
privilege restriction
CPU containment
device isolation
```

---

# 27. Lock Levels

候选：

```text
UNLOCKED
ISOLATED
HARD_LOCKED
```

---

# 28. HARD Lock Fail Closed

用户要求 HARD 而 target 无法建立时：

```text
RUN REJECTED
```

绝不 silent fallback 成弱隔离。

---

# 29. Persistent Lock Intent

永久保存的是：

```text
Requested Lock Level
```

每次 activation 都重新建立并验证实际保护。

---

# 30. LOCK BROKEN

若运行中隔离条件失效：

```text
LOCK STATE: BROKEN
```

应阻止错误地继续展示为安全状态。

---

# 31. Child Capability Monotonicity

真正 nested resource/domain hierarchy 若存在：

```text
Capabilities(child) ⊆ Capabilities(parent)
```

child 不能重新打开 parent 禁止的能力。

---

# 32. Crash Containment

理想：

```text
Floquet CRASHED
Scattering RUNNING
Analysis RUNNING
Machine Service RUNNING
```

---

# 33. Machine Service

候选：

```text
DualJ Machine Service
├── Domain Registry
├── Resource Planner
├── Isolation Manager
├── Tunnel Manager
├── Backup Manager
└── Domain Workers
```

Domain 自己不持有管理 authority。

---

# 34. Safe Tunnel

Safe Tunnel 是：

> 在 Domain Lock 墙上显式建立的受控通信通道。

原则：

```text
Hole in the wall, not removal of the wall.
```

---

# 35. 默认无跨域通信

两个 Domain 默认没有任何直接 communication edge。

需要通信必须存在显式 Tunnel 或其他被批准的 shared capability。

---

# 36. Communication 属于 `.policy`

这是关键原则：

> Communication is execution policy, not application semantics.

`.duj` 描述：

```text
B consumes authoritative data X produced by A.
```

`.policy` 决定：

```text
same-domain local
shared worker
Safe Tunnel
CPU-GPU transfer
future network transport
```

---

# 37. `.duj` 不写 Domain send/wait/receive

不应因为 Machine Composition 把：

```duj
send(...)
wait(...)
receive(...)
```

变成普通应用代码里必须出现的 Domain 通信指令。

运行时这些机制由 policy lowering 生成。

---

# 38. Tunnel ON / OFF

用户可以运行前选择：

```text
Tunnel ON
Tunnel OFF
```

如果 `.duj` 仍然存在跨 Domain dependency，而 policy 又强制拆 Domain 且 Tunnel OFF：

```text
POLICY INVALID
RUN REJECTED
```

关闭 Tunnel 不会删除数据依赖。

---

# 39. Tunnel Persistent Definition

Tunnel 可以有永久 ID 和名称：

```text
TunnelID: tunnel_...
Name: FloquetAnalysis
Endpoint A: Floquet
Endpoint B: Analysis
```

但 actual mappings/buffers 每次运行重新建立。

---

# 40. Data Permission

用户可以选：

```text
Allowed Data

[x] SelfEnergy
[x] MomentumGrid
[ ] RawWavefunction
[ ] PrivateSolverCache
```

---

# 41. Permission != Transport Legality

用户允许某对象，并不代表 compiler 一定可以安全运输。

仍需检查：

```text
ownership
lifetime
View
storage dependency
target capability
```

---

# 42. 更窄的数据白名单

未来可支持：

```text
type-level allow
data-object-level allow
explicit deny
```

例如：

```text
allow data scattering.self_energy
deny data scattering.private_cache
```

---

# 43. Tunnel Endpoint Addresses

用户可以看到甚至专家可以指定：

```text
Floquet endpoint:
    0x600010000000

Analysis endpoint:
    0x710020000000
```

两个 Domain 的虚拟地址无需相同。

---

# 44. Control Region + Data Region

Tunnel 不应只是一块无结构 shared RW memory。

候选：

```text
Control Region
Data Region
```

Control 保存：

```text
state
generation
sequence
payload size
message type
ready
closed
fault
checksum
```

---

# 45. Doorbell / Wait Address

Tunnel 可以有一个明确的 wait/notification word：

```text
Doorbell Address
```

例如 generation 从 41 变 42 后 wake receiver。

---

# 46. 双向 Tunnel = 两个单向 Lane

更安全：

```text
Lane A→B
    A writer
    B reader

Lane B→A
    B writer
    A reader
```

而不是一块双方任意 RW 的 memory。

---

# 47. Lane Layout

候选：

```text
Control Block
Doorbell
Ring Metadata
Payload Slots
```

每个 lane 尽量保持窄 authority。

---

# 48. 默认 Message Passing

即使 backend 用 shared memory，普通程序收到的应该是自己 Domain 内合法的 ordinary data。

不要默认把共享指针暴露进 `.duj`。

---

# 49. Pointer / View 默认不能直接穿 Tunnel

私人 pointer / View 依赖 private StorageObject，不得被 Tunnel 洗掉 lifetime/provenance。

---

# 50. Bulk Transfer

巨大矩阵等未来可使用：

```text
Machine-Service-controlled TransferRegion
```

而不是直接暴露 sender private memory。

---

# 51. Backpressure

Tunnel 必须有 capacity。

例如：

```text
256 MiB
```

满时需要 wait/backpressure，不能无限增长，更不能突破 Domain memory limit。

---

# 52. Tunnel 开启前 Backup

当前核心思想：

> Safe Tunnel ACTIVE 前，参与 Domain 必须有经过验证的一致恢复点。

这是逻辑安全要求。

---

# 53. Backup Vault / Backup Domain

备份应由参与 Domain 之外的受控 authority 持有。

参与者不能随意修改/删除自己的 pre-open snapshot。

---

# 54. Quiescent Checkpoint

不能在：

```text
half move
half write
half publish
```

状态拿一致 checkpoint。

需要 safe point：

```text
QUIESCE
CHECKPOINT
VERIFY
```

---

# 55. Backup 的逻辑要求与物理实现分离

逻辑上：

```text
Verified Recoverable Checkpoint Required
```

物理上可以是：

```text
full copy
copy-on-write
incremental snapshot
dedupe
verified delta
```

这样避免 100+ GiB Domain 每次 Tunnel 都做傻瓜完整复制。

---

# 56. Recovery Scope 必须明确

Backup 不意味着整个外部世界可回滚。

例如：

```text
Private Memory: YES
Managed Persistent Data: YES
Tunnel State: YES
External Device Effects: NO
Network Effects: NO
```

---

# 57. Tunnel Lifecycle

候选：

```text
CLOSED
↓
REQUESTED
↓
QUIESCING
↓
CHECKPOINTING
↓
VERIFYING_BACKUP
↓
CREATING_CHANNEL
↓
INSTALLING_CAPABILITIES
↓
VERIFYING_LOCK
↓
ACTIVE
```

---

# 58. Tunnel Fail Closed

任何前置步骤失败：

```text
TUNNEL NOT OPENED
```

不能半开。

---

# 59. Tunnel Broken

出现 peer crash、checksum mismatch、protocol mismatch、mapping failure 等：

```text
Tunnel BROKEN
```

但 Domain isolation 仍然成立。

---

# 60. Coupled Domain Execution

Safe Tunnel 最有价值的用途之一，是形成真正的耦合并行计算。

不是简单：

```text
fork
parallel
join
```

而是：

```text
A runs
B runs

A needs B1
A waits

B continues
B publishes B1

A resumes

later B needs A2
B waits

A produces A2

B resumes
```

---

# 61. 等待的是 task，不一定是 Domain

例如：

```text
Floquet Domain

F0 RUNNING
F1 WAITING FOR SelfEnergy
F2 RUNNING
F3 READY
```

Domain 仍为：

```text
RUNNING
```

---

# 62. 两个核心 Transfer / Progress 模型

必须特别保存：

```text
1. Cooperative Waiting
2. Dedicated Progress Sub-CPU
```

它们是同一个 `.duj` dependency 的两个 `.policy` realization。

---

# 63. 模型一：Cooperative Waiting

当某 task 缺数据：

```text
task parks
worker released
scheduler runs other ready work
```

优点：

```text
no dedicated CPU cost
good for small machines
good for low communication frequency
```

---

# 64. Cooperative != Busy Spin

不能默认为：

```text
while (!ready) {}
```

正确模型是 task park / scheduler progress。

短 spin + sleep 之类属于 runtime optimization。

---

# 65. 模型二：Dedicated Progress Sub-CPU

例如：

```text
FloquetCPU
├── ComputeCPU
│   CPU 0-6
└── TunnelCPU
    CPU 7
```

TunnelCPU 专门：

```text
wait
send
receive
validate
copy/stage
checksum
wake compute tasks
communication progress
```

---

# 66. Dedicated Progress 的价值

允许：

```text
computation
and
communication
```

真正 overlap。

尤其适合：

```text
high communication frequency
highly coupled solvers
latency-sensitive pipelines
large machines
```

---

# 67. 两个模型共享同一 `.duj`

`.duj` 不知道：

```text
cooperative
progress CPU
```

`.policy` 选择：

```text
communication.progress = cooperative
```

或者：

```text
communication.progress = subcpu(FloquetTunnelCPU)
```

---

# 68. 未来第三种：Hardware Progress

架构应允许未来：

```text
RDMA
NIC
GPU DMA
FPGA
device engine
```

作为：

```text
Hardware Progress
```

但 application dependency 不变。

---

# 69. Dynamic Dataflow Runtime

多个数据依赖可以形成 runtime task state：

```text
WAITING
READY
RUNNING
```

不需要 programmer 手写 wait loop。

---

# 70. Generation / Versioned Data

耦合 solver 可能需要：

```text
SelfEnergy generation 842
```

而不是模糊 latest。

GUI 可显示：

```text
FloquetStep #842
WAITING FOR SelfEnergy #842
```

---

# 71. `.policy` Communication 只是一个子系统

概念：

```text
policy
│
├── placement
├── memory
├── parallel
├── communication
│   ├── safe tunnels
│   ├── allowed data
│   ├── buffer sizes
│   ├── progress mode
│   ├── tunnel addresses
│   └── backup policy
├── isolation
└── optimization
```

Safe Tunnel 不是 `.policy` 的全部。

---

# 72. Required vs Preferred

若：

```text
require Domain split
```

但 Tunnel OFF 且 dependency 必须跨域：

```text
REJECT
```

若只是：

```text
prefer split
```

AUTO 可以退回同 Domain 执行。

---

# 73. GUI Parallel Workspace

用户可以 GUI 编排并行，但 GUI 不能成为第二套语义 authority。

---

# 74. Computation View

显示 WHAT：

```text
Scattering
    ── SelfEnergy ──>
Floquet
```

这反映 `.duj` dependency。

---

# 75. Policy View

显示 HOW：

```text
Scattering Domain
    ── Safe Tunnel ──>
Floquet Domain
```

显示：

```text
Tunnel ON
Allowed SelfEnergy
Progress = SubCPU
Buffer = 256 MiB
Backup = Required
```

---

# 76. Machine View

显示长期机器对象：

```text
CPU
Sub-CPU
Memory Region
Domain
Tunnel
Backup
```

---

# 77. GUI CPU 划分

例如：

```text
32 threads
████████████████████████████████
```

拖成：

```text
████████████│████████████│████████
 FloquetCPU   ScatterCPU    General
```

---

# 78. GUI Memory Map

像分区工具一样：

```text
┌────────────┬──────────────────┬───────────────┬──────────┐
│ Runtime    │ Floquet          │ Scattering    │ Free     │
└────────────┴──────────────────┴───────────────┴──────────┘
```

---

# 79. GUI Tunnel

例如：

```text
Floquet
    │
    │ Safe Tunnel
    │ SelfEnergy: B→A
    │ CouplingUpdate: A→B
    ▼
Scattering
```

显示：

```text
ON/OFF
Backup Verified
Progress Mode
Buffer Usage
Allowed Data
Current Generation
Latency
```

---

# 80. GUI Runtime State

例如：

```text
Floquet
    RUNNING

6 Running
2 Waiting
3 Ready

ProgressCPU:
    ACTIVE
```

---

# 81. GUI Timeline

未来：

```text
TIME ─────────────────────────────>

Domain A:
████████ ─WAIT─ █████████ ─SEND─ ██████

Domain B:
████████████ ─SEND─ █████ ─WAIT─ ███████
```

---

# 82. GUI Conflict Visualization

例如两个并行 task 同时 RW 同一 Buffer：

```text
CONFLICT
```

两个 task 同时只读：

```text
SAFE PARALLEL READ
```

---

# 83. GUI 不得伪造物理资源

Scheduled Sub-CPU、hardware-backed Sub-CPU、simulated Sub-CPU 必须清楚区分。

---

# 84. AUTO 建议

AUTO 可以建议：

```text
B, C, D independent
suggest parallel placement
```

但用户 Apply 后才修改 persistent policy。

---

# 85. Progressive Depth

普通：

```text
Domain + CPU count + memory size
```

高级：

```text
NUMA + Sub-CPU + Tunnel
```

专家：

```text
exact cores
fixed address
cache
bandwidth
progress engine
```

---

# 86. Capability Model

target/device 应声明：

```text
cpu_affinity
exclusive_cpu_partition
numa_binding
fixed_virtual_address
huge_pages
cache_partition
memory_bandwidth_control
hard_process_isolation
filesystem_sandbox
device_iommu_isolation
hardware_progress
```

policy 使用：

```text
require
prefer
optional
```

---

# 87. 不支持就不能假装

`require` unsupported capability：

```text
REJECT
```

`prefer` 可以 safe fallback。

---

# 88. SAME-V

不同 policy realization 必须保持 `.duj` 语义。

比较：

```text
final values
declared observable effects
required ordering
ownership/lifetime correctness
application-visible result
```

不要求：

```text
same address
same CPU
same timing
same buffer
```

---

# 89. Real-time Requirement

普通资源 placement 只影响性能。

未来若用户明确：

```text
require deadline <= 10 us
```

则这是 admissibility requirement。

无法满足就 reject。

---

# 90. Persistent History

Domain 可以积累：

```text
binding history
benchmark history
peak memory
policy history
Tunnel history
backup history
faults
profiling
```

---

# 91. Delete / Trash

删除应是显式、可审计事件。

未来可考虑：

```text
Deleted Domains / Trash
```

---

# 92. Data Reliability

Machine Registry 属于高价值长期状态，应最终具备：

```text
atomic save
journal
checksums
snapshots
recovery
schema migration
```

---

# 93. Threat Model

HARD Lock 不能承诺抵抗一切物理/内核灾难。

必须明确不自动覆盖：

```text
kernel compromise
kernel bug
hardware fault
firmware
broken IOMMU
physical memory fault
disk destruction
machine damage
```

---

# 94. Coupled Solver 示例

```text
Floquet Domain
    computes U(t)

Scattering Domain
    computes Σ(q,t)

Thermal Domain
    computes occupations
```

各自运行，只在需要具体 generation 数据时局部等待并通过 policy-defined Safe Tunnel 交换。

---

# 95. 两种通信模型的 A/B Benchmark

同一 `.duj`：

```text
Policy A:
    Cooperative

Policy B:
    Dedicated Progress Sub-CPU
```

比较：

```text
runtime
CPU utilization
waiting time
Tunnel latency
communication overlap
progress CPU cost
memory traffic
```

---

# 96. AUTO Progress Suggestion

若 runtime 发现 communication progress 开销显著，可建议：

```text
Create 1 Progress Sub-CPU?
```

用户批准后才修改 persistent policy。

---

# 97. 与 Result Alternatives 的关系

未来 Tunnel / Machine API 可以使用：

```text
TunnelClosed!
TunnelBroken!
TransportFailed!
```

等 Result Alternatives。

但 Machine Composition 不是当前 Result Alternatives 实现的一部分。

---

# 98. 当前不应立刻实现

当前应先完成 DualJ 已经进入 implementation gate 的核心语言工作。

Machine Composition 应作为独立大研究/产品线。

---

# 99. 推荐 Gate 顺序

```text
MC-0  Constitution
MC-1  Persistent Machine Registry
MC-2  Simulated Resource Backend
MC-3  GUI Machine Manager
MC-4  Real CPU Placement
MC-5  Memory / NUMA Backend
MC-6  Domain Isolation
MC-7  Safe Tunnel
MC-8  Cooperative Coupled Execution
MC-9  Dedicated Progress Sub-CPU
MC-10 Parallel Workspace
MC-11 Expert Address Management
MC-12 Cache / Bandwidth QoS
MC-13 Device / IOMMU / GPU
MC-14 Hardware Progress
```

---

# 100. 第一版刻意不做

```text
dynamic hot-plug tunnel during arbitrary execution
cross-machine distributed execution
transparent remote memory
automatic VM orchestration
general external-side-effect rollback
arbitrary device passthrough
full physical-address control on normal desktop OS
```

---

# 101. Machine Composition 宪法候选

## MC-I1

```text
.duj remains application semantic authority.
```

## MC-I2

```text
.policy may change execution realization but not application meaning.
```

## MC-I3

```text
Domain identity is persistent.
```

## MC-I4

```text
Domain private resources are inaccessible by default.
```

## MC-I5

```text
Cross-domain communication requires explicit policy capability.
```

## MC-I6

```text
Safe Tunnel does not remove Domain isolation.
```

## MC-I7

```text
Disabling a Tunnel never removes a .duj dependency.
```

## MC-I8

```text
If no legal transport realization exists, policy is rejected.
```

## MC-I9

```text
Requested HARD Lock fails closed.
```

## MC-I10

```text
Sub-CPU/resource UI must truthfully report physical, scheduled, or simulated backing.
```

## MC-I11

```text
GUI is not a second semantic authority.
```

## MC-I12

```text
Communication progress mode belongs to .policy.
```

## MC-I13

```text
Cooperative Waiting and Dedicated Progress Sub-CPU are alternative legal realizations of the same application dependency.
```

## MC-I14

```text
A verified recovery checkpoint is required before a Safe Tunnel becomes ACTIVE, subject to declared recovery scope.
```

## MC-I15

```text
Private pointer/View lifetime dependencies cannot be laundered through Tunnel transport.
```

## MC-I16

```text
Unsupported machine capability must never be faked.
```

---

# 102. 为什么这套设计有辨识度

传统系统把这些能力分散在：

```text
threads
processes
CPU affinity
NUMA
shared memory
IPC
sandboxing
cgroups
memory mapping
scheduler quotas
profilers
resource managers
```

DualJ Machine Composition 把它们重新整理成：

```text
Domain
Sub-CPU
Memory Region
Lock
Safe Tunnel
```

这些是用户可以长期形成直觉的对象。

---

# 103. “像文件夹一样”真正意味着什么

不是：

```text
Domain = folder
```

而是：

> 用户不需要先理解底层 OS 资源机制，就能长期组织自己的机器。

专家仍然可以一路钻到底。

---

# 104. 长期实验设施感

几年后用户的 Machine 中可能存在：

```text
Floquet
Scattering
CUDA Solver
Fast Sweep
Reference CPU
Old Experiment
Data Analysis
```

这些不是一次性配置，而像长期建立起来的计算实验设施。

---

# 105. 最终产品定位

Machine Composition 不是：

```text
CPU affinity panel
```

也不是普通：

```text
HPC workflow GUI
```

它更接近：

> 一套让用户重新组织、划分、保护、连接和观察计算机自身资源的机器编辑系统。

---

# 106. 当前最值得特别保留的两个模型

## Cooperative Waiting

```text
dependent task waits
Domain schedules other ready work
```

## Dedicated Progress Sub-CPU

```text
a dedicated Sub-CPU advances Safe Tunnel communication
compute Sub-CPUs continue scientific computation
```

最重要的是：

```text
same .duj
different .policy
same application semantics
different execution realization
```

这是 DualJ `WHAT / HOW` 分离理念最漂亮的具体例子之一。

---

# 107. 当前研究状态

```text
Conceptual coherence:
    STRONG

Product distinctiveness:
    HIGH

Implementation complexity:
    VERY HIGH

Immediate implementation priority:
    LOW

Long-term strategic value:
    HIGH
```

---

# 108. 一句话总结

> **DualJ Machine Composition 让用户像组织文件一样组织自己的计算机，但组织的不是文件，而是 CPU、Sub-CPU、内存、地址空间、安全边界和并行通信；`.duj` 始终定义计算本身，`.policy` 则决定这些计算如何被放置、隔离、连接和推进。**
