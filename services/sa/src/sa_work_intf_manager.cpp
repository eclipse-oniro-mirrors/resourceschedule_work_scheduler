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
#include "sa_work_intf_manager.h"

#include <string_view>
#include "work_sched_errors.h"
#include "work_sched_hilog.h"

namespace OHOS {
namespace WorkScheduler {
namespace {
constexpr std::string_view EXT_LIB_NAME = "libworksched_ext.z.so";
}

IMPLEMENT_SINGLE_INSTANCE(SaWorkIntfManager);

SaWorkIntfManager::SaWorkIntfManager() {}

SaWorkIntfManager::~SaWorkIntfManager()
{
    UnInit();
}

void SaWorkIntfManager::UnInit()
{
    if (handle_ != nullptr) {
        dlclose(handle_);
        handle_ = nullptr;
    }
    startWorkForSA_ = nullptr;
    stopWorkForSA_ = nullptr;
    onConditionChanged_ = nullptr;
    onDump_ = nullptr;
}

bool SaWorkIntfManager::Init()
{
    if (handle_ != nullptr) {
        WS_HILOGI("SaWorkIntfManager already initialized");
        return true;
    }
    handle_ = dlopen(std::string(EXT_LIB_NAME).c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handle_ == nullptr) {
        WS_HILOGD("dlopen failed");
        return false;
    }

    startWorkForSA_ = reinterpret_cast<StartWorkForSAFunc>(dlsym(handle_, "StartWorkForSA"));
    stopWorkForSA_ = reinterpret_cast<StopWorkForSAFunc>(dlsym(handle_, "StopWorkForSA"));
    onConditionChanged_ = reinterpret_cast<OnConditionChangedFunc>(dlsym(handle_, "OnConditionChanged"));
    onDump_ = reinterpret_cast<OnDumpFunc>(dlsym(handle_, "OnDump"));
    if (startWorkForSA_ == nullptr || stopWorkForSA_ == nullptr || onConditionChanged_ == nullptr) {
        WS_HILOGE("dlsym failed, %{public}d_%{public}d_%{public}d",
            startWorkForSA_ != nullptr, stopWorkForSA_ != nullptr, onConditionChanged_ != nullptr);
    }
    WS_HILOGI("SaWorkIntfManager init end");
    return true;
}

int32_t SaWorkIntfManager::StartWorkForSA(const SaWorkInfo &workInfo)
{
    if (startWorkForSA_ == nullptr) {
        WS_HILOGE("startWorkForSA_ is null");
        return E_INNER_ERR;
    }
    return startWorkForSA_(workInfo);
}

int32_t SaWorkIntfManager::StopWorkForSA(const SaWorkInfo &workInfo, bool needCancel, bool workDone)
{
    if (stopWorkForSA_ == nullptr) {
        WS_HILOGE("stopWorkForSA_ is null");
        return E_INNER_ERR;
    }
    return stopWorkForSA_(workInfo, needCancel, workDone);
}

void SaWorkIntfManager::OnConditionChanged(WorkCondition::Type conditionType,
    const std::shared_ptr<Condition> conditionVal)
{
    if (onConditionChanged_ == nullptr) {
        WS_HILOGE("onConditionChanged_ is null");
        return;
    }
    onConditionChanged_(conditionType, conditionVal);
}

void SaWorkIntfManager::Dump(const std::vector<std::string>& args, std::string& result)
{
    if (onDump_ == nullptr) {
        WS_HILOGE("onDump_ is null");
        return;
    }
    onDump_(args, result);
}
} // namespace WorkScheduler
} // namespace OHOS