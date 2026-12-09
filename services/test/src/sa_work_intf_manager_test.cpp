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

#include <gtest/gtest.h>

#include "work_scheduler_service.h"
#include "sa_work_intf_manager.h"
#include "sa_work_info.h"
#include "work_sched_errors.h"
#include "work_sched_hilog.h"

using namespace testing::ext;

namespace OHOS {
namespace WorkScheduler {
static int32_t g_startCallCount = 0;
static int32_t g_stopCallCount = 0;

static int32_t TestStartWorkForSA(const SaWorkInfo &workInfo)
{
    g_startCallCount++;
    return ERR_OK;
}

static int32_t TestStopWorkForSA(const SaWorkInfo &workInfo, bool needCancel, bool workDone)
{
    g_stopCallCount++;
    return ERR_OK;
}

class SaWorkIntfManagerTest : public testing::Test {
public:
    static void SetUpTestCase()
    {
        workSchedulerService_ = DelayedSingleton<WorkSchedulerService>::GetInstance();
    };
    static void TearDownTestCase() {};
    void SetUp()
    {
        SaWorkIntfManager::GetInstance().UnInit();
        g_startCallCount = 0;
        g_stopCallCount = 0;
    };
    void TearDown()
    {
        SaWorkIntfManager::GetInstance().UnInit();
        workSchedulerService_->ready_ = false;
    };
    static std::shared_ptr<WorkSchedulerService> workSchedulerService_;
};

std::shared_ptr<WorkSchedulerService> SaWorkIntfManagerTest::workSchedulerService_ = nullptr;

/**
 * @tc.name: StartWorkForSA_001
 * @tc.desc: StartWorkForSA returns E_SERVICE_NOT_READY when service is not ready.
 * @tc.type: FUNC
 */
HWTEST_F(SaWorkIntfManagerTest, StartWorkForSA_001, TestSize.Level1)
{
    workSchedulerService_->ready_ = false;
    SaWorkInfo workInfo;
    int32_t ret = workSchedulerService_->StartWorkForSA(workInfo);
    EXPECT_EQ(ret, E_SERVICE_NOT_READY);
}

/**
 * @tc.name: StartWorkForSA_002
 * @tc.desc: StartWorkForSA returns E_INNER_ERR when ext is not loaded.
 * @tc.type: FUNC
 */
HWTEST_F(SaWorkIntfManagerTest, StartWorkForSA_002, TestSize.Level1)
{
    workSchedulerService_->ready_ = true;
    SaWorkInfo workInfo;
    int32_t ret = workSchedulerService_->StartWorkForSA(workInfo);
    EXPECT_EQ(ret, E_INNER_ERR);
}

/**
 * @tc.name: StartWorkForSA_003
 * @tc.desc: StartWorkForSA forwards to ext when function pointer is set.
 * @tc.type: FUNC
 */
HWTEST_F(SaWorkIntfManagerTest, StartWorkForSA_003, TestSize.Level1)
{
    workSchedulerService_->ready_ = true;
    SaWorkIntfManager::GetInstance().startWorkForSA_ = TestStartWorkForSA;
    SaWorkInfo workInfo;
    int32_t ret = workSchedulerService_->StartWorkForSA(workInfo);
    EXPECT_EQ(ret, ERR_OK);
    EXPECT_EQ(g_startCallCount, 1);
}

/**
 * @tc.name: StopWorkForSA_001
 * @tc.desc: StopWorkForSA returns E_SERVICE_NOT_READY when service is not ready.
 * @tc.type: FUNC
 */
HWTEST_F(SaWorkIntfManagerTest, StopWorkForSA_001, TestSize.Level1)
{
    workSchedulerService_->ready_ = false;
    SaWorkInfo workInfo;
    int32_t ret = workSchedulerService_->StopWorkForSA(workInfo, true, false);
    EXPECT_EQ(ret, E_SERVICE_NOT_READY);
}

/**
 * @tc.name: StopWorkForSA_002
 * @tc.desc: StopWorkForSA returns E_INNER_ERR when ext is not loaded.
 * @tc.type: FUNC
 */
HWTEST_F(SaWorkIntfManagerTest, StopWorkForSA_002, TestSize.Level1)
{
    workSchedulerService_->ready_ = true;
    SaWorkInfo workInfo;
    int32_t ret = workSchedulerService_->StopWorkForSA(workInfo, true, false);
    EXPECT_EQ(ret, E_INNER_ERR);
}

/**
 * @tc.name: StopWorkForSA_003
 * @tc.desc: StopWorkForSA forwards to ext when function pointer is set.
 * @tc.type: FUNC
 */
HWTEST_F(SaWorkIntfManagerTest, StopWorkForSA_003, TestSize.Level1)
{
    workSchedulerService_->ready_ = true;
    SaWorkIntfManager::GetInstance().stopWorkForSA_ = TestStopWorkForSA;
    SaWorkInfo workInfo;
    int32_t ret = workSchedulerService_->StopWorkForSA(workInfo, true, false);
    EXPECT_EQ(ret, ERR_OK);
    EXPECT_EQ(g_stopCallCount, 1);
}
} // namespace WorkScheduler
} // namespace OHOS