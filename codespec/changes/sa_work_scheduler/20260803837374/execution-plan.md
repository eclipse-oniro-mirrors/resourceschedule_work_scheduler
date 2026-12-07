# Execution Plan

## 输入状态

| 输入 | 路径 | 要求状态 |
|------|------|----------|
| Proposal | proposal.md | Approved |
| Spec | spec.md | Approved |
| Design | design.md | Approved |

## 执行原则

- **Spec** 若实现细节与 spec.md 的 AC、错误码或兼容性声明冲突，先更新 spec/design，再继续实现。
- **测试/证据先行：** 每个 Task 先写失败测试；无法单测的集成行为必须先写明可复现证据缺口。
- **任务小型化：** 一个 Task 只覆盖一个独立闭环。
- **文件边界：** Task 只能修改 Files 表列出的文件；若构建暴露额外声明或 fixture 需求，先更新本计划。
- **状态所有权唯一：** 新增状态必须明确 owner、key/index、创建时机、清理触发和只读消费者。
- **证据回填：** Task 完成后必须回填本计划「AC 到 Task 追溯」验证状态、「代码范围映射」实际文件、per-task Actual Result。
- **反伪完成：** 只补声明、只写存储结构、只覆盖 happy path、只跑非相关测试，都不能替代 AC 闭环。
- **文件换行符：** 新增文件必须使用 CRLF 换行符。
- **可交接执行：** 本计划须能被新 Agent 在无历史对话上下文下逐 Task 执行。

## AC 到 Task 追溯

| AC | 来源 | Task | 验证方式 | 验证状态 |
|----|------|------|----------|----------|
| AC-1.1 | spec.md | TASK-4 | UT: Mock SaWorkIntfManager，验证 StartWorkForSA 透传 | Pending UT |
| AC-1.2 | spec.md | TASK-4 | UT: Mock 服务未就绪，验证错误码 | Pending UT |
| AC-2.1 | spec.md | TASK-4 | UT: Mock SaWorkIntfManager，验证 StopWorkForSA 透传 | Pending UT |
| AC-2.2 | spec.md | TASK-4 | UT: Mock 服务未就绪，验证错误码 | Pending UT |
| AC-3.1 | spec.md | TASK-3 | UT: Mock dlopen 成功，验证函数指针非空 | Pending UT |
| AC-3.2 | spec.md | TASK-3 | UT: Mock dlopen 失败，验证不崩溃 | Pending UT |
| AC-3.3 | spec.md | TASK-3 | UT: Init 未成功时调用各接口，验证安全返回 | Pending UT |
| AC-4.1 | spec.md | TASK-6 | UT: 触发条件变化，验证 SaWorkIntfManager::OnConditionChanged 被调用 | Pending UT |
| AC-4.2 | spec.md | TASK-6 | UT: 未注册扩展时触发条件变化，验证不报错 | Pending UT |
| AC-5.1 | spec.md | TASK-5 | UT: 连续 Start 两次，验证无重复资源 | Pending UT |
| AC-5.2 | spec.md | TASK-5 | UT: 连续 Stop 两次，验证无异常 | Pending UT |
| AC-5.3 | spec.md | TASK-5 | UT: AddListener 后 Start 被调用；AddWork 不重复；RemoveWork 不 Stop | Pending UT |
| AC-6.1 | spec.md | TASK-2 | UT: 变更前 JSON 调用重构后 ParseFromJson，字段值一致 | Pending UT |
| AC-6.2 | spec.md | TASK-2 | UT: Marshalling→Unmarshalling 往返，字段一致 | Pending UT |
| AC-6.3 | spec.md | TASK-2 | UT: 含基类字段的 SaWorkInfo JSON，ParseFromJson 正确 | Pending UT |
| AC-6.4 | spec.md | TASK-2 | UT: SaWorkInfo Marshalling→Unmarshalling 往返，字段一致 | Pending UT |

## 实现边界

**必须实现：** IDL 变更、BaseWorkInfo/SaWorkInfo 数据模型、SaWorkIntfManager（dlopen）扩展框架、StartWorkForSA/StopWorkForSA 接口、条件监听器可重入化、OnConditionChanged 扩展通知。

**可后置：** 扩展能力的具体实现（不在本仓范围）。

**不建议延后：** 所有列出的 Task 均为主链闭环必需，不建议延后。

## 禁止项

- 每个 AC 必须有明确的验证方式。
- Agent 不得自行寻找未列出的上下文文件作为修改依据；需要新增上下文时先更新 Task。
- 不得修改 Task 列出范围外的文件。
- 不得在未通过验证时标记 Task 完成。
- 不得使用 TBD、TODO、适当处理、补充测试、参考上文等不可执行占位描述。
- 不得修改 interfaces/kits/ 下的 .d.ts / NAPI 声明。
- 不得变更 WorkInfo 现有 JSON 字段 key 和 Marshalling 字段顺序。

## Task 依赖

```mermaid
graph TD
    T1[TASK-1: IDL与声明] --> T2[TASK-2: 数据模型]
    T1 --> T3[TASK-3: dlopen管理]
    T1 --> T5[TASK-5: 监听器]
    T2 --> T3
    T2 --> T4[TASK-4: SA接口]
    T3 --> T4
    T3 --> T6[TASK-6: 条件通知]
    T5 --> T6
```

## Task 列表

