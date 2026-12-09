---
target_release: 7.1
change_type: new-feature
req: "20260803837374"
author: ""
date: ""
status: Draft
---

# Proposal

## 背景与问题

work_scheduler 组件当前仅支持应用（三方/系统应用）通过 `StartWork`/`StopWork` 接口申请和释放延迟任务，不支持 SA（System Ability）直接申请延迟任务。SA 作为系统服务，同样存在条件触发、时效性要求不高的后台任务调度需求（如系统服务的数据预取、低频同步等），但目前缺少对应的接口和框架支撑。

现有 `IWorkSchedService.idl` 中已有 `StopWorkForSA([in] int saId)` 接口声明，但未实际使用，且仅支持按 saId 停止，无法承载 SA 延迟任务的完整信息。需要在此基础上扩展，构建完整的 SA 延迟任务调度框架。

### US-1: SA 申请延迟任务
- **角色**：系统服务（SA）
- **业务触发**：SA 需要在满足特定条件（网络、充电、空闲等）时执行后台任务
- **业务价值**：为系统服务提供统一的后台任务调度入口，避免各 SA 自行实现条件监听和调度逻辑，降低系统功耗和资源竞争

### US-2: 扩展能力接入
- **角色**：work_scheduler_ext 扩展能力开发者
- **业务触发**：扩展能力需要注册到 work_scheduler，处理 SA 延迟任务的具体调度策略
- **业务价值**：通过抽象接口 + 注册管理模式，解耦 work_scheduler 基础框架与扩展调度策略，支持独立演进

## 初始分级判断

> 变更类型见 frontmatter `change_type`（new-feature）。次要类型：refactor（WorkInfo 类层次重构）。

| 判断项 | 结果 | 依据 |
|--------|------|------|
| 变更类型 | new-feature | 新增 SA 延迟任务调度能力，此前不存在；次要 refactor：WorkInfo → BaseWorkInfo 类层次抽取 |
| 复杂度 | 复杂 | 涉及类层次重构、IDL 变更、条件监听器可重入化、新增抽象接口框架，跨 frameworks + services 多模块 |
| 涉及仓数量 | 1 | 仅 resourceschedule_work_scheduler 本仓；work_scheduler_ext 为后续扩展，本次不交付 |
| 是否涉及 Public/System API | 是（System innerAPI/IDL） | IDL 新增 StartWorkForSA、扩展 StopWorkForSA 参数； |
| 是否涉及安全/性能关键路径 | 是 | 新增 SA 级 IPC 入口（跨进程），条件变化回调路径新增扩展通知 |
| 是否跨 SIG | 否 | 仅 resourceschedule 子系统内部 |

## 目标

1. **SA 延迟任务接口**：在 `WorkSchedulerSrvClient` 新增 `StartWorkForSA` 接口，复用并扩展现有 `StopWorkForSA` 接口参数，支持 SA 申请和释放延迟任务
2. **扩展能力框架**：新增 `SaWorkIntfManager` 接口管理类，位于 `services/sa/` 目录，支持扩展能力接口调用
3. **数据模型重构**：新增 `BaseWorkInfo` 基类，将应用与 SA 延迟任务的公共参数及读写功能上移；`WorkInfo` 继承 `BaseWorkInfo` 保留应用独有字段；新增 `SaWorkInfo` 继承 `BaseWorkInfo` 承载 SA 延迟任务信息
4. **JSON/Marshalling 兼容**：`BaseWorkInfo`、`WorkInfo` 现有 JSON 解析格式不变（字段 key 不变、字段顺序可变），基类与子类分层调用解析
5. **SA 交互状态**：在 `SaWorkInfo` 同文件中定义 `SaStrategyLevel` 枚举，定义条件满足/条件不满足/被抢占/超时/SA停止等状态
6. **条件监听器可重入化**：`WorkQueueManager` 新增 `StartAllListener` 接口；移除非 GROUP 类型的 `StopListener`/`StartListener` 调用；各子监听器的 `Start()`/`Stop()` 支持可重入
7. **条件变化通知扩展**：`WorkQueueManager::OnConditionChanged` 末尾调用 `SaWorkIntfManager` 接口通知扩展能力

## 非目标

- **不实现 SA 具体调度策略**：SA 延迟任务的具体调度策略由扩展能力实现，本次仅提供框架和接口透传
- **不实现扩展能力本身**：ISaWorkIntf 的具体实现后续交付，本次仅定义抽象接口和注册管理
- **不修改应用公共 API**：不涉及 `interfaces/kits/` 下的 .d.ts / NAPI 声明变更，不影响应用开发者使用方式
- **不改变现有应用延迟任务行为**：WorkInfo 类层次重构后，应用延迟任务的创建、调度、持久化行为保持不变

## 1+8 设备差异规格

> work_scheduler 为系统级调度服务，SA 延迟任务框架在设备形态间无差异。下表逐项确认。

