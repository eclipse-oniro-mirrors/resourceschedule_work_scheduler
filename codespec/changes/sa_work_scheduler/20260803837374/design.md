# Design

## 需求基线摘要

> 需求基线详见 proposal.md。以下仅列出设计阶段需额外强调的要点。

本变更为 work_scheduler 新增 SA 延迟任务调度框架。核心原则：work_scheduler 仓仅提供接口和框架，不实现具体调度策略，通过 SaWorkIntfManager（dlopen 加载扩展能力 so）将 SA 延迟任务透传给扩展能力处理。涉及 WorkInfo 类层次重构（BaseWorkInfo 抽取）、IDL 变更（StartWorkForSA 新增、StopWorkForSA 参数扩展）、条件监听器可重入化、条件变化通知扩展能力。

## 代码事实基线

| 事实项 | 代码引用（文件:行） | 对设计的约束 |
|--------|-------------------|-------------|
| IWorkSchedService.idl 现有 StopWorkForSA | `frameworks/IWorkSchedService.idl:34` | `void StopWorkForSA([in] int saId)` 未被使用，可直接替换为 SaWorkInfo 参数 |
| WorkSchedulerSrvClient::StopWorkForSA | `frameworks/src/workscheduler_srv_client.cpp:277-286` | Connect() + IPC 转发模式，StartWorkForSA 须复用此模式 |
| WorkSchedulerService::StopWorkForSA | `services/native/src/work_scheduler_service.cpp:1835-1839` | 当前仅 log + return ERR_OK，需改为 IsReady() 校验 + SaWorkIntfManager 透传 |
| WorkInfo 类继承 Parcelable | `frameworks/include/work_info.h:33` | WorkInfo 直接继承 Parcelable，BaseWorkInfo 须改为继承 Parcelable，WorkInfo/SaWorkInfo 再继承 BaseWorkInfo |
| WorkInfo 公共字段 | `frameworks/include/work_info.h:392-409` | workId_、uid_、saId_、residentSa_、conditionMap_、earliestStartTime_、createTime_、deepIdleTime_ 上移到 BaseWorkInfo |
| WorkInfo 应用独有字段 | `frameworks/include/work_info.h:393-409` | bundleName_、abilityName_、persisted_、callBySystemApp_、preinstalled_、uriKey_、appIndex_、extras_、isInnerApply_、triggerType_ 保留在 WorkInfo |
| WorkInfo::Marshalling 顺序 | `frameworks/src/work_info.cpp:306-356` | workId→bundleName→abilityName→earliestStartTime→persisted→triggerType→uid→conditionMap→extras，BaseWorkInfo 须保持此顺序 |
| WorkInfo::ParseToJsonStr keys | `frameworks/src/work_info.cpp:456-502` | JSON key 不变：workId/uid/saId/resident/bundleName/abilityName/earliestStartTime/createTime/persisted/preinstalled/uriKey/conditions/parameters |
| WorkInfo::ParseFromJson | `frameworks/src/work_info.cpp:550-590` | 基类先解析公共字段，子类再解析独有字段 |
| IConditionListener::Start/Stop | `services/native/include/conditions/icondition_listener.h:41-47` | 虚函数（非纯虚），各子类 override |
| NetworkListener::Start 不可重入 | `services/native/src/conditions/network_listener.cpp:134-139` | 直接创建 subscriber 无检查，重复调用产生重复订阅 |
| NetworkListener::Stop 可重入 | `services/native/src/conditions/network_listener.cpp:141-152` | 检查 nullptr，已安全 |
| TimerListener::Start 不可重入 | `services/native/src/conditions/timer_listener.cpp:36-65` | 直接 CreateTimer 无检查 timerId_，重复调用覆盖 timerId_ 导致泄漏 |
| TimerListener::Stop 可重入 | `services/native/src/conditions/timer_listener.cpp:67-76` | 检查 timerId_ > 0，已安全 |
| ChargerListener::Start 不可重入 | `services/native/src/conditions/charger_listener.cpp:93-98` | 同 NetworkListener 模式 |
| StorageListener::Start 不可重入 | `services/native/src/conditions/storage_listener.cpp:65-70` | 同 NetworkListener 模式 |
| ScreenListener::Start 不可重入 | `services/native/src/conditions/screen_listener.cpp:96-113` | 同 NetworkListener 模式，另有 StartTimer 已有 timerId_ 检查 |
| WorkQueueManager::AddWork 中 StartListener | `services/native/src/work_queue_manager.cpp:76-78` | 新队列创建时调用 StartListener(it.first)，非 GROUP 的须移除 |
| WorkQueueManager::RemoveWork 中 StopListener | `services/native/src/work_queue_manager.cpp:97-99` | 队列空时调用 StopListener(it.first)，非 GROUP 的须移除 |
| WorkQueueManager::GetReayQueue 中 GROUP 调用 | `services/native/src/work_queue_manager.cpp:151,154` | StopListener(GROUP) + StartListener(GROUP)，保留 |
| WorkQueueManager::OnConditionChanged | `services/native/src/work_queue_manager.cpp:236-270` | 末尾须新增 SaWorkIntfManager 条件变化通知，通知前须用 ParseCondition 转换 |
| WorkQueue::ParseCondition | `services/native/src/work_queue.cpp:68-108` | 已有接口，将 (WorkCondition::Type, DetectorValue) 转换为 shared_ptr<Condition>；SaWorkIntfManager::OnConditionChanged 须接收 Condition |
| Condition 结构体 | `frameworks/include/work_condition.h:80-87` | 含 enumVal/intVal/uintVal/boolVal/strVal/timeVal 字段 |
| WorkSchedulerService 已有 CheckCallingToken | `services/native/include/work_scheduler_service.h:398` | SA 接口可复用 CheckCallingToken 校验调用方身份 |
| 错误码定义 | `utils/native/include/work_sched_errors.h:25-48` | E_SERVICE_NOT_READY=970000302、E_CLIENT_CONNECT_SERVICE_FAILED=970000301、E_INNER_ERR=970000506 均已有 |

