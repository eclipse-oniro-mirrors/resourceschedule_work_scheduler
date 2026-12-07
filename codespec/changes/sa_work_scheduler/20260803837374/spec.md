# Spec

## 概述

| 属性 | 值 |
|------|-----|
| 特性名称 | SA 延迟任务调度框架 |
| 特性编号 | 20260803837374 |
| 优先级 | P1 |
| 复杂度 | 复杂（引用 proposal.md 分级判断：跨 frameworks + services 多模块，类层次重构 + IDL 变更 + 条件监听器可重入化） |
| 目标版本 | 7.1 |

## 用户故事或场景

### US-1: SA 申请延迟任务

**作为** 系统服务（SA）, 通过 StartWorkForSA 接口向 work_scheduler 申请延迟任务, **以便** 在满足条件时由调度框架统一管理后台任务执行，避免自行实现条件监听。

**验收标准：**

> work_scheduler 仓不实现具体调度策略，仅校验服务是否就绪，然后通过 SaWorkIntfManager 将 SaWorkInfo 透传给扩展能力处理。不做任务业务校验和参数校验。

- **AC-1.1:** Given work_scheduler 服务已就绪且 SaWorkIntfManager 已初始化 When SA 调用 `WorkSchedulerSrvClient::StartWorkForSA(SaWorkInfo& workInfo)` Then 服务通过 `SaWorkIntfManager::StartWorkForSA` 直接调用扩展能力透传 SaWorkInfo，返回 `ERR_OK`（0）
- **AC-1.2:** Given work_scheduler 服务未就绪 When SA 调用 `StartWorkForSA` Then 返回 `E_SERVICE_NOT_READY`（970000302）或 `E_CLIENT_CONNECT_SERVICE_FAILED`（970000301）

### US-2: SA 释放延迟任务

**作为** 系统服务（SA）, 通过 StopWorkForSA 接口释放延迟任务, **以便** 在不再需要时清理任务资源。

**验收标准：**

> 同 US-1，work_scheduler 仅校验服务是否就绪，然后通过 SaWorkIntfManager 透传给扩展能力处理。不做任务业务校验。

- **AC-2.1:** Given work_scheduler 服务已就绪且 SaWorkIntfManager 已初始化 When SA 调用 `WorkSchedulerSrvClient::StopWorkForSA(SaWorkInfo& workInfo, bool needCancel, bool workDone)` Then 服务通过 `SaWorkIntfManager::StopWorkForSA` 直接调用扩展能力透传参数，返回 `ERR_OK`（0）
- **AC-2.2:** Given work_scheduler 服务未就绪 When SA 调用 `StopWorkForSA` Then 返回 `E_SERVICE_NOT_READY`（970000302）或 `E_CLIENT_CONNECT_SERVICE_FAILED`（970000301）

### US-3: 扩展能力动态加载

**作为** WorkSchedulerService, 通过 dlopen 动态加载扩展能力 so 并调用其接口, **以便** 在服务进程内直接调用扩展能力的 SA 延迟任务处理逻辑。

**验收标准：**

- **AC-3.1:** Given 扩展能力 so 存在且导出四个函数符号 When `SaWorkIntfManager::Init()` 被调用 Then dlopen + dlsym 成功，四个函数指针均非空，调用扩展接口正常执行
- **AC-3.2:** Given 扩展能力 so 不存在 When `SaWorkIntfManager::Init()` 被调用 Then 返回 false，不崩溃，handle_ 为 nullptr，函数指针为空
- **AC-3.3:** Given Init 未成功（函数指针为空） When 调用 `StartWorkForSA`/`StopWorkForSA` Then 返回 `E_INNER_ERR`；When 调用 `OnConditionChanged`/`Dump` Then 跳过，不报错

### US-4: 条件变化通知扩展能力

**作为** 扩展能力开发者, 在条件变化时收到 SaWorkIntfManager 回调通知, **以便** 扩展能力可根据条件变化执行 SA 延迟任务的调度策略。

**验收标准：**