| TASK ID | 目标 | 文件范围 | AC 映射 | 前置依赖 | 完成判据 | 验证命令 | 状态 |
|---------|------|----------|---------|----------|----------|----------|------|
| TASK-1 | IDL 修改与接口/数据模型声明 | IWorkSchedService.idl, sa_work_intf_manager.h, base_work_info.h, sa_work_info.h, work_info.h, BUILD.gn | — | 无 | 声明文件编译通过 | hb build --build-target work_scheduler | Pending UT |
| TASK-2 | BaseWorkInfo 抽取与 SaWorkInfo 实现 | base_work_info.cpp, work_info.cpp, sa_work_info.cpp | AC-6.1~6.4 | TASK-1 | 序列化/JSON 兼容测试通过 | hb build --build-target test_work_scheduler_all | Pending UT |
| TASK-3 | SaWorkIntfManager dlopen 实现 | services/sa/src/sa_work_intf_manager.cpp, services/sa/BUILD.gn | AC-3.1~3.3 | TASK-1, TASK-2 | dlopen 测试通过 | hb build --build-target test_work_scheduler_all | Pending UT |
| TASK-4 | StartWorkForSA/StopWorkForSA 接口实现 | workscheduler_srv_client.cpp, work_scheduler_service.cpp | AC-1.1~1.2, AC-2.1~2.2 | TASK-2, TASK-3 | SA 接口透传测试通过 | hb build --build-target test_work_scheduler_all | Pending UT |
| TASK-5 | 条件监听器可重入化与生命周期 | icondition_listener.h, network_listener.cpp, timer_listener.cpp, charger_listener.cpp, storage_listener.cpp, screen_listener.cpp, battery_level_listener.cpp, battery_status_listener.cpp, app_data_clear_listener.cpp, work_queue_manager.h, work_queue_manager.cpp | AC-5.1~5.3 | TASK-1 | 可重入+生命周期测试通过 | hb build --build-target test_work_scheduler_all | Pending UT |
| TASK-6 | OnConditionChanged 扩展通知 | work_queue_manager.cpp | AC-4.1~4.2 | TASK-3, TASK-5 | 条件通知测试通过 | hb build --build-target test_work_scheduler_all | Pending UT |

## Task 详情

### TASK-1: IDL 修改与接口/数据模型声明

**目标：** 修改 IDL 接口声明，创建新增类/接口的头文件声明，修改 WorkInfo 继承关系声明，配置构建文件。

**AC 映射：** 无（声明文件，实现验证在后续 Task）

**前置依赖：** 无

**非目标：** 不实现方法体（Marshalling/ParseFromJson/Register 等实现在后续 Task）；不修改 interfaces/kits/

**状态所有权：** 无

**任务间接口：**
- Produces: `IWorkSchedService::StartWorkForSA(SaWorkInfo)`, `IWorkSchedService::StopWorkForSA(SaWorkInfo, bool, bool)`, `SaWorkIntfManager`（Init/UnInit/StartWorkForSA/StopWorkForSA/OnConditionChanged/Dump）, `BaseWorkInfo` 继承 Parcelable, `SaWorkInfo` 继承 BaseWorkInfo, `SaStrategyLevel` enum, `sequenceable sa_work_info..OHOS.WorkScheduler.SaWorkInfo`
- Consumes: 无

**只读上下文**

| 路径 | 读取目的 |
|------|----------|
| spec.md `## API 规格定义` | 接口签名、入参、声明文件路径 |
| design.md `## 类图` | 类继承关系和方法签名 |
| frameworks/IWorkSchedService.idl | 现有 IDL 格式和 sequenceable 声明模式 |
| frameworks/include/work_info.h | 现有 WorkInfo 字段和方法（确定哪些上移到 BaseWorkInfo） |

**Files**

| 操作 | 文件 | 说明 |
|------|------|------|
| 修改 | `frameworks/IWorkSchedService.idl` | 新增 `sequenceable sa_work_info..OHOS.WorkScheduler.SaWorkInfo;`；新增 `void StartWorkForSA([in] SaWorkInfo workInfo);`；将 `void StopWorkForSA([in] int saId)` 改为 `void StopWorkForSA([in] SaWorkInfo workInfo, [in] boolean needCancel, [in] boolean workDone);` |
| 新增 | `services/sa/include/sa_work_intf_manager.h` | SaWorkIntfManager 类：Init()/UnInit()（dlopen+dlsym/dlclose）、StartWorkForSA/StopWorkForSA/OnConditionChanged/Dump（通过函数指针调用）；持有 void* handle_ 和四个函数指针成员（含 onDump_） |
| 新增 | `frameworks/include/base_work_info.h` | BaseWorkInfo 继承 Parcelable；字段：workId_、uid_、saId_、residentSa_、conditionMap_、earliestStartTime_、createTime_、deepIdleTime_；getter/setter 声明；MarshallingBase/ParseFromJsonBase 声明 |
| 新增 | `frameworks/include/sa_work_info.h` | SaWorkInfo 继承 BaseWorkInfo；SaStrategyLevel enum；Marshalling/Unmarshalling/ParseFromJson/ConvertToJson 声明（委托基类） |
| 修改 | `frameworks/include/work_info.h` | 改为继承 BaseWorkInfo；移除已上移到 BaseWorkInfo 的字段声明（workId_、uid_、saId_、residentSa_、conditionMap_、earliestStartTime_、createTime_、deepIdleTime_）；保留应用独有字段；调整拷贝构造函数 |
| 新增 | `frameworks/sa/BUILD.gn` | sa 子目录构建配置 |
| 修改 | `frameworks/BUILD.gn` | 引入 sa 子目录 |

**禁止修改文件**

| 文件/路径 | 原因 |
|-----------|------|
| interfaces/kits/ | 公共 API 红线 |
| services/zidl/ | IDL 自动生成，不手动修改 |

**Steps**

- [ ] Step 1: 修改 IWorkSchedService.idl，新增 sequenceable 声明和 StartWorkForSA，扩展 StopWorkForSA 参数。

```text
在 idl 文件中：
1. 新增 sequenceable sa_work_info..OHOS.WorkScheduler.SaWorkInfo;
2. 新增 void StartWorkForSA([in] SaWorkInfo workInfo);
3. 将 void StopWorkForSA([in] int saId) 改为 void StopWorkForSA([in] SaWorkInfo workInfo, [in] boolean needCancel, [in] boolean workDone)
```

- [ ] Step 2: 创建 services/sa/include/sa_work_intf_manager.h，声明 SaWorkIntfManager（dlopen 方式）。