## 设计约束

1. **JSON/Marshalling 格式兼容**：BaseWorkInfo 抽取后 WorkInfo 的 JSON 字段 key 和 Marshalling 字段顺序不可变更（BR-5, BR-4）
2. **IDL 直接替换**：StopWorkForSA 现有接口未被使用，IDL 参数可直接替换，无需保留旧签名（BR-6）
3. **不做业务校验**：work_scheduler 仓仅校验服务就绪状态，任务参数校验和业务逻辑由扩展能力处理（AC-1.1, AC-2.1）
4. **条件监听器 GROUP 保留**：非 GROUP 类型的 StartListener/StopListener 调用移除，GROUP 类型保留（BR-7）
5. **文件换行符 CRLF**：新增文件必须使用 CRLF 换行符
6. **条件编译兼容**：charger_listener.cpp 在 `POWERMGR_BATTERY_MANAGER_ENABLE` 条件编译内，可重入化修改须在条件编译块内

## 非目标

- 不修改 interfaces/kits/ 下的 .d.ts / NAPI 声明——不影响应用开发者
- 不改变现有应用延迟任务的创建、调度、持久化行为

## 方案概述

采用**dlopen 动态加载 + 直接调用**架构。在 services/sa/ 目录新增 SaWorkIntfManager，WorkSchedulerService 在收到 SA 延迟任务请求时，仅校验服务就绪状态，然后直接调用 SaWorkIntfManager 的对应接口，SaWorkIntfManager 内部通过函数指针将 SaWorkInfo 透传给扩展能力。

数据模型方面，采用**类层次重构**策略：将 WorkInfo 中应用与 SA 延迟任务的公共字段上移到新增的 BaseWorkInfo 基类，WorkInfo 和 SaWorkInfo 分别继承 BaseWorkInfo 并保留各自独有字段。Marshalling 和 JSON 解析采用**分层调用**：基类先处理公共字段，子类再处理独有字段，保证现有格式不变。

条件监听器方面，采用**幂等守卫**策略：在各监听器的 Start() 方法入口添加状态检查（commonEventSubscriber != nullptr 或 timerId_ > 0 时直接返回 true），使连续调用不产生重复资源。WorkQueueManager 在 AddListener 时直接调用 Start() 启动监听器，AddWork 中移除 StartListener 调用（已在 AddListener 时启动），RemoveWork 中删除 StopListener 调用（监听器不再停止），OnConditionChanged 末尾通过 WorkQueue::ParseCondition 将 DetectorValue 转换为 Condition 后通知 SaWorkIntfManager。

