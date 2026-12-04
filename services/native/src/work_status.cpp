/*
 * Copyright (c) 2022-2026 Huawei Device Co., Ltd.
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

#include "work_status.h"

#include "time_service_client.h"
#include "work_datashare_helper.h"
#include "work_sched_errors.h"
#include "work_sched_utils.h"
#include "work_scheduler_service.h"
#include "work_sched_hilog.h"
#ifdef DEVICE_USAGE_STATISTICS_ENABLE
#include "bundle_active_client.h"
#include "bundle_active_group_map.h"
#include "bundle_active_group_common.h"
#endif
#include "parameters.h"
#include "work_sched_data_manager.h"
#include "work_sched_config.h"
#include "work_sched_constants.h"
#include <unordered_map>
#include <cinttypes>
#ifdef POWERMGR_BATTERY_MANAGER_ENABLE
#include "battery_srv_client.h"
#endif
#include "res_type.h"

using namespace std;

extern "C" int32_t ReportSyncEventInProcess(uint32_t resType, int64_t value,
    const nlohmann::json& payload, nlohmann::json& reply);
extern "C" void ReportDataInProcess(uint32_t resType, int64_t value, const nlohmann::json& payload);

namespace OHOS {
namespace WorkScheduler {
static const double ONE_SECOND = 1000.0;
static bool g_groupDebugMode = false;
static const int64_t MIN_INTERVAL_DEFAULT = 2 * 60 * 60 * 1000;
std::map<int32_t, time_t> WorkStatus::s_uid_last_time_map;
std::map<int32_t, time_t> WorkStatus::performanceSensitiveLastTimeMap_;
WorkStatus::HighPerfTimerState WorkStatus::highPerfState_;
const int32_t DEFAULT_PRIORITY = 10000;
const int32_t HIGH_PRIORITY = 0;
const int32_t ACTIVE_GROUP = 10;
const int32_t APP_INDEX_MINOR_MODE = 10000;
const string SWITCH_ON = "1";
const string DELIMITER = ",";
const string DEVICE_TYPE_PC = "2in1";
const string DEVICE_TYPE_TABLET = "tablet";
ffrt::mutex WorkStatus::mutex_;
std::map<int32_t, int32_t> WorkStatus::dumpAppGroupMap_;

#ifdef DEVICE_USAGE_STATISTICS_ENABLE
namespace GroupConst {
constexpr int32_t APP_TYPE_EMAIL = 673;
constexpr int64_t ONE_MINUTE = 60 * 1000LL;
constexpr int64_t TWENTY_MINUTE = 20 * ONE_MINUTE;
constexpr int64_t THIRTY_MINUTE = 30 * ONE_MINUTE;

const std::unordered_map<int32_t, int64_t> GROUP_INTERVAL_MAP = {
    {DeviceUsageStats::DeviceUsageStatsGroupConst::ACTIVE_GROUP_FORCED_SET, 0},
    {DeviceUsageStats::DeviceUsageStatsGroupConst::ACTIVE_GROUP_ALIVE,
        DeviceUsageStats::DeviceUsageStatsGroupConst::TWO_HOUR},
    {DeviceUsageStats::DeviceUsageStatsGroupConst::ACTIVE_GROUP_DAILY,
        DeviceUsageStats::DeviceUsageStatsGroupConst::TWO_HOUR},
    {DeviceUsageStats::DeviceUsageStatsGroupConst::ACTIVE_GROUP_FIXED,
        DeviceUsageStats::DeviceUsageStatsGroupConst::TWO_HOUR},
    {DeviceUsageStats::DeviceUsageStatsGroupConst::ACTIVE_GROUP_RARE,
        DeviceUsageStats::DeviceUsageStatsGroupConst::TWO_HOUR},
    {DeviceUsageStats::DeviceUsageStatsGroupConst::ACTIVE_GROUP_LIMIT,
        DeviceUsageStats::DeviceUsageStatsGroupConst::FOURTY_EIGHT_HOUR},
};

const std::unordered_map<int32_t, int64_t> MAIL_APP_GROUP_INTERVAL_MAP = {
    {DeviceUsageStats::DeviceUsageStatsGroupConst::ACTIVE_GROUP_FORCED_SET, 0},
    {DeviceUsageStats::DeviceUsageStatsGroupConst::ACTIVE_GROUP_ALIVE, THIRTY_MINUTE},
    {DeviceUsageStats::DeviceUsageStatsGroupConst::ACTIVE_GROUP_DAILY,
        2 * DeviceUsageStats::DeviceUsageStatsGroupConst::TWO_HOUR},
    {DeviceUsageStats::DeviceUsageStatsGroupConst::ACTIVE_GROUP_FIXED,
        DeviceUsageStats::DeviceUsageStatsGroupConst::TWELVE_HOUR},
    {DeviceUsageStats::DeviceUsageStatsGroupConst::ACTIVE_GROUP_RARE,
        DeviceUsageStats::DeviceUsageStatsGroupConst::TWENTY_FOUR_HOUR},
    {DeviceUsageStats::DeviceUsageStatsGroupConst::ACTIVE_GROUP_LIMIT,
        DeviceUsageStats::DeviceUsageStatsGroupConst::FOURTY_EIGHT_HOUR},
};
} // namespace GroupConst
#endif

std::unordered_map<WorkCondition::Type, std::string> COND_TYPE_STRING_MAP = {
    {WorkCondition::Type::NETWORK, "NETWORK"},
    {WorkCondition::Type::CHARGER, "CHARGER"},
    {WorkCondition::Type::BATTERY_STATUS, "BATTERY_STATUS"},
    {WorkCondition::Type::BATTERY_LEVEL, "BATTERY_LEVEL"},
    {WorkCondition::Type::STORAGE, "STORAGE"},
    {WorkCondition::Type::TIMER, "TIMER"},
    {WorkCondition::Type::GROUP, "GROUP"},
    {WorkCondition::Type::DEEP_IDLE, "DEEP_IDLE"},
    {WorkCondition::Type::STANDBY, "STANDBY"}
};

time_t getCurrentTime()
{
    time_t result;
    time(&result);
    return result;
}

time_t WorkStatus::getOppositeTime()
{
    time_t result;
    sptr<MiscServices::TimeServiceClient> timer = MiscServices::TimeServiceClient::GetInstance();
    result = static_cast<time_t>(timer->GetBootTimeMs());
    int32_t dumpAppGroup = GetDumpAppGroup(uid_);
    if (dumpAppGroup > 0) {
        result = static_cast<time_t>(timer->GetWallTimeMs());
        WS_HILOGD("uid: %{public}d set group: %{public}d.", uid_, dumpAppGroup);
    }
    return result;
}

WorkStatus::WorkStatus(WorkInfo &workInfo, int32_t uid)
{
    this->workInfo_ = make_shared<WorkInfo>(workInfo);
    this->workId_ = MakeWorkId(workInfo.GetWorkId(), uid);
    this->bundleName_ = workInfo.GetBundleName();
    this->abilityName_ = workInfo.GetAbilityName();
    this->baseTime_.store(workInfo.GetBaseTime());
    this->uid_ = uid;
    this->userId_ = WorkSchedUtils::GetUserIdByUid(uid);
    if (workInfo.GetConditionMap()->count(WorkCondition::Type::TIMER) > 0) {
        auto workTimerCondition = workInfo.GetConditionMap()->at(WorkCondition::Type::TIMER);
        shared_ptr<Condition> timeCondition = make_shared<Condition>();
        timeCondition->uintVal = workTimerCondition->uintVal;
        timeCondition->boolVal = workTimerCondition->boolVal;
        if (!workTimerCondition->boolVal) {
            timeCondition->intVal = workTimerCondition->intVal;
        }
        std::lock_guard<ffrt::mutex> lock(conditionMapMutex_);
        conditionMap_.emplace(WorkCondition::Type::TIMER, timeCondition);
    }
    this->persisted_ = workInfo.IsPersisted();
    this->priority_ = GetPriority();
    this->currentStatus_ = WAIT_CONDITION;
    this->minInterval_ = MIN_INTERVAL_DEFAULT;
    this->groupChanged_ = false;
}

WorkStatus::~WorkStatus() {}

int32_t WorkStatus::OnConditionChanged(WorkCondition::Type &type, shared_ptr<Condition> value)
{
    conditionStatus_.clear();
    if (workInfo_->GetConditionMap()->count(type) > 0 &&
        type != WorkCondition::Type::TIMER &&
        type != WorkCondition::Type::GROUP) {
        std::lock_guard<ffrt::mutex> lock(conditionMapMutex_);
        if (conditionMap_.count(type) > 0 &&
            type >= WorkCondition::Type::NETWORK &&
            type <= WorkCondition::Type::UNKNOWN) {
            conditionMap_.at(type) = value;
        } else {
            conditionMap_.emplace(type, value);
        }
    }
    if (workInfo_->IsSA()) {
        if (IsSAReady()) {
            MarkStatus(Status::CONDITION_READY);
        }
        return ERR_OK;
    }
    groupChanged_ = false;
    if (type == WorkCondition::Type::GROUP && value && value->boolVal) {
        WS_HILOGD("Group changed, bundleName: %{public}s.", value->strVal.c_str());
        groupChanged_ = true;
        if (value->intVal == userId_ && value->strVal == bundleName_) {
            SetMinIntervalByGroup(value->enumVal);
        } else {
            return E_GROUP_CHANGE_NOT_MATCH_HAP;
        }
    }
    if (!IsStandbyExemption()) {
        HasTimeout();
        return E_GROUP_CHANGE_NOT_MATCH_HAP;
    }
    if (IsReady()) {
        MarkStatus(Status::CONDITION_READY);
    }
    return ERR_OK;
}

string WorkStatus::MakeWorkId(int32_t workId, int32_t uid)
{
    return string("u") + to_string(uid) + "_" + to_string(workId);
}

void WorkStatus::MarkTimeout()
{
    lastTimeout_ = true;
}

void WorkStatus::MarkStatus(Status status)
{
    std::unique_lock<ffrt::shared_mutex> lock(statusMutex_);
    currentStatus_ = status;
}

void WorkStatus::MarkRound() {}

void WorkStatus::UpdateTimerIfNeed()
{
    std::lock_guard<ffrt::mutex> lock(conditionMapMutex_);
    if (conditionMap_.count(WorkCondition::Type::TIMER) > 0) {
        time_t newBaseTime = getCurrentTime();
        baseTime_.store(newBaseTime);
        if (conditionMap_.at(WorkCondition::Type::TIMER)->boolVal) {
            workInfo_->RequestBaseTime(newBaseTime);
            DelayedSingleton<WorkSchedulerService>::GetInstance()->RefreshPersistedWorks();
            return;
        }
        int32_t cycleLeft = conditionMap_.at(WorkCondition::Type::TIMER)->intVal;
        conditionMap_.at(WorkCondition::Type::TIMER)->intVal = cycleLeft - 1;
        workInfo_->RequestBaseTimeAndCycle(newBaseTime, cycleLeft - 1);
        DelayedSingleton<WorkSchedulerService>::GetInstance()->RefreshPersistedWorks();
    }
}

bool WorkStatus::NeedRemove()
{
    std::lock_guard<ffrt::mutex> lock(conditionMapMutex_);
    if (conditionMap_.count(WorkCondition::Type::TIMER) <= 0) {
        return true;
    }
    if (conditionMap_.at(WorkCondition::Type::TIMER)->boolVal) {
        return false;
    }
    if (conditionMap_.at(WorkCondition::Type::TIMER)->intVal <= 0) {
        return true;
    }
    return false;
}

bool WorkStatus::IsSameUser()
{
    if (userId_ > 0 && !WorkSchedUtils::IsIdActive(userId_)) {
        return false;
    }
    return true;
}

bool WorkStatus::IsCurrentMode()
{
    std::string deviceType = OHOS::system::GetParameter("const.product.devicetype", "");
    // 非PC & 非平板
    if (deviceType != DEVICE_TYPE_PC && deviceType != DEVICE_TYPE_TABLET) {
        return true;
    }
    // 当前任务所属任务模式是否主模式
    bool mainModeWork = workInfo_->GetAppIndex() < APP_INDEX_MINOR_MODE ? true : false;
    // 当前模式是否PC模式，1代表pc模式，0代表非pc模式
    int32_t pcMode = OHOS::system::GetBoolParameter("persist.sceneboard.ispcmode", false) ? 1 : 0;
    // 设备主模式，0：主tablet, 1: 主2in1
    int32_t deviceMainMode = OHOS::system::GetIntParameter("const.sceneboard.mainmode", -1);
    if (deviceMainMode == -1) {
        return true;
    }
    // 当前模式是否主模式
    bool mainMode = pcMode == deviceMainMode;
    // 当前模式与当前任务所属模式是否一致
    return mainModeWork == mainMode;
}

bool WorkStatus::IsUriKeySwitchOn()
{
    if (!workInfo_->IsPreinstalled()) {
        return true;
    }
    if (workInfo_->GetUriKey().empty()) {
        WS_HILOGE("key is empty %{public}s", workId_.c_str());
        return false;
    }
    string key = workInfo_->GetUriKey();
    string value;
    (void)WorkDatashareHelper::GetInstance().GetStringValue(key, value);
    if (value == SWITCH_ON) {
        return true;
    }
    WS_HILOGE("workid %{public}s key %{public}s, value is 0", workId_.c_str(), key.c_str());
    return false;
}

bool WorkStatus::IsReady()
{
    conditionStatus_.clear();
    if (!IsSameUser()) {
        conditionStatus_ += DELIMITER + "notSameUser";
        return false;
    }
    if (!IsCurrentMode()) {
        conditionStatus_ += DELIMITER + "notCurrentMode";
        return false;
    }
    if (IsRunning()) {
        HasTimeout();
        conditionStatus_ += DELIMITER + "running";
        return false;
    }
    if (!IsConditionReady()) {
        return false;
    }
    if (!IsUriKeySwitchOn()) {
        conditionStatus_ += DELIMITER + "uriKeyOFF";
        return false;
    }
    if (workInfo_->IsPerformanceSensitive() && !IsPerformanceSensitiveReady()) {
        return false;
    }
    if (DelayedSingleton<WorkSchedulerService>::GetInstance()->CheckEffiResApplyInfo(uid_)) {
        conditionStatus_ += DELIMITER + "effiResWhitelist";
        return true;
    }
    if (!g_groupDebugMode && ((!groupChanged_ && !SetMinInterval()) || minInterval_ == -1)) {
        WS_HILOGE("Work can't ready due to false group, forbidden group or unused group, bundleName:%{public}s, "
            "minInterval:%{public}" PRId64 ", workId:%{public}s", bundleName_.c_str(), minInterval_, workId_.c_str());
        return false;
    }
    return IsMinIntervalReady();
}

bool WorkStatus::IsMinIntervalReady()
{
    time_t lastTime = 0;
    if (!GetUidLastTime(uid_, lastTime)) {
        // first run task
        if (CheckEarliestStartTime()) {
            WS_HILOGE("The initial startup time does not meet the EarliestStartTime requirement.");
            return false;
        }
        conditionStatus_ += DELIMITER + "firstTrigger";
        return true;
    }
    double del = difftime(getOppositeTime(), lastTime);
    if (del < minInterval_) {
        conditionStatus_ += DELIMITER + COND_TYPE_STRING_MAP[WorkCondition::Type::GROUP] + "&" + NOT_OK + "(" +
            to_string(static_cast<long>(del)) + ":" + to_string(minInterval_) + ")";
        needRetrigger_ = true;
        timeRetrigger_ = int(minInterval_ - del + ONE_SECOND);
        return false;
    }
    WS_HILOGI("All condition ready, bundleName:%{public}s, abilityName:%{public}s, workId:%{public}s, "
        "groupChanged:%{public}d, minInterval:%{public}" PRId64 ", del = %{public}f",
        bundleName_.c_str(), abilityName_.c_str(), workId_.c_str(), groupChanged_, minInterval_, del);
    return true;
}

bool WorkStatus::IsSAReady()
{
    conditionStatus_.clear();
    if (!IsStandbyExemption()) {
        return false;
    }
    if (!IsConditionReady()) {
        return false;
    }
    WS_HILOGI("All condition ready, saId:%{public}d, workId:%{public}s", workInfo_->GetSaId(), workId_.c_str());
    return true;
}

bool WorkStatus::IsPerformanceSensitiveReady()
{
    // 上次在大核运行时间和当前不是同一天，清零大核运行时长
    if (!IsSameDay(WorkSchedUtils::GetCurrentTimeMs(), GetLastHighPerfEndTime())) {
        SetHighPerfDuration(0);
    }
    // 当天大核运行时长超过10分钟，不允许执行
    if (GetHighPerfDuration() >= MAX_HIGH_PERF_DURATION) {
        conditionStatus_ += DELIMITER + "highPerfDuration" + "&" + NOT_OK;
        WS_HILOGE("performance sensitive work not ready, highPerfDuration exceeds limit, workId:%{public}s, "
            "highPerfDuration:%{public}" PRIu64, workId_.c_str(), GetHighPerfDuration());
        return false;
    }
    // 该应用距上次在大核运行时间是否满足24小时
    time_t performanceSensitiveLastTime = 0;
    if (GetPerformanceSensitiveLastTime(uid_, performanceSensitiveLastTime)) {
        double del = difftime(getOppositeTime(), performanceSensitiveLastTime);
        if (del < ONE_DAY_MS) {
            conditionStatus_ += DELIMITER + "performanceSensitive" + "&" + NOT_OK + "(" +
                to_string(static_cast<long>(del)) + ":" + to_string(ONE_DAY_MS) + ")";
            needRetrigger_ = true;
            timeRetrigger_ = int(ONE_DAY_MS - del + ONE_SECOND);
            WS_HILOGE("performance sensitive work not ready, already executed today, workId:%{public}s, del:%{public}f",
                workId_.c_str(), del);
            return false;
        }
    }
    return true;
}

bool WorkStatus::IsConditionReady()
{
    auto workConditionMap = workInfo_->GetConditionMap();
    std::lock_guard<ffrt::mutex> lock(conditionMapMutex_);
    bool isReady = true;
    for (auto it : *workConditionMap) {
        if (conditionMap_.count(it.first) <= 0) {
            conditionStatus_ += DELIMITER + COND_TYPE_STRING_MAP[it.first] + "&" + NOT_OK;
            isReady = false;
            break;
        }
        if (!IsBatteryAndNetworkReady(it.first) || !IsStorageReady(it.first) ||
            !IsChargerReady(it.first) || !IsNapReady(it.first)) {
            conditionStatus_ += DELIMITER + COND_TYPE_STRING_MAP[it.first] + "&" + NOT_OK;
            isReady = false;
            break;
        }
        if (!IsTimerReady(it.first)) {
            isReady = false;
            break;
        }
        conditionStatus_ += DELIMITER + COND_TYPE_STRING_MAP[it.first] + "&" + OK;
    }
    return isReady;
}

bool WorkStatus::IsBatteryAndNetworkReady(WorkCondition::Type type)
{
    auto workConditionMap = workInfo_->GetConditionMap();
    switch (type) {
        case WorkCondition::Type::NETWORK: {
            if (conditionMap_.at(type)->enumVal == WorkCondition::Network::NETWORK_UNKNOWN) {
                return false;
            }
            if (workConditionMap->at(type)->enumVal != WorkCondition::Network::NETWORK_TYPE_ANY &&
                workConditionMap->at(type)->enumVal != conditionMap_.at(type)->enumVal) {
                return false;
            }
            break;
        }
        case WorkCondition::Type::BATTERY_STATUS: {
            int32_t batteryReq = workConditionMap->at(type)->enumVal;
            if (batteryReq != WorkCondition::BatteryStatus::BATTERY_STATUS_LOW_OR_OKAY &&
                batteryReq != conditionMap_.at(type)->enumVal) {
                return false;
            }
            break;
        }
        case WorkCondition::Type::BATTERY_LEVEL: {
            if (workConditionMap->at(type)->intVal > conditionMap_.at(type)->intVal) {
                return false;
            }
            break;
        }
        default:
            break;
    }
    return true;
}

bool WorkStatus::IsChargerReady(WorkCondition::Type type)
{
    if (type != WorkCondition::Type::CHARGER) {
        return true;
    }
    auto conditionSet = workInfo_->GetConditionMap()->at(WorkCondition::Type::CHARGER);
    auto conditionCurrent = conditionMap_.at(WorkCondition::Type::CHARGER);
    if (conditionSet->boolVal != conditionCurrent->boolVal) {
        return false;
    }
    if (conditionSet->boolVal) {
        if (conditionCurrent->enumVal != conditionSet->enumVal && conditionSet->enumVal !=
            static_cast<int32_t>(WorkCondition::Charger::CHARGING_PLUGGED_ANY)) {
            return false;
        }
    } else {
        if (conditionCurrent->enumVal != static_cast<int32_t>(WorkCondition::Charger::CHARGING_UNPLUGGED)) {
            return false;
        }
    }
    return true;
}

bool WorkStatus::IsStorageReady(WorkCondition::Type type)
{
    if (type != WorkCondition::Type::STORAGE) {
        return true;
    }
    auto workConditionMap = workInfo_->GetConditionMap();
    if (workConditionMap->at(type)->enumVal != WorkCondition::Storage::STORAGE_LEVEL_LOW_OR_OKAY &&
        workConditionMap->at(type)->enumVal != conditionMap_.at(type)->enumVal) {
        return false;
    }
    return true;
}

bool WorkStatus::IsStandbyExemption()
{
    auto dataManager = DelayedSingleton<DataManager>::GetInstance();
    if (dataManager->IsInDeviceStandyRestrictlist(bundleName_)) {
        WS_HILOGD("%{public}s is in restrict list", bundleName_.c_str());
        return false;
    }
    if (dataManager->GetDeviceSleep()) {
        if (workInfo_->IsSA()) {
            return false;
        }
        return dataManager->IsInDeviceStandyWhitelist(bundleName_);
    }
    return true;
}

bool WorkStatus::IsTimerReady(WorkCondition::Type type)
{
    if (type != WorkCondition::Type::TIMER) {
        return true;
    }
    auto workConditionMap = workInfo_->GetConditionMap();
    uint32_t intervalTime = workConditionMap->at(WorkCondition::Type::TIMER)->uintVal;
    time_t lastTime = 0;
    GetUidLastTime(uid_, lastTime);
    double currentdel = difftime(getCurrentTime(), baseTime_.load()) * ONE_SECOND;
    double oppositedel = difftime(getOppositeTime(), lastTime);
    double del = currentdel > oppositedel ? currentdel : oppositedel;
    if (del < intervalTime) {
        conditionStatus_ += DELIMITER + COND_TYPE_STRING_MAP[type] + "&" + NOT_OK + "(" +
            to_string(static_cast<long>(del)) + ":" + to_string(intervalTime) + ")";
        return false;
    }
    return true;
}

double WorkStatus::TimeUntilLast()
{
    time_t lastTime = 0;
    GetUidLastTime(uid_, lastTime);
    double currentdel = difftime(getCurrentTime(), baseTime_.load()) * ONE_SECOND;
    double oppositedel = difftime(getOppositeTime(), lastTime);
    return currentdel > oppositedel ? currentdel : oppositedel;
}

bool WorkStatus::IsNapReady(WorkCondition::Type type)
{
    if (type != WorkCondition::Type::DEEP_IDLE) {
        return true;
    }
    auto conditionSet = workInfo_->GetConditionMap()->at(WorkCondition::Type::DEEP_IDLE);
    auto conditionCurrent = conditionMap_.at(WorkCondition::Type::DEEP_IDLE);
    if (conditionSet->boolVal != conditionCurrent->boolVal) {
        return false;
    }
    return true;
}

bool WorkStatus::IsChargingState()
{
#ifdef POWERMGR_BATTERY_MANAGER_ENABLE
    auto type = PowerMgr::BatterySrvClient::GetInstance().GetPluggedType();
    return type != PowerMgr::BatteryPluggedType::PLUGGED_TYPE_NONE &&
        type != PowerMgr::BatteryPluggedType::PLUGGED_TYPE_BUTT;
#else
    return false;
#endif
}

#ifdef DEVICE_USAGE_STATISTICS_ENABLE
bool WorkStatus::IsMailApp()
{
    nlohmann::json payload;
    nlohmann::json reply;
    payload["bundleName"] = bundleName_;
    int32_t ret = ReportSyncEventInProcess(
        ResourceSchedule::ResType::SYNC_RES_TYPE_GET_APP_TYPE, 0, payload, reply);
    if (ret != ERR_OK) {
        WS_HILOGE("getapp type err:%{public}d", ret);
        return false;
    }
    std::vector<int32_t> pkgTypes;
    std::string pkgTypesStr = "[";
    if (reply.contains("thirdKindIds") && reply.at("thirdKindIds").is_array()) {
        for (const auto &kindId : reply["thirdKindIds"]) {
            if (kindId.is_number_integer()) {
                pkgTypes.emplace_back(kindId.get<int32_t>());
                pkgTypesStr += std::to_string(kindId.get<int32_t>());
            }
        }
    } else {
        WS_HILOGD("no thirdKindIds");
    }

    pkgTypesStr += "]";
    WS_HILOGD("IsMailApp type bundleName_:%{public}s, pkgTypes:%{public}s", bundleName_.c_str(), pkgTypesStr.c_str());

    for (const auto& type : pkgTypes) {
        if (type == GroupConst::APP_TYPE_EMAIL) {
            return true;
        }
    }
    return false;
}
#endif

bool WorkStatus::SetMinInterval()
{
#ifdef DEVICE_USAGE_STATISTICS_ENABLE
    int32_t dumpAppGroup = GetDumpAppGroup(uid_);
    if (dumpAppGroup > 0) {
        WS_HILOGD("app %{public}s, set group is: %{public}d.", bundleName_.c_str(), dumpAppGroup);
        return SetMinIntervalByGroup(dumpAppGroup);
    }
    int32_t group = 0;
    if (workInfo_->IsCallBySystemApp()) {
        WS_HILOGD("system app %{public}s, default group is active.", bundleName_.c_str());
        return SetMinIntervalByGroup(DeviceUsageStats::DeviceUsageStatsGroupConst::ACTIVE_GROUP_ALIVE);
    }
    bool res = DelayedSingleton<DataManager>::GetInstance()->FindGroup(bundleName_, userId_, group);
    if (!res) {
        WS_HILOGI("no cache find, bundleName:%{public}s", bundleName_.c_str());
        auto errCode = DeviceUsageStats::BundleActiveClient::GetInstance().QueryAppGroup(group, bundleName_, userId_);
        if (errCode != ERR_OK) {
            WS_HILOGE("query package group failed. userId = %{public}d, bundleName = %{public}s",
                userId_, bundleName_.c_str());
            group = DeviceUsageStats::DeviceUsageStatsGroupConst::ACTIVE_GROUP_ALIVE;
        }
        DelayedSingleton<DataManager>::GetInstance()->AddGroup(bundleName_, userId_, group);
    }
#else
    int32_t group = ACTIVE_GROUP;
#endif
    return SetMinIntervalByGroup(group);
}

bool WorkStatus::SetMinIntervalByGroup(int32_t group)
{
    groupChanged_ = true;

#ifdef DEVICE_USAGE_STATISTICS_ENABLE
    int32_t newGroup = group;
    if (DelayedSingleton<WorkSchedulerConfig>::GetInstance()->IsInActiveGroupWhitelist(bundleName_) &&
        group > DeviceUsageStats::DeviceUsageStatsGroupConst::ACTIVE_GROUP_FIXED) {
        newGroup = DeviceUsageStats::DeviceUsageStatsGroupConst::ACTIVE_GROUP_FIXED;
    }
    if (IsChargingState()) {
        SetMinIntervalWhenCharging(newGroup);
    } else {
        SetMinIntervalWhenNotCharging(newGroup);
    }
#else
    minInterval_ = MIN_INTERVAL_DEFAULT;
#endif
    WS_HILOGD("set min interval to %{public}" PRId64 " by group %{public}d", minInterval_, group);
    return true;
}

#ifdef DEVICE_USAGE_STATISTICS_ENABLE
void WorkStatus::SetMinIntervalWhenCharging(int32_t group)
{
    auto itMap = GroupConst::GROUP_INTERVAL_MAP.find(group);
    if (itMap == GroupConst::GROUP_INTERVAL_MAP.end()) {
        WS_HILOGE("query package group interval failed. group:%{public}d, bundleName:%{public}s",
            group, bundleName_.c_str());
        minInterval_ = HandleMinInterval(INVALID_VALUE, group);
        return;
    }
    if (IsMailApp() && group == DeviceUsageStats::DeviceUsageStatsGroupConst::ACTIVE_GROUP_ALIVE) {
        minInterval_ = GroupConst::TWENTY_MINUTE;
        WS_HILOGD("set min interval to %{public}" PRId64 " by group %{public}d, bundleName:%{public}s",
            minInterval_, group, bundleName_.c_str());
    } else {
        minInterval_ = HandleMinInterval(itMap->second, group);
        WS_HILOGD("set min interval to %{public}" PRId64 " by group %{public}d, bundleName:%{public}s",
            minInterval_, group, bundleName_.c_str());
    }
}

void WorkStatus::SetMinIntervalWhenNotCharging(int32_t group)
{
    if (IsMailApp()) {
        auto itMap = GroupConst::MAIL_APP_GROUP_INTERVAL_MAP.find(group);
        if (itMap != GroupConst::MAIL_APP_GROUP_INTERVAL_MAP.end()) {
            minInterval_ = HandleMinInterval(itMap->second, group);
            WS_HILOGD("set min interval to %{public}" PRId64 " by group %{public}d, bundleName:%{public}s",
                minInterval_, group, bundleName_.c_str());
        } else {
            WS_HILOGE("query mail app group interval failed. group:%{public}d, bundleName:%{public}s",
                group, bundleName_.c_str());
            minInterval_ = HandleMinInterval(INVALID_VALUE, group);
        }
    } else {
        auto itMap = DeviceUsageStats::DeviceUsageStatsGroupMap::groupIntervalMap_.find(group);
        if (itMap != DeviceUsageStats::DeviceUsageStatsGroupMap::groupIntervalMap_.end()) {
            WS_HILOGD("SetMinIntervalWhenNotCharging not mailApp. group:%{public}d, bundleName:%{public}s",
                group, bundleName_.c_str());
            minInterval_ = HandleMinInterval(itMap->second, group);
        } else {
            WS_HILOGE("query package group interval failed. group:%{public}d, bundleName:%{public}s",
                group, bundleName_.c_str());
            minInterval_ = HandleMinInterval(INVALID_VALUE, group);
        }
    }
}
#endif

void WorkStatus::SetMinIntervalByDump(int64_t interval)
{
    WS_HILOGD("set min interval by dump to %{public}" PRId64 "", interval);
    g_groupDebugMode = interval == 0 ? false : true;
    minInterval_ = interval == 0 ? minInterval_ : interval;
}

int64_t WorkStatus::GetMinInterval()
{
    return minInterval_;
}

void WorkStatus::UpdateUidLastTimeMap()
{
    time_t lastTime = getOppositeTime();
    std::lock_guard<ffrt::mutex> lock(mutex_);
    s_uid_last_time_map[uid_] = lastTime;
    if (workInfo_->IsPerformanceSensitive()) {
        performanceSensitiveLastTimeMap_[uid_] = lastTime;
    }
}

void WorkStatus::ClearUidLastTimeMap(int32_t uid)
{
    std::lock_guard<ffrt::mutex> lock(mutex_);
    s_uid_last_time_map.erase(uid);
    performanceSensitiveLastTimeMap_.erase(uid);
}

bool WorkStatus::GetUidLastTime(int32_t uid, time_t &lastTime)
{
    std::lock_guard<ffrt::mutex> lock(mutex_);
    auto it = s_uid_last_time_map.find(uid);
    if (it == s_uid_last_time_map.end()) {
        return false;
    }
    lastTime = it->second;
    return true;
}

bool WorkStatus::GetPerformanceSensitiveLastTime(int32_t uid, time_t &lastTime)
{
    std::lock_guard<ffrt::mutex> lock(mutex_);
    auto it = performanceSensitiveLastTimeMap_.find(uid);
    if (it == performanceSensitiveLastTimeMap_.end()) {
        return false;
    }
    lastTime = it->second;
    return true;
}

bool WorkStatus::IsRunning()
{
    std::shared_lock<ffrt::shared_mutex> lock(statusMutex_);
    return currentStatus_ == RUNNING;
}

bool WorkStatus::IsPaused()
{
    std::shared_lock<ffrt::shared_mutex> lock(statusMutex_);
    return paused_;
}

bool WorkStatus::IsReadyStatus()
{
    std::shared_lock<ffrt::shared_mutex> lock(statusMutex_);
    return currentStatus_ == CONDITION_READY;
}

bool WorkStatus::IsRemoved()
{
    std::shared_lock<ffrt::shared_mutex> lock(statusMutex_);
    return currentStatus_ == REMOVED;
}

bool WorkStatus::IsLastWorkTimeout()
{
    return lastTimeout_;
}

bool WorkStatus::IsRepeating()
{
    std::lock_guard<ffrt::mutex> lock(conditionMapMutex_);
    if (conditionMap_.count(WorkCondition::Type::TIMER) <= 0) {
        return false;
    }
    if (conditionMap_.at(WorkCondition::Type::TIMER)->boolVal) {
        return true;
    } else {
        return conditionMap_.at(WorkCondition::Type::TIMER)->intVal > 0;
    }
}

WorkStatus::Status WorkStatus::GetStatus()
{
    std::shared_lock<ffrt::shared_mutex> lock(statusMutex_);
    return currentStatus_;
}

int WorkStatus::GetPriority()
{
    if ((OHOS::system::GetIntParameter("const.debuggable", 0) == 1) &&
        DelayedSingleton<WorkSchedulerService>::GetInstance()->IsExemptionBundle(bundleName_)) {
        return HIGH_PRIORITY;
    }
    return DEFAULT_PRIORITY;
}

void WorkStatus::Dump(string& result)
{
    result.append("{\n");
    result.append(string("\"workId\":") + workId_ + ",\n");
    result.append(string("\"isSA\":") + (workInfo_->IsSA() ? "true" : "false") + ",\n");
    if (workInfo_->IsSA()) {
        result.append(string("\"SAId\":") + to_string(workInfo_->GetSaId()) + ",\n");
        result.append(string("\"resident\":") + (workInfo_->IsResidentSa() ? "true" : "false") + ",\n");
    } else {
        result.append(string("\"bundleName\":") + bundleName_ + ",\n");
    }
    result.append(string("\"status\":") + to_string(GetStatus()) + ",\n");
    result.append(string("\"paused\":") + (IsPaused() ? "true" : "false") + ",\n");
    result.append(string("\"priority\":") + to_string(priority_) + ",\n");
    result.append(string("\"conditionMap\":{\n"));
    DumpCondition(result);
    result.append("},\n\"workInfo\":\n");
    workInfo_->Dump(result);
    result.append("}\n");
    result.append("\n");
}

void WorkStatus::DumpCondition(string& result)
{
    std::lock_guard<ffrt::mutex> lock(conditionMapMutex_);
    if (conditionMap_.count(WorkCondition::Type::NETWORK) > 0) {
        result.append(string("\"networkType\":") +
            to_string(conditionMap_.at(WorkCondition::Type::NETWORK)->enumVal) + ",\n");
    }
    if (conditionMap_.count(WorkCondition::Type::CHARGER) > 0) {
        result.append(string("\"isCharging\":") +
            (conditionMap_.at(WorkCondition::Type::CHARGER)->boolVal ? "true" : "false") + ",\n");
        result.append(string("\"chargerType\":") +
            to_string(conditionMap_.at(WorkCondition::Type::CHARGER)->enumVal) + ",\n");
    }
    if (conditionMap_.count(WorkCondition::Type::BATTERY_LEVEL) > 0) {
        result.append(string("\"batteryLevel\":") +
            to_string(conditionMap_.at(WorkCondition::Type::BATTERY_LEVEL)->intVal) + ",\n");
    }
    if (conditionMap_.count(WorkCondition::Type::BATTERY_STATUS) > 0) {
        result.append(string("\"batteryStatus\":") +
            to_string(conditionMap_.at(WorkCondition::Type::BATTERY_STATUS)->enumVal) + ",\n");
    }
    if (conditionMap_.count(WorkCondition::Type::STORAGE) > 0) {
        result.append(string("\"storageLevel\":") +
            to_string(conditionMap_.at(WorkCondition::Type::STORAGE)->enumVal) + ",\n");
    }
    if (conditionMap_.count(WorkCondition::Type::TIMER) > 0) {
        result.append(string("\"baseTime\":") + to_string(baseTime_.load()) + ",\n");
        if (conditionMap_.at(WorkCondition::Type::TIMER)->boolVal) {
            result.append(string("\"isRepeat\": true,\n"));
        } else {
            result.append(string("\"cycleLeft\":") +
                to_string(conditionMap_.at(WorkCondition::Type::TIMER)->intVal) + ",\n");
        }
    }
    if (conditionMap_.count(WorkCondition::Type::DEEP_IDLE) > 0) {
        result.append(string("\"isDeepIdle\":") +
            to_string(conditionMap_.at(WorkCondition::Type::DEEP_IDLE)->boolVal) + ",\n");
    }
}

void WorkStatus::ToString(WorkCondition::Type type)
{
    auto dataManager = DelayedSingleton<DataManager>::GetInstance();
    if (dataManager->GetDeviceSleep()) {
        if (dataManager->IsInDeviceStandyWhitelist(bundleName_)) {
            conditionStatus_ += DELIMITER + COND_TYPE_STRING_MAP[WorkCondition::Type::STANDBY] + "&" + OK;
        } else {
            conditionStatus_ += DELIMITER + COND_TYPE_STRING_MAP[WorkCondition::Type::STANDBY] + "&" + NOT_OK;
        }
    }
    if (type != WorkCondition::Type::GROUP && conditionStatus_.empty()) {
        WS_HILOGE("%{public}s, condition is empty", COND_TYPE_STRING_MAP[type].c_str());
        return;
    }
    if (workInfo_->IsSA()) {
        WS_HILOGI("%{public}s,%{public}s%{public}s", COND_TYPE_STRING_MAP[type].c_str(),
            workId_.c_str(), conditionStatus_.c_str());
    } else {
        WS_HILOGI("%{public}s,%{public}s_%{public}s%{public}s", COND_TYPE_STRING_MAP[type].c_str(),
            bundleName_.c_str(), workId_.c_str(), conditionStatus_.c_str());
    }
}

bool WorkStatus::HasTimeout()
{
    std::unique_lock<ffrt::shared_mutex> lock(statusMutex_);
    if (currentStatus_ != RUNNING || paused_) {
        return false;
    }

    if (workWatchDogTime_ > LONG_WATCHDOG_TIME) {
        WS_HILOGE("invalid watchdogtime, bundleName:%{public}s, workId:%{public}s, watchdogtime:%{public}" PRIu64
            " workStartTime:%{public}" PRIu64, bundleName_.c_str(), workId_.c_str(), workWatchDogTime_, workStartTime_);
        workWatchDogTime_ = 0;
        timeout_.store(true);
        return true;
    }

    uint64_t runningTime = WorkSchedUtils::GetCurrentTimeMs() - workStartTime_;
    if (runningTime > (workWatchDogTime_ + WATCHDOG_TIMEOUT_THRESHOLD_MS)) {
        WS_HILOGE("invalid running time, bundleName:%{public}s, workId:%{public}s, watchdogtime:%{public}" PRIu64
            " workStartTime:%{public}" PRIu64 " runningTime:%{public}" PRIu64, bundleName_.c_str(), workId_.c_str(),
            workWatchDogTime_, workStartTime_, runningTime);
        workWatchDogTime_ = 0;
        timeout_.store(true);
        return true;
    }
    return false;
}

void WorkStatus::SetTimeout(bool timeout)
{
    timeout_.store(timeout);
}

bool WorkStatus::IsTimeout()
{
    return timeout_.load();
}

bool WorkStatus::IsSpecial()
{
    if (!workInfo_ || !workInfo_->GetExtras()) {
        return false;
    }
    std::shared_ptr<AAFwk::WantParams> extras = workInfo_->GetExtras();
    auto extrasMap = extras->GetParams();
    int typeId = INVALID_VALUE;
    for (const auto& pair : extrasMap) {
        typeId = AAFwk::WantParams::GetDataType(pair.second);
        if (typeId == INVALID_VALUE) {
            WS_HILOGE("parameters type not supported.");
            continue;
        }
        if (pair.first == EXECUTE_IMMEDIATE) {
            return AAFwk::WantParams::GetStringByType(pair.second, typeId) == "false";
        }
    }
    return false;
}

bool WorkStatus::CheckEarliestStartTime()
{
    if (workInfo_ == nullptr) {
        return false;
    }
    int32_t earliestStartTime = workInfo_->GetEarliestStartTime();
    if (earliestStartTime <= 0) {
        return false;
    }
    int64_t createTime = static_cast<int64_t>(workInfo_->GetCreateTime());
    int64_t now = static_cast<int64_t>(WorkSchedUtils::GetCurrentTimeMs());
    if (now - createTime >= static_cast<int64_t>(earliestStartTime)) {
        return false;
    } else {
        return true;
    }
}

bool WorkStatus::IsNeedDiscreteScheduled()
{
    // system app and conditaion is net
    if (workInfo_ == nullptr) {
        return false;
    }
    if (!workInfo_->IsCallBySystemApp()) {
        return false;
    }
    auto workConditionMap = workInfo_->GetConditionMap();
    auto type = WorkCondition::Type::NETWORK;
    std::lock_guard<ffrt::mutex> lock(conditionMapMutex_);
    if (conditionMap_.count(type) <= 0 || workConditionMap->count(type) <= 0) {
        return false;
    }
    if (!IsBatteryAndNetworkReady(type)) {
        return false;
    }
    return true;
}

void WorkStatus::SetDebugTask(bool debugTask)
{
    debugTask_.store(debugTask);
}

bool WorkStatus::IsDebugTask()
{
    return debugTask_.load();
}

int64_t WorkStatus::HandleMinInterval(int64_t interval, int32_t group)
{
    int64_t result = DelayedSingleton<WorkSchedulerService>::GetInstance()->GetExecFrequency(uid_);
    if (result < 0) {
        return interval;
    }

    WS_HILOGI("HandleMinInterval interval: %{public}" PRId64
        " group: %{public}d, uid: %{public}d, set interval: %{public}" PRId64,
        interval, group, uid_, result);
    if (interval < 0) {
        return result;
    }
    int64_t minInterval = interval;
    minInterval = minInterval < result ? minInterval : result;
    return minInterval;
}

bool WorkStatus::IsSameDay(uint64_t currentTimeMs, uint64_t lastTimeMs)
{
    time_t currentSec = static_cast<time_t>(currentTimeMs / 1000);
    time_t lastSec = static_cast<time_t>(lastTimeMs / 1000);
    struct tm currentTm = {0};
    struct tm lastTm = {0};
    localtime_r(&currentSec, &currentTm);
    localtime_r(&lastSec, &lastTm);
    return currentTm.tm_year == lastTm.tm_year && currentTm.tm_yday == lastTm.tm_yday;
}

int32_t WorkStatus::GetDumpAppGroup(int32_t uid)
{
    std::lock_guard<ffrt::mutex> lock(mutex_);
    if (dumpAppGroupMap_.count(uid) > 0) {
        return dumpAppGroupMap_.at(uid);
    } else {
        return INVALID_VALUE;
    }
}

void WorkStatus::ClearDumpAppGroup(int32_t uid)
{
    std::lock_guard<ffrt::mutex> lock(mutex_);
    dumpAppGroupMap_.erase(uid);
}

void WorkStatus::AddDumpAppGroup(int32_t uid, int32_t group)
{
    std::lock_guard<ffrt::mutex> lock(mutex_);
    if (dumpAppGroupMap_.count(uid) > 0) {
        dumpAppGroupMap_[uid] = group;
    } else {
        dumpAppGroupMap_.emplace(uid, group);
    }
}

uint64_t WorkStatus::GetWorkStartTime() const
{
    std::shared_lock<ffrt::shared_mutex> lock(statusMutex_);
    return workStartTime_;
}

uint64_t WorkStatus::GetWorkWatchDogTime() const
{
    std::shared_lock<ffrt::shared_mutex> lock(statusMutex_);
    return workWatchDogTime_;
}

uint64_t WorkStatus::GetDuration() const
{
    std::shared_lock<ffrt::shared_mutex> lock(statusMutex_);
    return duration_;
}

void WorkStatus::SetWorkStartTime(uint64_t time)
{
    std::unique_lock<ffrt::shared_mutex> lock(statusMutex_);
    workStartTime_ = time;
}

void WorkStatus::SetWorkWatchDogTime(uint64_t time)
{
    std::unique_lock<ffrt::shared_mutex> lock(statusMutex_);
    workWatchDogTime_ = time;
}

void WorkStatus::SetDuration(uint64_t duration)
{
    std::unique_lock<ffrt::shared_mutex> lock(statusMutex_);
    duration_ = duration;
}

void WorkStatus::AddDuration(uint64_t delta)
{
    std::unique_lock<ffrt::shared_mutex> lock(statusMutex_);
    duration_ += delta;
}

void WorkStatus::SetPaused(bool paused)
{
    std::unique_lock<ffrt::shared_mutex> lock(statusMutex_);
    paused_ = paused;
}

void WorkStatus::ResetRunningFields()
{
    std::unique_lock<ffrt::shared_mutex> lock(statusMutex_);
    workStartTime_ = 0;
    workWatchDogTime_ = 0;
    duration_ = 0;
}

void WorkStatus::InitRunningFields(uint64_t startTime, uint64_t watchdogTime)
{
    std::unique_lock<ffrt::shared_mutex> lock(statusMutex_);
    workStartTime_ = startTime;
    workWatchDogTime_ = watchdogTime;
}

uint64_t WorkStatus::PauseRunning(uint64_t currentTime)
{
    std::unique_lock<ffrt::shared_mutex> lock(statusMutex_);
    uint64_t oldWatchdogTime = workWatchDogTime_;
    uint64_t runningTime = currentTime - workStartTime_;
    uint64_t newWatchdogTime = oldWatchdogTime - runningTime;
    if (newWatchdogTime > LONG_WATCHDOG_TIME) {
        WS_HILOGE("bundleName:%{public}s, workId:%{public}s, invalid watchdogtime: %{public}" PRIu64
            ",oldWatchdogTime:%{public}" PRIu64 ", runningTime:%{public}" PRIu64,
            bundleName_.c_str(), workId_.c_str(), newWatchdogTime, oldWatchdogTime, runningTime);
        newWatchdogTime = 0;
    }
    duration_ += runningTime;
    WS_HILOGI("PauseRunning, bundleName:%{public}s, workId:%{public}s,"
        " oldWatchdogTime:%{public}" PRIu64 ", newWatchdogTime:%{public}" PRIu64 ", duration:%{public}" PRIu64,
        bundleName_.c_str(), workId_.c_str(), oldWatchdogTime, newWatchdogTime, duration_);
    paused_ = true;
    workWatchDogTime_ = newWatchdogTime;
    return newWatchdogTime;
}

void WorkStatus::ResumeRunning(uint64_t currentTime)
{
    std::unique_lock<ffrt::shared_mutex> lock(statusMutex_);
    paused_ = false;
    workStartTime_ = currentTime;
}

void WorkStatus::StartHighPerfTimer()
{
    if (!workInfo_->IsPerformanceSensitive()) {
        return;
    }
    ReportDelayTaskPerf(uid_, DELAY_TASK_PERF_START);
    WS_HILOGI("Start high perf timer, workId:%{public}s", workId_.c_str());
    std::lock_guard<ffrt::mutex> lock(mutex_);
    if (highPerfState_.startTime != 0) {
        return;
    }
    highPerfState_.startTime = WorkSchedUtils::GetCurrentTimeMs();
}

void WorkStatus::StopHighPerfTimer(const std::vector<std::shared_ptr<WorkStatus>> &runningWorks)
{
    if (!workInfo_->IsPerformanceSensitive()) {
        return;
    }
    bool isHighPerfWorkExist = false;
    for (const auto &work : runningWorks) {
        if (work && work->workId_ != workId_ && work->workInfo_->IsPerformanceSensitive() && !work->IsPaused()) {
            isHighPerfWorkExist = true;
            break;
        }
    }
    uint64_t currentTime = WorkSchedUtils::GetCurrentTimeMs();
    if (currentTime < GetWorkStartTime() || GetWorkStartTime() == 0) {
        WS_HILOGE("invalid currentDuration, workId:%{public}s, currentTime:%{public}" PRIu64
            ", startTime:%{public}" PRIu64, workId_.c_str(), currentTime, GetWorkStartTime());
        return;
    }
    uint64_t currentDuration = currentTime - GetWorkStartTime();
    bool isSameDay = IsSameDay(currentTime, GetLastHighPerfEndTime());
    std::lock_guard<ffrt::mutex> lock(mutex_);
    // 上次在大核运行的延迟任务结束时间与本次结束时间是同一天，大核上运行的延迟任务时间累计
    if (isSameDay) {
        highPerfState_.duration += currentDuration;
    } else {
        highPerfState_.duration = currentDuration;
    }
    highPerfState_.startTime = isHighPerfWorkExist ? currentTime : 0;
    highPerfState_.lastEndTime = currentTime;
    ReportDelayTaskPerf(uid_, DELAY_TASK_PERF_END);
    WS_HILOGI("Stop high perf timer, workId:%{public}s", workId_.c_str());
}

uint64_t WorkStatus::GetHighPerfDuration()
{
    std::lock_guard<ffrt::mutex> lock(mutex_);
    return highPerfState_.duration;
}

void WorkStatus::SetHighPerfDuration(uint64_t duration)
{
    std::lock_guard<ffrt::mutex> lock(mutex_);
    highPerfState_.duration = duration;
}

uint64_t WorkStatus::GetLastHighPerfEndTime()
{
    std::lock_guard<ffrt::mutex> lock(mutex_);
    return highPerfState_.lastEndTime;
}

void WorkStatus::ReportDelayTaskPerf(int32_t uid, int32_t type)
{
    nlohmann::json payload;
    payload["uid"] = std::to_string(uid);
    ReportDataInProcess(ResourceSchedule::ResType::RES_TYPE_DELAY_TASK_PERF, type, payload);
}

bool WorkStatus::MarkRunningIfConditionReady()
{
    std::unique_lock<ffrt::shared_mutex> lock(statusMutex_);
    if (currentStatus_ != Status::CONDITION_READY) {
        return false;
    }
    currentStatus_ = Status::RUNNING;
    return true;
}
} // namespace WorkScheduler
} // namespace OHOS