```text
class SaWorkIntfManager : public DelayedSingleton<SaWorkIntfManager> {
    DECLARE_DELAYED_SINGLETON(SaWorkIntfManager)
public:
    bool Init();  // dlopen 扩展能力 so（so 名见 design.md DD-2）+ dlsym 三个符号
    void StartWorkForSA(const SaWorkInfo& workInfo);
    void StopWorkForSA(const SaWorkInfo& workInfo, bool needCancel, bool workDone);
    void OnConditionChanged(WorkCondition::Type type, std::shared_ptr<Condition> condition);
private:
    void* handle_ = nullptr;
    using StartWorkForSAFunc = void(*)(const SaWorkInfo&);
    using StopWorkForSAFunc = void(*)(const SaWorkInfo&, bool, bool);
    using OnConditionChangedFunc = void(*)(WorkCondition::Type, std::shared_ptr<Condition>);
    StartWorkForSAFunc startWorkForSA_ = nullptr;
    StopWorkForSAFunc stopWorkForSA_ = nullptr;
    OnConditionChangedFunc onConditionChanged_ = nullptr;
};
```

- [ ] Step 3: 创建 base_work_info.h，声明 BaseWorkInfo（继承 Parcelable，公共字段+方法声明）。
- [ ] Step 4: 创建 sa_work_info.h，声明 SaWorkInfo、SaStrategyLevel。
- [ ] Step 5: 修改 work_info.h，改为继承 BaseWorkInfo，移除上移字段，调整拷贝构造。
- [ ] Step 6: 创建 frameworks/sa/BUILD.gn 和 services/sa/BUILD.gn，修改 frameworks/BUILD.gn 引入子目录。
- [ ] Step 7: 运行构建验证声明编译通过。

```bash
hb build --build-target work_scheduler
```

Expected: 编译通过（声明文件无语法错误，IDL 生成代码正常）

- [ ] 回填本计划 AC 到 Task 追溯验证状态、代码范围映射、Actual Result。

**Anti-Fake Completion**

| Check | Required Evidence |
|-------|-------------------|
| AC closed | N/A（声明 Task，无直接 AC；后续 Task 验证） |
| Scope respected | 只修改 Files 表列出的文件 |
| State lifecycle complete | N/A |

**Verification**

| Command / Evidence | Expected Result | Actual Result |
|--------------------|-----------------|---------------|
| hb build --build-target work_scheduler | 编译通过 | |

**Review Handoff**

| Reviewer | Input |
|----------|-------|
| Spec Compliance | IDL 签名与 spec.md API 规格定义一致；声明文件路径与规格一致 |
| Code Quality | 头文件 include 守卫规范；命名空间 OHOS::WorkScheduler；CRLF 换行符 |

### TASK-2: BaseWorkInfo 抽取与 SaWorkInfo 实现

**目标：** 实现 BaseWorkInfo 基类方法（字段读写、Marshalling 基础部分、ParseFromJson 基础部分），修改 WorkInfo 委托基类，实现 SaWorkInfo 的完整序列化和 JSON 解析。

**AC 映射：** AC-6.1, AC-6.2, AC-6.3, AC-6.4

**前置依赖：** TASK-1（声明文件）

**非目标：** 不实现 SaWorkIntfManager（TASK-3）；不实现 SA 接口（TASK-4）

**状态所有权：**
- Owner: WorkInfo/SaWorkInfo 实例各自拥有字段副本
- 创建时机: 构造时
- 清理触发: 析构时
- 不变量: BaseWorkInfo 公共字段在 WorkInfo 和 SaWorkInfo 中语义一致
- 关联 AC: AC-6.1~6.4

**任务间接口：**
- Produces: `BaseWorkInfo::MarshallingBase(Parcel&)`, `BaseWorkInfo::ParseFromJsonBase(const json&)`, `SaWorkInfo::Marshalling/Unmarshalling`（委托基类）, `SaWorkInfo::ParseFromJson/ConvertToJson`（委托基类）
- Consumes: TASK-1 的 BaseWorkInfo/SaWorkInfo/WorkInfo 声明

**只读上下文**

| 路径 | 读取目的 |
|------|----------|
| spec.md `## 验证与测试设计` AC-6.1~6.4 | 测试名称、输入、期望输出 |
| design.md `## 代码事实基线` | WorkInfo Marshalling 顺序（workId→bundleName→abilityName→...）、JSON key 列表 |
| frameworks/src/work_info.cpp:306-356 | 现有 Marshalling 实现（移植到 BaseWorkInfo） |
| frameworks/src/work_info.cpp:456-590 | 现有 ParseToJsonStr/ParseFromJson 实现（分层调用） |

**Files**

| 操作 | 文件 | 说明 |
|------|------|------|
| 新增 | `frameworks/src/base_work_info.cpp` | BaseWorkInfo 方法实现：getter/setter、MarshallingBase（写 workId→uid→conditionMap 等公共字段）、ParseFromJsonBase（解析公共字段 JSON key） |
| 修改 | `frameworks/src/work_info.cpp` | WorkInfo 方法改为先调基类再处理独有字段；Marshalling 先调 MarshallingBase 再写 bundleName/abilityName/persisted/triggerType/extras；ParseFromJson 先调 ParseFromJsonBase 再解析独有字段。保持字段顺序和 JSON key 不变 |
| 新增 | `frameworks/src/sa_work_info.cpp` | SaWorkInfo 实现：Marshalling（委托 MarshallingBase）、Unmarshalling（委托 UnmarshallingBase）、ParseFromJson（委托 ParseFromJsonBase）、ConvertToJson（委托 ConvertToJsonBase） |
| 修改 | `frameworks/sa/BUILD.gn` | 添加 sa_work_info.cpp 源文件 |
| 修改 | `frameworks/BUILD.gn` | 添加 base_work_info.cpp 源文件 |

**禁止修改文件**

| 文件/路径 | 原因 |
|-----------|------|
| interfaces/kits/ | 公共 API 红线 |
| frameworks/IWorkSchedService.idl | TASK-1 已修改 |

**Steps**

- [ ] Step 1: 写失败测试——WorkInfo JSON 兼容测试。

```text
测试文件: frameworks/test/unittest/src/workinfo_test.cpp
测试名称: ParseFromJson_Compatible
输入: 变更前的 WorkInfo JSON 字符串（含 workId/uid/bundleName/abilityName/conditions 等）
断言: ParseFromJson 后各字段值与变更前一致
预期失败: BaseWorkInfo 未实现，编译失败或解析结果不一致
```

- [ ] Step 2: 写失败测试——SaWorkInfo 序列化测试。

