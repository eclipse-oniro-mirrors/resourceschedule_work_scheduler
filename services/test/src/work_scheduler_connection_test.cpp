/*
 * Copyright (c) 2025 Huawei Device Co., Ltd.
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

#include <functional>
#include <gtest/gtest.h>

#include "work_info.h"
#include "work_scheduler_connection.h"
#include "work_sched_hilog.h"
#include "iservice_registry.h"
#include "system_ability_definition.h"
#include "work_scheduler_service.h"
#include "work_policy_manager.h"
#include "work_conn_manager.h"
#include "work_sched_data_manager.h"
#include "work_status.h"
#ifdef CAR_PLATFORM
#include "res_type.h"
namespace OHOS {
namespace WorkScheduler {
namespace TestStub {
void ResetReportData();
int32_t GetReportDataCallCount();
uint32_t GetReportDataResType();
int64_t GetReportDataValue();
std::string GetReportDataPayload();
} // namespace TestStub
} // namespace WorkScheduler
} // namespace OHOS
#endif

using namespace testing::ext;
using namespace std;

namespace OHOS {
namespace WorkScheduler {
namespace {
const int32_t WORK_ID = 123;
}
class WorkSchedulerConnectionTest : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase() {}
    void SetUp();
    void TearDown() {}
    static std::shared_ptr<WorkSchedulerConnection> workSchedulerConnection_;
};

std::shared_ptr<WorkSchedulerConnection> WorkSchedulerConnectionTest::workSchedulerConnection_ = nullptr;

void WorkSchedulerConnectionTest::SetUpTestCase()
{
    std::shared_ptr<WorkInfo> workInfo = std::make_shared<WorkInfo>();
    workInfo->workId_ = WORK_ID;
    workInfo->bundleName_ = "com.unittest.bundleName";
    workInfo->abilityName_ = "unittestAbility";

    workSchedulerConnection_ = std::make_shared<WorkSchedulerConnection>(workInfo);
}

void WorkSchedulerConnectionTest::SetUp()
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    if (service != nullptr) {
        if (service->workPolicyManager_ == nullptr) {
            service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
        }
        if (service->workPolicyManager_->workConnManager_ == nullptr) {
            service->workPolicyManager_->workConnManager_ = std::make_shared<WorkConnManager>();
        }
    }
}

/**
 * @tc.name: IsConnected_002
 * @tc.desc: Test WorkSchedulerConnection IsConnected true after connect.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerConnectionTest, IsConnected_002, TestSize.Level2)
{
    sptr<ISystemAbilityManager> samgr = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = samgr->GetSystemAbility(WORK_SCHEDULE_SERVICE_ID);
    AppExecFwk::ElementName element;
    workSchedulerConnection_->OnAbilityConnectDone(element, remoteObject, 0);
    EXPECT_EQ(workSchedulerConnection_->IsConnected(), true);
}

/**
 * @tc.name: OnAbilityConnectDone_001
 * @tc.desc: Test OnAbilityConnectDone resets debugTask when workStatus is debug.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerConnectionTest, OnAbilityConnectDone_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    auto wpm = service->GetWorkPolicyManager();
    wpm->uidQueueMap_.clear();
    std::shared_ptr<WorkInfo> workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(WORK_ID);
    workInfo->SetElement("com.unittest.bundleName", "unittestAbility");
    int32_t uid = 200;
    workInfo->RefreshUid(uid);
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, uid);
    workStatus->SetDebugTask(true);
    wpm->AddWork(workStatus, uid);

    sptr<ISystemAbilityManager> samgr = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = samgr->GetSystemAbility(WORK_SCHEDULE_SERVICE_ID);
    auto conn = std::make_shared<WorkSchedulerConnection>(workInfo);
    AppExecFwk::ElementName element;
    conn->OnAbilityConnectDone(element, remoteObject, 0);
    EXPECT_EQ(conn->IsConnected(), true);
    EXPECT_FALSE(workStatus->IsDebugTask());
    wpm->uidQueueMap_.clear();
}

#ifdef CAR_PLATFORM
/**
 * @tc.name: OnAbilityConnectDone_DeepIdleWork_ReportsStart
 * @tc.desc: Test OnAbilityConnectDone reports a started deep idle work to res_sched on car.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerConnectionTest, OnAbilityConnectDone_DeepIdleWork_ReportsStart, TestSize.Level1)
{
    TestStub::ResetReportData();
    std::shared_ptr<WorkInfo> workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9527);
    workInfo->SetElement("com.test.deepidle", "DeepIdleAbility");
    workInfo->RefreshUid(29527);
    workInfo->RequestDeepIdle(true);

    sptr<ISystemAbilityManager> samgr = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    ASSERT_TRUE(samgr != nullptr);
    sptr<IRemoteObject> remoteObject = samgr->GetSystemAbility(WORK_SCHEDULE_SERVICE_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    auto conn = std::make_shared<WorkSchedulerConnection>(workInfo);
    AppExecFwk::ElementName element;
    conn->OnAbilityConnectDone(element, remoteObject, 0);

    EXPECT_EQ(TestStub::GetReportDataCallCount(), 1);
    EXPECT_EQ(TestStub::GetReportDataResType(), ResourceSchedule::ResType::RES_TYPE_DEEP_IDLE_TASK);
    EXPECT_EQ(TestStub::GetReportDataValue(), 0);
    auto payload = nlohmann::json::parse(TestStub::GetReportDataPayload());
    EXPECT_EQ(payload.size(), 3);
    EXPECT_EQ(payload["workId"].get<std::string>(), "9527");
    EXPECT_EQ(payload["uid"].get<std::string>(), "29527");
    EXPECT_EQ(payload["isSA"].get<std::string>(), "false");
    EXPECT_TRUE(conn->IsConnected());

    TestStub::ResetReportData();
    conn->OnAbilityDisconnectDone(element, 0);
    EXPECT_EQ(TestStub::GetReportDataCallCount(), 1);
    EXPECT_EQ(TestStub::GetReportDataResType(), ResourceSchedule::ResType::RES_TYPE_DEEP_IDLE_TASK);
    EXPECT_EQ(TestStub::GetReportDataValue(), 1);
    auto stopPayload = nlohmann::json::parse(TestStub::GetReportDataPayload());
    EXPECT_EQ(stopPayload.size(), 3);
    EXPECT_EQ(stopPayload["workId"].get<std::string>(), "9527");
    EXPECT_EQ(stopPayload["uid"].get<std::string>(), "29527");
    EXPECT_EQ(stopPayload["isSA"].get<std::string>(), "false");
}
#endif // CAR_PLATFORM
}
}