- **AC-4.1:** Given SaWorkIntfManager 已初始化且条件监听器正在运行 When 系统条件发生变化（如网络切换、充电状态变化）触发 `WorkQueueManager::OnConditionChanged` Then 通过 `WorkQueue::ParseCondition` 将 DetectorValue 转换为 Condition 后，调用 `SaWorkIntfManager::OnConditionChanged` 传入条件类型和 Condition
- **AC-4.2:** Given SaWorkIntfManager 未初始化成功 When 系统条件发生变化触发 `OnConditionChanged` Then 不报错，不影响现有应用延迟任务的条件处理逻辑

### US-5: 条件监听器可重入

**作为** work_scheduler 维护者, 条件监听器的 Start()/Stop() 支持可重入调用, **以便** 扩展能力可复用这些监听器而不会因重复调用产生重复对象或异常。

**验收标准：**

- **AC-5.1:** Given 某条件监听器已处于 Start 状态 When 再次调用该监听器的 `Start()` Then 返回成功（true），不创建重复的监听资源（如重复的 EventHandler、重复的 Timer）
- **AC-5.2:** Given 某条件监听器已处于 Stop 状态 When 再次调用该监听器的 `Stop()` Then 返回成功（true），不产生异常或空指针访问
- **AC-5.3:** Given WorkQueueManager 通过 AddListener 添加条件监听器 When 监听器被 emplace 到 listenerMap_ 后 Then 该监听器的 `Start()` 被调用一次；后续 AddWork 时不重复调用 StartListener；RemoveWork 时不调用 StopListener

### US-6: 数据模型兼容

**作为** work_scheduler 维护者, WorkInfo 类层次重构后现有 JSON 和 Marshalling 格式保持兼容, **以便** 已持久化的任务数据和配置文件不受影响。

**验收标准：**

- **AC-6.1:** Given BaseWorkInfo 基类抽取完成 When 对重构后的 WorkInfo 使用变更前的 JSON 字符串调用 `ParseFromJson` Then 解析结果与重构前一致（字段 key 不变：workId/uid/saId/resident/bundleName/abilityName/callBySystemApp/appIndex/earliestStartTime/createTime/persisted/preinstalled/uriKey/conditions/parameters/parametersType）
- **AC-6.2:** Given BaseWorkInfo 基类抽取完成 When 对重构后的 WorkInfo 调用 `Marshalling` 然后 `Unmarshalling` Then 序列化/反序列化结果与重构前一致（字段顺序：workId→bundleName→abilityName→earliestStartTime→persisted→triggerType→uid→conditionMap→extras）
- **AC-6.3:** Given 一个包含 SaWorkInfo 基类字段的 JSON 字符串 When 调用 `SaWorkInfo::ParseFromJson` Then 所有公共字段被正确解析
- **AC-6.4:** Given 一个 SaWorkInfo 实例 When 调用 `SaWorkInfo::Marshalling` 然后 `SaWorkInfo::Unmarshalling` Then 所有基类字段被正确序列化和反序列化

## 业务规则

| 规则 ID | 规则描述 | 约束条件 | 关联 AC |
|---------|----------|----------|---------|
| BR-1 | BaseWorkInfo 包含应用与 SA 延迟任务的公共参数 | workId、uid、conditionMap、saId、residentSa、earliestStartTime、createTime、deepIdleTime 字段及其读写方法上移到基类 | AC-6.1, AC-6.2 |
| BR-2 | WorkInfo 保留应用延迟任务独有字段 | bundleName、abilityName、persisted、callBySystemApp、preinstalled、uriKey、appIndex、extras、isInnerApply、triggerType 保留在 WorkInfo | AC-6.1, AC-6.2 |
| BR-3 | SaWorkInfo 继承 BaseWorkInfo | SaWorkInfo 继承 BaseWorkInfo 公共字段，当前无 SA 独有字段；SaStrategyLevel 枚举定义于同名头文件供扩展能力使用 | AC-6.3, AC-6.4 |
| BR-4 | JSON 解析先调用基类再调用子类 | BaseWorkInfo 先解析公共字段，WorkInfo/SaWorkInfo 再解析各自独有字段；基类与子类的字段 key 不冲突 | AC-6.1, AC-6.3 |
| BR-5 | 现有 JSON 字段 key 不可变更 | WorkInfo 现有 JSON key（workId/uid/saId/resident/bundleName/abilityName 等）必须保持不变，字段顺序可变 | AC-6.1 |
| BR-6 | StopWorkForSA 接口扩展参数复用 | 现有 IDL `StopWorkForSA([in] int saId)` 扩展为接收 SaWorkInfo 参数，接口未实际使用可直接替换 | AC-2.1 |
| BR-7 | 条件监听器在 AddListener 时启动且不再停止 | AddListener 中 emplace 后直接调用 Start()；AddWork 中移除 StartListener 调用；RemoveWork 中删除 StopListener 调用；扩展能力复用这些监听器 | AC-5.3 |
| BR-8 | SaWorkIntfManager 通过 dlopen 动态加载扩展能力 | SaWorkIntfManager 位于 services/sa/，dlopen 扩展能力 so（so 名见 design.md DD-2），dlsym 获取三个函数符号；通过函数指针直接调用扩展能力接口，调用方无需检查可用性 | AC-3.1, AC-4.1 |