```text
测试文件: frameworks/test/unittest/src/sa_work_info_test.cpp
测试名称: ParseFromJson_BaseFieldsParsed, Marshalling_Unmarshalling_Roundtrip
输入: 含基类字段的 SaWorkInfo JSON
断言: 所有公共字段正确解析；Marshalling 往返一致
预期失败: SaWorkInfo 实现不存在
```

- [ ] Step 3: 运行测试确认 RED。

```bash
hb build --build-target test_work_scheduler_all
```

Expected: 编译失败或测试失败（BaseWorkInfo/SaWorkInfo 实现不存在）

- [ ] Step 4: 实现 BaseWorkInfo——将 work_info.cpp 中的公共字段 Marshalling/ParseFromJson 逻辑移植到 base_work_info.cpp，WorkInfo 改为先调基类。

```text
关键约束（design.md 代码事实基线）：
- Marshalling 顺序不变: workId→bundleName→abilityName→earliestStartTime→persisted→triggerType→uid→conditionMap→extras
- BaseWorkInfo::MarshallingBase 写: workId, earliestStartTime, uid, conditionMap（公共字段部分）
- WorkInfo::Marshalling 在调 MarshallingBase 后写: bundleName, abilityName, persisted, triggerType, extras（独有字段）
- JSON key 不变: workId/uid/saId/resident/bundleName/abilityName/earliestStartTime/createTime/persisted/preinstalled/uriKey/conditions/parameters
```

- [ ] Step 5: 实现 SaWorkInfo——Marshalling/Unmarshalling（委托基类）、ParseFromJson/ConvertToJson（委托基类）。

```text
SaWorkInfo::Marshalling: 调用 MarshallingBase(parcel)
SaWorkInfo::ReadFromParcel: 调用 UnmarshallingBase(parcel)
SaWorkInfo::ParseFromJson: 调用 ParseFromJsonBase(value)
SaWorkInfo::ConvertToJson: 调用 ConvertToJsonBase(root)
```

- [ ] Step 6: 运行聚焦验证确认 GREEN。

```bash
hb build --build-target test_work_scheduler_all
```

Expected: AC-6.1~6.4 对应测试通过；现有 workinfo_test 全通过（无回归）

- [ ] 回填 AC 到 Task 追溯验证状态、代码范围映射、Actual Result。

**Anti-Fake Completion**

| Check | Required Evidence |
|-------|-------------------|
| AC closed | AC-6.1/6.2 正向（JSON/Marshalling 兼容）+ AC-6.3/6.4 正向（SaWorkInfo 解析/序列化）均覆盖 |
| Scope respected | 只修改 Files 表列出的文件 |
| State lifecycle complete | 字段创建（构造）、读取（getter）、清理（析构）均覆盖 |

**Verification**

| Command / Evidence | Expected Result | Actual Result |
|--------------------|-----------------|---------------|
| hb build --build-target test_work_scheduler_all | AC-6.1~6.4 测试通过；现有 workinfo_test 无回归 | |

**Review Handoff**

| Reviewer | Input |
|----------|-------|
| Spec Compliance | AC-6.1~6.4 覆盖；JSON key 和 Marshalling 顺序不变 |
| Code Quality | 分层调用清晰；CRLF 换行符；无内存泄漏 |

### TASK-3: SaWorkIntfManager dlopen 实现

**目标：** 实现 SaWorkIntfManager 的 dlopen 加载、dlsym 符号查找和三个接口的函数指针调用。

**AC 映射：** AC-3.1, AC-3.2, AC-3.3

**前置依赖：** TASK-1（SaWorkIntfManager 声明）、TASK-2（SaWorkInfo 类型定义，函数指针签名依赖）

**非目标：** 不实现扩展能力 so 本身（扩展能力负责）

**状态所有权：**
- Owner: SaWorkIntfManager（位于 services/sa/，持有 void* handle_ 和三个函数指针）
- 创建时机: WorkSchedulerService 初始化时调用 Init()
- 清理触发: SaWorkIntfManager 析构时 dlclose(handle_)
  - 只读消费者: WorkSchedulerService（调用 StartWorkForSA/StopWorkForSA）、WorkQueueManager（调用 OnConditionChanged）
- 不变量: handle_ 为 nullptr 或有效 dlopen 句柄；函数指针全 nullptr 或全有效
- 关联 AC: AC-3.1, AC-3.2, AC-3.3

**任务间接口：**
- Produces: `SaWorkIntfManager::Init()`, `SaWorkIntfManager::StartWorkForSA(SaWorkInfo&)`, `SaWorkIntfManager::StopWorkForSA(SaWorkInfo&, bool, bool)`, `SaWorkIntfManager::OnConditionChanged(Type, shared_ptr<Condition>)`
- Consumes: TASK-1 的 SaWorkIntfManager 声明，TASK-2 的 SaWorkInfo 类型

**只读上下文**

| 路径 | 读取目的 |
|------|----------|
| spec.md AC-3.1~3.3 | dlopen 成功/失败/不可用时调用的验收标准 |
| design.md DD-2 | dlopen 加载方式设计决策 |
| design.md `## 状态归属与不变量` Ownership | SaWorkIntfManager dlopen 句柄所有权 |
| design.md `## 安全基础检查` | dlopen 信任边界和安全约束 |

**Files**

| 操作 | 文件 | 说明 |
|------|------|------|
| 新增 | `services/sa/src/sa_work_intf_manager.cpp` | Init: dlopen 扩展能力 so（so 名见 design.md DD-2）+ dlsym 三个符号；StartWorkForSA/StopWorkForSA/OnConditionChanged: 内部检查函数指针非空后调用，为空时安全返回；析构: dlclose(handle_) |
| 新增 | `services/sa/BUILD.gn` | services/sa 子目录构建配置 |

**禁止修改文件**

| 文件/路径 | 原因 |
|-----------|------|
| services/sa/include/sa_work_intf_manager.h | TASK-1 已声明 |

**Steps**

- [ ] Step 1: 写失败测试。