## 架构图

```mermaid
graph TD
    subgraph "Client (frameworks)"
        WSC[WorkSchedulerSrvClient]
        WSC -->|IPC| ISS[IWorkSchedService Proxy]
    end

    subgraph "Server (services/native + services/sa)"
        ISS2[IWorkSchedService Stub]
        WSS[WorkSchedulerService]
        ISS2 --> WSS
        WSS -->|check IsReady| WSS
        WSS -->|call| SIM[SaWorkIntfManager]

        WQM[WorkQueueManager]
        WQM -->|OnConditionChanged| WQM
        WQM -->|notify| SIM
        CL[ConditionListeners]
        CL -->|OnConditionChanged| WQM
    end

    subgraph "Extension (dlopen)"
        SIM -->|dlopen + dlsym| EXT
        EXT -->|function pointers| SIM
    end

    subgraph "Data Model (frameworks)"
        BWI[BaseWorkInfo] -->|继承| WI[WorkInfo]
        BWI -->|继承| SWI[SaWorkInfo]
    end
```

## 类图

```mermaid
classDiagram
    class Parcelable {
        <<interface>>
        +Marshalling(Parcel) bool
    }

    class BaseWorkInfo {
        +workId_ : int32_t
        +uid_ : int32_t
        +saId_ : int32_t
        +residentSa_ : bool
        +conditionMap_ : map
        +earliestStartTime_ : int32_t
        +createTime_ : uint64_t
        +deepIdleTime_ : int32_t
        +GetWorkId() int32_t
        +GetUid() int32_t
        +GetSaId() int32_t
        +MarshallingBase(Parcel) bool
        +ParseFromJsonBase(json) bool
    }

    class WorkInfo {
        +bundleName_ : string
        +abilityName_ : string
        +persisted_ : bool
        +callBySystemApp_ : bool
        +extras_ : WantParams
        +Marshalling(Parcel) bool
        +ParseFromJson(json) bool
    }

    class SaWorkInfo {
        +Marshalling(Parcel) bool
        +Unmarshalling(Parcel) SaWorkInfo*
        +ParseFromJson(json) bool
        +ConvertToJson(json) void
    }

    class SaStrategyLevel {
        <<enumeration>>
        WORK_START
        WORK_EXECUTE_TIMEOUT
        WORK_STOP_BY_CONDITION
        WORK_STOP_BY_REACH_THRESHOLD
        WORK_STOP_BY_PREEMPTED
        WORK_STOP_BY_TIMEOUT
        WORK_STOP_BY_SA
        WORK_STOP_BY_SA_LOAD_FAIL
        WORK_STOP_BY_DEPEND_START
        WORK_STOP_BY_CLOUD_UPDATE
    }

    class SaWorkIntfManager {
        -handle_ : void*
        -startWorkForSA_ : FuncPtr
        -stopWorkForSA_ : FuncPtr
        -onConditionChanged_ : FuncPtr
        -onDump_ : FuncPtr
        +Init() bool
        +UnInit() void
        +StartWorkForSA(SaWorkInfo) int32_t
        +StopWorkForSA(SaWorkInfo, bool, bool) int32_t
        +OnConditionChanged(Type, Condition) void
        +Dump(args, result) void
    }

    class IConditionListener {
        <<interface>>
        +Start() bool
        +Stop() bool
        +OnConditionChanged(Type, DetectorValue) void
    }

    class NetworkListener {
        -commonEventSubscriber : shared_ptr
        +Start() bool
        +Stop() bool
    }

    class TimerListener {
        -timerId_ : uint64_t
        +Start() bool
        +Stop() bool
    }

    Parcelable <|.. BaseWorkInfo
    BaseWorkInfo <|-- WorkInfo
    BaseWorkInfo <|-- SaWorkInfo
    SaWorkInfo *-- SaStrategyLevel
    IConditionListener <|.. NetworkListener
    IConditionListener <|.. TimerListener
```

## 模块影响