## 异常与边界规则

> 错误码值见「错误码定义」表，此处仅用 EB 编号关联。

| 编号 | 场景 | 触发条件 | 系统行为 | 关联 AC |
|------|------|----------|----------|---------|
| EB-1 | SA 接口服务未连接 | WorkSchedulerSrvClient 无法获取 IWorkSchedService 代理 | 返回 E_CLIENT_CONNECT_SERVICE_FAILED | AC-1.2, AC-2.2 |
| EB-2 | SA 接口服务未就绪 | 服务代理存在但 IsReady() 返回 false | 返回 E_SERVICE_NOT_READY | AC-1.2, AC-2.2 |
| EB-3 | SA 接口扩展能力不可用 | SaWorkIntfManager Init 未成功（函数指针为空） | 返回 E_INNER_ERR，不崩溃 | AC-1.1, AC-2.1 |
| EB-4 | 条件变化通知时扩展能力不可用 | SaWorkIntfManager Init 未成功 | 跳过扩展通知，不报错，继续现有应用任务处理 | AC-4.2 |
| EB-5 | 监听器重复 Start | 监听器已 Start，再次调用 Start() | 幂等返回 true，不创建重复资源 | AC-5.1 |
| EB-6 | 监听器重复 Stop | 监听器已 Stop，再次调用 Stop() | 幂等返回 true，不产生异常 | AC-5.2 |
| EB-7 | SaWorkInfo JSON 字段缺失 | JSON 中缺少部分可选字段 | 解析成功，缺失字段保持默认值 | AC-6.3 |
| EB-8 | SaWorkInfo Marshalling 失败 | Parcel 写入失败 | Marshalling 返回 false | AC-6.4 |

## 错误码定义

> 本次变更不新增错误码。SA 延迟任务接口仅校验服务就绪状态，业务校验由扩展能力处理。以下为本特性引用的已有错误码（定义于 `utils/native/include/work_sched_errors.h`）。

| 错误码 ID | 错误码值 | 含义 | 关联 AC |
|-----------|----------|------|---------|
| E_CLIENT_CONNECT_SERVICE_FAILED | 970000301 | 客户端连接系统服务失败（已有） | AC-1.2, AC-2.2 |
| E_SERVICE_NOT_READY | 970000302 | 系统服务未就绪（已有） | AC-1.2, AC-2.2 |
| E_INNER_ERR | 970000506 | 内部错误：扩展能力未注册时无法透传（已有） | AC-1.1, AC-2.1 |
| E_PARCEL_OPERATION_FAILED | 970000201 | Parcel 操作失败：Marshalling/Unmarshalling 异常（已有） | AC-6.4 |

## API 规格定义

> 本次变更经开发者确认为"仅 innerAPI/IDL"级别，不涉及 .d.ts 公共声明，不涉及 Kit。
> 所有 API 的跨平台/元服务/卡片/FA-Stage 模型属性均不适用（innerAPI/IDL，非应用层 API）。
> 错误码见「错误码定义」表。以下为 IDL 接口和 C++ innerAPI 的规格定义。