```text
测试文件: services/test/unittest/src/sa_work_intf_manager_test.cpp
测试名称: Init_SoExists_FuncPtrValid, Init_SoNotExist_NoCrash, InitFailed_CallSafe
输入: Mock dlopen 成功（返回有效 handle）和 dlsym 成功（返回函数指针）；Mock dlopen 失败（返回 nullptr）；Init 未成功时调用各接口
断言: 成功时函数指针非空且调用正常执行；失败时不崩溃函数指针为空；Init 未成功时 StartWorkForSA/StopWorkForSA 安全返回，OnConditionChanged 跳过
预期失败: sa_work_intf_manager.cpp 不存在
```

- [ ] Step 2: 运行测试确认 RED。

```bash
hb build --build-target test_work_scheduler_all
```

Expected: 编译失败（sa_work_intf_manager.cpp 不存在）

- [ ] Step 3: 实现 SaWorkIntfManager。

```text
Init():
    handle_ = dlopen("扩展能力 so 名见 design.md DD-2", RTLD_NOW | RTLD_LOCAL);
    if (!handle_) { WS_HILOGE("dlopen failed: %{public}s", dlerror()); return false; }
    startWorkForSA_ = (StartWorkForSAFunc)dlsym(handle_, "SaWorkIntf_StartWorkForSA");
    stopWorkForSA_ = (StopWorkForSAFunc)dlsym(handle_, "SaWorkIntf_StopWorkForSA");
    onConditionChanged_ = (OnConditionChangedFunc)dlsym(handle_, "SaWorkIntf_OnConditionChanged");
    if (!startWorkForSA_ || !stopWorkForSA_ || !onConditionChanged_) {
        WS_HILOGE("dlsym failed"); dlclose(handle_); handle_ = nullptr; return false;
    }
    return true;

StartWorkForSA(workInfo): if (!startWorkForSA_) return; startWorkForSA_(workInfo);
StopWorkForSA(workInfo, needCancel, workDone): if (!stopWorkForSA_) return; stopWorkForSA_(workInfo, needCancel, workDone);
OnConditionChanged(type, condition): if (!onConditionChanged_) return; onConditionChanged_(type, condition);

~SaWorkIntfManager(): if (handle_) { dlclose(handle_); handle_ = nullptr; }
```

- [ ] Step 4: 运行聚焦验证确认 GREEN。

```bash
hb build --build-target test_work_scheduler_all
```

Expected: AC-3.1~3.3 测试通过

- [ ] 回填 AC 到 Task 追溯验证状态、代码范围映射、Actual Result。

**Anti-Fake Completion**

| Check | Required Evidence |
|-------|-------------------|
| AC closed | AC-3.1 正向（dlopen 成功 + 函数指针有效）+ AC-3.2 异常（so 不存在 + 不崩溃）+ AC-3.3 异常（Init 未成功时调用安全）均覆盖 |
| Scope respected | 只修改 Files 表列出的文件 |
| State lifecycle complete | Init（dlopen 创建）、调用（函数指针）、析构（dlclose 清理）均覆盖 |

**Verification**

| Command / Evidence | Expected Result | Actual Result |
|--------------------|-----------------|---------------|
| hb build --build-target test_work_scheduler_all | AC-3.1~3.3 测试通过 | |

**Review Handoff**

| Reviewer | Input |
|----------|-------|
| Spec Compliance | AC-3.1~3.3 覆盖；dlopen 方式与 DD-2 一致 |
| Code Quality | dlopen 失败和 dlsym 失败均处理；dlclose 在析构中调用；CRLF |

### TASK-4: StartWorkForSA/StopWorkForSA 接口实现

**目标：** 实现 WorkSchedulerSrvClient 的 StartWorkForSA 和扩展的 StopWorkForSA，实现 WorkSchedulerService 端的 IsReady 校验和 SaWorkIntfManager 透传。

**AC 映射：** AC-1.1, AC-1.2, AC-2.1, AC-2.2

**前置依赖：** TASK-2（SaWorkInfo 实现）、TASK-3（SaWorkIntfManager 实现）

**非目标：** 不实现 SA 任务的具体调度策略（扩展能力负责）

**状态所有权：** 无新增状态（复用现有 WorkSchedulerSrvClient 的 iWorkSchedService_ 和 mutex_）

**任务间接口：**
- Produces: `WorkSchedulerSrvClient::StartWorkForSA(SaWorkInfo&)`, `WorkSchedulerSrvClient::StopWorkForSA(SaWorkInfo&, bool, bool)`（扩展参数）
- Consumes: TASK-2 的 `SaWorkInfo`（Marshalling 支持 IPC 传递），TASK-3 的 `SaWorkIntfManager::StartWorkForSA/StopWorkForSA`

**只读上下文**

| 路径 | 读取目的 |
|------|----------|
| spec.md AC-1.1~1.2, AC-2.1~2.2 | SA 接口验收标准（透传+服务未就绪） |
| design.md DD-4 | 服务端仅 IsReady 校验 + SaWorkIntfManager 透传 |
| design.md `## 实现入口` | WorkSchedulerSrvClient::StopWorkForSA 现有模式（Connect+IPC） |
| frameworks/src/workscheduler_srv_client.cpp:277-286 | 现有 StopWorkForSA 实现模式（复用） |
| services/native/src/work_scheduler_service.cpp:1835-1839 | 现有 StopWorkForSA 空实现（改为透传） |

**Files**

| 操作 | 文件 | 说明 |
|------|------|------|
| 修改 | `frameworks/include/workscheduler_srv_client.h` | 新增 `ErrCode StartWorkForSA(SaWorkInfo& workInfo)` 声明；修改 `ErrCode StopWorkForSA(SaWorkInfo& workInfo, bool needCancel, bool workDone)` 参数 |
| 修改 | `frameworks/src/workscheduler_srv_client.cpp` | 新增 StartWorkForSA（lock_guard + Connect + IPC 转发）；修改 StopWorkForSA 参数从 saId 改为 SaWorkInfo+bool+bool |
| 修改 | `services/native/include/work_scheduler_service.h` | 新增 `int32_t StartWorkForSA(const SaWorkInfo& workInfo) override` 声明；修改 StopWorkForSA 参数 |
| 修改 | `services/native/src/work_scheduler_service.cpp` | 新增 StartWorkForSA（IsReady 校验 + SaWorkIntfManager::StartWorkForSA 透传）；修改 StopWorkForSA（IsReady 校验 + SaWorkIntfManager::StopWorkForSA 透传） |