| 模块/路径 | 影响类型 | 设计决策 |
|-----------|---------|---------|
| `services/sa/include/sa_work_intf_manager.h`（新增） | 新增 | DD-1, DD-2 |
| `services/sa/src/sa_work_intf_manager.cpp`（新增） | 新增 | DD-2 |
| `services/sa/BUILD.gn`（新增） | 新增 | — |
| `frameworks/sa/include/sa_work_info.h`（新增） | 新增 | DD-3 |
| `frameworks/include/base_work_info.h`（新增） | 新增 | DD-3 |
| `frameworks/include/work_info.h`、`src/work_info.cpp` | 变更 | DD-3 |
| `frameworks/include/workscheduler_srv_client.h`、`.cpp` | 变更 | DD-4 |
| `frameworks/IWorkSchedService.idl` | 变更 | DD-4, DD-7 |
| `services/native/include/work_scheduler_service.h`、`.cpp` | 变更 | DD-4 |
| `services/native/include/work_queue_manager.h`、`.cpp` | 变更 | DD-5 |
| `services/native/include/conditions/*.h`、`src/conditions/*.cpp` | 变更 | DD-6 |
| `services/zidl/`（IDL 生成代码） | 自动生成 | — |
| `frameworks/sa/BUILD.gn`（新增）、`frameworks/BUILD.gn` | 变更 | — |

## 实现入口

| Entry Point | 代码引用（文件:行） | 当前职责 | 调用方 | 被调用方 | 预期变更 |
|-------------|-------------------|----------|--------|----------|----------|
| WorkSchedulerSrvClient::StartWorkForSA | `frameworks/src/workscheduler_srv_client.cpp`（新增方法） | N/A（新增） | SA 调用方 | IWorkSchedService Proxy | 新增：Connect() + IPC 转发 StartWorkForSA |
| WorkSchedulerSrvClient::StopWorkForSA | `frameworks/src/workscheduler_srv_client.cpp:277` | Connect + IPC 转发 StopWorkForSA(saId) | SA 调用方 | IWorkSchedService Proxy | 参数从 saId 改为 SaWorkInfo + needCancel + workDone |
| WorkSchedulerService::StartWorkForSA | `services/native/src/work_scheduler_service.cpp`（新增方法） | N/A（新增） | IPC Stub | SaWorkIntfManager | 新增：IsReady() 校验 + SaWorkIntfManager::StartWorkForSA 透传 |
| WorkSchedulerService::StopWorkForSA | `services/native/src/work_scheduler_service.cpp:1835` | log + return ERR_OK | IPC Stub | SaWorkIntfManager | 改为：IsReady() 校验 + SaWorkIntfManager::StopWorkForSA 透传 |
| SaWorkIntfManager::Init | `services/sa/src/sa_work_intf_manager.cpp`（新增） | N/A（新增） | WorkSchedulerService 初始化 | dlopen/dlsym | 新增：dlopen + dlsym 三个函数符号 |
| WorkQueueManager::AddListener | `services/native/src/work_queue_manager.cpp:40` | 添加监听器到 listenerMap_ | 内部调用 | listener->Start() | emplace 后直接调用 listener->Start() 启动监听器（AC-5.3） |
| WorkQueueManager::AddWork | `services/native/src/work_queue_manager.cpp:66` | 添加任务到队列 | 内部调用 | StartListener | 移除 StartListener(it.first) 调用（已在 AddListener 时启动）（AC-5.3） |
| WorkQueueManager::RemoveWork | `services/native/src/work_queue_manager.cpp:88` | 移除任务 | 内部调用 | StopListener | 删除 StopListener(it.first) 调用（监听器不再停止）（AC-5.3） |
| WorkQueueManager::OnConditionChanged | `services/native/src/work_queue_manager.cpp:236` | 条件变化处理 + 转发 OnConditionReady | ConditionListeners | WorkSchedulerService | 末尾新增：用 WorkQueue::ParseCondition 将 DetectorValue 转为 Condition，调用 SaWorkIntfManager::OnConditionChanged（AC-4.1） |
| NetworkListener::Start | `services/native/src/conditions/network_listener.cpp:134` | 创建 subscriber 并订阅 | WorkQueueManager | CommonEventManager | 入口添加 commonEventSubscriber != nullptr 守卫（AC-5.1） |
| TimerListener::Start | `services/native/src/conditions/timer_listener.cpp:36` | 创建 Timer 并启动 | WorkQueueManager | TimeServiceClient | 入口添加 timerId_ > 0 守卫（AC-5.1） |
| ChargerListener::Start | `services/native/src/conditions/charger_listener.cpp:93` | 创建 subscriber 并订阅 | WorkQueueManager | CommonEventManager | 入口添加 commonEventSubscriber != nullptr 守卫（AC-5.1） |
| StorageListener::Start | `services/native/src/conditions/storage_listener.cpp:65` | 创建 subscriber 并订阅 | WorkQueueManager | CommonEventManager | 入口添加 commonEventSubscriber != nullptr 守卫（AC-5.1） |
| ScreenListener::Start | `services/native/src/conditions/screen_listener.cpp:96` | 创建 subscriber 并订阅 | WorkQueueManager | CommonEventManager | 入口添加 commonEventSubscriber != nullptr 守卫（AC-5.1） |
| WorkInfo::Marshalling | `frameworks/src/work_info.cpp:306` | 序列化 WorkInfo | IPC | Parcel | 改为先调 BaseWorkInfo::MarshallingBase 再写独有字段 |
| WorkInfo::ParseFromJson | `frameworks/src/work_info.cpp:550` | JSON 解析 WorkInfo | 持久化/配置 | nlohmann::json | 改为先调 BaseWorkInfo::ParseFromJsonBase 再解析独有字段 |
| SaWorkInfo::Marshalling/ParseFromJson | `frameworks/sa/`（新增） | N/A | IPC/持久化 | Parcel/json | 新增：基类 + SA 独有字段分层处理 |

