/*
 * Copyright (c) 2024-2026 Huawei Device Co., Ltd.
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

#include <chrono>
#include <functional>
#include <gtest/gtest.h>

#include "work_status.h"
#include "work_scheduler_service.h"
#include "work_condition.h"
#include "work_sched_data_manager.h"
#include "work_sched_hilog.h"
#include "work_sched_errors.h"
#include "work_info.h"
#include "work_sched_utils.h"
#include "work_sched_constants.h"
#ifdef POWERMGR_BATTERY_MANAGER_ENABLE
#include "battery_srv_client.h"
#endif
#include "time_service_client.h"
#include "frequency_info.h"
#include "parameters.h"
#include "string_wrapper.h"

using namespace testing::ext;

namespace {
bool g_mockTimeServiceEnabled = false;
int64_t g_mockWallTimeMs = 0;
int64_t g_mockBootTimeMs = 0;
bool g_mockCurrentTimeEnabled = false;
uint64_t g_mockCurrentTimeMs = 0;
} // namespace

namespace OHOS {
namespace MiscServices {
int64_t TimeServiceClient::GetWallTimeMs()
{
    if (g_mockTimeServiceEnabled) {
        return g_mockWallTimeMs;
    }
    auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
}

int64_t TimeServiceClient::GetBootTimeMs()
{
    if (g_mockTimeServiceEnabled) {
        return g_mockBootTimeMs;
    }
    auto now = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
}
} // namespace MiscServices
} // namespace OHOS

namespace OHOS {
namespace WorkScheduler {
uint64_t WorkSchedUtils::GetCurrentTimeMs()
{
    if (g_mockCurrentTimeEnabled) {
        return g_mockCurrentTimeMs;
    }
    auto now = std::chrono::system_clock::now();
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count());
}

namespace {
constexpr int64_t ONE_MINUTE = 60 * 1000LL;
constexpr int64_t TWENTY_MINUTE = 20 * ONE_MINUTE;
constexpr int64_t THIRTY_MINUTE = 30 * ONE_MINUTE;
constexpr int64_t TWO_HOUR = 4 * THIRTY_MINUTE;
constexpr int64_t FOUR_HOUR = 2 * TWO_HOUR;
constexpr int64_t TWELVE_HOUR = 6 * TWO_HOUR;
constexpr int64_t TWENTY_FOUR_HOUR = 12 * TWO_HOUR;
constexpr int64_t FOURTY_EIGHT_HOUR = 24 * TWO_HOUR;
const std::string MAIL_APP_NAME = "com.netease.ohmail";
}

class WorkStatusTest : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase() {}
    void SetUp() {}
    void TearDown();
    void SetTabletModeParam(bool isPcMode);
    void SetPcModeParam(bool isPcMode);
    static std::shared_ptr<WorkStatus> workStatus_;
    static std::shared_ptr<WorkInfo> workInfo_;
};

std::shared_ptr<WorkStatus> WorkStatusTest::workStatus_ = nullptr;
std::shared_ptr<WorkInfo> WorkStatusTest::workInfo_ = nullptr;

void WorkStatusTest::TearDown()
{
    WorkStatus::highPerfState_.startTime = 0;
    WorkStatus::SetHighPerfDuration(0);
    WorkStatus::highPerfState_.lastEndTime = 0;
}

void WorkStatusTest::SetUpTestCase()
{
    workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->SetWorkId(-1);
    std::string bundleName = "com.example.workStatus";
    std::string abilityName = "workStatusAbility";
    workInfo_->SetElement(bundleName, abilityName);
    workInfo_->RequestPersisted(false);
    time_t baseTime;
    (void)time(&baseTime);
    workInfo_->RequestBaseTime(baseTime);
    workStatus_ = std::make_shared<WorkStatus>(*(workInfo_.get()), -1);
}

void WorkStatusTest::SetTabletModeParam(bool isPcMode)
{
    std::string paraName = "persist.sceneboard.ispcmode";
    if (isPcMode) {
        OHOS::system::SetParameter(paraName, "false");
    } else {
        OHOS::system::SetParameter(paraName, "true");
    }
}
 
void WorkStatusTest::SetPcModeParam(bool isPcMode)
{
    std::string paraName = "persist.sceneboard.ispcmode";
    if (isPcMode) {
        OHOS::system::SetParameter(paraName, "true");
    } else {
        OHOS::system::SetParameter(paraName, "false");
    }
}

/**
 * @tc.name: makeWorkId_001
 * @tc.desc: Test WorkStatus MakeWorkId.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, makeWorkId_001, TestSize.Level1)
{
    std::string result = workStatus_->MakeWorkId(1, 1);
    EXPECT_EQ(result, "u1_1");
}

/**
 * @tc.name: isSameUser_001
 * @tc.desc: Test WorkStatus IsSameUser.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isSameUser_001, TestSize.Level1)
{
    workStatus_->uid_ = -1;
    bool result = workStatus_->IsSameUser();
    EXPECT_TRUE(result);
}

/**
 * @tc.name: isSameUser_002
 * @tc.desc: Test WorkStatus IsSameUser.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isSameUser_002, TestSize.Level1)
{
    workStatus_->uid_ = 1;
    bool result = workStatus_->IsSameUser();
    EXPECT_TRUE(result);
}
 
/**
 * @tc.name: IsCurrentMode_001
 * @tc.desc: Test WorkStatus IsCurrentMode.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsCurrentMode_001, TestSize.Level1)
{
    std::string deviceTypePc = "2in1";
    std::string deviceTypeTablet = "tablet";
    std::string deviceType = OHOS::system::GetParameter("const.product.devicetype", "");
    if (deviceType != deviceTypePc && deviceType != deviceTypeTablet) {
        GTEST_SKIP() << "Device is not PC or tablet.";
    }
    int32_t deviceMainMode = OHOS::system::GetIntParameter("const.sceneboard.mainmode", -1);
    if (deviceMainMode == -1) {
        GTEST_SKIP() << "Get device mainmode failed.";
    }
    EXPECT_TRUE(workStatus_->IsCurrentMode());
}
 
/**
 * @tc.name: IsCurrentMode_002
 * @tc.desc: Test WorkStatus IsCurrentMode.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsCurrentMode_002, TestSize.Level1)
{
    std::string deviceTypePc = "2in1";
    std::string deviceTypeTablet = "tablet";
    std::string paraName = "persist.sceneboard.ispcmode";
    std::string deviceType = OHOS::system::GetParameter("const.product.devicetype", "");
    if (deviceType != deviceTypePc && deviceType != deviceTypeTablet) {
        GTEST_SKIP() << "Device is not PC or tablet.";
    }
    int32_t deviceMainMode = OHOS::system::GetIntParameter("const.sceneboard.mainmode", -1);
    if (deviceMainMode == -1) {
        GTEST_SKIP() << "Get device mainmode failed.";
    }
 
    bool mainModeWork = true;
    bool isDefaultPcMode = OHOS::system::GetBoolParameter(paraName, false);
    int32_t pcMode = isDefaultPcMode ? 1 : 0;
    bool isCurrentPcMode = isDefaultPcMode;
    bool mainMode = (pcMode == deviceMainMode) ? true : false;
    bool expectedResult = (mainModeWork == mainMode);
    EXPECT_EQ(workStatus_->IsCurrentMode(), expectedResult);
 
    SetTabletModeParam(isDefaultPcMode);
    isCurrentPcMode = OHOS::system::GetBoolParameter(paraName, false);
    pcMode = isCurrentPcMode ? 1 : 0;
    mainMode = (pcMode == deviceMainMode) ? true : false;
    expectedResult = (mainModeWork == mainMode);
    EXPECT_EQ(workStatus_->IsCurrentMode(), expectedResult);
 
    mainModeWork = false;
    SetPcModeParam(isDefaultPcMode);
    isCurrentPcMode = OHOS::system::GetBoolParameter(paraName, false);
    pcMode = isCurrentPcMode ? 1 : 0;
    mainMode = (pcMode == deviceMainMode) ? true : false;
    expectedResult = (mainModeWork == mainMode);
    EXPECT_EQ(workStatus_->IsCurrentMode(), expectedResult);
 
    SetTabletModeParam(isDefaultPcMode);
    isCurrentPcMode = OHOS::system::GetBoolParameter(paraName, false);
    pcMode = isCurrentPcMode ? 1 : 0;
    mainMode = (pcMode == deviceMainMode) ? true : false;
    expectedResult = (mainModeWork == mainMode);
    EXPECT_EQ(workStatus_->IsCurrentMode(), expectedResult);
 
    SetPcModeParam(isDefaultPcMode);
}

/**
 * @tc.name: isUriKeySwitchOn_001
 * @tc.desc: Test WorkStatus IsUriKeySwitchOn.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isUriKeySwitchOn_001, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->SetPreinstalled(false);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsUriKeySwitchOn();
    EXPECT_TRUE(result);
}

/**
 * @tc.name: isUriKeySwitchOn_002
 * @tc.desc: Test WorkStatus IsUriKeySwitchOn.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isUriKeySwitchOn_002, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->SetPreinstalled(true);
    workInfo_->workId_ = 1;
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsUriKeySwitchOn();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: isUriKeySwitchOn_003
 * @tc.desc: Test WorkStatus IsUriKeySwitchOn.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isUriKeySwitchOn_003, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = 1;
    workInfo_->SetPreinstalled(true);
    workInfo_->uriKey_ = "key";
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsUriKeySwitchOn();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: isReady_001
 * @tc.desc: Test WorkStatus IsReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isReady_001, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::RUNNING);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: isReady_002
 * @tc.desc: Test WorkStatus IsReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isReady_002, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workInfo_->RequestNetworkType(WorkCondition::Network::NETWORK_UNKNOWN);
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: isReady_003
 * @tc.desc: Test WorkStatus IsReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isReady_003, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestNetworkType(WorkCondition::Network::NETWORK_TYPE_BLUETOOTH);
    std::shared_ptr<Condition> networkCondition = std::make_shared<Condition>();
    networkCondition->enumVal = WorkCondition::Network::NETWORK_TYPE_ETHERNET;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::NETWORK, networkCondition);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: isReady_004
 * @tc.desc: Test WorkStatus IsReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isReady_004, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestBatteryStatus(WorkCondition::BatteryStatus::BATTERY_STATUS_LOW);
    std::shared_ptr<Condition> batteryCondition = std::make_shared<Condition>();
    batteryCondition->enumVal = WorkCondition::BatteryStatus::BATTERY_STATUS_OKAY;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::BATTERY_STATUS, batteryCondition);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: isReady_005
 * @tc.desc: Test WorkStatus IsReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isReady_005, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workInfo_->RequestBatteryLevel(80);
    std::shared_ptr<Condition> batteryLevelCondition = std::make_shared<Condition>();
    batteryLevelCondition->intVal = 70;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::BATTERY_LEVEL, batteryLevelCondition);
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: isReady_006
 * @tc.desc: Test WorkStatus IsReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isReady_006, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestBatteryLevel(60);
    workInfo_->SetPreinstalled(true);
    std::shared_ptr<Condition> batteryLevelCondition = std::make_shared<Condition>();
    batteryLevelCondition->intVal = 70;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::BATTERY_LEVEL, batteryLevelCondition);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: isReady_007
 * @tc.desc: Test WorkStatus IsReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isReady_007, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_OKAY);
    std::shared_ptr<Condition> storageCondition = std::make_shared<Condition>();
    storageCondition->enumVal = WorkCondition::Storage::STORAGE_LEVEL_LOW;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::STORAGE, storageCondition);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: isReady_008
 * @tc.desc: Test WorkStatus IsReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isReady_008, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    uint32_t timeInterval = 1200;
    workInfo_->RequestRepeatCycle(timeInterval);
    workInfo_->SetPreinstalled(true);
    workStatus_->workInfo_ = workInfo_;

    std::shared_ptr<Condition> timerCondition = std::make_shared<Condition>();
    timerCondition->boolVal = true;
    timerCondition->uintVal = 7200001;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::TIMER, timerCondition);
    bool result = workStatus_->IsReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: isReady_009
 * @tc.desc: Test WorkStatus IsReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isReady_009, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_OKAY);
    std::shared_ptr<Condition> storageCondition = std::make_shared<Condition>();
    storageCondition->enumVal = WorkCondition::Storage::STORAGE_LEVEL_OKAY;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::STORAGE, storageCondition);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: isReady_0010
 * @tc.desc: Test WorkStatus IsReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isReady_0010, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_OKAY);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: isReady_0011
 * @tc.desc: Test WorkStatus IsReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isReady_0011, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestChargerType(true, WorkCondition::Charger::CHARGING_PLUGGED_AC);
    std::shared_ptr<Condition> chargingCondition = std::make_shared<Condition>();
    chargingCondition->enumVal = WorkCondition::Charger::CHARGING_PLUGGED_USB;
    chargingCondition->boolVal = false;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::CHARGER, chargingCondition);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: isReady_0012
 * @tc.desc: Test WorkStatus IsReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isReady_0012, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestChargerType(true, WorkCondition::Charger::CHARGING_PLUGGED_AC);
    std::shared_ptr<Condition> chargingCondition = std::make_shared<Condition>();
    chargingCondition->enumVal = WorkCondition::Charger::CHARGING_PLUGGED_USB;
    chargingCondition->boolVal = true;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::CHARGER, chargingCondition);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: isReady_0013
 * @tc.desc: Test WorkStatus IsReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isReady_0013, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestChargerType(false, WorkCondition::Charger::CHARGING_PLUGGED_AC);
    std::shared_ptr<Condition> chargingCondition = std::make_shared<Condition>();
    chargingCondition->enumVal = WorkCondition::Charger::CHARGING_PLUGGED_USB;
    chargingCondition->boolVal = false;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::CHARGER, chargingCondition);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: isReady_0014
 * @tc.desc: Test WorkStatus IsReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isReady_0014, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestChargerType(true, WorkCondition::Charger::CHARGING_PLUGGED_AC);
    std::shared_ptr<Condition> chargingCondition = std::make_shared<Condition>();
    chargingCondition->enumVal = WorkCondition::Charger::CHARGING_PLUGGED_AC;
    chargingCondition->boolVal = true;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::CHARGER, chargingCondition);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: dump_001
 * @tc.desc: Test WorkStatus Dump.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, dump_001, TestSize.Level1)
{
    std::shared_ptr<Condition> chargingCondition = std::make_shared<Condition>();
    chargingCondition->enumVal = WorkCondition::Charger::CHARGING_PLUGGED_AC;
    chargingCondition->boolVal = true;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::CHARGER, chargingCondition);

    std::shared_ptr<Condition> networkCondition = std::make_shared<Condition>();
    networkCondition->enumVal = WorkCondition::Network::NETWORK_TYPE_ANY;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::NETWORK, networkCondition);

    std::shared_ptr<Condition> batteryLevelCondition = std::make_shared<Condition>();
    batteryLevelCondition->intVal = 66;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::BATTERY_LEVEL, batteryLevelCondition);

    std::shared_ptr<Condition> batteryStatusCondition = std::make_shared<Condition>();
    batteryStatusCondition->enumVal = WorkCondition::BatteryStatus::BATTERY_STATUS_OKAY;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::BATTERY_STATUS, batteryStatusCondition);

    std::shared_ptr<Condition> storageCondition = std::make_shared<Condition>();
    storageCondition->enumVal = WorkCondition::Storage::STORAGE_LEVEL_OKAY;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::STORAGE, storageCondition);

    std::shared_ptr<Condition> timerCondition = std::make_shared<Condition>();
    timerCondition->boolVal = false;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::TIMER, timerCondition);

    std::string result;
    workStatus_->Dump(result);
    bool ret = result.empty();
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: getMinInterval_001
 * @tc.desc: Test WorkStatus GetMinInterval.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, getMinInterval_001, TestSize.Level1)
{
    int64_t interval = 7200000;
    workStatus_->SetMinIntervalByDump(interval);
    int64_t ret = workStatus_->GetMinInterval();
    EXPECT_TRUE(ret == interval);
}

/**
 * @tc.name: isRepeating_001
 * @tc.desc: Test WorkStatus IsRepeating.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, isRepeating_001, TestSize.Level1)
{
    workStatus_->conditionMap_.erase(WorkCondition::Type::TIMER);
    bool ret = workStatus_->IsRepeating();
    EXPECT_FALSE(ret);

    std::shared_ptr<Condition> timerCondition = std::make_shared<Condition>();
    timerCondition->boolVal = true;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::TIMER, timerCondition);
    bool ret1 = workStatus_->IsRepeating();
    EXPECT_TRUE(ret1);

    std::shared_ptr<Condition> timerCondition1 = std::make_shared<Condition>();
    timerCondition1->boolVal = false;
    timerCondition1->intVal = 1200;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::TIMER, timerCondition1);
    bool ret2 = workStatus_->IsRepeating();
    EXPECT_TRUE(ret2);
}

/**
 * @tc.name: IsReadyStatus_001
 * @tc.desc: Test WorkStatus IsReadyStatus.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkStatusTest, IsReadyStatus_001, TestSize.Level1)
{
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    bool ret = workStatus_->IsReadyStatus();
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: IsRemoved_001
 * @tc.desc: Test WorkStatus IsRemoved.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkStatusTest, IsRemoved_001, TestSize.Level1)
{
    workStatus_->MarkStatus(WorkStatus::Status::REMOVED);
    bool ret = workStatus_->IsRemoved();
    EXPECT_TRUE(ret);
    workStatus_->MarkRound();
}

/**
 * @tc.name: NeedRemove_001
 * @tc.desc: Test WorkStatus NeedRemove.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkStatusTest, NeedRemove_001, TestSize.Level1)
{
    workStatus_->conditionMap_.clear();
    bool ret = workStatus_->NeedRemove();
    EXPECT_TRUE(ret);
}

/**
 * @tc.name: NeedRemove_002
 * @tc.desc: Test WorkStatus NeedRemove.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkStatusTest, NeedRemove_002, TestSize.Level1)
{
    workStatus_->conditionMap_.clear();
    std::shared_ptr<Condition> repeatCycle = std::make_shared<Condition>();
    repeatCycle->boolVal = true;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::TIMER, repeatCycle);
    bool ret = workStatus_->NeedRemove();
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: NeedRemove_003
 * @tc.desc: Test WorkStatus NeedRemove.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkStatusTest, NeedRemove_003, TestSize.Level1)
{
    workStatus_->conditionMap_.clear();
    std::shared_ptr<Condition> repeatCycle = std::make_shared<Condition>();
    repeatCycle->boolVal = false;
    repeatCycle->intVal = 0;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::TIMER, repeatCycle);
    bool ret = workStatus_->NeedRemove();
    EXPECT_TRUE(ret);
}

/**
 * @tc.name: NeedRemove_004
 * @tc.desc: Test WorkStatus NeedRemove.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkStatusTest, NeedRemove_004, TestSize.Level1)
{
    workStatus_->conditionMap_.clear();
    std::shared_ptr<Condition> repeatCycle = std::make_shared<Condition>();
    repeatCycle->boolVal = false;
    repeatCycle->intVal = 1;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::TIMER, repeatCycle);
    bool ret = workStatus_->NeedRemove();
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: UpdateTimerIfNeed_001
 * @tc.desc: Test WorkStatus UpdateTimerIfNeed.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkStatusTest, UpdateTimerIfNeed_001, TestSize.Level1)
{
    workStatus_->conditionMap_.clear();
    workStatus_->UpdateTimerIfNeed();

    std::shared_ptr<Condition> repeatCycle = std::make_shared<Condition>();
    repeatCycle->boolVal = false;
    repeatCycle->intVal = 1;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::TIMER, repeatCycle);
    workStatus_->UpdateTimerIfNeed();
    EXPECT_TRUE(repeatCycle->intVal == 0);
}

/**
 * @tc.name: UpdateTimerIfNeed_002
 * @tc.desc: Test WorkStatus UpdateTimerIfNeed.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkStatusTest, UpdateTimerIfNeed_002, TestSize.Level1)
{
    workStatus_->conditionMap_.clear();
    workStatus_->UpdateTimerIfNeed();

    std::shared_ptr<Condition> repeatCycle = std::make_shared<Condition>();
    repeatCycle->boolVal = true;
    repeatCycle->intVal = 1;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::TIMER, repeatCycle);
    workStatus_->UpdateTimerIfNeed();
    EXPECT_TRUE(repeatCycle->intVal == 1);
}

/**
 * @tc.name: MarkTimeout_001
 * @tc.desc: Test WorkStatus MarkTimeout.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkStatusTest, MarkTimeout_001, TestSize.Level1)
{
    workStatus_->MarkTimeout();
    bool ret = workStatus_->IsLastWorkTimeout();
    EXPECT_TRUE(ret);
}

/**
 * @tc.name: IsNapReady_001
 * @tc.desc: Test WorkStatus IsNapReady.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkStatusTest, IsNapReady_001, TestSize.Level1)
{
    WorkInfo workInfo = WorkInfo();
    std::shared_ptr<Condition> repeatCycle1 = std::make_shared<Condition>();
    repeatCycle1->boolVal = true;
    workInfo.conditionMap_.emplace(WorkCondition::Type::DEEP_IDLE, repeatCycle1);
    workStatus_->workInfo_ = std::make_shared<WorkInfo>(workInfo);

    std::shared_ptr<Condition> repeatCycle2 = std::make_shared<Condition>();
    repeatCycle2->boolVal = false;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::DEEP_IDLE, repeatCycle2);

    bool ret = workStatus_->IsNapReady(WorkCondition::Type::DEEP_IDLE);
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: IsNapReady_002
 * @tc.desc: Test WorkStatus IsNapReady.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkStatusTest, IsNapReady_002, TestSize.Level1)
{
    WorkInfo workInfo = WorkInfo();
    std::shared_ptr<Condition> repeatCycle1 = std::make_shared<Condition>();
    repeatCycle1->boolVal = true;
    workInfo.conditionMap_.emplace(WorkCondition::Type::DEEP_IDLE, repeatCycle1);
    workStatus_->workInfo_ = std::make_shared<WorkInfo>(workInfo);

    std::shared_ptr<Condition> repeatCycle2 = std::make_shared<Condition>();
    repeatCycle2->boolVal = true;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::DEEP_IDLE, repeatCycle2);

    bool ret = workStatus_->IsNapReady(WorkCondition::Type::DEEP_IDLE);
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: UpdateUidLastTimeMap_001
 * @tc.desc: Test WorkStatus UpdateUidLastTimeMap.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkStatusTest, UpdateUidLastTimeMap_001, TestSize.Level1)
{
    workStatus_->s_uid_last_time_map.clear();
    workStatus_->uid_ = 1;
    workStatus_->UpdateUidLastTimeMap();
    EXPECT_TRUE(workStatus_->s_uid_last_time_map.count(1) == 1);
    workStatus_->ClearUidLastTimeMap(1);
    EXPECT_TRUE(workStatus_->s_uid_last_time_map.empty());
}

/**
 * @tc.name: GetStatus_001
 * @tc.desc: Test WorkStatus GetStatus.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkStatusTest, GetStatus_001, TestSize.Level1)
{
    workStatus_->MarkStatus(WorkStatus::Status::RUNNING);
    EXPECT_EQ(workStatus_->GetStatus(), WorkStatus::Status::RUNNING);
}

/**
 * @tc.name: IsSAReady_001
 * @tc.desc: Test WorkStatus IsSAReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsSAReady_001, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::RUNNING);
    workStatus_->workInfo_ = workInfo_;
    workStatus_->bundleName_ = "com.example.workStatus";
    std::list<std::string> restrictList = {"com.example.workStatus"};
    DelayedSingleton<DataManager>::GetInstance()->AddDeviceStandyRestrictlist(restrictList);
    bool result = workStatus_->IsSAReady();
    EXPECT_FALSE(result);
    DelayedSingleton<DataManager>::GetInstance()->ClearDeviceStandyRestrictlist();
}

/**
 * @tc.name: IsSAReady_002
 * @tc.desc: Test WorkStatus IsSAReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsSAReady_002, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workInfo_->RequestNetworkType(WorkCondition::Network::NETWORK_UNKNOWN);
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsSAReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: IsSAReady_003
 * @tc.desc: Test WorkStatus IsSAReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsSAReady_003, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestNetworkType(WorkCondition::Network::NETWORK_TYPE_BLUETOOTH);
    std::shared_ptr<Condition> networkCondition = std::make_shared<Condition>();
    networkCondition->enumVal = WorkCondition::Network::NETWORK_TYPE_ETHERNET;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::NETWORK, networkCondition);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsSAReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: IsSAReady_004
 * @tc.desc: Test WorkStatus IsSAReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsSAReady_004, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestBatteryStatus(WorkCondition::BatteryStatus::BATTERY_STATUS_LOW);
    std::shared_ptr<Condition> batteryCondition = std::make_shared<Condition>();
    batteryCondition->enumVal = WorkCondition::BatteryStatus::BATTERY_STATUS_OKAY;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::BATTERY_STATUS, batteryCondition);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsSAReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: IsSAReady_005
 * @tc.desc: Test WorkStatus IsSAReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsSAReady_005, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workInfo_->RequestBatteryLevel(80);
    std::shared_ptr<Condition> batteryLevelCondition = std::make_shared<Condition>();
    batteryLevelCondition->intVal = 70;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::BATTERY_LEVEL, batteryLevelCondition);
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsSAReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: IsSAReady_006
 * @tc.desc: Test WorkStatus IsSAReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsSAReady_006, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestBatteryLevel(60);
    workInfo_->SetPreinstalled(true);
    std::shared_ptr<Condition> batteryLevelCondition = std::make_shared<Condition>();
    batteryLevelCondition->intVal = 70;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::BATTERY_LEVEL, batteryLevelCondition);
    workStatus_->workInfo_ = workInfo_;
    workStatus_->bundleName_ = "com.example.workStatus";
    std::list<std::string> restrictList = {"com.example.workStatus"};
    DelayedSingleton<DataManager>::GetInstance()->AddDeviceStandyRestrictlist(restrictList);
    bool result = workStatus_->IsSAReady();
    EXPECT_FALSE(result);
    DelayedSingleton<DataManager>::GetInstance()->ClearDeviceStandyRestrictlist();
}

/**
 * @tc.name: IsSAReady_007
 * @tc.desc: Test WorkStatus IsSAReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsSAReady_007, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_OKAY);
    std::shared_ptr<Condition> storageCondition = std::make_shared<Condition>();
    storageCondition->enumVal = WorkCondition::Storage::STORAGE_LEVEL_LOW;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::STORAGE, storageCondition);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsSAReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: IsSAReady_008
 * @tc.desc: Test WorkStatus IsSAReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsSAReady_008, TestSize.Level1)
{
    workStatus_->s_uid_last_time_map.clear();
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    uint32_t timeInterval = 1200;
    workInfo_->RequestRepeatCycle(timeInterval);
    workInfo_->SetPreinstalled(true);
    workStatus_->workInfo_ = workInfo_;
    workStatus_->bundleName_ = "com.example.workStatus";
    std::list<std::string> restrictList = {"com.example.workStatus"};
    DelayedSingleton<DataManager>::GetInstance()->AddDeviceStandyRestrictlist(restrictList);

    std::shared_ptr<Condition> timerCondition = std::make_shared<Condition>();
    timerCondition->boolVal = true;
    timerCondition->uintVal = 7200001;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::TIMER, timerCondition);
    bool result = workStatus_->IsSAReady();
    EXPECT_FALSE(result);
    DelayedSingleton<DataManager>::GetInstance()->ClearDeviceStandyRestrictlist();
}

/**
 * @tc.name: IsSAReady_009
 * @tc.desc: Test WorkStatus IsSAReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsSAReady_009, TestSize.Level1)
{
    workStatus_->s_uid_last_time_map.clear();
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_OKAY);
    std::shared_ptr<Condition> storageCondition = std::make_shared<Condition>();
    storageCondition->enumVal = WorkCondition::Storage::STORAGE_LEVEL_OKAY;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::STORAGE, storageCondition);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsSAReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: IsSAReady_0010
 * @tc.desc: Test WorkStatus IsSAReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsSAReady_0010, TestSize.Level1)
{
    workStatus_->s_uid_last_time_map.clear();
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_OKAY);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsSAReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: IsSAReady_0011
 * @tc.desc: Test WorkStatus IsSAReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsSAReady_0011, TestSize.Level1)
{
    workStatus_->s_uid_last_time_map.clear();
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestChargerType(true, WorkCondition::Charger::CHARGING_PLUGGED_AC);
    std::shared_ptr<Condition> chargingCondition = std::make_shared<Condition>();
    chargingCondition->enumVal = WorkCondition::Charger::CHARGING_PLUGGED_USB;
    chargingCondition->boolVal = false;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::CHARGER, chargingCondition);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsSAReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: IsSAReady_0012
 * @tc.desc: Test WorkStatus IsSAReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsSAReady_0012, TestSize.Level1)
{
    workStatus_->s_uid_last_time_map.clear();
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestChargerType(true, WorkCondition::Charger::CHARGING_PLUGGED_AC);
    std::shared_ptr<Condition> chargingCondition = std::make_shared<Condition>();
    chargingCondition->enumVal = WorkCondition::Charger::CHARGING_PLUGGED_USB;
    chargingCondition->boolVal = true;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::CHARGER, chargingCondition);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsSAReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: IsSAReady_0013
 * @tc.desc: Test WorkStatus IsSAReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsSAReady_0013, TestSize.Level1)
{
    workStatus_->s_uid_last_time_map.clear();
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestChargerType(false, WorkCondition::Charger::CHARGING_PLUGGED_AC);
    std::shared_ptr<Condition> chargingCondition = std::make_shared<Condition>();
    chargingCondition->enumVal = WorkCondition::Charger::CHARGING_PLUGGED_USB;
    chargingCondition->boolVal = false;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::CHARGER, chargingCondition);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsSAReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: IsSAReady_0014
 * @tc.desc: Test WorkStatus IsSAReady.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsSAReady_0014, TestSize.Level1)
{
    workStatus_->s_uid_last_time_map.clear();
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workInfo_->RequestChargerType(true, WorkCondition::Charger::CHARGING_PLUGGED_AC);
    std::shared_ptr<Condition> chargingCondition = std::make_shared<Condition>();
    chargingCondition->enumVal = WorkCondition::Charger::CHARGING_PLUGGED_AC;
    chargingCondition->boolVal = true;
    workStatus_->conditionMap_.emplace(WorkCondition::Type::CHARGER, chargingCondition);
    workStatus_->workInfo_ = workInfo_;
    bool result = workStatus_->IsSAReady();
    EXPECT_FALSE(result);
}

/**
 * @tc.name: IsSAReady_0015
 * @tc.desc: Test WorkStatus IsSAReady returns true when all conditions ready.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsSAReady_0015, TestSize.Level1)
{
    workStatus_->s_uid_last_time_map.clear();
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->workId_ = -1;
    workInfo_->saId_ = 401;
    workStatus_->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    workStatus_->workInfo_ = workInfo_;
    workStatus_->bundleName_ = "com.example.workStatus";
    std::shared_ptr<DataManager> dataManager = DelayedSingleton<DataManager>::GetInstance();
    dataManager->SetDeviceSleep(false);
    bool result = workStatus_->IsSAReady();
    EXPECT_TRUE(result);
}

/**
 * @tc.name: ToString_001
 * @tc.desc: Test WorkStatus ToString.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, ToString_001, TestSize.Level1)
{
    workStatus_->conditionStatus_.clear();
    std::shared_ptr<DataManager> dataManager = DelayedSingleton<DataManager>::GetInstance();
    dataManager->SetDeviceSleep(false);
    workStatus_->ToString(WorkCondition::Type::TIMER);
    EXPECT_TRUE(workStatus_->conditionStatus_.empty());
}

/**
 * @tc.name: CheckEarliestStartTime_001
 * @tc.desc: Test WorkStatus CheckEarliestStartTime.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, CheckEarliestStartTime_001, TestSize.Level1)
{
    WorkInfo workInfo;
    WorkStatus workStatus(workInfo, 100);
    auto work = std::move(workStatus.workInfo_);
    EXPECT_FALSE(workStatus.CheckEarliestStartTime());
    work->SetEarliestStartTime(-1);
    workStatus.workInfo_ = work;
    EXPECT_FALSE(workStatus.CheckEarliestStartTime());
    work->SetEarliestStartTime(60 * 1000);
    EXPECT_TRUE(workStatus.CheckEarliestStartTime());
    time_t now;
    time(&now);
    now = static_cast<time_t>(static_cast<int64_t>(now) - 50);
    work->SetEarliestStartTime(10);
    work->createTime_ = static_cast<uint64_t>(now) * 1000;
    EXPECT_FALSE(workStatus.CheckEarliestStartTime());
}

/**
 * @tc.name: IsMinIntervalReady_001
 * @tc.desc: Test IsMinIntervalReady returns false on first run when EarliestStartTime not met.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsMinIntervalReady_001, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9201);
    WorkStatus workStatus(*workInfo, 9201);
    workStatus.workInfo_ = workInfo;
    workStatus.s_uid_last_time_map.erase(9201);
    workInfo->SetEarliestStartTime(60 * 1000);
    EXPECT_FALSE(workStatus.IsMinIntervalReady());
    workStatus.s_uid_last_time_map.erase(9201);
}

/**
 * @tc.name: IsMinIntervalReady_002
 * @tc.desc: Test IsMinIntervalReady returns false when del less than minInterval.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsMinIntervalReady_002, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9202);
    WorkStatus workStatus(*workInfo, 9202);
    workStatus.workInfo_ = workInfo;
    time_t lastTime = workStatus.getOppositeTime();
    workStatus.s_uid_last_time_map[9202] = lastTime;
    workStatus.minInterval_ = TWO_HOUR;
    EXPECT_FALSE(workStatus.IsMinIntervalReady());
    EXPECT_TRUE(workStatus.needRetrigger_);
    workStatus.s_uid_last_time_map.erase(9202);
}

/**
 * @tc.name: IsMinIntervalReady_003
 * @tc.desc: Test IsMinIntervalReady returns true when del greater than or equal to minInterval.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, IsMinIntervalReady_003, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9203);
    WorkStatus workStatus(*workInfo, 9203);
    workStatus.workInfo_ = workInfo;
    workStatus.s_uid_last_time_map[9203] = 0;
    workStatus.minInterval_ = 0;
    EXPECT_TRUE(workStatus.IsMinIntervalReady());
    workStatus.s_uid_last_time_map.erase(9203);
}

/**
 * @tc.name: OnConditionChanged_001
 * @tc.desc: Test OnConditionChanged updates existing condition in map.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, OnConditionChanged_001, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9204);
    workInfo->SetElement("com.test.cond", "CondAbility");
    workInfo->RequestNetworkType(WorkCondition::Network::NETWORK_TYPE_ANY);
    WorkStatus workStatus(*workInfo, 9204);
    workStatus.bundleName_ = "com.test.cond";
    std::shared_ptr<Condition> cond1 = std::make_shared<Condition>();
    cond1->enumVal = WorkCondition::Network::NETWORK_TYPE_WIFI;
    workStatus.conditionMap_.emplace(WorkCondition::Type::NETWORK, cond1);
    std::shared_ptr<Condition> cond2 = std::make_shared<Condition>();
    cond2->enumVal = WorkCondition::Network::NETWORK_TYPE_MOBILE;
    WorkCondition::Type type = WorkCondition::Type::NETWORK;
    std::list<std::string> restrictList = {"com.test.cond"};
    DelayedSingleton<DataManager>::GetInstance()->AddDeviceStandyRestrictlist(restrictList);
    int32_t ret = workStatus.OnConditionChanged(type, cond2);
    EXPECT_EQ(ret, E_GROUP_CHANGE_NOT_MATCH_HAP);
    EXPECT_EQ(workStatus.conditionMap_.at(WorkCondition::Type::NETWORK)->enumVal,
        WorkCondition::Network::NETWORK_TYPE_MOBILE);
    DelayedSingleton<DataManager>::GetInstance()->ClearDeviceStandyRestrictlist();
    workStatus.conditionMap_.clear();
}

/**
 * @tc.name: OnConditionChanged_002
 * @tc.desc: Test OnConditionChanged returns ERR_OK when IsSA and IsSAReady true.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, OnConditionChanged_002, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9205);
    workInfo->SetElement("com.test.sa", "SaAbility");
    workInfo->saId_ = 401;
    WorkStatus workStatus(*workInfo, 9205);
    workStatus.bundleName_ = "com.test.sa";
    workStatus.workInfo_ = workInfo;
    DelayedSingleton<DataManager>::GetInstance()->SetDeviceSleep(false);
    std::shared_ptr<Condition> cond = std::make_shared<Condition>();
    WorkCondition::Type type = WorkCondition::Type::NETWORK;
    int32_t ret = workStatus.OnConditionChanged(type, cond);
    EXPECT_EQ(ret, ERR_OK);
}

/**
 * @tc.name: OnConditionChanged_003
 * @tc.desc: Test OnConditionChanged handles GROUP change matching hap.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, OnConditionChanged_003, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9206);
    workInfo->SetElement("com.test.group", "GroupAbility");
    WorkStatus workStatus(*workInfo, 9206);
    workStatus.bundleName_ = "com.test.group";
    workStatus.userId_ = 100;
    std::shared_ptr<Condition> cond = std::make_shared<Condition>();
    cond->boolVal = true;
    cond->intVal = 100;
    cond->strVal = "com.test.group";
    cond->enumVal = 50;
    WorkCondition::Type type = WorkCondition::Type::GROUP;
    std::list<std::string> restrictList = {"com.test.group"};
    DelayedSingleton<DataManager>::GetInstance()->AddDeviceStandyRestrictlist(restrictList);
    int32_t ret = workStatus.OnConditionChanged(type, cond);
    EXPECT_EQ(ret, E_GROUP_CHANGE_NOT_MATCH_HAP);
    DelayedSingleton<DataManager>::GetInstance()->ClearDeviceStandyRestrictlist();
}

/**
 * @tc.name: OnConditionChanged_004
 * @tc.desc: Test OnConditionChanged handles GROUP change not matching hap.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, OnConditionChanged_004, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9207);
    workInfo->SetElement("com.test.group2", "GroupAbility2");
    WorkStatus workStatus(*workInfo, 9207);
    workStatus.bundleName_ = "com.test.group2";
    workStatus.userId_ = 100;
    std::shared_ptr<Condition> cond = std::make_shared<Condition>();
    cond->boolVal = true;
    cond->intVal = 200;
    cond->strVal = "com.other.group";
    WorkCondition::Type type = WorkCondition::Type::GROUP;
    int32_t ret = workStatus.OnConditionChanged(type, cond);
    EXPECT_EQ(ret, E_GROUP_CHANGE_NOT_MATCH_HAP);
}

/**
 * @tc.name: OnConditionChanged_005
 * @tc.desc: Test OnConditionChanged returns E_GROUP_CHANGE_NOT_MATCH_HAP when not standby exempt.
 * @tc.type: FUNC
 * @tc.require: I95QHG
 */