| 设备/差异项 | 是否存在差异 | 差异说明 |
|-------------|--------------|----------|
| phone | 否 | 共用基线：SA 延迟任务框架全设备一致，接口、数据模型、条件监听行为相同 |
| tablet | 否 | 共用基线：同 phone |
| pc/2in1 | 否 | 共用基线：同 phone |
| wearable | 否 | 共用基线：同 phone；条件类型受设备能力限制（如无充电状态），但框架行为一致 |
| tv | 否 | 共用基线：同 phone |
| car | 否 | 共用基线：同 phone |
| default | 否 | 共用基线：同 phone |
| 功能差异（非品类划分） | 否 | SA 延迟任务框架为纯软件框架层，不依赖设备硬件特性差异 |

## Agent Scope Guard

> 约束 AI/Agent 的探索和修改边界。若需要突破边界，先更新本 proposal 并获得确认。

| 维度 | 范围/限制 | 需人工确认的触发条件 |
|------|-----------|----------------------|
| 允许仓库 | resourceschedule_work_scheduler（本仓） | |
| 允许模块/目录 | `frameworks/`（新增 sa/ 子目录、work_info、workscheduler_srv_client、IWorkSchedService.idl）、`services/native/`（work_queue_manager、work_scheduler_service）、`services/zidl/`（IDL 生成代码）、`utils/native/`（常量/错误码） | 如需修改 `interfaces/kits/` 须确认（公共 API 红线） |
| 禁止修改项 | `interfaces/kits/` 下的 .d.ts / NAPI 声明；WorkInfo/WorkStatus 现有 JSON 字段 key；现有应用延迟任务的公共行为 | 如需变更 JSON 字段 key 须确认（持久化兼容红线） |
| 外部依赖/网络访问 | 无新增网络访问 | 如需引入新外部依赖须确认 |

## 成功标准

| 标准 | 可观察指标 | 验证方式 |
|------|-----------|---------|
| SA 可通过 StartWorkForSA 接口申请延迟任务 | SA 调用后任务被 work_scheduler 服务接收并记录 | UT 验证 WorkSchedulerSrvClient.StartWorkForSA 调用链；IPC 打桩测试 |
| SA 可通过 StopWorkForSA 接口释放延迟任务 | SA 调用后任务被移除 | UT 验证 WorkSchedulerSrvClient.StopWorkForSA 调用链 |
| 扩展能力可通过 SaWorkIntfManager 进行调用 | 可通过 SaWorkIntfManager 进行调用 | UT 验证 SaWorkIntfManager 获取 |
| 条件监听器 Start/Stop 可重入 | 连续调用两次 Start/Stop 不产生重复对象或异常 | UT 验证监听器可重入性 |
| 现有应用延迟任务功能不受影响 | 应用延迟任务的创建、调度、持久化行为与变更前一致 | 回归 UT 全通过；现有 workinfo_test 全通过 |
| WorkInfo JSON 解析格式兼容 | 变更前后对同一 JSON 字符串解析结果一致 | UT 验证 JSON 解析兼容性 |

## 影响范围

| 子系统 | 仓库 | 模块/路径 | 影响类型 |
|--------|------|-----------|---------|
| resourceschedule | resourceschedule_work_scheduler | `frameworks/sa/`（新增目录：sa/src, sa/include） | 新增：ISaWorkIntf、SaWorkIntfManager |
| resourceschedule | resourceschedule_work_scheduler | `frameworks/include/work_info.h`、`frameworks/src/work_info.cpp` | 重构：抽取 BaseWorkInfo 基类 |
| resourceschedule | resourceschedule_work_scheduler | `frameworks/include/workscheduler_srv_client.h`、`frameworks/src/workscheduler_srv_client.cpp` | 新增：StartWorkForSA 接口 |
| resourceschedule | resourceschedule_work_scheduler | `frameworks/IWorkSchedService.idl` | 修改：新增 StartWorkForSA、扩展 StopWorkForSA 参数 |
| resourceschedule | resourceschedule_work_scheduler | `services/native/include/work_queue_manager.h`、`services/native/src/work_queue_manager.cpp` | 修改：StartAllListener、移除非 GROUP 的 Stop/Start 调用、OnConditionChanged 通知扩展 |
| resourceschedule | resourceschedule_work_scheduler | `services/native/include/work_scheduler_service.h`、`services/native/src/work_scheduler_service.cpp` | 修改：新增 StartWorkForSA IPC 处理、扩展 StopWorkForSA 处理 |
| resourceschedule | resourceschedule_work_scheduler | `services/native/include/conditions/`（各条件监听器） | 修改：Start()/Stop() 可重入化 |
| resourceschedule | resourceschedule_work_scheduler | `services/zidl/`（IDL 生成代码） | 自动生成：Proxy/Stub 同步 IDL 变更 |
| resourceschedule | resourceschedule_work_scheduler | `utils/native/include/work_sched_constants.h` | 可能新增：SA 相关常量 |
| resourceschedule | resourceschedule_work_scheduler | `frameworks/test/unittest/`、`services/test/` | 新增/修改：UT 用例 |

## 假设与开放问题

