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
#include "conditions/res_auto_idle_listener.h"

#include <utility>

#include "res_sched_client.h"
#include "work_sched_constants.h"
#include "work_sched_data_manager.h"
#include "work_sched_hilog.h"
#include "work_sched_hisysevent_report.h"

namespace OHOS {
namespace WorkScheduler {
ResAutoIdleListener::ResAutoIdleListener(std::weak_ptr<WorkQueueManager> workQueueManager,
    std::weak_ptr<WorkSchedulerService> service)
    : workQueueManager_(std::move(workQueueManager)), service_(std::move(service)) {}

ResAutoIdleListener::~ResAutoIdleListener()
{
    Stop();
}

bool ResAutoIdleListener::Start()
{
    if (innerListener_ != nullptr) {
        WS_HILOGI("ResAutoIdleListener already registered");
        return true;
    }
    sptr<InnerEventListener> listener = new (std::nothrow) InnerEventListener(weak_from_this());
    if (listener == nullptr) {
        WS_HILOGE("create inner listener failed");
        return false;
    }
    innerListener_ = listener;
    ResourceSchedule::ResSchedClient::GetInstance().RegisterEventListener(innerListener_,
        ResourceSchedule::ResType::EventType::EVENT_TYPE_DEEP_IDLE_MODE);
    WS_HILOGI("ResAutoIdleListener start");
    return true;
}

bool ResAutoIdleListener::Stop()
{
    if (innerListener_ == nullptr) {
        return true;
    }
    ResourceSchedule::ResSchedClient::GetInstance().UnRegisterEventListener(innerListener_,
        ResourceSchedule::ResType::EventType::EVENT_TYPE_DEEP_IDLE_MODE);
    innerListener_ = nullptr;
    WS_HILOGI("ResAutoIdleListener stop");
    return true;
}

void ResAutoIdleListener::OnConditionChanged(WorkCondition::Type conditionType,
    std::shared_ptr<DetectorValue> conditionVal)
{
    auto workQueueManager = workQueueManager_.lock();
    if (workQueueManager != nullptr) {
        workQueueManager->OnConditionChanged(conditionType, conditionVal);
    } else {
        WS_HILOGE("workQueueManager_ is nullptr.");
    }
}

void ResAutoIdleListener::InnerEventListener::OnReceiveEvent(uint32_t eventType, uint32_t eventValue,
    std::unordered_map<std::string, std::string> extInfo)
{
    if (eventType != ResourceSchedule::ResType::EventType::EVENT_TYPE_DEEP_IDLE_MODE) {
        return;
    }
    auto outer = outer_.lock();
    if (outer == nullptr) {
        WS_HILOGW("ResAutoIdleListener has been destroyed");
        return;
    }
    outer->HandleEventValue(eventValue);
}

void ResAutoIdleListener::HandleEventValue(uint32_t eventValue)
{
    auto service = service_.lock();
    if (service == nullptr) {
        WS_HILOGE("service is nullptr");
        return;
    }
    auto handler = service->GetHandler();
    if (handler == nullptr) {
        WS_HILOGE("handler is nullptr");
        return;
    }
    if (eventValue != ResourceSchedule::ResType::DeepIdleModeEventStatus::DEEP_IDLE_MODE_ENTER &&
        eventValue != ResourceSchedule::ResType::DeepIdleModeEventStatus::DEEP_IDLE_MODE_EXIT) {
        WS_HILOGW("invalid eventValue:%{public}u", eventValue);
        return;
    }
    auto task = [weak = weak_from_this(), service, eventValue]() {
        auto self = weak.lock();
        if (self == nullptr) {
            WS_HILOGE("ResAutoIdleListener has been destroyed");
            return;
        }
        auto dataManager = DelayedSingleton<DataManager>::GetInstance();
        if (eventValue == ResourceSchedule::ResType::DeepIdleModeEventStatus::DEEP_IDLE_MODE_ENTER) {
            if (!dataManager->GetDeepIdle()) {
                dataManager->SetDeepIdle(true);
                service->HandleDeepIdleMsg(DEFAULT_SA_ID);
            } else {
                WS_HILOGI("already in deep idle, ignore enter event");
            }
            return;
        }
        if (!dataManager->GetDeepIdle()) {
            WS_HILOGI("not in deep idle, ignore exit event");
            return;
        }
        dataManager->SetDeepIdle(false);
        WorkSchedUtil::HiSysEventStateChanged({"DEEP_IDLE", 0});
        auto workQueueManager = self->workQueueManager_.lock();
        if (workQueueManager != nullptr) {
            workQueueManager->OnConditionChanged(WorkCondition::Type::DEEP_IDLE,
                std::make_shared<DetectorValue>(0, 0, false, std::string()));
        }
        int32_t ret = service->StopDeepIdleWorks();
        if (ret != ERR_OK) {
            WS_HILOGE("stop deep idle works failed, ret:%{public}d", ret);
        }
    };
    handler->PostTask(task);
}
} // namespace WorkScheduler
} // namespace OHOS