HWTEST_F(WorkStatusTest, OnConditionChanged_005, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9208);
    workInfo->SetElement("com.test.standby", "StandbyAbility");
    WorkStatus workStatus(*workInfo, 9208);
    workStatus.bundleName_ = "com.test.standby";
    std::list<std::string> restrictList = {"com.test.standby"};
    DelayedSingleton<DataManager>::GetInstance()->AddDeviceStandyRestrictlist(restrictList);
    std::shared_ptr<Condition> cond = std::make_shared<Condition>();
    WorkCondition::Type type = WorkCondition::Type::NETWORK;
    int32_t ret = workStatus.OnConditionChanged(type, cond);
    EXPECT_EQ(ret, E_GROUP_CHANGE_NOT_MATCH_HAP);
    DelayedSingleton<DataManager>::GetInstance()->ClearDeviceStandyRestrictlist();
}

#ifdef DEVICE_USAGE_STATISTICS_ENABLE
/**
 * @tc.name: IsChargingState_001
 * @tc.desc: Test IsChargingState.
 * @tc.type: FUNC
 * @tc.require: ICVNC0
 */
HWTEST_F(WorkStatusTest, IsChargingState_001, TestSize.Level1)
{
    bool isChargingState = workStatus_->IsChargingState();
#ifdef POWERMGR_BATTERY_MANAGER_ENABLE
    auto pluggedType = PowerMgr::BatterySrvClient::GetInstance().GetPluggedType();
    bool expected = pluggedType != PowerMgr::BatteryPluggedType::PLUGGED_TYPE_NONE &&
        pluggedType != PowerMgr::BatteryPluggedType::PLUGGED_TYPE_BUTT;
    EXPECT_EQ(isChargingState, expected);
#else
    EXPECT_FALSE(isChargingState);
#endif
}

