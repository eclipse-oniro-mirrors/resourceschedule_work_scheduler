/*
 * Copyright (c) 2023-2026 Huawei Device Co., Ltd.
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
#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>
#include <gtest/gtest.h>
#include "timer.h"
#include "work_scheduler_service.h"
#include "work_status.h"
#include "work_bundle_group_change_callback.h"
#include "work_scheduler_connection.h"
#include "work_queue_event_handler.h"
#include "work_event_handler.h"
#include "conditions/battery_level_listener.h"
#include "common_event_manager.h"
#include "common_event_support.h"
#include "work_sched_data_manager.h"
#include "battery_info.h"
#include "conditions/battery_status_listener.h"
#include "conditions/charger_listener.h"
#include "event_publisher.h"
#include "accesstoken_kit.h"
#include "token_setproc.h"

#ifdef DEVICE_USAGE_STATISTICS_ENABLE
#include "bundle_active_client.h"
#endif
#ifdef DEVICE_STANDBY_ENABLE
#include "standby_service_client.h"
#include "allow_type.h"
#include "work_standby_state_change_callback.h"
#endif
#ifdef RESOURCESCHEDULE_BGTASKMGR_ENABLE
#include "scheduler_bg_task_subscriber.h"
#include "background_task_mgr_helper.h"
#include "resource_type.h"
#endif
#include "work_sched_errors.h"
#include "work_sched_hilog.h"
#include "work_policy_manager.h"
#include "work_queue_manager.h"
#include "sa_work_intf_manager.h"
#include "work_conn_manager.h"
#include "background_loader_task_info.h"
#include "work_sched_constants.h"
#include "work_sched_utils.h"
#include "frequency_info.h"
#include "ipc_skeleton.h"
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

#ifdef DEVICE_STANDBY_ENABLE
namespace OHOS {
namespace DevStandbyMgr {
ErrCode StandbyServiceClient::SubscribeStandbyCallback(const sptr<IStandbyServiceSubscriber>& subscriber)
{
    return ERR_OK;
}
}
}
#endif

#ifdef RESOURCESCHEDULE_BGTASKMGR_ENABLE
namespace OHOS {
namespace BackgroundTaskMgr {
ErrCode BackgroundTaskMgrHelper::SubscribeBackgroundTask(const BackgroundTaskSubscriber &subscriber)
{
    return ERR_OK;
}

ErrCode BackgroundTaskMgrHelper::GetEfficiencyResourcesInfos(
    std::vector<std::shared_ptr<ResourceCallbackInfo>> &appList,
    std::vector<std::shared_ptr<ResourceCallbackInfo>> &procList)
{
    int32_t uid = 1000;
    std::shared_ptr<ResourceCallbackInfo> info = std::make_shared<ResourceCallbackInfo>(
        uid, 0, ResourceType::WORK_SCHEDULER, "com.test.bundle");
    appList.emplace_back(info);
    return ERR_OK;
}
}
}
#endif

#ifdef DEVICE_USAGE_STATISTICS_ENABLE
namespace OHOS {
namespace DeviceUsageStats {
ErrCode BundleActiveClient::RegisterAppGroupCallBack(const sptr<IAppGroupCallback> &observer)
{
    return ERR_OK;
}
}
}
#endif

void OHOS::RefBase::DecStrongRef(void const* obj) {}

namespace OHOS {
namespace WorkScheduler {
namespace {
    static const std::string PUSH_SERVICE_NAME = "push_manager_service";
    static const std::string BGTASK_SERVICE_NAME = "resource_schedule_service";
    const int32_t TEST_UID = 40000;
    bool g_isNativeToken = false;
}

bool WorkSchedulerService::GetUidByBundleName(const std::string &bundleName, int32_t &uid)
{
    uid = TEST_UID;
    return true;
}

bool WorkSchedulerService::CheckProcessName()
{
    return g_isNativeToken;
}

bool WorkSchedulerService::CheckCallingServiceName()
{
    return g_isNativeToken;
}

class MockStopWorkConnManager : public WorkConnManager {
public:
    bool StopWork(std::shared_ptr<WorkStatus> workStatus, bool isTimeOut) override
    {
        return true;
    }
};

using namespace testing::ext;
namespace {
static int32_t g_deepIdleConditionCallCount = 0;
static WorkCondition::Type g_deepIdleConditionType = WorkCondition::Type::UNKNOWN;
static std::shared_ptr<Condition> g_deepIdleCondition = nullptr;

static void CaptureDeepIdleCondition(WorkCondition::Type type, const std::shared_ptr<Condition> condition)
{
    g_deepIdleConditionCallCount++;
    g_deepIdleConditionType = type;
    g_deepIdleCondition = condition;
}
}

class WorkSchedulerServiceTest : public testing::Test {
public:
    static void SetUpTestCase() {}
    static void TearDownTestCase() {}
    void SetUp()
    {
        g_isNativeToken = false;
        auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
        if (service != nullptr) {
            if (service->handler_ == nullptr) {
                if (!service->eventRunner_) {
                    service->eventRunner_ = AppExecFwk::EventRunner::Create(
                        "WorkSchedulerService", AppExecFwk::ThreadMode::FFRT);
                }
                if (service->eventRunner_ != nullptr) {
                    service->handler_ = std::make_shared<WorkEventHandler>(
                        service->eventRunner_, service);
                }
            }
            if (service->workPolicyManager_ == nullptr) {
                service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
            }
            if (service->workPolicyManager_->workConnManager_ == nullptr) {
                service->workPolicyManager_->workConnManager_ = std::make_shared<WorkConnManager>();
            }
            if (service->workQueueManager_ == nullptr) {
                service->workQueueManager_ = std::make_shared<WorkQueueManager>(service);
            }
        }
    }
    void TearDown()
    {
        auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
        if (service != nullptr) {
            service->handler_.reset();
            service->eventRunner_.reset();
        }
    }
    static std::shared_ptr<WorkSchedulerService> workSchedulerService_;
};

void GetNativeToken(const std::string &name)
{
    g_isNativeToken = true;
    auto tokenId = Security::AccessToken::AccessTokenKit::GetNativeTokenId(name);
    if (tokenId != Security::AccessToken::INVALID_TOKENID) {
        SetSelfTokenID(tokenId);
    }
}

std::shared_ptr<WorkSchedulerService> WorkSchedulerServiceTest::workSchedulerService_ =
    DelayedSingleton<WorkSchedulerService>::GetInstance();

class MyWorkSchedulerService : public WorkSchedServiceStub {
    int32_t StartWork(const WorkInfo& workInfo) { return 0; }
    int32_t StopWork(const WorkInfo& workInfo) { return 0; }
    int32_t StopAndCancelWork(const WorkInfo& workInfo)  { return 0; }
    int32_t StopAndClearWorks() { return 0; }
    int32_t IsLastWorkTimeout(int32_t workId, bool &result) { return 0; }
    int32_t ObtainAllWorks(std::vector<WorkInfo>& workInfos) { return 0; }
    int32_t ObtainWorksByUidAndWorkIdForInner(int32_t uid, std::vector<WorkInfo>& workInfos,
        int32_t workId) { return 0; }
    int32_t GetWorkStatus(int32_t workId, WorkInfo& workInfo) { return 0; }
    int32_t GetAllRunningWorks(std::vector<WorkInfo>& workInfos) { return 0; }
    int32_t PauseRunningWorks(int32_t uid) {return 0; }
    int32_t ResumePausedWorks(int32_t uid) {return 0; }
    int32_t SetWorkSchedulerConfig(const std::string &configData, int32_t sourceType) { return 0; }
    int32_t StartWorkForSA(const SaWorkInfo& workInfo) { return 0; }
    int32_t StopWorkForSA(const SaWorkInfo& workInfo, bool needCancel, bool workDone) { return 0; }
    int32_t StartWorkForInner(const WorkInfo& workInfo) { return 0; }
    int32_t StopWorkForInner(const WorkInfo& workInfo, bool needCancel) { return 0; }
    int32_t RegisterTask(const BackgroundLoaderTaskInfo& taskInfo)  { return 0; }
    int32_t UnregisterTask(const BackgroundLoaderTaskInfo& taskInfo)  { return 0; }
    int32_t FinishTask(const BackgroundLoaderTaskInfo& taskInfo) { return 0; }
    int32_t GetTaskInfo(int32_t taskId, BackgroundLoaderTaskInfo& taskInfo)  { return 0; }
    int32_t SetExecFrequency(const FrequencyInfo& frequencyInfo) { return 0; }
    int32_t ResetExecFrequency(const int32_t uid) { return 0; }
};
/**
 * @tc.name: startWork_001
 * @tc.desc: Test WorkSchedulerService startWork.
 * @tc.type: FUNC
 * @tc.require: I8F08T
 */
HWTEST_F(WorkSchedulerServiceTest, startWork_001, TestSize.Level0)
{
    int32_t ret;

    workSchedulerService_->ready_ = false;
    WorkInfo workinfo = WorkInfo();
    ret = workSchedulerService_->StartWork(workinfo);
    EXPECT_EQ(ret, E_SERVICE_NOT_READY);

    workSchedulerService_->ready_ = true;
    ret = workSchedulerService_->StartWork(workinfo);
    EXPECT_EQ(ret, E_CHECK_WORKINFO_FAILED);

    workSchedulerService_->checkBundle_ = false;
    ret = workSchedulerService_->StartWork(workinfo);
    EXPECT_EQ(ret, E_REPEAT_CYCLE_TIME_ERR);

    workinfo.RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_LOW_OR_OKAY);
    ret = workSchedulerService_->StartWork(workinfo);
    EXPECT_EQ(ret, 0);
    ret = workSchedulerService_->StartWork(workinfo);
    EXPECT_EQ(ret, E_ADD_REPEAT_WORK_ERR);
}

/**
 * @tc.name: stopWork_001
 * @tc.desc: Test WorkSchedulerService stopWork.
 * @tc.type: FUNC
 * @tc.require: I8F08T
 */
HWTEST_F(WorkSchedulerServiceTest, stopWork_001, TestSize.Level0)
{
    int32_t ret;

    WS_HILOGI("WorkSchedulerServiceTest.stopWork_001 begin");
    workSchedulerService_->ready_ = false;
    workSchedulerService_->checkBundle_ = true;
    WorkInfo workinfo = WorkInfo();
    ret = workSchedulerService_->StopWork(workinfo);
    EXPECT_EQ(ret, E_SERVICE_NOT_READY);

    workSchedulerService_->ready_ = true;
    ret = workSchedulerService_->StopWork(workinfo);
    EXPECT_EQ(ret, E_CHECK_WORKINFO_FAILED);

    workSchedulerService_->checkBundle_ = false;
    ret = workSchedulerService_->StopWork(workinfo);
    EXPECT_EQ(ret, 0);
    WS_HILOGI("WorkSchedulerServiceTest.stopWork_001 end");
}

/**
 * @tc.name: StopAndCancelWork_001
 * @tc.desc: Test WorkSchedulerService StopAndCancelWork.
 * @tc.type: FUNC
 * @tc.require: I8F08T
 */
HWTEST_F(WorkSchedulerServiceTest, StopAndCancelWork_001, TestSize.Level0)
{
    int32_t ret;

    WS_HILOGI("WorkSchedulerServiceTest.StopAndCancelWork_001 begin");
    workSchedulerService_->ready_ = false;
    workSchedulerService_->checkBundle_ = true;
    WorkInfo workinfo = WorkInfo();
    ret = workSchedulerService_->StopAndCancelWork(workinfo);
    EXPECT_EQ(ret, E_SERVICE_NOT_READY);

    workSchedulerService_->ready_ = true;
    ret = workSchedulerService_->StopAndCancelWork(workinfo);
    EXPECT_EQ(ret, E_CHECK_WORKINFO_FAILED);

    workSchedulerService_->checkBundle_ = false;
    ret = workSchedulerService_->StopAndCancelWork(workinfo);
    EXPECT_EQ(ret, 0);
    WS_HILOGI("WorkSchedulerServiceTest.StopAndCancelWork_001 end");
}

/**
 * @tc.name: StopAndClearWorks_001
 * @tc.desc: Test WorkSchedulerService StopAndClearWorks.
 * @tc.type: FUNC
 * @tc.require: I8F08T
 */
HWTEST_F(WorkSchedulerServiceTest, StopAndClearWorks_001, TestSize.Level0)
{
    int32_t ret;

    WS_HILOGI("WorkSchedulerServiceTest.StopAndClearWorks_001 begin");
    workSchedulerService_->ready_ = false;
    workSchedulerService_->checkBundle_ = true;
    ret = workSchedulerService_->StopAndClearWorks();
    EXPECT_EQ(ret, E_SERVICE_NOT_READY);

    workSchedulerService_->ready_ = true;
    ret = workSchedulerService_->StopAndClearWorks();
    EXPECT_EQ(ret, 0);
    WS_HILOGI("WorkSchedulerServiceTest.StopAndClearWorks_001 end");
}

/**
 * @tc.name: IsLastWorkTimeout_001
 * @tc.desc: Test WorkSchedulerService IsLastWorkTimeout.
 * @tc.type: FUNC
 * @tc.require: I8F08T
 */
HWTEST_F(WorkSchedulerServiceTest, IsLastWorkTimeout_001, TestSize.Level0)
{
    bool result;
    auto ret = workSchedulerService_->IsLastWorkTimeout(1, result);
    EXPECT_EQ(ret, E_WORK_NOT_EXIST_FAILED);
}

/**
 * @tc.name: ObtainAllWorks_001
 * @tc.desc: Test WorkSchedulerService ObtainAllWorks.
 * @tc.type: FUNC
 * @tc.require: IA4HTC
 */
HWTEST_F(WorkSchedulerServiceTest, ObtainAllWorks_001, TestSize.Level0)
{
    std::vector<WorkInfo> workInfos;
    auto ret = workSchedulerService_->ObtainAllWorks(workInfos);
    EXPECT_EQ(ret, 0);
}

/**
 * @tc.name: GetWorkStatus_001
 * @tc.desc: Test WorkSchedulerService GetWorkStatus.
 * @tc.type: FUNC
 * @tc.require: IA4HTC
 */
HWTEST_F(WorkSchedulerServiceTest, GetWorkStatus_001, TestSize.Level0)
{
    WorkInfo workInfo;
    int32_t workId = 0;
    auto ret = workSchedulerService_->GetWorkStatus(workId, workInfo);
    EXPECT_EQ(ret, E_WORK_NOT_EXIST_FAILED);
}

/**
 * @tc.name: ObtainWorksByUidAndWorkIdForInner_001
 * @tc.desc: Test WorkSchedulerService ObtainWorksByUidAndWorkIdForInner.
 * @tc.type: FUNC
 * @tc.require: IA4HTC
 */
HWTEST_F(WorkSchedulerServiceTest, ObtainWorksByUidAndWorkIdForInner_001, TestSize.Level0)
{
    std::vector<WorkInfo> workInfos;
    int32_t uid = 1;
    int32_t workId = 1;
    workSchedulerService_->ready_ = false;
    int32_t ret = -1;
    ret = workSchedulerService_->ObtainWorksByUidAndWorkIdForInner(uid, workInfos, workId);
    EXPECT_EQ(ret, E_SERVICE_NOT_READY);

    workSchedulerService_->ready_ = true;
    ret = workSchedulerService_->ObtainWorksByUidAndWorkIdForInner(uid, workInfos, workId);
    EXPECT_EQ(ret, E_WORK_NOT_EXIST_FAILED);

    workId = -1;
    ret = workSchedulerService_->ObtainWorksByUidAndWorkIdForInner(uid, workInfos, workId);
    EXPECT_EQ(ret, ERR_OK);
}

/**
 * @tc.name: GetAllRunningWorks_001
 * @tc.desc: Test WorkSchedulerService GetAllRunningWorks.
 * @tc.type: FUNC
 * @tc.require: I8F08T
 */
HWTEST_F(WorkSchedulerServiceTest, GetAllRunningWorks_001, TestSize.Level0)
{
    std::vector<WorkInfo> workInfos;

    auto ret = workSchedulerService_->GetAllRunningWorks(workInfos);
    EXPECT_EQ(ret, E_INVALID_PROCESS_NAME);
}

/**
 * @tc.name: Datashare_001
 * @tc.desc: Test Datashare
 * @tc.type: FUNC
 * @tc.require: I8ZDJI
 */
HWTEST_F(WorkSchedulerServiceTest, Datashare_001, TestSize.Level1)
{
    WS_HILOGI("====== test begin ====== ");
    std::vector<std::string> argsInStr;
    argsInStr.push_back("-k");
    argsInStr.push_back("settings.power.suspend_sources");
    std::string result;
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    const std::string expectedPrefix = "key: settings.power.suspend_sources, value: ";
    EXPECT_EQ(result.find(expectedPrefix), 0) << "unexpected datashare dump: " << result;
    WS_HILOGI("====== test end ====== ");
}