### 假设
- 现有 `StopWorkForSA([in] int saId)` 接口未被任何外部调用方使用，可安全扩展参数（需求描述已确认"这个接口现在没有使用"）
- WorkInfo 的 JSON 持久化格式中字段 key 不变即可保证兼容性，字段顺序变化不影响解析（需求描述已确认）
- 各条件监听器的 Start()/Stop() 可在不改变监听语义的前提下支持可重入（需 design 阶段确认具体实现方式）
- SaWorkInfo 的 Marshalling/JSON 格式为新增格式，无需与现有 WorkInfo 格式兼容

### 开放问题
- `StopWorkForSA` 的 IDL 参数从 `int saId` 扩展为 `SaWorkInfo` 后，是否需要保留旧签名的兼容？还是直接替换？（需求描述倾向"扩展参数复用"，需 design 阶段确认 IDL 变更方式）
- `SaWorkInfo` 是否需要独立持久化，还是复用现有 WorkInfo 的持久化机制？需 design 阶段确认数据模型
- 条件监听器可重入化的具体实现方式（幂等检查 vs 引用计数）需 design 阶段确定
- `SaStrategyLevel` 枚举状态由本仓维护还是由扩展能力设置？需确认状态流转的责任归属

## 资源开销审视

> 三维状态：`required` / `review-required` / `not-applicable` / `waived`。

| 维度 | 状态 | 信号/依据 | 确认人/理由/范围 |
|------|------|-----------|-----------------|
| 性能 | review-required | 条件变化回调路径新增 OnConditionChanged 通知（扩展调用）；条件监听器 Start/Stop 可重入化可能影响初始化耗时 | review-required：条件变化为中等频率热路径，新增扩展通知开销需 design 阶段评估；监听器可重入化影响启动路径 |
| 内存(RAM) | review-required | 新增 SaWorkIntfManager 常驻单例、ISaWorkIntf 注册表；SaWorkInfo 实例随任务数增长；BaseWorkInfo 类层次重构不改变字段总量 | review-required：常驻管理器开销小，但 SaWorkInfo 任务量无上限场景需评估 |
| 存储(ROM) | review-required | 新增 sa/ 目录源码编译进 .so（ISaWorkIntf、SaWorkIntfManager、SaWorkInfo、BaseWorkInfo）；新增 IDL 生成代码 | review-required：新增代码量中等，ROM 增量需编译后评估 |

## 不涉及项确认

> 逐维度主动判断"涉及/不涉及"并填写依据。

| 维度 | 是否涉及 | 依据 |
|------|---------|------|
| 性能 | 是 | 条件变化回调路径新增扩展通知；监听器可重入化影响启动/停止路径 |
| 安全/权限 | 是 | 新增 SA 级 IPC 入口（StartWorkForSA），跨进程通信；SA 延迟任务涉及系统服务调度权限 |
| 兼容性 | 是 | WorkInfo 类层次重构（BaseWorkInfo 抽取），现有 JSON 解析格式需保持兼容；现有 StopWorkForSA 接口参数变更 |
| API/SDK | 是 | IDL 变更（新增 StartWorkForSA、扩展 StopWorkForSA 参数），新增 C++ innerAPI（ISaWorkIntf、SaWorkIntfManager）；经开发者确认仅 innerAPI/IDL 级别，不涉及 .d.ts 公共声明，不涉及 Kit |
| IPC/跨进程 | 是 | 新增 StartWorkForSA IPC 接口；StopWorkForSA IPC 参数扩展；IDL 生成 Proxy/Stub 变更 |
| 构建/组件 | 是 | 新增 frameworks/sa/ 子目录及 BUILD.gn；可能新增 utils/native 常量 |
| 国际化/无障碍 | 否 | 纯后端调度框架，无用户可见文案、无 UI 交互 |
| 数据迁移 | 是 | BaseWorkInfo 抽取后 WorkInfo 的 JSON 持久化格式需保持兼容（字段 key 不变）；SaWorkInfo 为新增格式无迁移问题 |

## API 设计属性

> 经开发者确认：本次变更仅涉及 innerAPI/IDL 级别，不涉及 .d.ts 公共 API 声明，不涉及 Kit。

### API 范围声明

| 属性 | 值 | 说明 |
|------|-----|------|
| **涉及 Kit** | 不涉及 | 本次变更为 innerAPI/IDL 级别，不对外暴露 Kit |
| **API 类型** | system | innerAPI 仅对系统服务（SA）开放，不对应用开发者开放 |
| **编程语言** | C | C++ 内部接口和 IDL 定义，无 ArkTS API |
| **ArkTS 静态类型 API** | 不涉及 | 无 ArkTS API |

> 本次变更涉及的 API 变更范围：
> - **IDL 变更**：`frameworks/IWorkSchedService.idl` 新增 `StartWorkForSA`、扩展 `StopWorkForSA` 参数
> - **C++ innerAPI**：`SaWorkIntfManager`（接口管理类）、`BaseWorkInfo`/`SaWorkInfo`（数据模型）
> - **客户端接口**：`WorkSchedulerSrvClient::StartWorkForSA`