/**
 * @tc.name: IsMailApp_001
 * @tc.desc: Test IsMailApp.
 * @tc.type: FUNC
 * @tc.require: ICVNC0
 */
HWTEST_F(WorkStatusTest, IsMailApp_001, TestSize.Level1)
{
    workStatus_->bundleName_ = "test";
    bool isMailApp = workStatus_->IsMailApp();
    EXPECT_FALSE(isMailApp);
}

/**
 * @tc.name: SetMinIntervalWhenCharging_001
 * @tc.desc: 非邮箱充电场景
 * @tc.type: FUNC
 * @tc.require: ICVNC0
 */
HWTEST_F(WorkStatusTest, SetMinIntervalWhenCharging_001, TestSize.Level1)
{
    workStatus_->bundleName_ = "test";
    workStatus_->SetMinIntervalWhenCharging(60);
    EXPECT_EQ(workStatus_->minInterval_, INVALID_VALUE);
    workStatus_->SetMinIntervalWhenCharging(50);
    EXPECT_EQ(workStatus_->minInterval_, FOURTY_EIGHT_HOUR);
    workStatus_->SetMinIntervalWhenCharging(40);
    EXPECT_EQ(workStatus_->minInterval_, TWO_HOUR);
    workStatus_->SetMinIntervalWhenCharging(30);
    EXPECT_EQ(workStatus_->minInterval_, TWO_HOUR);
    workStatus_->SetMinIntervalWhenCharging(20);
    EXPECT_EQ(workStatus_->minInterval_, TWO_HOUR);
    workStatus_->SetMinIntervalWhenCharging(10);
    EXPECT_EQ(workStatus_->minInterval_, TWO_HOUR);
}

