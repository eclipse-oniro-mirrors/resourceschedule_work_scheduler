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
#ifndef FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_SA_WORK_INTF_MANAGER_H
#define FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_SA_WORK_INTF_MANAGER_H

#include <dlfcn.h>
#include <memory>
#include <string>
#include <vector>
#include "single_instance.h"
#include "sa_work_info.h"
#include "work_condition.h"

namespace OHOS {
namespace WorkScheduler {
class SaWorkIntfManager {
    DECLARE_SINGLE_INSTANCE_BASE(SaWorkIntfManager)
public:
    SaWorkIntfManager();
    ~SaWorkIntfManager();
    bool Init();
    void UnInit();
    int32_t StartWorkForSA(const SaWorkInfo &workInfo);
    int32_t StopWorkForSA(const SaWorkInfo &workInfo, bool needCancel, bool workDone);
    void OnConditionChanged(WorkCondition::Type conditionType, const std::shared_ptr<Condition> conditionVal);
    void Dump(const std::vector<std::string>& args, std::string& result);

private:
    using StartWorkForSAFunc = int32_t (*)(const SaWorkInfo &);
    using StopWorkForSAFunc = int32_t (*)(const SaWorkInfo &, bool, bool);
    using OnConditionChangedFunc = void (*)(WorkCondition::Type, const std::shared_ptr<Condition>);
    using OnDumpFunc = void (*)(const std::vector<std::string>&, std::string&);
    void *handle_ = nullptr;
    StartWorkForSAFunc startWorkForSA_ = nullptr;
    StopWorkForSAFunc stopWorkForSA_ = nullptr;
    OnConditionChangedFunc onConditionChanged_ = nullptr;
    OnDumpFunc onDump_ = nullptr;
};
} // namespace WorkScheduler
} // namespace OHOS
#endif // FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_SA_WORK_INTF_MANAGER_H