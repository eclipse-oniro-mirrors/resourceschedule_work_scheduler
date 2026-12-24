/*
 * Copyright (c) 2022-2025 Huawei Device Co., Ltd.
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
#ifdef POWERMGR_THERMAL_MANAGER_ENABLE
#include "policy/thermal_policy.h"

#include "thermal_mgr_client.h"
#include "work_sched_hilog.h"

using namespace std;
using namespace OHOS::PowerMgr;

namespace OHOS {
namespace WorkScheduler {
const int32_t COUNT_THERMAL_CRUCIAL = 0;
const int32_t COUNT_THERMAL_LOW = 1;
const int32_t COUNT_THERMAL_MIDDLE = 2;
const int32_t COUNT_THERMAL_NORMAL = 3;

ThermalPolicy::ThermalPolicy(shared_ptr<WorkPolicyManager> workPolicyManager)
{
    workPolicyManager_ = workPolicyManager;
#ifdef PC_PLATFORM
    thermalLevelMap_ = {
        { static_cast<int32_t>(ThermalLevel::WARM), COUNT_THERMAL_NORMAL },
        { static_cast<int32_t>(ThermalLevel::HOT), COUNT_THERMAL_MIDDLE },
        { static_cast<int32_t>(ThermalLevel::OVERHEATED), COUNT_THERMAL_LOW }
    };
#else
    thermalLevelMap_ = {
        { static_cast<int32_t>(ThermalLevel::COOL), COUNT_THERMAL_NORMAL },
        { static_cast<int32_t>(ThermalLevel::NORMAL), COUNT_THERMAL_LOW }
    };
#endif
}

ThermalPolicy::~ThermalPolicy()
{
}

int32_t ThermalPolicy::GetThermalLevel()
{
    auto workPolicyManager = workPolicyManager_.lock();
    if (workPolicyManager != nullptr) {
        int32_t dumpThermalLevel = workPolicyManager->GetDumpSetThermalLevel();
        if (dumpThermalLevel >= 0) {
            WS_HILOGI("dump set thermalLevel: %{public}d", dumpThermalLevel);
            return dumpThermalLevel;
        }
    }
    auto& thermalMgrClient = ThermalMgrClient::GetInstance();
    ThermalLevel thermalLevel = thermalMgrClient.GetThermalLevel();
    return static_cast<int32_t>(thermalLevel);
}

int32_t ThermalPolicy::GetCurThermalLevelMaxRunning(int32_t thermalLevel)
{
    int32_t res = COUNT_THERMAL_CRUCIAL;
    for (const auto& pair : thermalLevelMap_) {
        if (thermalLevel <= pair.first) {
            res = pair.second;
            break;
        }
    }
    return res;
}

int32_t ThermalPolicy::GetPolicyMaxRunning(WorkSchedSystemPolicy& systemPolicy)
{
    int32_t thermalLevel = GetThermalLevel();
    int32_t res = GetCurThermalLevelMaxRunning(thermalLevel);
    systemPolicy.thermalLevel = thermalLevel;
    systemPolicy.SetPolicyName("THERMAL_POLICY", res);
    WS_HILOGD("ThermalLevel:%{public}d, PolicyRes:%{public}d", thermalLevel, res);
    return res;
}
} // namespace WorkScheduler
} // namespace OHOS
#endif // POWERMGR_THERMAL_MANAGER_ENABLE