**禁止修改文件**

| 文件/路径 | 原因 |
|-----------|------|
| frameworks/IWorkSchedService.idl | TASK-1 已修改 |
| frameworks/sa/include/* | TASK-1 已声明 |

**Steps**

- [ ] Step 1: 写失败测试。

```text
测试文件: frameworks/test/unittest/src/sa_work_test.cpp
测试名称: StartWorkForSA_ServiceNotReady, StopWorkForSA_ServiceNotReady
输入: Mock 服务未连接/未就绪
断言: 服务未就绪返回错误码
预期失败: StartWorkForSA 未实现；StopWorkForSA 参数未扩展
```

- [ ] Step 2: 运行测试确认 RED。

```bash
hb build --build-target test_work_scheduler_all
```

Expected: 编译失败（StartWorkForSA 不存在；StopWorkForSA 参数不匹配）

- [ ] Step 3: 实现客户端——WorkSchedulerSrvClient::StartWorkForSA 和扩展 StopWorkForSA。

```text
StartWorkForSA(SaWorkInfo& workInfo):
    std::lock_guard<std::mutex> lock(mutex_);
    ErrCode code = Connect();
    if (code != ERR_OK) return code;
    return iWorkSchedService_->StartWorkForSA(workInfo);

StopWorkForSA(SaWorkInfo& workInfo, bool needCancel, bool workDone):
    std::lock_guard<std::mutex> lock(mutex_);
    ErrCode code = Connect();
    if (code != ERR_OK) return code;
    return iWorkSchedService_->StopWorkForSA(workInfo, needCancel, workDone);
```

- [ ] Step 4: 实现服务端——WorkSchedulerService::StartWorkForSA 和修改 StopWorkForSA。

```text
StartWorkForSA(const SaWorkInfo& workInfo):
    if (!IsReady()) return E_SERVICE_NOT_READY;
    auto& saWorkIntfMgr = SaWorkIntfManager::GetInstance();
    saWorkIntfMgr.StartWorkForSA(workInfo);
    return ERR_OK;

StopWorkForSA(const SaWorkInfo& workInfo, bool needCancel, bool workDone):
    if (!IsReady()) return E_SERVICE_NOT_READY;
    auto& saWorkIntfMgr = SaWorkIntfManager::GetInstance();
    saWorkIntfMgr.StopWorkForSA(workInfo, needCancel, workDone);
    return ERR_OK;
```

- [ ] Step 5: 运行聚焦验证确认 GREEN。

```bash
hb build --build-target test_work_scheduler_all
```

Expected: AC-1.1~1.2, AC-2.1~2.2 测试通过

- [ ] 回填 AC 到 Task 追溯验证状态、代码范围映射、Actual Result。

**Anti-Fake Completion**

| Check | Required Evidence |
|-------|-------------------|
| AC closed | AC-1.1/2.1 正向（透传）+ AC-1.2/2.2 异常（服务未就绪）均覆盖 |
| Scope respected | 只修改 Files 表列出的文件 |
| State lifecycle complete | N/A（无新增状态） |

**Verification**

| Command / Evidence | Expected Result | Actual Result |
|--------------------|-----------------|---------------|
| hb build --build-target test_work_scheduler_all | AC-1.1~1.2, AC-2.1~2.2 测试通过 | |

**Review Handoff**

| Reviewer | Input |
|----------|-------|
| Spec Compliance | AC-1.1~1.2, AC-2.1~2.2 覆盖；透传语义与 DD-4 一致 |
| Code Quality | 复用 Connect+IPC 模式；IsReady 校验；空指针保护（EB-3） |

### TASK-5: 条件监听器可重入化与生命周期

**目标：** 使所有条件监听器的 Start()/Stop() 可重入（幂等），修改 WorkQueueManager 的 AddListener（注册后直接 Start）、AddWork（移除 StartListener）、RemoveWork（删除 StopListener）。

**AC 映射：** AC-5.1, AC-5.2, AC-5.3

**前置依赖：** TASK-1（声明文件）

**非目标：** 不实现 OnConditionChanged 扩展通知（TASK-6）；不改变 GetReayQueue 中的 GROUP Stop/Start retrigger 逻辑

**状态所有权：**
- Owner: 各监听器自有状态（commonEventSubscriber / timerId_）
- 不变量: Start 幂等（已启动则跳过）；Stop 幂等（已停止则跳过）
- 关联 AC: AC-5.1, AC-5.2, AC-5.3

**任务间接口：**
- Produces: 可重入的 Start()/Stop()；AddListener 后自动 Start()；AddWork 无 StartListener；RemoveWork 无 StopListener
- Consumes: TASK-1 的声明

**只读上下文**

| 路径 | 读取目的 |
|------|----------|
| spec.md AC-5.1~5.3 | 可重入和生命周期验收标准 |
| design.md DD-5, DD-6 | 监听器生命周期和可重入化设计决策 |
| design.md `## 代码事实基线` | 各监听器 Start/Stop 现有实现和不可重入原因 |
| services/native/src/conditions/network_listener.cpp:134-139 | NetworkListener::Start 不可重入（直接创建 subscriber） |
| services/native/src/conditions/timer_listener.cpp:36-65 | TimerListener::Start 不可重入（直接 CreateTimer） |
| services/native/src/work_queue_manager.cpp:40-102 | AddListener/AddWork/RemoveWork 现有实现 |

**Files**

| 操作 | 文件 | 说明 |
|------|------|------|
| 修改 | `services/native/src/conditions/network_listener.cpp` | Start() 入口添加 `if (commonEventSubscriber != nullptr) return true;` |
| 修改 | `services/native/src/conditions/timer_listener.cpp` | Start() 入口添加 `if (timerId_ > 0) return true;` |
| 修改 | `services/native/src/conditions/charger_listener.cpp` | Start() 入口添加 `if (commonEventSubscriber != nullptr) return true;`（在条件编译块内） |
| 修改 | `services/native/src/conditions/storage_listener.cpp` | Start() 入口添加 `if (commonEventSubscriber != nullptr) return true;` |
| 修改 | `services/native/src/conditions/screen_listener.cpp` | Start() 入口添加 `if (commonEventSubscriber != nullptr) return true;` |
| 修改 | `services/native/src/conditions/battery_level_listener.cpp` | Start() 入口添加幂等守卫（按其现有字段） |
| 修改 | `services/native/src/conditions/battery_status_listener.cpp` | Start() 入口添加幂等守卫（按其现有字段） |
| 修改 | `services/native/src/policy/app_data_clear_listener.cpp` | Start() 入口添加 `if (commonEventSubscriber != nullptr) return true;` |
| 修改 | `services/native/include/work_queue_manager.h` | 移除 StartListener/StopListener 私有方法声明（不再使用）；可保留供 GetReayQueue GROUP 使用 |
| 修改 | `services/native/src/work_queue_manager.cpp` | AddListener: emplace 后添加 `listener->Start();`；AddWork: 移除 `StartListener(it.first);` 调用（第 77 行）；RemoveWork: 删除 `StopListener(it.first);` 调用（第 98-99 行的 if 块） |

**禁止修改文件**

| 文件/路径 | 原因 |
|-----------|------|
| services/native/src/work_queue_manager.cpp GetReayQueue 中的 GROUP Stop/Start | 需求明确 GROUP retrigger 保留 |

**Steps**

- [ ] Step 1: 写失败测试。

```text
测试文件: services/test/unittest/src/condition_listener_test.cpp
测试名称: Start_Twice_NoDuplicate, Stop_Twice_NoException
测试文件: services/test/unittest/src/work_queue_manager_test.cpp
测试名称: AddListener_AutoStart_NoStopOnRemove
输入: 连续调用 Start() 两次；连续调用 Stop() 两次；AddListener 后检查 Start 被调用，AddWork 不重复 Start，RemoveWork 不 Stop
断言: 第二次 Start 返回 true 无重复资源；第二次 Stop 返回 true 无异常；AddListener 后 Start 被调用一次
预期失败: Start 未可重入化；AddListener 未调用 Start；RemoveWork 仍调用 Stop
```

- [ ] Step 2: 运行测试确认 RED。

```bash
hb build --build-target test_work_scheduler_all
```

Expected: 测试失败（Start 不可重入；AddListener 未 Start；RemoveWork 仍 Stop）

- [ ] Step 3: 实现各监听器 Start() 幂等守卫。

```text
每个监听器 Start() 入口添加守卫（复用 Stop() 已有的检查模式）：
- commonEventSubscriber-based (Network/Charger/Storage/Screen): if (commonEventSubscriber != nullptr) return true;
- TimerListener: if (timerId_ > 0) return true;
- BatteryLevel/BatteryStatus/Group: 按其现有字段添加对应守卫
```

- [ ] Step 4: 修改 WorkQueueManager——AddListener 后 Start，AddWork 移除 StartListener，RemoveWork 删除 StopListener。

```text
AddListener: listenerMap_.emplace(type, listener) 后添加 listener->Start();
AddWork: 移除第 77 行 if 块中的 StartListener(it.first) 调用
RemoveWork: 删除第 97-99 行 if (queueMap_.count(it.first) == 0) { StopListener(it.first); } 整个块
注意: GetReayQueue 中的 StopListener(GROUP) 和 StartListener(GROUP) 保留不动
```

- [ ] Step 5: 运行聚焦验证确认 GREEN。

```bash
hb build --build-target test_work_scheduler_all
```

Expected: AC-5.1~5.3 测试通过；现有 work_queue_manager_test 无回归

- [ ] 回填 AC 到 Task 追溯验证状态、代码范围映射、Actual Result。

**Anti-Fake Completion**

| Check | Required Evidence |
|-------|-------------------|
| AC closed | AC-5.1 正向（Start 重入）+ AC-5.2 正向（Stop 重入）+ AC-5.3 正向（AddListener Start + AddWork 不重复 + RemoveWork 不 Stop）均覆盖 |
| Scope respected | 只修改 Files 表列出的文件；GetReayQueue GROUP 逻辑不动 |
| State lifecycle complete | 监听器 Start（创建资源）、Stop（清理资源）、幂等（重复调用安全）均覆盖 |

**Verification**

| Command / Evidence | Expected Result | Actual Result |
|--------------------|-----------------|---------------|
| hb build --build-target test_work_scheduler_all | AC-5.1~5.3 测试通过；现有 listener/queue 测试无回归 | |

**Review Handoff**

| Reviewer | Input |
|----------|-------|
| Spec Compliance | AC-5.1~5.3 覆盖；与 DD-5/DD-6 一致 |
| Code Quality | 守卫模式一致（复用现有字段检查）；条件编译块内修改正确；CRLF |

### TASK-6: OnConditionChanged 扩展通知

**目标：** 在 WorkQueueManager::OnConditionChanged 末尾，通过 WorkQueue::ParseCondition 将 DetectorValue 转换为 Condition，调用 SaWorkIntfManager::OnConditionChanged 通知扩展能力。

**AC 映射：** AC-4.1, AC-4.2

**前置依赖：** TASK-3（SaWorkIntfManager）、TASK-5（WorkQueueManager 已修改）

**非目标：** 不修改 OnConditionChanged 的现有应用任务处理逻辑

**状态所有权：** 无新增状态

**任务间接口：**
- Produces: OnConditionChanged 末尾的 SaWorkIntfManager 通知（带 ParseCondition 转换）
- Consumes: TASK-3 的 `SaWorkIntfManager::OnConditionChanged`，WorkQueue::ParseCondition（已有接口）

**只读上下文**

| 路径 | 读取目的 |
|------|----------|
| spec.md AC-4.1~4.2 | 条件通知验收标准（有/无扩展能力） |
| design.md DD-5 | OnConditionChanged 末尾通知扩展 |
| design.md `## 代码事实基线` | WorkQueue::ParseCondition 签名和 Condition 结构体 |
| services/native/src/work_queue_manager.cpp:236-270 | 现有 OnConditionChanged 实现（在末尾添加通知） |
| services/native/src/work_queue.cpp:68-108 | ParseCondition 实现（已有接口，直接复用） |
| services/native/include/work_queue.h:45 | ParseCondition 声明 |

**Files**

| 操作 | 文件 | 说明 |
|------|------|------|
| 修改 | `services/native/src/work_queue_manager.cpp` | 在 OnConditionChanged 的 task lambda 末尾（service->OnConditionReady 之后）添加：获取 WorkQueue 的 ParseCondition 转换 DetectorValue→Condition；调用 SaWorkIntfManager::OnConditionChanged(type, condition)（内部检查函数指针，为空则跳过） |

**禁止修改文件**

| 文件/路径 | 原因 |
|-----------|------|
| services/native/src/work_queue.cpp | ParseCondition 已有实现，不修改 |
| services/native/include/work_queue.h | 不修改 WorkQueue |

**Steps**

- [ ] Step 1: 写失败测试。

```text
测试文件: services/test/unittest/src/work_queue_manager_test.cpp
测试名称: OnConditionChanged_NotifiesExtension, OnConditionChanged_NoExtension_NoError
输入: Mock SaWorkIntfManager 已初始化，触发条件变化；Init 未成功，触发条件变化
断言: Mock 的 OnConditionChanged(type, Condition) 被调用且 Condition 由 ParseCondition 转换；未注册时不报错且现有逻辑正常
预期失败: OnConditionChanged 未添加扩展通知
```

- [ ] Step 2: 运行测试确认 RED。

```bash
hb build --build-target test_work_scheduler_all
```

Expected: 测试失败（OnConditionChanged 未添加通知）

- [ ] Step 3: 在 OnConditionChanged 末尾添加扩展通知。

```text
在 work_queue_manager.cpp OnConditionChanged 的 task lambda 中，service->OnConditionReady(...) 调用之后添加：
1. 从 queueMap_ 中找到对应 type 的 WorkQueue
2. 调用 workQueue->ParseCondition(conditionType, conditionVal) 转换为 shared_ptr<Condition>
3. auto& saWorkIntfMgr = SaWorkIntfManager::GetInstance();
4. saWorkIntfMgr.OnConditionChanged(conditionType, condition);
   Note: 内部检查函数指针，为空则跳过
```

- [ ] Step 4: 运行聚焦验证确认 GREEN。

```bash
hb build --build-target test_work_scheduler_all
```

Expected: AC-4.1~4.2 测试通过；现有 OnConditionChanged 测试无回归

- [ ] 回填 AC 到 Task 追溯验证状态、代码范围映射、Actual Result。

**Anti-Fake Completion**

| Check | Required Evidence |
|-------|-------------------|
| AC closed | AC-4.1 正向（有扩展时通知被调用 + Condition 转换）+ AC-4.2 异常（无扩展时不报错）均覆盖 |
| Scope respected | 只修改 work_queue_manager.cpp |
| State lifecycle complete | N/A |

**Verification**

| Command / Evidence | Expected Result | Actual Result |
|--------------------|-----------------|---------------|
| hb build --build-target test_work_scheduler_all | AC-4.1~4.2 测试通过；现有条件变化测试无回归 | |

**Review Handoff**

| Reviewer | Input |
|----------|-------|
| Spec Compliance | AC-4.1~4.2 覆盖；ParseCondition 转换与 design 时序图一致 |
| Code Quality | 空指针保护（EB-4）；不改变现有应用任务处理逻辑 |

## Review Gates

| Gate | When | Required Evidence | Blocks Next Step |
|------|------|-------------------|------------------|
| Gate-1 | TASK-1 完成后 | IDL 签名一致性、声明文件编译通过 | TASK-2~6 |
| Gate-2 | TASK-2 完成后 | JSON/Marshalling 兼容验证通过、现有 workinfo_test 无回归 | TASK-4 |
| Gate-Final | 全部 Task 完成后 | 全 AC 闭环、代码范围映射回填、Actual Result 回填 | 归档 |

## 代码范围映射

| TASK ID | 文件 | 操作 |
|--------|------|------|
| TASK-1 | frameworks/IWorkSchedService.idl | 修改 |
| TASK-1 | services/sa/include/sa_work_intf_manager.h | 新增 |
| TASK-1 | frameworks/include/base_work_info.h | 新增 |
| TASK-1 | frameworks/include/sa_work_info.h | 新增 |
| TASK-1 | frameworks/include/work_info.h | 修改 |
| TASK-1 | frameworks/BUILD.gn | 修改 |
| TASK-1 | services/BUILD.gn | 修改 |
| TASK-2 | frameworks/src/base_work_info.cpp | 新增 |
| TASK-2 | frameworks/src/work_info.cpp | 修改 |
| TASK-2 | frameworks/src/sa_work_info.cpp | 新增 |
| TASK-2 | frameworks/BUILD.gn | 修改 |
| TASK-3 | services/sa/src/sa_work_intf_manager.cpp | 新增 |
| TASK-4 | frameworks/include/workscheduler_srv_client.h | 修改 |
| TASK-4 | frameworks/src/workscheduler_srv_client.cpp | 修改 |
| TASK-4 | services/native/include/work_scheduler_service.h | 修改 |
| TASK-4 | services/native/src/work_scheduler_service.cpp | 修改 |
| TASK-5 | services/native/src/conditions/network_listener.cpp | 修改 |
| TASK-5 | services/native/src/conditions/timer_listener.cpp | 修改 |
| TASK-5 | services/native/src/conditions/charger_listener.cpp | 修改 |
| TASK-5 | services/native/src/conditions/storage_listener.cpp | 修改 |
| TASK-5 | services/native/src/conditions/screen_listener.cpp | 修改 |
| TASK-5 | services/native/src/conditions/battery_level_listener.cpp | 修改 |
| TASK-5 | services/native/src/conditions/battery_status_listener.cpp | 修改 |
| TASK-5 | services/native/src/policy/app_data_clear_listener.cpp | 修改 |
| TASK-5 | services/native/include/work_queue_manager.h | 修改 |
| TASK-5 | services/native/src/work_queue_manager.cpp | 修改 |
| TASK-6 | services/native/src/work_queue_manager.cpp | 修改 |