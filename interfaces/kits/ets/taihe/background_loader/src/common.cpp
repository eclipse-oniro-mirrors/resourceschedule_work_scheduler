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

#include "common.h"

#include <string>

#include "taihe/runtime.hpp"
#include "work_sched_hilog.h"
#include "background_loader/background_loader_errors.h"

using namespace taihe;

namespace OHOS {
namespace WorkScheduler {
namespace BackgroundLoader {
bool Common::CheckTaskParams(const ::ohos::resourceschedule::backgroundLoader::TaskInfo& taskInfo)
{
    if (std::string(taskInfo.abilityName).empty()) {
        int32_t publicCode = E_ABILITY_NAME_INCONFORMITY;
        std::string errMsg = "";
        ResolveErrorInfo(E_ABILITY_NAME_INCONFORMITY, publicCode, errMsg);
        BL_HILOGE("abilityName is invalid, taskId: %{public}d, code: %{public}d", taskInfo.taskId, publicCode);
        set_business_error(publicCode, errMsg);
        return false;
    }
    return true;
}
} // BackgroundLoader
} // WorkScheduler
} // OHOS