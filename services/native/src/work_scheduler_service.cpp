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
#include "work_scheduler_service.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <climits>          // for PATH_MAX

#include <dirent.h>
#include <fcntl.h>
#include <file_ex.h>
#include <if_system_ability_manager.h>
#include <ipc_skeleton.h>
#include <iservice_registry.h>
#include <string_ex.h>
#include <system_ability_definition.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <unistd.h>

#include "parameters.h"
#include "accesstoken_kit.h"
#include "bundle_mgr_proxy.h"
#ifdef DEVICE_USAGE_STATISTICS_ENABLE
#include "bundle_active_client.h"
#endif
#ifdef DEVICE_STANDBY_ENABLE
#include "standby_service_client.h"
#include "allow_type.h"
#endif
#include "conditions/battery_level_listener.h"
#include "conditions/battery_status_listener.h"
#include "conditions/charger_listener.h"
#include "conditions/condition_checker.h"
#include "conditions/network_listener.h"
#include "conditions/screen_listener.h"
#include "conditions/storage_listener.h"
#include "conditions/timer_listener.h"
#include "conditions/group_listener.h"
#include "config_policy_utils.h"           // for GetOneCfgFile
#include "directory_ex.h"
#include "event_publisher.h"
#include "policy/app_data_clear_listener.h"
#include "policy/memory_policy.h"
#include "policy/thermal_policy.h"
#include "policy/cpu_policy.h"
#ifdef POWERMGR_POWER_MANAGER_ENABLE
#include "policy/power_mode_policy.h"
#endif
#ifdef RESOURCESCHEDULE_BGTASKMGR_ENABLE
#include "scheduler_bg_task_subscriber.h"
#include "background_task_mgr_helper.h"
#include "resource_type.h"
#include "work_sched_plugin_mgr.h"
#endif
#include "sa_work_intf_manager.h"
#include "work_datashare_helper.h"
#include "work_scheduler_connection.h"
#include "work_bundle_group_change_callback.h"
#include "work_sched_errors.h"
#include "work_sched_hilog.h"
#include "work_sched_utils.h"
#include "hitrace_meter.h"
#include "hisysevent.h"
#include "res_type.h"
#include "work_sched_data_manager.h"
#include "work_sched_config.h"
#include "work_sched_constants.h"
#include "work_sched_hisysevent_report.h"
#include "background_loader/background_loader_mgr.h"
#include "want.h"
#include "work_guard_thread.h"
#ifdef CAR_PLATFORM
#include "conditions/res_auto_idle_listener.h"
#endif

extern "C" void ReportDataInProcess(uint32_t resType, int64_t value, const nlohmann::json& payload);

#ifdef HICOLLIE_ENABLE
#include "xcollie/xcollie.h"
#include "xcollie/xcollie_define.h"
#define XCOLLIE_TIMEOUT_SECONDS 10
#endif

using namespace std;
using namespace OHOS::AppExecFwk;