## 既有模式复用

| Pattern | 参考代码（文件:行） | 复用方式 | 适用 Task |
|---------|-------------------|----------|-----------|
| Client Connect + IPC 转发 | `frameworks/src/workscheduler_srv_client.cpp:277-286`（StopWorkForSA） | StartWorkForSA 复用 lock_guard + Connect() + iWorkSchedService_-> 转发模式 | StartWorkForSA 客户端实现 |
| Service IsReady 校验 | `services/native/src/work_scheduler_service.cpp`（现有 StartWork 等方法） | StartWorkForSA/StopWorkForSA 复用 IsReady() 检查模式 | Service 端接口实现 |
| Parcelable Marshalling/Unmarshalling | `frameworks/src/work_info.cpp:306-406` | SaWorkInfo 复用 WorkInfo 的 Marshalling/Unmarshalling 模式，分层调用 | SaWorkInfo 序列化实现 |
| JSON 解析模式 | `frameworks/src/work_info.cpp:550-590` | SaWorkInfo 复用 ParseFromJson 的 contains + is_xxx + get 模式 | SaWorkInfo JSON 解析实现 |
| 监听器 Start/Stop 模式 | `services/native/src/conditions/network_listener.cpp:134-152` | 各监听器可重入化复用 Stop() 的 nullptr 检查模式，应用到 Start() | 监听器可重入化 |
| DetectorValue → Condition 转换 | `services/native/src/work_queue.cpp:68-108`（WorkQueue::ParseCondition） | OnConditionChanged 末尾复用 ParseCondition 将 DetectorValue 转为 Condition 后传给 SaWorkIntfManager | 条件变化通知扩展 |

## 关键设计决策

