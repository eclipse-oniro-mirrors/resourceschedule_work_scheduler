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
#ifndef FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_BASE_WORK_INFO_H
#define FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_BASE_WORK_INFO_H

#include <cstdint>
#include <ctime>
#include <map>
#include <memory>
#include <string>
#include <parcel.h>
#include "work_condition.h"
#include "nlohmann/json.hpp"

namespace OHOS {
namespace WorkScheduler {
struct Condition;
class BaseWorkInfo : public Parcelable {
public:
    BaseWorkInfo();
    virtual ~BaseWorkInfo();

    void SetWorkId(int32_t workId);
    int32_t GetWorkId() const;
    void RefreshUid(int32_t uid);
    int32_t GetUid() const;
    void RefreshSaId(int32_t saId);
    int32_t GetSaId() const;
    bool IsResidentSa() const;
    bool IsSA() const;
    void SetEarliestStartTime(int32_t earliestStartTime);
    int32_t GetEarliestStartTime() const;
    uint64_t GetCreateTime() const;
    void SetDeepIdleTime(int32_t deepIdleTime);
    int32_t GetDeepIdleTime() const;

    void RequestNetworkType(WorkCondition::Network condition);
    void RequestChargerType(bool isCharging, WorkCondition::Charger condition);
    void RequestBatteryLevel(int32_t battLevel);
    void RequestBatteryStatus(WorkCondition::BatteryStatus condition);
    void RequestStorageLevel(WorkCondition::Storage condition);
    void RequestRepeatCycle(uint32_t timeInterval, int32_t cycle);
    void RequestRepeatCycle(uint32_t timeInterval);
    void RequestBaseTimeAndCycle(time_t baseTime, int32_t cycle);
    void RequestBaseTime(time_t baseTime);
    void RequestDeepIdle(bool deepIdle);
    void ClearDeepIdleExtraConditions();

    WorkCondition::Network GetNetworkType() const;
    WorkCondition::Charger GetChargerType() const;
    int32_t GetBatteryLevel() const;
    WorkCondition::BatteryStatus GetBatteryStatus() const;
    WorkCondition::Storage GetStorageLevel() const;
    bool IsRepeat() const;
    uint32_t GetTimeInterval() const;
    int32_t GetCycleCount() const;
    time_t GetBaseTime() const;
    WorkCondition::DeepIdle GetDeepIdle() const;
    const std::map<WorkCondition::Type, std::shared_ptr<Condition>>& GetConditionMapRef() const;

    void ConvertToJsonBase(nlohmann::json &root);
    bool ParseFromJsonBase(const nlohmann::json &value);

protected:
    bool MarshallingBase(Parcel &parcel) const;
    bool UnmarshallingBase(Parcel &parcel);

private:
    bool MarshallCondition(Parcel &parcel, WorkCondition::Type type, const std::shared_ptr<Condition> condition) const;
    bool UnmarshallCondition(Parcel &parcel, int32_t &key, std::shared_ptr<Condition> &condition);
    void ConditionToJson(nlohmann::json &conditions, WorkCondition::Type type,
        const std::shared_ptr<Condition> &condition) const;
    void JsonToCondition(const nlohmann::json &conditions);
    void ConditionMapToJson(nlohmann::json &root);
    void ParseConditionMapFromJson(const nlohmann::json &value);
    void ParseTimerFromJson(const nlohmann::json &conditions);
    void ParseTimeFromJson(const nlohmann::json &value);

protected:
    bool residentSa_ = false;
    int32_t workId_ = -1;
    int32_t uid_ = -1;
    int32_t saId_ = -1;
    int32_t earliestStartTime_ = 0;
    int32_t deepIdleTime_ = 0;
    uint64_t createTime_ = 0;
    std::map<WorkCondition::Type, std::shared_ptr<Condition>> conditionMap_ {};
};
} // namespace WorkScheduler
} // namespace OHOS
#endif // FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_BASE_WORK_INFO_H