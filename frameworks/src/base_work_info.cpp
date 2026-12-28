/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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
#include "base_work_info.h"
#include "work_sched_constants.h"
#include "work_sched_utils.h"
#include "work_sched_hilog.h"
#include "ffrt.h"

namespace OHOS {
namespace WorkScheduler {
const int32_t INVALID_TIME_VALUE = 0;
const uint32_t MAX_SIZE = 1024;
static ffrt::mutex g_timerCondMutex;

BaseWorkInfo::BaseWorkInfo()
{
    createTime_ = WorkSchedUtils::GetCurrentTimeMs();
}

BaseWorkInfo::~BaseWorkInfo() {}

void BaseWorkInfo::SetWorkId(int32_t workId)
{
    workId_ = workId;
}

void BaseWorkInfo::RefreshUid(int32_t uid)
{
    uid_ = uid;
}

void BaseWorkInfo::RefreshSaId(int32_t saId)
{
    saId_ = saId;
}

int32_t BaseWorkInfo::GetWorkId() const
{
    return workId_;
}

int32_t BaseWorkInfo::GetUid() const
{
    return uid_;
}

int32_t BaseWorkInfo::GetSaId() const
{
    return saId_;
}

bool BaseWorkInfo::IsResidentSa() const
{
    return residentSa_;
}

bool BaseWorkInfo::IsSA() const
{
    return saId_ != INVALID_VALUE;
}

void BaseWorkInfo::SetEarliestStartTime(int32_t earliestStartTime)
{
    earliestStartTime_ = earliestStartTime;
}

int32_t BaseWorkInfo::GetEarliestStartTime() const
{
    return earliestStartTime_;
}

uint64_t BaseWorkInfo::GetCreateTime() const
{
    return createTime_;
}

void BaseWorkInfo::SetDeepIdleTime(int32_t deepIdleTime)
{
    deepIdleTime_ = deepIdleTime;
}

int32_t BaseWorkInfo::GetDeepIdleTime() const
{
    return deepIdleTime_;
}

void BaseWorkInfo::RequestNetworkType(WorkCondition::Network condition)
{
    std::shared_ptr<Condition> networkCondition = std::make_shared<Condition>();
    networkCondition->enumVal = static_cast<int32_t>(condition);
    conditionMap_.emplace(WorkCondition::Type::NETWORK, networkCondition);
}

void BaseWorkInfo::RequestChargerType(bool isCharging, WorkCondition::Charger condition)
{
    std::shared_ptr<Condition> chargerCondition = std::make_shared<Condition>();
    chargerCondition->boolVal = isCharging;
    chargerCondition->enumVal = static_cast<int32_t>(condition);
    conditionMap_.emplace(WorkCondition::Type::CHARGER, chargerCondition);
}

void BaseWorkInfo::RequestBatteryLevel(int32_t battLevel)
{
    std::shared_ptr<Condition> batteryLevelCondition = std::make_shared<Condition>();
    batteryLevelCondition->intVal = battLevel;
    conditionMap_.emplace(WorkCondition::Type::BATTERY_LEVEL, batteryLevelCondition);
}

void BaseWorkInfo::RequestBatteryStatus(WorkCondition::BatteryStatus condition)
{
    std::shared_ptr<Condition> batteryCondition = std::make_shared<Condition>();
    batteryCondition->enumVal = static_cast<int32_t>(condition);
    conditionMap_.emplace(WorkCondition::Type::BATTERY_STATUS, batteryCondition);
}

void BaseWorkInfo::RequestStorageLevel(WorkCondition::Storage condition)
{
    std::shared_ptr<Condition> storageCondition = std::make_shared<Condition>();
    storageCondition->enumVal = static_cast<int32_t>(condition);
    conditionMap_.emplace(WorkCondition::Type::STORAGE, storageCondition);
}

void BaseWorkInfo::RequestRepeatCycle(uint32_t timeInterval, int32_t cycle)
{
    std::shared_ptr<Condition> repeatCycle = std::make_shared<Condition>();
    repeatCycle->uintVal = timeInterval;
    repeatCycle->intVal = cycle;
    repeatCycle->boolVal = false;
    conditionMap_.emplace(WorkCondition::Type::TIMER, repeatCycle);
}

void BaseWorkInfo::RequestRepeatCycle(uint32_t timeInterval)
{
    std::shared_ptr<Condition> repeatCycle = std::make_shared<Condition>();
    repeatCycle->uintVal = timeInterval;
    repeatCycle->boolVal = true;
    conditionMap_.emplace(WorkCondition::Type::TIMER, repeatCycle);
}

void BaseWorkInfo::RequestBaseTimeAndCycle(time_t baseTime, int32_t cycle)
{
    auto it = conditionMap_.find(WorkCondition::Type::TIMER);
    if (it != conditionMap_.end()) {
        std::lock_guard<ffrt::mutex> lock(g_timerCondMutex);
        it->second->timeVal = baseTime;
        it->second->intVal = cycle;
    }
}

void BaseWorkInfo::RequestBaseTime(time_t baseTime)
{
    auto it = conditionMap_.find(WorkCondition::Type::TIMER);
    if (it != conditionMap_.end()) {
        std::lock_guard<ffrt::mutex> lock(g_timerCondMutex);
        it->second->timeVal = baseTime;
    }
}

void BaseWorkInfo::RequestDeepIdle(bool deepIdle)
{
    std::shared_ptr<Condition> deepIdleCondition = std::make_shared<Condition>();
    deepIdleCondition->boolVal = deepIdle;
    conditionMap_.emplace(WorkCondition::Type::DEEP_IDLE, deepIdleCondition);
}

WorkCondition::Network BaseWorkInfo::GetNetworkType() const
{
    auto it = conditionMap_.find(WorkCondition::Type::NETWORK);
    if (it != conditionMap_.end()) {
        return WorkCondition::Network(it->second->enumVal);
    }
    return WorkCondition::Network::NETWORK_UNKNOWN;
}

WorkCondition::Charger BaseWorkInfo::GetChargerType() const
{
    auto it = conditionMap_.find(WorkCondition::Type::CHARGER);
    if (it != conditionMap_.end()) {
        return WorkCondition::Charger(it->second->enumVal);
    }
    return WorkCondition::Charger::CHARGING_UNKNOWN;
}

int32_t BaseWorkInfo::GetBatteryLevel() const
{
    auto it = conditionMap_.find(WorkCondition::Type::BATTERY_LEVEL);
    if (it != conditionMap_.end()) {
        return it->second->intVal;
    }
    return INVALID_VALUE;
}

WorkCondition::BatteryStatus BaseWorkInfo::GetBatteryStatus() const
{
    auto it = conditionMap_.find(WorkCondition::Type::BATTERY_STATUS);
    if (it != conditionMap_.end()) {
        return WorkCondition::BatteryStatus(it->second->enumVal);
    }
    return WorkCondition::BatteryStatus::BATTERY_UNKNOWN;
}

WorkCondition::Storage BaseWorkInfo::GetStorageLevel() const
{
    auto it = conditionMap_.find(WorkCondition::Type::STORAGE);
    if (it != conditionMap_.end()) {
        return WorkCondition::Storage(it->second->enumVal);
    }
    return WorkCondition::Storage::STORAGE_UNKNOWN;
}

bool BaseWorkInfo::IsRepeat() const
{
    auto it = conditionMap_.find(WorkCondition::Type::TIMER);
    if (it != conditionMap_.end()) {
        return it->second->boolVal;
    }
    return false;
}

uint32_t BaseWorkInfo::GetTimeInterval() const
{
    auto it = conditionMap_.find(WorkCondition::Type::TIMER);
    if (it != conditionMap_.end()) {
        return it->second->uintVal;
    }
    return INVALID_TIME_VALUE;
}

int32_t BaseWorkInfo::GetCycleCount() const
{
    auto it = conditionMap_.find(WorkCondition::Type::TIMER);
    if (it != conditionMap_.end()) {
        if (it->second->boolVal) {
            return INVALID_VALUE;
        }
        return it->second->intVal;
    }
    return INVALID_VALUE;
}

time_t BaseWorkInfo::GetBaseTime() const
{
    auto it = conditionMap_.find(WorkCondition::Type::TIMER);
    if (it != conditionMap_.end()) {
        return it->second->timeVal;
    }
    time_t result = 0;
    (void)time(&result);
    return result;
}

WorkCondition::DeepIdle BaseWorkInfo::GetDeepIdle() const
{
    auto it = conditionMap_.find(WorkCondition::Type::DEEP_IDLE);
    if (it == conditionMap_.end()) {
        return WorkCondition::DeepIdle::DEEP_IDLE_UNKNOWN;
    }
    return it->second->boolVal ?
        WorkCondition::DeepIdle::DEEP_IDLE_IN : WorkCondition::DeepIdle::DEEP_IDLE_OUT;
}

bool BaseWorkInfo::MarshallingBase(Parcel &parcel) const
{
    bool ret = parcel.WriteBool(residentSa_);
    ret = ret && parcel.WriteInt32(workId_);
    ret = ret && parcel.WriteInt32(uid_);
    ret = ret && parcel.WriteInt32(saId_);
    ret = ret && parcel.WriteInt32(earliestStartTime_);
    ret = ret && parcel.WriteInt32(deepIdleTime_);
    ret = ret && parcel.WriteUint64(createTime_);
    ret = ret && parcel.WriteUint32(conditionMap_.size());
    for (const auto &entry : conditionMap_) {
        ret = ret && MarshallCondition(parcel, entry.first, entry.second);
    }
    return ret;
}

bool BaseWorkInfo::UnmarshallingBase(Parcel &parcel)
{
    if (!parcel.ReadBool(residentSa_) || !parcel.ReadInt32(workId_) ||
        !parcel.ReadInt32(uid_) || !parcel.ReadInt32(saId_) ||
        !parcel.ReadInt32(earliestStartTime_) || !parcel.ReadInt32(deepIdleTime_) ||
        !parcel.ReadUint64(createTime_)) {
        WS_HILOGE("Failed to read base fields.");
        return false;
    }
    uint32_t mapsize = 0;
    if (!parcel.ReadUint32(mapsize) || mapsize >= MAX_SIZE) {
        WS_HILOGE("Failed to read the mapsize or mapsize is too big.");
        return false;
    }
    conditionMap_ = std::map<WorkCondition::Type, std::shared_ptr<Condition>>();
    for (uint32_t i = 0; i < mapsize; i++) {
        int32_t key = 0;
        auto condition = std::make_shared<Condition>();
        if (!UnmarshallCondition(parcel, key, condition)) {
            return false;
        }
        conditionMap_.emplace(WorkCondition::Type(key), condition);
    }
    return true;
}

bool BaseWorkInfo::MarshallCondition(Parcel &parcel, WorkCondition::Type type,
    const std::shared_ptr<Condition> condition) const
{
    if (!parcel.WriteInt32(static_cast<int32_t>(type))) {
        return false;
    }
    switch (type) {
        case WorkCondition::Type::NETWORK:
        case WorkCondition::Type::BATTERY_STATUS:
        case WorkCondition::Type::STORAGE: {
            return parcel.WriteInt32(condition->enumVal);
        }
        case WorkCondition::Type::CHARGER:
        case WorkCondition::Type::DEEP_IDLE: {
            return parcel.WriteBool(condition->boolVal) && parcel.WriteInt32(condition->enumVal);
        }
        case WorkCondition::Type::BATTERY_LEVEL: {
            return parcel.WriteInt32(condition->intVal);
        }
        case WorkCondition::Type::TIMER: {
            if (!parcel.WriteUint32(condition->uintVal) || !parcel.WriteBool(condition->boolVal)) {
                return false;
            }
            if (!condition->boolVal) {
                std::lock_guard<ffrt::mutex> lock(g_timerCondMutex);
                int32_t cycle = condition->intVal;
                return parcel.WriteInt32(cycle);
            }
            return true;
        }
        default: {
            WS_HILOGE("unknown condition type: %{public}d", static_cast<int32_t>(type));
            return false;
        }
    }
}

bool BaseWorkInfo::UnmarshallCondition(Parcel &parcel, int32_t &key,
    std::shared_ptr<Condition> &condition)
{
    if (!parcel.ReadInt32(key)) {
        return false;
    }
    switch (key) {
        case WorkCondition::Type::NETWORK:
        case WorkCondition::Type::BATTERY_STATUS:
        case WorkCondition::Type::STORAGE: {
            return parcel.ReadInt32(condition->enumVal);
        }
        case WorkCondition::Type::CHARGER:
        case WorkCondition::Type::DEEP_IDLE: {
            return parcel.ReadBool(condition->boolVal) && parcel.ReadInt32(condition->enumVal);
        }
        case WorkCondition::Type::BATTERY_LEVEL: {
            return parcel.ReadInt32(condition->intVal);
        }
        case WorkCondition::Type::TIMER: {
            if (!parcel.ReadUint32(condition->uintVal) || !parcel.ReadBool(condition->boolVal)) {
                return false;
            }
            if (!condition->boolVal) {
                return parcel.ReadInt32(condition->intVal);
            }
            return true;
        }
        default: {
            WS_HILOGE("unknown condition type: %{public}d", key);
            return false;
        }
    }
}

const std::map<WorkCondition::Type, std::shared_ptr<Condition>>& BaseWorkInfo::GetConditionMapRef() const
{
    return conditionMap_;
}

void BaseWorkInfo::ConvertToJsonBase(nlohmann::json &root)
{
    if (uid_ != INVALID_VALUE) {
        root["uid"] = uid_;
    }
    root["workId"] = workId_;
    if (IsSA()) {
        root["saId"] = saId_;
        root["residentSa"] = residentSa_;
    }
    root["earliestStartTime"] = earliestStartTime_;
    root["createTime"] = createTime_;
    ConditionMapToJson(root);
}

bool BaseWorkInfo::ParseFromJsonBase(const nlohmann::json &value)
{
    if (value.is_null() || value.empty()) {
        WS_HILOGE("workinfo json is empty");
        return false;
    }
    if (!value.contains("workId") || !value["workId"].is_number_integer()) {
        WS_HILOGE("workinfo json is invalid, workId is missing or not int");
        return false;
    }
    this->workId_ = value["workId"].get<int32_t>();
    if (value.contains("uid") && value["uid"].is_number_integer()) {
        this->uid_ = value["uid"].get<int32_t>();
    }
    if (value.contains("saId") && value["saId"].is_number_integer() &&
        value.contains("residentSa") && value["residentSa"].is_boolean()) {
        this->saId_ = value["saId"].get<int32_t>();
        this->residentSa_ = value["residentSa"].get<bool>();
    }
    ParseTimeFromJson(value);
    ParseConditionMapFromJson(value);
    return true;
}

void BaseWorkInfo::ConditionMapToJson(nlohmann::json &root)
{
    nlohmann::json conditions;
    for (const auto &entry : conditionMap_) {
        ConditionToJson(conditions, entry.first, entry.second);
    }
    root["conditions"] = conditions;
}

void BaseWorkInfo::ParseConditionMapFromJson(const nlohmann::json &value)
{
    if (!value.contains("conditions") || !value["conditions"].is_object()) {
        return;
    }
    JsonToCondition(value["conditions"]);
}

void BaseWorkInfo::ConditionToJson(nlohmann::json &conditions, WorkCondition::Type type,
    const std::shared_ptr<Condition> &condition) const
{
    switch (type) {
        case WorkCondition::Type::NETWORK: {
            conditions["network"] = condition->enumVal;
            break;
        }
        case WorkCondition::Type::CHARGER: {
            conditions["isCharging"] = condition->boolVal;
            conditions["chargerType"] = condition->enumVal;
            break;
        }
        case WorkCondition::Type::BATTERY_LEVEL: {
            conditions["batteryLevel"] = condition->intVal;
            break;
        }
        case WorkCondition::Type::BATTERY_STATUS: {
            conditions["batteryStatus"] = condition->enumVal;
            break;
        }
        case WorkCondition::Type::STORAGE: {
            conditions["storage"] = condition->enumVal;
            break;
        }
        case WorkCondition::Type::TIMER: {
            conditions["timer"] = condition->uintVal;
            conditions["repeat"] = condition->boolVal;
            time_t baseTime = 0;
            int32_t cycle = INVALID_TIME_VALUE;
            bool isRepeat = condition->boolVal;
            {
                std::lock_guard<ffrt::mutex> lock(g_timerCondMutex);
                baseTime = condition->timeVal;
                cycle = condition->intVal;
            }
            conditions["baseTime"] = baseTime;
            if (!isRepeat) {
                conditions["cycle"] = cycle;
            }
            break;
        }
        case WorkCondition::Type::DEEP_IDLE: {
            conditions["isDeepIdle"] = condition->boolVal;
            conditions["deepIdleTime"] = GetDeepIdleTime();
            break;
        }
        default: {}
    }
}

void BaseWorkInfo::JsonToCondition(const nlohmann::json &conditions)
{
    if (conditions.contains("network") && conditions["network"].is_number_integer()) {
        this->RequestNetworkType(WorkCondition::Network(conditions["network"].get<int32_t>()));
    }
    if (conditions.contains("isCharging") && conditions["isCharging"].is_boolean() &&
        conditions.contains("chargerType") && conditions["chargerType"].is_number_integer()) {
        this->RequestChargerType(conditions["isCharging"].get<bool>(),
            WorkCondition::Charger(conditions["chargerType"].get<int32_t>()));
    }
    if (conditions.contains("batteryLevel") && conditions["batteryLevel"].is_number_integer()) {
        this->RequestBatteryLevel(conditions["batteryLevel"].get<int32_t>());
    }
    if (conditions.contains("batteryStatus") && conditions["batteryStatus"].is_number_integer()) {
        this->RequestBatteryStatus(WorkCondition::BatteryStatus(conditions["batteryStatus"].get<int32_t>()));
    }
    if (conditions.contains("storage") && conditions["storage"].is_number_integer()) {
        this->RequestStorageLevel(WorkCondition::Storage(conditions["storage"].get<int32_t>()));
    }
    if (conditions.contains("isDeepIdle") && conditions["isDeepIdle"].is_boolean()) {
        this->RequestDeepIdle(conditions["isDeepIdle"].get<bool>());
    }
    if (conditions.contains("deepIdleTime") && conditions["deepIdleTime"].is_number_integer()) {
        this->SetDeepIdleTime(conditions["deepIdleTime"].get<int32_t>());
    }
    ParseTimerFromJson(conditions);
}

void BaseWorkInfo::ParseTimerFromJson(const nlohmann::json &conditions)
{
    if (conditions.contains("timer") && conditions["timer"].is_number_integer() &&
        conditions.contains("repeat") && conditions["repeat"].is_boolean()) {
        if (conditions["repeat"].get<bool>()) {
            this->RequestRepeatCycle(conditions["timer"].get<int32_t>());
        } else {
            if (conditions.contains("cycle") && conditions["cycle"].is_number_integer()) {
                this->RequestRepeatCycle(conditions["timer"].get<int32_t>(), conditions["cycle"].get<int32_t>());
            }
        }
        if (conditions.contains("baseTime") && conditions["baseTime"].is_number_integer()) {
            time_t baseTime = (time_t)(conditions["baseTime"].get<int64_t>());
            this->RequestBaseTime(baseTime);
        }
    }
}

void BaseWorkInfo::ParseTimeFromJson(const nlohmann::json &value)
{
    if (value.contains("earliestStartTime") && value["earliestStartTime"].is_number_integer()) {
        this->earliestStartTime_ = value["earliestStartTime"].get<int32_t>();
    }
    if (value.contains("createTime") && value["createTime"].is_number_integer()) {
        this->createTime_ = value["createTime"].get<uint64_t>();
    }
}

void BaseWorkInfo::ClearDeepIdleExtraConditions()
{
    if (GetDeepIdle() != WorkCondition::DeepIdle::DEEP_IDLE_IN) {
        return;
    }
    conditionMap_.erase(WorkCondition::Type::CHARGER);
    conditionMap_.erase(WorkCondition::Type::BATTERY_LEVEL);
    conditionMap_.erase(WorkCondition::Type::BATTERY_STATUS);
    deepIdleTime_ = 0;
}
} // namespace WorkScheduler
} // namespace OHOS