| 决策 ID | 问题 | 推荐方案 | 备选方案 | 选择理由 |
|---------|------|----------|----------|---------|
| DD-1 | SaWorkIntfManager 调用模式 | 位于 `services/sa/`，调用方直接调用 StartWorkForSA/StopWorkForSA/OnConditionChanged；内部检查函数指针非空后才调用，为空时安全返回 | 方案B：暴露 IsAvailable() 供调用方检查 | 调用方代码更简洁；可用性检查是内部实现细节，不应暴露为公共接口 |
| DD-2 | SaWorkIntfManager 加载扩展能力的方式 | 通过 dlopen 加载扩展能力 libworksched_ext.z.so ，dlsym 获取三个函数符号，通过函数指针调用 | 方案B：通过 singleton + Register/Get 方式 | 扩展能力与 service 在同一进程但不同 so，singleton 跨 so 不共享；dlopen 在 service 进程内直接加载扩展 so，函数指针调用无跨进程开销 |
| DD-3 | BaseWorkInfo 抽取策略 | 将 workId_、uid_、saId_、residentSa_、conditionMap_、earliestStartTime_、createTime_、deepIdleTime_ 及其 getter/setter 上移到 BaseWorkInfo（继承 Parcelable）；Marshalling/JSON 分层调用：基类先处理公共字段，子类再处理独有字段 | 方案B：SaWorkInfo 不继承 BaseWorkInfo，独立持有所有字段 | 公共字段上移避免代码重复；分层 Marshalling/JSON 保证现有格式不变（BR-4, BR-5）；conditionMap_ 上移因 SA 任务也需条件 |
| DD-4 | StartWorkForSA/StopWorkForSA 服务端处理 | 仅校验 IsReady()，然后直接调用 SaWorkIntfManager::StartWorkForSA/StopWorkForSA 透传；不做参数校验和业务处理 | 方案B：在 work_scheduler 仓内做基础参数校验 | 需求明确"work_schedule 仓不实现具体调度策略"；业务校验由扩展能力负责；work_scheduler 仅做透传 |
| DD-5 | WorkQueueManager 条件监听器生命周期 | AddListener 中 emplace 后直接调用 listener->Start() 启动监听器；AddWork 中移除 StartListener(it.first) 调用（已在 AddListener 时启动）；RemoveWork 中删除 StopListener(it.first) 调用（监听器不再停止，扩展能力复用）；GetReayQueue 中 GROUP 的 Stop/Start retrigger 保留 | 方案B：新增 StartAllListener 统一遍历启动 | StartAllListener 调用时机不好控制；AddListener 时启动更自然，监听器注册即工作；RemoveWork 不停止监听器因为扩展能力还要使用这些监听 |
| DD-6 | 监听器可重入化实现方式 | 各 Start() 入口添加幂等守卫：commonEventSubscriber-based 监听器检查 `commonEventSubscriber != nullptr`；TimerListener 检查 `timerId_ > 0`；已启动则直接返回 true | 方案B：添加 started_ bool 标志位 | 复用现有字段作为状态指示，无需新增成员变量；Stop() 已用同样模式（检查 nullptr/ID）且已安全；最小改动 |
| DD-7 | SaWorkInfo IDL sequenceable 声明 | 在 IWorkSchedService.idl 新增 `sequenceable sa_work_info..OHOS.WorkScheduler.SaWorkInfo;`，使 SaWorkInfo 可通过 IPC 传递 | 方案B：通过 WorkInfo 传递 SA 信息 | SaWorkInfo 独立类型，继承 BaseWorkInfo 公共字段；独立 sequenceable 更清晰 |

## 状态归属与不变量

### Ownership

- **SaWorkIntfManager 持有 dlopen 句柄和函数指针**
  - Owner: SaWorkIntfManager（位于 services/sa/，持有 `void* handle_` 和三个函数指针）
  - 创建时机: WorkSchedulerService 初始化时调用 SaWorkIntfManager::Init()
  - 清理触发: SaWorkIntfManager 析构时 dlclose(handle_)
  - 只读消费者: WorkSchedulerService（调用 StartWorkForSA/StopWorkForSA）、WorkQueueManager（调用 OnConditionChanged）
  - 不变量: handle_ 要么为 nullptr（未加载或加载失败），要么指向有效的 dlopen 句柄；函数指针要么全为 nullptr，要么全为有效地址
  - 验证方法: AC-3.1, AC-3.2, AC-3.3
  - 关联 AC: AC-3.1, AC-3.2, AC-3.3

- **BaseWorkInfo 字段所有权**
  - Owner: WorkInfo 或 SaWorkInfo 实例（各自拥有自己的字段副本）
  - 创建时机: WorkInfo/SaWorkInfo 构造时
  - 清理触发: WorkInfo/SaWorkInfo 析构时
  - 不变量: BaseWorkInfo 的公共字段在 WorkInfo 和 SaWorkInfo 中语义一致（workId_、uid_、saId_ 等）
  - 验证方法: AC-6.1, AC-6.2（WorkInfo 兼容性）、AC-6.3, AC-6.4（SaWorkInfo 序列化）
  - 关联 AC: AC-6.1~6.4

