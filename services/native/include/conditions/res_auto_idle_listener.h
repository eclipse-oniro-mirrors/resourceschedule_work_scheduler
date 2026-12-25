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
#ifndef RES_AUTO_IDLE_LISTENER_H
#define RES_AUTO_IDLE_LISTENER_H
#ifdef CAR_PLATFORM
#include <memory>
#include <algorithm>
#include <memory>

#include <memory>
#include <string>
#include <unordered_map>

#include "icondition_listener.h"
#include "res_sched_event_listener.h"
#include "work_queue_manager.h"
#include "work_scheduler_service.h"

namespace OHOS {
namespace WorkScheduler {
class ResAutoIdleListener : public IConditionListener,
                            public std::enable_shared_from_this<ResAutoIdleListener> {
public:
    ResAutoIdleListener(std::shared_ptr<WorkQueueManager> workQueueManager,
        std::shared_ptr<WorkSchedulerService> service);
    ~ResAutoIdleListener() override;

    bool Start() override;
    bool Stop() override;
    void OnConditionChanged(WorkCondition::Type conditionType,
        std::shared_ptr<DetectorValue> conditionVal) override;

private:
    class InnerEventListener : public ResourceSchedule::ResSchedEventListener {
    public:
        explicit InnerEventListener(std::weak_ptr<ResAutoIdleListener> outer) : outer_(std::move(outer)) {}
        void OnReceiveEvent(uint32_t eventType, uint32_t eventValue,
            std::unordered_map<std::string, std::string> extInfo) override;

    private:
        std::weak_ptr<ResAutoIdleListener> outer_;
    };

    void HandleEventValue(uint32_t eventValue);

    std::shared_ptr<WorkQueueManager> workQueueManager_;
    std::shared_ptr<WorkSchedulerService> service_;
    sptr<ResourceSchedule::ResSchedEventListener> innerListener_ = nullptr;
};
} // namespace WorkScheduler
} // namespace OHOS
#endif // CAR_PLATFORM
#endif // RES_AUTO_IDLE_LISTENER_H
