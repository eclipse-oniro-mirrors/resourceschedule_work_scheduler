/*
 * Copyright (c) 2021 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "richard_workschedule_fuzzer.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "battery_info.h"
#include "common_event_manager.h"
#include "common_event_support.h"
#include "iwork_sched_service.h"
#include "net_supplier_info.h"
#include "scheduler_bg_task_subscriber.h"
#include "work_bundle_group_change_callback.h"
#include "work_condition.h"
#include "work_conn_manager.h"
#include "work_info.h"
#include "work_policy_manager.h"
#include "work_queue_manager.h"
#include "work_sched_common.h"
#include "work_scheduler_service.h"
#include "work_standby_state_change_callback.h"
#include "work_status.h"
#include "conditions/battery_level_listener.h"
#include "conditions/battery_status_listener.h"
#include "conditions/charger_listener.h"
#include "conditions/network_listener.h"
#include "conditions/screen_listener.h"
#include "conditions/storage_listener.h"

#ifdef RESOURCESCHEDULE_BGTASKMGR_ENABLE
#include "resource_type.h"
#endif

void OHOS::RefBase::DecStrongRef(void const* obj) {}

namespace OHOS {
namespace WorkScheduler {
namespace {
using WorkServicePtr = std::shared_ptr<WorkSchedulerService>;

constexpr uint32_t MIN_REPEAT_CYCLE_TIME = 20U * 60U * 1000U;
constexpr uint32_t MAX_REPEAT_CYCLE_TIME = 24U * 60U * 60U * 1000U;
constexpr int32_t MAX_CYCLE_COUNT = 16;
constexpr int32_t MAX_BATTERY_LEVEL = 100;
constexpr int32_t MIN_UID = 1;
constexpr int32_t UID_STRIDE = 1000;
constexpr int32_t MIN_WORK_ID = 1;
constexpr int32_t WORK_ID_STRIDE = 1000;
constexpr int32_t MAX_APP_INDEX = 32;
constexpr int32_t MAX_SA_ID = 4096;
constexpr int32_t MAX_EARLIEST_START_TIME = 3600;
constexpr int32_t MAX_DEEP_IDLE_TIME = 3600;
constexpr int32_t MAX_SOURCE_TYPE = 8;
constexpr int32_t MIN_SEED_WORK_COUNT = 1;
constexpr int32_t MAX_SEED_WORK_COUNT = 3;
constexpr int32_t MIN_OPERATION_COUNT = 1;
constexpr int32_t MAX_OPERATION_COUNT = 8;
constexpr int32_t DEFAULT_ALL_WORK_ID = -1;
constexpr int32_t RUNNING_STATUS_USER_ID = 100;
constexpr int32_t MAX_USER_ID_OFFSET = 5;
constexpr uint32_t STANDBY_ALLOW_TYPE_WORK_SCHEDULER = 8;
constexpr int32_t NETWORK_BEARER_CELLULAR = 0;
constexpr int32_t NETWORK_BEARER_WIFI = 1;
constexpr int32_t NETWORK_BEARER_BLUETOOTH = 2;
constexpr int32_t NETWORK_BEARER_ETHERNET = 3;
constexpr int32_t NETWORK_BEARER_WIFI_AWARE = 5;
constexpr int32_t NETWORK_BEARER_INVALID = -1;
const std::u16string WORK_SCHEDULER_STUB_TOKEN = u"ohos.workscheduler.iworkschedservice";

struct SeededContext {
    std::vector<WorkInfo> works;
};

const std::array<NameTokenKind, 4> BUNDLE_TOKENS = {
    NameTokenKind::BUNDLE_ALPHA,
    NameTokenKind::BUNDLE_BETA,
    NameTokenKind::BUNDLE_GAMMA,
    NameTokenKind::BUNDLE_DELTA,
};

const std::array<NameTokenKind, 4> ABILITY_TOKENS = {
    NameTokenKind::ABILITY_MAIN,
    NameTokenKind::ABILITY_SERVICE,
    NameTokenKind::ABILITY_WORKER,
    NameTokenKind::ABILITY_SCHEDULER,
};

const std::array<NameTokenKind, 3> WHITELIST_TOKENS = {
    NameTokenKind::WHITELIST_ALPHA,
    NameTokenKind::WHITELIST_BETA,
    NameTokenKind::WHITELIST_GAMMA,
};

const std::array<WorkCondition::Network, 6> NETWORK_TYPES = {
    WorkCondition::Network::NETWORK_TYPE_ANY,
    WorkCondition::Network::NETWORK_TYPE_MOBILE,
    WorkCondition::Network::NETWORK_TYPE_WIFI,
    WorkCondition::Network::NETWORK_TYPE_BLUETOOTH,
    WorkCondition::Network::NETWORK_TYPE_WIFI_P2P,
    WorkCondition::Network::NETWORK_TYPE_ETHERNET,
};

const std::array<WorkCondition::Charger, 5> CHARGER_TYPES = {
    WorkCondition::Charger::CHARGING_PLUGGED_ANY,
    WorkCondition::Charger::CHARGING_PLUGGED_AC,
    WorkCondition::Charger::CHARGING_PLUGGED_USB,
    WorkCondition::Charger::CHARGING_PLUGGED_WIRELESS,
    WorkCondition::Charger::CHARGING_UNPLUGGED,
};

const std::array<WorkCondition::BatteryStatus, 3> BATTERY_STATUS_TYPES = {
    WorkCondition::BatteryStatus::BATTERY_STATUS_LOW,
    WorkCondition::BatteryStatus::BATTERY_STATUS_OKAY,
    WorkCondition::BatteryStatus::BATTERY_STATUS_LOW_OR_OKAY,
};

const std::array<WorkCondition::Storage, 3> STORAGE_TYPES = {
    WorkCondition::Storage::STORAGE_LEVEL_LOW,
    WorkCondition::Storage::STORAGE_LEVEL_OKAY,
    WorkCondition::Storage::STORAGE_LEVEL_LOW_OR_OKAY,
};

const std::array<WorkCondition::Type, 8> TRIGGER_TYPES = {
    WorkCondition::Type::NETWORK,
    WorkCondition::Type::CHARGER,
    WorkCondition::Type::BATTERY_STATUS,
    WorkCondition::Type::BATTERY_LEVEL,
    WorkCondition::Type::STORAGE,
    WorkCondition::Type::TIMER,
    WorkCondition::Type::DEEP_IDLE,
    WorkCondition::Type::STANDBY,
};

template<typename T, size_t N>
const T &PickFromArray(const std::array<T, N> &values, FuzzDataReader &reader)
{
    return values[reader.NextIndex(values.size())];
}

std::string GetNameToken(NameTokenKind kind)
{
    switch (kind) {
        case NameTokenKind::BUNDLE_ALPHA:
            return "bundle.alpha";
        case NameTokenKind::BUNDLE_BETA:
            return "bundle.beta";
        case NameTokenKind::BUNDLE_GAMMA:
            return "bundle.gamma";
        case NameTokenKind::BUNDLE_DELTA:
            return "bundle.delta";
        case NameTokenKind::ABILITY_MAIN:
            return "AbilityMain";
        case NameTokenKind::ABILITY_SERVICE:
            return "AbilityService";
        case NameTokenKind::ABILITY_WORKER:
            return "AbilityWorker";
        case NameTokenKind::ABILITY_SCHEDULER:
            return "AbilityScheduler";
        case NameTokenKind::WHITELIST_ALPHA:
            return "allow.alpha";
        case NameTokenKind::WHITELIST_BETA:
            return "allow.beta";
        case NameTokenKind::WHITELIST_GAMMA:
            return "allow.gamma";
        case NameTokenKind::DATA_SHARE_SUSPEND_SOURCES:
            return "settings.power.suspend_sources";
        case NameTokenKind::NET_TYPE_PARAM:
            return "NetType";
        case NameTokenKind::COUNT:
            break;
    }
    return "token.default";
}

std::string BuildIndexedName(const std::string &base, size_t index)
{
    return base + "." + std::to_string(index);
}

std::string GetConfigKey(ConfigKeyKind key)
{
    switch (key) {
        case ConfigKeyKind::ACTIVE_GROUP_WHITELIST:
            return "active_group_whitelist";
        case ConfigKeyKind::COUNT:
            break;
    }
    return "active_group_whitelist";
}

std::string GetDumpOption(DumpOptionKind option)
{
    switch (option) {
        case DumpOptionKind::SHOW_ALL:
            return "-a";
        case DumpOptionKind::RESTORE:
            return "-r";
        case DumpOptionKind::READ_KEY:
            return "-k";
        case DumpOptionKind::PUBLISH_EVENT:
            return "-d";
        case DumpOptionKind::TRIGGER_BUNDLE:
            return "-t";
        case DumpOptionKind::TRIGGER_WORK:
            return "-f";
        case DumpOptionKind::PAUSE_OR_RESUME:
            return "-x";
        case DumpOptionKind::LOAD_SA:
            return "-s";
        case DumpOptionKind::GET_WORKS:
            return "-g";
        case DumpOptionKind::COUNT:
            break;
    }
    return "-a";
}

std::string GetDumpEvent(DumpEventKind event)
{
    switch (event) {
        case DumpEventKind::STORAGE:
            return "storage";
        case DumpEventKind::NETWORK:
            return "network";
        case DumpEventKind::CHARGING:
            return "charging";
        case DumpEventKind::BATTERY_STATUS:
            return "batteryStatus";
        case DumpEventKind::COUNT:
            break;
    }
    return "storage";
}

std::string GetDumpValue(DumpValueKind value)
{
    switch (value) {
        case DumpValueKind::STORAGE_INVALID:
            return "invalid";
        case DumpValueKind::STORAGE_OK:
            return "ok";
        case DumpValueKind::STORAGE_LOW:
            return "low";
        case DumpValueKind::NETWORK_INVALID:
            return "invalid";
        case DumpValueKind::NETWORK_DISCONNECT:
            return "disconnect";
        case DumpValueKind::NETWORK_WIFI:
            return "wifi";
        case DumpValueKind::CHARGING_NONE:
            return "none";
        case DumpValueKind::CHARGING_USB:
            return "usb";
        case DumpValueKind::CHARGING_WIRELESS:
            return "wireless";
        case DumpValueKind::CHARGING_AC:
            return "ac";
        case DumpValueKind::BATTERY_OK:
            return "ok";
        case DumpValueKind::BATTERY_LOW:
            return "low";
        case DumpValueKind::RUNNING_PAUSE:
            return "p";
        case DumpValueKind::RUNNING_RESUME:
            return "r";
        case DumpValueKind::COUNT:
            break;
    }
    return "invalid";
}

DumpValueKind PickDumpValue(DumpEventKind event, FuzzDataReader &reader)
{
    switch (event) {
        case DumpEventKind::STORAGE: {
            const std::array<DumpValueKind, 3> values = {
                DumpValueKind::STORAGE_INVALID,
                DumpValueKind::STORAGE_OK,
                DumpValueKind::STORAGE_LOW,
            };
            return PickFromArray(values, reader);
        }
        case DumpEventKind::NETWORK: {
            const std::array<DumpValueKind, 3> values = {
                DumpValueKind::NETWORK_INVALID,
                DumpValueKind::NETWORK_DISCONNECT,
                DumpValueKind::NETWORK_WIFI,
            };
            return PickFromArray(values, reader);
        }
        case DumpEventKind::CHARGING: {
            const std::array<DumpValueKind, 4> values = {
                DumpValueKind::CHARGING_NONE,
                DumpValueKind::CHARGING_USB,
                DumpValueKind::CHARGING_WIRELESS,
                DumpValueKind::CHARGING_AC,
            };
            return PickFromArray(values, reader);
        }
        case DumpEventKind::BATTERY_STATUS: {
            const std::array<DumpValueKind, 2> values = {
                DumpValueKind::BATTERY_OK,
                DumpValueKind::BATTERY_LOW,
            };
            return PickFromArray(values, reader);
        }
        case DumpEventKind::COUNT:
            break;
    }
    return DumpValueKind::STORAGE_INVALID;
}

WorkCondition::Network PickNetworkType(FuzzDataReader &reader)
{
    return PickFromArray(NETWORK_TYPES, reader);
}

WorkCondition::Charger PickChargerType(FuzzDataReader &reader)
{
    return PickFromArray(CHARGER_TYPES, reader);
}

WorkCondition::BatteryStatus PickBatteryStatus(FuzzDataReader &reader)
{
    return PickFromArray(BATTERY_STATUS_TYPES, reader);
}

WorkCondition::Storage PickStorageType(FuzzDataReader &reader)
{
    return PickFromArray(STORAGE_TYPES, reader);
}

int32_t GetNetworkBearerValue(NetworkBearerKind bearer)
{
    switch (bearer) {
        case NetworkBearerKind::CELLULAR:
            return NETWORK_BEARER_CELLULAR;
        case NetworkBearerKind::WIFI:
            return NETWORK_BEARER_WIFI;
        case NetworkBearerKind::BLUETOOTH:
            return NETWORK_BEARER_BLUETOOTH;
        case NetworkBearerKind::ETHERNET:
            return NETWORK_BEARER_ETHERNET;
        case NetworkBearerKind::WIFI_AWARE:
            return NETWORK_BEARER_WIFI_AWARE;
        case NetworkBearerKind::INVALID:
            return NETWORK_BEARER_INVALID;
        case NetworkBearerKind::COUNT:
            break;
    }
    return NETWORK_BEARER_INVALID;
}

void ApplyConditionSeed(WorkInfo &workInfo, ConditionSeedKind conditionSeed, FuzzDataReader &reader)
{
    switch (conditionSeed) {
        case ConditionSeedKind::NETWORK:
            workInfo.RequestNetworkType(PickNetworkType(reader));
            break;
        case ConditionSeedKind::CHARGER:
            workInfo.RequestChargerType(reader.NextBool(), PickChargerType(reader));
            break;
        case ConditionSeedKind::BATTERY_STATUS:
            workInfo.RequestBatteryStatus(PickBatteryStatus(reader));
            break;
        case ConditionSeedKind::BATTERY_LEVEL:
            workInfo.RequestBatteryLevel(reader.NextInt32InRange(0, MAX_BATTERY_LEVEL));
            break;
        case ConditionSeedKind::STORAGE:
            workInfo.RequestStorageLevel(PickStorageType(reader));
            break;
        case ConditionSeedKind::TIMER:
            workInfo.RequestRepeatCycle(
                reader.NextUInt32InRange(MIN_REPEAT_CYCLE_TIME, MAX_REPEAT_CYCLE_TIME),
                reader.NextInt32InRange(1, MAX_CYCLE_COUNT));
            break;
        case ConditionSeedKind::DEEP_IDLE:
            workInfo.RequestDeepIdle(reader.NextBool());
            workInfo.SetDeepIdleTime(reader.NextInt32InRange(0, MAX_DEEP_IDLE_TIME));
            break;
        case ConditionSeedKind::S_A:
            workInfo.RefreshSaId(reader.NextInt32InRange(1, MAX_SA_ID));
            break;
        case ConditionSeedKind::REPEAT:
            workInfo.RequestPersisted(reader.NextBool());
            workInfo.SetEarliestStartTime(reader.NextInt32InRange(0, MAX_EARLIEST_START_TIME));
            break;
        case ConditionSeedKind::COUNT:
            break;
    }
}

WorkInfo BuildWorkInfo(FuzzDataReader &reader, size_t seedIndex)
{
    WorkInfo workInfo;
    int32_t uidBase = MIN_UID + static_cast<int32_t>(seedIndex) * UID_STRIDE;
    int32_t workIdBase = MIN_WORK_ID + static_cast<int32_t>(seedIndex) * WORK_ID_STRIDE;
    int32_t uid = reader.NextInt32InRange(uidBase, uidBase + UID_STRIDE - 1);
    int32_t workId = reader.NextInt32InRange(workIdBase, workIdBase + WORK_ID_STRIDE - 1);

    workInfo.SetWorkId(workId);
    workInfo.SetElement(
        BuildIndexedName(GetNameToken(PickFromArray(BUNDLE_TOKENS, reader)), seedIndex),
        BuildIndexedName(GetNameToken(PickFromArray(ABILITY_TOKENS, reader)), seedIndex));
    workInfo.RefreshUid(uid);
    workInfo.RefreshAppIndex(reader.NextInt32InRange(0, MAX_APP_INDEX));
    workInfo.RefreshSaId(reader.NextInt32InRange(1, MAX_SA_ID));
    workInfo.SetCallBySystemApp(reader.NextBool());
    workInfo.SetPreinstalled(reader.NextBool());
    workInfo.SetIsInnerApply(reader.NextBool());
    workInfo.SetEarliestStartTime(reader.NextInt32InRange(0, MAX_EARLIEST_START_TIME));
    workInfo.SetDeepIdleTime(reader.NextInt32InRange(0, MAX_DEEP_IDLE_TIME));
    workInfo.SetTriggerType(static_cast<int32_t>(PickFromArray(TRIGGER_TYPES, reader)));
    workInfo.RequestPersisted(reader.NextBool());

    size_t conditionCount = reader.NextUInt32InRange(1U, 5U);
    for (size_t i = 0; i < conditionCount; ++i) {
        ApplyConditionSeed(workInfo, reader.NextEnum<ConditionSeedKind>(), reader);
    }

    if (!workInfo.IsRepeat()) {
        workInfo.RequestRepeatCycle(
            reader.NextUInt32InRange(MIN_REPEAT_CYCLE_TIME, MAX_REPEAT_CYCLE_TIME));
    }
    return workInfo;
}

bool EnsureManagerState(const WorkServicePtr &service)
{
    if (service == nullptr) {
        return false;
    }
    if (!service->ready_.load()) {
        service->OnStart();
    }
    service->ready_ = true;
    service->checkBundle_ = false;
    if (service->workQueueManager_ == nullptr) {
        service->workQueueManager_ = std::make_shared<WorkQueueManager>(service);
        service->workQueueManager_->Init();
    }
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
        if (service->eventRunner_ != nullptr) {
            service->workPolicyManager_->Init(service->eventRunner_);
        }
    }
    if (service->workPolicyManager_ != nullptr && service->workPolicyManager_->workConnManager_ == nullptr) {
        service->workPolicyManager_->workConnManager_ = std::make_shared<WorkConnManager>();
    }
#ifdef DEVICE_STANDBY_ENABLE
    if (service->standbyStateObserver_ == nullptr && service->workQueueManager_ != nullptr) {
        service->standbyStateObserver_ =
            new (std::nothrow) WorkStandbyStateChangeCallback(service->workQueueManager_);
    }
#endif
#ifdef DEVICE_USAGE_STATISTICS_ENABLE
    if (service->groupObserver_ == nullptr && service->workQueueManager_ != nullptr) {
        service->groupObserver_ =
            new (std::nothrow) WorkBundleGroupChangeCallback(service->workQueueManager_);
    }
#endif
    return service->workQueueManager_ != nullptr && service->workPolicyManager_ != nullptr;
}

void SeedInitialWorks(const WorkServicePtr &service, FuzzDataReader &reader, SeededContext &context)
{
    if (!EnsureManagerState(service)) {
        return;
    }
    size_t workCount = reader.NextUInt32InRange(MIN_SEED_WORK_COUNT, MAX_SEED_WORK_COUNT);
    for (size_t i = 0; i < workCount; ++i) {
        WorkInfo workInfo = BuildWorkInfo(reader, i);
        service->AddWorkInner(workInfo);
        context.works.emplace_back(workInfo);
    }

    WorkInfo runningWork = BuildWorkInfo(reader, context.works.size());
    runningWork.RequestDeepIdle(true);
    auto workStatus = std::make_shared<WorkStatus>(runningWork, runningWork.GetUid());
    workStatus->MarkStatus(WorkStatus::Status::RUNNING);
    workStatus->userId_ = RUNNING_STATUS_USER_ID;
    workStatus->lastTimeout_ = reader.NextBool();
    workStatus->SetTimeout(reader.NextBool());
    service->workPolicyManager_->AddWork(workStatus, runningWork.GetUid());
    service->workQueueManager_->AddWork(workStatus);
    context.works.emplace_back(runningWork);
}

const WorkInfo &PickWorkInfo(const SeededContext &context, FuzzDataReader &reader)
{
    return context.works[reader.NextIndex(context.works.size())];
}

std::string BuildConfigJson(FuzzDataReader &reader)
{
    std::string configJson = "{\"";
    configJson += GetConfigKey(ConfigKeyKind::ACTIVE_GROUP_WHITELIST);
    configJson += "\":[";
    size_t bundleCount = reader.NextUInt32InRange(1U, static_cast<uint32_t>(WHITELIST_TOKENS.size()));
    for (size_t i = 0; i < bundleCount; ++i) {
        if (i != 0) {
            configJson += ",";
        }
        configJson += "\"";
        configJson += BuildIndexedName(GetNameToken(PickFromArray(WHITELIST_TOKENS, reader)), i);
        configJson += "\"";
    }
    configJson += "]}";
    return configJson;
}

bool WriteRemoteRequestPayload(
    MessageParcel &parcel, ParcelCommandKind command, WorkInfo workInfo, FuzzDataReader &reader)
{
    switch (command) {
        case ParcelCommandKind::START_WORK:
        case ParcelCommandKind::STOP_WORK:
        case ParcelCommandKind::STOP_AND_CANCEL_WORK:
            return parcel.WriteParcelable(&workInfo);
        case ParcelCommandKind::STOP_AND_CLEAR_WORKS:
        case ParcelCommandKind::OBTAIN_ALL_WORKS:
        case ParcelCommandKind::GET_ALL_RUNNING_WORKS:
            return true;
        case ParcelCommandKind::GET_WORK_STATUS:
        case ParcelCommandKind::IS_LAST_WORK_TIMEOUT:
            return parcel.WriteInt32(workInfo.GetWorkId());
        case ParcelCommandKind::PAUSE_RUNNING_WORKS:
        case ParcelCommandKind::RESUME_PAUSED_WORKS:
            return parcel.WriteInt32(workInfo.GetUid());
        case ParcelCommandKind::SET_WORK_SCHEDULER_CONFIG:
            return parcel.WriteString(BuildConfigJson(reader)) &&
                parcel.WriteInt32(reader.NextInt32InRange(0, MAX_SOURCE_TYPE));
        case ParcelCommandKind::STOP_WORK_FOR_S_A:
            return parcel.WriteInt32(workInfo.GetSaId());
        case ParcelCommandKind::COUNT:
            break;
    }
    return false;
}

uint32_t GetRemoteRequestCode(ParcelCommandKind command)
{
    switch (command) {
        case ParcelCommandKind::START_WORK:
            return static_cast<uint32_t>(IWorkSchedServiceIpcCode::COMMAND_START_WORK);
        case ParcelCommandKind::STOP_WORK:
            return static_cast<uint32_t>(IWorkSchedServiceIpcCode::COMMAND_STOP_WORK);
        case ParcelCommandKind::STOP_AND_CANCEL_WORK:
            return static_cast<uint32_t>(IWorkSchedServiceIpcCode::COMMAND_STOP_AND_CANCEL_WORK);
        case ParcelCommandKind::STOP_AND_CLEAR_WORKS:
            return static_cast<uint32_t>(IWorkSchedServiceIpcCode::COMMAND_STOP_AND_CLEAR_WORKS);
        case ParcelCommandKind::GET_WORK_STATUS:
            return static_cast<uint32_t>(IWorkSchedServiceIpcCode::COMMAND_GET_WORK_STATUS);
        case ParcelCommandKind::OBTAIN_ALL_WORKS:
            return static_cast<uint32_t>(IWorkSchedServiceIpcCode::COMMAND_OBTAIN_ALL_WORKS);
        case ParcelCommandKind::GET_ALL_RUNNING_WORKS:
            return static_cast<uint32_t>(IWorkSchedServiceIpcCode::COMMAND_GET_ALL_RUNNING_WORKS);
        case ParcelCommandKind::IS_LAST_WORK_TIMEOUT:
            return static_cast<uint32_t>(IWorkSchedServiceIpcCode::COMMAND_IS_LAST_WORK_TIMEOUT);
        case ParcelCommandKind::PAUSE_RUNNING_WORKS:
            return static_cast<uint32_t>(IWorkSchedServiceIpcCode::COMMAND_PAUSE_RUNNING_WORKS);
        case ParcelCommandKind::RESUME_PAUSED_WORKS:
            return static_cast<uint32_t>(IWorkSchedServiceIpcCode::COMMAND_RESUME_PAUSED_WORKS);
        case ParcelCommandKind::SET_WORK_SCHEDULER_CONFIG:
            return static_cast<uint32_t>(IWorkSchedServiceIpcCode::COMMAND_SET_WORK_SCHEDULER_CONFIG);
        case ParcelCommandKind::STOP_WORK_FOR_S_A:
            return static_cast<uint32_t>(IWorkSchedServiceIpcCode::COMMAND_STOP_WORK_FOR_S_A);
        case ParcelCommandKind::COUNT:
            break;
    }
    return static_cast<uint32_t>(IWorkSchedServiceIpcCode::COMMAND_START_WORK);
}

void ExecuteRemoteRequest(
    const WorkServicePtr &service, ParcelCommandKind command, WorkInfo workInfo, FuzzDataReader &reader)
{
    if (!EnsureManagerState(service)) {
        return;
    }

    MessageParcel dataParcel;
    MessageParcel reply;
    MessageOption option;
    if (!dataParcel.WriteInterfaceToken(WORK_SCHEDULER_STUB_TOKEN)) {
        return;
    }
    if (!WriteRemoteRequestPayload(dataParcel, command, workInfo, reader)) {
        return;
    }
    dataParcel.RewindRead(0);
    service->OnRemoteRequest(GetRemoteRequestCode(command), dataParcel, reply, option);
    if (command == ParcelCommandKind::START_WORK) {
        service->TriggerWorkIfConditionReady();
    }
}

void ExecuteDirectCall(
    const WorkServicePtr &service, DirectCallKind command, WorkInfo workInfo, FuzzDataReader &reader)
{
    if (!EnsureManagerState(service)) {
        return;
    }
    switch (command) {
        case DirectCallKind::START_WORK_FOR_INNER:
            service->StartWorkForInner(workInfo);
            break;
        case DirectCallKind::STOP_WORK_FOR_INNER:
            service->StopWorkForInner(workInfo, reader.NextBool());
            break;
        case DirectCallKind::OBTAIN_WORKS_BY_UID_AND_WORKID_FOR_INNER: {
            std::vector<WorkInfo> workInfos;
            int32_t workId = reader.NextBool() ? workInfo.GetWorkId() : DEFAULT_ALL_WORK_ID;
            service->ObtainWorksByUidAndWorkIdForInner(workInfo.GetUid(), workInfos, workId);
            break;
        }
        case DirectCallKind::TRIGGER_WORK_IF_CONDITION_READY:
            service->TriggerWorkIfConditionReady();
            break;
        case DirectCallKind::CREATE_NODE_FILE:
            service->CreateNodeFile();
            break;
        case DirectCallKind::STOP_AND_CLEAR_WORKS_BY_UID:
            service->StopAndClearWorksByUid(workInfo.GetUid());
            break;
        case DirectCallKind::COUNT:
            break;
    }
}

std::vector<std::string> BuildDumpArgs(DumpOptionKind option, WorkInfo workInfo, FuzzDataReader &reader)
{
    std::vector<std::string> args;
    args.emplace_back(GetDumpOption(option));
    switch (option) {
        case DumpOptionKind::SHOW_ALL:
        case DumpOptionKind::RESTORE:
            break;
        case DumpOptionKind::READ_KEY:
            args.emplace_back(GetNameToken(NameTokenKind::DATA_SHARE_SUSPEND_SOURCES));
            break;
        case DumpOptionKind::PUBLISH_EVENT: {
            DumpEventKind event = reader.NextEnum<DumpEventKind>();
            args.emplace_back(GetDumpEvent(event));
            args.emplace_back(GetDumpValue(PickDumpValue(event, reader)));
            break;
        }
        case DumpOptionKind::TRIGGER_BUNDLE:
            args.emplace_back(workInfo.GetBundleName());
            args.emplace_back(workInfo.GetAbilityName());
            break;
        case DumpOptionKind::TRIGGER_WORK:
            args.emplace_back(std::to_string(workInfo.GetUid()));
            args.emplace_back(std::to_string(workInfo.GetWorkId()));
            break;
        case DumpOptionKind::PAUSE_OR_RESUME: {
            const std::array<DumpValueKind, 2> values = {
                DumpValueKind::RUNNING_PAUSE,
                DumpValueKind::RUNNING_RESUME,
            };
            args.emplace_back(std::to_string(workInfo.GetUid()));
            args.emplace_back(GetDumpValue(PickFromArray(values, reader)));
            break;
        }
        case DumpOptionKind::LOAD_SA:
            args.emplace_back(std::to_string(workInfo.GetSaId()));
            args.emplace_back(std::to_string(workInfo.GetUid()));
            break;
        case DumpOptionKind::GET_WORKS:
            args.emplace_back(std::to_string(workInfo.GetUid()));
            args.emplace_back(
                reader.NextBool() ? std::to_string(workInfo.GetWorkId()) : std::to_string(DEFAULT_ALL_WORK_ID));
            break;
        case DumpOptionKind::COUNT:
            break;
    }
    return args;
}

void ExecuteDump(const WorkServicePtr &service, WorkInfo workInfo, FuzzDataReader &reader)
{
    if (!EnsureManagerState(service)) {
        return;
    }
    std::vector<std::string> args = BuildDumpArgs(reader.NextEnum<DumpOptionKind>(), workInfo, reader);
    std::string result;
    service->DumpProcessForEngMode(args, result);
}

#ifdef POWERMGR_BATTERY_MANAGER_ENABLE
void TriggerBatteryLevelListener(const WorkServicePtr &service, FuzzDataReader &reader)
{
    BatteryLevelListener listener(service->workQueueManager_, service);
    listener.Start();
    if (listener.commonEventSubscriber != nullptr) {
        EventFwk::CommonEventData data;
        listener.commonEventSubscriber->OnReceiveEvent(data);

        EventFwk::Want want;
        want.SetAction(EventFwk::CommonEventSupport::COMMON_EVENT_BATTERY_CHANGED);
        want.SetParam(PowerMgr::BatteryInfo::COMMON_EVENT_KEY_CAPACITY, reader.NextInt32InRange(0, MAX_BATTERY_LEVEL));
        data.SetWant(want);
        listener.commonEventSubscriber->OnReceiveEvent(data);
    }
    listener.Stop();
}

void TriggerBatteryStatusListener(const WorkServicePtr &service)
{
    auto listener = std::make_shared<BatteryStatusListener>(service->workQueueManager_);
    listener->Start();
    if (listener->commonEventSubscriber != nullptr) {
        EventFwk::CommonEventData data;
        listener->commonEventSubscriber->OnReceiveEvent(data);

        EventFwk::Want want;
        want.SetAction(EventFwk::CommonEventSupport::COMMON_EVENT_BATTERY_OKAY);
        data.SetWant(want);
        listener->commonEventSubscriber->OnReceiveEvent(data);

        want.SetAction(EventFwk::CommonEventSupport::COMMON_EVENT_BATTERY_LOW);
        data.SetWant(want);
        listener->commonEventSubscriber->OnReceiveEvent(data);
    }
    listener->Stop();
}

void TriggerChargerListener(const WorkServicePtr &service)
{
    ChargerListener listener(service->workQueueManager_);
    listener.Start();
    if (listener.commonEventSubscriber != nullptr) {
        EventFwk::CommonEventData data;
        listener.commonEventSubscriber->OnReceiveEvent(data);

        EventFwk::Want want;
        want.SetAction(EventFwk::CommonEventSupport::COMMON_EVENT_POWER_CONNECTED);
        data.SetWant(want);

        data.SetCode(static_cast<uint32_t>(PowerMgr::BatteryPluggedType::PLUGGED_TYPE_NONE));
        listener.commonEventSubscriber->OnReceiveEvent(data);

        data.SetCode(static_cast<uint32_t>(PowerMgr::BatteryPluggedType::PLUGGED_TYPE_USB));
        listener.commonEventSubscriber->OnReceiveEvent(data);

        data.SetCode(static_cast<uint32_t>(PowerMgr::BatteryPluggedType::PLUGGED_TYPE_WIRELESS));
        listener.commonEventSubscriber->OnReceiveEvent(data);

        want.SetAction(EventFwk::CommonEventSupport::COMMON_EVENT_POWER_DISCONNECTED);
        data.SetWant(want);
        data.SetCode(static_cast<uint32_t>(PowerMgr::BatteryPluggedType::PLUGGED_TYPE_AC));
        listener.commonEventSubscriber->OnReceiveEvent(data);
    }
    listener.Stop();
}
#endif

void TriggerScreenListener(const WorkServicePtr &service)
{
    ScreenListener listener(service->workQueueManager_, service);
    listener.Start();
    if (listener.commonEventSubscriber != nullptr) {
        EventFwk::CommonEventData data;
        listener.commonEventSubscriber->OnReceiveEvent(data);

        EventFwk::Want want;
        want.SetAction(EventFwk::CommonEventSupport::COMMON_EVENT_SCREEN_OFF);
        data.SetWant(want);
        listener.commonEventSubscriber->OnReceiveEvent(data);

        want.SetAction(EventFwk::CommonEventSupport::COMMON_EVENT_BATTERY_CHANGED);
        data.SetWant(want);
        listener.commonEventSubscriber->OnReceiveEvent(data);
    }
    listener.Stop();
}

void TriggerStorageListener(const WorkServicePtr &service)
{
    StorageListener listener(service->workQueueManager_);
    listener.Start();
    if (listener.commonEventSubscriber != nullptr) {
        EventFwk::CommonEventData data;
        listener.commonEventSubscriber->OnReceiveEvent(data);

        EventFwk::Want want;
        want.SetAction(EventFwk::CommonEventSupport::COMMON_EVENT_DEVICE_STORAGE_LOW);
        data.SetWant(want);
        listener.commonEventSubscriber->OnReceiveEvent(data);

        want.SetAction(EventFwk::CommonEventSupport::COMMON_EVENT_DEVICE_STORAGE_OK);
        data.SetWant(want);
        listener.commonEventSubscriber->OnReceiveEvent(data);
    }
    listener.Stop();
}

void TriggerNetworkListener(const WorkServicePtr &service)
{
    NetworkListener listener(service->workQueueManager_, service);
    listener.Start();
    if (listener.commonEventSubscriber != nullptr) {
        EventFwk::CommonEventData data;
        EventFwk::Want want;
        want.SetAction(EventFwk::CommonEventSupport::COMMON_EVENT_CONNECTIVITY_CHANGE);
        data.SetWant(want);
        data.SetCode(NetManagerStandard::NetConnState::NET_CONN_STATE_CONNECTED);

        const std::array<NetworkBearerKind, 6> netTypes = {
            NetworkBearerKind::CELLULAR,
            NetworkBearerKind::WIFI,
            NetworkBearerKind::BLUETOOTH,
            NetworkBearerKind::ETHERNET,
            NetworkBearerKind::WIFI_AWARE,
            NetworkBearerKind::INVALID,
        };
        for (const auto &netType : netTypes) {
            want.SetParam(GetNameToken(NameTokenKind::NET_TYPE_PARAM), GetNetworkBearerValue(netType));
            data.SetWant(want);
            EventFwk::CommonEventManager::PublishCommonEvent(data);
            listener.commonEventSubscriber->OnReceiveEvent(data);
        }
    }
    listener.Stop();
}

#ifdef RESOURCESCHEDULE_BGTASKMGR_ENABLE
void TriggerBackgroundTaskSubscriber()
{
    SchedulerBgTaskSubscriber subscriber;
    subscriber.OnProcEfficiencyResourcesApply(nullptr);
    subscriber.OnProcEfficiencyResourcesReset(nullptr);
    subscriber.OnAppEfficiencyResourcesApply(nullptr);
    subscriber.OnAppEfficiencyResourcesReset(nullptr);

    auto resourceInfo = std::make_shared<BackgroundTaskMgr::ResourceCallbackInfo>(
        0, 0, static_cast<uint32_t>(BackgroundTaskMgr::ResourceType::Type::WORK_SCHEDULER),
        GetNameToken(NameTokenKind::ABILITY_SERVICE));
    subscriber.OnProcEfficiencyResourcesApply(resourceInfo);
    subscriber.OnProcEfficiencyResourcesReset(resourceInfo);
    subscriber.OnAppEfficiencyResourcesApply(resourceInfo);
    subscriber.OnAppEfficiencyResourcesReset(resourceInfo);
}
#endif

#ifdef DEVICE_STANDBY_ENABLE
void TriggerStandbyObserver(const WorkServicePtr &service, WorkInfo workInfo, FuzzDataReader &reader)
{
    if (service->standbyStateObserver_ == nullptr) {
        return;
    }
    service->standbyStateObserver_->OnDeviceIdleMode(reader.NextBool(), reader.NextBool());
    service->standbyStateObserver_->OnDeviceIdleMode(true, false);
    service->standbyStateObserver_->OnDeviceIdleMode(false, true);
    service->standbyStateObserver_->OnAllowListChanged(
        workInfo.GetUid(), workInfo.GetBundleName(),
        STANDBY_ALLOW_TYPE_WORK_SCHEDULER, reader.NextBool());
}
#endif

#ifdef DEVICE_USAGE_STATISTICS_ENABLE
void TriggerGroupObserver(const WorkServicePtr &service, WorkInfo workInfo, FuzzDataReader &reader)
{
    if (service->groupObserver_ == nullptr) {
        return;
    }
    int32_t oldGroup = reader.NextInt32InRange(0, 2);
    int32_t newGroup = reader.NextInt32InRange(1, 3);
    DeviceUsageStats::AppGroupCallbackInfo appGroupCallbackInfo(
        workInfo.GetUid(), oldGroup, newGroup, 0, workInfo.GetBundleName());
    service->groupObserver_->OnAppGroupChanged(appGroupCallbackInfo);
}
#endif

void ExecuteListenerTrigger(
    const WorkServicePtr &service, ListenerTriggerKind trigger, WorkInfo workInfo, FuzzDataReader &reader)
{
    if (!EnsureManagerState(service)) {
        return;
    }
    switch (trigger) {
        case ListenerTriggerKind::BATTERY_LEVEL:
#ifdef POWERMGR_BATTERY_MANAGER_ENABLE
            TriggerBatteryLevelListener(service, reader);
#endif
            break;
        case ListenerTriggerKind::BATTERY_STATUS:
#ifdef POWERMGR_BATTERY_MANAGER_ENABLE
            TriggerBatteryStatusListener(service);
#endif
            break;
        case ListenerTriggerKind::CHARGER:
#ifdef POWERMGR_BATTERY_MANAGER_ENABLE
            TriggerChargerListener(service);
#endif
            break;
        case ListenerTriggerKind::SCREEN:
            TriggerScreenListener(service);
            break;
        case ListenerTriggerKind::STORAGE:
            TriggerStorageListener(service);
            break;
        case ListenerTriggerKind::NETWORK:
            TriggerNetworkListener(service);
            break;
        case ListenerTriggerKind::BACKGROUND_TASK:
#ifdef RESOURCESCHEDULE_BGTASKMGR_ENABLE
            TriggerBackgroundTaskSubscriber();
#endif
            break;
        case ListenerTriggerKind::STANDBY:
#ifdef DEVICE_STANDBY_ENABLE
            TriggerStandbyObserver(service, workInfo, reader);
#endif
            break;
        case ListenerTriggerKind::GROUP:
#ifdef DEVICE_USAGE_STATISTICS_ENABLE
            TriggerGroupObserver(service, workInfo, reader);
#endif
            break;
        case ListenerTriggerKind::COUNT:
            break;
    }
}

void ExecutePolicyMutation(
    const WorkServicePtr &service, PolicyMutationKind mutation, WorkInfo workInfo, FuzzDataReader &reader)
{
    if (!EnsureManagerState(service)) {
        return;
    }
    WorkInfo mutableWork = workInfo;
    auto workStatus = std::make_shared<WorkStatus>(mutableWork, mutableWork.GetUid());
    workStatus->MarkStatus(reader.NextBool() ? WorkStatus::Status::RUNNING : WorkStatus::Status::WAIT_CONDITION);
    workStatus->userId_ = RUNNING_STATUS_USER_ID + reader.NextInt32InRange(0, MAX_USER_ID_OFFSET);

    switch (mutation) {
        case PolicyMutationKind::ADD_AND_REMOVE:
            service->workPolicyManager_->AddWork(workStatus, mutableWork.GetUid());
            service->workQueueManager_->AddWork(workStatus);
            service->workPolicyManager_->RemoveWork(workStatus, mutableWork.GetUid());
            service->workQueueManager_->RemoveWork(workStatus);
            service->workPolicyManager_->AddWork(workStatus, mutableWork.GetUid());
            service->workQueueManager_->AddWork(workStatus);
            break;
        case PolicyMutationKind::RUNNING_QUERY:
            service->workPolicyManager_->AddWork(workStatus, mutableWork.GetUid());
            service->workQueueManager_->AddWork(workStatus);
            service->workPolicyManager_->GetDeepIdleWorks();
            service->workPolicyManager_->GetAllRunningWorks();
            service->workPolicyManager_->PauseRunningWorks(mutableWork.GetUid());
            service->workPolicyManager_->ResumePausedWorks(mutableWork.GetUid());
            break;
        case PolicyMutationKind::START_EVENT_REPORT:
            service->workPolicyManager_->AddWork(workStatus, mutableWork.GetUid());
            if (service->workPolicyManager_->workConnManager_ != nullptr) {
                service->workPolicyManager_->workConnManager_->WriteStartWorkEvent(workStatus);
            }
            break;
        case PolicyMutationKind::COUNT:
            break;
    }
}

void CleanupService(const WorkServicePtr &service)
{
    if (service == nullptr) {
        return;
    }
    service->StopAndClearWorks();
    service->OnStop();
}
} // namespace

bool WorkSchedulerService::GetUidByBundleName(const std::string &bundleName, int32_t &uid)
{
    uid = static_cast<int32_t>(bundleName.size()) + MIN_UID;
    return true;
}

bool DoSomethingInterestingWithMyAPI(const uint8_t* data, size_t size)
{
    FuzzDataReader reader(data, size);
    WorkServicePtr service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    if (!EnsureManagerState(service)) {
        CleanupService(service);
        return false;
    }

    SeededContext context;
    SeedInitialWorks(service, reader, context);
    if (context.works.empty()) {
        CleanupService(service);
        return false;
    }

    size_t operationCount = reader.NextUInt32InRange(MIN_OPERATION_COUNT, MAX_OPERATION_COUNT);
    for (size_t i = 0; i < operationCount; ++i) {
        const WorkInfo &workInfo = PickWorkInfo(context, reader);
        switch (reader.NextEnum<OperationKind>()) {
            case OperationKind::REMOTE_REQUEST:
                ExecuteRemoteRequest(service, reader.NextEnum<ParcelCommandKind>(), workInfo, reader);
                break;
            case OperationKind::DIRECT_SERVICE_CALL:
                ExecuteDirectCall(service, reader.NextEnum<DirectCallKind>(), workInfo, reader);
                break;
            case OperationKind::DUMP_COMMAND:
                ExecuteDump(service, workInfo, reader);
                break;
            case OperationKind::LISTENER_TRIGGER:
                ExecuteListenerTrigger(service, reader.NextEnum<ListenerTriggerKind>(), workInfo, reader);
                break;
            case OperationKind::POLICY_MUTATION:
                ExecutePolicyMutation(service, reader.NextEnum<PolicyMutationKind>(), workInfo, reader);
                break;
            case OperationKind::COUNT:
                break;
        }
    }

    service->TriggerWorkIfConditionReady();
    CleanupService(service);
    return true;
}
} // namespace WorkScheduler
} // namespace OHOS

/* Fuzzer entry point */
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    OHOS::WorkScheduler::DoSomethingInterestingWithMyAPI(data, size);
    return 0;
}