### Concurrency

- **SaWorkIntfManager 注册并发**
  - 同步模型: mutex（Register 和 Get 需要 lock_guard 保护）
  - 不变量: Register 和 Get 不会并发读到中间状态
  - 验证方法: UT 并发场景测试
  - 关联 AC: AC-3.1, AC-3.2

- **WorkQueueManager listenerMap_ 并发**
  - 同步模型: 已有 `ffrt::mutex mutex_`（`work_queue_manager.h:132`），AddListener 中 Start() 和 OnConditionChanged 须在锁内或已加锁上下文调用
  - 不变量: listenerMap_ 遍历期间不被修改
  - 关联 AC: AC-4.1, AC-5.3

### Compatibility

- **WorkInfo JSON 格式兼容**
  - 状态格式: JSON key 不变（workId/uid/saId/resident/bundleName/abilityName/earliestStartTime/createTime/persisted/preinstalled/uriKey/conditions/parameters/parametersType）
  - API 兼容: WorkInfo 的 public/protected 方法签名不变（仅继承关系变更）
  - 默认行为兼容: WorkInfo 构造、Marshalling、ParseFromJson 行为不变
  - 不变量: 变更前后的 JSON 字符串解析结果一致
  - 验证方法: AC-6.1（ParseFromJson 兼容）、AC-6.2（Marshalling 往返兼容）
  - 关联 AC: AC-6.1, AC-6.2

- **条件监听器行为兼容**
  - Start() 行为不变（守卫仅在已启动时跳过）
  - Stop() 行为不变（已有检查）
  - 不变量: 调用语义与变更前一致
  - 验证方法: AC-5.1, AC-5.2
  - 关联 AC: AC-5.1, AC-5.2

## DFX 设计

### DFX 故障模式分析

> 涉及仓库：resourceschedule_work_scheduler

| 仓库 | 状态 | 理由 |
|------|------|------|
| resourceschedule_work_scheduler | NO_DFX_KNOWLEDGE | 仓内无 DFX 知识（fmea.yaml 不存在，docs/dfx/ 目录不存在） |

不涉及。本仓无 FMEA 知识库（`fmea.yaml` 不存在，`docs/dfx/` 目录不存在），无法进行故障模式匹配。

## 安全基础检查

> proposal.md 安全/权限维度 = 「是」（SA 级 IPC 接口，跨进程通信）

### 信任边界交叉分析

| 交互类型 | 边界描述 | 通信双方 | 权限管控机制 | 关联 AC |
|---------|----------|----------|-------------|---------|
| 跨进程（IPC） | StartWorkForSA / StopWorkForSA IPC 调用 | SA 调用方 → WorkSchedulerService | 复用现有 CheckCallingToken()（`work_scheduler_service.h:398`）校验调用方 SA 身份 | AC-1.1, AC-2.1 |
| 跨进程（IPC） | SaWorkInfo 通过 IPC 传递（Marshalling） | SA 调用方 → WorkSchedulerService | Parcelable 序列化，无敏感数据 | AC-6.4 |
| 动态加载（dlopen） | SaWorkIntfManager dlopen 加载扩展能力 so（so 名见 DD-2） | WorkSchedulerService → 扩展能力 so | so 路径硬编码，由系统分区部署；dlsym 符号须匹配三个函数签名 | AC-3.1, AC-3.2 |

### 基础安全要求检查

| 检查项 | 检查结果 | 说明/措施 |
|--------|----------|-----------|
| 加密算法合规 | N/A | 本次变更不涉及加密 |
| 密钥管理安全 | N/A | 本次变更不涉及密钥 |
| 随机数安全 | N/A | 本次变更不涉及随机数 |
| 输入验证完备 | ✅ | SA 接口仅校验服务就绪状态；业务参数校验由扩展能力负责； |
| 错误处理安全 | ✅ | 扩展能力未注册时返回 E_INNER_ERR 不崩溃（EB-3）；服务未就绪时返回 E_SERVICE_NOT_READY（EB-2）；不打印 SaWorkInfo 内容 |
| 配置安全 | N/A | 本次变更不涉及配置安全 |

### 敏感数据处理

本次变更不涉及敏感数据处理。SaWorkInfo 包含 workId、uid、saId、条件、依赖关系等调度参数，均为系统调度元数据，非用户敏感数据。