### IDL 接口规格

#### 1. StartWorkForSA（新增）

| 规格项 | 值 |
|--------|-----|
| **声明文件** | `frameworks/IWorkSchedService.idl`（修改） |
| **API 类型** | System（InnerAPI，SA 内部接口） |
| **API 命名** | `IWorkSchedService::StartWorkForSA` |
| **入参** | `workInfo: SaWorkInfo, 必填` |
| **返回值** | void（IDL 声明），C++ 侧返回 ErrCode |
| **权限** | 无需校验 |
| **@since** | 7.1 |

#### 2. StopWorkForSA（变更：参数扩展）

| 规格项 | 值 |
|--------|-----|
| **声明文件** | `frameworks/IWorkSchedService.idl`（修改） |
| **API 类型** | System（InnerAPI，SA 内部接口） |
| **API 命名** | `IWorkSchedService::StopWorkForSA` |
| **入参** | `workInfo: SaWorkInfo, 必填`; `needCancel: boolean, 必填`; `workDone: boolean, 必填` |
| **返回值** | void（IDL 声明），C++ 侧返回 ErrCode |
| **权限** | 无需校验 |
| **@since** | 7.1 |

> **StopWorkForSA 变更说明**：现有 IDL 声明为 `void StopWorkForSA([in] int saId)`，变更为 `void StopWorkForSA([in] SaWorkInfo workInfo, [in] boolean needCancel, [in] boolean workDone)`。现有接口未被使用（需求确认），直接替换。

### C++ innerAPI 规格

> 以下类/结构体均为 Inner（部件间内部接口），编程语言 C（C++）。

#### SaWorkIntfManager（新增，服务侧 dlopen 管理类）

| 规格项 | 值 |
|--------|-----|
| **声明文件** | `services/sa/include/sa_work_intf_manager.h`（新增） |
| **职责** | dlopen 扩展能力 so（so 名见 design.md DD-2），dlsym 获取四个函数符号，通过函数指针直接调用扩展能力接口 |
| **关键接口** | `Init()`/`UnInit()`（dlopen + dlsym / dlclose）, `StartWorkForSA(const SaWorkInfo&)→int32_t`, `StopWorkForSA(const SaWorkInfo&, bool, bool)→int32_t`, `OnConditionChanged(WorkCondition::Type, shared_ptr<Condition>)`, `Dump(vector<string>&, string&)` |
| **dlsym 符号** | `StartWorkForSA`, `StopWorkForSA`, `OnConditionChanged`, `OnDump` |
| **单例模式** | `DECLARE_SINGLE_INSTANCE_BASE` / `IMPLEMENT_SINGLE_INSTANCE` |

#### BaseWorkInfo（新增基类）

| 规格项 | 值 |
|--------|-----|
| **声明文件** | `frameworks/include/base_work_info.h`（新增） |
| **继承关系** | 继承 `Parcelable`；被 `WorkInfo` 和 `SaWorkInfo` 继承 |
| **公共字段** | workId_、uid_、conditionMap_、saId_、residentSa_、earliestStartTime_、createTime_、deepIdleTime_ |
| **公共方法** | 上述字段的 getter/setter、Marshalling 基础部分、ParseFromJson 基础部分 |

#### SaWorkInfo（新增数据模型）

| 规格项 | 值 |
|--------|-----|
| **声明文件** | `frameworks/include/sa_work_info.h`（新增） |
| **继承关系** | 继承 `BaseWorkInfo`，实现 `Parcelable` |
| **独有字段** | 无（当前复用 BaseWorkInfo 全部公共字段） |
| **关键接口** | `Marshalling`/`Unmarshalling`（委托 MarshallingBase/UnmarshallingBase）、`ParseFromJson`（委托 ParseFromJsonBase）、`ConvertToJson`（委托 ConvertToJsonBase） |

#### 同文件附属类型（sa_work_info.h）

