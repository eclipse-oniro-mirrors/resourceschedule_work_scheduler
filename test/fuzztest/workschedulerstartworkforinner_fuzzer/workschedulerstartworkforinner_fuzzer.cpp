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

#include "workschedulerstartworkforinner_fuzzer.h"

#include <cstdint>
#include "iwork_sched_service.h"
#include "work_scheduler_service.h"
#include "work_sched_common.h"
#include "work_condition.h"

void OHOS::RefBase::DecStrongRef(void const* obj) {}

namespace {
    const int32_t FUZZ_SUCCESS = 0;
} // namespace

namespace OHOS {
namespace WorkScheduler {
    const std::u16string WORK_SCHEDULER_STUB_TOKEN = u"ohos.workscheduler.iworkschedservice";
    static std::shared_ptr<WorkSchedulerService> workSchedulerService_;
    const int32_t DEFAULT_UID = 20008;
    const int32_t DEFAULT_WORK_ID = 10000;
    const uint32_t TIME_INTERVAL_MINUTES = 20;
    const uint32_t SECONDS_PER_MINUTE = 60;
    const uint32_t MS_PER_SECOND = 1000;
    const uint32_t DEFAULT_TIME_INTERVAL = TIME_INTERVAL_MINUTES * SECONDS_PER_MINUTE * MS_PER_SECOND;
    const int32_t DEFAULT_BATTERY_LEVEL = 20;
    const size_t INT32_SIZE = sizeof(int32_t);
    const size_t OFFSET_NETWORK_TYPE = INT32_SIZE;
    const size_t OFFSET_BATTERY_STATUS = INT32_SIZE * 2;
    const size_t OFFSET_CHARGER_TYPE = INT32_SIZE * 3;
    const size_t OFFSET_STORAGE_LEVEL = INT32_SIZE * 4;
    const size_t SIZE_TWO_INT32 = INT32_SIZE * 2;
    const size_t SIZE_THREE_INT32 = INT32_SIZE * 3;
    const size_t SIZE_FOUR_INT32 = INT32_SIZE * 4;
    const size_t SIZE_FIVE_INT32 = INT32_SIZE * 5;
    const size_t PARCEL_START_POSITION = 0;

    bool WorkSchedulerService::GetUidByBundleName(const std::string &bundleName, int32_t &uid)
    {
        return true;
    }

    WorkInfo CreateWorkInfoWithFuzzData(const uint8_t* data, size_t size)
    {
        WorkInfo workInfo = WorkInfo();
        if (size < INT32_SIZE) {
            workInfo.SetWorkId(DEFAULT_WORK_ID);
            workInfo.SetElement("bundleName", "MainWorkSchedulerAbility");
            workInfo.RefreshUid(DEFAULT_UID);
            return workInfo;
        }

        int32_t workId = *(reinterpret_cast<const int32_t*>(data));
        workInfo.SetWorkId(workId);
        workInfo.SetElement("bundleName", "MainWorkSchedulerAbility");
        workInfo.RefreshUid(DEFAULT_UID);

        if (size >= SIZE_TWO_INT32) {
            int32_t networkType = *(reinterpret_cast<const int32_t*>(data + OFFSET_NETWORK_TYPE));
            int32_t netTypeVal = networkType % static_cast<int32_t>(WorkCondition::Network::NETWORK_UNKNOWN);
            workInfo.RequestNetworkType(static_cast<WorkCondition::Network>(netTypeVal));
        }

        if (size >= SIZE_THREE_INT32) {
            int32_t batteryStatus = *(reinterpret_cast<const int32_t*>(data + OFFSET_BATTERY_STATUS));
            int32_t battVal = batteryStatus % static_cast<int32_t>(WorkCondition::BatteryStatus::BATTERY_UNKNOWN);
            workInfo.RequestBatteryStatus(static_cast<WorkCondition::BatteryStatus>(battVal));
        }

        if (size >= SIZE_FOUR_INT32) {
            int32_t chargerType = *(reinterpret_cast<const int32_t*>(data + OFFSET_CHARGER_TYPE));
            int32_t chargerVal = chargerType % static_cast<int32_t>(WorkCondition::Charger::CHARGING_UNKNOWN);
            workInfo.RequestChargerType(true, static_cast<WorkCondition::Charger>(chargerVal));
        }

        if (size >= SIZE_FIVE_INT32) {
            int32_t storageLevel = *(reinterpret_cast<const int32_t*>(data + OFFSET_STORAGE_LEVEL));
            int32_t storageVal = storageLevel % static_cast<int32_t>(WorkCondition::Storage::STORAGE_UNKNOWN);
            workInfo.RequestStorageLevel(static_cast<WorkCondition::Storage>(storageVal));
        }

        workInfo.RequestPersisted(true);
        workInfo.RequestDeepIdle(true);
        workInfo.RequestBatteryLevel(DEFAULT_BATTERY_LEVEL);
        workInfo.RequestRepeatCycle(DEFAULT_TIME_INTERVAL);

        return workInfo;
    }

    bool DoSomethingInterestingWithMyAPI(const uint8_t* data, size_t size)
    {
        MessageParcel dataMessageParcel;
        dataMessageParcel.WriteInterfaceToken(WORK_SCHEDULER_STUB_TOKEN);
        dataMessageParcel.WriteBuffer(data, size);
        dataMessageParcel.RewindRead(PARCEL_START_POSITION);
        MessageParcel reply;
        MessageOption option;
        workSchedulerService_ = DelayedSingleton<WorkSchedulerService>::GetInstance();
        uint32_t code = static_cast<int32_t>(IWorkSchedServiceIpcCode::COMMAND_START_WORK_FOR_INNER);

        workSchedulerService_->OnStart();
        workSchedulerService_->InitWorkSchedPluginMgr();
        if (!workSchedulerService_->ready_) {
            workSchedulerService_->ready_ = true;
        }
        if (workSchedulerService_->workQueueManager_ == nullptr) {
            return false;
        }
        if (workSchedulerService_->checkBundle_) {
            workSchedulerService_->checkBundle_ = false;
        }

        WorkInfo workInfo = CreateWorkInfoWithFuzzData(data, size);
        workInfo.SetIsInnerApply(true);
        if (!dataMessageParcel.WriteParcelable(&workInfo)) {
            return false;
        }
        workSchedulerService_->OnRemoteRequest(code, dataMessageParcel, reply, option);

        workSchedulerService_->StartWorkForInner(workInfo);

        workSchedulerService_->StopAndClearWorks();
        workSchedulerService_->OnStop();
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
