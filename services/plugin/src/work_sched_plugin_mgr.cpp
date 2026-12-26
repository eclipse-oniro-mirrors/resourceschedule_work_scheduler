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

#include "background_loader/background_loader_adapter.h"
#include "work_sched_plugin_mgr.h"
#include "background_task_observer_plugin_adapter.h"
#include "work_sched_hilog.h"
#include "plugin_mgr.h"
#include "res_type.h"
#include "res_data.h"

namespace OHOS {
namespace WorkScheduler {
using namespace OHOS::ResourceSchedule;
namespace {
    static constexpr std::string_view LIB_NAME = "libworkschedservice.z.so";
}
IMPLEMENT_SINGLE_INSTANCE(WorkSchedPluginMgr);

void WorkSchedPluginMgr::Init()
{
    std::lock_guard<ffrt::mutex> lock(lifecycleMutex_);
    if (pluginEnable_.load()) {
        WS_HILOGI("init WorkSchedPluginMgr repeatedly");
        return;
    }
    BackgroundTaskObserverPluginAdapter::GetInstance().Init();
    PluginMgr::GetInstance().SubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_EFFICIENCY_RESOURCES_STATE_CHANGED);
    PluginMgr::GetInstance().SubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_START_BACKGROUND_LOADER_TASK);
    PluginMgr::GetInstance().SubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_RSS_CLOUD_CONFIG_UPDATE);
    PluginMgr::GetInstance().SubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_APP_INSTALL_UNINSTALL);
    PluginMgr::GetInstance().SubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_APP_STATE_CHANGE);
    PluginMgr::GetInstance().SubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_AUDIO_RENDER_STATE_CHANGE);
    PluginMgr::GetInstance().SubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_AUDIO_CAPTURE_STATUS_CHANGED);
    PluginMgr::GetInstance().SubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_LOCATION_STATUS_CHANGE);
    PluginMgr::GetInstance().SubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_CAMERA_TORCH_STATE_CHANGE);
    PluginMgr::GetInstance().SubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_TRANSIENT_TASK);
    PluginMgr::GetInstance().SubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_CONTINUOUS_TASK);
    PluginMgr::GetInstance().SubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_PROCESS_STATE_CHANGE);
    pluginEnable_.store(true);
    WS_HILOGI("WorkSchedPluginMgr init succeed");
}

void WorkSchedPluginMgr::Disable()
{
    std::lock_guard<ffrt::mutex> lock(lifecycleMutex_);
    BackgroundTaskObserverPluginAdapter::GetInstance().UnInit();
    PluginMgr::GetInstance().UnSubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_EFFICIENCY_RESOURCES_STATE_CHANGED);
    PluginMgr::GetInstance().UnSubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_START_BACKGROUND_LOADER_TASK);
    PluginMgr::GetInstance().UnSubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_RSS_CLOUD_CONFIG_UPDATE);
    PluginMgr::GetInstance().UnSubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_APP_INSTALL_UNINSTALL);
    PluginMgr::GetInstance().UnSubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_APP_STATE_CHANGE);
    PluginMgr::GetInstance().UnSubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_AUDIO_RENDER_STATE_CHANGE);
    PluginMgr::GetInstance().UnSubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_AUDIO_CAPTURE_STATUS_CHANGED);
    PluginMgr::GetInstance().UnSubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_LOCATION_STATUS_CHANGE);
    PluginMgr::GetInstance().UnSubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_CAMERA_TORCH_STATE_CHANGE);
    PluginMgr::GetInstance().UnSubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_TRANSIENT_TASK);
    PluginMgr::GetInstance().UnSubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_CONTINUOUS_TASK);
    PluginMgr::GetInstance().UnSubscribeResource(std::string(LIB_NAME),
        ResType::RES_TYPE_PROCESS_STATE_CHANGE);
    pluginEnable_.store(false);
}

void WorkSchedPluginMgr::DispatchResource(const std::shared_ptr<ResourceSchedule::ResData>& resData)
{
    if (!pluginEnable_.load() || resData == nullptr) {
        WS_HILOGE("WorkSchedPluginMgr not enable or data is nullptr");
        return;
    }
    BackgroundLoaderAdapter::GetInstance().DispatchResource(resData);
    switch (resData->resType) {
        case ResType::RES_TYPE_EFFICIENCY_RESOURCES_STATE_CHANGED: {
            BackgroundTaskObserverPluginAdapter::GetInstance().OnEfficiencyResourcesStateChanged(
                resData->value, resData->payload);
            break;
        }
        case ResType::RES_TYPE_RSS_CLOUD_CONFIG_UPDATE: {
            BackgroundTaskObserverPluginAdapter::GetInstance().HandleCloudConfigUpdateEvent(
                resData->value, resData->payload);
            break;
        }
        default: {
            return;
        }
    }
}

extern "C" bool OnPluginInit(std::string& libName)
{
    if (libName != std::string(LIB_NAME)) {
        WS_HILOGE("lib name is not match");
        return false;
    }
    WorkSchedPluginMgr::GetInstance().Init();
    WS_HILOGI("WorkSchedPluginMgr OnPluginInit success");
    return true;
}

extern "C" void OnPluginDisable()
{
    WorkSchedPluginMgr::GetInstance().Disable();
    WS_HILOGI("WorkSchedPluginMgr OnPluginDisable success");
}

extern "C" void OnDispatchResource(const std::shared_ptr<ResourceSchedule::ResData>& resData)
{
    WorkSchedPluginMgr::GetInstance().DispatchResource(resData);
}
}  // namespace WorkScheduler
}  // namespace OHOS