| 类型 | 种类 | 字段/枚举值 |
|------|------|------------|
| `SaStrategyLevel` | enum | WORK_START, WORK_EXECUTE_TIMEOUT, WORK_STOP_BY_CONDITION, WORK_STOP_BY_REACH_THRESHOLD, WORK_STOP_BY_PREEMPTED, WORK_STOP_BY_TIMEOUT, WORK_STOP_BY_SA, WORK_STOP_BY_SA_LOAD_FAIL, WORK_STOP_BY_DEPEND_START, WORK_STOP_BY_CLOUD_UPDATE |

#### IDL sequenceable 声明

在 `frameworks/IWorkSchedService.idl` 新增：`sequenceable sa_work_info..OHOS.WorkScheduler.SaWorkInfo;`

## 接口变更分析

> 接口详细规格（参数、返回值、错误码）见「API 规格定义」。开放级别：Inner = 部件间内部接口。

### 新增接口

| 接口名称 | 关联 AC |
|----------|---------|
| `IWorkSchedService::StartWorkForSA` | AC-1.1, AC-1.2 |
| `WorkSchedulerSrvClient::StartWorkForSA` | AC-1.1, AC-1.2 |
| `SaWorkIntfManager::Init` | AC-3.1, AC-3.2 |
| `SaWorkIntfManager::StartWorkForSA` | AC-1.1 |
| `SaWorkIntfManager::StopWorkForSA` | AC-2.1 |
| `SaWorkIntfManager::OnConditionChanged` | AC-4.1 |
| `SaWorkIntfManager::Dump` | —（补充） |
| `WorkSchedulerService::IsDumpForExt` | —（补充） |

### 变更/废弃接口

| 接口名称 | 变更类型 | 影响与迁移指引 | 关联 AC |
|----------|----------|----------------|---------|
| `IWorkSchedService::StopWorkForSA` | 参数扩展 | `int saId` → `SaWorkInfo + bool + bool`；未被使用，直接替换 | AC-2.1, AC-2.2 |
| `WorkSchedulerSrvClient::StopWorkForSA` | 参数扩展 | 同上 | AC-2.1, AC-2.2 |
| `WorkSchedulerService::StopWorkForSA` | 参数扩展 | 同上 | AC-2.1, AC-2.2 |
| `WorkQueueManager::StartListener` | 调用点移除 | AddWork 中调用移除（已在 AddListener 时启动）；不影响现有行为 | AC-5.3 |
| `WorkQueueManager::StopListener` | 调用点删除 | RemoveWork 中调用删除（监听器不再停止）；不影响现有行为 | AC-5.3 |
| `WorkInfo` | 继承关系变更 | 新增继承 BaseWorkInfo；JSON/Marshalling 格式不变 | AC-6.1, AC-6.2 |
| `IConditionListener::Start` | 可重入化 | 连续调用不产生重复对象；现有调用方不受影响 | AC-5.1 |
| `IConditionListener::Stop` | 可重入化 | 连续调用不异常；现有调用方不受影响 | AC-5.2 |

## 兼容性声明

- **已有 API 行为变更:** 是。`StopWorkForSA` 接口参数从 `int saId` 扩展为 `SaWorkInfo + bool + bool`；`WorkInfo` 类新增继承关系（继承 BaseWorkInfo）；条件监听器 Start/Stop 行为变更为可重入（幂等）。但现有接口未被使用（StopWorkForSA）或行为兼容（监听器幂等化不改变调用语义）。
- **配置文件格式变更:** 否。WorkInfo JSON 字段 key 不变，现有配置文件格式兼容。
- **数据存储格式变更:** 否。WorkInfo 持久化 JSON 格式不变（字段 key 不变）；SaWorkInfo 为新增格式，无存量数据迁移问题。

## 验证与测试设计