namespace OHOS {
namespace WorkScheduler {
namespace {
const std::string WORKSCHEDULER_SERVICE_NAME = "WorkSchedulerService";
const std::string PRINSTALLED_WORKS_KEY = "work_scheduler_preinstalled_works";
const std::string EXEMPTION_BUNDLES_KEY = "work_scheduler_eng_exemption_bundles";
const std::string MIN_REPEAT_TIME_KEY = "work_scheduler_min_repeat_time";
const std::string_view FREQUENCY_INFOS_KEY = "frequency_infos";
const std::string_view BACKGROUND_LOADER_CONFIG_KEY = "background_loader_config";
const std::string_view BACKGROUND_LOADER_TIMEOUT_COUNT_KEY = "maxTimeoutCount";
const std::string_view BACKGROUND_LOADER_TIMEOUTMS_KEY = "backgroundLoaderTimeoutMs";
const std::string_view BACKGROUND_LOADER_PERMISSION = "ohos.permission.KEEP_BACKGROUND_RUNNING";
const std::string_view SET_WORK_SCHEDULER_PROPERTY = "ohos.permission.SET_WORK_SCHEDULER_PROPERTY";
auto instance = DelayedSingleton<WorkSchedulerService>::GetInstance();
auto wss = instance.get();
const bool G_REGISTER_RESULT = SystemAbility::MakeAndRegisterAbility(wss);
const int32_t INIT_DELAY = 2 * 1000;
const int32_t CHECK_CONDITION_DELAY = 5 * 1000;
const int32_t MAX_BUFFER = 2048;
const int32_t DUMP_OPTION = 0;
const int32_t DUMP_PARAM_INDEX = 1;
const int32_t DUMP_VALUE_INDEX = 2;
const int32_t TIME_OUT = 4;
const uint32_t SYS_APP_MIN_REPEAT_TIME = 5 * 60 * 1000;
constexpr int64_t SET_INTERVAL_LOWER = 2 * 60 * 60 * 1000;
const char* PERSISTED_FILE_PATH = "/data/service/el1/public/WorkScheduler/persisted_work";
const char* PERSISTED_PATH = "/data/service/el1/public/WorkScheduler";
const char* PERSISTED_FILE_NAME = "/persisted_work";
const char* PREINSTALLED_FILE_PATH = "etc/backgroundtask/config.json";
const char* BACKGROUND_LOADER_FILE_PATH = "/system/variant/phone/base/etc/backgroundtask/config.json";
const char* PERSISTED_INFO_FILE_NAME = "/persisted_info";
const char* PERSISTED_INFO_FILE_PATH = "/data/service/el1/public/WorkScheduler/persisted_info";
#ifdef DEVICE_USAGE_STATISTICS_ENABLE
static int g_hasGroupObserver = -1;
#endif
const static std::string STRATEGY_NAME = "WORK_SCHEDULER";
const std::set<std::string> WORK_SCHED_NATIVE_OPERATE_CALLER = {
    "resource_schedule_service",
    "hidumper_service",
};

const std::set<std::string> WORK_SCHED_SA_CALLER = {
    "push_manager_service",
};
}

#ifdef WORK_SCHEDULER_TEST
#define WEAK_FUNC __attribute__((weak))
#else
#define WEAK_FUNC
#endif

WorkSchedulerService::WorkSchedulerService() : SystemAbility(WORK_SCHEDULE_SERVICE_ID, true) {}
WorkSchedulerService::~WorkSchedulerService() {}

bool WorkSchedulerService::IsReady()
{
    return ready_.load();
}

void WorkSchedulerService::OnStart()
{
    if (ready_.load()) {
        WS_HILOGI("OnStart is ready, nothing to do.");
        return;
    }

    // Init handler.
    if (!eventRunner_) {
        eventRunner_ = AppExecFwk::EventRunner::Create(WORKSCHEDULER_SERVICE_NAME, AppExecFwk::ThreadMode::FFRT);
    }
    if (eventRunner_ == nullptr) {
        WS_HILOGE("Init failed due to create EventRunner");
        return;
    }
    handler_ = std::make_shared<WorkEventHandler>(eventRunner_, instance);
    if (!handler_) {
        WS_HILOGE("Init failed due to create handler_");
        return;
    }

    // Try to init.
    Init(eventRunner_);
#ifdef DEVICE_USAGE_STATISTICS_ENABLE
    AddSystemAbilityListener(DEVICE_USAGE_STATISTICS_SYS_ABILITY_ID);
#endif
#ifdef DEVICE_STANDBY_ENABLE
    AddSystemAbilityListener(DEVICE_STANDBY_SERVICE_SYSTEM_ABILITY_ID);
#endif
    WS_HILOGD("On start success.");
}

WEAK_FUNC bool WorkSchedulerService::IsBaseAbilityReady()
{
    sptr<ISystemAbilityManager> systemAbilityManager
        = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    if (systemAbilityManager == nullptr) {
        WS_HILOGE("failed to get systemAbilityManger");
        return false;
    }
    struct SaInfo {
        int32_t id;
        const char *name;
    };
    static const SaInfo saInfos[] = {
        {APP_MGR_SERVICE_ID, "AppMgrService"},
        {COMMON_EVENT_SERVICE_ID, "CommonEventService"},
        {BUNDLE_MGR_SERVICE_SYS_ABILITY_ID, "BundleMgrService"},
        {BACKGROUND_TASK_MANAGER_SERVICE_ID, "BackgroundTaskManagerService"},
        {SUBSYS_ACCOUNT_SYS_ABILITY_ID_BEGIN, "AccountService"},
        {TIME_SERVICE_ID, "TimeService"}
    };
    bool allReady = true;
    for (const auto &sa : saInfos) {
        if (systemAbilityManager->CheckSystemAbility(sa.id) == nullptr) {
            WS_HILOGE("base ability %{public}s not ready", sa.name);
            allReady = false;
            break;
        }
    }
    return allReady;
}

void WorkSchedulerService::InitPersistedWork()
{
    WS_HILOGD("init persisted work");
    list<shared_ptr<WorkInfo>> persistedWorks = ReadPersistedWorks();
    for (auto it : persistedWorks) {
        WS_HILOGI("get persisted work, id: %{public}d, isSa:%{public}d", it->GetWorkId(), it->IsSA());
        AddWorkInner(*it);
    }
    RefreshPersistedWorks();
}

void WorkSchedulerService::InitPreinstalledWork()
{
    WS_HILOGD("init preinstalled work");
    list<shared_ptr<WorkInfo>> preinstalledWorks = ReadPreinstalledWorks();
    for (auto work : preinstalledWorks) {
        WS_HILOGI("preinstalled workinfo id %{public}s, isSa:%{public}d", work->GetBriefInfo().c_str(), work->IsSA());
        time_t baseTime;
        (void)time(&baseTime);
        work->RequestBaseTime(baseTime);
        AddWorkInner(*work);
        if (work->IsPersisted()) {
            string workId = "u" + to_string(work->GetUid()) + "_" + to_string(work->GetWorkId());
            std::lock_guard<ffrt::recursive_mutex> lock(mutex_);
            persistedMap_.emplace(workId, work);
        }
    }
    uint32_t minCheckTime = GetMinCheckTime();
    if (minCheckTime && minCheckTime < workQueueManager_->GetTimeCycle()) {
        workQueueManager_->SetTimeCycle(minCheckTime);
    }
}

void WorkSchedulerService::InitWorkInner()
{
    InitPreinstalledWork();
    InitPersistedWork();
    InitPersistedInfos();
}

list<shared_ptr<WorkInfo>> WorkSchedulerService::ReadPersistedWorks()
{
    list<shared_ptr<WorkInfo>> workInfos;
    std::lock_guard<ffrt::recursive_mutex> lock(mutex_);
    nlohmann::json root;
    if (!GetJsonFromFile(PERSISTED_FILE_PATH, root)) {
        return workInfos;
    }
    if (root.is_null() || root.empty()) {
        WS_HILOGE("ReadPersistedWorks failed, root is empty or not an object");
        return workInfos;
    }
    for (const auto &[key, workJson] : root.items()) {
        shared_ptr<WorkInfo> workInfo = make_shared<WorkInfo>();
        if (!workInfo->ParseFromJson(workJson)) {
            WS_HILOGE("ReadPersistedWorks failed, parseFromJson error");
            continue;
        }
        int32_t appIndex;
        string bundleName;
        if (!GetAppIndexAndBundleNameByUid(workInfo->GetUid(), appIndex, bundleName)) {
            WS_HILOGE("uid %{public}d is invalid", workInfo->GetUid());
            continue;
        }
        if (appIndex != workInfo->GetAppIndex() || bundleName != workInfo->GetBundleName()) {
            WS_HILOGE("appIndex or bundleName is invalid, appIndex: %{public}d, bundleName: %{public}s",
                workInfo->GetAppIndex(), workInfo->GetBundleName().c_str());
            continue;
        }
        workInfos.emplace_back(workInfo);
        WS_HILOGI("find one persisted work %{public}s", workInfo->GetBriefInfo().c_str());
        auto iter = std::find_if(persistedMap_.begin(), persistedMap_.end(), [&](const auto &pair) {
            return (pair.second->GetUid() == workInfo->GetUid()) && (pair.second->GetWorkId() == workInfo->GetWorkId());
        });
        if (iter != persistedMap_.end()) {
            WS_HILOGI("find work %{public}s in persisted map, ignore, isSA:%{public}d",
                workInfo->GetBriefInfo().c_str(),
                workInfo->IsSA());
            // update basetime
            continue;
        }
        string workId = "u" + to_string(workInfo->GetUid()) + "_" + to_string(workInfo->GetWorkId());
        persistedMap_.emplace(workId, workInfo);
    }
    return workInfos;
}

void WorkSchedulerService::LoadBackgroundLoaderFromFile(const char* path, int32_t& maxTimeoutCount,
    int32_t& backgroundLoaderTimeoutMs)
{
    if (!path) {
        WS_HILOGE("open %{public}s failed", path);
        return;
    }
    nlohmann::json root;
    if (!GetJsonFromFile(path, root) || root.is_null() || root.empty()) {
        WS_HILOGE("file is empty");
        return;
    }
    if (!root.contains(std::string(BACKGROUND_LOADER_CONFIG_KEY))) {
        WS_HILOGE("no background loader config key");
        return;
    }
    nlohmann::json backgroundLoaderCfg = root[std::string(BACKGROUND_LOADER_CONFIG_KEY)];
    if (backgroundLoaderCfg.empty() || !backgroundLoaderCfg.is_object()) {
        WS_HILOGE("background loader config content is empty");
        return;
    }
    if (!backgroundLoaderCfg.contains(std::string(BACKGROUND_LOADER_TIMEOUT_COUNT_KEY)) ||
        !backgroundLoaderCfg[std::string(BACKGROUND_LOADER_TIMEOUT_COUNT_KEY)].is_number_integer() ||
        !backgroundLoaderCfg.contains(std::string(BACKGROUND_LOADER_TIMEOUTMS_KEY)) ||
        !backgroundLoaderCfg[std::string(BACKGROUND_LOADER_TIMEOUTMS_KEY)].is_number_integer()) {
        WS_HILOGE("backgroundLoaderCfg json is invaild");
        return;
    }
    maxTimeoutCount = backgroundLoaderCfg[std::string(BACKGROUND_LOADER_TIMEOUT_COUNT_KEY)].get<int32_t>();
    backgroundLoaderTimeoutMs = backgroundLoaderCfg[std::string(BACKGROUND_LOADER_TIMEOUTMS_KEY)].get<int32_t>();
    return;
}

void WorkSchedulerService::LoadWorksFromFile(const char *path, list<shared_ptr<WorkInfo>> &workInfos)
{
    if (!path) {
        return;
    }
    nlohmann::json root;
    if (!GetJsonFromFile(path, root) || root.is_null() || root.empty()) {
        WS_HILOGE("file is empty");
        return;
    }
    if (!root.contains(PRINSTALLED_WORKS_KEY)) {
        WS_HILOGE("no work_scheduler_preinstalled_works key");
        return;
    }
    nlohmann::json preinstalledWorksRoot = root[PRINSTALLED_WORKS_KEY];
    if (preinstalledWorksRoot.empty() || !preinstalledWorksRoot.is_object()) {
        WS_HILOGE("work_scheduler_preinstalled_works content is empty");
        return;
    }
    for (const auto &[key, workJson] : preinstalledWorksRoot.items()) {
        shared_ptr<WorkInfo> workinfo = make_shared<WorkInfo>();
        if (!workinfo->ParseFromJson(workJson)) {
            WS_HILOGE("LoadWorksFromFile failed, parseFromJson error");
            continue;
        }
        if (workinfo->IsSA() && workinfo->GetDeepIdleTime() != 0) {
            AddDeepIdleTimeToMap(workinfo->GetSaId(), workinfo->GetDeepIdleTime(), workinfo->GetUid());
        }
        if (!workinfo->IsSA()) {
            int32_t uid;
            if (!GetUidByBundleName(workinfo->GetBundleName(), uid)) {
                continue;
            }
            workinfo->RefreshUid(uid);
            InsertPreinstalledBundles(workinfo->GetBundleName());
        }
        workinfo->SetPreinstalled(true);
        workInfos.emplace_back(workinfo);
    }
}

void WorkSchedulerService::LoadExemptionBundlesFromFile(const char *path)
{
    if (!path) {
        return;
    }
    nlohmann::json root;
    if (!GetJsonFromFile(path, root) || root.is_null() || root.empty()) {
        WS_HILOGE("file is empty");
        return;
    }
    if (!root.contains(EXEMPTION_BUNDLES_KEY)) {
        WS_HILOGE("no work_scheduler_eng_exemption_bundles key");
        return;
    }
    nlohmann::json exemptionBundlesRoot = root[EXEMPTION_BUNDLES_KEY];
    if (exemptionBundlesRoot.empty() || !exemptionBundlesRoot.is_array()) {
        WS_HILOGE("work_scheduler_eng_exemption_bundles content is empty");
        return;
    }

    for (const auto &exemptionBundleName : exemptionBundlesRoot) {
        if (exemptionBundleName.empty() || !exemptionBundleName.is_string()) {
            WS_HILOGE("Item type error");
        } else {
            WS_HILOGI("bundle name:%{public}s", exemptionBundleName.get<std::string>().c_str());
            InsertExemptionBundles(exemptionBundleName.get<std::string>());
        }
    }
}

void WorkSchedulerService::LoadMinRepeatTimeFromFile(const char *path)
{
    if (!path) {
        return;
    }
    nlohmann::json root;
    if (!GetJsonFromFile(path, root) || root.is_null() || root.empty()) {
        WS_HILOGE("file is empty");
        return;
    }
    if (!root.contains(MIN_REPEAT_TIME_KEY)) {
        WS_HILOGE("no work_scheduler_min_repeat_time key");
        return;
    }
    nlohmann::json minRepeatTimeRoot = root[MIN_REPEAT_TIME_KEY];
    if (minRepeatTimeRoot.empty() || !minRepeatTimeRoot.is_object()) {
        WS_HILOGE("work_scheduler_min_repeat_time content is empty");
        return;
    }
    if (minRepeatTimeRoot.contains("default") && minRepeatTimeRoot["default"].is_number_unsigned()) {
        SetMinTimeCycle(minRepeatTimeRoot["default"].get<uint32_t>());
    }
    if (!minRepeatTimeRoot.contains("special")) {
        WS_HILOGE("no special key");
        return;
    }
    nlohmann::json specialRoot = minRepeatTimeRoot["special"];
    if (specialRoot.empty() || !specialRoot.is_array()) {
        WS_HILOGE("special content is empty");
        return;
    }
    SetMinCheckTime(workQueueManager_->GetTimeCycle());
    for (const auto &it : specialRoot) {
        if (!it.contains("bundleName") || !it["bundleName"].is_string() ||
            !it.contains("time") || !it["time"].is_number_unsigned()) {
            WS_HILOGE("special content is error");
            continue;
        }
        uint32_t time = it["time"].get<uint32_t>();
        if (time < SYS_APP_MIN_REPEAT_TIME) {
            WS_HILOGE("bundleName: %{public}s set time: %{public}d not available, must more than %{public}d",
                it["bundleName"].get<std::string>().c_str(), time, SYS_APP_MIN_REPEAT_TIME);
            continue;
        }
        uint32_t minCheckTime = GetMinCheckTime();
        if (minCheckTime > time) {
            SetMinCheckTime(time);
        }
        AddSpecialToMap(it["bundleName"].get<std::string>(), time);
    }
}

list<shared_ptr<WorkInfo>> WorkSchedulerService::ReadPreinstalledWorks()
{
    list<shared_ptr<WorkInfo>> workInfos;
    CfgFiles *files = GetCfgFiles(PREINSTALLED_FILE_PATH);
    if (!files) {
        WS_HILOGE("GetCfgFiles failed");
        WorkSchedUtil::HiSysEventException(EventErrorCode::LOAD_WORK, "get cfg files failed");
        return workInfos;
    }
    // china->base
    for (int i = MAX_CFG_POLICY_DIRS_CNT - 1; i >= 0; i--) {
        LoadWorksFromFile(files->paths[i], workInfos);
        LoadExemptionBundlesFromFile(files->paths[i]);
        LoadMinRepeatTimeFromFile(files->paths[i]);
    }
    FreeCfgFiles(files);
    return workInfos;
}

bool WorkSchedulerService::GetJsonFromFile(const char *filePath, nlohmann::json &root)
{
    std::string realPath;
    if (!WorkSchedUtils::ConvertFullPath(filePath, realPath)) {
        WS_HILOGE("Get real path failed %{private}s", filePath);
        WorkSchedUtil::HiSysEventException(EventErrorCode::LOAD_WORK, "convert real path failed");
        return false;
    }
    WS_HILOGD("Read from %{private}s", realPath.c_str());
    std::string data;
    LoadStringFromFile(realPath.c_str(), data);
    WS_HILOGI("data read success");
    root = nlohmann::json::parse(data, nullptr, false);
    if (root.is_discarded()) {
        WS_HILOGE("parse %{private}s json error", realPath.c_str());
        WorkSchedUtil::HiSysEventException(EventErrorCode::LOAD_WORK, "json parse failed");
        return false;
    }
    WS_HILOGI("json parse success");
    return true;
}

void WorkSchedulerService::OnStop()
{
    WS_HILOGI("stop service.");
    StopGuardThread();
    SaWorkIntfManager::GetInstance().UnInit();
    std::lock_guard<ffrt::mutex> observerLock(observerMutex_);
#ifdef DEVICE_USAGE_STATISTICS_ENABLE
    DeviceUsageStats::BundleActiveClient::GetInstance().UnRegisterAppGroupCallBack(groupObserver_);
    groupObserver_ = nullptr;
    g_hasGroupObserver = -1;
#endif
#ifdef DEVICE_STANDBY_ENABLE
    DevStandbyMgr::StandbyServiceClient::GetInstance().UnsubscribeStandbyCallback(standbyStateObserver_);
    standbyStateObserver_ = nullptr;
#endif
    eventRunner_.reset();
    handler_.reset();
    ready_.store(false);
}

void WorkSchedulerService::StartGuardThread()
{
    if (guardThread_) {
        WS_HILOGI("Guard thread already exists.");
        return;
    }
    guardThread_ = std::make_shared<WorkGuardThread>();
    guardThread_->Start();
    WS_HILOGI("Guard thread started successfully.");
}

void WorkSchedulerService::StopGuardThread()
{
    if (guardThread_) {
        guardThread_->Stop();
        guardThread_.reset();
        WS_HILOGI("Guard thread stopped successfully.");
    }
}

bool WorkSchedulerService::Init(const std::shared_ptr<AppExecFwk::EventRunner>& runner)
{
    if (!IsBaseAbilityReady()) {
        WS_HILOGE("request system service is not ready yet!");
        WorkSchedUtil::HiSysEventException(EventErrorCode::SERVICE_INIT, "request system service is not ready");
        GetHandler()->SendEvent(InnerEvent::Get(WorkEventHandler::SERVICE_INIT_MSG, 0), INIT_DELAY);
        return false;
    }
    WorkQueueManagerInit(runner);
    if (!WorkPolicyManagerInit(runner)) {
        WS_HILOGE("init failed due to work policy manager init.");
        return false;
    }
    InitWorkInner();
    SaWorkIntfManager::GetInstance().Init();
    int32_t maxTimeoutCount = BACKGROUND_LOADER_TIMEOUT_COUNT;
    int32_t backgroundLoaderTimeoutUs = BACKGROUND_LOADER_TIMEOUT_US;
    LoadBackgroundLoaderFromFile(BACKGROUND_LOADER_FILE_PATH, maxTimeoutCount, backgroundLoaderTimeoutUs);
    BackgroundLoaderMgr::GetInstance().Init(maxTimeoutCount, backgroundLoaderTimeoutUs);

    if (!Publish(wss)) {
        WS_HILOGE("OnStart register to system ability manager failed!");
        WorkSchedUtil::HiSysEventException(EventErrorCode::SERVICE_INIT, "register to system ability manager failed");
        return false;
    }
    checkBundle_.store(true);
    ready_.store(true);
    WS_HILOGI("start init workSched plugin!");
    if (!InitWorkSchedPluginMgr()) {
        WS_HILOGE("init workSched plugin failed!");
        return false;
    }
    WS_HILOGI("init success.");
    StartGuardThread();
    return true;
}

bool WorkSchedulerService::InitWorkSchedPluginMgr()
{
#ifdef RESOURCESCHEDULE_BGTASKMGR_ENABLE
    this->QueryResAppliedUid();
    WS_HILOGD("WorkSchedPluginMgr init success!");
#endif
    return true;
}

ErrCode WorkSchedulerService::QueryResAppliedUid()
{
#ifdef RESOURCESCHEDULE_BGTASKMGR_ENABLE
    std::vector<std::shared_ptr<BackgroundTaskMgr::ResourceCallbackInfo>> appList;
    std::vector<std::shared_ptr<BackgroundTaskMgr::ResourceCallbackInfo>> procList;
    ErrCode result = BackgroundTaskMgr::BackgroundTaskMgrHelper::GetEfficiencyResourcesInfos(appList, procList);
    if (result != ERR_OK) {
        WS_HILOGE("failed to GetEfficiencyResourcesInfos, errcode: %{public}d", result);
        WorkSchedUtil::HiSysEventException(EventErrorCode::SERVICE_INIT, "get efficiency resources info failed");
        return result;
    }
    std::lock_guard<ffrt::mutex> lock(whitelistMutex_);
    for (const auto& info : appList) {
        if ((info->GetResourceNumber() & BackgroundTaskMgr::ResourceType::WORK_SCHEDULER) != 0) {
            whitelist_.emplace(info->GetUid());
        }
    }
    for (const auto& info : procList) {
        if ((info->GetResourceNumber() & BackgroundTaskMgr::ResourceType::WORK_SCHEDULER) != 0) {
            whitelist_.emplace(info->GetUid());
        }
    }
    WS_HILOGI("get efficiency resources infos succeed.");
#endif
    return ERR_OK;
}

void WorkSchedulerService::WorkQueueManagerInit(const std::shared_ptr<AppExecFwk::EventRunner>& runner)
{
    WS_HILOGD("come in");
    if (workQueueManager_ == nullptr) {
        workQueueManager_ = make_shared<WorkQueueManager>(instance);
    }

    auto networkListener = make_shared<NetworkListener>(workQueueManager_, shared_from_this());
#ifdef POWERMGR_BATTERY_MANAGER_ENABLE
    auto chargerListener = make_shared<ChargerListener>(workQueueManager_);
    auto batteryStatusListener = make_shared<BatteryStatusListener>(workQueueManager_);
    auto batteryLevelListener = make_shared<BatteryLevelListener>(workQueueManager_, shared_from_this());
    batteryLevelListener->Start();
#endif // POWERMGR_BATTERY_MANAGER_ENABLE
    auto storageListener = make_shared<StorageListener>(workQueueManager_);
    auto timerListener = make_shared<TimerListener>(workQueueManager_, runner);
    auto groupListener = make_shared<GroupListener>(workQueueManager_, runner);
#ifndef CAR_PLATFORM
    auto screenListener = make_shared<ScreenListener>(workQueueManager_, shared_from_this());
#endif

    workQueueManager_->AddListener(WorkCondition::Type::NETWORK, networkListener);
#ifdef POWERMGR_BATTERY_MANAGER_ENABLE
    workQueueManager_->AddListener(WorkCondition::Type::CHARGER, chargerListener);
    workQueueManager_->AddListener(WorkCondition::Type::BATTERY_STATUS, batteryStatusListener);
    workQueueManager_->AddListener(WorkCondition::Type::BATTERY_LEVEL, batteryLevelListener);
#endif // POWERMGR_BATTERY_MANAGER_ENABLE
    workQueueManager_->AddListener(WorkCondition::Type::STORAGE, storageListener);
    workQueueManager_->AddListener(WorkCondition::Type::TIMER, timerListener);
    workQueueManager_->AddListener(WorkCondition::Type::GROUP, groupListener);
#ifdef CAR_PLATFORM
    auto resAutoIdleListener = make_shared<ResAutoIdleListener>(workQueueManager_, shared_from_this());
    workQueueManager_->AddListener(WorkCondition::Type::DEEP_IDLE, resAutoIdleListener);
#else
    workQueueManager_->AddListener(WorkCondition::Type::DEEP_IDLE, screenListener);
#endif

#ifdef DEVICE_USAGE_STATISTICS_ENABLE
    GroupObserverInit();
#endif
    RegisterStandbyStateObserver();
}

bool WorkSchedulerService::WorkPolicyManagerInit(const std::shared_ptr<AppExecFwk::EventRunner>& runner)
{
    WS_HILOGD("come in");
    if (workPolicyManager_ == nullptr) {
        workPolicyManager_ = make_shared<WorkPolicyManager>(instance);
    }
    if (!workPolicyManager_->Init(runner)) {
        WS_HILOGE("work policy manager init failed!");
        WorkSchedUtil::HiSysEventException(EventErrorCode::SERVICE_INIT, "work policy manager init failed");
        return false;
    }

#ifdef POWERMGR_THERMAL_MANAGER_ENABLE
    auto thermalFilter = make_shared<ThermalPolicy>(workPolicyManager_);
    workPolicyManager_->AddPolicyFilter(thermalFilter);
#endif // POWERMGR_THERMAL_MANAGER_ENABLE
    auto memoryFilter = make_shared<MemoryPolicy>(workPolicyManager_);
    workPolicyManager_->AddPolicyFilter(memoryFilter);

    auto cpuFilter = make_shared<CpuPolicy>(workPolicyManager_);
    workPolicyManager_->AddPolicyFilter(cpuFilter);

#ifdef POWERMGR_POWER_MANAGER_ENABLE
    auto powerModeFilter = make_shared<PowerModePolicy>(workPolicyManager_);
    workPolicyManager_->AddPolicyFilter(powerModeFilter);
#endif

    auto appDataClearListener = make_shared<AppDataClearListener>(workPolicyManager_);
    workPolicyManager_->AddAppDataClearListener(appDataClearListener);

    WS_HILOGI("work policy manager init success.");
    return true;
}

WEAK_FUNC bool WorkSchedulerService::GetUidByBundleName(const string &bundleName, int32_t &uid)
{
    sptr<ISystemAbilityManager> systemAbilityManager =
        SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    if (!systemAbilityManager) {
        WS_HILOGE("fail to get system ability mgr.");
        WorkSchedUtil::HiSysEventException(EventErrorCode::WORK_CHECK, "fail to get system ability manager");
        return false;
    }
    sptr<IRemoteObject> remoteObject = systemAbilityManager->GetSystemAbility(BUNDLE_MGR_SERVICE_SYS_ABILITY_ID);
    if (!remoteObject) {
        WS_HILOGE("fail to get bundle manager proxy.");
        WorkSchedUtil::HiSysEventException(EventErrorCode::WORK_CHECK, "fail to get bundle manager proxy");
        return false;
    }
    sptr<IBundleMgr> bundleMgr =  iface_cast<IBundleMgr>(remoteObject);
    if (bundleMgr == nullptr) {
        WS_HILOGE("iface_cast IBundleMgr failed.");
        WorkSchedUtil::HiSysEventException(EventErrorCode::WORK_CHECK, "iface_cast IBundleMgr failed");
        return false;
    }
    BundleInfo bundleInfo;
    int32_t currentAccountId = WorkSchedUtils::GetCurrentAccountId();
    if (bundleMgr->GetBundleInfo(bundleName, BundleFlag::GET_BUNDLE_WITH_ABILITIES,
        bundleInfo, currentAccountId)) {
        WS_HILOGD("currentAccountId : %{public}d, bundleName : %{public}s, uid = %{public}d",
            currentAccountId, bundleName.c_str(), bundleInfo.uid);
        uid = bundleInfo.uid;
        return true;
    }
    WS_HILOGE("Get bundle info %{public}s failed.", bundleName.c_str());
    WorkSchedUtil::HiSysEventException(EventErrorCode::WORK_CHECK, "fail to get bundle info");
    return false;
}

bool WorkSchedulerService::GetAppIndexAndBundleNameByUid(int32_t uid, int32_t &appIndex, std::string &bundleName)
{
    sptr<ISystemAbilityManager> systemAbilityManager =
        SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    if (!systemAbilityManager) {
        WS_HILOGE("fail to get system ability mgr.");
        return false;
    }
    sptr<IRemoteObject> remoteObject = systemAbilityManager->GetSystemAbility(BUNDLE_MGR_SERVICE_SYS_ABILITY_ID);
    if (!remoteObject) {
        WS_HILOGE("fail to get bundle manager proxy.");
        return false;
    }
    sptr<IBundleMgr> bundleMgr =  iface_cast<IBundleMgr>(remoteObject);
    if (bundleMgr == nullptr) {
        WS_HILOGE("iface_cast IBundleMgr failed.");
        return false;
    }
    ErrCode ret = bundleMgr->GetNameAndIndexForUid(uid, bundleName, appIndex);
    if (ret == ERR_OK) {
        WS_HILOGD("appIndex = %{public}d", appIndex);
        return true;
    }
    WS_HILOGE("fail to get app index.");
    return false;
}

bool WorkSchedulerService::CheckWorkInfo(WorkInfo &workInfo, int32_t &uid)
{
    int32_t appIndex;
    string bundleName;
    if (!GetAppIndexAndBundleNameByUid(uid, appIndex, bundleName)) {
        WS_HILOGE("uid %{public}d is invalid", uid);
        return false;
    }
    workInfo.RefreshAppIndex(appIndex);
    if (workInfo.GetBundleName() != bundleName) {
        WS_HILOGE("bundleName %{public}s is invalid", workInfo.GetBundleName().c_str());
        return false;
    }
    if (!WorkSchedUtils::CheckExtensionInfos(workInfo.GetBundleName(), workInfo.GetAbilityName(), uid)) {
        WS_HILOGE("workInfo is invalid");
    }
    return true;
}

bool WorkSchedulerService::CheckCondition(WorkInfo& workInfo)
{
    if (workInfo.GetConditionMap()->size() < 1) {
        return false;
    }
    if (workInfo.GetConditionMap()->count(WorkCondition::Type::TIMER) > 0) {
        uint32_t time = workInfo.GetConditionMap()->at(WorkCondition::Type::TIMER)->uintVal;
        string bundleName = workInfo.GetBundleName();
        std::shared_lock<ffrt::shared_mutex> lock(configMutex_);
        if (specialMap_.count(bundleName) > 0) {
            if (time < specialMap_.at(bundleName)) {
                WS_HILOGE("fail, set time:%{public}u must more than %{public}u", time, specialMap_.at(bundleName));
                return false;
            }
            return true;
        }
        if (time < minTimeCycle_) {
            WS_HILOGE("fail, set time:%{public}u must more than %{public}u", time, minTimeCycle_);
            return false;
        }
    }
    return true;
}

bool WorkSchedulerService::CheckPerformanceSensitiveCondition(WorkInfo& workInfo)
{
    if (!workInfo.IsPerformanceSensitive()) {
        return true;
    }
    if (workInfo.GetDeepIdle() != WorkCondition::DeepIdle::DEEP_IDLE_IN) {
        WS_HILOGE("isPerformanceSensitive requires isDeepIdle to be true.");
        return false;
    }
#ifndef CAR_PLATFORM
    if (workInfo.GetChargerType() >= WorkCondition::Charger::CHARGING_UNPLUGGED) {
        WS_HILOGE("isPerformanceSensitive requires isCharging to be true.");
        return false;
    }
#endif
    uint32_t timeInterval = workInfo.GetTimeInterval();
    if (timeInterval > 0 && timeInterval < ONE_DAY_MS) {
        WS_HILOGE("isPerformanceSensitive repeat work, repeatCycleTime must be >= 24h.");
        return false;
    }
    return true;
}

int32_t WorkSchedulerService::StartWork(const WorkInfo& workInfo)
{
    HitraceScoped traceScoped(HITRACE_TAG_OHOS, "WorkSchedulerService::StartWork");
    int32_t timerId = SetTimer();
    int32_t uid = IPCSkeleton::GetCallingAppUid();
    int32_t ret = StartWorkInner(workInfo, uid);
    CancelTimer(timerId);
    return ret;
}

int32_t WorkSchedulerService::StartWorkInner(const WorkInfo& workInfo, int32_t uid)
{
    WorkInfo workInfo_ = workInfo;
    if (!ready_.load()) {
        WS_HILOGE("service is not ready.");
        return E_SERVICE_NOT_READY;
    }
    if (checkBundle_.load() && !CheckWorkInfo(workInfo_, uid)) {
        WS_HILOGE("check workInfo failed, bundleName inconsistency.");
        return E_CHECK_WORKINFO_FAILED;
    }
#ifdef CAR_PLATFORM
    workInfo_.ClearDeepIdleExtraConditions();
#endif
    if (!CheckCondition(workInfo_)) {
        return E_REPEAT_CYCLE_TIME_ERR;
    }
    if (!CheckPerformanceSensitiveCondition(workInfo_)) {
        return E_PERFORMANCE_SENSITIVE_CONDITION_ERR;
    }
    time_t baseTime;
    (void)time(&baseTime);
    workInfo_.RequestBaseTime(baseTime);
    WS_HILOGD("workInfo %{public}s/%{public}s ID: %{public}d, uid: %{public}d",
        workInfo_.GetBundleName().c_str(), workInfo_.GetAbilityName().c_str(), workInfo_.GetWorkId(), uid);
    shared_ptr<WorkStatus> workStatus = make_shared<WorkStatus>(workInfo_, uid);
    if (WorkSchedUtils::IsSystemApp() && workStatus->IsSpecial()) {
        WS_HILOGI("bundleName:%{public}s, IsSystem:%{public}d, IsSpecial:%{public}d", workInfo_.GetBundleName().c_str(),
            WorkSchedUtils::IsSystemApp(), workStatus->IsSpecial());
        workStatus->UpdateUidLastTimeMap();
    }
    int32_t ret = workPolicyManager_->AddWork(workStatus, uid);
    if (ret == ERR_OK) {
        workQueueManager_->AddWork(workStatus);
        if (workInfo_.IsPersisted()) {
            std::lock_guard<ffrt::recursive_mutex> lock(mutex_);
            workStatus->workInfo_->RefreshUid(uid);
            persistedMap_.emplace(workStatus->workId_, workStatus->workInfo_);
            RefreshPersistedWorks();
        }
        GetHandler()->RemoveEvent(WorkEventHandler::CHECK_CONDITION_MSG);
        GetHandler()->SendEvent(InnerEvent::Get(WorkEventHandler::CHECK_CONDITION_MSG, 0),
            CHECK_CONDITION_DELAY);
    }
    return ret;
}

void WorkSchedulerService::AddWorkInner(WorkInfo& workInfo)
{
    WS_HILOGD("come in");
    if (workInfo.GetUid() > 0) {
#ifdef CAR_PLATFORM
        workInfo.ClearDeepIdleExtraConditions();
#endif
        if (!CheckPerformanceSensitiveCondition(workInfo)) {
            WS_HILOGE("check performance sensitive condition failed.");
            return;
        }
        shared_ptr<WorkStatus> workStatus = make_shared<WorkStatus>(workInfo, workInfo.GetUid());
        if (workPolicyManager_->AddWork(workStatus, workInfo.GetUid()) == ERR_OK) {
            workQueueManager_->AddWork(workStatus);
        }
    } else {
        WS_HILOGE("uid is invalid : %{public}d", workInfo.GetUid());
    }
}

int32_t WorkSchedulerService::StartWorkForInner(const WorkInfo& workInfo)
{
    HitraceScoped traceScoped(HITRACE_TAG_OHOS, "WorkSchedulerService::StartWorkForInner");
    if (!CheckCallingToken() || !CheckCallingServiceName()) {
        WS_HILOGE("StartWorkForInner not allowed.");
        return E_PERMISSION_DENIED;
    }
    WorkInfo workInfo_ = workInfo;
    workInfo_.SetIsInnerApply(true);
    int32_t timerId = SetTimer();
    int32_t uid;
    if (!GetUidByBundleName(workInfo_.GetBundleName(), uid)) {
        CancelTimer(timerId);
        return E_INVALID_PROCESS_NAME;
    }
    int32_t ret = StartWorkInner(workInfo_, uid);
    CancelTimer(timerId);
    return ret;
}

int32_t WorkSchedulerService::StopWork(const WorkInfo& workInfo)
{
    HitraceScoped traceScoped(HITRACE_TAG_OHOS, "WorkSchedulerService::StopWork");
    WorkInfo workInfo_ = workInfo;
    if (!ready_.load()) {
        WS_HILOGE("service is not ready.");
        return E_SERVICE_NOT_READY;
    }
    int32_t uid = IPCSkeleton::GetCallingAppUid();
    if (checkBundle_.load() && !CheckWorkInfo(workInfo_, uid)) {
        WS_HILOGE("check workInfo failed, bundleName inconsistency.");
        return E_CHECK_WORKINFO_FAILED;
    }
    shared_ptr<WorkStatus> workStatus = workPolicyManager_->FindWorkStatus(workInfo_, uid);
    if (workStatus == nullptr) {
        WS_HILOGE("workStatus is nullptr");
        return E_WORK_NOT_EXIST_FAILED;
    }
    WS_HILOGI("StopWork %{public}s workId:%{public}d", workInfo_.GetBundleName().c_str(), workInfo_.GetWorkId());
    StopWorkInner(workStatus, uid, false, false);
    return ERR_OK;
}

int32_t WorkSchedulerService::StopWorkForInner(const WorkInfo& workInfo, bool needCancel)
{
    HitraceScoped traceScoped(HITRACE_TAG_OHOS, "WorkSchedulerService::StopWorkForInner");
    if (!CheckCallingToken() || !CheckCallingServiceName()) {
        WS_HILOGE("StopWorkForInner not allowed.");
        return E_PERMISSION_DENIED;
    }
    WorkInfo workInfo_ = workInfo;
    if (!ready_.load()) {
        WS_HILOGE("service is not ready.");
        return E_SERVICE_NOT_READY;
    }
    int32_t uid;
    if (!GetUidByBundleName(workInfo_.GetBundleName(), uid)) {
        return E_INVALID_PROCESS_NAME;
    }
    shared_ptr<WorkStatus> workStatus = workPolicyManager_->FindWorkStatus(workInfo_, uid);
    if (workStatus == nullptr) {
        WS_HILOGE("workStatus is nullptr");
        return E_WORK_NOT_EXIST_FAILED;
    }
    WS_HILOGI("StopWorkForInner %{public}s workId:%{public}d",
        workInfo_.GetBundleName().c_str(), workInfo_.GetWorkId());
    StopWorkInner(workStatus, uid, needCancel, false);
    return ERR_OK;
}

int32_t WorkSchedulerService::StopAndCancelWork(const WorkInfo& workInfo)
{
    if (!ready_.load()) {
        WS_HILOGE("service is not ready.");
        return E_SERVICE_NOT_READY;
    }
    WorkInfo workInfo_ = workInfo;
    int32_t uid = IPCSkeleton::GetCallingAppUid();
    if (checkBundle_.load() && !CheckWorkInfo(workInfo_, uid)) {
        WS_HILOGE("check workInfo failed, bundleName inconsistency.");
        return E_CHECK_WORKINFO_FAILED;
    }
    shared_ptr<WorkStatus> workStatus = workPolicyManager_->FindWorkStatus(workInfo_, uid);
    if (workStatus == nullptr) {
        WS_HILOGE("workStatus is nullptr");
        return E_WORK_NOT_EXIST_FAILED;
    }
    StopWorkInner(workStatus, uid, true, false);
    if (workStatus->persisted_) {
        std::lock_guard<ffrt::recursive_mutex> lock(mutex_);
        persistedMap_.erase(workStatus->workId_);
        RefreshPersistedWorks();
    }
    WS_HILOGI("StopAndCancelWork %{public}s workId:%{public}d",
        workInfo_.GetBundleName().c_str(), workInfo_.GetWorkId());
    return ERR_OK;
}

bool WorkSchedulerService::StopWorkInner(std::shared_ptr<WorkStatus> workStatus, int32_t uid,
    const bool needCancel, bool isTimeOut)
{
    std::pair<bool, bool> result = workPolicyManager_->StopWork(workStatus, uid, needCancel, isTimeOut);
    if (result.second) {
        workQueueManager_->CancelWork(workStatus);
    }
    if (!isTimeOut && result.first) {
        workPolicyManager_->RemoveWatchDog(workStatus);
    }
    return result.first;
}

void WorkSchedulerService::WatchdogTimeOut(std::shared_ptr<WorkStatus> workStatus)
{
    StopWorkInner(workStatus, workStatus->uid_, false, true);
}

int32_t WorkSchedulerService::StopAndClearWorks()
{
    HitraceScoped traceScoped(HITRACE_TAG_OHOS, "WorkSchedulerService::StopAndClearWorks");
    if (!ready_.load()) {
        WS_HILOGE("service is not ready.");
        return E_SERVICE_NOT_READY;
    }
    StopAndClearWorksByUid(IPCSkeleton::GetCallingAppUid());
    return ERR_OK;
}

bool WorkSchedulerService::StopAndClearWorksByUid(int32_t uid)
{
    WS_HILOGD("Stop and clear works by Uid:%{public}d", uid);
    list<std::shared_ptr<WorkStatus>> allWorks = workPolicyManager_->GetAllWorkStatus(uid);
    list<std::string> workIdList;
    std::transform(allWorks.cbegin(), allWorks.cend(), std::back_inserter(workIdList),
        [](std::shared_ptr<WorkStatus> work) { return work->workId_; });
    bool ret = workQueueManager_->StopAndClearWorks(allWorks)
        && workPolicyManager_->StopAndClearWorks(uid);
    if (ret) {
        std::lock_guard<ffrt::recursive_mutex> lock(mutex_);
        for (auto workId : workIdList) {
            if (persistedMap_.count(workId) != 0) {
                persistedMap_.erase(workId);
            }
        }
        RefreshPersistedWorks();
    }
    return ret;
}

int32_t WorkSchedulerService::IsLastWorkTimeout(int32_t workId, bool &result)
{
    HitraceScoped traceScoped(HITRACE_TAG_OHOS, "WorkSchedulerService::IsLastWorkTimeout");
    if (!ready_.load()) {
        WS_HILOGE("service is not ready.");
        return E_SERVICE_NOT_READY;
    }
    int32_t uid = IPCSkeleton::GetCallingAppUid();
    return workPolicyManager_->IsLastWorkTimeout(workId, uid, result);
}

void WorkSchedulerService::OnConditionReady(shared_ptr<vector<shared_ptr<WorkStatus>>> workStatusVector)
{
    workPolicyManager_->OnConditionReady(workStatusVector);
}

int32_t WorkSchedulerService::ObtainAllWorks(std::vector<WorkInfo>& workInfos)
{
    HitraceScoped traceScoped(HITRACE_TAG_OHOS, "WorkSchedulerService::ObtainAllWorks");
    int32_t uid = IPCSkeleton::GetCallingAppUid();
    if (!ready_.load()) {
        WS_HILOGE("service is not ready.");
        return E_SERVICE_NOT_READY;
    }
    workInfos = workPolicyManager_->ObtainAllWorks(uid);
    return ERR_OK;
}

int32_t WorkSchedulerService::ObtainWorksByUidAndWorkIdForInner(int32_t uid,
    std::vector<WorkInfo>& workInfos, int32_t workId)
{
    HitraceScoped traceScoped(HITRACE_TAG_OHOS, "WorkSchedulerService::ObtainWorksByUidAndWorkIdForInner");
    if (!ready_.load()) {
        WS_HILOGE("service is not ready.");
        return E_SERVICE_NOT_READY;
    }
    if (!CheckCallingToken()) {
        WS_HILOGE("ObtainWorksByUidAndWorkIdForInner not allowed.");
        return E_PERMISSION_DENIED;
    }
    if (workId != -1) {
        std::shared_ptr<WorkInfo> workInfoPtr = workPolicyManager_->GetWorkStatus(uid, workId);
        if (workInfoPtr != nullptr) {
            workInfos.push_back(*workInfoPtr);
            return ERR_OK;
        } else {
            WS_HILOGE("uid: %{public}d, workId: %{public}d no have task.", uid, workId);
            return E_WORK_NOT_EXIST_FAILED;
        }
    }
    workInfos = workPolicyManager_->ObtainAllWorks(uid);
    return ERR_OK;
}

int32_t WorkSchedulerService::GetWorkStatus(int32_t workId, WorkInfo& workInfo)
{
    HitraceScoped traceScoped(HITRACE_TAG_OHOS, "WorkSchedulerService::GetWorkStatus");
    int32_t uid = IPCSkeleton::GetCallingAppUid();
    if (!ready_.load()) {
        WS_HILOGE("service is not ready.");
        return E_SERVICE_NOT_READY;
    }
    std::shared_ptr<WorkInfo> workInfoPtr = workPolicyManager_->GetWorkStatus(uid, workId);
    if (workInfoPtr != nullptr) {
        workInfo = *workInfoPtr;
        return ERR_OK;
    }
    return E_WORK_NOT_EXIST_FAILED;
}

int32_t WorkSchedulerService::GetAllRunningWorks(std::vector<WorkInfo>& workInfos)
{
    if (!ready_.load()) {
        WS_HILOGE("service is not ready.");
        return E_SERVICE_NOT_READY;
    }
    if (!CheckProcessName()) {
        return E_INVALID_PROCESS_NAME;
    }
    workInfos = workPolicyManager_->GetAllRunningWorks();
    return ERR_OK;
}

void WorkSchedulerService::UpdateWorkBeforeRealStart(std::shared_ptr<WorkStatus> work)
{
    if (work == nullptr) {
        return;
    }
    work->UpdateTimerIfNeed();
    if (work->NeedRemove()) {
        workQueueManager_->RemoveWork(work);
        if (work->persisted_ && !work->IsRepeating()) {
            std::lock_guard<ffrt::recursive_mutex> lock(mutex_);
            persistedMap_.erase(work->workId_);
            RefreshPersistedWorks();
        }
    }
}

bool WorkSchedulerService::AllowDump()
{
    Security::AccessToken::AccessTokenID tokenId = IPCSkeleton::GetFirstTokenID();
    int32_t ret = Security::AccessToken::AccessTokenKit::VerifyAccessToken(tokenId, "ohos.permission.DUMP");
    if (ret != Security::AccessToken::PermissionState::PERMISSION_GRANTED) {
        WS_HILOGE("CheckPermission failed");
        return false;
    }
    return true;
}

bool WorkSchedulerService::IsDumpForExt(const std::vector<std::string>& argsInStr, std::string& result)
{
    if (argsInStr.empty() || argsInStr[0] != "-ext") {
        return false;
    }
    std::vector<std::string> extArgs(argsInStr.begin() + 1, argsInStr.end());
    SaWorkIntfManager::GetInstance().Dump(extArgs, result);
    return true;
}

void WorkSchedulerService::DumpProcessForEngMode(std::vector<std::string> &argsInStr, std::string &result)
{
    if (IsDumpForExt(argsInStr, result)) {
        return;
    }
    switch (argsInStr.size()) {
        case 0:
            // hidumper -s said '-h'
            DumpUsage(result);
            break;
        case DUMP_OPTION + 1:
            // hidumper -s said '-h' or hidumper -s said '-a'
            if (argsInStr[DUMP_OPTION] == "-h") {
                DumpUsage(result);
            } else if (argsInStr[DUMP_OPTION] == "-a") {
                DumpAllInfo(result);
            } else if (argsInStr[DUMP_OPTION] == "-r") {
                DumpParamRestore(result);
            } else {
                result.append("Error params.");
            }
            break;
        case DUMP_PARAM_INDEX + 1:
            if (argsInStr[DUMP_OPTION] == "-k") {
                string key = argsInStr[DUMP_PARAM_INDEX];
                string value;
                WorkDatashareHelper::GetInstance().GetStringValue(key, value);
                result.append("key: " + key + ", value: " + value);
                break;
            }
            DumpParamSet(argsInStr[DUMP_OPTION], argsInStr[DUMP_PARAM_INDEX], result);
            break;
        case DUMP_VALUE_INDEX + 1:
            DumpTwoParamsSet(argsInStr, result);
            break;
        default:
            result.append("Error params.");
    }
}

int32_t WorkSchedulerService::Dump(int32_t fd, const std::vector<std::u16string>& args)
{
    if (!AllowDump()) {
        return ERR_OK;
    }
    std::string result;
    if (!ready_.load()) {
        WS_HILOGE("service is not ready.");
        result.append("service is not ready.");
        if (!SaveStringToFd(fd, result)) {
            WS_HILOGE("save to fd failed.");
        }
        return ERR_OK;
    }

    std::vector<std::string> argsInStr;
    std::transform(args.begin(), args.end(), std::back_inserter(argsInStr),
        [](const std::u16string &arg) {
        return Str16ToStr8(arg);
    });
    bool debugable = OHOS::system::GetIntParameter("const.debuggable", 0) == 1;
    if (WorkSchedUtils::IsUserMode()) {
        WS_HILOGD("User mode.");
        DumpProcessForUserMode(argsInStr, result);
    } else if (debugable) {
        WS_HILOGD("Eng mode.");
        DumpProcessForEngMode(argsInStr, result);
    }
    if (!SaveStringToFd(fd, result)) {
        WS_HILOGE("save to fd failed.");
    }
    return ERR_OK;
}

void WorkSchedulerService::DumpProcessForUserMode(std::vector<std::string> &argsInStr, std::string &result)
{
    if (argsInStr.size() == 0 || argsInStr[0] == "-h") {
        DumpUsageForUserMode(result);
        return;
    }

    if (argsInStr.size() == (DUMP_VALUE_INDEX + 1) && argsInStr[DUMP_OPTION] == "-t") {
        DumpProcessWorks(argsInStr[DUMP_PARAM_INDEX], argsInStr[DUMP_VALUE_INDEX], result);
    } else if (argsInStr.size() == (DUMP_VALUE_INDEX + 1) && argsInStr[DUMP_OPTION] == "-s") {
        DumpLoadSaWorks(argsInStr[DUMP_PARAM_INDEX], argsInStr[DUMP_VALUE_INDEX], result);
    }
}

void WorkSchedulerService::DumpUsageForUserMode(std::string &result)
{
    result.append("usage: workscheduler dump [<options>]\n")
        .append("    -h: show the help.\n");
    DumpCommonUsage(result);
}

void WorkSchedulerService::DumpCommonUsage(std::string &result)
{
    result.append("    -t (bundleName) (abilityName): trigger the bundleName all works.\n")
        .append("    -s (saId) (uId): load or report sa.\n");
}

void WorkSchedulerService::DumpUsage(std::string &result)
{
    result.append("usage: workscheduler dump [<options>]\n")
        .append("    -h: show the help.\n")
        .append("    -a: show all info.\n")
        .append("    -r: restore dump command settings.\n")
        .append("    -d event info: show the event info.\n")
        .append("    -d (eventType) (TypeValue): publish the event.\n")
        .append("    -f (uId) (workId): trigger the work.\n")
        .append("    -x (uid) (option): pause or resume the work.\n")
        .append("    -memory (number): set the available memory.\n")
        .append("    -watchdog_time (number): set watch dog time, default 120000.\n")
        .append("    -repeat_time_min (number): set min repeat cycle time, default 1200000.\n")
        .append("    -min_interval (number): set min interval time, set 0 means close test mode.\n")
        .append("    -cpu (number): set the usage cpu.\n")
        .append("    -count (number): set the max running task count.\n")
        .append("    -thermalLevel (number): set the thermal level.\n")
        .append("    -ext (args): dump ext info.\n")
        .append("    -high_perf_duration (number): set high perf duration, unit ms, max 600000.\n")
#ifndef CAR_PLATFORM
        .append("    -idle_time (number): set deep idle screen off time, unit ms, default 1860000.\n")
#endif
        .append("    -group (uid) (group): set app group, group: 10|20|30|40|50|60.\n")
        .append("    -b (bundleName) (abilityName): run backgroundloader task for App.\n");
    DumpCommonUsage(result);
}

void WorkSchedulerService::DumpAllInfo(std::string &result)
{
    result.append("================Work Queue Infos================\n");
    if (workQueueManager_ != nullptr) {
        workQueueManager_->Dump(result);
    }
    result.append("================Work Policy Infos================\n");
    if (workPolicyManager_ != nullptr) {
        workPolicyManager_->Dump(result);
    }
    result.append("================Other Infos================\n");
    result.append("Need check bundle:" + std::to_string(checkBundle_.load()) + "\n")
        .append("Dump set memory:" + std::to_string(workPolicyManager_->GetDumpSetMemory()) + "\n")
        .append("Repeat cycle time min:" + std::to_string(workQueueManager_->GetTimeCycle()) + "\n")
        .append("Watchdog time:" + std::to_string(workPolicyManager_->GetWatchdogTime()) + "\n")
        .append("Exemption bundle whitelist:" + DumpExemptionBundles() + "\n")
        .append("Efficiency Resource whitelist:" + DumpEffiResApplyUid() + "\n");
}

bool WorkSchedulerService::IsDebugApp(const std::string &bundleName)
{
    sptr<ISystemAbilityManager> systemAbilityManager =
        SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    if (!systemAbilityManager) {
        WS_HILOGE("fail to get system ability mgr.");
        WorkSchedUtil::HiSysEventException(EventErrorCode::WORK_CHECK, "fail to get system ability manager");
        return false;
    }
    sptr<IRemoteObject> remoteObject = systemAbilityManager->GetSystemAbility(BUNDLE_MGR_SERVICE_SYS_ABILITY_ID);
    if (!remoteObject) {
        WS_HILOGE("fail to get bundle manager proxy.");
        WorkSchedUtil::HiSysEventException(EventErrorCode::WORK_CHECK, "fail to get bundle manager proxy");
        return false;
    }
    sptr<IBundleMgr> bundleMgr =  iface_cast<IBundleMgr>(remoteObject);
    if (bundleMgr == nullptr) {
        WS_HILOGE("iface_cast IBundleMgr failed.");
        WorkSchedUtil::HiSysEventException(EventErrorCode::WORK_CHECK, "iface_cast IBundleMgr failed");
        return false;
    }
    BundleInfo bundleInfo;
    int32_t currentAccountId = WorkSchedUtils::GetCurrentAccountId();
    if (bundleMgr->GetBundleInfo(bundleName, BundleFlag::GET_BUNDLE_WITH_ABILITIES,
        bundleInfo, currentAccountId)) {
        WS_HILOGD("bundleUid : %{public}d , debug : %{public}d.", bundleInfo.uid, bundleInfo.applicationInfo.debug);
        return bundleInfo.applicationInfo.debug;
    }
    WS_HILOGE("Get bundle info failed.");
    WorkSchedUtil::HiSysEventException(EventErrorCode::WORK_CHECK, "fail to get bundle info");
    return false;
}

void WorkSchedulerService::DumpProcessWorks(const std::string &bundleName, const std::string &abilityName,
    std::string &result)
{
    if (bundleName.empty() || abilityName.empty()) {
        result.append("param error");
        return;
    }
    workPolicyManager_->DumpCheckIdeWorkToRun(bundleName, abilityName);
}

void WorkSchedulerService::DumpTriggerWork(const std::string& uIdStr, const std::string& workIdStr, std::string& result)
{
    if (uIdStr.empty() || workIdStr.empty() || !std::all_of(uIdStr.begin(), uIdStr.end(), ::isdigit)
        || !std::all_of(workIdStr.begin(), workIdStr.end(), ::isdigit)) {
        result.append("param invalid\n");
        return;
    }
    int32_t uId = std::atoi(uIdStr.c_str());
    if (uId <= 0) {
        result.append("uIdStr param invalid, uIdStr:" + uIdStr + "\n");
        return;
    }
    int32_t workId = std::atoi(workIdStr.c_str());
    if (workId <= 0) {
        result.append("workIdStr param invalid, workIdStr:" + workIdStr + "\n");
        return;
    }
    workPolicyManager_->DumpTriggerWork(uId, workId, result);
}

void WorkSchedulerService::DumpRunningWorks(const std::string &uidStr, const std::string &option, std::string &result)
{
    if (!std::all_of(uidStr.begin(), uidStr.end(), ::isdigit) || option.empty()) {
        result.append("param error");
        return;
    }

    int32_t uid = std::atoi(uidStr.c_str());
    if (uid == 0) {
        result.append("uidStr param error, uidStr:" + uidStr);
        return;
    }
    int32_t ret = ERR_OK;
    if (option == "p") {
        ret = workPolicyManager_->PauseRunningWorks(uid);
    } else if (option == "r") {
        ret = workPolicyManager_->ResumePausedWorks(uid);
    } else {
        result.append("param error");
    }

    if (ret != ERR_OK) {
        auto iter = paramErrCodeMsgMap.find(ret);
        if (iter != paramErrCodeMsgMap.end()) {
            result.append("BussinessError:" + iter->second);
        }
    }
}

std::string WorkSchedulerService::DumpEffiResApplyUid()
{
    std::lock_guard<ffrt::mutex> lock(whitelistMutex_);
    if (whitelist_.empty()) {
        return "[]";
    }
    std::string res {""};
    for (auto &it : whitelist_) {
        res.append(std::to_string(it) + " ");
    }
    WS_HILOGD("GetWhiteList  : %{public}s", res.c_str());
    return res;
}

std::string WorkSchedulerService::DumpExemptionBundles()
{
    std::set<std::string> exemptionBundles = GetExemptionBundles();
    if (exemptionBundles.empty()) {
        return "[]";
    }

    std::string bundles {""};
    for (auto &bundle : exemptionBundles) {
        bundles.append(bundle + " ");
    }
    return bundles;
}

void WorkSchedulerService::DumpSetNapState(const std::string& value, std::string& result)
{
#ifdef DEVICE_STANDBY_ENABLE
    sptr<WorkStandbyStateChangeCallback> standbyObserver;
    {
        std::lock_guard<ffrt::mutex> observerLock(observerMutex_);
        standbyObserver = standbyStateObserver_;
    }

    if (standbyObserver == nullptr) {
        result.append("standby state observer is nullptr.");
        return;
    }
    standbyObserver->OnDeviceIdleMode(std::atoi(value.c_str()), 0);
#endif
}

void WorkSchedulerService::DumpParamSet(std::string &key, std::string &value, std::string &result)
{
    if (workPolicyManager_ == nullptr || workQueueManager_ == nullptr) {
        result.append("workPolicyManager or workQueueManager is nullptr.");
        return;
    }
    if (!std::all_of(value.begin(), value.end(), ::isdigit)) {
        result.append("Error params.");
        return;
    }
    if (key == "-memory") {
        workPolicyManager_->SetMemoryByDump(std::atoi(value.c_str()));
        result.append("Set memory success.");
    } else if (key == "-watchdog_time") {
        workPolicyManager_->SetWatchdogTimeByDump(std::atoi(value.c_str()));
        result.append("Set watchdog time success.");
    } else if (key == "-repeat_time_min") {
        workQueueManager_->SetTimeCycle(std::atoi(value.c_str()));
        result.append("Set repeat time min value success.");
    } else if (key == "-min_interval") {
        workQueueManager_->SetMinIntervalByDump(std::atoi(value.c_str()));
        result.append("Set min interval value success.");
    } else if (key == "-cpu") {
        workPolicyManager_->SetCpuUsageByDump(std::atoi(value.c_str()));
        result.append("Set cpu success.");
    } else if (key == "-nap") {
        DumpSetNapState(value, result);
    } else if (key == "-count") {
        workPolicyManager_->SetMaxRunningCountByDump(std::atoi(value.c_str()));
        result.append("Set max running task count success.");
    } else if (key == "-thermalLevel") {
        workPolicyManager_->SetThermalLevelByDump(std::atoi(value.c_str()));
        result.append("Set thermal level success.");
    } else if (key == "-high_perf_duration") {
        DumpSetHighPerfDuration(value, result);
    } else if (key == "-idle_time") {
#ifndef CAR_PLATFORM
        workQueueManager_->SetIdleTime(std::atoi(value.c_str()));
        result.append("Set deep idle screen off time success.");
#endif
    } else {
        result.append("Error params.");
    }
}

void WorkSchedulerService::DumpSetHighPerfDuration(const std::string& value, std::string& result)
{
    uint64_t duration = static_cast<uint64_t>(std::atoi(value.c_str()));
    if (duration > MAX_HIGH_PERF_DURATION) {
        result.append("Duration exceeds max value.");
        return;
    }
    WorkStatus::SetHighPerfDuration(duration);
    result.append("Set high perf duration success.");
}

void WorkSchedulerService::DumpParamRestore(std::string &result)
{
    workPolicyManager_->SetMemoryByDump(INIT_DUMP_SET_MEMORY);
    workPolicyManager_->SetWatchdogTimeByDump(0);
#ifdef PC_PLATFORM
    workQueueManager_->SetTimeCycle(SYS_APP_MIN_REPEAT_TIME);
#else
    workQueueManager_->SetTimeCycle(TIME_CYCLE);
#endif
    workQueueManager_->SetMinIntervalByDump(0);
    workPolicyManager_->SetCpuUsageByDump(INIT_DUMP_SET_CPU);
    workPolicyManager_->SetMaxRunningCountByDump(-1);
    workPolicyManager_->SetThermalLevelByDump(INIT_DUMP_SET_THERMAL_LEVEL);
    result.append("Restore params success.");
}

void WorkSchedulerService::RefreshPersistedWorks()
{
    nlohmann::json root;
    std::lock_guard<ffrt::recursive_mutex> lock(mutex_);
    for (auto &it : persistedMap_) {
        if (it.second == nullptr) {
            WS_HILOGE("workInfo is nullptr");
            continue;
        }
        auto workInfo = it.second;
        string data = workInfo->ParseToJsonStr();
        const nlohmann::json &workJson = nlohmann::json::parse(data, nullptr, false);
        if (!workJson.is_discarded()) {
            root[it.first] = workJson;
        }
    }
    string result = root.dump(4);
    if (!CreateNodeFile()) {
        WS_HILOGE("Create node resources failed");
        return;
    }
    ofstream fout;
    std::string realPath;
    if (!WorkSchedUtils::ConvertFullPath(PERSISTED_FILE_PATH, realPath)) {
        WS_HILOGE("Get real path failed");
        WorkSchedUtil::HiSysEventException(EventErrorCode::SERVICE_INIT, "get real path failed");
        return;
    }
    WS_HILOGD("Refresh path %{private}s", realPath.c_str());
    fout.open(realPath, ios::out);
    fout<<result.c_str()<<endl;
    fout.close();
    ReportUserDataSizeEvent();
    WS_HILOGD("Refresh persisted works success");
}

bool WorkSchedulerService::CreateNodeFile()
{
    // 1. 创建目录失败且文件不存在
    if (mkdir(PERSISTED_PATH, S_IRWXU|S_IRWXG|S_IROTH|S_IXOTH) != 0 && errno != EEXIST) {
        WS_HILOGE("Create directory failed: %{private}s, errno: %{public}s", PERSISTED_PATH, strerror(errno));
        WorkSchedUtil::HiSysEventException(EventErrorCode::SERVICE_INIT, "fail to create directory");
        return false;
    }

    std::string realPath;
    if (!WorkSchedUtils::ConvertFullPath(PERSISTED_PATH, realPath)) {
        WS_HILOGE("Get real dir path failed");
        WorkSchedUtil::HiSysEventException(EventErrorCode::SERVICE_INIT, "get real dir path failed");
        return false;
    }

    std::string filePath = realPath + PERSISTED_FILE_NAME;
    // 2. 目录存在创建文件
    FILE *file = fopen(filePath.c_str(), "w+");
    if (file == nullptr) {
        if (errno == EEXIST) {
            WS_HILOGD("File already exists: %{private}s", filePath.c_str());
            return true;
        }
        WS_HILOGE("Fail to open file: %{private}s, errno: %{public}s", filePath.c_str(), strerror(errno));
        WorkSchedUtil::HiSysEventException(EventErrorCode::SERVICE_INIT, "fail to open file");
        return false;
    }

    // 3. 确保文件关闭成功
    if (fclose(file) != 0) {
        WS_HILOGE("Fail to close file: %{private}s, errno: %{public}s", filePath.c_str(), strerror(errno));
        WorkSchedUtil::HiSysEventException(EventErrorCode::SERVICE_INIT, "fail to close file");
        return false;
    }
    WS_HILOGD("Resources created successfully.");
    return true;
}

void WorkSchedulerService::UpdateEffiResApplyInfo(int32_t uid, bool isAdd)
{
    std::lock_guard<ffrt::mutex> lock(whitelistMutex_);
    if (isAdd) {
        whitelist_.emplace(uid);
    } else {
        whitelist_.erase(uid);
    }
}

bool WorkSchedulerService::CheckEffiResApplyInfo(int32_t uid)
{
    std::lock_guard<ffrt::mutex> lock(whitelistMutex_);
    return whitelist_.find(uid) != whitelist_.end();
}

void WorkSchedulerService::InitDeviceStandyWhitelist()
{
#ifdef DEVICE_STANDBY_ENABLE
    std::vector<DevStandbyMgr::AllowInfo> allowInfoArray;
    auto res = DevStandbyMgr::StandbyServiceClient::GetInstance().GetAllowList(DevStandbyMgr::AllowType::WORK_SCHEDULER,
        allowInfoArray, DevStandbyMgr::ReasonCodeEnum::REASON_APP_API);
    if (res != ERR_OK) {
        WS_HILOGE("GetAllowList fail");
        WorkSchedUtil::HiSysEventException(EventErrorCode::SERVICE_INIT, "get device standby white list failed");
        return;
    }
    WS_HILOGI("allowInfoArray size is %{public}d", static_cast<int32_t>(allowInfoArray.size()));
    std::list<std::string> tempList = {};
    for (const auto& item : allowInfoArray) {
        WS_HILOGI("Allow bundleName %{public}s", item.GetName().c_str());
        tempList.push_back(item.GetName());
    }
    DelayedSingleton<DataManager>::GetInstance()->AddDeviceStandyWhitelist(tempList);
#endif
}

void WorkSchedulerService::InitDeviceStandyRestrictlist()
{
#ifdef DEVICE_STANDBY_ENABLE
    std::vector<DevStandbyMgr::AllowInfo> allowInfoArray;
    auto res = DevStandbyMgr::StandbyServiceClient::GetInstance().GetRestrictList(
        DevStandbyMgr::AllowType::WORK_SCHEDULER, allowInfoArray, DevStandbyMgr::ReasonCodeEnum::REASON_APP_API);
    if (res != ERR_OK) {
        WS_HILOGE("GetRestrictlist fail");
        WorkSchedUtil::HiSysEventException(EventErrorCode::SERVICE_INIT, "get device standby restrict list failed");
        return;
    }
    WS_HILOGI("restrictInfoArray size is %{public}d", static_cast<int32_t>(allowInfoArray.size()));
    std::list<std::string> tempList = {};
    for (const auto& item : allowInfoArray) {
        WS_HILOGI("Restrict bundleName %{public}s", item.GetName().c_str());
        tempList.push_back(item.GetName());
    }
    DelayedSingleton<DataManager>::GetInstance()->AddDeviceStandyRestrictlist(tempList);
#endif
}

void WorkSchedulerService::OnAddSystemAbility(int32_t systemAbilityId, const std::string& deviceId)
{
    if (systemAbilityId == DEVICE_USAGE_STATISTICS_SYS_ABILITY_ID) {
#ifdef DEVICE_USAGE_STATISTICS_ENABLE
        GroupObserverInit();
#endif
    }
    if (systemAbilityId == DEVICE_STANDBY_SERVICE_SYSTEM_ABILITY_ID) {
        InitDeviceStandyWhitelist();
        InitDeviceStandyRestrictlist();
        RegisterStandbyStateObserver();
    }
}

void WorkSchedulerService::OnRemoveSystemAbility(int32_t systemAbilityId, const std::string& deviceId)
{
    if (systemAbilityId == DEVICE_STANDBY_SERVICE_SYSTEM_ABILITY_ID) {
        DelayedSingleton<DataManager>::GetInstance()->ClearDeviceStandyWhitelist();
        DelayedSingleton<DataManager>::GetInstance()->ClearDeviceStandyRestrictlist();
        if (!workQueueManager_) {
            return;
        }
        workQueueManager_->OnConditionChanged(WorkCondition::Type::STANDBY,
            std::make_shared<DetectorValue>(0, 0, false, std::string()));
#ifdef  DEVICE_STANDBY_ENABLE
        std::lock_guard<ffrt::mutex> observerLock(observerMutex_);
        standbyStateObserver_ = nullptr;
#endif
    } else if (systemAbilityId == DEVICE_USAGE_STATISTICS_SYS_ABILITY_ID) {
#ifdef DEVICE_USAGE_STATISTICS_ENABLE
        std::lock_guard<ffrt::mutex> observerLock(observerMutex_);
        groupObserver_ = nullptr;
        DelayedSingleton<DataManager>::GetInstance()->ClearAllGroup();
#endif
    }
}

#ifdef DEVICE_USAGE_STATISTICS_ENABLE
__attribute__((no_sanitize("cfi"))) void WorkSchedulerService::GroupObserverInit()
{
    if (!workQueueManager_) {
        return;
    }
    std::lock_guard<ffrt::mutex> observerLock(observerMutex_);
    if (!groupObserver_) {
        groupObserver_ = new (std::nothrow) WorkBundleGroupChangeCallback(workQueueManager_);
    }
    if (groupObserver_ && g_hasGroupObserver != ERR_OK) {
        g_hasGroupObserver =
            DeviceUsageStats::BundleActiveClient::GetInstance().RegisterAppGroupCallBack(groupObserver_);
    }
}
#endif

void WorkSchedulerService::RegisterStandbyStateObserver()
{
    if (!workQueueManager_) {
        return;
    }
#ifdef  DEVICE_STANDBY_ENABLE
    std::lock_guard<ffrt::mutex> observerLock(observerMutex_);
    if (standbyStateObserver_) {
        WS_HILOGD("standbyStateObserver_ is already exist, do not need repeat process.");
        return;
    }
    standbyStateObserver_ = new (std::nothrow) WorkStandbyStateChangeCallback(workQueueManager_);
    if (!standbyStateObserver_) {
        WorkSchedUtil::HiSysEventException(EventErrorCode::SERVICE_INIT, "create standby state observer failed");
        return;
    }
    standbyStateObserver_->SetSubscriberName(STRATEGY_NAME);
    ErrCode ret = DevStandbyMgr::StandbyServiceClient::GetInstance().SubscribeStandbyCallback(standbyStateObserver_);
    if (ret != ERR_OK) {
        WS_HILOGE("Subscriber standbyStateObserver_ failed.");
        WorkSchedUtil::HiSysEventException(EventErrorCode::SERVICE_INIT, "subscribe standby state observer failed");
        standbyStateObserver_ = nullptr;
    }
#endif
}

WEAK_FUNC bool WorkSchedulerService::CheckProcessName()
{
    Security::AccessToken::AccessTokenID tokenId = OHOS::IPCSkeleton::GetCallingTokenID();
    Security::AccessToken::NativeTokenInfo callingTokenInfo;
    Security::AccessToken::AccessTokenKit::GetNativeTokenInfo(tokenId, callingTokenInfo);
    if (WORK_SCHED_NATIVE_OPERATE_CALLER.find(callingTokenInfo.processName) == WORK_SCHED_NATIVE_OPERATE_CALLER.end()) {
        WS_HILOGE("check process name illegal access to this interface");
        WorkSchedUtil::HiSysEventException(EventErrorCode::TOKEN_CHECK, "illegal process name");
        return false;
    }
    return true;
}

WEAK_FUNC bool WorkSchedulerService::CheckCallingServiceName()
{
    Security::AccessToken::AccessTokenID tokenId = IPCSkeleton::GetCallingTokenID();
    Security::AccessToken::NativeTokenInfo callingTokenInfo;
    Security::AccessToken::AccessTokenKit::GetNativeTokenInfo(tokenId, callingTokenInfo);
    if (WORK_SCHED_SA_CALLER.find(callingTokenInfo.processName) == WORK_SCHED_SA_CALLER.end()) {
        WS_HILOGE("check process name illegal");
        return false;
    }
    return true;
}

int32_t WorkSchedulerService::PauseRunningWorks(int32_t uid)
{
    WS_HILOGD("pause Running Work Scheduler Work, uid:%{public}d", uid);
    if (!CheckProcessName() || !CheckCallingToken()) {
        return E_INVALID_PROCESS_NAME;
    }

    int32_t ret = workPolicyManager_->PauseRunningWorks(uid);
    return ret;
}

int32_t WorkSchedulerService::ResumePausedWorks(int32_t uid)
{
    WS_HILOGD("resume Paused Work Scheduler Work, uid:%{public}d", uid);
    if (!CheckProcessName() || !CheckCallingToken()) {
        return E_INVALID_PROCESS_NAME;
    }

    int32_t ret = workPolicyManager_->ResumePausedWorks(uid);
    return ret;
}

void WorkSchedulerService::TriggerWorkIfConditionReady()
{
    ConditionChecker checker(workQueueManager_);
    checker.CheckAllStatus();
}

int32_t WorkSchedulerService::StopDeepIdleWorks()
{
    if (!ready_.load()) {
        WS_HILOGE("service is not ready.");
        return E_SERVICE_NOT_READY;
    }
    std::list<std::shared_ptr<WorkStatus>> works =  workPolicyManager_->GetDeepIdleWorks();
    if (works.size() == 0) {
        WS_HILOGD("stop work by condition, no matched works");
        return ERR_OK;
    }

    for (shared_ptr<WorkStatus> workStatus : works) {
        if (StopWorkInner(workStatus, workStatus->uid_, false, false)) {
            WS_HILOGI("stop work by condition success, bundleName:%{public}s, workId:%{public}s",
                workStatus->bundleName_.c_str(), workStatus->workId_.c_str());
            continue;
        }
        WS_HILOGE("stop work by condition failed, bundleName:%{public}s, workId:%{public}s",
            workStatus->bundleName_.c_str(), workStatus->workId_.c_str());
    }
    return ERR_OK;
}

#ifdef CAR_PLATFORM
void WorkSchedulerService::ReportDeepIdleWorkStart(const std::shared_ptr<WorkInfo>& workInfo)
{
    if (workInfo == nullptr) {
        return;
    }
    nlohmann::json payload;
    payload["workId"] = std::to_string(workInfo->GetWorkId());
    payload["uid"] = std::to_string(workInfo->GetUid());
    payload["isSA"] = workInfo->IsSA() ? "true" : "false";
    ReportDataInProcess(ResourceSchedule::ResType::RES_TYPE_DEEP_IDLE_TASK,
        ResourceSchedule::ResType::DeepIdleTaskStatus::DEEP_IDLE_TASK_START, payload);
    WS_HILOGD("report deepIdleWork start to strategy.");
}

void WorkSchedulerService::ReportDeepIdleWorkStop(const std::shared_ptr<WorkInfo>& workInfo)
{
    if (workInfo == nullptr) {
        return;
    }
    nlohmann::json payload;
    payload["workId"] = std::to_string(workInfo->GetWorkId());
    payload["uid"] = std::to_string(workInfo->GetUid());
    payload["isSA"] = workInfo->IsSA() ? "true" : "false";
    ReportDataInProcess(ResourceSchedule::ResType::RES_TYPE_DEEP_IDLE_TASK,
        ResourceSchedule::ResType::DeepIdleTaskStatus::DEEP_IDLE_TASK_STOP, payload);
    WS_HILOGD("report deepIdleWork stop to strategy.");
}
#endif

int32_t WorkSchedulerService::SetWorkSchedulerConfig(const std::string &configData, int32_t sourceType)
{
    if (!ready_.load()) {
        WS_HILOGE("service is not ready");
        return E_SERVICE_NOT_READY;
    }
    if (!CheckProcessName() || !CheckCallingToken()) {
        return E_INVALID_PROCESS_NAME;
    }
    WS_HILOGD("Set work scheduler configData: %{private}s, sourceType: %{public}d", configData.c_str(), sourceType);
    DelayedSingleton<WorkSchedulerConfig>::GetInstance()->InitActiveGroupWhitelist(configData);
    return ERR_OK;
}

bool WorkSchedulerService::IsExemptionBundle(const std::string& checkBundleName)
{
    if (checkBundleName.empty()) {
        WS_HILOGE("check exemption bundle error, bundleName is empty");
        return false;
    }
    std::shared_lock<ffrt::shared_mutex> lock(configMutex_);
    return exemptionBundles_.find(checkBundleName) != exemptionBundles_.end();
}

bool WorkSchedulerService::LoadSa(std::shared_ptr<WorkStatus> workStatus, const std::string& action)
{
    if (!ready_.load()) {
        WS_HILOGE("service is not ready.");
        return false;
    }
    sptr<ISystemAbilityManager> samgr = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    if (samgr == nullptr) {
        WS_HILOGE("get SA manager failed.");
        WorkSchedUtil::HiSysEventException(EventErrorCode::LOAD_SA, "get system ability manager failed");
        return false;
    }
    int32_t saId = workStatus->workInfo_->GetSaId();
    bool isResidentSa = workStatus->workInfo_->IsResidentSa();
    sptr<IRemoteObject> object = samgr->CheckSystemAbility(saId);
    if (isResidentSa && object == nullptr) {
        WS_HILOGE("resident SA: %{public}d residentSA:%{public}d does not exist.", saId, isResidentSa);
        WorkSchedUtil::HiSysEventException(EventErrorCode::LOAD_SA, "sa dose not exist");
        return false;
    } else if (!isResidentSa && object == nullptr) {
        object = samgr->LoadSystemAbility(saId, TIME_OUT);
        if (object == nullptr) {
            WS_HILOGE("load SA: %{public}d residentSA:%{public}d failed.", saId, isResidentSa);
            WorkSchedUtil::HiSysEventException(EventErrorCode::LOAD_SA, "load system ability failed");
            return false;
        }
        WS_HILOGI("load SA: %{public}d residentSA:%{public}d successed.", saId, isResidentSa);
    }
    nlohmann::json payload;
    payload["action"] = action;
    payload["saId"] = std::to_string(saId);
    uint32_t type = ResourceSchedule::ResType::RES_TYPE_DEVICE_IDLE;
    ReportDataInProcess(type, 0, payload);
    WS_HILOGI("Report SA: %{public}d residentSA:%{public}d successed.", saId, isResidentSa);
    return true;
}

void WorkSchedulerService::DumpLoadSaWorks(const std::string &saIdStr, const std::string &uidStr, std::string &result)
{
    if (!std::all_of(saIdStr.begin(), saIdStr.end(), ::isdigit) ||
        !std::all_of(uidStr.begin(), uidStr.end(), ::isdigit)) {
        result.append("param error.");
        return;
    }
    int32_t saId = std::atoi(saIdStr.c_str());
    int32_t uid = std::atoi(uidStr.c_str());
    if (saId <= 0 || uid <= 0) {
        result.append("the parameter is invalid.");
        return;
    }
    auto sa = workPolicyManager_->FindSA(saId, uid);
    if (sa == nullptr) {
        result.append("the sa does not exist.");
        return;
    }
    if (LoadSa(sa, "hidumper")) {
        result.append("load sa success.");
        return;
    }
    result.append("load sa failed.");
}

void WorkSchedulerService::DumpGetWorks(const std::string &uidStr, const std::string &workIdStr, std::string &result)
{
    if (workIdStr.empty() || uidStr.empty()) {
        result.append("param error.");
        return;
    }
    int32_t workId = std::atoi(workIdStr.c_str());
    int32_t uid = std::atoi(uidStr.c_str());
    if (uid < 0) {
        result.append("the parameter is invalid.");
        return;
    }
    std::vector<WorkInfo> workInfos;
    int32_t ret = ObtainWorksByUidAndWorkIdForInner(uid, workInfos, workId);
    if (ret != ERR_OK) {
        result.append("get work fail.");
        return;
    }
    if (workInfos.size() == 0) {
        result.append("no have workscheduler task.");
        return;
    }
    for (auto &info : workInfos) {
        info.Dump(result);
    }
}

void WorkSchedulerService::HandleDeepIdleMsg(int32_t saId)
{
    if (!ready_.load()) {
        WS_HILOGE("service is not ready.");
        return;
    }
    workQueueManager_->OnConditionChanged(WorkCondition::Type::DEEP_IDLE,
        std::make_shared<DetectorValue>(saId, 0, true, std::string()));
    if (saId == DEFAULT_SA_ID) {
        WorkSchedUtil::HiSysEventStateChanged({"DEEP_IDLE", 1});
    }
}

bool WorkSchedulerService::IsPreinstalledBundle(const std::string& checkBundleName)
{
    if (checkBundleName.empty()) {
        WS_HILOGE("check preinstalled bundle error, bundleName is empty");
        return false;
    }
    std::shared_lock<ffrt::shared_mutex> lock(configMutex_);
    return preinstalledBundles_.find(checkBundleName) != preinstalledBundles_.end();
}

int32_t WorkSchedulerService::StartWorkForSA(const SaWorkInfo& workInfo)
{
    HitraceScoped traceScoped(HITRACE_TAG_OHOS, "WorkSchedulerService::StartWorkForSA");
    if (!ready_.load()) {
        WS_HILOGE("service is not ready.");
        return E_SERVICE_NOT_READY;
    }
    WS_HILOGD("uid:%{public}d, workId:%{public}d", workInfo.GetUid(), workInfo.GetWorkId());
    return SaWorkIntfManager::GetInstance().StartWorkForSA(workInfo);
}

int32_t WorkSchedulerService::StopWorkForSA(const SaWorkInfo& workInfo, bool needCancel, bool workDone)
{
    HitraceScoped traceScoped(HITRACE_TAG_OHOS, "WorkSchedulerService::StopWorkForSA");
    if (!ready_.load()) {
        WS_HILOGE("service is not ready.");
        return E_SERVICE_NOT_READY;
    }
    WS_HILOGD("uid:%{public}d, workId:%{public}d, needCancel:%{public}d, workDone:%{public}d",
        workInfo.GetUid(), workInfo.GetWorkId(), needCancel, workDone);
    return SaWorkIntfManager::GetInstance().StopWorkForSA(workInfo, needCancel, workDone);
}

int32_t WorkSchedulerService::SetTimer()
{
#ifdef HICOLLIE_ENABLE
    int32_t idTimer = HiviewDFX::INVALID_ID;
    std::string collieName = "WorkSchedulerService:START_WORK";
    unsigned int flag = HiviewDFX::XCOLLIE_FLAG_LOG | HiviewDFX::XCOLLIE_FLAG_RECOVERY;
    auto TimerCallback = [](void *) {
        WS_HILOGE("OnRemoteRequest timeout func: START_WORK");
    };
    idTimer = HiviewDFX::XCollie::GetInstance().SetTimer(
        collieName, XCOLLIE_TIMEOUT_SECONDS, TimerCallback, nullptr, flag);
    WS_HILOGI("SetTimer id: %{public}d, name: %{public}s.", idTimer, collieName.c_str());
    return idTimer;
#else
    WS_HILOGD("No HICOLLIE_ENABLE");
    return -1;
#endif
}

void WorkSchedulerService::CancelTimer(int32_t id)
{
#ifdef HICOLLIE_ENABLE
    if (id == HiviewDFX::INVALID_ID) {
        return;
    }
    WS_HILOGI("CancelTimer id: %{public}d.", id);
    HiviewDFX::XCollie::GetInstance().CancelTimer(id);
#else
    return;
#endif
}

bool WorkSchedulerService::CheckCallingToken()
{
    Security::AccessToken::AccessTokenID tokenId = IPCSkeleton::GetCallingTokenID();
    auto tokenFlag = Security::AccessToken::AccessTokenKit::GetTokenTypeFlag(tokenId);
    if (tokenFlag == Security::AccessToken::ATokenTypeEnum::TOKEN_NATIVE ||
        tokenFlag == Security::AccessToken::ATokenTypeEnum::TOKEN_SHELL) {
        return true;
    }
    return false;
}

uint64_t GetRemainPartitionSize(const std::string& partitionName)
{
    struct statfs stat;
    if (statfs(partitionName.c_str(), &stat) != 0) {
        return -1;
    }
    uint64_t blockSize = stat.f_bsize;
    uint64_t freeSize = stat.f_bfree * blockSize;
    constexpr double units = 1024.0;
    return freeSize / (units * units);
}

std::vector<uint64_t> GetFileOrFolderSize(const std::vector<std::string>& paths)
{
    std::vector<uint64_t> folderSize;
    for (auto path : paths) {
        folderSize.emplace_back(OHOS::GetFolderSize(path));
    }
    return folderSize;
}

void WorkSchedulerService::ReportUserDataSizeEvent()
{
    std::vector<std::string> paths = {
        "/data/service/el1/public/WorkScheduler/"
    };
    uint64_t remainPartitionSize = GetRemainPartitionSize("/data");
    std::vector<uint64_t> folderSize = GetFileOrFolderSize(paths);
    HiSysEventWrite(HiviewDFX::HiSysEvent::Domain::FILEMANAGEMENT, "USER_DATA_SIZE",
        HiviewDFX::HiSysEvent::EventType::STATISTIC,
        "COMPONENT_NAME", "work_scheduler",
        "PARTITION_NAME", "/data",
        "REMAIN_PARTITION_SIZE", remainPartitionSize,
        "FILE_OR_FOLDER_PATH", paths,
        "FILE_OR_FOLDER_SIZE", folderSize);
}

bool WorkSchedulerService::HasDeepIdleTime()
{
    std::shared_lock<ffrt::shared_mutex> lock(configMutex_);
    return !deepIdleTimeMap_.empty();
}

std::map<int32_t, std::pair<int32_t, int32_t>> WorkSchedulerService::GetDeepIdleTimeMap()
{
    std::shared_lock<ffrt::shared_mutex> lock(configMutex_);
    return deepIdleTimeMap_;
}

bool WorkSchedulerService::NeedCreateTimer(int32_t saId, int32_t uid, int32_t time)
{
    auto sa = workPolicyManager_->FindSA(saId, uid);
    if (sa == nullptr) {
        WS_HILOGE("the sa %{public}d dose not exist", saId);
        return false;
    }
    uint32_t intervalTime = sa->workInfo_->GetTimeInterval();
    double lastTime = sa->TimeUntilLast();
    if (intervalTime < lastTime) {
        return true;
    }
    double nextTime = intervalTime - lastTime;
    return nextTime < time;
}

bool WorkSchedulerService::CheckPermission(const std::string &permission)
{
    Security::AccessToken::AccessTokenID callerToken = IPCSkeleton::GetCallingTokenID();
    int32_t ret = Security::AccessToken::AccessTokenKit::VerifyAccessToken(callerToken, permission);
    if (ret != Security::AccessToken::PermissionState::PERMISSION_GRANTED) {
        WS_HILOGE("CheckPermission failed");
        return false;
    }
    return true;
}

uint32_t WorkSchedulerService::GetMinCheckTime() const
{
    std::shared_lock<ffrt::shared_mutex> lock(configMutex_);
    return minCheckTime_;
}
 
void WorkSchedulerService::SetMinCheckTime(const uint32_t minCheckTime)
{
    std::unique_lock<ffrt::shared_mutex> lock(configMutex_);
    minCheckTime_ = minCheckTime;
}
 
void WorkSchedulerService::AddDeepIdleTimeToMap(const int32_t saId, const int32_t deepIdleTime, const int32_t uid)
{
    std::unique_lock<ffrt::shared_mutex> lock(configMutex_);
    if (deepIdleTimeMap_.count(saId) > 0) {
        deepIdleTimeMap_.at(saId) = std::pair<int32_t, int32_t>{deepIdleTime, uid};
    } else {
        deepIdleTimeMap_.emplace(saId, std::pair<int32_t, int32_t>{deepIdleTime, uid});
    }
}

void WorkSchedulerService::RemoveDeepIdleTimeToMap(const int32_t saId)
{
    std::unique_lock<ffrt::shared_mutex> lock(configMutex_);
    deepIdleTimeMap_.erase(saId);
}

void WorkSchedulerService::InsertPreinstalledBundles(const std::string &bundleName)
{
    std::unique_lock<ffrt::shared_mutex> lock(configMutex_);
    preinstalledBundles_.insert(bundleName);
}

void WorkSchedulerService::RemovePreinstalledBundles(const std::string &bundleName)
{
    std::unique_lock<ffrt::shared_mutex> lock(configMutex_);
    preinstalledBundles_.erase(bundleName);
}

void WorkSchedulerService::InsertExemptionBundles(const std::string &exemptionBundleName)
{
    std::unique_lock<ffrt::shared_mutex> lock(configMutex_);
    exemptionBundles_.insert(exemptionBundleName);
}
 
std::set<std::string> WorkSchedulerService::GetExemptionBundles() const
{
    std::shared_lock<ffrt::shared_mutex> lock(configMutex_);
    return exemptionBundles_;
}
 
void WorkSchedulerService::ClearExemptionBundles()
{
    std::unique_lock<ffrt::shared_mutex> lock(configMutex_);
    exemptionBundles_.clear();
}
 
void WorkSchedulerService::SetMinTimeCycle(const uint32_t minTimeCycle)
{
    std::unique_lock<ffrt::shared_mutex> lock(configMutex_);
    minTimeCycle_ = minTimeCycle;
}
 
void WorkSchedulerService::AddSpecialToMap(const std::string &bundleName, uint32_t time)
{
    std::unique_lock<ffrt::shared_mutex> lock(configMutex_);
    if (specialMap_.count(bundleName) > 0) {
        specialMap_.at(bundleName) = time;
    } else {
        specialMap_.emplace(bundleName, time);
    }
}
 
void WorkSchedulerService::ClearSpecialToMap()
{
    std::unique_lock<ffrt::shared_mutex> lock(configMutex_);
    specialMap_.clear();
}

void WorkSchedulerService::InsertPreinstalledWorkId(const std::string &workId)
{
    std::unique_lock<ffrt::shared_mutex> lock(configMutex_);
    deletePreinstalledWorkId_.insert(workId);
}

void WorkSchedulerService::RemovePreinstalledWorkId(const std::string &workId)
{
    std::unique_lock<ffrt::shared_mutex> lock(configMutex_);
    deletePreinstalledWorkId_.erase(workId);
}

bool WorkSchedulerService::CheckPreinstalledWorkId(const std::string &workId)
{
    std::shared_lock<ffrt::shared_mutex> lock(configMutex_);
    return deletePreinstalledWorkId_.count(workId) > 0;
}

void WorkSchedulerService::RemovePersistedMap(const std::string &workId)
{
    std::lock_guard<ffrt::recursive_mutex> lock(mutex_);
    persistedMap_.erase(workId);
}
 
void WorkSchedulerService::UpdateCloudConfigMinRepeatTime(const nlohmann::json &specialRoot)
{
    if (!ready_.load()) {
        return;
    }
    std::map<std::string, uint32_t> newSpecialToMap {};
    uint32_t newMinCheckTime = 0;
    uint32_t minCheckTime = workQueueManager_->GetTimeCycle();
    for (const auto &it : specialRoot) {
        if (!it.is_object() || !it.contains("bundleName") || !it["bundleName"].is_string() ||
            !it.contains("time") || !it["time"].is_number_unsigned()) {
            WS_HILOGE("special content is error");
            continue;
        }
        uint32_t time = it["time"].get<uint32_t>();
        std::string bundleName = it["bundleName"].get<std::string>();
        if (time < SYS_APP_MIN_REPEAT_TIME) {
            WS_HILOGE("bundleName: %{public}s set time: %{public}d not available, must more than %{public}d",
                bundleName.c_str(), time, SYS_APP_MIN_REPEAT_TIME);
            continue;
        }
        if (minCheckTime > time) {
            newMinCheckTime = time;
        }
        WS_HILOGI("cloud config min repeat time app name: %{public}s, time %{public}d.", bundleName.c_str(), time);
        newSpecialToMap.emplace(bundleName, time);
    }
    uint32_t newTimeCycle = 0;
    {
        std::unique_lock<ffrt::shared_mutex> lock(configMutex_);
        specialMap_ = std::move(newSpecialToMap);
        if (newMinCheckTime != 0) {
            minCheckTime_ = newMinCheckTime;
        }
        if (minCheckTime_ && minCheckTime_ < workQueueManager_->GetTimeCycle()) {
            newTimeCycle = minCheckTime_;
        }
    }
    if (newTimeCycle != 0) {
        workQueueManager_->SetTimeCycle(newTimeCycle);
    }
}
 
void WorkSchedulerService::UpdateCloudConfigEngExemptionBundles(const nlohmann::json &exemptionBundlesRoot)
{
    if (!ready_.load()) {
        return;
    }
    std::set<std::string> newExemptionBundles {};
    for (const auto &exemptionBundleName : exemptionBundlesRoot) {
        if (exemptionBundleName.empty() || !exemptionBundleName.is_string()) {
            WS_HILOGE("Item type error");
        } else {
            std::string bundleName = exemptionBundleName.get<std::string>();
            WS_HILOGI("cloud config eng exemption bundle name: %{public}s", bundleName.c_str());
            newExemptionBundles.insert(bundleName);
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> lock(configMutex_);
        exemptionBundles_ = std::move(newExemptionBundles);
    }
}

bool WorkSchedulerService::CheckCloudConfigPreinstallDelete(const nlohmann::json &workJson)
{
    if (workJson.is_null() || workJson.empty()) {
        WS_HILOGE("workinfo json is empty");
        return false;
    }
    if (!workJson.is_object()) {
        WS_HILOGE("workinfo json is not object");
        return false;
    }
    return workJson.contains("delete");
}

void WorkSchedulerService::DeleteSaWork(std::shared_ptr<WorkInfo> workinfo)
{
    if (workinfo == nullptr || !workinfo->IsSA()) {
        WS_HILOGE("workinfo json is nullptr or not sa");
        return;
    }
    if (workPolicyManager_ == nullptr) {
        WS_HILOGE("workPolicyManager_ is null");
        return;
    }
    shared_ptr<WorkStatus> workStatus = workPolicyManager_->FindWorkStatus(workinfo->GetUid(), workinfo->GetWorkId());
    if (workStatus == nullptr || !workStatus->workInfo_->IsPreinstalled()) {
        WS_HILOGE("workStatus is nullptr or not preinstalled");
        return;
    }
    RemoveDeepIdleTimeToMap(workinfo->GetSaId());
    StopWorkInner(workStatus, workinfo->GetUid(), true, false);
    std::string workId = WorkStatus::MakeWorkId(workinfo->GetWorkId(), workinfo->GetUid());
    WS_HILOGI("stop could config sa task, workId: %{public}s", workId.c_str());
    if (workStatus->workInfo_->IsPersisted()) {
        RemovePersistedMap(workId);
    }
}

void WorkSchedulerService::DeleteAppWork(std::shared_ptr<WorkInfo> workinfo)
{
    if (workinfo == nullptr || workinfo->IsSA()) {
        WS_HILOGE("workinfo json is nullptr or sa");
        return;
    }
    int32_t uid;
    std::string bundleName = workinfo->GetBundleName();
    if (!GetUidByBundleName(bundleName, uid)) {
        return;
    }
    workinfo->RefreshUid(uid);
    if (workPolicyManager_ == nullptr) {
        WS_HILOGE("workPolicyManager_ is null");
        return;
    }
    shared_ptr<WorkStatus> workStatus = workPolicyManager_->FindWorkStatus(workinfo->GetUid(), workinfo->GetWorkId());
    if (workStatus == nullptr || !workStatus->workInfo_->IsPreinstalled()) {
        return;
    }
    std::string workId = WorkStatus::MakeWorkId(workinfo->GetWorkId(), workinfo->GetUid());
    if (workStatus->GetStatus() == WorkStatus::Status::WAIT_CONDITION) {
        // 任务处于非运行，非就绪太，可直接停止删除
        RemovePreinstalledBundles(bundleName);
        StopWorkInner(workStatus, workinfo->GetUid(), true, false);
        WS_HILOGI("stop could config app task, workId: %{public}s", workId.c_str());
        if (workStatus->workInfo_->IsPersisted()) {
            RemovePersistedMap(workId);
        }
    } else if (workStatus->GetStatus() == WorkStatus::Status::CONDITION_READY ||
        workStatus->GetStatus() == WorkStatus::Status::RUNNING) {
        // 处于运行态、或准备运行态，则等待结束后，在停止并删除任务
        InsertPreinstalledWorkId(workId);
    }
}

void WorkSchedulerService::StopCloudConfigWork(const std::string &workId, std::shared_ptr<WorkInfo> workInfo)
{
    if (workId == "" || workInfo == nullptr) {
        WS_HILOGE("workId or workInfo is null");
        return;
    }
    if (!CheckPreinstalledWorkId(workId)) {
        return;
    }
    if (workPolicyManager_ == nullptr) {
        WS_HILOGE("workPolicyManager_ is null");
        RemovePreinstalledWorkId(workId);
        return;
    }
    std::shared_ptr<WorkStatus> workStatus = workPolicyManager_->FindWorkStatus(*workInfo, workInfo->GetUid());
    if (workStatus == nullptr) {
        WS_HILOGE("workStatus is nullptr");
        RemovePreinstalledWorkId(workId);
        return;
    }
    StopWorkInner(workStatus, workInfo->GetUid(), true, false);
    WS_HILOGI("stop could config task, workId: %{public}s", workId.c_str());
    RemovePreinstalledWorkId(workId);
    RemovePreinstalledBundles(workInfo->GetBundleName());
    if (workInfo->IsPersisted()) {
        RemovePersistedMap(workId);
    }
}

void WorkSchedulerService::UpdateCloudConfigPrinstalledWorkKey(const nlohmann::json &preinstalledWorksRoot)
{
    if (!ready_.load()) {
        return;
    }
    list<shared_ptr<WorkInfo>> workInfos {};
    std::set<std::string> newBundles;
    std::map<int32_t, std::pair<int32_t, int32_t>> newDeepIdleMap;
    for (const auto &[key, workJson] : preinstalledWorksRoot.items()) {
        shared_ptr<WorkInfo> workinfo = make_shared<WorkInfo>();
        if (!workinfo->ParseFromJson(workJson)) {
            continue;
        }
        if (CheckCloudConfigPreinstallDelete(workJson)) {
            DeleteSaWork(workinfo);
            DeleteAppWork(workinfo);
            continue;
        }
        if (workinfo->IsSA() && workinfo->GetDeepIdleTime() != 0) {
            WS_HILOGI("cloud config deepidle time saId: %{public}d, deepidle time: %{public}d, uid: %{public}d",
                workinfo->GetSaId(), workinfo->GetDeepIdleTime(), workinfo->GetUid());
                newDeepIdleMap[workinfo->GetSaId()] = {workinfo->GetDeepIdleTime(), workinfo->GetUid()};
        }
        if (!workinfo->IsSA()) {
            int32_t uid;
            std::string bundleName = workinfo->GetBundleName();
            if (!GetUidByBundleName(bundleName, uid)) {
                continue;
            }
            workinfo->RefreshUid(uid);
            WS_HILOGI("cloud config preinstall bundle name: %{public}s", bundleName.c_str());
            newBundles.insert(bundleName);
        }
        workinfo->SetPreinstalled(true);
        workInfos.emplace_back(workinfo);
    }
    {
        std::unique_lock<ffrt::shared_mutex> lock(configMutex_);
        for (auto &bundlename : newBundles) {
            preinstalledBundles_.insert(bundlename);
        }
        for (auto &[saId, deepIdle] : newDeepIdleMap) {
            if (deepIdleTimeMap_.count(saId) > 0) {
                deepIdleTimeMap_.at(saId) = std::pair<int32_t, int32_t>{deepIdle.first, deepIdle.second};
            } else {
                deepIdleTimeMap_.emplace(saId, std::pair<int32_t, int32_t>{deepIdle.first, deepIdle.second});
            }
        }
    }
    ReStartCloudConfigPreinstalledWork(workInfos);
}

void WorkSchedulerService::ReStartCloudConfigPreinstalledWork(std::list<std::shared_ptr<WorkInfo>> &workInfos)
{
    for (auto work : workInfos) {
        UpdateWorkForCloudConfig(work);
        time_t baseTime;
        (void)time(&baseTime);
        work->RequestBaseTime(baseTime);
        AddWorkInner(*work);
        if (work->IsPersisted()) {
            std::string workId = WorkStatus::MakeWorkId(work->GetWorkId(), work->GetUid());
            std::lock_guard<ffrt::recursive_mutex> lock(mutex_);
            WS_HILOGI("cloud config preinstall workId: %{public}s", workId.c_str());
            persistedMap_.emplace(workId, work);
        }
    }
}

void WorkSchedulerService::UpdateWorkForCloudConfig(std::shared_ptr<WorkInfo> workInfo)
{
    if (!ready_.load()) {
        return;
    }
    if (!CheckCallingToken()) {
        WS_HILOGE("UpdateWorkForCloudConfig not allowed.");
        return;
    }
    int32_t uid = workInfo->GetUid();
    std::shared_ptr<WorkStatus> workStatus = workPolicyManager_->FindWorkStatus(uid, workInfo->GetWorkId());
    if (workStatus == nullptr) {
        WS_HILOGE("workStatus is nullptr");
        return;
    }
    std::string workId = WorkStatus::MakeWorkId(workInfo->GetWorkId(), uid);
    WS_HILOGI("UpdateWorkForCloudConfig workId: %{public}s", workId.c_str());
    StopWorkInner(workStatus, uid, true, false);
    if (workStatus->persisted_) {
        RemovePersistedMap(workId);
        RefreshPersistedWorks();
    }
}

void WorkSchedulerService::DumpTwoParamsSet(std::vector<std::string> &argsInStr, std::string &result)
{
    if (argsInStr[DUMP_OPTION] == "-d") {
        EventPublisher eventPublisher;
        eventPublisher.Dump(result, argsInStr[DUMP_PARAM_INDEX], argsInStr[DUMP_VALUE_INDEX]);
    } else if (argsInStr[DUMP_OPTION] == "-t") {
        DumpProcessWorks(argsInStr[DUMP_PARAM_INDEX], argsInStr[DUMP_VALUE_INDEX], result);
    } else if (argsInStr[DUMP_OPTION] == "-x") {
        DumpRunningWorks(argsInStr[DUMP_PARAM_INDEX], argsInStr[DUMP_VALUE_INDEX], result);
    } else if (argsInStr[DUMP_OPTION] == "-s") {
        DumpLoadSaWorks(argsInStr[DUMP_PARAM_INDEX], argsInStr[DUMP_VALUE_INDEX], result);
    } else if (argsInStr[DUMP_OPTION] == "-g") {
        DumpGetWorks(argsInStr[DUMP_PARAM_INDEX], argsInStr[DUMP_VALUE_INDEX], result);
    } else if (argsInStr[DUMP_OPTION] == "-f") {
        DumpTriggerWork(argsInStr[DUMP_PARAM_INDEX], argsInStr[DUMP_VALUE_INDEX], result);
    } else if (argsInStr[DUMP_OPTION] == "-group") {
        DumpAppGroup(argsInStr[DUMP_PARAM_INDEX], argsInStr[DUMP_VALUE_INDEX], result);
    } else if (argsInStr[DUMP_OPTION] == "-b") {
        DumpBackgroundLoader(argsInStr[DUMP_PARAM_INDEX], argsInStr[DUMP_VALUE_INDEX], result);
    } else {
        result.append("Error params.");
    }
}

void WorkSchedulerService::DumpBackgroundLoader(const std::string& bundleName,
    const std::string& abilityName, std::string& result)
{
    if (bundleName.empty() || abilityName.empty()) {
        result.append("param error");
        return;
    }
    nlohmann::json payload;
    payload["bundleName"] = bundleName;
    payload["abilityName"] = abilityName;
    payload["appIndex"] = "0";
    BackgroundLoaderMgr::GetInstance().HandleBackgroundLoaderTask(payload);
    result.append("background loader task submitted asynchronously; "
                  "actual result is logged via hilog/hisysevent.");
}

void WorkSchedulerService::DumpAppGroup(const std::string& uidStr, const std::string& groupStr, std::string& result)
{
    if (uidStr.empty() || groupStr.empty()) {
        result.append("param error");
        return;
    }
    int32_t uid = std::atoi(uidStr.c_str());
    int32_t group = std::atoi(groupStr.c_str());
    if (group == INVALID_VALUE) {
        WS_HILOGE("uid: %{public}d add dump app group: %{public}d, group is invalid", uid, group);
        WorkStatus::ClearDumpAppGroup(uid);
        return;
    }
    if (group <= 0) {
        result.append("group param error");
        return;
    }
    WorkStatus::AddDumpAppGroup(uid, group);
    WS_HILOGD("uid: %{public}d add dump app group", uid);
    result.append("set group success.");
}

int64_t WorkSchedulerService::GetExecFrequency(int32_t uid, int32_t callingUid)
{
    int64_t interval = INVALID_VALUE;
    std::lock_guard<ffrt::mutex> lock(frequencyMutex_);
    if (callingUid > 0) {
        auto it = frequencyMap_.find(callingUid);
        if (it != frequencyMap_.end()) {
            auto &callingUidSetFrequencyMap = it->second;
            auto item = callingUidSetFrequencyMap.find(uid);
            if (item != callingUidSetFrequencyMap.end()) {
                WS_HILOGI("callingUid: %{public}d, uid: %{public}d is set exec frequency", callingUid, uid);
                interval = item->second.GetInterval();
            }
        }
        return interval;
    }

    for (const auto &it : frequencyMap_) {
        auto &callingUidSetFrequencyMap = it.second;
        if (callingUidSetFrequencyMap.empty()) {
            WS_HILOGE("callingUidSetFrequencyMap info is empty");
            continue;
        }
        auto item = callingUidSetFrequencyMap.find(uid);
        if (item != callingUidSetFrequencyMap.end()) {
            WS_HILOGI("uid: %{public}d is set exec frequency", uid);
            if (interval == INVALID_VALUE) {
                interval = item->second.GetInterval();
            } else {
                interval = item->second.GetInterval() < interval ? item->second.GetInterval() : interval;
            }
        }
    }
    return interval;
}

int32_t WorkSchedulerService::SetExecFrequency(const FrequencyInfo& frequencyInfo)
{
    HitraceScoped traceScoped(HITRACE_TAG_OHOS, "WorkSchedulerService::SetExecFrequency");
    if (!ready_.load()) {
        WS_HILOGE("service is not ready.");
        return E_SERVICE_NOT_READY;
    }
    if (!WorkSchedUtils::IsSystemApp()) {
        WS_HILOGE("calling app is not systemApp.");
        return E_NOT_SYSTEM_APP;
    }
    // 校验权限
    if (!CheckPermission(std::string(SET_WORK_SCHEDULER_PROPERTY))) {
        WS_HILOGE("SetExecFrequency not allowed.");
        return E_PERMISSION_DENIED;
    }
    if (!workPolicyManager_->FindWork(frequencyInfo.GetUid())) {
        WS_HILOGE("uid: %{public}d is invalid, not apply work.", frequencyInfo.GetUid());
        return E_UID_ERROR;
    }
    if (workPolicyManager_->FindWorkStatus(frequencyInfo.GetUid(), frequencyInfo.GetWorkId()) == nullptr) {
        WS_HILOGE("workId: %{public}d is invalid. the workId task does not exist", frequencyInfo.GetWorkId());
        return E_WORKID_ERROR;
    }
    if (frequencyInfo.GetInterval() < SET_INTERVAL_LOWER ||
        frequencyInfo.GetInterval() >= static_cast<int64_t>(INT_MAX)) {
        WS_HILOGE("interval is invalid. interval: %{public}lld", static_cast<long long>(frequencyInfo.GetInterval()));
        return E_INTERVAL_ERROR;
    }

    int32_t callingUid = IPCSkeleton::GetCallingAppUid();
    SetExecFrequencyInner(callingUid, frequencyInfo);
    // 刷新持久化数据
    RefreshPersistedInfos();
    return ERR_OK;
}

int32_t WorkSchedulerService::ResetExecFrequency(const int32_t uid)
{
    HitraceScoped traceScoped(HITRACE_TAG_OHOS, "WorkSchedulerService::ResetExecFrequency");
    if (!ready_.load()) {
        WS_HILOGE("service is not ready.");
        return E_SERVICE_NOT_READY;
    }
    if (!WorkSchedUtils::IsSystemApp()) {
        WS_HILOGE("calling app is not systemApp.");
        return E_NOT_SYSTEM_APP;
    }
    // 校验权限
    if (!CheckPermission(std::string(SET_WORK_SCHEDULER_PROPERTY))) {
        WS_HILOGE("ResetExecFrequency not allowed.");
        return E_PERMISSION_DENIED;
    }
    int32_t callingUid = IPCSkeleton::GetCallingAppUid();
    if (GetExecFrequency(uid, callingUid) == -1) {
        WS_HILOGE("uid: %{public}d is invalid, not set exec frequency.", uid);
        return E_UID_ERROR;
    }
    bool isRefresh = ResetExecFrequencyByCallingUid(callingUid, uid);
    if (isRefresh) {
        RefreshPersistedInfos();
    }
    return ERR_OK;
}

void WorkSchedulerService::SetExecFrequencyInner(int32_t callingUid, const FrequencyInfo& frequencyInfo)
{
    WS_HILOGI("callingUid: %{public}d setExecFrequency, uid: %{public}d, interval: %{public}lld, workId: %{public}d",
        callingUid, frequencyInfo.GetUid(), static_cast<long long>(frequencyInfo.GetInterval()),
        frequencyInfo.GetWorkId());
    std::lock_guard<ffrt::mutex> lock(frequencyMutex_);
    auto it = frequencyMap_.find(callingUid);
    if (it != frequencyMap_.end()) {
        auto &callingUidSetFrequencyMap = it->second;
        auto item = callingUidSetFrequencyMap.find(frequencyInfo.GetUid());
        if (item != callingUidSetFrequencyMap.end()) {
            WS_HILOGD("callingUid: %{public}d update exec frequency", callingUid);
            item->second = frequencyInfo;
        } else {
            WS_HILOGD("callingUid: %{public}d set exec frequency", callingUid);
            callingUidSetFrequencyMap.emplace(frequencyInfo.GetUid(), frequencyInfo);
        }
    } else {
        WS_HILOGD("callingUid: %{public}d set exec frequency", callingUid);
        frequencyMap_[callingUid][frequencyInfo.GetUid()] = frequencyInfo;
    }
}

void WorkSchedulerService::ClearExecFrequency()
{
    WS_HILOGI("clear frequency map.");
    std::lock_guard<ffrt::mutex> lock(frequencyMutex_);
    frequencyMap_.clear();
}

bool WorkSchedulerService::ResetExecFrequencyByCallingUid(int32_t callingUid, int32_t uid)
{
    bool isReset = false;
    std::lock_guard<ffrt::mutex> lock(frequencyMutex_);
    auto it = frequencyMap_.find(callingUid);
    if (it == frequencyMap_.end()) {
        WS_HILOGE("callingUid: %{public}d did not set frequency", callingUid);
        return isReset;
    }
    auto &callingUidSetFrequencyMap = it->second;
    auto frequencyInfoItem = callingUidSetFrequencyMap.find(uid);
    if (frequencyInfoItem != callingUidSetFrequencyMap.end()) {
        WS_HILOGI("reset uid: %{public}d from frequency map by callingUid: %{public}d",
            uid, callingUid);
        callingUidSetFrequencyMap.erase(frequencyInfoItem);
        isReset = true;
    }
    if (callingUidSetFrequencyMap.empty()) {
        frequencyMap_.erase(callingUid);
    }
    return isReset;
}

bool WorkSchedulerService::ResetExecFrequencyByUid(int32_t uid)
{
    bool isRefresh = false;
    std::lock_guard<ffrt::mutex> lock(frequencyMutex_);
    auto it = frequencyMap_.find(uid);
    if (it != frequencyMap_.end()) {
        WS_HILOGI("reset uid: %{public}d set all frequency info", uid);
        isRefresh = true;
        frequencyMap_.erase(uid);
        return isRefresh;
    }

    for (auto it = frequencyMap_.begin(); it != frequencyMap_.end();) {
        auto &callingUidSetFrequencyMap = it->second;
        if (callingUidSetFrequencyMap.empty()) {
            WS_HILOGE("callingUidSetFrequencyMap info is empty");
            ++it;
            continue;
        }
        auto item = callingUidSetFrequencyMap.find(uid);
        if (item != callingUidSetFrequencyMap.end()) {
            WS_HILOGI("reset uid: %{public}d frequency info", uid);
            isRefresh = true;
            callingUidSetFrequencyMap.erase(uid);
            if (callingUidSetFrequencyMap.empty()) {
                it = frequencyMap_.erase(it);
                continue;
            }
        }
        ++it;
    }
    return isRefresh;
}

void WorkSchedulerService::ResetExecFrequencyWhenAppRemove(int32_t uid)
{
    bool isRefresh = ResetExecFrequencyByUid(uid);
    if (isRefresh) {
        RefreshPersistedInfos();
    }
}

void WorkSchedulerService::InitPersistedInfos()
{
    nlohmann::json root;
    if (!GetJsonFromFile(PERSISTED_INFO_FILE_PATH, root) || root.is_null() || root.empty()) {
        WS_HILOGE("ReadPersistedInfo failed, root is empty or not an object");
        return;
    }
    if (!root.contains(FREQUENCY_INFOS_KEY)) {
        WS_HILOGE("no frequency_infos key");
        return;
    }
    nlohmann::json &frequencyInfosRoot = root[FREQUENCY_INFOS_KEY];
    if (frequencyInfosRoot.empty() || !frequencyInfosRoot.is_object()) {
        WS_HILOGE("frequency_infos content is empty");
        return;
    }
    for (const auto &[callingUidString, callingUidSetFrequencyRoot] : frequencyInfosRoot.items()) {
        if (callingUidSetFrequencyRoot.empty() || !callingUidSetFrequencyRoot.is_object()) {
            WS_HILOGE("callingUidSetFrequencyRoot content is empty, callingUid: %{public}s", callingUidString.c_str());
            continue;
        }
        int32_t appIndex;
        string bundleName;
        int32_t callingUid = std::atoi(callingUidString.c_str());
        if (!GetAppIndexAndBundleNameByUid(callingUid, appIndex, bundleName)) {
            WS_HILOGE("the app uid: %{public}d dose not exist", callingUid);
            continue;
        }
        for (const auto &[key, frequencyJson] : callingUidSetFrequencyRoot.items()) {
            FrequencyInfo frequencyInfo = FrequencyInfo();
            if (!frequencyInfo.ParseFromJson(frequencyJson)) {
                WS_HILOGE("ReadFrequencyInfo failed, parseFromJson error");
                continue;
            }
            if (!workPolicyManager_->FindWork(frequencyInfo.GetUid())) {
                WS_HILOGE("uid: %{public}d is invalid, not apply work.", frequencyInfo.GetUid());
                continue;
            }
            if (workPolicyManager_->FindWorkStatus(frequencyInfo.GetUid(), frequencyInfo.GetWorkId()) == nullptr) {
                WS_HILOGE("workId: %{public}d is invalid. the workId task does not exist", frequencyInfo.GetWorkId());
                continue;
            }
            SetExecFrequencyInner(callingUid, frequencyInfo);
        }
    }
    RefreshPersistedInfos();
}

std::string WorkSchedulerService::ParseFrequencyMapToJsonStr()
{
    nlohmann::json root = nlohmann::json::object();
    nlohmann::json frequencyRoot = nlohmann::json::object();
    std::lock_guard<ffrt::mutex> lock(frequencyMutex_);
    for (const auto &it : frequencyMap_) {
        auto &callingUidSetFrequencyMap = it.second;
        if (callingUidSetFrequencyMap.empty()) {
            WS_HILOGE("callingUidSetFrequencyMap info is empty");
            continue;
        }
        nlohmann::json callingUidSetFrequencyRoot = nlohmann::json::object();
        for (const auto &item : callingUidSetFrequencyMap) {
            std::string data = item.second.ParseToJsonStr();
            nlohmann::json frequencyJson = nlohmann::json::parse(data, nullptr, false);
            if (!frequencyJson.is_discarded()) {
                std::string frequencyKey = std::to_string(item.first);
                callingUidSetFrequencyRoot[frequencyKey] = frequencyJson;
            }
        }
        std::string callingUidKey = std::to_string(it.first);
        frequencyRoot[callingUidKey] = callingUidSetFrequencyRoot;
    }
    root[FREQUENCY_INFOS_KEY] = frequencyRoot;
    return root.dump(JSON_INDENT_WIDTH, ' ', false, nlohmann::json::error_handler_t::replace);
}

void WorkSchedulerService::RefreshPersistedInfos()
{
    std::string result = ParseFrequencyMapToJsonStr();
    WS_HILOGD("ParseFrequencyMapToJsonStr result: %{private}s", result.c_str());
    if (!CreateNodePersistedInfoFile()) {
        WS_HILOGE("Create node resources failed");
        return;
    }
    ofstream fout;
    std::string realPath;
    if (!WorkSchedUtils::ConvertFullPath(PERSISTED_INFO_FILE_PATH, realPath)) {
        WS_HILOGE("Get persisted info real path failed");
        WorkSchedUtil::HiSysEventException(EventErrorCode::SERVICE_INIT, "get persisted info real path failed");
        return;
    }
    WS_HILOGD("Refresh persisted infos path %{private}s", realPath.c_str());
    fout.open(realPath, ios::out);
    fout << result.c_str() << endl;
    fout.close();
    ReportUserDataSizeEvent();
    WS_HILOGD("Refresh persisted infos success");
}

bool WorkSchedulerService::CreateNodePersistedInfoFile()
{
    // 1. 创建目录失败且文件不存在
    if (mkdir(PERSISTED_PATH, S_IRWXU | S_IRWXG | S_IROTH | S_IXOTH) != 0 && errno != EEXIST) {
        WS_HILOGE("Create directory failed: %{private}s, errno: %{public}s", PERSISTED_PATH, strerror(errno));
        WorkSchedUtil::HiSysEventException(EventErrorCode::SERVICE_INIT, "fail to create directory");
        return false;
    }

    std::string realPath;
    if (!WorkSchedUtils::ConvertFullPath(PERSISTED_PATH, realPath)) {
        WS_HILOGE("Get real dir path failed");
        WorkSchedUtil::HiSysEventException(EventErrorCode::SERVICE_INIT, "get real dir path failed");
        return false;
    }

    std::string filePath = realPath + PERSISTED_INFO_FILE_NAME;
    // 2. 目录存在创建文件
    FILE *file = fopen(filePath.c_str(), "w+");
    if (file == nullptr) {
        if (errno == EEXIST) {
            WS_HILOGD("File already exists: %{private}s", filePath.c_str());
            return true;
        }
        WS_HILOGE("Fail to open file: %{private}s, errno: %{public}s", filePath.c_str(), strerror(errno));
        WorkSchedUtil::HiSysEventException(EventErrorCode::SERVICE_INIT, "fail to open file");
        return false;
    }

    // 3. 确保文件关闭成功
    if (fclose(file) != 0) {
        WS_HILOGE("Fail to close file: %{private}s, errno: %{public}s", filePath.c_str(), strerror(errno));
        WorkSchedUtil::HiSysEventException(EventErrorCode::SERVICE_INIT, "fail to close file");
        return false;
    }
    WS_HILOGD("Resources created successfully.");
    return true;
}

// backgroundloader interfaces
int32_t WorkSchedulerService::RegisterTask(const BackgroundLoaderTaskInfo& taskInfo)
{
    if (!CheckPermission(std::string(BACKGROUND_LOADER_PERMISSION))) {
        return E_PERMISSION_DENIED;
    }
    return BackgroundLoaderMgr::GetInstance().RegisterTaskWithCheck(taskInfo);
}

int32_t WorkSchedulerService::UnregisterTask(const BackgroundLoaderTaskInfo& taskInfo)
{
    if (!CheckPermission(std::string(BACKGROUND_LOADER_PERMISSION))) {
        return E_PERMISSION_DENIED;
    }
    return BackgroundLoaderMgr::GetInstance().UnregisterTaskWithCheck(taskInfo);
}

int32_t WorkSchedulerService::FinishTask(const BackgroundLoaderTaskInfo& taskInfo)
{
    if (!CheckPermission(std::string(BACKGROUND_LOADER_PERMISSION))) {
        return E_PERMISSION_DENIED;
    }
    return BackgroundLoaderMgr::GetInstance().FinishTaskWithCheck(taskInfo);
}

int32_t WorkSchedulerService::GetTaskInfo(int32_t taskId, BackgroundLoaderTaskInfo& taskInfo)
{
    if (!CheckPermission(std::string(BACKGROUND_LOADER_PERMISSION))) {
        return E_PERMISSION_DENIED;
    }
    return BackgroundLoaderMgr::GetInstance().GetTaskInfoWithCheck(taskId, taskInfo);
}
} // namespace WorkScheduler
} // namespace OHOS