namespace {
struct EventDumpCase {
    std::string eventType;
    std::string eventValue;
    std::string expected;
    bool exact;
};

void VerifyEventPublisherDump()
{
    const std::string eventInfoText =
        "event info:\n"
        "    network wifi: publish COMMON_EVENT_CONNECTIVITY_CHANGE event(wifi).\n"
        "    network disconnect: publish COMMON_EVENT_CONNECTIVITY_CHANGE event(disconnect).\n"
        "    charging usb: publish usb charging event\n"
        "    charging ac: publish ac charging event\n"
        "    charging wireless: publish wireless charging event\n"
        "    charging none: publish unplugged event\n"
        "    storage low: publish COMMON_EVENT_DEVICE_STORAGE_LOW event\n"
        "    storage ok: publish COMMON_EVENT_DEVICE_STORAGE_OKAY event\n"
        "    batteryStatus low: publish COMMON_EVENT_BATTERY_LOW\n"
        "    batteryStatus ok: publish COMMON_EVENT_BATTERY_OKAY\n";
    std::vector<EventDumpCase> infos = {
        {"event", "info", eventInfoText, true},
        {"network", "wifi", "publishing COMMON_EVENT_WIFI_CONN_STATE\n", false},
        {"network", "disconnect", "publishing COMMON_EVENT_WIFI_CONN_STATE\n", false},
        {"network", "invalid", "dump need right param.", true},
        {"charging", "usb", "publish charging event ret: ", false},
        {"charging", "ac", "publish charging event ret: ", false},
        {"charging", "wireless", "publish charging event ret: ", false},
        {"charging", "none", "publish charging event ret: ", false},
        {"charging", "invalid", "dump need right param.", true},
        {"storage", "low", "publishing COMMON_EVENT_DEVICE_STORAGE_LOW\n", false},
        {"storage", "ok", "publishing COMMON_EVENT_DEVICE_STORAGE_OKAY\n", false},
        {"storage", "invalid", "dump need right param.", true},
        {"batteryStatus", "low", "publishing COMMON_EVENT_BATTERY_LOW\n", false},
        {"batteryStatus", "ok", "publishing COMMON_EVENT_BATTERY_OKAY\n", false},
        {"batteryStatus", "invalid", "dump need right param.", true},
    };
    EventPublisher eventPublisher;
    for (auto it : infos) {
        std::string result;
        std::string eventType = it.eventType;
        std::string eventValue = it.eventValue;
        eventPublisher.Dump(result, eventType, eventValue);
        WS_HILOGI("%{public}s", result.c_str());
        if (it.exact) {
            EXPECT_EQ(result, it.expected)
                << "unexpected dump for " << eventType << "/" << eventValue << ": " << result;
        } else {
            EXPECT_EQ(result.find(it.expected), 0)
                << "unexpected dump for " << eventType << "/" << eventValue << ": " << result;
        }
    }
}
}

HWTEST_F(WorkSchedulerServiceTest, ListenerStart_001, TestSize.Level1)
{
    WS_HILOGI("====== ListenerStart_001 begin====== ");
    for (auto pair : workSchedulerService_->workQueueManager_->listenerMap_)
    {
        pair.second->Start();
    }
    VerifyEventPublisherDump();
    WS_HILOGI("====== ListenerStart_001 end ====== ");
}

HWTEST_F(WorkSchedulerServiceTest, Dump_001, TestSize.Level1)
{
    WS_HILOGI("====== WorkSchedulerServiceTest.Dump_001 begin ====== ");
    std::vector<std::string> argsInStr;
    std::string result;
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result.find("usage: workscheduler dump [<options>]\n"), 0);
    EXPECT_NE(result.find("-repeat_time_min (number)"), std::string::npos);

    argsInStr.clear();
    result.clear();
    argsInStr.push_back("-h");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result.find("usage: workscheduler dump [<options>]\n"), 0);
    EXPECT_NE(result.find("-watchdog_time (number)"), std::string::npos);

    result.clear();
    argsInStr.clear();
    argsInStr.push_back("-a");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result.find("================Work Queue Infos================\n"), 0);
    EXPECT_NE(result.find("================Work Policy Infos================\n"), std::string::npos);
    EXPECT_NE(result.find("================Other Infos================\n"), std::string::npos);

    result.clear();
    argsInStr.clear();
    argsInStr.push_back("-x");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result, "Error params.");

    result.clear();
    argsInStr.clear();
    argsInStr.push_back("-memory");
    argsInStr.push_back("100");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result, "Set memory success.");

    result.clear();
    argsInStr.clear();
    argsInStr.push_back("-watchdog_time");
    argsInStr.push_back("100");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result, "Set watchdog time success.");
    WS_HILOGI("====== WorkSchedulerServiceTest.Dump_001 end ====== ");
}

HWTEST_F(WorkSchedulerServiceTest, Dump_002, TestSize.Level1)
{
    WS_HILOGI("====== WorkSchedulerServiceTest.Dump_002 begin ====== ");
    std::vector<std::string> argsInStr;
    std::string result;
    argsInStr.push_back("-repeat_time_min");
    argsInStr.push_back("100");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result, "Set repeat time min value success.");
    auto workQueueManager = workSchedulerService_->GetWorkQueueManager();
    ASSERT_NE(workQueueManager, nullptr);
    EXPECT_EQ(workQueueManager->GetTimeCycle(), 100u);

    result.clear();
    argsInStr.clear();
    argsInStr.push_back("-min_interval");
    argsInStr.push_back("100");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result, "Set min interval value success.");

    result.clear();
    argsInStr.clear();
    argsInStr.push_back("-test");
    argsInStr.push_back("100");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result, "Error params.");
    WS_HILOGI("====== WorkSchedulerServiceTest.Dump_002 end ====== ");
}

HWTEST_F(WorkSchedulerServiceTest, Dump_003, TestSize.Level1)
{
    WS_HILOGI("====== WorkSchedulerServiceTest.Dump_003 begin ====== ");
    std::vector<std::string> argsInStr;
    std::string result;

    argsInStr.clear();
    result.clear();
    argsInStr.push_back("-d");
    argsInStr.push_back("storage");
    argsInStr.push_back("ok");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result.find("publishing COMMON_EVENT_DEVICE_STORAGE_OKAY\n"), 0);

    argsInStr.clear();
    result.clear();
    argsInStr.push_back("-t");
    argsInStr.push_back("bundlename");
    argsInStr.push_back("abilityname");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());

    WorkInfo workinfo = WorkInfo();
    result.clear();
    workinfo.RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_LOW_OR_OKAY);
    workinfo.RefreshUid(2);
    workinfo.SetElement("bundlename", "abilityname");
    auto workQueueManager = workSchedulerService_->GetWorkQueueManager();
    ASSERT_NE(workQueueManager, nullptr);
    uint32_t sizeBefore = 0;
    auto storageQueue = workQueueManager->queueMap_.find(WorkCondition::Type::STORAGE);
    if (storageQueue != workQueueManager->queueMap_.end()) {
        sizeBefore = storageQueue->second->GetSize();
    }
    workSchedulerService_->AddWorkInner(workinfo);
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    storageQueue = workQueueManager->queueMap_.find(WorkCondition::Type::STORAGE);
    ASSERT_NE(storageQueue, workQueueManager->queueMap_.end());
    EXPECT_EQ(storageQueue->second->GetSize(), sizeBefore + 1);
    WS_HILOGI("====== WorkSchedulerServiceTest.Dump_003 end ====== ");
}

HWTEST_F(WorkSchedulerServiceTest, Dump_004, TestSize.Level1)
{
    WS_HILOGI("====== WorkSchedulerServiceTest.Dump_004 begin ====== ");
    std::vector<std::string> argsInStr;
    std::string result;
    argsInStr.push_back("-d");
    argsInStr.push_back("storage");
    argsInStr.push_back("ok");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result.find("publishing COMMON_EVENT_DEVICE_STORAGE_OKAY\n"), 0);

    argsInStr.clear();
    argsInStr.push_back("arg0");
    argsInStr.push_back("arg1");
    argsInStr.push_back("arg2");
    argsInStr.push_back("arg3");
    argsInStr.push_back("arg4");
    result.clear();
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result, "Error params.");
    WS_HILOGI("====== WorkSchedulerServiceTest.Dump_004 end ====== ");
}

/**
 * @tc.name: Dump_005
 * @tc.desc: Test WorkSchedulerService Dump.
 * @tc.type: FUNC
 * @tc.require: I9RYLE
 */
HWTEST_F(WorkSchedulerServiceTest, Dump_005, TestSize.Level1)
{
    WS_HILOGI("====== WorkSchedulerServiceTest.Dump_005 begin ====== ");
    std::vector<std::string> argsInStr;
    std::string result;
    argsInStr.push_back("-count");
    argsInStr.push_back("1");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result, "Set max running task count success.");
    auto workPolicyManager = workSchedulerService_->GetWorkPolicyManager();
    ASSERT_NE(workPolicyManager, nullptr);
    EXPECT_EQ(workPolicyManager->GetDumpSetMaxRunningCount(), 1);
    WS_HILOGI("====== WorkSchedulerServiceTest.Dump_005 end ====== ");
}

/**
 * @tc.name: Dump_006
 * @tc.desc: Test WorkSchedulerService Dump.
 * @tc.type: FUNC
 * @tc.require: IAHY0B
 */
HWTEST_F(WorkSchedulerServiceTest, Dump_006, TestSize.Level1)
{
    WS_HILOGI("====== WorkSchedulerServiceTest.Dump_006 begin ====== ");
    std::vector<std::string> argsInStr;
    std::string result;
    argsInStr.push_back("-s");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result, "Error params.");

    argsInStr.clear();
    result.clear();
    argsInStr.push_back("-s");
    argsInStr.push_back("-1");
    argsInStr.push_back("-1");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result, "param error.");

    argsInStr.clear();
    result.clear();
    argsInStr.push_back("-s");
    argsInStr.push_back("1");
    argsInStr.push_back("200000");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result, "the sa does not exist.");

    argsInStr.clear();
    result.clear();
    WorkInfo workinfo = WorkInfo();
    workinfo.uid_ = 202000;
    workinfo.workId_ = 1;
    workinfo.saId_ = 1000;
    workinfo.residentSa_ = true;
    workSchedulerService_->AddWorkInner(workinfo);
    argsInStr.push_back("-s");
    argsInStr.push_back("1000");
    argsInStr.push_back("202000");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result.find("load sa "), 0);
    WS_HILOGI("====== WorkSchedulerServiceTest.Dump_006 end ====== ");
}

/**
 * @tc.name: Dump_007
 * @tc.desc: Test WorkSchedulerService Dump.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, Dump_007, TestSize.Level1)
{
    WS_HILOGI("====== WorkSchedulerServiceTest.Dump_007 begin ====== ");
    std::vector<std::string> argsInStr;
    std::string result;
    ASSERT_NE(workSchedulerService_->workPolicyManager_, nullptr);
    workSchedulerService_->workPolicyManager_->watchdogIdMap_.clear();

    argsInStr.push_back("-x");
    argsInStr.push_back("1");
    argsInStr.push_back("1");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result, "param error");

    argsInStr.clear();
    result.clear();
    argsInStr.push_back("-x");
    argsInStr.push_back("1");
    argsInStr.push_back("p");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result, "BussinessError:The UID has no matching work.");

    argsInStr.clear();
    result.clear();
    argsInStr.push_back("-x");
    argsInStr.push_back("1");
    argsInStr.push_back("r");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result, "BussinessError:The UID has no matching work.");

    argsInStr.clear();
    result.clear();
    argsInStr.push_back("-cpu");
    argsInStr.push_back("1");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result, "Set cpu success.");
    auto workPolicyManager = workSchedulerService_->GetWorkPolicyManager();
    ASSERT_NE(workPolicyManager, nullptr);
    EXPECT_EQ(workPolicyManager->GetDumpSetCpuUsage(), 1);
    WS_HILOGI("====== WorkSchedulerServiceTest.Dump_007 end ====== ");
}

/**
 * @tc.name: Dump_008
 * @tc.desc: Test WorkSchedulerService Dump.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, Dump_008, TestSize.Level1)
{
    WS_HILOGI("====== WorkSchedulerServiceTest.Dump_008 begin ====== ");
    std::vector<std::string> argsInStr;
    std::string result;
    argsInStr.push_back("-h");
    workSchedulerService_->DumpProcessForUserMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result.find("usage: workscheduler dump [<options>]\n"), 0);
    EXPECT_NE(result.find("-t (bundleName) (abilityName)"), std::string::npos);
    EXPECT_NE(result.find("-s (saId) (uId)"), std::string::npos);
    WS_HILOGI("====== WorkSchedulerServiceTest.Dump_008 end ====== ");
}

/**
 * @tc.name: Dump_009
 * @tc.desc: Test WorkSchedulerService Dump.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, Dump_009, TestSize.Level1)
{
    WS_HILOGI("====== WorkSchedulerServiceTest.Dump_009 begin ====== ");
    std::vector<std::string> argsInStr;
    std::string result;
    argsInStr.push_back("-r");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result, "Restore params success.");

    argsInStr.clear();
    result.clear();
    argsInStr.push_back("-thermalLevel");
    argsInStr.push_back("1");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    WS_HILOGI("%{public}s", result.c_str());
    EXPECT_EQ(result, "Set thermal level success.");
    auto workPolicyManager = workSchedulerService_->GetWorkPolicyManager();
    ASSERT_NE(workPolicyManager, nullptr);
    EXPECT_EQ(workPolicyManager->GetDumpSetThermalLevel(), 1);
    WS_HILOGI("====== WorkSchedulerServiceTest.Dump_009 end ====== ");
}

HWTEST_F(WorkSchedulerServiceTest, WorkSchedulerConnection_001, TestSize.Level1)
{
    WS_HILOGI("====== WorkSchedulerServiceTest.WorkSchedulerConnection_001 begin ====== ");
    auto workinfo = std::make_shared<WorkInfo>();
    WorkSchedulerConnection conection(workinfo);
    AppExecFwk::ElementName element;
    EXPECT_FALSE(conection.IsConnected());
    conection.StopWork();
    conection.OnAbilityDisconnectDone(element, 0);
    EXPECT_FALSE(conection.IsConnected());
    WS_HILOGI("====== WorkSchedulerServiceTest.WorkSchedulerConnection_001 end ====== ");
}

HWTEST_F(WorkSchedulerServiceTest, SchedulerBgTaskSubscriber_001, TestSize.Level1)
{
    WS_HILOGI("====== WorkSchedulerServiceTest.SchedulerBgTaskSubscriber_001 begin ====== ");
    SchedulerBgTaskSubscriber subscriber;
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    subscriber.OnProcEfficiencyResourcesApply(nullptr);
    subscriber.OnProcEfficiencyResourcesReset(nullptr);
    subscriber.OnAppEfficiencyResourcesApply(nullptr);
    subscriber.OnAppEfficiencyResourcesReset(nullptr);

    int32_t uid = 1000;
    service->whitelist_.erase(uid);
    auto resourceInfo = std::make_shared<BackgroundTaskMgr::ResourceCallbackInfo>(uid, 0, 0xFFFF, "name");
    subscriber.OnProcEfficiencyResourcesApply(resourceInfo);
    EXPECT_TRUE(service->CheckEffiResApplyInfo(uid));
    subscriber.OnProcEfficiencyResourcesReset(resourceInfo);
    EXPECT_FALSE(service->CheckEffiResApplyInfo(uid));
    subscriber.OnAppEfficiencyResourcesApply(resourceInfo);
    EXPECT_TRUE(service->CheckEffiResApplyInfo(uid));
    subscriber.OnAppEfficiencyResourcesReset(resourceInfo);
    EXPECT_FALSE(service->CheckEffiResApplyInfo(uid));
    WS_HILOGI("====== WorkSchedulerServiceTest.SchedulerBgTaskSubscriber_001 end ====== ");
}

HWTEST_F(WorkSchedulerServiceTest, ListenerStop_001, TestSize.Level1)
{
    WS_HILOGI("====== ListenerStop_001 begin====== ");
    auto workQueueManager = workSchedulerService_->workQueueManager_;
    auto chargerListener = std::make_shared<ChargerListener>(workQueueManager);
    workQueueManager->AddListener(WorkCondition::Type::CHARGER, chargerListener);
    size_t sizeBefore = workQueueManager->listenerMap_.size();
    for (auto pair : workQueueManager->listenerMap_)
    {
        pair.second->Stop();
    }
    EXPECT_EQ(workQueueManager->listenerMap_.size(), sizeBefore);
    EXPECT_GT(sizeBefore, 0);
    workQueueManager->listenerMap_.erase(WorkCondition::Type::CHARGER);
    WS_HILOGI("====== ListenerStop_001 end ====== ");
}

/**
 * @tc.name: GetJsonFromFile_001
 * @tc.desc: Test WorkSchedulerService GetJsonFromFile.
 * @tc.type: FUNC
 * @tc.require: I9J0A7
 */
