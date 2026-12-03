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

#include "workschedulerobtainworksbyuid_fuzzer.h"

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
    const size_t INT32_SIZE = sizeof(int32_t);
    const size_t SIZE_TWO_INT32 = INT32_SIZE * 2;
    const size_t PARCEL_START_POSITION = 0;

    bool WorkSchedulerService::GetUidByBundleName(const std::string &bundleName, int32_t &uid)
    {
        return true;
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
        uint32_t code = static_cast<int32_t>(
            IWorkSchedServiceIpcCode::COMMAND_OBTAIN_WORKS_BY_UID_AND_WORK_ID_FOR_INNER);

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

        int32_t uid = DEFAULT_UID;
        int32_t workId = DEFAULT_WORK_ID;
        if (size >= INT32_SIZE) {
            uid = *(reinterpret_cast<const int32_t*>(data));
        }
        if (size >= SIZE_TWO_INT32) {
            workId = *(reinterpret_cast<const int32_t*>(data + INT32_SIZE));
        }

        if (!dataMessageParcel.WriteInt32(uid)) {
            return false;
        }
        if (!dataMessageParcel.WriteInt32(workId)) {
            return false;
        }

        workSchedulerService_->OnRemoteRequest(code, dataMessageParcel, reply, option);

        std::vector<WorkInfo> workInfos;
        workSchedulerService_->ObtainWorksByUidAndWorkIdForInner(uid, workInfos, workId);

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
