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

#include "workinfoparcel_fuzzer.h"

#include <cstdint>
#include <parcel.h>
#include "work_info.h"
#include "work_condition.h"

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
    const size_t UINT32_SIZE = sizeof(uint32_t);
    const size_t SIZE_TWO_INT32 = INT32_SIZE * 2;
    const size_t SIZE_THREE_INT32 = INT32_SIZE * 3;
    const size_t SIZE_FOUR_INT32 = INT32_SIZE * 4;
    const size_t SIZE_FIVE_INT32 = INT32_SIZE * 5;
    const size_t SIZE_SIX_INT32 = INT32_SIZE * 6;
    const size_t SIZE_SEVEN_INT32 = INT32_SIZE * 7;
    const size_t OFFSET_UINT32_PLUS_INT32 = UINT32_SIZE + INT32_SIZE;
    const size_t OFFSET_UINT32_PLUS_TWO_INT32 = UINT32_SIZE + SIZE_TWO_INT32;
    const size_t PARCEL_START_POSITION = 0;

    void TestMarshallingUnmarshalling(const uint8_t* data, size_t size)
    {
        if (size < INT32_SIZE) {
            return;
        }

        WorkInfo workInfo;
        int32_t workId = *(reinterpret_cast<const int32_t*>(data));
        workInfo.SetWorkId(workId);
        workInfo.SetElement("bundleName", "MainWorkSchedulerAbility");
        workInfo.RefreshUid(DEFAULT_UID);
        workInfo.RequestPersisted(true);
        workInfo.RequestDeepIdle(true);
        workInfo.RequestBatteryLevel(DEFAULT_BATTERY_LEVEL);
        workInfo.RequestRepeatCycle(DEFAULT_TIME_INTERVAL);

        if (size >= SIZE_TWO_INT32) {
            int32_t netType = *(reinterpret_cast<const int32_t*>(data + INT32_SIZE));
            int32_t netVal = netType % static_cast<int32_t>(WorkCondition::Network::NETWORK_UNKNOWN);
            workInfo.RequestNetworkType(static_cast<WorkCondition::Network>(netVal));
        }

        if (size >= SIZE_THREE_INT32) {
            int32_t battStatus = *(reinterpret_cast<const int32_t*>(data + SIZE_TWO_INT32));
            int32_t battVal = battStatus % static_cast<int32_t>(WorkCondition::BatteryStatus::BATTERY_UNKNOWN);
            workInfo.RequestBatteryStatus(static_cast<WorkCondition::BatteryStatus>(battVal));
        }

        if (size >= SIZE_FOUR_INT32) {
            int32_t chargerType = *(reinterpret_cast<const int32_t*>(data + SIZE_THREE_INT32));
            int32_t chargerVal = chargerType % static_cast<int32_t>(WorkCondition::Charger::CHARGING_UNKNOWN);
            workInfo.RequestChargerType(true, static_cast<WorkCondition::Charger>(chargerVal));
        }

        if (size >= SIZE_FIVE_INT32) {
            int32_t storageLevel = *(reinterpret_cast<const int32_t*>(data + SIZE_FOUR_INT32));
            int32_t storageVal = storageLevel % static_cast<int32_t>(WorkCondition::Storage::STORAGE_UNKNOWN);
            workInfo.RequestStorageLevel(static_cast<WorkCondition::Storage>(storageVal));
        }

        Parcel parcel;
        workInfo.Marshalling(parcel);

        WorkInfo* unmarshalledInfo = WorkInfo::Unmarshalling(parcel);
        if (unmarshalledInfo != nullptr) {
            delete unmarshalledInfo;
        }
    }

    void TestUnmarshallingFromRawData(const uint8_t* data, size_t size)
    {
        Parcel parcel;
        parcel.WriteBuffer(data, size);
        parcel.RewindRead(PARCEL_START_POSITION);

        WorkInfo* workInfo = WorkInfo::Unmarshalling(parcel);
        if (workInfo != nullptr) {
            delete workInfo;
        }
    }

    void TestWorkInfoCopyConstructor(const uint8_t* data, size_t size)
    {
        if (size < INT32_SIZE) {
            return;
        }

        WorkInfo workInfo1;
        int32_t workId = *(reinterpret_cast<const int32_t*>(data));
        workInfo1.SetWorkId(workId);
        workInfo1.SetElement("bundleName", "MainWorkSchedulerAbility");
        workInfo1.RefreshUid(DEFAULT_UID);
        workInfo1.RequestPersisted(true);
        workInfo1.RequestBatteryLevel(DEFAULT_BATTERY_LEVEL);
        workInfo1.RequestRepeatCycle(DEFAULT_TIME_INTERVAL);

        WorkInfo workInfo2(workInfo1);
    }

    void TestWorkInfoSetters(const uint8_t* data, size_t size)
    {
        if (size < SIZE_TWO_INT32) {
            return;
        }

        WorkInfo workInfo;
        int32_t workId = *(reinterpret_cast<const int32_t*>(data));
        int32_t uid = *(reinterpret_cast<const int32_t*>(data + INT32_SIZE));

        workInfo.SetWorkId(workId);
        workInfo.RefreshUid(uid);
        workInfo.SetCallBySystemApp(true);
        workInfo.SetPreinstalled(true);
        workInfo.SetIsInnerApply(true);

        if (size >= SIZE_THREE_INT32) {
            int32_t saId = *(reinterpret_cast<const int32_t*>(data + SIZE_TWO_INT32));
            workInfo.RefreshSaId(saId);
        }

        if (size >= SIZE_FOUR_INT32) {
            int32_t appIndex = *(reinterpret_cast<const int32_t*>(data + SIZE_THREE_INT32));
            workInfo.RefreshAppIndex(appIndex);
        }

        if (size >= SIZE_FIVE_INT32) {
            int32_t earliestTime = *(reinterpret_cast<const int32_t*>(data + SIZE_FOUR_INT32));
            workInfo.SetEarliestStartTime(earliestTime);
        }

        if (size >= SIZE_SIX_INT32) {
            int32_t deepIdleTime = *(reinterpret_cast<const int32_t*>(data + SIZE_FIVE_INT32));
            workInfo.SetDeepIdleTime(deepIdleTime);
        }

        if (size >= SIZE_SEVEN_INT32) {
            int32_t triggerType = *(reinterpret_cast<const int32_t*>(data + SIZE_SIX_INT32));
            workInfo.SetTriggerType(triggerType);
        }
    }

    void TestWorkInfoTimerConditions(const uint8_t* data, size_t size)
    {
        if (size < UINT32_SIZE + INT32_SIZE) {
            return;
        }

        WorkInfo workInfo;
        workInfo.SetWorkId(DEFAULT_WORK_ID);
        workInfo.SetElement("bundleName", "MainWorkSchedulerAbility");
        workInfo.RefreshUid(DEFAULT_UID);

        uint32_t timeInterval = *(reinterpret_cast<const uint32_t*>(data));
        int32_t cycle = *(reinterpret_cast<const int32_t*>(data + UINT32_SIZE));

        workInfo.RequestRepeatCycle(timeInterval, cycle);
        workInfo.RequestRepeatCycle(timeInterval);

        if (size >= OFFSET_UINT32_PLUS_TWO_INT32) {
            time_t baseTime = static_cast<time_t>(
                *(reinterpret_cast<const int32_t*>(data + OFFSET_UINT32_PLUS_INT32)));
            workInfo.RequestBaseTime(baseTime);
            workInfo.RequestBaseTimeAndCycle(baseTime, cycle);
        }

        workInfo.GetTimeInterval();
        workInfo.GetCycleCount();
        workInfo.GetBaseTime();
        workInfo.IsRepeat();
    }

    bool DoSomethingInterestingWithMyAPI(const uint8_t* data, size_t size)
    {
        if (size == 0) {
            return false;
        }

        TestMarshallingUnmarshalling(data, size);
        TestUnmarshallingFromRawData(data, size);
        TestWorkInfoCopyConstructor(data, size);
        TestWorkInfoSetters(data, size);
        TestWorkInfoTimerConditions(data, size);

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
