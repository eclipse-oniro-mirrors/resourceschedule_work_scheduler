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
#ifndef FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_CONDITIONS_NETWORK_LISTENER_H
#define FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_CONDITIONS_NETWORK_LISTENER_H

#include <memory>

#include "common_event_subscriber.h"
#include "icondition_listener.h"
#include "work_queue_manager.h"
#include "work_scheduler_service.h"

namespace OHOS {
namespace WorkScheduler {
class NetworkListener : public IConditionListener, public std::enable_shared_from_this<NetworkListener> {
public:
    explicit NetworkListener(std::shared_ptr<WorkQueueManager> workQueueManager,
        std::shared_ptr<WorkSchedulerService> service);
    ~NetworkListener() override;
    /**
     * @brief The OnConditionChanged callback.
     *
     * @param conditionType The condition type.
     * @param conditionVal The condition val.
     */
    void OnConditionChanged(WorkCondition::Type conditionType,
        std::shared_ptr<DetectorValue> conditionVal) override;
    /**
     * @brief Start.
     *
     * @return True if success,else false.
     */
    bool Start() override;
    /**
     * @brief Stop.
     *
     * @return True if success,else false.
     */
    bool Stop() override;
    std::shared_ptr<WorkEventHandler> GetHandler();
private:
    std::shared_ptr<WorkSchedulerService> service_;
    std::shared_ptr<WorkQueueManager> workQueueManager_;
    std::shared_ptr<EventFwk::CommonEventSubscriber> commonEventSubscriber = nullptr;
};

class NetworkEventSubscriber : public EventFwk::CommonEventSubscriber,
                               public std::enable_shared_from_this<NetworkEventSubscriber> {
public:
    NetworkEventSubscriber(const EventFwk::CommonEventSubscribeInfo &subscribeInfo,
        std::weak_ptr<NetworkListener> listener);
    ~NetworkEventSubscriber() override = default;
    /**
     * @brief The OnReceiveEvent callback.
     *
     * @param data The data.
     */
    void OnReceiveEvent(const EventFwk::CommonEventData &data) override;
    /**
     * @brief Check network status.
     */
    bool IsNetworkOK();
private:
    void HandleNetworkEvent(int32_t code, int32_t netType);
private:
    std::weak_ptr<NetworkListener> listener_;
};
} // namespace WorkScheduler
} // namespace OHOS
#endif // FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_CONDITIONS_NETWORK_LISTENER_H