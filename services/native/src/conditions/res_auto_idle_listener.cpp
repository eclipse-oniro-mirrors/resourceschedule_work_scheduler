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
#include "work_sched_constants.h"
#include "work_sched_data_manager.h"
#include "work_sched_hisysevent_report.h"

namespace OHOS {
namespace WorkScheduler {
ResAutoIdleListener::ResAutoIdleListener(std::shared_ptr<WorkQueueManager> workQueueManager,
    std::shared_ptr<workSchedulerService> service)
    : workQueueManager_(std::move(workQueueManager)),service_(std::move(service)) {}

};
} // namespace WorkScheduler
} // namespace OHOS