| AC | 关联规则 | 测试文件 | 测试名称 | 输入/触发 | 期望输出 | Red 条件 |
|----|----------|----------|----------|-----------|----------|----------|
| AC-1.1 | BR-8 | frameworks/test/unittest/src/sa_work_test.cpp | StartWorkForSA_ForwardsToExtension | Mock SaWorkIntfManager，调用 StartWorkForSA | SaWorkIntfManager::StartWorkForSA 被调用，ERR_OK | 未实现或未透传 |
| AC-1.2 | EB-1, EB-2 | 同上 | StartWorkForSA_ServiceNotReady | Mock 服务未就绪 | E_SERVICE_NOT_READY 或 E_CLIENT_CONNECT_SERVICE_FAILED | 接口未实现 |
| AC-2.1 | BR-8 | 同上 | StopWorkForSA_ForwardsToExtension | Mock SaWorkIntfManager，调用 StopWorkForSA | SaWorkIntfManager::StopWorkForSA 被调用，ERR_OK | 接口未实现或未透传 |
| AC-2.2 | EB-1, EB-2 | 同上 | StopWorkForSA_ServiceNotReady | Mock 服务未就绪 | E_SERVICE_NOT_READY 或 E_CLIENT_CONNECT_SERVICE_FAILED | 接口未实现 |
| AC-3.1 | BR-8 | services/test/unittest/src/sa_work_intf_manager_test.cpp | Init_SoExists_FuncPtrValid | Mock dlopen 成功，调用 Init | 函数指针非空，调用扩展接口正常执行 | Init 未实现或 dlopen 逻辑错误 |
| AC-3.2 | BR-8 | 同上 | Init_SoNotExist_NoCrash | Mock dlopen 失败（so 不存在） | 不崩溃，函数指针为空 | 未处理 dlopen 失败 |
| AC-3.3 | EB-3, EB-4 | 同上 | InitFailed_CallSafe | Init 未成功时调用各接口 | StartWorkForSA/StopWorkForSA 返回 E_INNER_ERR；OnConditionChanged 跳过不报错 | 未做空指针保护 |
| AC-4.1 | BR-7, BR-8 | services/test/unittest/src/work_queue_manager_test.cpp | OnConditionChanged_NotifiesExtension | Mock SaWorkIntfManager 已初始化，触发条件变化 | SaWorkIntfManager::OnConditionChanged 被调用，Condition 由 ParseCondition 转换 | 未添加扩展通知或未做 Condition 转换 |
| AC-4.2 | EB-4 | 同上 | OnConditionChanged_InitFailed_NoError | Init 未成功，触发条件变化 | 不报错，现有逻辑正常 | 扩展通知未做空指针保护 |
| AC-5.1 | EB-5 | services/test/unittest/src/condition_listener_test.cpp | Start_Twice_NoDuplicate | 连续 Start 两次 | true，无重复资源 | Start 未可重入化 |
| AC-5.2 | EB-6 | 同上 | Stop_Twice_NoException | 连续 Stop 两次 | true，无异常 | Stop 未可重入化 |
| AC-5.3 | BR-7 | services/test/unittest/src/work_queue_manager_test.cpp | AddListener_AutoStart_NoStopOnRemove | AddListener 后检查 Start；AddWork 不重复 Start；RemoveWork 不 Stop | Start 被调用一次，RemoveWork 后无 Stop | AddListener 未调用 Start 或 RemoveWork 仍调用 Stop |
| AC-6.1 | BR-1, BR-4, BR-5 | frameworks/test/unittest/src/workinfo_test.cpp | ParseFromJson_Compatible | 变更前 JSON 字符串 | 字段值与重构前一致 | BaseWorkInfo 抽取破坏了 JSON key |
| AC-6.2 | BR-1, BR-4 | 同上 | Marshalling_Unmarshalling_Compatible | Marshalling→Unmarshalling | 字段一致 | 基类 Marshalling 顺序改变 |
| AC-6.3 | BR-3, BR-4, EB-7 | frameworks/test/unittest/src/sa_work_info_test.cpp | ParseFromJson_BaseFieldsParsed | 含基类字段的 SaWorkInfo JSON | 所有公共字段正确解析 | ParseFromJson 未实现 |
| AC-6.4 | BR-3, EB-8 | 同上 | Marshalling_Unmarshalling_Roundtrip | SaWorkInfo 往返 | 基类字段一致 | Marshalling 未实现 |

> AC → 实现文件 + Task + 验证状态的映射见 `execution-plan.md`「AC 到 Task 追溯」+「代码范围映射」。