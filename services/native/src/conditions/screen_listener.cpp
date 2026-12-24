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
#include "conditions/screen_listener.h"

#include <string>
#include <cinttypes>

#include "common_event_manager.h"
#include "common_event_support.h"
#include "matching_skills.h"
#include "want.h"
#include "work_sched_hilog.h"
#include "work_sched_utils.h"
#include "work_status.h"
#include "work_event_handler.h"
#include "work_scheduler_service.h"
#include "work_sched_constants.h"
#include "conditions/timer_info.h"
#include "work_sched_hisysevent_report.h"
#include "work_sched_data_manager.h"

namespace OHOS {
namespace WorkScheduler {

static bool IsScreenOnOrUnlocked(const std::string &action)
{
#ifdef CAR_PLATFORM
    if (action == EventFwk::CommonEventSupport::COMMON_EVENT_SCREEN_ON) {
        return true;
    }
#else
    if (action == EventFwk::CommonEventSupport::COMMON_EVENT_SCREEN_UNLOCKED) {
        return true;
    }
#endif
    return false;
}

ScreenEventSubscriber::ScreenEventSubscriber(const EventFwk::CommonEventSubscribeInfo &subscribeInfo,
    const std::shared_ptr<ScreenListener> &listener)
    : EventFwk::CommonEventSubscriber(subscribeInfo), listener_(listener) {}

void ScreenEventSubscriber::OnReceiveEvent(const EventFwk::CommonEventData &data)
{
    const std::string action = data.GetWant().GetAction();
    WS_HILOGD("OnReceiveEvent get action: %{public}s", action.c_str());
    std::shared_ptr<ScreenListener> listener = listener_.lock();
    if (listener == nullptr) {
        WS_HILOGE("listener is nullptr");
        return;
    }
    auto eventHandler = listener->service_->GetHandler();
    if (!eventHandler) {
        WS_HILOGE("event handler is null");
        return;
    }
    if (IsScreenOnOrUnlocked(action)) {
        if (DelayedSingleton<DataManager>::GetInstance()->GetDeepIdle()) {
            DelayedSingleton<DataManager>::GetInstance()->SetDeepIdle(false);
            WorkSchedUtil::HiSysEventStateChanged({"DEEP_IDLE", 0});
        }
        listener->StopTimer();
        listener->OnConditionChanged(WorkCondition::Type::DEEP_IDLE,
            std::make_shared<DetectorValue>(0, 0, false, std::string()));
        auto task = [weakListener = listener_]() {
            auto strongListener = weakListener.lock();
            if (!strongListener) {
                WS_HILOGE("listener is nullptr in task");
                return;
            }
            int32_t ret = strongListener->service_->StopDeepIdleWorks();
            if (ret != ERR_OK) {
                WS_HILOGE("stop work after unlocking failed, error code:%{public}d.", ret);
            } else {
                WS_HILOGD("stop work after unlocking successed.");
            }
        };
        eventHandler->PostTask(task);
    } else if (action == EventFwk::CommonEventSupport::COMMON_EVENT_SCREEN_OFF) {
        listener->StartTimer();
    }
}

ScreenListener::ScreenListener(std::shared_ptr<WorkQueueManager> workQueueManager,
    std::shared_ptr<WorkSchedulerService> service)
{
    workQueueManager_ = workQueueManager;
    service_ = service;
}

ScreenListener::~ScreenListener()
{
    this->Stop();
}

std::shared_ptr<EventFwk::CommonEventSubscriber> CreateScreenEventSubscriber(
    std::shared_ptr<ScreenListener> &listener)
{
    EventFwk::MatchingSkills skill = EventFwk::MatchingSkills();
    skill.AddEvent(EventFwk::CommonEventSupport::COMMON_EVENT_SCREEN_UNLOCKED);
#ifdef CAR_PLATFORM
    skill.AddEvent(EventFwk::CommonEventSupport::COMMON_EVENT_SCREEN_ON);
#endif
    skill.AddEvent(EventFwk::CommonEventSupport::COMMON_EVENT_SCREEN_OFF);
    EventFwk::CommonEventSubscribeInfo info(skill);
    return std::make_shared<ScreenEventSubscriber>(info, listener);
}

bool ScreenListener::Start()
{
    WS_HILOGD("screen listener start.");
    if (service_ == nullptr) {
        WS_HILOGE("service_ is null.");
        return false;
    }
    std::map<int32_t, std::pair<int32_t, int32_t>> deepIdleTimeMap_;
    if (service_->HasDeepIdleTime()) {
        deepIdleTimeMap_ = service_->GetDeepIdleTimeMap();
    }
    std::lock_guard<ffrt::mutex> lock(screenMutex_);
    saIdTimeInfoMap_.clear();
    for (const auto &entry : deepIdleTimeMap_) {
        saIdTimeInfoMap_[entry.first] = SaTimerInfo(entry.second.first, entry.second.second);
    }
    saIdTimeInfoMap_[DEFAULT_SA_ID] = SaTimerInfo(g_deepIdleScreenOffTimeMin.load(), 0);
    if (commonEventSubscriber != nullptr) {
        return true;
    }
    this->commonEventSubscriber = CreateScreenEventSubscriber(shared_from_this());
    return EventFwk::CommonEventManager::SubscribeCommonEvent(this->commonEventSubscriber);
}

bool ScreenListener::Stop()
{
    WS_HILOGD("screen listener stop.");
    StopTimer();
    if (this->commonEventSubscriber != nullptr) {
        bool result = EventFwk::CommonEventManager::UnSubscribeCommonEvent(this->commonEventSubscriber);
        if (result) {
            this->commonEventSubscriber = nullptr;
        }
        return result;
    }
    std::lock_guard<ffrt::mutex> lock(screenMutex_);
    saIdTimeInfoMap_.clear();
    return true;
}

void ScreenListener::OnConditionChanged(WorkCondition::Type conditionType,
    std::shared_ptr<DetectorValue> conditionVal)
{
    if (workQueueManager_ != nullptr) {
        workQueueManager_->OnConditionChanged(conditionType, conditionVal);
    } else {
        WS_HILOGE("workQueueManager_ is nullptr.");
    }
}

void ScreenListener::StartTimer()
{
    std::lock_guard<ffrt::mutex> lock(screenMutex_);
    for (auto &entry : saIdTimeInfoMap_) {
        if (entry.second.timerId_ != 0) {
            WS_HILOGD("SA %{public}d timer already exists", entry.first);
            continue;
        }
        if (service_ == nullptr) {
            WS_HILOGE("service_ is null.");
            return;
        }
        if (entry.first != DEFAULT_SA_ID && !service_->NeedCreateTimer(entry.first,
            entry.second.uid_, entry.second.time_)) {
            WS_HILOGD("SA %{public}d don't need create timer, time is %{public}d", entry.first, entry.second.time_);
            continue;
        }
        WS_HILOGD("SA %{public}d start timer with time %{public}d", entry.first, entry.second.time_);
        auto timerInfo = std::make_shared<TimerInfo>();
        uint32_t type = static_cast<uint32_t>(timerInfo->TIMER_TYPE_EXACT) |
            static_cast<uint32_t>(timerInfo->TIMER_TYPE_REALTIME);
        timerInfo->SetType(static_cast<int>(type));
        timerInfo->SetRepeat(false);
        timerInfo->SetInterval(entry.second.time_);
        timerInfo->SetCallbackInfo([saId = entry.first, weak = weak_from_this()]() {
            WS_HILOGI("SA %{public}d into deep idle mode", saId);
            if (saId == DEFAULT_SA_ID) {
                DelayedSingleton<DataManager>::GetInstance()->SetDeepIdle(true);
            }
            auto self = weak.lock();
            if (self && self->service_) {
                self->service_->HandleDeepIdleMsg(saId);
            }
        });
        uint64_t timerId = TimeServiceClient::GetInstance()->CreateTimer(timerInfo);
        if (timerId == 0) {
            WS_HILOGE("create timer failed, saId:%{public}d", entry.first);
            continue;
        }
        bool res = TimeServiceClient::GetInstance()->StartTimer(timerId,
            TimeServiceClient::GetInstance()->GetBootTimeMs() + entry.second.time_);
        if (!res) {
            WS_HILOGE("start timer failed, saId:%{public}d, timerId:%{public}" PRIu64, entry.first, timerId);
            MiscServices::TimeServiceClient::GetInstance()->DestroyTimer(timerId);
            continue;
        }
        entry.second.timerId_ = timerId;
        WS_HILOGI("timer start, res is %{public}d, timerId %{public}" PRIu64, res, timerId);
    }
}

void ScreenListener::StopTimer()
{
    std::lock_guard<ffrt::mutex> lock(screenMutex_);
    for (auto &entry : saIdTimeInfoMap_) {
        uint64_t timerId = entry.second.timerId_;
        if (timerId == 0) {
            continue;
        }
        if (!MiscServices::TimeServiceClient::GetInstance()->StopTimer(timerId)) {
            WS_HILOGE("stop timer failed, saId:%{public}d, timerId:%{public}" PRIu64, entry.first, timerId);
        }
        if (!MiscServices::TimeServiceClient::GetInstance()->DestroyTimer(timerId)) {
            WS_HILOGE("destroy timer failed, saId:%{public}d, timerId:%{public}" PRIu64, entry.first, timerId);
        }
        entry.second.timerId_ = 0;
        WS_HILOGD("SA %{public}d deep idle timer stop success", entry.first);
    }
}
} // namespace WorkScheduler
} // namespace OHOS