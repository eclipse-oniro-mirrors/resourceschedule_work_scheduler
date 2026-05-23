/*
 * Copyright (c) 2024 Huawei Device Co., Ltd.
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

#include "workinfojsonparse_fuzzer.h"

#include <cstdint>
#include <string>
#include "work_info.h"
#include "work_condition.h"
#include "nlohmann/json.hpp"

namespace {
    const int32_t FUZZ_SUCCESS = 0;
} // namespace

namespace OHOS {
namespace WorkScheduler {
    const int32_t DEFAULT_UID = 20008;
    const int32_t DEFAULT_WORK_ID = 10000;
    const uint32_t TIME_INTERVAL_MINUTES = 20;
    const uint32_t SECONDS_PER_MINUTE = 60;
    const uint32_t MS_PER_SECOND = 1000;
    const uint32_t DEFAULT_TIME_INTERVAL = TIME_INTERVAL_MINUTES * SECONDS_PER_MINUTE * MS_PER_SECOND;
    const int32_t DEFAULT_BATTERY_LEVEL = 20;
    const size_t INT32_SIZE = sizeof(int32_t);
    const size_t SIZE_TWO_INT32 = INT32_SIZE * 2;
    const size_t SIZE_THREE_INT32 = INT32_SIZE * 3;

    void TestParseFromJson(const std::string& jsonStr)
    {
        WorkInfo workInfo;
        try {
            nlohmann::json jsonValue = nlohmann::json::parse(jsonStr, nullptr, false);
            if (!jsonValue.is_discarded()) {
                workInfo.ParseFromJson(jsonValue);
            }
        } catch (...) {
            // Ignore exceptions: fuzzing tests intentionally provide malformed input
        }
    }

    void TestParseElementFromJson(const std::string& jsonStr)
    {
        WorkInfo workInfo;
        try {
            nlohmann::json jsonValue = nlohmann::json::parse(jsonStr, nullptr, false);
            if (!jsonValue.is_discarded()) {
                workInfo.ParseElementFromJson(jsonValue);
            }
        } catch (...) {
            // Ignore exceptions: fuzzing tests intentionally provide malformed input
        }
    }

    void TestParseToJsonStr()
    {
        WorkInfo workInfo;
        workInfo.SetWorkId(DEFAULT_WORK_ID);
        workInfo.SetElement("bundleName", "MainWorkSchedulerAbility");
        workInfo.RefreshUid(DEFAULT_UID);
        workInfo.RequestPersisted(true);
        workInfo.RequestDeepIdle(true);
        workInfo.RequestBatteryLevel(DEFAULT_BATTERY_LEVEL);
        workInfo.RequestRepeatCycle(DEFAULT_TIME_INTERVAL);
        workInfo.RequestNetworkType(WorkCondition::Network::NETWORK_TYPE_WIFI);
        workInfo.RequestBatteryStatus(WorkCondition::BatteryStatus::BATTERY_STATUS_LOW);
        workInfo.RequestChargerType(true, WorkCondition::Charger::CHARGING_PLUGGED_AC);
        workInfo.RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_LOW);

        std::string jsonStr = workInfo.ParseToJsonStr();
    }

    void TestWorkInfoDump()
    {
        WorkInfo workInfo;
        workInfo.SetWorkId(DEFAULT_WORK_ID);
        workInfo.SetElement("bundleName", "MainWorkSchedulerAbility");
        workInfo.RefreshUid(DEFAULT_UID);
        workInfo.RequestPersisted(true);
        workInfo.RequestBatteryLevel(DEFAULT_BATTERY_LEVEL);
        workInfo.RequestRepeatCycle(DEFAULT_TIME_INTERVAL);

        std::string result;
        workInfo.Dump(result);
        workInfo.GetBriefInfo();
    }

    void TestWorkInfoGetters(const uint8_t* data, size_t size)
    {
        WorkInfo workInfo;
        if (size < INT32_SIZE) {
            return;
        }

        int32_t workId = *(reinterpret_cast<const int32_t*>(data));
        workInfo.SetWorkId(workId);
        workInfo.SetElement("bundleName", "MainWorkSchedulerAbility");
        workInfo.RefreshUid(DEFAULT_UID);

        if (size >= SIZE_TWO_INT32) {
            int32_t netType = *(reinterpret_cast<const int32_t*>(data + INT32_SIZE));
            int32_t netVal = netType % static_cast<int32_t>(WorkCondition::Network::NETWORK_UNKNOWN);
            workInfo.RequestNetworkType(static_cast<WorkCondition::Network>(netVal));
        }

        if (size >= SIZE_THREE_INT32) {
            int32_t battLevel = *(reinterpret_cast<const int32_t*>(data + SIZE_TWO_INT32));
            workInfo.RequestBatteryLevel(battLevel);
        }

        workInfo.GetWorkId();
        workInfo.GetBundleName();
        workInfo.GetAbilityName();
        workInfo.GetUid();
        workInfo.GetNetworkType();
        workInfo.GetChargerType();
        workInfo.GetBatteryLevel();
        workInfo.GetBatteryStatus();
        workInfo.GetStorageLevel();
        workInfo.IsRepeat();
        workInfo.GetTimeInterval();
        workInfo.GetCycleCount();
        workInfo.IsPersisted();
        workInfo.GetDeepIdle();
        workInfo.GetConditionMap();
        workInfo.IsCallBySystemApp();
        workInfo.IsPreinstalled();
        workInfo.GetUriKey();
        workInfo.GetAppIndex();
        workInfo.GetSaId();
        workInfo.IsResidentSa();
        workInfo.IsSA();
        workInfo.GetIsInnerApply();
        workInfo.GetEarliestStartTime();
        workInfo.GetCreateTime();
        workInfo.GetDeepIdleTime();
        workInfo.GetTriggerType();
    }

    bool DoSomethingInterestingWithMyAPI(const uint8_t* data, size_t size)
    {
        if (size == 0) {
            return false;
        }

        std::string jsonStr(reinterpret_cast<const char*>(data), size);

        TestParseFromJson(jsonStr);
        TestParseElementFromJson(jsonStr);
        TestParseToJsonStr();
        TestWorkInfoDump();
        TestWorkInfoGetters(data, size);

        return true;
    }
} // WorkScheduler
} // OHOS

/* Fuzzer entry point */
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    /* Run your code on data */
    OHOS::WorkScheduler::DoSomethingInterestingWithMyAPI(data, size);
    return FUZZ_SUCCESS;
}