HWTEST_F(WorkSchedulerServiceTest, GetJsonFromFile_001, TestSize.Level1)
{
    nlohmann::json root;
    const char* path = "/a/b/c";
    bool ret = workSchedulerService_->GetJsonFromFile(path, root);
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: GetAppIndexAndBundleNameByUid_001
 * @tc.desc: Test WorkSchedulerService GetAppIndexAndBundleNameByUid.
 * @tc.type: FUNC
 * @tc.require: I9TL53
 */
HWTEST_F(WorkSchedulerServiceTest, GetAppIndexAndBundleNameByUid_001, TestSize.Level1)
{
    int32_t appIndex;
    std::string bundleName;
    int32_t uid = 1;
    bool ret = workSchedulerService_->GetAppIndexAndBundleNameByUid(uid, appIndex, bundleName);
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: LoadSa_001
 * @tc.desc: Test WorkSchedulerService LoadSa.
 * @tc.type: FUNC
 * @tc.require: IAHY0B
 */
HWTEST_F(WorkSchedulerServiceTest, LoadSa_001, TestSize.Level1)
{
    std::shared_ptr<WorkInfo> workInfo_ = std::make_shared<WorkInfo>();
    workInfo_->SetWorkId(-1);
    std::string bundleName = "com.example.workStatus";
    std::string abilityName = "workStatusAbility";
    workInfo_->SetElement(bundleName, abilityName);
    workInfo_->RequestPersisted(false);
    time_t baseTime;
    (void)time(&baseTime);
    workInfo_->RequestBaseTime(baseTime);
    std::shared_ptr<WorkStatus> workStatus_ = std::make_shared<WorkStatus>(*(workInfo_.get()), -1);

    workSchedulerService_->ready_ = false;
    workSchedulerService_->LoadSa(workStatus_, "");

    workSchedulerService_->ready_ = true;
    workSchedulerService_->LoadSa(workStatus_, "");

    workInfo_->saId_ = 401;
    workSchedulerService_->LoadSa(workStatus_, "");

    workInfo_->residentSa_ = true;
    workSchedulerService_->LoadSa(workStatus_, "");

    workInfo_->saId_ = 5300;
    workSchedulerService_->LoadSa(workStatus_, "");

    workInfo_->residentSa_ = false;
    bool ret = workSchedulerService_->LoadSa(workStatus_, "");
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: InitWorkSchedPluginMgr_001
 * @tc.desc: Test WorkSchedulerService InitWorkSchedPluginMgr.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, InitWorkSchedPluginMgr_001, TestSize.Level1)
{
    workSchedulerService_->whitelist_.clear();
    bool ret = workSchedulerService_->InitWorkSchedPluginMgr();
    EXPECT_TRUE(ret);
    EXPECT_TRUE(workSchedulerService_->CheckEffiResApplyInfo(1000));
}

/**
 * @tc.name: AllowDump_001
 * @tc.desc: Test WorkSchedulerService AllowDump.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, AllowDump_001, TestSize.Level1)
{
    bool ret = workSchedulerService_->AllowDump();
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: UpdateWorkBeforeRealStart_001
 * @tc.desc: Test WorkSchedulerService UpdateWorkBeforeRealStart.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, UpdateWorkBeforeRealStart_001, TestSize.Level1)
{
    std::shared_ptr<WorkStatus> workStatus = nullptr;
    workSchedulerService_->UpdateWorkBeforeRealStart(workStatus);

    WorkInfo workInfo = WorkInfo();
    workStatus = std::make_shared<WorkStatus>(workInfo, 1);
    workStatus->conditionMap_.clear();
    workSchedulerService_->UpdateWorkBeforeRealStart(workStatus);

    std::shared_ptr<Condition> repeatCycle = std::make_shared<Condition>();
    repeatCycle->boolVal = false;
    repeatCycle->intVal = 3;
    workStatus->conditionMap_.emplace(WorkCondition::Type::TIMER, repeatCycle);
    workSchedulerService_->UpdateWorkBeforeRealStart(workStatus);
    EXPECT_EQ(repeatCycle->intVal, 2);
}

/**
 * @tc.name: CheckEffiResApplyInfo_001
 * @tc.desc: Test WorkSchedulerService CheckEffiResApplyInfo.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, CheckEffiResApplyInfo_001, TestSize.Level1)
{
    bool ret = workSchedulerService_->CheckEffiResApplyInfo(1);
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: PauseRunningWorks_001
 * @tc.desc: Test WorkSchedulerService PauseRunningWorks.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, PauseRunningWorks_001, TestSize.Level1)
{
    workSchedulerService_->TriggerWorkIfConditionReady();
    int32_t ret = workSchedulerService_->PauseRunningWorks(1);
    EXPECT_TRUE(ret == E_INVALID_PROCESS_NAME);
    ret = workSchedulerService_->ResumePausedWorks(1);
    EXPECT_TRUE(ret == E_INVALID_PROCESS_NAME);
}

/**
 * @tc.name: OnAddSystemAbility_001
 * @tc.desc: Test WorkSchedulerService OnAddSystemAbility.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, OnAddSystemAbility_001, TestSize.Level1)
{
    std::string deviceId;
    int32_t DEVICE_STANDBY_SERVICE_SYSTEM_ABILITY_ID = 1914;
    int32_t DEVICE_USAGE_STATISTICS_SYS_ABILITY_ID = 1907;
    workSchedulerService_->groupObserver_ = nullptr;
    workSchedulerService_->OnAddSystemAbility(DEVICE_USAGE_STATISTICS_SYS_ABILITY_ID, deviceId);
    EXPECT_NE(workSchedulerService_->groupObserver_.GetRefPtr(), nullptr);
    workSchedulerService_->OnRemoveSystemAbility(DEVICE_USAGE_STATISTICS_SYS_ABILITY_ID, deviceId);
    EXPECT_EQ(workSchedulerService_->groupObserver_.GetRefPtr(), nullptr);
#ifdef DEVICE_STANDBY_ENABLE
    workSchedulerService_->standbyStateObserver_ = nullptr;
    workSchedulerService_->OnAddSystemAbility(DEVICE_STANDBY_SERVICE_SYSTEM_ABILITY_ID, deviceId);
    EXPECT_NE(workSchedulerService_->standbyStateObserver_.GetRefPtr(), nullptr);
    workSchedulerService_->OnRemoveSystemAbility(DEVICE_STANDBY_SERVICE_SYSTEM_ABILITY_ID, deviceId);
    EXPECT_EQ(workSchedulerService_->standbyStateObserver_.GetRefPtr(), nullptr);
#endif
}

/**
 * @tc.name: IsDebugApp_001
 * @tc.desc: Test WorkSchedulerService IsDebugApp.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, IsDebugApp_001, TestSize.Level1)
{
    bool ret = workSchedulerService_->IsDebugApp("bundleName");
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: IsExemptionBundle_001
 * @tc.desc: Test WorkSchedulerService IsExemptionBundle.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, IsExemptionBundle_001, TestSize.Level1)
{
    workSchedulerService_->exemptionBundles_.clear();
    std::string bundleName = "com.demo.bundle";
    bool ret = workSchedulerService_->IsExemptionBundle(bundleName);
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: IsExemptionBundle_002
 * @tc.desc: Test WorkSchedulerService IsExemptionBundle.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, IsExemptionBundle_002, TestSize.Level1)
{
    std::string bundleName = "com.demo.bundle";
    workSchedulerService_->exemptionBundles_.clear();
    workSchedulerService_->InsertExemptionBundles(bundleName);
    bool ret = workSchedulerService_->IsExemptionBundle(bundleName);
    EXPECT_TRUE(ret);
}

/**
 * @tc.name: IsExemptionBundle_003
 * @tc.desc: Test WorkSchedulerService IsExemptionBundle.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, IsExemptionBundle_003, TestSize.Level1)
{
    std::string bundleName = "com.demo.bundle";
    workSchedulerService_->exemptionBundles_.clear();
    workSchedulerService_->InsertExemptionBundles("com.demo.bundle1");
    bool ret = workSchedulerService_->IsExemptionBundle(bundleName);
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: DumpExemptionBundles_001
 * @tc.desc: Test WorkSchedulerService DumpExemptionBundles.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, DumpExemptionBundles_001, TestSize.Level1)
{
    workSchedulerService_->exemptionBundles_.clear();
    std::string ret = workSchedulerService_->DumpExemptionBundles();
    EXPECT_TRUE(ret == "[]");
}

/**
 * @tc.name: DumpExemptionBundles_002
 * @tc.desc: Test WorkSchedulerService DumpExemptionBundles.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, DumpExemptionBundles_002, TestSize.Level1)
{
    workSchedulerService_->exemptionBundles_.clear();
    workSchedulerService_->exemptionBundles_.insert("com.demo.bundle1");
    std::string ret = workSchedulerService_->DumpExemptionBundles();
    EXPECT_EQ(ret, "com.demo.bundle1 ");
    workSchedulerService_->exemptionBundles_.clear();
}

/**
 * @tc.name: LoadExemptionBundlesFromFile_001
 * @tc.desc: Test WorkSchedulerService LoadExemptionBundlesFromFile.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, LoadExemptionBundlesFromFile_001, TestSize.Level1)
{
    const char* dirPath = "/data/service/el1/public/WorkScheduler";
    const char* filePath = "/data/service/el1/public/WorkScheduler/test_exemption.json";
    if (mkdir(dirPath, 0755) != 0 && errno != EEXIST) {
        GTEST_SKIP() << "Cannot create directory: " << dirPath;
    }
    FILE* fp = fopen(filePath, "w");
    if (fp == nullptr) {
        GTEST_SKIP() << "Cannot write file: " << filePath;
    }
    const char* jsonContent = "{\"work_scheduler_eng_exemption_bundles\":[\"com.test.bundle\"]}";
    fputs(jsonContent, fp);
    fclose(fp);

    workSchedulerService_->exemptionBundles_.clear();
    workSchedulerService_->LoadExemptionBundlesFromFile(filePath);
    EXPECT_TRUE(workSchedulerService_->IsExemptionBundle("com.test.bundle"));
    workSchedulerService_->ClearExemptionBundles();
    remove(filePath);
}

/**
 * @tc.name: LoadExemptionBundlesFromFile_002
 * @tc.desc: Test WorkSchedulerService LoadExemptionBundlesFromFile.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, LoadExemptionBundlesFromFile_002, TestSize.Level1)
{
    workSchedulerService_->exemptionBundles_.insert("com.keep.bundle");
    const char *path = "/a/b/c";
    workSchedulerService_->LoadExemptionBundlesFromFile(path);
    EXPECT_TRUE(workSchedulerService_->IsExemptionBundle("com.keep.bundle"));
    workSchedulerService_->ClearExemptionBundles();
}

/**
 * @tc.name: IsPreinstalledBundle_001
 * @tc.desc: Test WorkSchedulerService IsPreinstalledBundle.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, IsPreinstalledBundle_001, TestSize.Level1)
{
    workSchedulerService_->preinstalledBundles_.clear();
    std::string bundleName = "com.demo.bundle";
    bool ret = workSchedulerService_->IsPreinstalledBundle(bundleName);
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: IsPreinstalledBundle_002
 * @tc.desc: Test WorkSchedulerService IsPreinstalledBundle.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, IsPreinstalledBundle_002, TestSize.Level1)
{
    workSchedulerService_->preinstalledBundles_.clear();
    std::string bundleName = "com.demo.bundle";
    workSchedulerService_->InsertPreinstalledBundles(bundleName);
    bool ret = workSchedulerService_->IsPreinstalledBundle(bundleName);
    EXPECT_TRUE(ret);
}

/**
 * @tc.name: IsPreinstalledBundle_003
 * @tc.desc: Test WorkSchedulerService IsPreinstalledBundle.
 * @tc.type: FUNC
 * @tc.require: IAJSVG
 */
HWTEST_F(WorkSchedulerServiceTest, IsPreinstalledBundle_003, TestSize.Level1)
{
    workSchedulerService_->preinstalledBundles_.clear();
    std::string bundleName = "com.demo.bundle";
    workSchedulerService_->InsertPreinstalledBundles("com.demo.bundle1");
    bool ret = workSchedulerService_->IsPreinstalledBundle(bundleName);
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: LoadMinRepeatTimeFromFile_001
 * @tc.desc: Test WorkSchedulerService LoadMinRepeatTimeFromFile.
 * @tc.type: FUNC
 * @tc.require: IBB60P
 */
HWTEST_F(WorkSchedulerServiceTest, LoadMinRepeatTimeFromFile_001, TestSize.Level1)
{
    const char* dirPath = "/data/service/el1/public/WorkScheduler";
    const char* filePath = "/data/service/el1/public/WorkScheduler/test_min_repeat.json";
    if (mkdir(dirPath, 0755) != 0 && errno != EEXIST) {
        GTEST_SKIP() << "Cannot create directory: " << dirPath;
    }
    FILE* fp = fopen(filePath, "w");
    if (fp == nullptr) {
        GTEST_SKIP() << "Cannot write file: " << filePath;
    }
    const char* jsonContent = "{\"work_scheduler_min_repeat_time\":"
        "{\"default\":600000,\"special\":[{\"bundleName\":\"com.test.bundle\",\"time\":600000}]}}";
    fputs(jsonContent, fp);
    fclose(fp);

    workSchedulerService_->ClearSpecialToMap();
    workSchedulerService_->LoadMinRepeatTimeFromFile(filePath);
    EXPECT_EQ(workSchedulerService_->specialMap_.count("com.test.bundle"), 1);
    workSchedulerService_->ClearSpecialToMap();
    remove(filePath);
}

/**
 * @tc.name: LoadMinRepeatTimeFromFile_002
 * @tc.desc: Test WorkSchedulerService LoadMinRepeatTimeFromFile.
 * @tc.type: FUNC
 * @tc.require: IBB60P
 */
HWTEST_F(WorkSchedulerServiceTest, LoadMinRepeatTimeFromFile_002, TestSize.Level1)
{
    workSchedulerService_->ClearSpecialToMap();
    workSchedulerService_->AddSpecialToMap("com.keep.bundle", 600000);
    const char *path = "/a/b/c";
    workSchedulerService_->LoadMinRepeatTimeFromFile(path);
    EXPECT_EQ(workSchedulerService_->specialMap_.count("com.keep.bundle"), 1);
    workSchedulerService_->ClearSpecialToMap();
}

/**
 * @tc.name: DumpTriggerWork_001
 * @tc.desc: Test WorkSchedulerService DumpTriggerWork.
 * @tc.type: FUNC
 * @tc.require: IC5H77
 */
HWTEST_F(WorkSchedulerServiceTest, DumpTriggerWork_001, TestSize.Level1)
{
    std::string uIdStr = "";
    std::string workIdStr = "123";
    std::string result;
    workSchedulerService_->DumpTriggerWork(uIdStr, workIdStr, result);
    EXPECT_EQ(result, "param invalid\n");
}

/**
 * @tc.name: DumpTriggerWork_002
 * @tc.desc: Test WorkSchedulerService DumpTriggerWork.
 * @tc.type: FUNC
 * @tc.require: IC5H77
 */
HWTEST_F(WorkSchedulerServiceTest, DumpTriggerWork_002, TestSize.Level1)
{
    std::string uIdStr = "0";
    std::string workIdStr = "123";
    std::string result;
    workSchedulerService_->DumpTriggerWork(uIdStr, workIdStr, result);
    EXPECT_EQ(result, "uIdStr param invalid, uIdStr:0\n");
}

/**
 * @tc.name: DumpTriggerWork_003
 * @tc.desc: Test WorkSchedulerService DumpTriggerWork.
 * @tc.type: FUNC
 * @tc.require: IC5H77
 */
HWTEST_F(WorkSchedulerServiceTest, DumpTriggerWork_003, TestSize.Level1)
{
    std::string uIdStr = "123";
    std::string workIdStr = "0";
    std::string result;
    workSchedulerService_->DumpTriggerWork(uIdStr, workIdStr, result);
    EXPECT_EQ(result, "workIdStr param invalid, workIdStr:0\n");
}

/**
 * @tc.name: DumpTriggerWork_004
 * @tc.desc: Test WorkSchedulerService DumpTriggerWork.
 * @tc.type: FUNC
 * @tc.require: IC5H77
 */
HWTEST_F(WorkSchedulerServiceTest, DumpTriggerWork_004, TestSize.Level1)
{
    std::string uIdStr = "123";
    std::string workIdStr = "456";
    std::string result;
    workSchedulerService_->DumpTriggerWork(uIdStr, workIdStr, result);
    EXPECT_EQ(result, "the work is not exist\n");
}

/**
 * @tc.name: StartWorkForInner_001
 * @tc.desc: Test WorkSchedulerService StartWorkForInner.
 * @tc.type: FUNC
 * @tc.require: issue:#ICBWOI
 */
HWTEST_F(WorkSchedulerServiceTest, StartWorkForInner_001, TestSize.Level1)
{
    int32_t ret;
    WorkInfo workinfo = WorkInfo();

    ret = workSchedulerService_->StartWorkForInner(workinfo);
    EXPECT_EQ(ret, E_PERMISSION_DENIED);

    GetNativeToken(PUSH_SERVICE_NAME);
    ret = workSchedulerService_->StartWorkForInner(workinfo);
    EXPECT_TRUE(ret);
    GetNativeToken(BGTASK_SERVICE_NAME);
}

/**
 * @tc.name: StopWorkForInner_001
 * @tc.desc: Test WorkSchedulerService StopWorkForInner.
 * @tc.type: FUNC
 * @tc.require: issue:#ICBWOI
 */
HWTEST_F(WorkSchedulerServiceTest, StopWorkForInner_001, TestSize.Level1)
{
    int32_t ret;
    WS_HILOGI("WorkSchedulerServiceTest.StopWorkForInner_001 begin");
    workSchedulerService_->ready_ = false;
    workSchedulerService_->checkBundle_ = true;
    WorkInfo workinfo = WorkInfo();

    ret = workSchedulerService_->StopWorkForInner(workinfo, false);
    EXPECT_EQ(ret, E_PERMISSION_DENIED);

    GetNativeToken(PUSH_SERVICE_NAME);
    ret = workSchedulerService_->StopWorkForInner(workinfo, false);
    EXPECT_TRUE(ret);

    workSchedulerService_->ready_ = true;
    ret = workSchedulerService_->StopWorkForInner(workinfo, false);
    EXPECT_TRUE(ret);
    GetNativeToken(BGTASK_SERVICE_NAME);
    WS_HILOGI("WorkSchedulerServiceTest.StopWorkForInner_001 end");
}

/**
 * @tc.name: HasDeepIdleTime_001
 * @tc.desc: Test WorkSchedulerService HasDeepIdleTime.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, HasDeepIdleTime_001, TestSize.Level1)
{
    int32_t saId = 1;
    int32_t time = 1000;
    int32_t uid = 2;
    std::map<int32_t, std::pair<int32_t, int32_t>> deepIdleTimeMap = workSchedulerService_->GetDeepIdleTimeMap();
    deepIdleTimeMap.emplace(saId, std::pair<int32_t, int32_t>{time, uid});
    workSchedulerService_->deepIdleTimeMap_ = deepIdleTimeMap;
    bool ret = workSchedulerService_->HasDeepIdleTime();
    EXPECT_EQ(ret, true);
}

/**
 * @tc.name: HasDeepIdleTime_002
 * @tc.desc: Test WorkSchedulerService HasDeepIdleTime.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, HasDeepIdleTime_002, TestSize.Level1)
{
    int32_t saId = 1;
    int32_t time = 1000;
    int32_t uid = 2;
    workSchedulerService_->deepIdleTimeMap_.clear();
    workSchedulerService_->AddDeepIdleTimeToMap(saId, time, uid);
    bool ret = workSchedulerService_->HasDeepIdleTime();
    EXPECT_EQ(ret, true);
}

/**
 * @tc.name: NeedCreateTimer_001
 * @tc.desc: Test WorkSchedulerService NeedCreateTimer.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, NeedCreateTimer_001, TestSize.Level1)
{
    int32_t saId = 1;
    int32_t time = 1000;
    int32_t uid = 2;
    bool ret = workSchedulerService_->NeedCreateTimer(saId, uid, time);
    EXPECT_EQ(ret, false);
}

/**
 * @tc.name: NeedCreateTimer_002
 * @tc.desc: Test WorkSchedulerService NeedCreateTimer.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, NeedCreateTimer_002, TestSize.Level1)
{
    int32_t saId = 1;
    int32_t time = 20 * 60 * 1000;
    int32_t uid = 1;
    int32_t workId = 1;
    WorkInfo workinfo = WorkInfo();
    workinfo.SetWorkId(workId);
    workinfo.RefreshSaId(saId);
    workinfo.RefreshUid(uid);
    workinfo.RequestDeepIdle(true);
    workinfo.SetDeepIdleTime(time);
    std::shared_ptr<WorkStatus> workStatus = std::make_shared<WorkStatus>(workinfo, uid);
    auto instance = DelayedSingleton<WorkSchedulerService>::GetInstance();
    std::shared_ptr<WorkPolicyManager> workPolicyManager = std::make_shared<WorkPolicyManager>(instance);
    workSchedulerService_->workPolicyManager_ = workPolicyManager;
    int32_t ret = workSchedulerService_->workPolicyManager_->AddWork(workStatus, uid);
    ASSERT_EQ(ret, ERR_OK);
    bool result = workSchedulerService_->NeedCreateTimer(saId, uid, time);
    EXPECT_EQ(result, true);
}

/**
 * @tc.name: NeedCreateTimer_003
 * @tc.desc: Test WorkSchedulerService NeedCreateTimer.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, NeedCreateTimer_003, TestSize.Level1)
{
    int32_t saId = 2;
    int32_t deepIdleTime = 1 * 60 * 1000;
    int32_t uid = 2;
    int32_t workId = 1;
    uint32_t timeInterval = 7 * 24 * 60 * 60 * 1000;
    time_t baseTime;
    (void)time(&baseTime);
    WorkInfo workinfo = WorkInfo();
    workinfo.SetWorkId(workId);
    workinfo.RefreshSaId(saId);
    workinfo.RefreshUid(uid);
    workinfo.RequestDeepIdle(true);
    workinfo.SetDeepIdleTime(deepIdleTime);
    workinfo.RequestRepeatCycle(timeInterval);
    workinfo.RequestBaseTime(baseTime);
    std::shared_ptr<WorkStatus> workStatus = std::make_shared<WorkStatus>(workinfo, uid);
    auto instance = DelayedSingleton<WorkSchedulerService>::GetInstance();
    std::shared_ptr<WorkPolicyManager> workPolicyManager = std::make_shared<WorkPolicyManager>(instance);
    workSchedulerService_->workPolicyManager_ = workPolicyManager;
    int32_t ret = workSchedulerService_->workPolicyManager_->AddWork(workStatus, uid);
    ASSERT_EQ(ret, ERR_OK);
    bool result = workSchedulerService_->NeedCreateTimer(saId, uid, deepIdleTime);
    EXPECT_EQ(result, false);
}

/**
 * @tc.name: CreateNodeFile_001
 * @tc.desc: Test WorkSchedulerService CreateNodeFile.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, CreateNodeFile_001, TestSize.Level1)
{
    bool ret = workSchedulerService_->CreateNodeFile();
    EXPECT_TRUE(ret);
}


HWTEST_F(WorkSchedulerServiceTest, RegisterTask_ServiceNotReady_001, TestSize.Level1)
{
    BackgroundLoaderTaskInfo taskInfo(1, "TestAbility");
    int32_t ret = workSchedulerService_->RegisterTask(taskInfo);
    EXPECT_EQ(ret, E_PERMISSION_DENIED);
}

HWTEST_F(WorkSchedulerServiceTest, UnregisterTask_ServiceNotReady_001, TestSize.Level1)
{
    BackgroundLoaderTaskInfo taskInfo(1, "TestAbility");
    int32_t ret = workSchedulerService_->UnregisterTask(taskInfo);
    EXPECT_EQ(ret, E_PERMISSION_DENIED);
}

HWTEST_F(WorkSchedulerServiceTest, FinishTask_ServiceNotReady_001, TestSize.Level1)
{
    BackgroundLoaderTaskInfo taskInfo(1, "TestAbility");
    int32_t ret = workSchedulerService_->FinishTask(taskInfo);
    EXPECT_EQ(ret, E_PERMISSION_DENIED);
}

HWTEST_F(WorkSchedulerServiceTest, GetTaskInfo_ServiceNotReady_001, TestSize.Level1)
{
    BackgroundLoaderTaskInfo taskInfo;
    int32_t ret = workSchedulerService_->GetTaskInfo(1, taskInfo);
    EXPECT_EQ(ret, E_PERMISSION_DENIED);
}

/**
 * @tc.name: GetMinCheckTime_001
 * @tc.desc: Test WorkSchedulerService GetMinCheckTime.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, GetMinCheckTime_001, TestSize.Level1)
{
    uint32_t minCheckTime = 10 * 60 * 1000;
    workSchedulerService_->SetMinCheckTime(minCheckTime);
    EXPECT_EQ(workSchedulerService_->GetMinCheckTime(), minCheckTime);
}

/**
 * @tc.name: UpdateCloudConfigMinRepeatTime_001
 * @tc.desc: Test WorkSchedulerService UpdateCloudConfigMinRepeatTime.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, UpdateCloudConfigMinRepeatTime_001, TestSize.Level1)
{
    workSchedulerService_->ClearSpecialToMap();
    std::string bundleName = "com.ohos.demo";
    uint32_t time = 2000;
    workSchedulerService_->AddSpecialToMap(bundleName, time);
    workSchedulerService_->ready_ = false;
    auto specialRoot = nlohmann::json::array();
    workSchedulerService_->UpdateCloudConfigMinRepeatTime(specialRoot);
    EXPECT_FALSE(workSchedulerService_->specialMap_.empty());

    workSchedulerService_->ready_ = true;
    auto special = nlohmann::json::array();
    specialRoot.push_back(special);
    workSchedulerService_->UpdateCloudConfigMinRepeatTime(specialRoot);
    EXPECT_TRUE(workSchedulerService_->specialMap_.empty());

    auto specialRoot2 = nlohmann::json::array();
    auto special2 = nlohmann::json::object();
    specialRoot2.push_back(special2);
    workSchedulerService_->UpdateCloudConfigMinRepeatTime(specialRoot2);
    EXPECT_TRUE(workSchedulerService_->specialMap_.empty());

    special2["bundleName"] = 1;
    specialRoot2.push_back(special2);
    workSchedulerService_->UpdateCloudConfigMinRepeatTime(specialRoot2);
    EXPECT_TRUE(workSchedulerService_->specialMap_.empty());

    special2["bundleName"] = bundleName;
    specialRoot2.push_back(special2);
    workSchedulerService_->UpdateCloudConfigMinRepeatTime(specialRoot2);
    EXPECT_TRUE(workSchedulerService_->specialMap_.empty());

    special2["time"] = -1;
    specialRoot2.push_back(special2);
    workSchedulerService_->UpdateCloudConfigMinRepeatTime(specialRoot2);
    EXPECT_TRUE(workSchedulerService_->specialMap_.empty());

    special2["time"] = time;
    specialRoot2.push_back(special2);
    workSchedulerService_->UpdateCloudConfigMinRepeatTime(specialRoot2);
    EXPECT_TRUE(workSchedulerService_->specialMap_.empty());

    special2["time"] = time;
    specialRoot2.push_back(special2);
    workSchedulerService_->UpdateCloudConfigMinRepeatTime(specialRoot2);
    EXPECT_TRUE(workSchedulerService_->specialMap_.empty());

    time = 12000000;
    special2["time"] = time;
    specialRoot2.push_back(special2);
    workSchedulerService_->UpdateCloudConfigMinRepeatTime(specialRoot2);
    EXPECT_FALSE(workSchedulerService_->specialMap_.empty());
}

/**
 * @tc.name: UpdateCloudConfigEngExemptionBundles_001
 * @tc.desc: Test WorkSchedulerService UpdateCloudConfigEngExemptionBundles.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, UpdateCloudConfigEngExemptionBundles_001, TestSize.Level1)
{
    workSchedulerService_->ClearExemptionBundles();
    std::string bundleName = "com.ohos.demo";
    workSchedulerService_->InsertExemptionBundles(bundleName);
    workSchedulerService_->ready_ = false;
    auto root = nlohmann::json::array();
    workSchedulerService_->UpdateCloudConfigEngExemptionBundles(root);
    EXPECT_FALSE(workSchedulerService_->exemptionBundles_.empty());

    workSchedulerService_->ready_ = true;
    workSchedulerService_->UpdateCloudConfigEngExemptionBundles(root);
    EXPECT_TRUE(workSchedulerService_->exemptionBundles_.empty());

    root.push_back(1);
    workSchedulerService_->UpdateCloudConfigEngExemptionBundles(root);
    EXPECT_TRUE(workSchedulerService_->exemptionBundles_.empty());

    auto root2 = nlohmann::json::array();
    root2.push_back(bundleName);
    workSchedulerService_->UpdateCloudConfigEngExemptionBundles(root2);
    EXPECT_FALSE(workSchedulerService_->exemptionBundles_.empty());
}

/**
 * @tc.name: CheckCloudConfigPreinstallDelete_001
 * @tc.desc: Test WorkSchedulerService CheckCloudConfigPreinstallDelete.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, CheckCloudConfigPreinstallDelete_001, TestSize.Level1)
{
    nlohmann::json root;
    EXPECT_FALSE(workSchedulerService_->CheckCloudConfigPreinstallDelete(root));
    
    auto root2 = nlohmann::json::array();
    EXPECT_FALSE(workSchedulerService_->CheckCloudConfigPreinstallDelete(root2));

    auto root3 = nlohmann::json::object();
    EXPECT_FALSE(workSchedulerService_->CheckCloudConfigPreinstallDelete(root3));

    root3["delete"] = true;
    EXPECT_TRUE(workSchedulerService_->CheckCloudConfigPreinstallDelete(root3));
}

/**
 * @tc.name: DeleteSaWork_001
 * @tc.desc: Test WorkSchedulerService DeleteSaWork.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, DeleteSaWork_001, TestSize.Level1)
{
    workSchedulerService_->deepIdleTimeMap_.clear();
    int32_t saId = 9999;
    int32_t deepIdleTime = 300000;
    int32_t uid = 1;
    workSchedulerService_->AddDeepIdleTimeToMap(saId, deepIdleTime, uid);
    workSchedulerService_->DeleteSaWork(nullptr);
    EXPECT_TRUE(workSchedulerService_->HasDeepIdleTime());

    std::shared_ptr<WorkInfo> workInfo = std::make_shared<WorkInfo>();
    workInfo->RefreshSaId(0);
    workSchedulerService_->DeleteSaWork(workInfo);
    EXPECT_TRUE(workSchedulerService_->HasDeepIdleTime());

    workInfo->RefreshSaId(saId);
    workSchedulerService_->DeleteSaWork(workInfo);
    EXPECT_TRUE(workSchedulerService_->HasDeepIdleTime());
}

/**
 * @tc.name: DeleteAppWork_001
 * @tc.desc: Test WorkSchedulerService DeleteAppWork.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, DeleteAppWork_001, TestSize.Level1)
{
    int32_t saId = 9999;
    std::shared_ptr<WorkInfo> workInfo = std::make_shared<WorkInfo>();
    workInfo->RefreshSaId(saId);
    std::string workId = "u" + std::to_string(workInfo->GetUid()) + "_" + std::to_string(workInfo->GetWorkId());
    workSchedulerService_->DeleteAppWork(nullptr);
    EXPECT_FALSE(workSchedulerService_->CheckPreinstalledWorkId(workId));
    
    workSchedulerService_->InsertPreinstalledWorkId(workId);
    workSchedulerService_->DeleteAppWork(workInfo);
    EXPECT_TRUE(workSchedulerService_->CheckPreinstalledWorkId(workId));

    workInfo->RefreshSaId(0);
    workSchedulerService_->DeleteAppWork(workInfo);
    EXPECT_TRUE(workSchedulerService_->CheckPreinstalledWorkId(workId));
}

/**
 * @tc.name: StopCloudConfigWork_001
 * @tc.desc: Test WorkSchedulerService StopCloudConfigWork.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, StopCloudConfigWork_001, TestSize.Level1)
{
    std::string workId = "";
    workSchedulerService_->StopCloudConfigWork(workId, nullptr);
    EXPECT_FALSE(workSchedulerService_->CheckPreinstalledWorkId(workId));

    workId = "u1_1";
    workSchedulerService_->InsertPreinstalledWorkId(workId);
    workSchedulerService_->StopCloudConfigWork(workId, nullptr);
    EXPECT_TRUE(workSchedulerService_->CheckPreinstalledWorkId(workId));

    std::shared_ptr<WorkInfo> workInfo = std::make_shared<WorkInfo>();
    workSchedulerService_->RemovePreinstalledWorkId(workId);
    workSchedulerService_->StopCloudConfigWork(workId, workInfo);
    EXPECT_FALSE(workSchedulerService_->CheckPreinstalledWorkId(workId));

    workSchedulerService_->InsertPreinstalledWorkId(workId);
    workSchedulerService_->StopCloudConfigWork(workId, workInfo);
    EXPECT_FALSE(workSchedulerService_->CheckPreinstalledWorkId(workId));
}

// ======================== SetExecFrequency Tests ========================

/**
 * @tc.name: SetExecFrequency_001
 * @tc.desc: Test SetExecFrequency service not ready.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, SetExecFrequency_001, TestSize.Level1)
{
    workSchedulerService_->ready_ = false;
    FrequencyInfo info;
    int32_t ret = workSchedulerService_->SetExecFrequency(info);
    EXPECT_EQ(ret, E_SERVICE_NOT_READY);
    workSchedulerService_->ready_ = true;
}

// ======================== ResetExecFrequency Tests ========================

/**
 * @tc.name: ResetExecFrequency_001
 * @tc.desc: Test ResetExecFrequency service not ready.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, ResetExecFrequency_001, TestSize.Level1)
{
    workSchedulerService_->ready_ = false;
    int32_t uid = 1;
    int32_t ret = workSchedulerService_->ResetExecFrequency(uid);
    EXPECT_EQ(ret, E_SERVICE_NOT_READY);
    workSchedulerService_->ready_ = true;
}

// ======================== GetExecFrequency Tests ========================

/**
 * @tc.name: GetExecFrequency_001
 * @tc.desc: Test GetExecFrequency when no frequency is set.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, GetExecFrequency_001, TestSize.Level1)
{
    workSchedulerService_->ClearExecFrequency();
    int64_t result = workSchedulerService_->GetExecFrequency(100);
    EXPECT_EQ(result, INVALID_VALUE);
}

/**
 * @tc.name: GetExecFrequency_002
 * @tc.desc: Test GetExecFrequency after setting frequency.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, GetExecFrequency_002, TestSize.Level1)
{
    workSchedulerService_->ClearExecFrequency();
    FrequencyInfo freqInfo = FrequencyInfo();
    freqInfo.SetWorkId(1);
    freqInfo.SetUid(100);
    freqInfo.SetInterval(86400000);
    workSchedulerService_->SetExecFrequencyInner(1001, freqInfo);
    int64_t result = workSchedulerService_->GetExecFrequency(100);
    EXPECT_EQ(result, 86400000);
    workSchedulerService_->ClearExecFrequency();
}

// ======================== ResetExecFrequencyByUid Tests ========================

/**
 * @tc.name: ResetExecFrequencyByUid_001
 * @tc.desc: Test ResetExecFrequencyByUid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, ResetExecFrequencyByUid_001, TestSize.Level1)
{
    workSchedulerService_->ClearExecFrequency();
    FrequencyInfo freqInfo = FrequencyInfo();
    freqInfo.SetWorkId(1);
    freqInfo.SetUid(200);
    freqInfo.SetInterval(86400000);
    workSchedulerService_->SetExecFrequencyInner(1001, freqInfo);

    bool ret = workSchedulerService_->ResetExecFrequencyByUid(200);
    EXPECT_TRUE(ret);
    auto result = workSchedulerService_->GetExecFrequency(200);
    EXPECT_EQ(result, INVALID_VALUE);
    workSchedulerService_->ClearExecFrequency();
}

/**
 * @tc.name: ResetExecFrequencyByUid_002
 * @tc.desc: Test ResetExecFrequencyByUid when uid not set.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, ResetExecFrequencyByUid_002, TestSize.Level1)
{
    workSchedulerService_->ClearExecFrequency();
    bool ret = workSchedulerService_->ResetExecFrequencyByUid(999);
    EXPECT_FALSE(ret);
}

// ======================== ClearExecFrequency Tests ========================

/**
 * @tc.name: ClearExecFrequency_001
 * @tc.desc: Test ClearExecFrequency.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, ClearExecFrequency_001, TestSize.Level1)
{
    workSchedulerService_->ClearExecFrequency();
    FrequencyInfo freqInfo = FrequencyInfo();
    freqInfo.SetWorkId(1);
    freqInfo.SetUid(100);
    freqInfo.SetInterval(86400000);
    workSchedulerService_->SetExecFrequencyInner(1001, freqInfo);

    auto result = workSchedulerService_->GetExecFrequency(100);
    EXPECT_NE(result, INVALID_VALUE);

    workSchedulerService_->ClearExecFrequency();
    result = workSchedulerService_->GetExecFrequency(100);
    EXPECT_EQ(result, INVALID_VALUE);
}

// ======================== FrequencyMap JSON Tests ========================

/**
 * @tc.name: FrequencyMap_ParseToJson_001
 * @tc.desc: Test FrequencyMap parse to json.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, FrequencyMap_ParseToJson_001, TestSize.Level1)
{
    workSchedulerService_->ClearExecFrequency();
    FrequencyInfo freqInfo = FrequencyInfo();
    freqInfo.SetWorkId(1);
    freqInfo.SetUid(100);
    freqInfo.SetInterval(86400000);
    workSchedulerService_->SetExecFrequencyInner(1001, freqInfo);

    std::string jsonStr = workSchedulerService_->ParseFrequencyMapToJsonStr();
    EXPECT_FALSE(jsonStr.empty());

    nlohmann::json root = nlohmann::json::parse(jsonStr);
    EXPECT_TRUE(root.contains("frequency_infos"));
    workSchedulerService_->ClearExecFrequency();
}

/**
 * @tc.name: FrequencyMap_ParseToJson_002
 * @tc.desc: Test FrequencyMap parse to json when empty.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, FrequencyMap_ParseToJson_002, TestSize.Level1)
{
    workSchedulerService_->ClearExecFrequency();
    std::string jsonStr = workSchedulerService_->ParseFrequencyMapToJsonStr();
    EXPECT_FALSE(jsonStr.empty());

    nlohmann::json root = nlohmann::json::parse(jsonStr);
    EXPECT_TRUE(root.contains("frequency_infos"));
    EXPECT_TRUE(root["frequency_infos"].empty());
}

// ======================== ResetExecFrequencyWhenAppRemove Tests ========================

/**
 * @tc.name: ResetExecFrequencyWhenAppRemove_001
 * @tc.desc: Test ResetExecFrequencyWhenAppRemove removes frequency for uid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, ResetExecFrequencyWhenAppRemove_001, TestSize.Level1)
{
    workSchedulerService_->ClearExecFrequency();
    FrequencyInfo freqInfo = FrequencyInfo();
    freqInfo.SetWorkId(1);
    freqInfo.SetUid(300);
    freqInfo.SetInterval(86400000);
    workSchedulerService_->SetExecFrequencyInner(1001, freqInfo);

    auto result = workSchedulerService_->GetExecFrequency(300);
    EXPECT_NE(result, INVALID_VALUE);

    workSchedulerService_->ResetExecFrequencyWhenAppRemove(300);

    result = workSchedulerService_->GetExecFrequency(300);
    EXPECT_EQ(result, INVALID_VALUE);
    workSchedulerService_->ClearExecFrequency();
}

// ======================== DumpAppGroup Edge Cases ========================

/**
 * @tc.name: DumpAppGroup_Params_001
 * @tc.desc: Test DumpAppGroup with invalid group (0).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, DumpAppGroup_Params_001, TestSize.Level1)
{
    WorkStatus::ClearDumpAppGroup(1000);
    std::vector<std::string> argsInStr;
    std::string result;
    argsInStr.push_back("-group");
    argsInStr.push_back("1000");
    argsInStr.push_back("0");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    EXPECT_FALSE(result.empty());
    EXPECT_EQ(WorkStatus::GetDumpAppGroup(1000), INVALID_VALUE);
}

/**
 * @tc.name: DumpAppGroup_Params_002
 * @tc.desc: Test DumpAppGroup with negative group.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, DumpAppGroup_Params_002, TestSize.Level1)
{
    WorkStatus::ClearDumpAppGroup(1000);
    std::vector<std::string> argsInStr;
    std::string result;
    argsInStr.push_back("-group");
    argsInStr.push_back("1000");
    argsInStr.push_back("-5");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    EXPECT_FALSE(result.empty());
    EXPECT_EQ(WorkStatus::GetDumpAppGroup(1000), INVALID_VALUE);
}

/**
 * @tc.name: DumpAppGroup_Params_003
 * @tc.desc: Test DumpAppGroup with INVALID_VALUE group (clears group).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, DumpAppGroup_Params_003, TestSize.Level1)
{
    WorkStatus::AddDumpAppGroup(1000, 20);
    EXPECT_EQ(WorkStatus::GetDumpAppGroup(1000), 20);

    std::vector<std::string> argsInStr;
    std::string result;
    argsInStr.push_back("-group");
    argsInStr.push_back("1000");
    argsInStr.push_back(std::to_string(INVALID_VALUE));
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    EXPECT_EQ(WorkStatus::GetDumpAppGroup(1000), INVALID_VALUE);
    WorkStatus::ClearDumpAppGroup(1000);
}

/**
 * @tc.name: DumpAppGroup_Params_004
 * @tc.desc: Test DumpAppGroup with valid group sets app group.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, DumpAppGroup_Params_004, TestSize.Level1)
{
    WorkStatus::ClearDumpAppGroup(1000);
    std::vector<std::string> argsInStr;
    std::string result;
    argsInStr.push_back("-group");
    argsInStr.push_back("1000");
    argsInStr.push_back("10");
    workSchedulerService_->DumpProcessForEngMode(argsInStr, result);
    EXPECT_EQ(WorkStatus::GetDumpAppGroup(1000), 10);
    WorkStatus::ClearDumpAppGroup(1000);
}

// ======================== InitPersistedInfos Tests ========================

/**
 * @tc.name: InitPersistedInfos_002
 * @tc.desc: Test InitPersistedInfos when file exists but has no frequency_infos key.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, InitPersistedInfos_002, TestSize.Level1)
{
    const char* dirPath = "/data/service/el1/public/WorkScheduler";
    const char* filePath = "/data/service/el1/public/WorkScheduler/persisted_info";
    if (mkdir(dirPath, 0755) != 0 && errno != EEXIST) {
        GTEST_SKIP() << "Cannot create directory: " << dirPath;
    }
    FILE* fp = fopen(filePath, "w");
    if (fp == nullptr) {
        GTEST_SKIP() << "Cannot write file: " << filePath;
    }
    const char* jsonContent = "{\"other_key\":[]}";
    fputs(jsonContent, fp);
    fclose(fp);

    workSchedulerService_->ClearExecFrequency();
    workSchedulerService_->InitPersistedInfos();
    auto result = workSchedulerService_->GetExecFrequency(100);
    EXPECT_EQ(result, INVALID_VALUE);
    workSchedulerService_->ClearExecFrequency();
    remove(filePath);
}

/**
 * @tc.name: InitPersistedInfos_003
 * @tc.desc: Test InitPersistedInfos when file exists with empty frequency_infos.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WorkSchedulerServiceTest, InitPersistedInfos_003, TestSize.Level1)
{
    const char* dirPath = "/data/service/el1/public/WorkScheduler";
    const char* filePath = "/data/service/el1/public/WorkScheduler/persisted_info";
    if (mkdir(dirPath, 0755) != 0 && errno != EEXIST) {
        GTEST_SKIP() << "Cannot create directory: " << dirPath;
    }
    FILE* fp = fopen(filePath, "w");
    if (fp == nullptr) {
        GTEST_SKIP() << "Cannot write file: " << filePath;
    }
    const char* jsonContent = "{\"frequency_infos\":{}}";
    fputs(jsonContent, fp);
    fclose(fp);

    workSchedulerService_->ClearExecFrequency();
    workSchedulerService_->InitPersistedInfos();
    auto result = workSchedulerService_->GetExecFrequency(100);
    EXPECT_EQ(result, INVALID_VALUE);
    workSchedulerService_->ClearExecFrequency();
    remove(filePath);
}

/**
 * @tc.name: StartGuardThread_001
 * @tc.desc: Test StartGuardThread is no-op when guard thread already exists.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, StartGuardThread_001, TestSize.Level1)
{
    workSchedulerService_->guardThread_ = nullptr;
    workSchedulerService_->StartGuardThread();
    auto firstThread = workSchedulerService_->guardThread_;
    workSchedulerService_->StartGuardThread();
    EXPECT_EQ(workSchedulerService_->guardThread_, firstThread);
    workSchedulerService_->StopGuardThread();
}

/**
 * @tc.name: StopGuardThread_001
 * @tc.desc: Test StopGuardThread stops and clears guard thread.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, StopGuardThread_001, TestSize.Level1)
{
    workSchedulerService_->guardThread_ = nullptr;
    workSchedulerService_->StartGuardThread();
    EXPECT_NE(workSchedulerService_->guardThread_, nullptr);
    workSchedulerService_->StopGuardThread();
    EXPECT_EQ(workSchedulerService_->guardThread_, nullptr);
}

/**
 * @tc.name: AddDeepIdleTimeToMap_001
 * @tc.desc: Test AddDeepIdleTimeToMap adds and updates entries.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, AddDeepIdleTimeToMap_001, TestSize.Level1)
{
    workSchedulerService_->deepIdleTimeMap_.clear();
    workSchedulerService_->AddDeepIdleTimeToMap(100, 1800000, 10000);
    EXPECT_EQ(workSchedulerService_->HasDeepIdleTime(), true);
    auto map = workSchedulerService_->GetDeepIdleTimeMap();
    EXPECT_EQ(map.count(100), 1);
    EXPECT_EQ(map.at(100).first, 1800000);
    workSchedulerService_->AddDeepIdleTimeToMap(100, 3600000, 10000);
    map = workSchedulerService_->GetDeepIdleTimeMap();
    EXPECT_EQ(map.at(100).first, 3600000);
    workSchedulerService_->deepIdleTimeMap_.clear();
}

/**
 * @tc.name: RemoveDeepIdleTimeToMap_001
 * @tc.desc: Test RemoveDeepIdleTimeToMap erases entry from map.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, RemoveDeepIdleTimeToMap_001, TestSize.Level1)
{
    workSchedulerService_->deepIdleTimeMap_.clear();
    workSchedulerService_->AddDeepIdleTimeToMap(200, 1800000, 20000);
    EXPECT_EQ(workSchedulerService_->HasDeepIdleTime(), true);
    workSchedulerService_->RemoveDeepIdleTimeToMap(200);
    EXPECT_EQ(workSchedulerService_->HasDeepIdleTime(), false);
}

/**
 * @tc.name: InsertRemovePreinstalledBundles_001
 * @tc.desc: Test InsertPreinstalledBundles and RemovePreinstalledBundles.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, InsertRemovePreinstalledBundles_001, TestSize.Level1)
{
    workSchedulerService_->preinstalledBundles_.clear();
    workSchedulerService_->InsertPreinstalledBundles("com.test.preinstall");
    EXPECT_EQ(workSchedulerService_->IsPreinstalledBundle("com.test.preinstall"), true);
    workSchedulerService_->RemovePreinstalledBundles("com.test.preinstall");
    EXPECT_EQ(workSchedulerService_->IsPreinstalledBundle("com.test.preinstall"), false);
}

/**
 * @tc.name: GetClearExemptionBundles_001
 * @tc.desc: Test GetExemptionBundles and ClearExemptionBundles.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, GetClearExemptionBundles_001, TestSize.Level1)
{
    workSchedulerService_->ClearExemptionBundles();
    workSchedulerService_->InsertExemptionBundles("com.test.exempt");
    auto bundles = workSchedulerService_->GetExemptionBundles();
    EXPECT_EQ(bundles.count("com.test.exempt"), 1);
    workSchedulerService_->ClearExemptionBundles();
    bundles = workSchedulerService_->GetExemptionBundles();
    EXPECT_EQ(bundles.size(), 0);
}

/**
 * @tc.name: SetMinTimeCycle_001
 * @tc.desc: Test SetMinTimeCycle updates value.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, SetMinTimeCycle_001, TestSize.Level1)
{
    workSchedulerService_->SetMinTimeCycle(5000);
    EXPECT_EQ(workSchedulerService_->minTimeCycle_, 5000);
}

/**
 * @tc.name: RemovePersistedMap_001
 * @tc.desc: Test RemovePersistedMap erases entry.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, RemovePersistedMap_001, TestSize.Level1)
{
    workSchedulerService_->persistedMap_.clear();
    workSchedulerService_->persistedMap_.emplace("test_work_100", std::make_shared<WorkInfo>());
    EXPECT_EQ(workSchedulerService_->persistedMap_.count("test_work_100"), 1);
    workSchedulerService_->RemovePersistedMap("test_work_100");
    EXPECT_EQ(workSchedulerService_->persistedMap_.count("test_work_100"), 0);
}

/**
 * @tc.name: StopDeepIdleWorks_NotReady_001
 * @tc.desc: Test StopDeepIdleWorks returns E_SERVICE_NOT_READY when not ready.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, StopDeepIdleWorks_NotReady_001, TestSize.Level1)
{
    workSchedulerService_->ready_ = false;
    int32_t ret = workSchedulerService_->StopDeepIdleWorks();
    EXPECT_EQ(ret, E_SERVICE_NOT_READY);
}

/**
 * @tc.name: StopDeepIdleWorks_NoWorks_001
 * @tc.desc: Test StopDeepIdleWorks returns ERR_OK when no deep idle works.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, StopDeepIdleWorks_NoWorks_001, TestSize.Level1)
{
    workSchedulerService_->ready_ = true;
    if (workSchedulerService_->workPolicyManager_ == nullptr) {
        workSchedulerService_->workPolicyManager_ = std::make_shared<WorkPolicyManager>(workSchedulerService_);
    }
    workSchedulerService_->workPolicyManager_->uidQueueMap_.clear();
    int32_t ret = workSchedulerService_->StopDeepIdleWorks();
    EXPECT_EQ(ret, ERR_OK);
}

/**
 * @tc.name: HandleDeepIdleMsg_NotReady_001
 * @tc.desc: Test HandleDeepIdleMsg returns early when not ready.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, HandleDeepIdleMsg_NotReady_001, TestSize.Level1)
{
    workSchedulerService_->ready_ = false;
    auto oldFunc = SaWorkIntfManager::GetInstance().onConditionChanged_;
    SaWorkIntfManager::GetInstance().onConditionChanged_ = CaptureDeepIdleCondition;
    g_deepIdleConditionCallCount = 0;
    workSchedulerService_->HandleDeepIdleMsg(0);
    EXPECT_EQ(g_deepIdleConditionCallCount, 0);
    SaWorkIntfManager::GetInstance().onConditionChanged_ = oldFunc;
}

/**
 * @tc.name: TriggerWorkIfConditionReady_001
 * @tc.desc: Test TriggerWorkIfConditionReady executes without crash.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, TriggerWorkIfConditionReady_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->ready_ = true;
    if (service->workQueueManager_ == nullptr) {
        service->workQueueManager_ = std::make_shared<WorkQueueManager>(service);
    }
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    WorkInfo workinfo;
    workinfo.SetWorkId(50000);
    workinfo.SetElement("com.test.trigger", "TriggerAbility");
    workinfo.RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_LOW_OR_OKAY);
    auto workStatus = std::make_shared<WorkStatus>(workinfo, 40000);
    service->workPolicyManager_->AddWork(workStatus, 40000);

    auto oldFunc = SaWorkIntfManager::GetInstance().onConditionChanged_;
    SaWorkIntfManager::GetInstance().onConditionChanged_ = CaptureDeepIdleCondition;
    g_deepIdleConditionCallCount = 0;
    service->TriggerWorkIfConditionReady();

    EXPECT_GE(g_deepIdleConditionCallCount, 1);
    SaWorkIntfManager::GetInstance().onConditionChanged_ = oldFunc;
    service->workPolicyManager_->uidQueueMap_.clear();
}

/**
 * @tc.name: IsLastWorkTimeout_NotReady_001
 * @tc.desc: Test IsLastWorkTimeout returns E_SERVICE_NOT_READY when not ready.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, IsLastWorkTimeout_NotReady_001, TestSize.Level1)
{
    workSchedulerService_->ready_ = false;
    bool result = true;
    int32_t ret = workSchedulerService_->IsLastWorkTimeout(99999, result);
    EXPECT_EQ(ret, E_SERVICE_NOT_READY);
}

/**
 * @tc.name: ObtainAllWorks_NotReady_001
 * @tc.desc: Test ObtainAllWorks returns E_SERVICE_NOT_READY when not ready.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, ObtainAllWorks_NotReady_001, TestSize.Level1)
{
    workSchedulerService_->ready_ = false;
    std::vector<WorkInfo> workInfos;
    int32_t ret = workSchedulerService_->ObtainAllWorks(workInfos);
    EXPECT_EQ(ret, E_SERVICE_NOT_READY);
}

/**
 * @tc.name: GetWorkStatus_NotReady_001
 * @tc.desc: Test GetWorkStatus returns E_SERVICE_NOT_READY when not ready.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, GetWorkStatus_NotReady_001, TestSize.Level1)
{
    workSchedulerService_->ready_ = false;
    WorkInfo workInfo;
    int32_t ret = workSchedulerService_->GetWorkStatus(99999, workInfo);
    EXPECT_EQ(ret, E_SERVICE_NOT_READY);
}

/**
 * @tc.name: GetAllRunningWorks_NotReady_001
 * @tc.desc: Test GetAllRunningWorks returns E_SERVICE_NOT_READY when not ready.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, GetAllRunningWorks_NotReady_001, TestSize.Level1)
{
    workSchedulerService_->ready_ = false;
    std::vector<WorkInfo> workInfos;
    int32_t ret = workSchedulerService_->GetAllRunningWorks(workInfos);
    EXPECT_EQ(ret, E_SERVICE_NOT_READY);
}

/**
 * @tc.name: UpdateEffiResApplyInfo_001
 * @tc.desc: Test UpdateEffiResApplyInfo add and remove uid.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, UpdateEffiResApplyInfo_001, TestSize.Level1)
{
    workSchedulerService_->UpdateEffiResApplyInfo(55555, true);
    EXPECT_EQ(workSchedulerService_->CheckEffiResApplyInfo(55555), true);
    workSchedulerService_->UpdateEffiResApplyInfo(55555, false);
    EXPECT_EQ(workSchedulerService_->CheckEffiResApplyInfo(55555), false);
}

/**
 * @tc.name: DumpEffiResApplyUid_001
 * @tc.desc: Test DumpEffiResApplyUid with empty whitelist returns "[]".
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, DumpEffiResApplyUid_001, TestSize.Level1)
{
    workSchedulerService_->whitelist_.clear();
    std::string ret = workSchedulerService_->DumpEffiResApplyUid();
    EXPECT_EQ(ret, "[]");
}

/**
 * @tc.name: DumpEffiResApplyUid_002
 * @tc.desc: Test DumpEffiResApplyUid with non-empty whitelist returns uid string.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, DumpEffiResApplyUid_002, TestSize.Level1)
{
    workSchedulerService_->whitelist_.clear();
    workSchedulerService_->UpdateEffiResApplyInfo(11111, true);
    workSchedulerService_->UpdateEffiResApplyInfo(22222, true);
    std::string ret = workSchedulerService_->DumpEffiResApplyUid();
    EXPECT_NE(ret.find("11111"), std::string::npos);
    EXPECT_NE(ret.find("22222"), std::string::npos);
    workSchedulerService_->whitelist_.clear();
}

/**
 * @tc.name: HandleDeepIdleMsg_Ready_001
 * @tc.desc: Test HandleDeepIdleMsg with ready=true and DEFAULT_SA_ID.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, HandleDeepIdleMsg_Ready_001, TestSize.Level1)
{
    workSchedulerService_->ready_ = true;
    if (workSchedulerService_->workQueueManager_ == nullptr) {
        workSchedulerService_->workQueueManager_ = std::make_shared<WorkQueueManager>(workSchedulerService_);
    }
    auto oldFunc = SaWorkIntfManager::GetInstance().onConditionChanged_;
    SaWorkIntfManager::GetInstance().onConditionChanged_ = CaptureDeepIdleCondition;
    g_deepIdleConditionCallCount = 0;
    workSchedulerService_->HandleDeepIdleMsg(0);
    EXPECT_EQ(g_deepIdleConditionCallCount, 1);
    EXPECT_EQ(g_deepIdleConditionType, WorkCondition::Type::DEEP_IDLE);
    ASSERT_NE(g_deepIdleCondition, nullptr);
    EXPECT_EQ(g_deepIdleCondition->enumVal, 0);
    EXPECT_TRUE(g_deepIdleCondition->boolVal);
    SaWorkIntfManager::GetInstance().onConditionChanged_ = oldFunc;
}

/**
 * @tc.name: HandleDeepIdleMsg_Ready_002
 * @tc.desc: Test HandleDeepIdleMsg with ready=true and non-default saId.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, HandleDeepIdleMsg_Ready_002, TestSize.Level1)
{
    workSchedulerService_->ready_ = true;
    if (workSchedulerService_->workQueueManager_ == nullptr) {
        workSchedulerService_->workQueueManager_ = std::make_shared<WorkQueueManager>(workSchedulerService_);
    }
    auto oldFunc = SaWorkIntfManager::GetInstance().onConditionChanged_;
    SaWorkIntfManager::GetInstance().onConditionChanged_ = CaptureDeepIdleCondition;
    g_deepIdleConditionCallCount = 0;
    workSchedulerService_->HandleDeepIdleMsg(500);
    EXPECT_EQ(g_deepIdleConditionCallCount, 1);
    EXPECT_EQ(g_deepIdleConditionType, WorkCondition::Type::DEEP_IDLE);
    ASSERT_NE(g_deepIdleCondition, nullptr);
    EXPECT_EQ(g_deepIdleCondition->enumVal, 500);
    EXPECT_TRUE(g_deepIdleCondition->boolVal);
    SaWorkIntfManager::GetInstance().onConditionChanged_ = oldFunc;
}

/**
 * @tc.name: SetWorkSchedulerConfig_NotReady_001
 * @tc.desc: Test SetWorkSchedulerConfig returns E_SERVICE_NOT_READY when not ready.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, SetWorkSchedulerConfig_NotReady_001, TestSize.Level1)
{
    workSchedulerService_->ready_ = false;
    int32_t ret = workSchedulerService_->SetWorkSchedulerConfig("{}", 0);
    EXPECT_EQ(ret, E_SERVICE_NOT_READY);
}

/**
 * @tc.name: SetExecFrequency_NotSystemApp_001
 * @tc.desc: Test SetExecFrequency returns E_NOT_SYSTEM_APP.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, SetExecFrequency_NotSystemApp_001, TestSize.Level1)
{
    workSchedulerService_->ready_ = true;
    FrequencyInfo freqInfo;
    freqInfo.SetUid(99999);
    freqInfo.SetWorkId(99999);
    freqInfo.SetInterval(7200000);
    int32_t ret = workSchedulerService_->SetExecFrequency(freqInfo);
    EXPECT_EQ(ret, E_NOT_SYSTEM_APP);
}

/**
 * @tc.name: ResetExecFrequency_NotSystemApp_001
 * @tc.desc: Test ResetExecFrequency returns E_NOT_SYSTEM_APP.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, ResetExecFrequency_NotSystemApp_001, TestSize.Level1)
{
    workSchedulerService_->ready_ = true;
    int32_t ret = workSchedulerService_->ResetExecFrequency(99999);
    EXPECT_EQ(ret, E_NOT_SYSTEM_APP);
}

/**
 * @tc.name: StopWork_WorkNotExist_001
 * @tc.desc: Test StopWork returns E_WORK_NOT_EXIST_FAILED when workStatus is null.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, StopWork_WorkNotExist_001, TestSize.Level1)
{
    workSchedulerService_->ready_ = true;
    workSchedulerService_->checkBundle_ = false;
    WorkInfo workInfo;
    workInfo.SetWorkId(88888);
    int32_t ret = workSchedulerService_->StopWork(workInfo);
    EXPECT_EQ(ret, E_WORK_NOT_EXIST_FAILED);
}

/**
 * @tc.name: StopAndCancelWork_WorkNotExist_001
 * @tc.desc: Test StopAndCancelWork returns E_WORK_NOT_EXIST_FAILED when workStatus is null.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, StopAndCancelWork_WorkNotExist_001, TestSize.Level1)
{
    workSchedulerService_->ready_ = true;
    workSchedulerService_->checkBundle_ = false;
    WorkInfo workInfo;
    workInfo.SetWorkId(88889);
    int32_t ret = workSchedulerService_->StopAndCancelWork(workInfo);
    EXPECT_EQ(ret, E_WORK_NOT_EXIST_FAILED);
}

/**
 * @tc.name: CheckPerformanceSensitiveCondition_001
 * @tc.desc: Test CheckPerformanceSensitiveCondition returns true when not performance sensitive.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, CheckPerformanceSensitiveCondition_001, TestSize.Level1)
{
    WorkInfo workInfo;
    workInfo.SetWorkId(20001);
    workInfo.SetElement("com.test.perf", "PerfAbility");
    bool ret = workSchedulerService_->CheckPerformanceSensitiveCondition(workInfo);
    EXPECT_TRUE(ret);
}

/**
 * @tc.name: CheckPerformanceSensitiveCondition_002
 * @tc.desc: Test CheckPerformanceSensitiveCondition returns false when perf sensitive without deepIdle and charging.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, CheckPerformanceSensitiveCondition_002, TestSize.Level1)
{
    WorkInfo workInfo;
    workInfo.SetWorkId(20002);
    workInfo.SetElement("com.test.perf", "PerfAbility");
    workInfo.RequestPerformanceSensitive(true);
    bool ret = workSchedulerService_->CheckPerformanceSensitiveCondition(workInfo);
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: CheckPerformanceSensitiveCondition_003
 * @tc.desc: Test CheckPerformanceSensitiveCondition returns true when perf sensitive with deepIdle and charging.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, CheckPerformanceSensitiveCondition_003, TestSize.Level1)
{
    WorkInfo workInfo;
    workInfo.SetWorkId(20003);
    workInfo.SetElement("com.test.perf", "PerfAbility");
    workInfo.RequestPerformanceSensitive(true);
    workInfo.RequestDeepIdle(true);
    workInfo.RequestChargerType(true, WorkCondition::Charger::CHARGING_PLUGGED_AC);
    bool ret = workSchedulerService_->CheckPerformanceSensitiveCondition(workInfo);
    EXPECT_TRUE(ret);
}

/**
 * @tc.name: CheckPerformanceSensitiveCondition_004
 * @tc.desc: Test CheckPerformanceSensitiveCondition returns false when repeat cycle time less than 24h.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, CheckPerformanceSensitiveCondition_004, TestSize.Level1)
{
    WorkInfo workInfo;
    workInfo.SetWorkId(20004);
    workInfo.SetElement("com.test.perf", "PerfAbility");
    workInfo.RequestPerformanceSensitive(true);
    workInfo.RequestDeepIdle(true);
    workInfo.RequestChargerType(true, WorkCondition::Charger::CHARGING_PLUGGED_AC);
    workInfo.RequestRepeatCycle(60 * 60 * 1000);
    bool ret = workSchedulerService_->CheckPerformanceSensitiveCondition(workInfo);
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: CheckPerformanceSensitiveCondition_005
 * @tc.desc: Test CheckPerformanceSensitiveCondition returns true when repeat cycle time >= 24h.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, CheckPerformanceSensitiveCondition_005, TestSize.Level1)
{
    WorkInfo workInfo;
    workInfo.SetWorkId(20005);
    workInfo.SetElement("com.test.perf", "PerfAbility");
    workInfo.RequestPerformanceSensitive(true);
    workInfo.RequestDeepIdle(true);
    workInfo.RequestChargerType(true, WorkCondition::Charger::CHARGING_PLUGGED_AC);
    workInfo.RequestRepeatCycle(ONE_DAY_MS);
    bool ret = workSchedulerService_->CheckPerformanceSensitiveCondition(workInfo);
    EXPECT_TRUE(ret);
}

/**
 * @tc.name: ClearDeepIdleExtraConditions_001
 * @tc.desc: Test ClearDeepIdleExtraConditions erases extra conditions in deep idle.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, ClearDeepIdleExtraConditions_001, TestSize.Level1)
{
    WorkInfo workInfo;
    workInfo.SetWorkId(20006);
    workInfo.SetElement("com.test.deepidle", "DeepIdleAbility");
    workInfo.RequestDeepIdle(true);
    workInfo.RequestChargerType(true, WorkCondition::Charger::CHARGING_PLUGGED_AC);
    workInfo.RequestBatteryLevel(50);
    workInfo.RequestBatteryStatus(WorkCondition::BatteryStatus::BATTERY_STATUS_LOW_OR_OKAY);
    workInfo.SetDeepIdleTime(1000);

    workInfo.ClearDeepIdleExtraConditions();

    EXPECT_EQ(workInfo.GetDeepIdle(), WorkCondition::DeepIdle::DEEP_IDLE_IN);
    EXPECT_EQ(workInfo.GetDeepIdleTime(), 0);
    const auto &conditions = workInfo.GetConditionMapRef();
    EXPECT_EQ(conditions.count(WorkCondition::Type::CHARGER), 0);
    EXPECT_EQ(conditions.count(WorkCondition::Type::BATTERY_LEVEL), 0);
    EXPECT_EQ(conditions.count(WorkCondition::Type::BATTERY_STATUS), 0);
    EXPECT_EQ(conditions.count(WorkCondition::Type::DEEP_IDLE), 1);
}

/**
 * @tc.name: ClearDeepIdleExtraConditions_002
 * @tc.desc: Test ClearDeepIdleExtraConditions keeps conditions when not in deep idle.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, ClearDeepIdleExtraConditions_002, TestSize.Level1)
{
    WorkInfo workInfo;
    workInfo.SetWorkId(20007);
    workInfo.SetElement("com.test.deepidle", "DeepIdleAbility");
    workInfo.RequestDeepIdle(false);
    workInfo.RequestChargerType(true, WorkCondition::Charger::CHARGING_PLUGGED_AC);
    workInfo.RequestBatteryLevel(50);
    workInfo.RequestBatteryStatus(WorkCondition::BatteryStatus::BATTERY_STATUS_LOW_OR_OKAY);
    workInfo.SetDeepIdleTime(1000);

    workInfo.ClearDeepIdleExtraConditions();

    EXPECT_EQ(workInfo.GetDeepIdle(), WorkCondition::DeepIdle::DEEP_IDLE_OUT);
    EXPECT_EQ(workInfo.GetDeepIdleTime(), 1000);
    const auto &conditions = workInfo.GetConditionMapRef();
    EXPECT_EQ(conditions.count(WorkCondition::Type::CHARGER), 1);
    EXPECT_EQ(conditions.count(WorkCondition::Type::BATTERY_LEVEL), 1);
    EXPECT_EQ(conditions.count(WorkCondition::Type::BATTERY_STATUS), 1);
}

/**
 * @tc.name: OnStop_001
 * @tc.desc: Test WorkSchedulerService OnStop resets service state.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, OnStop_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->OnStop();
    EXPECT_FALSE(service->ready_.load());
}

/**
 * @tc.name: StartWorkInner_Persisted_001
 * @tc.desc: Test StartWorkInner persists work when IsPersisted is true.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, StartWorkInner_Persisted_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->ready_ = true;
    service->checkBundle_ = false;
    service->persistedMap_.clear();
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    if (service->workPolicyManager_->workConnManager_ == nullptr) {
        service->workPolicyManager_->workConnManager_ = std::make_shared<WorkConnManager>();
    }
    if (service->workQueueManager_ == nullptr) {
        service->workQueueManager_ = std::make_shared<WorkQueueManager>(service);
    }
    WorkInfo workinfo;
    workinfo.SetWorkId(30001);
    workinfo.SetElement("com.test.persisted", "PersistedAbility");
    workinfo.RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_LOW_OR_OKAY);
    workinfo.RequestPersisted(true);
    int32_t uid = 30001;
    int32_t ret = service->StartWorkInner(workinfo, uid);
    EXPECT_EQ(ret, ERR_OK);
    EXPECT_GE(service->persistedMap_.size(), 1);
    service->persistedMap_.clear();
    service->workPolicyManager_->uidQueueMap_.clear();
    service->ready_ = false;
}

/**
 * @tc.name: AddWorkInner_001
 * @tc.desc: Test AddWorkInner returns early when CheckPerformanceSensitiveCondition fails.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, AddWorkInner_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    WorkInfo workinfo;
    workinfo.SetWorkId(30002);
    workinfo.SetElement("com.test.addworkinner1", "AddWorkInnerAbility1");
    workinfo.RefreshUid(30002);
    workinfo.RequestPerformanceSensitive(true);
    service->AddWorkInner(workinfo);
    auto wpm = service->GetWorkPolicyManager();
    EXPECT_EQ(wpm->uidQueueMap_.count(30002), 0);
}

/**
 * @tc.name: AddWorkInner_002
 * @tc.desc: Test AddWorkInner logs error when uid is invalid.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, AddWorkInner_002, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    WorkInfo workinfo;
    workinfo.SetWorkId(30003);
    workinfo.SetElement("com.test.addworkinner2", "AddWorkInnerAbility2");
    workinfo.uid_ = -1;
    service->AddWorkInner(workinfo);
    auto wpm = service->GetWorkPolicyManager();
    EXPECT_EQ(wpm->uidQueueMap_.count(-1), 0);
}

/**
 * @tc.name: StopWorkForInner_002
 * @tc.desc: Test StopWorkForInner calls StopWorkInner when workStatus found.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, StopWorkForInner_002, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->ready_ = true;
    GetNativeToken(PUSH_SERVICE_NAME);
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    if (service->workPolicyManager_->workConnManager_ == nullptr) {
        service->workPolicyManager_->workConnManager_ = std::make_shared<WorkConnManager>();
    }
    service->workPolicyManager_->uidQueueMap_.clear();
    int32_t uid = 40000;
    WorkInfo workinfo;
    workinfo.SetWorkId(40001);
    workinfo.SetElement("com.test.stopworkinner", "StopWorkInnerAbility");
    workinfo.RefreshUid(uid);
    workinfo.RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_LOW_OR_OKAY);
    auto workStatus = std::make_shared<WorkStatus>(workinfo, uid);
    service->workPolicyManager_->AddWork(workStatus, uid);

    int32_t ret = service->StopWorkForInner(workinfo, false);
    EXPECT_EQ(ret, ERR_OK);
    service->workPolicyManager_->uidQueueMap_.clear();
    GetNativeToken(BGTASK_SERVICE_NAME);
    service->ready_ = false;
}

/**
 * @tc.name: StopAndCancelWork_Success_001
 * @tc.desc: Test StopAndCancelWork returns ERR_OK when workStatus found.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, StopAndCancelWork_Success_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->ready_ = true;
    service->checkBundle_ = false;
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    if (service->workPolicyManager_->workConnManager_ == nullptr) {
        service->workPolicyManager_->workConnManager_ = std::make_shared<WorkConnManager>();
    }
    if (service->workQueueManager_ == nullptr) {
        service->workQueueManager_ = std::make_shared<WorkQueueManager>(service);
    }
    service->workPolicyManager_->uidQueueMap_.clear();
    int32_t uid = IPCSkeleton::GetCallingAppUid();
    WorkInfo workinfo;
    workinfo.SetWorkId(40010);
    workinfo.SetElement("com.test.stopcancel", "StopCancelAbility");
    workinfo.RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_LOW_OR_OKAY);
    auto workStatus = std::make_shared<WorkStatus>(workinfo, uid);
    service->workPolicyManager_->AddWork(workStatus, uid);

    int32_t ret = service->StopAndCancelWork(workinfo);
    EXPECT_EQ(ret, ERR_OK);
    service->workPolicyManager_->uidQueueMap_.clear();
    service->ready_ = false;
}

/**
 * @tc.name: WatchdogTimeOut_001
 * @tc.desc: Test WatchdogTimeOut calls StopWorkInner with isTimeOut true.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, WatchdogTimeOut_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->ready_ = true;
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    service->workPolicyManager_->workConnManager_ = std::make_shared<MockStopWorkConnManager>();
    if (service->workQueueManager_ == nullptr) {
        service->workQueueManager_ = std::make_shared<WorkQueueManager>(service);
    }
    service->workPolicyManager_->uidQueueMap_.clear();
    int32_t uid = 40020;
    WorkInfo workinfo;
    workinfo.SetWorkId(40020);
    workinfo.SetElement("com.test.watchdogtimeout", "WatchdogTimeoutAbility");
    workinfo.RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_LOW_OR_OKAY);
    auto workStatus = std::make_shared<WorkStatus>(workinfo, uid);
    workStatus->MarkStatus(WorkStatus::Status::RUNNING);
    service->workPolicyManager_->AddWork(workStatus, uid);

    service->WatchdogTimeOut(workStatus);
    EXPECT_FALSE(workStatus->IsRunning());
    service->workPolicyManager_->uidQueueMap_.clear();
    service->ready_ = false;
}

/**
 * @tc.name: StopAndClearWorksByUid_Persisted_001
 * @tc.desc: Test StopAndClearWorksByUid erases persisted work from persistedMap.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, StopAndClearWorksByUid_Persisted_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->ready_ = true;
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    if (service->workPolicyManager_->workConnManager_ == nullptr) {
        service->workPolicyManager_->workConnManager_ = std::make_shared<WorkConnManager>();
    }
    if (service->workQueueManager_ == nullptr) {
        service->workQueueManager_ = std::make_shared<WorkQueueManager>(service);
    }
    service->workPolicyManager_->uidQueueMap_.clear();
    service->persistedMap_.clear();
    int32_t uid = 40030;
    WorkInfo workinfo;
    workinfo.SetWorkId(40030);
    workinfo.SetElement("com.test.stopclear", "StopClearAbility");
    workinfo.RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_LOW_OR_OKAY);
    workinfo.RequestPersisted(true);
    auto workStatus = std::make_shared<WorkStatus>(workinfo, uid);
    service->workPolicyManager_->AddWork(workStatus, uid);
    service->persistedMap_.emplace(workStatus->workId_, workStatus->workInfo_);
    EXPECT_EQ(service->persistedMap_.count(workStatus->workId_), 1);

    bool ret = service->StopAndClearWorksByUid(uid);
    EXPECT_TRUE(ret);
    EXPECT_EQ(service->persistedMap_.count(workStatus->workId_), 0);
    service->workPolicyManager_->uidQueueMap_.clear();
    service->persistedMap_.clear();
    service->ready_ = false;
}

/**
 * @tc.name: GetAllRunningWorks_Success_001
 * @tc.desc: Test GetAllRunningWorks returns ERR_OK when ready and process name valid.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, GetAllRunningWorks_Success_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->ready_ = true;
    GetNativeToken(BGTASK_SERVICE_NAME);
    std::vector<WorkInfo> workInfos;
    int32_t ret = service->GetAllRunningWorks(workInfos);
    EXPECT_EQ(ret, ERR_OK);
    GetNativeToken(BGTASK_SERVICE_NAME);
    service->ready_ = false;
}

/**
 * @tc.name: UpdateWorkBeforeRealStart_Persisted_001
 * @tc.desc: Test UpdateWorkBeforeRealStart erases persistedMap when work needs remove.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, UpdateWorkBeforeRealStart_Persisted_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    if (service->workQueueManager_ == nullptr) {
        service->workQueueManager_ = std::make_shared<WorkQueueManager>(service);
    }
    service->persistedMap_.clear();
    int32_t uid = 40040;
    WorkInfo workinfo;
    workinfo.SetWorkId(40040);
    workinfo.SetElement("com.test.updatebefore", "UpdateBeforeAbility");
    workinfo.RequestPersisted(true);
    auto workStatus = std::make_shared<WorkStatus>(workinfo, uid);
    workStatus->conditionMap_.clear();
    service->persistedMap_.emplace(workStatus->workId_, workStatus->workInfo_);
    EXPECT_EQ(service->persistedMap_.count(workStatus->workId_), 1);

    service->UpdateWorkBeforeRealStart(workStatus);
    EXPECT_EQ(service->persistedMap_.count(workStatus->workId_), 0);
    service->persistedMap_.clear();
}

/**
 * @tc.name: DumpUsageForUserMode_001
 * @tc.desc: Test DumpUsageForUserMode appends usage text to result.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, DumpUsageForUserMode_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    std::string result;
    service->DumpUsageForUserMode(result);
    const std::string expected = "usage: workscheduler dump [<options>]\n"
        "    -h: show the help.\n"
        "    -t (bundleName) (abilityName): trigger the bundleName all works.\n"
        "    -s (saId) (uId): load or report sa.\n";
    EXPECT_EQ(result, expected);
}

/**
 * @tc.name: DumpProcessForUserMode_Help_001
 * @tc.desc: Test DumpProcessForUserMode calls DumpUsageForUserMode when args empty or -h.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, DumpProcessForUserMode_Help_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    const std::string expected = "usage: workscheduler dump [<options>]\n"
        "    -h: show the help.\n"
        "    -t (bundleName) (abilityName): trigger the bundleName all works.\n"
        "    -s (saId) (uId): load or report sa.\n";

    std::vector<std::string> emptyArgs;
    std::string result1;
    service->DumpProcessForUserMode(emptyArgs, result1);
    EXPECT_EQ(result1, expected);

    std::vector<std::string> helpArgs = {"-h"};
    std::string result2;
    service->DumpProcessForUserMode(helpArgs, result2);
    EXPECT_EQ(result2, expected);
    EXPECT_EQ(result2, result1);
}

/**
 * @tc.name: DumpParamSet_001
 * @tc.desc: Test DumpParamSet returns error when value is not digit.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, DumpParamSet_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    std::string key = "-memory";
    std::string value = "abc";
    std::string result;
    service->DumpParamSet(key, value, result);
    EXPECT_EQ(result, "Error params.");
}

/**
 * @tc.name: DumpParamSet_002
 * @tc.desc: Test DumpParamSet handles -nap key.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, DumpParamSet_002, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
#ifdef DEVICE_STANDBY_ENABLE
    if (service->workQueueManager_ == nullptr) {
        service->workQueueManager_ = std::make_shared<WorkQueueManager>(service);
    }
    if (service->standbyStateObserver_ == nullptr) {
        service->standbyStateObserver_ =
            new (std::nothrow) WorkStandbyStateChangeCallback(service->workQueueManager_);
    }
#endif
    std::string key = "-nap";
    std::string value = "1";
    std::string result;
    service->DumpParamSet(key, value, result);
    EXPECT_TRUE(result.empty());
}

/**
 * @tc.name: DumpParamSet_003
 * @tc.desc: Test DumpParamSet handles -thermalLevel key.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, DumpParamSet_003, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    std::string key = "-thermalLevel";
    std::string value = "5";
    std::string result;
    service->DumpParamSet(key, value, result);
    EXPECT_EQ(result, "Set thermal level success.");
}

/**
 * @tc.name: DumpParamSet_004
 * @tc.desc: Test DumpParamSet handles -high_perf_duration key.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, DumpParamSet_004, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    uint64_t originalDuration = WorkStatus::GetHighPerfDuration();
    std::string key = "-high_perf_duration";
    std::string value = "300000";
    std::string result;
    service->DumpParamSet(key, value, result);
    EXPECT_EQ(result, "Set high perf duration success.");
    EXPECT_EQ(WorkStatus::GetHighPerfDuration(), 300000u);
    WorkStatus::SetHighPerfDuration(originalDuration);
}

/**
 * @tc.name: DumpParamSet_005
 * @tc.desc: Test DumpParamSet handles -idle_time key.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, DumpParamSet_005, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    if (service->workQueueManager_ == nullptr) {
        service->workQueueManager_ = std::make_shared<WorkQueueManager>(service);
    }
    std::string key = "-idle_time";
    std::string value = "10000";
    std::string result;
    service->DumpParamSet(key, value, result);
#ifdef CAR_PLATFORM
    EXPECT_EQ(result.empty(), true);
#else
    EXPECT_EQ(result, "Set deep idle screen off time success.");
#endif
}

/**
 * @tc.name: PauseRunningWorks_Success_001
 * @tc.desc: Test PauseRunningWorks calls workPolicyManager_ when token valid.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, PauseRunningWorks_Success_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    GetNativeToken(BGTASK_SERVICE_NAME);
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    if (service->workPolicyManager_->workConnManager_ == nullptr) {
        service->workPolicyManager_->workConnManager_ = std::make_shared<WorkConnManager>();
    }
    int32_t ret = service->PauseRunningWorks(40050);
    EXPECT_EQ(ret, E_UID_NO_MATCHING_WORK_ERR);
    GetNativeToken(BGTASK_SERVICE_NAME);
}

/**
 * @tc.name: ResumePausedWorks_Success_001
 * @tc.desc: Test ResumePausedWorks calls workPolicyManager_ when token valid.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, ResumePausedWorks_Success_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    GetNativeToken(BGTASK_SERVICE_NAME);
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    if (service->workPolicyManager_->workConnManager_ == nullptr) {
        service->workPolicyManager_->workConnManager_ = std::make_shared<WorkConnManager>();
    }
    int32_t ret = service->ResumePausedWorks(40051);
    EXPECT_EQ(ret, E_UID_NO_MATCHING_WORK_ERR);
    GetNativeToken(BGTASK_SERVICE_NAME);
}

/**
 * @tc.name: StopDeepIdleWorks_Success_001
 * @tc.desc: Test StopDeepIdleWorks stops running deep idle works.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, StopDeepIdleWorks_Success_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->ready_ = true;
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    if (service->workPolicyManager_->workConnManager_ == nullptr) {
        service->workPolicyManager_->workConnManager_ = std::make_shared<WorkConnManager>();
    }
    if (service->workQueueManager_ == nullptr) {
        service->workQueueManager_ = std::make_shared<WorkQueueManager>(service);
    }
    service->workPolicyManager_->uidQueueMap_.clear();
    int32_t uid = 40060;
    WorkInfo workinfo;
    workinfo.SetWorkId(40060);
    workinfo.SetElement("com.test.deepidle_stop", "DeepIdleStopAbility");
    workinfo.RequestDeepIdle(true);
    workinfo.RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_LOW_OR_OKAY);
    auto workStatus = std::make_shared<WorkStatus>(workinfo, uid);
    workStatus->MarkStatus(WorkStatus::Status::RUNNING);
    service->workPolicyManager_->AddWork(workStatus, uid);

    int32_t ret = service->StopDeepIdleWorks();
    EXPECT_EQ(ret, ERR_OK);
    service->workPolicyManager_->uidQueueMap_.clear();
    service->ready_ = false;
}

/**
 * @tc.name: SetWorkSchedulerConfig_Success_001
 * @tc.desc: Test SetWorkSchedulerConfig returns ERR_OK when ready and token valid.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, SetWorkSchedulerConfig_Success_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->ready_ = true;
    GetNativeToken(BGTASK_SERVICE_NAME);
    int32_t ret = service->SetWorkSchedulerConfig("{}", 0);
    EXPECT_EQ(ret, ERR_OK);
    GetNativeToken(BGTASK_SERVICE_NAME);
    service->ready_ = false;
}

/**
 * @tc.name: DumpGetWorks_001
 * @tc.desc: Test DumpGetWorks returns param error when uid or workId empty.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, DumpGetWorks_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    std::string result;
    service->DumpGetWorks("", "1", result);
    EXPECT_EQ(result, "param error.");
    result.clear();
    service->DumpGetWorks("1", "", result);
    EXPECT_EQ(result, "param error.");
}

/**
 * @tc.name: DumpGetWorks_002
 * @tc.desc: Test DumpGetWorks returns invalid when uid < 0.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, DumpGetWorks_002, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    std::string result;
    service->DumpGetWorks("-1", "1", result);
    EXPECT_EQ(result, "the parameter is invalid.");
}

/**
 * @tc.name: DumpGetWorks_003
 * @tc.desc: Test DumpGetWorks returns get work fail when ObtainWorks fails.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, DumpGetWorks_003, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    bool originalReady = service->ready_.load();
    service->ready_.store(true);
    GetNativeToken(BGTASK_SERVICE_NAME);
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    service->workPolicyManager_->uidQueueMap_.clear();

    std::string result;
    service->DumpGetWorks("40070", "40070", result);
    EXPECT_EQ(result, "get work fail.");

    service->workPolicyManager_->uidQueueMap_.clear();
    service->ready_.store(originalReady);
}

/**
 * @tc.name: DumpGetWorks_004
 * @tc.desc: Test DumpGetWorks dumps work info when work exists.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, DumpGetWorks_004, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    bool originalReady = service->ready_.load();
    service->ready_.store(true);
    GetNativeToken(BGTASK_SERVICE_NAME);
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    service->workPolicyManager_->uidQueueMap_.clear();
    int32_t uid = 40071;
    int32_t workId = 40071;
    WorkInfo workinfo;
    workinfo.SetWorkId(workId);
    workinfo.SetElement("com.test.dumpgetworks", "DumpGetWorksAbility");
    workinfo.RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_LOW_OR_OKAY);
    auto workStatus = std::make_shared<WorkStatus>(workinfo, uid);
    service->workPolicyManager_->AddWork(workStatus, uid);
    std::string result;
    service->DumpGetWorks(std::to_string(uid), std::to_string(workId), result);
    EXPECT_NE(result.find("com.test.dumpgetworks"), std::string::npos) << result;
    EXPECT_NE(result.find("DumpGetWorksAbility"), std::string::npos) << result;
    service->workPolicyManager_->uidQueueMap_.clear();
    service->ready_.store(originalReady);
}

/**
 * @tc.name: IsPreinstalledBundle_001
 * @tc.desc: Test IsPreinstalledBundle returns false when bundleName is empty.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, IsPreinstalledBundle_Empty, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    bool ret = service->IsPreinstalledBundle("");
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: IsPreinstalledBundle_002
 * @tc.desc: Test IsPreinstalledBundle returns false when bundleName not in preinstalledBundles.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, IsPreinstalledBundle_NotInList, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    bool ret = service->IsPreinstalledBundle("com.test.notpreinstalled");
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: DeleteSaWork_001
 * @tc.desc: Test DeleteSaWork removes persisted preinstalled SA work.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, DeleteSaWork_Persisted, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    if (service->workPolicyManager_->workConnManager_ == nullptr) {
        service->workPolicyManager_->workConnManager_ = std::make_shared<WorkConnManager>();
    }
    if (service->workQueueManager_ == nullptr) {
        service->workQueueManager_ = std::make_shared<WorkQueueManager>(service);
    }
    service->workPolicyManager_->uidQueueMap_.clear();
    service->persistedMap_.clear();
    int32_t uid = 40080;
    int32_t workId = 40080;
    auto workinfo = std::make_shared<WorkInfo>();
    workinfo->SetWorkId(workId);
    workinfo->SetElement("com.test.deletesa", "DeleteSaAbility");
    workinfo->saId_ = 401;
    workinfo->SetPreinstalled(true);
    workinfo->RequestPersisted(true);
    workinfo->RefreshUid(uid);
    auto workStatus = std::make_shared<WorkStatus>(*workinfo, uid);
    service->workPolicyManager_->AddWork(workStatus, uid);
    std::string workIdStr = WorkStatus::MakeWorkId(workId, uid);
    service->persistedMap_.emplace(workIdStr, workinfo);
    EXPECT_EQ(service->persistedMap_.count(workIdStr), 1);

    service->DeleteSaWork(workinfo);
    EXPECT_EQ(service->persistedMap_.count(workIdStr), 0);
    service->workPolicyManager_->uidQueueMap_.clear();
    service->persistedMap_.clear();
}

/**
 * @tc.name: DeleteAppWork_001
 * @tc.desc: Test DeleteAppWork removes WAIT_CONDITION preinstalled app work.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, DeleteAppWork_WaitCondition, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    if (service->workPolicyManager_->workConnManager_ == nullptr) {
        service->workPolicyManager_->workConnManager_ = std::make_shared<WorkConnManager>();
    }
    if (service->workQueueManager_ == nullptr) {
        service->workQueueManager_ = std::make_shared<WorkQueueManager>(service);
    }
    service->workPolicyManager_->uidQueueMap_.clear();
    service->persistedMap_.clear();
    int32_t workId = 40090;
    auto workinfo = std::make_shared<WorkInfo>();
    workinfo->SetWorkId(workId);
    workinfo->SetElement("com.test.deleteapp", "DeleteAppAbility");
    workinfo->SetPreinstalled(true);
    workinfo->RequestPersisted(true);
    int32_t uid = 40000;
    workinfo->RefreshUid(uid);
    auto workStatus = std::make_shared<WorkStatus>(*workinfo, uid);
    workStatus->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    service->workPolicyManager_->AddWork(workStatus, uid);
    std::string workIdStr = WorkStatus::MakeWorkId(workId, uid);
    service->persistedMap_.emplace(workIdStr, workinfo);
    EXPECT_EQ(service->persistedMap_.count(workIdStr), 1);

    service->DeleteAppWork(workinfo);
    EXPECT_EQ(service->persistedMap_.count(workIdStr), 0);
    service->workPolicyManager_->uidQueueMap_.clear();
    service->persistedMap_.clear();
}

/**
 * @tc.name: DeleteAppWork_002
 * @tc.desc: Test DeleteAppWork inserts preinstalled work id when work is RUNNING.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, DeleteAppWork_002, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    if (service->workPolicyManager_->workConnManager_ == nullptr) {
        service->workPolicyManager_->workConnManager_ = std::make_shared<WorkConnManager>();
    }
    if (service->workQueueManager_ == nullptr) {
        service->workQueueManager_ = std::make_shared<WorkQueueManager>(service);
    }
    service->workPolicyManager_->uidQueueMap_.clear();
    int32_t workId = 40091;
    auto workinfo = std::make_shared<WorkInfo>();
    workinfo->SetWorkId(workId);
    workinfo->SetElement("com.test.deleteapp2", "DeleteAppAbility2");
    workinfo->SetPreinstalled(true);
    int32_t uid = 40000;
    workinfo->RefreshUid(uid);
    auto workStatus = std::make_shared<WorkStatus>(*workinfo, uid);
    workStatus->MarkStatus(WorkStatus::Status::RUNNING);
    service->workPolicyManager_->AddWork(workStatus, uid);

    service->DeleteAppWork(workinfo);
    EXPECT_TRUE(service->CheckPreinstalledWorkId(WorkStatus::MakeWorkId(workId, uid)));
    service->workPolicyManager_->uidQueueMap_.clear();
}

/**
 * @tc.name: StopCloudConfigWork_001
 * @tc.desc: Test StopCloudConfigWork stops and removes persisted preinstalled work.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, StopCloudConfigWork_Persisted, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    if (service->workPolicyManager_->workConnManager_ == nullptr) {
        service->workPolicyManager_->workConnManager_ = std::make_shared<WorkConnManager>();
    }
    if (service->workQueueManager_ == nullptr) {
        service->workQueueManager_ = std::make_shared<WorkQueueManager>(service);
    }
    service->workPolicyManager_->uidQueueMap_.clear();
    service->persistedMap_.clear();
    int32_t workId = 40100;
    int32_t uid = 40000;
    auto workinfo = std::make_shared<WorkInfo>();
    workinfo->SetWorkId(workId);
    workinfo->SetElement("com.test.cloudconfig", "CloudConfigAbility");
    workinfo->SetPreinstalled(true);
    workinfo->RequestPersisted(true);
    workinfo->RefreshUid(uid);
    auto workStatus = std::make_shared<WorkStatus>(*workinfo, uid);
    workStatus->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    service->workPolicyManager_->AddWork(workStatus, uid);
    std::string workIdStr = WorkStatus::MakeWorkId(workId, uid);
    service->persistedMap_.emplace(workIdStr, workinfo);
    service->InsertPreinstalledWorkId(workIdStr);
    EXPECT_EQ(service->persistedMap_.count(workIdStr), 1);

    service->StopCloudConfigWork(workIdStr, workinfo);
    EXPECT_EQ(service->persistedMap_.count(workIdStr), 0);
    EXPECT_FALSE(service->CheckPreinstalledWorkId(workIdStr));
    service->workPolicyManager_->uidQueueMap_.clear();
    service->persistedMap_.clear();
}

/**
 * @tc.name: ReStartCloudConfigPreinstalledWork_001
 * @tc.desc: Test ReStartCloudConfigPreinstalledWork adds persisted work to persistedMap.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, ReStartCloudConfigPreinstalledWork_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    if (service->workPolicyManager_->workConnManager_ == nullptr) {
        service->workPolicyManager_->workConnManager_ = std::make_shared<WorkConnManager>();
    }
    if (service->workQueueManager_ == nullptr) {
        service->workQueueManager_ = std::make_shared<WorkQueueManager>(service);
    }
    service->workPolicyManager_->uidQueueMap_.clear();
    service->persistedMap_.clear();
    int32_t uid = 40000;
    auto workinfo = std::make_shared<WorkInfo>();
    workinfo->SetWorkId(40110);
    workinfo->SetElement("com.test.restart", "RestartAbility");
    workinfo->RequestPersisted(true);
    workinfo->SetPreinstalled(true);
    workinfo->RefreshUid(uid);
    std::list<std::shared_ptr<WorkInfo>> workInfos;
    workInfos.emplace_back(workinfo);

    service->ReStartCloudConfigPreinstalledWork(workInfos);
    std::string workIdStr = WorkStatus::MakeWorkId(workinfo->GetWorkId(), uid);
    EXPECT_EQ(service->persistedMap_.count(workIdStr), 1);
    service->workPolicyManager_->uidQueueMap_.clear();
    service->persistedMap_.clear();
}

/**
 * @tc.name: UpdateWorkForCloudConfig_001
 * @tc.desc: Test UpdateWorkForCloudConfig returns early when not ready.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, UpdateWorkForCloudConfig_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    bool originalReady = service->ready_.load();
    service->ready_.store(false);
    GetNativeToken(BGTASK_SERVICE_NAME);
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    if (service->workPolicyManager_->workConnManager_ == nullptr) {
        service->workPolicyManager_->workConnManager_ = std::make_shared<WorkConnManager>();
    }
    if (service->workQueueManager_ == nullptr) {
        service->workQueueManager_ = std::make_shared<WorkQueueManager>(service);
    }
    service->workPolicyManager_->uidQueueMap_.clear();
    service->persistedMap_.clear();

    int32_t uid = 40000;
    int32_t workId = 40120;
    auto workinfo = std::make_shared<WorkInfo>();
    workinfo->SetWorkId(workId);
    workinfo->SetElement("com.test.cloudcfg1", "CloudCfgAbility1");
    workinfo->RequestPersisted(true);
    workinfo->RefreshUid(uid);
    auto workStatus = std::make_shared<WorkStatus>(*workinfo, uid);
    workStatus->persisted_ = true;
    service->workPolicyManager_->AddWork(workStatus, uid);
    std::string workIdStr = WorkStatus::MakeWorkId(workId, uid);
    service->persistedMap_.emplace(workIdStr, workinfo);

    service->UpdateWorkForCloudConfig(workinfo);

    EXPECT_EQ(service->persistedMap_.count(workIdStr), 1);

    service->workPolicyManager_->uidQueueMap_.clear();
    service->persistedMap_.clear();
    service->ready_.store(originalReady);
}

/**
 * @tc.name: UpdateWorkForCloudConfig_002
 * @tc.desc: Test UpdateWorkForCloudConfig returns early when workStatus not found.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, UpdateWorkForCloudConfig_002, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    bool originalReady = service->ready_.load();
    service->ready_.store(true);
    GetNativeToken(BGTASK_SERVICE_NAME);
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    service->workPolicyManager_->uidQueueMap_.clear();
    service->persistedMap_.clear();

    int32_t uid = 40000;
    int32_t workId = 40121;
    auto workinfo = std::make_shared<WorkInfo>();
    workinfo->SetWorkId(workId);
    workinfo->SetElement("com.test.cloudcfg2", "CloudCfgAbility2");
    workinfo->RequestPersisted(true);
    workinfo->RefreshUid(uid);
    std::string workIdStr = WorkStatus::MakeWorkId(workId, uid);
    service->persistedMap_.emplace(workIdStr, workinfo);

    service->UpdateWorkForCloudConfig(workinfo);

    EXPECT_EQ(service->persistedMap_.count(workIdStr), 1);

    service->workPolicyManager_->uidQueueMap_.clear();
    service->persistedMap_.clear();
    service->ready_.store(originalReady);
}

/**
 * @tc.name: UpdateWorkForCloudConfig_003
 * @tc.desc: Test UpdateWorkForCloudConfig stops and removes persisted work.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, UpdateWorkForCloudConfig_003, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->ready_ = true;
    GetNativeToken(BGTASK_SERVICE_NAME);
    if (service->workPolicyManager_ == nullptr) {
        service->workPolicyManager_ = std::make_shared<WorkPolicyManager>(service);
    }
    if (service->workPolicyManager_->workConnManager_ == nullptr) {
        service->workPolicyManager_->workConnManager_ = std::make_shared<WorkConnManager>();
    }
    if (service->workQueueManager_ == nullptr) {
        service->workQueueManager_ = std::make_shared<WorkQueueManager>(service);
    }
    service->workPolicyManager_->uidQueueMap_.clear();
    service->persistedMap_.clear();
    int32_t uid = 40000;
    int32_t workId = 40122;
    auto workinfo = std::make_shared<WorkInfo>();
    workinfo->SetWorkId(workId);
    workinfo->SetElement("com.test.cloudcfg3", "CloudCfgAbility3");
    workinfo->RequestPersisted(true);
    workinfo->SetPreinstalled(true);
    workinfo->RefreshUid(uid);
    auto workStatus = std::make_shared<WorkStatus>(*workinfo, uid);
    workStatus->MarkStatus(WorkStatus::Status::WAIT_CONDITION);
    service->workPolicyManager_->AddWork(workStatus, uid);
    std::string workIdStr = WorkStatus::MakeWorkId(workId, uid);
    service->persistedMap_.emplace(workIdStr, workinfo);
    EXPECT_EQ(service->persistedMap_.count(workIdStr), 1);

    service->UpdateWorkForCloudConfig(workinfo);
    EXPECT_EQ(service->persistedMap_.count(workIdStr), 0);
    service->workPolicyManager_->uidQueueMap_.clear();
    service->persistedMap_.clear();
    GetNativeToken(BGTASK_SERVICE_NAME);
    service->ready_ = false;
}

/**
 * @tc.name: GetExecFrequency_001
 * @tc.desc: Test GetExecFrequency returns interval when callingUid > 0 and entry exists.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, GetExecFrequency_ByCallingUid, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->frequencyMap_.clear();
    int32_t callingUid = 40130;
    int32_t uid = 40131;
    FrequencyInfo freqInfo;
    freqInfo.SetInterval(50000);
    service->frequencyMap_[callingUid][uid] = freqInfo;

    int64_t interval = service->GetExecFrequency(uid, callingUid);
    EXPECT_EQ(interval, 50000);
    service->frequencyMap_.clear();
}

/**
 * @tc.name: GetExecFrequency_002
 * @tc.desc: Test GetExecFrequency returns INVALID_VALUE when callingUid > 0 but entry not found.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, GetExecFrequency_NotFound, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->frequencyMap_.clear();
    int64_t interval = service->GetExecFrequency(99999, 99998);
    EXPECT_EQ(interval, INVALID_VALUE);
}

/**
 * @tc.name: ResetExecFrequencyByCallingUid_001
 * @tc.desc: Test ResetExecFrequencyByCallingUid returns false when callingUid not in map.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, ResetExecFrequencyByCallingUid_001, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->frequencyMap_.clear();
    bool ret = service->ResetExecFrequencyByCallingUid(99997, 99996);
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: ResetExecFrequencyByCallingUid_002
 * @tc.desc: Test ResetExecFrequencyByCallingUid resets and erases when entry exists.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, ResetExecFrequencyByCallingUid_002, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->frequencyMap_.clear();
    int32_t callingUid = 40140;
    int32_t uid = 40141;
    FrequencyInfo freqInfo;
    freqInfo.SetInterval(50000);
    service->frequencyMap_[callingUid][uid] = freqInfo;

    bool ret = service->ResetExecFrequencyByCallingUid(callingUid, uid);
    EXPECT_TRUE(ret);
    EXPECT_EQ(service->frequencyMap_.count(callingUid), 0);
}

/**
 * @tc.name: ResetExecFrequencyByCallingUid_003
 * @tc.desc: Test ResetExecFrequencyByCallingUid returns false when uid not in callingUid map.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, ResetExecFrequencyByCallingUid_003, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->frequencyMap_.clear();
    int32_t callingUid = 40142;
    int32_t uid = 40143;
    FrequencyInfo freqInfo;
    freqInfo.SetInterval(50000);
    service->frequencyMap_[callingUid][40199] = freqInfo;

    bool ret = service->ResetExecFrequencyByCallingUid(callingUid, uid);
    EXPECT_FALSE(ret);
    service->frequencyMap_.clear();
}

/**
 * @tc.name: ResetExecFrequencyByUid_001
 * @tc.desc: Test ResetExecFrequencyByUid returns true when uid is a key in frequencyMap.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, ResetExecFrequencyByUid_EraseEntry, TestSize.Level1)
{
    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->frequencyMap_.clear();
    int32_t uid = 40150;
    FrequencyInfo freqInfo;
    freqInfo.SetInterval(50000);
    service->frequencyMap_[uid][40199] = freqInfo;

    bool ret = service->ResetExecFrequencyByUid(uid);
    EXPECT_TRUE(ret);
    EXPECT_EQ(service->frequencyMap_.count(uid), 0);
}

/**
 * @tc.name: InitPersistedInfos_004
 * @tc.desc: Test InitPersistedInfos parses frequency_infos with valid callingUid entry.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, InitPersistedInfos_004, TestSize.Level1)
{
    const char* dirPath = "/data/service/el1/public/WorkScheduler";
    const char* filePath = "/data/service/el1/public/WorkScheduler/persisted_info";
    if (mkdir(dirPath, 0755) != 0 && errno != EEXIST) {
        GTEST_SKIP() << "Cannot create directory: " << dirPath;
    }
    FILE* fp = fopen(filePath, "w");
    if (fp == nullptr) {
        GTEST_SKIP() << "Cannot write file: " << filePath;
    }
    const char* jsonContent =
        "{\"frequency_infos\":{\"99998\":{\"work1\":{\"workId\":1,\"uid\":99999,\"interval\":50000}}}}";
    fputs(jsonContent, fp);
    fclose(fp);

    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->ClearExecFrequency();
    service->InitPersistedInfos();
    auto result = service->GetExecFrequency(99999, 99998);
    EXPECT_EQ(result, INVALID_VALUE);
    service->ClearExecFrequency();
    remove(filePath);
}

/**
 * @tc.name: InitPersistedInfos_005
 * @tc.desc: Test InitPersistedInfos with empty callingUidSetFrequencyRoot entry.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, InitPersistedInfos_005, TestSize.Level1)
{
    const char* dirPath = "/data/service/el1/public/WorkScheduler";
    const char* filePath = "/data/service/el1/public/WorkScheduler/persisted_info";
    if (mkdir(dirPath, 0755) != 0 && errno != EEXIST) {
        GTEST_SKIP() << "Cannot create directory: " << dirPath;
    }
    FILE* fp = fopen(filePath, "w");
    if (fp == nullptr) {
        GTEST_SKIP() << "Cannot write file: " << filePath;
    }
    const char* jsonContent = "{\"frequency_infos\":{\"99998\":{}}}";
    fputs(jsonContent, fp);
    fclose(fp);

    auto service = DelayedSingleton<WorkSchedulerService>::GetInstance();
    service->ClearExecFrequency();
    service->InitPersistedInfos();
    auto result = service->GetExecFrequency(100, 99998);
    EXPECT_EQ(result, INVALID_VALUE);
    service->ClearExecFrequency();
    remove(filePath);
}

/**
 * @tc.name: CheckExtensionInfos_001
 * @tc.desc: Test CheckExtensionInfos returns false when bundleName is empty.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, CheckExtensionInfos_001, TestSize.Level1)
{
    bool ret = WorkSchedUtils::CheckExtensionInfos("", "ability", 100);
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: CheckExtensionInfos_002
 * @tc.desc: Test CheckExtensionInfos returns false when abilityName is empty.
 * @tc.type: FUNC
 * @tc.require: I8JBRY
 */
HWTEST_F(WorkSchedulerServiceTest, CheckExtensionInfos_002, TestSize.Level1)
{
    bool ret = WorkSchedUtils::CheckExtensionInfos("com.test", "", 100);
    EXPECT_FALSE(ret);
}

#ifdef CAR_PLATFORM
/**
 * @tc.name: ReportDeepIdleWorkStart_ReportsStartPayload
 * @tc.desc: Test ReportDeepIdleWorkStart reports a HAP deep idle start with the expected payload.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, ReportDeepIdleWorkStart_ReportsStartPayload, TestSize.Level1)
{
    TestStub::ResetReportData();
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(6001);
    workInfo->SetElement("com.test.deepidle", "DeepIdleAbility");
    workInfo->RefreshUid(20001);
    workInfo->RequestDeepIdle(true);

    workSchedulerService_->ReportDeepIdleWorkStart(workInfo);

    EXPECT_EQ(TestStub::GetReportDataCallCount(), 1);
    EXPECT_EQ(TestStub::GetReportDataResType(), ResourceSchedule::ResType::RES_TYPE_DEEP_IDLE_TASK);
    EXPECT_EQ(TestStub::GetReportDataValue(), 0);
    auto payload = nlohmann::json::parse(TestStub::GetReportDataPayload());
    EXPECT_EQ(payload.size(), 3);
    EXPECT_EQ(payload["workId"].get<std::string>(), "6001");
    EXPECT_EQ(payload["uid"].get<std::string>(), "20001");
    EXPECT_EQ(payload["isSA"].get<std::string>(), "false");
}

/**
 * @tc.name: ReportDeepIdleWorkStart_SaWork_ReportsIsSATrue
 * @tc.desc: Test ReportDeepIdleWorkStart marks SA works with isSA true.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, ReportDeepIdleWorkStart_SaWork_ReportsIsSATrue, TestSize.Level1)
{
    TestStub::ResetReportData();
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(6002);
    workInfo->SetElement("com.test.deepidlesa", "DeepIdleSaAbility");
    workInfo->RefreshUid(20002);
    workInfo->saId_ = 100;
    workInfo->RequestDeepIdle(true);

    workSchedulerService_->ReportDeepIdleWorkStart(workInfo);

    EXPECT_EQ(TestStub::GetReportDataCallCount(), 1);
    auto payload = nlohmann::json::parse(TestStub::GetReportDataPayload());
    EXPECT_EQ(payload["uid"].get<std::string>(), "20002");
    EXPECT_EQ(payload["isSA"].get<std::string>(), "true");
}

/**
 * @tc.name: ReportDeepIdleWorkStop_ReportsStopPayload
 * @tc.desc: Test ReportDeepIdleWorkStop reports the stop value and workId/isSA payload.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, ReportDeepIdleWorkStop_ReportsStopPayload, TestSize.Level1)
{
    TestStub::ResetReportData();
    auto workInfo = std::make_shared<WorkInfo>();
    workInfo->SetWorkId(6003);
    workInfo->SetElement("com.test.deepidle", "DeepIdleAbility");
    workInfo->RefreshUid(20003);
    workInfo->RequestDeepIdle(true);

    workSchedulerService_->ReportDeepIdleWorkStop(workInfo);

    EXPECT_EQ(TestStub::GetReportDataCallCount(), 1);
    EXPECT_EQ(TestStub::GetReportDataResType(), ResourceSchedule::ResType::RES_TYPE_DEEP_IDLE_TASK);
    EXPECT_EQ(TestStub::GetReportDataValue(), 1);
    auto payload = nlohmann::json::parse(TestStub::GetReportDataPayload());
    EXPECT_EQ(payload.size(), 3);
    EXPECT_EQ(payload["workId"].get<std::string>(), "6003");
    EXPECT_EQ(payload["uid"].get<std::string>(), "20003");
    EXPECT_EQ(payload["isSA"].get<std::string>(), "false");
}

/**
 * @tc.name: ReportDeepIdleWorkStart_WhenWorkInfoIsNull_DoesNotReport
 * @tc.desc: Test ReportDeepIdleWorkStart skips reporting when workInfo is null.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, ReportDeepIdleWorkStart_WhenWorkInfoIsNull_DoesNotReport, TestSize.Level1)
{
    TestStub::ResetReportData();
    workSchedulerService_->ReportDeepIdleWorkStart(nullptr);
    EXPECT_EQ(TestStub::GetReportDataCallCount(), 0);
}

/**
 * @tc.name: ReportDeepIdleWorkStop_WhenWorkInfoIsNull_DoesNotReport
 * @tc.desc: Test ReportDeepIdleWorkStop skips reporting when workInfo is null.
 * @tc.type: FUNC
 */
HWTEST_F(WorkSchedulerServiceTest, ReportDeepIdleWorkStop_WhenWorkInfoIsNull_DoesNotReport, TestSize.Level1)
{
    TestStub::ResetReportData();
    workSchedulerService_->ReportDeepIdleWorkStop(nullptr);
    EXPECT_EQ(TestStub::GetReportDataCallCount(), 0);
}
#endif // CAR_PLATFORM
}
}