### 深度威胁分析（如需）

本次变更仅需上述基础检查，未触发深度威胁分析。理由：
- 新增 IPC 接口仅限 SA 调用，通过 CheckCallingToken 校验身份
- 不处理敏感用户数据（无 PII/凭证/密钥）
- 不涉及网络暴露面（纯本地 IPC）
- 不涉及授权变更（复用现有 token 校验机制）
- 不涉及合规要求

## 时序设计

### StartWorkForSA 时序

```mermaid
sequenceDiagram
    participant SA as System Ability
    participant WSC as WorkSchedulerSrvClient
    participant Proxy as IWorkSchedService Proxy
    participant Stub as IWorkSchedService Stub
    participant WSS as WorkSchedulerService
    participant SIM as SaWorkIntfManager
    participant EXT as 扩展能力 so

    SA->>WSC: StartWorkForSA(SaWorkInfo)
    WSC->>WSC: lock_guard + Connect()
    alt Connect 失败
        WSC-->>SA: E_CLIENT_CONNECT_SERVICE_FAILED
    end
    WSC->>Proxy: StartWorkForSA(SaWorkInfo) [IPC]
    Proxy->>Stub: OnRemoteRequest
    Stub->>WSS: StartWorkForSA(SaWorkInfo)
    WSS->>WSS: IsReady()
    alt 未就绪
        WSS-->>SA: E_SERVICE_NOT_READY
    end
    WSS->>SIM: StartWorkForSA(SaWorkInfo)
    SIM->>EXT: function pointer call
    EXT-->>SIM: 处理完成
    SIM-->>WSS: 返回
    WSS-->>SA: ERR_OK
```

### 条件变化通知扩展时序

```mermaid
sequenceDiagram
    participant CL as ConditionListener
    participant WQM as WorkQueueManager
    participant WQ as WorkQueue
    participant WSS as WorkSchedulerService
    participant SIM as SaWorkIntfManager

    CL->>WQM: OnConditionChanged(type, DetectorValue)
    WQM->>WQM: GetReayQueue(type, val)
    WQM->>WSS: OnConditionReady(readyWorks)
    Note over WQM: 现有应用任务处理逻辑不变
    WQM->>WQ: ParseCondition(type, val)
    WQ-->>WQM: shared_ptr<Condition>
    WQM->>SIM: OnConditionChanged(type, Condition)
    Note over WQM: 内部检查函数指针，为空则跳过
```

## 风险与缓解

| 风险 | 可能性 | 影响 | 缓解措施 |
|------|--------|------|----------|
| BaseWorkInfo 抽取导致 WorkInfo JSON/Marshalling 格式破坏 | 中 | 高（持久化数据不可读） | 分层调用保证顺序不变；AC-6.1/6.2 回归测试覆盖 |
| RemoveWork 不再停止监听器导致资源不释放 | 低 | 中（内存泄漏） | 监听器在析构函数中已调用 Stop()（如 network_listener.cpp:131）；监听器生命周期由 WorkQueueManager 管理 |
| 扩展能力未注册时 SA 调用失败 | 中 | 低（返回 E_INNER_ERR，不崩溃） | EB-3 空指针保护；SA 可重试或检查扩展能力状态 |
| StopWorkForSA IDL 参数变更影响 IPC 兼容 | 低 | 低（接口未被使用） | 需求确认未使用；IDL 生成代码自动同步 |
| 条件监听器 Start 幂等守卫遗漏部分监听器 | 低 | 中（特定监听器重复 Start 仍出问题） | 逐个审查所有 listener 子类（battery_level/battery_status/group 须一并修改） |

## 验证思路

AC 级验证用例与测试设计详见 spec.md「验证与测试设计」表。以下为设计层面额外关注的验证项：

| 验证场景 | 方法 | 通过标准 |
|----------|------|----------|
| 现有应用延迟任务回归 | 现有 workinfo_test + workschedulerservice_test 全通过 | 无回归 |
| 构建 | `hb build --build-target work_scheduler` | 构建通过 |
| 测试 | `hb build --build-target test_work_scheduler_all` | 受影响 UT 全通过 |

> 兼容性验证详见 spec.md 兼容性声明章节。