/**
 * @tc.name: SetMinIntervalWhenCharging_002
 * @tc.desc: 邮箱充电场景
 * @tc.type: FUNC
 * @tc.require: ICVNC0
 */
HWTEST_F(WorkStatusTest, SetMinIntervalWhenCharging_002, TestSize.Level1)
{
    workStatus_->bundleName_ = MAIL_APP_NAME;
    workStatus_->SetMinIntervalWhenCharging(60);
    EXPECT_EQ(workStatus_->minInterval_, INVALID_VALUE);
    workStatus_->SetMinIntervalWhenCharging(50);
    EXPECT_EQ(workStatus_->minInterval_, FOURTY_EIGHT_HOUR);
    workStatus_->SetMinIntervalWhenCharging(40);
    EXPECT_EQ(workStatus_->minInterval_, TWO_HOUR);
    workStatus_->SetMinIntervalWhenCharging(30);
    EXPECT_EQ(workStatus_->minInterval_, TWO_HOUR);
    workStatus_->SetMinIntervalWhenCharging(20);
    EXPECT_EQ(workStatus_->minInterval_, TWO_HOUR);
}

/**
 * @tc.name: SetMinIntervalWhenNotCharging_001
 * @tc.desc: 邮箱非充电场景
 * @tc.type: FUNC
 * @tc.require: ICVNC0
 */
HWTEST_F(WorkStatusTest, SetMinIntervalWhenNotCharging_001, TestSize.Level1)
{
    workStatus_->bundleName_ = MAIL_APP_NAME;
    workStatus_->SetMinIntervalWhenNotCharging(60);
    EXPECT_EQ(workStatus_->minInterval_, INVALID_VALUE);
}

/**
 * @tc.name: SetMinIntervalWhenNotCharging_002
 * @tc.desc: 非邮箱非充电场景
 * @tc.type: FUNC
 * @tc.require: ICVNC0
 */
HWTEST_F(WorkStatusTest, SetMinIntervalWhenNotCharging_002, TestSize.Level1)
{
    workStatus_->bundleName_ = "test";
    workStatus_->SetMinIntervalWhenNotCharging(60);
    EXPECT_EQ(workStatus_->minInterval_, INVALID_VALUE);
}
#endif

/**
 * @tc.name: IsDebugTask_001
 * @tc.desc: Test WorkStatus IsDebugTask.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkStatusTest, IsDebugTask_001, TestSize.Level1)
{
    EXPECT_FALSE(workStatus_->IsDebugTask());
    workStatus_->SetDebugTask(true);
    EXPECT_TRUE(workStatus_->IsDebugTask());
}

// ======================== GetDumpAppGroup Tests ========================

/**
 * @tc.name: GetDumpAppGroup_001
 * @tc.desc: Test GetDumpAppGroup with non-existent uid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkStatusTest, GetDumpAppGroup_001, TestSize.Level1)
{
    int32_t uid = 999;
    EXPECT_EQ(WorkStatus::GetDumpAppGroup(uid), INVALID_VALUE);
}

/**
 * @tc.name: GetDumpAppGroup_002
 * @tc.desc: Test GetDumpAppGroup after AddDumpAppGroup.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkStatusTest, GetDumpAppGroup_002, TestSize.Level1)
{
    int32_t uid = 100;
    WorkStatus::AddDumpAppGroup(uid, 10);
    EXPECT_EQ(WorkStatus::GetDumpAppGroup(uid), 10);
    WorkStatus::ClearDumpAppGroup(uid);
}

// ======================== ClearDumpAppGroup Tests ========================

/**
 * @tc.name: ClearDumpAppGroup_001
 * @tc.desc: Test ClearDumpAppGroup removes the entry.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkStatusTest, ClearDumpAppGroup_001, TestSize.Level1)
{
    int32_t uid = 200;
    WorkStatus::AddDumpAppGroup(uid, 20);
    EXPECT_EQ(WorkStatus::GetDumpAppGroup(uid), 20);
    WorkStatus::ClearDumpAppGroup(uid);
    EXPECT_EQ(WorkStatus::GetDumpAppGroup(uid), INVALID_VALUE);
}

/**
 * @tc.name: ClearDumpAppGroup_002
 * @tc.desc: Test ClearDumpAppGroup on non-existent uid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkStatusTest, ClearDumpAppGroup_002, TestSize.Level1)
{
    int32_t uid = 888;
    WorkStatus::ClearDumpAppGroup(uid);
    EXPECT_EQ(WorkStatus::GetDumpAppGroup(uid), INVALID_VALUE);
}

// ======================== AddDumpAppGroup Tests ========================

/**
 * @tc.name: AddDumpAppGroup_001
 * @tc.desc: Test AddDumpAppGroup adds new entry.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkStatusTest, AddDumpAppGroup_001, TestSize.Level1)
{
    int32_t uid = 300;
    WorkStatus::ClearDumpAppGroup(uid);
    WorkStatus::AddDumpAppGroup(uid, 10);
    EXPECT_EQ(WorkStatus::GetDumpAppGroup(uid), 10);
    WorkStatus::ClearDumpAppGroup(uid);
}

/**
 * @tc.name: AddDumpAppGroup_002
 * @tc.desc: Test AddDumpAppGroup updates existing entry.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkStatusTest, AddDumpAppGroup_002, TestSize.Level1)
{
    int32_t uid = 400;
    WorkStatus::AddDumpAppGroup(uid, 10);
    EXPECT_EQ(WorkStatus::GetDumpAppGroup(uid), 10);
    WorkStatus::AddDumpAppGroup(uid, 20);
    EXPECT_EQ(WorkStatus::GetDumpAppGroup(uid), 20);
    WorkStatus::ClearDumpAppGroup(uid);
}

/**
 * @tc.name: AddDumpAppGroup_003
 * @tc.desc: Test AddDumpAppGroup with multiple uids.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkStatusTest, AddDumpAppGroup_003, TestSize.Level1)
{
    int32_t uid1 = 500;
    int32_t uid2 = 600;
    WorkStatus::AddDumpAppGroup(uid1, 10);
    WorkStatus::AddDumpAppGroup(uid2, 20);
    EXPECT_EQ(WorkStatus::GetDumpAppGroup(uid1), 10);
    EXPECT_EQ(WorkStatus::GetDumpAppGroup(uid2), 20);
    WorkStatus::ClearDumpAppGroup(uid1);
    WorkStatus::ClearDumpAppGroup(uid2);
}

// ======================== HandleMinInterval Tests ========================

/**
 * @tc.name: HandleMinInterval_001
 * @tc.desc: Test HandleMinInterval when no exec frequency is set.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkStatusTest, HandleMinInterval_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->ClearExecFrequency();
    int32_t uid = 100;
    auto result = service->GetExecFrequency(uid);
    EXPECT_EQ(result, INVALID_VALUE);

    WorkInfo workInfo = WorkInfo();
    workInfo.SetWorkId(1);
    workInfo.RefreshUid(uid);
    std::shared_ptr<WorkStatus> workStatus = std::make_shared<WorkStatus>(workInfo, uid);

    int64_t interval = 30 * 60 * 1000;
    int32_t group = 10;
    int64_t resultInterval = workStatus->HandleMinInterval(interval, group);
    EXPECT_EQ(resultInterval, interval);
    service->ClearExecFrequency();
}

/**
 * @tc.name: HandleMinInterval_002
 * @tc.desc: Test HandleMinInterval when exec frequency is set and interval is larger than exec frequency.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkStatusTest, HandleMinInterval_002, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->ClearExecFrequency();
    int32_t uid = 100;
    FrequencyInfo freqInfo = FrequencyInfo();
    freqInfo.SetWorkId(1);
    freqInfo.SetUid(uid);
    freqInfo.SetInterval(86400000);
    service->SetExecFrequencyInner(1001, freqInfo);

    auto result = service->GetExecFrequency(uid);
    EXPECT_NE(result, INVALID_VALUE);

    WorkInfo workInfo = WorkInfo();
    workInfo.SetWorkId(1);
    workInfo.RefreshUid(uid);
    std::shared_ptr<WorkStatus> workStatus = std::make_shared<WorkStatus>(workInfo, uid);

    int64_t interval = 7 * 24 * 60 * 60 * 1000;
    int32_t group = 10;
    int64_t resultInterval = workStatus->HandleMinInterval(interval, group);
    EXPECT_EQ(resultInterval, 86400000);
    service->ClearExecFrequency();
}

/**
 * @tc.name: HandleMinInterval_003
 * @tc.desc: Test HandleMinInterval when exec frequency is set and group is > 40 (group check removed).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkStatusTest, HandleMinInterval_003, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->ClearExecFrequency();
    int32_t uid = 100;
    FrequencyInfo freqInfo = FrequencyInfo();
    freqInfo.SetWorkId(1);
    freqInfo.SetUid(uid);
    freqInfo.SetInterval(86400000);
    service->SetExecFrequencyInner(1001, freqInfo);

    WorkInfo workInfo = WorkInfo();
    workInfo.SetWorkId(1);
    workInfo.RefreshUid(uid);
    std::shared_ptr<WorkStatus> workStatus = std::make_shared<WorkStatus>(workInfo, uid);

    int64_t interval = 30 * 60 * 1000;
    int32_t group = 50;
    int64_t resultInterval = workStatus->HandleMinInterval(interval, group);
    EXPECT_EQ(resultInterval, interval);
    service->ClearExecFrequency();
}

/**
 * @tc.name: HandleMinInterval_004
 * @tc.desc: Test HandleMinInterval when interval is negative (returns exec frequency).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkStatusTest, HandleMinInterval_004, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->ClearExecFrequency();
    int32_t uid = 100;
    FrequencyInfo freqInfo = FrequencyInfo();
    freqInfo.SetWorkId(1);
    freqInfo.SetUid(uid);
    freqInfo.SetInterval(86400000);
    service->SetExecFrequencyInner(1001, freqInfo);

    WorkInfo workInfo = WorkInfo();
    workInfo.SetWorkId(1);
    workInfo.RefreshUid(uid);
    std::shared_ptr<WorkStatus> workStatus = std::make_shared<WorkStatus>(workInfo, uid);

    int64_t interval = -1;
    int32_t group = 10;
    int64_t resultInterval = workStatus->HandleMinInterval(interval, group);
    EXPECT_EQ(resultInterval, 86400000);
    service->ClearExecFrequency();
}

/**
 * @tc.name: HandleMinInterval_005
 * @tc.desc: Test HandleMinInterval when interval is negative and no exec frequency is set.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkStatusTest, HandleMinInterval_005, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->ClearExecFrequency();
    int32_t uid = 100;

    WorkInfo workInfo = WorkInfo();
    workInfo.SetWorkId(1);
    workInfo.RefreshUid(uid);
    std::shared_ptr<WorkStatus> workStatus = std::make_shared<WorkStatus>(workInfo, uid);

    int64_t interval = -1;
    int32_t group = 10;
    int64_t resultInterval = workStatus->HandleMinInterval(interval, group);
    EXPECT_EQ(resultInterval, -1);
    service->ClearExecFrequency();
}

/**
 * @tc.name: HasTimeout_001
 * @tc.desc: Test HasTimeout returns false when not running.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, HasTimeout_001, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9001);
    workInfo->SetElement("com.test.timeout", "TimeoutAbility");
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9001);
    workStatus->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    EXPECT_FALSE(workStatus->HasTimeout());
}

/**
 * @tc.name: SetTimeout_IsTimeout_001
 * @tc.desc: Test SetTimeout and IsTimeout.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, SetTimeout_IsTimeout_001, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9003);
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9003);
    workStatus->SetTimeout(true);
    EXPECT_TRUE(workStatus->IsTimeout());
    workStatus->SetTimeout(false);
    EXPECT_FALSE(workStatus->IsTimeout());
}

/**
 * @tc.name: PauseRunning_001
 * @tc.desc: Test PauseRunning with valid watchdog time returns remaining time.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, PauseRunning_001, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9004);
    workInfo->SetElement("com.test.pause", "PauseAbility");
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9004);
    workStatus->MarkStatus(WorkStatus::Status::RUNNING);
    uint64_t startTime = WorkSchedUtils::GetCurrentTimeMs();
    workStatus->SetWorkStartTime(startTime);
    workStatus->SetWorkWatchDogTime(120000);
    uint64_t ret = workStatus->PauseRunning(startTime + 30000);
    EXPECT_EQ(ret, 90000);
    EXPECT_TRUE(workStatus->IsPaused());
}

/**
 * @tc.name: PauseRunning_002
 * @tc.desc: Test PauseRunning with runningTime exceeding watchdog resets to 0.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, PauseRunning_002, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9005);
    workInfo->SetElement("com.test.pause2", "PauseAbility2");
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9005);
    workStatus->MarkStatus(WorkStatus::Status::RUNNING);
    uint64_t startTime = 1000;
    workStatus->SetWorkStartTime(startTime);
    workStatus->SetWorkWatchDogTime(5000);
    uint64_t ret = workStatus->PauseRunning(startTime + 200000);
    EXPECT_EQ(ret, 0);
}

/**
 * @tc.name: InitRunningFields_001
 * @tc.desc: Test InitRunningFields sets workStartTime and workWatchDogTime.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, InitRunningFields_001, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9008);
    workInfo->SetElement("com.test.initrunning", "InitRunningAbility");
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9008);
    uint64_t startTime = WorkSchedUtils::GetCurrentTimeMs();
    uint64_t watchdogTime = 180000;
    workStatus->InitRunningFields(startTime, watchdogTime);
    EXPECT_EQ(workStatus->GetWorkStartTime(), startTime);
    EXPECT_EQ(workStatus->GetWorkWatchDogTime(), watchdogTime);
}

/**
 * @tc.name: AddDuration_001
 * @tc.desc: Test AddDuration accumulates delta into duration.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, AddDuration_001, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9009);
    workInfo->SetElement("com.test.addduration", "AddDurationAbility");
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9009);
    uint64_t baseDuration = 1000;
    workStatus->SetDuration(baseDuration);
    uint64_t delta = 2500;
    workStatus->AddDuration(delta);
    EXPECT_EQ(workStatus->GetDuration(), baseDuration + delta);
}

/**
 * @tc.name: IsSpecial_001
 * @tc.desc: Test IsSpecial returns false when extras is not set.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, IsSpecial_001, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9010);
    workInfo->SetElement("com.test.isspecial", "IsSpecialAbility");
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9010);
    EXPECT_FALSE(workStatus->IsSpecial());
}

/**
 * @tc.name: IsSpecial_002
 * @tc.desc: Test IsSpecial returns true when EXECUTE_IMMEDIATE is "false".
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, IsSpecial_002, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9011);
    workInfo->SetElement("com.test.isspecial2", "IsSpecialAbility2");
    AAFwk::WantParams extras;
    extras.SetParam(EXECUTE_IMMEDIATE, AAFwk::String::Box("false"));
    workInfo->RequestExtras(extras);
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9011);
    EXPECT_TRUE(workStatus->IsSpecial());
}

/**
 * @tc.name: IsSpecial_003
 * @tc.desc: Test IsSpecial returns false when EXECUTE_IMMEDIATE is "true".
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, IsSpecial_003, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9012);
    workInfo->SetElement("com.test.isspecial3", "IsSpecialAbility3");
    AAFwk::WantParams extras;
    extras.SetParam(EXECUTE_IMMEDIATE, AAFwk::String::Box("true"));
    workInfo->RequestExtras(extras);
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9012);
    EXPECT_FALSE(workStatus->IsSpecial());
}

/**
 * @tc.name: IsSpecial_004
 * @tc.desc: Test IsSpecial returns false when extras has no EXECUTE_IMMEDIATE key.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, IsSpecial_004, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9013);
    workInfo->SetElement("com.test.isspecial4", "IsSpecialAbility4");
    AAFwk::WantParams extras;
    extras.SetParam("otherKey", AAFwk::String::Box("value"));
    workInfo->RequestExtras(extras);
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9013);
    EXPECT_FALSE(workStatus->IsSpecial());
}

/**
 * @tc.name: IsNeedDiscreteScheduled_001
 * @tc.desc: Test IsNeedDiscreteScheduled returns false when not system app.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, IsNeedDiscreteScheduled_001, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9006);
    workInfo->SetElement("com.test.discrete", "DiscreteAbility");
    workInfo->RequestNetworkType(WorkCondition::Network::NETWORK_TYPE_ANY);
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9006);
    EXPECT_FALSE(workStatus->IsNeedDiscreteScheduled());
}

/**
 * @tc.name: IsNeedDiscreteScheduled_002
 * @tc.desc: Test IsNeedDiscreteScheduled returns false when no NETWORK condition.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, IsNeedDiscreteScheduled_002, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9007);
    workInfo->SetElement("com.test.discrete2", "DiscreteAbility2");
    workInfo->SetCallBySystemApp(true);
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9007);
    EXPECT_FALSE(workStatus->IsNeedDiscreteScheduled());
}

/**
 * @tc.name: StartHighPerfTimer_001
 * @tc.desc: Test StartHighPerfTimer when isPerformanceSensitive is false.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, StartHighPerfTimer_001, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9101);
    workInfo->SetElement("com.test.highperf", "HighPerfAbility");
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9101);
    WorkStatus::highPerfState_.startTime = 0;
    workStatus->StartHighPerfTimer();
    EXPECT_EQ(WorkStatus::highPerfState_.startTime, 0);
}


/**
 * @tc.name: StartHighPerfTimer_002
 * @tc.desc: Test StartHighPerfTimer when isPerformanceSensitive is true and startTime is 0.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, StartHighPerfTimer_002, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9102);
    workInfo->SetElement("com.test.highperf", "HighPerfAbility");
    workInfo->RequestPerformanceSensitive(true);
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9102);
    WorkStatus::highPerfState_.startTime = 0;
    g_mockCurrentTimeEnabled = true;
    g_mockCurrentTimeMs = 1700000000789u;
    workStatus->StartHighPerfTimer();
    EXPECT_EQ(WorkStatus::highPerfState_.startTime, 1700000000789u);
    g_mockCurrentTimeEnabled = false;
    WorkStatus::highPerfState_.startTime = 0;
}


/**
 * @tc.name: StartHighPerfTimer_003
 * @tc.desc: Test StartHighPerfTimer returns early when startTime is not 0.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, StartHighPerfTimer_003, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9103);
    workInfo->SetElement("com.test.highperf", "HighPerfAbility");
    workInfo->RequestPerformanceSensitive(true);
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9103);
    uint64_t presetStartTime = 123456;
    WorkStatus::highPerfState_.startTime = presetStartTime;
    workStatus->StartHighPerfTimer();
    EXPECT_EQ(WorkStatus::highPerfState_.startTime, presetStartTime);
}


/**
 * @tc.name: StopHighPerfTimer_002
 * @tc.desc: Test StopHighPerfTimer resets duration when not same day.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, StopHighPerfTimer_002, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9106);
    workInfo->SetElement("com.test.highperf", "HighPerfAbility");
    workInfo->RequestPerformanceSensitive(true);
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9106);
    uint64_t presetDuration = 5000;
    WorkStatus::SetHighPerfDuration(presetDuration);
    WorkStatus::highPerfState_.lastEndTime = 0;
    workStatus->workStartTime_ = WorkSchedUtils::GetCurrentTimeMs() - 3000;

    std::vector<std::shared_ptr<WorkStatus>> runningWorks;
    runningWorks.push_back(workStatus);
    workStatus->StopHighPerfTimer(runningWorks);
    EXPECT_NE(WorkStatus::GetHighPerfDuration(), presetDuration);
    EXPECT_EQ(WorkStatus::highPerfState_.startTime, 0);
}

/**
 * @tc.name: IsPerformanceSensitiveReady_001
 * @tc.desc: Test IsPerformanceSensitiveReady when highPerfDuration exceeds limit.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, IsPerformanceSensitiveReady_001, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9107);
    workInfo->SetElement("com.test.highperf", "HighPerfAbility");
    workInfo->RequestPerformanceSensitive(true);
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9107);
    WorkStatus::SetHighPerfDuration(MAX_HIGH_PERF_DURATION + 1);
    EXPECT_TRUE(workStatus->IsPerformanceSensitiveReady());
}

/**
 * @tc.name: IsPerformanceSensitiveReady_002
 * @tc.desc: Test IsPerformanceSensitiveReady when duration within limit and no last time.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, IsPerformanceSensitiveReady_002, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9108);
    workInfo->SetElement("com.test.highperf", "HighPerfAbility");
    workInfo->RequestPerformanceSensitive(true);
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9108);
    WorkStatus::SetHighPerfDuration(0);
    WorkStatus::ClearUidLastTimeMap(9108);
    EXPECT_TRUE(workStatus->IsPerformanceSensitiveReady());
}

/**
 * @tc.name: HighPerfStaticMembers_001
 * @tc.desc: Test Get/Set for highPerfStartTime, highPerfDuration, lastHighPerfEndTime.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, HighPerfStaticMembers_001, TestSize.Level1)
{
    uint64_t time = 123456;
    WorkStatus::highPerfState_.startTime = time;
    EXPECT_EQ(WorkStatus::highPerfState_.startTime, time);

    uint64_t duration = 60000;
    WorkStatus::SetHighPerfDuration(duration);
    EXPECT_EQ(WorkStatus::GetHighPerfDuration(), duration);

    uint64_t endTime = 999999;
    WorkStatus::highPerfState_.lastEndTime = endTime;
    EXPECT_EQ(WorkStatus::GetLastHighPerfEndTime(), endTime);
}

/**
 * @tc.name: IsSameDay_001
 * @tc.desc: Test IsSameDay returns true for same timestamp.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, IsSameDay_001, TestSize.Level1)
{
    uint64_t time = WorkSchedUtils::GetCurrentTimeMs();
    EXPECT_TRUE(WorkStatus::IsSameDay(time, time));
}

/**
 * @tc.name: IsSameDay_002
 * @tc.desc: Test IsSameDay returns false for far apart timestamps.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, IsSameDay_002, TestSize.Level1)
{
    uint64_t currentTime = WorkSchedUtils::GetCurrentTimeMs();
    uint64_t twoDaysAgo = currentTime - 2 * ONE_DAY_MS;
    EXPECT_FALSE(WorkStatus::IsSameDay(currentTime, twoDaysAgo));
}

/**
 * @tc.name: IsPerformanceSensitiveReady_003
 * @tc.desc: Test IsPerformanceSensitiveReady clears duration when not same day.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, IsPerformanceSensitiveReady_003, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9109);
    workInfo->SetElement("com.test.highperf", "HighPerfAbility");
    workInfo->RequestPerformanceSensitive(true);
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9109);
    WorkStatus::SetHighPerfDuration(MAX_HIGH_PERF_DURATION + 1);
    WorkStatus::highPerfState_.lastEndTime = 0;
    WorkStatus::ClearUidLastTimeMap(9109);
    EXPECT_TRUE(workStatus->IsPerformanceSensitiveReady());
    EXPECT_EQ(WorkStatus::GetHighPerfDuration(), 0);
    WorkStatus::SetHighPerfDuration(0);
    WorkStatus::highPerfState_.lastEndTime = 0;
}

/**
 * @tc.name: IsPerformanceSensitiveReady_004
 * @tc.desc: Test IsPerformanceSensitiveReady returns false when highPerfDuration exceeds limit on same day.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, IsPerformanceSensitiveReady_004, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9110);
    workInfo->SetElement("com.test.highperf", "HighPerfAbility");
    workInfo->RequestPerformanceSensitive(true);
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9110);
    WorkStatus::SetHighPerfDuration(MAX_HIGH_PERF_DURATION);
    WorkStatus::highPerfState_.lastEndTime = WorkSchedUtils::GetCurrentTimeMs();
    EXPECT_FALSE(workStatus->IsPerformanceSensitiveReady());
    WorkStatus::SetHighPerfDuration(0);
    WorkStatus::highPerfState_.lastEndTime = 0;
    WorkStatus::ClearUidLastTimeMap(9110);
}

/**
 * @tc.name: IsPerformanceSensitiveReady_005
 * @tc.desc: Test IsPerformanceSensitiveReady returns false when last time within one day.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, IsPerformanceSensitiveReady_005, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9111);
    workInfo->SetElement("com.test.highperf", "HighPerfAbility");
    workInfo->RequestPerformanceSensitive(true);
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9111);
    WorkStatus::SetHighPerfDuration(0);
    WorkStatus::highPerfState_.lastEndTime = WorkSchedUtils::GetCurrentTimeMs();
    time_t lastTime = workStatus->getOppositeTime();
    WorkStatus::performanceSensitiveLastTimeMap_[9111] = lastTime;
    EXPECT_FALSE(workStatus->IsPerformanceSensitiveReady());
    EXPECT_TRUE(workStatus->needRetrigger_);
    WorkStatus::SetHighPerfDuration(0);
    WorkStatus::highPerfState_.lastEndTime = 0;
    WorkStatus::ClearUidLastTimeMap(9111);
}

/**
 * @tc.name: IsPerformanceSensitiveReady_006
 * @tc.desc: Test IsPerformanceSensitiveReady returns true when last time older than one day.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, IsPerformanceSensitiveReady_006, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9112);
    workInfo->SetElement("com.test.highperf", "HighPerfAbility");
    workInfo->RequestPerformanceSensitive(true);
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9112);
    WorkStatus::SetHighPerfDuration(0);
    WorkStatus::highPerfState_.lastEndTime = WorkSchedUtils::GetCurrentTimeMs();
    time_t lastTime = workStatus->getOppositeTime() - 2 * ONE_DAY_MS;
    WorkStatus::performanceSensitiveLastTimeMap_[9112] = lastTime;
    EXPECT_TRUE(workStatus->IsPerformanceSensitiveReady());
    WorkStatus::SetHighPerfDuration(0);
    WorkStatus::highPerfState_.lastEndTime = 0;
    WorkStatus::ClearUidLastTimeMap(9112);
}

/**
 * @tc.name: StopHighPerfTimer_005
 * @tc.desc: Test StopHighPerfTimer resets duration when not same day.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, StopHighPerfTimer_005, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9111);
    workInfo->SetElement("com.test.highperf", "HighPerfAbility");
    workInfo->RequestPerformanceSensitive(true);
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9111);
    workStatus->workStartTime_ = WorkSchedUtils::GetCurrentTimeMs() - 3000;

    uint64_t presetDuration = 5000;
    WorkStatus::SetHighPerfDuration(presetDuration);
    WorkStatus::highPerfState_.lastEndTime = 0;
    std::vector<std::shared_ptr<WorkStatus>> runningWorks;
    runningWorks.push_back(workStatus);
    workStatus->StopHighPerfTimer(runningWorks);
    uint64_t actualDuration = WorkStatus::GetHighPerfDuration();
    EXPECT_GE(actualDuration, 2500);
    EXPECT_LE(actualDuration, 5000);
    EXPECT_EQ(WorkStatus::highPerfState_.startTime, 0);
}

/**
 * @tc.name: GetOppositeTime_001
 * @tc.desc: Test getOppositeTime returns walltime when dumpAppGroup is set.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, GetOppositeTime_001, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9120);
    workInfo->SetElement("com.test.oppotime", "OppoTimeAbility");
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9120);
    g_mockTimeServiceEnabled = true;
    g_mockWallTimeMs = 1700000000123;
    g_mockBootTimeMs = 1600000000456;
    WorkStatus::AddDumpAppGroup(9120, 10);
    time_t result = workStatus->getOppositeTime();
    EXPECT_EQ(result, static_cast<time_t>(1700000000123));
    WorkStatus::ClearDumpAppGroup(9120);
    g_mockTimeServiceEnabled = false;
}

/**
 * @tc.name: GetOppositeTime_002
 * @tc.desc: Test getOppositeTime returns boottime when dumpAppGroup not set.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkStatusTest, GetOppositeTime_002, TestSize.Level1)
{
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(9121);
    workInfo->SetElement("com.test.oppotime2", "OppoTimeAbility2");
    auto workStatus = std::make_shared<WorkStatus>(*workInfo, 9121);
    g_mockTimeServiceEnabled = true;
    g_mockWallTimeMs = 1700000000123;
    g_mockBootTimeMs = 1600000000456;
    WorkStatus::ClearDumpAppGroup(9121);
    time_t result = workStatus->getOppositeTime();
    EXPECT_EQ(result, static_cast<time_t>(1600000000456));
    g_mockTimeServiceEnabled = false;
}
}
}