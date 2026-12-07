/*
 * Copyright (c) 2022 Huawei Device Co., Ltd.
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

#ifndef JS_WORKSCHED_EXTENSION_H
#define JS_WORKSCHED_EXTENSION_H

#include "work_scheduler_extension.h"

#include "js_runtime.h"
#include "work_info.h"
#include "work_sched_hilog.h"

namespace OHOS {
namespace WorkScheduler {
class JsWorkSchedulerExtension : public WorkSchedulerExtension {
public:
    explicit JsWorkSchedulerExtension(AbilityRuntime::JsRuntime &jsRuntime);
    ~JsWorkSchedulerExtension() override;

    /**
     * @brief Create JsWorkSchedulerExtension.
     *
     * @param runtime The runtime.
     * @return The JsWorkSchedulerExtension instance.
     */
    static JsWorkSchedulerExtension* Create(const std::unique_ptr<AbilityRuntime::Runtime>& runtime);

    /**
     * @brief The Init.
     *
     * @param record The record info.
     * @param application The application info.
     * @param handler The handler.
     * @param token The remmote object token.
     */
    void Init(const std::shared_ptr<AppExecFwk::AbilityLocalRecord> &record,
              const std::shared_ptr<AppExecFwk::OHOSApplication> &application,
              std::shared_ptr<AppExecFwk::AbilityHandler> &handler,
              const sptr<IRemoteObject> &token) override;

    /**
     * @brief The OnStart callback.
     *
     * @param want The want.
     */
    void OnStart(const AAFwk::Want &want) override;

    /**
     * @brief The OnConnect callback.
     *
     * @param want The want.
     * @return Remote object.
     */
    sptr<IRemoteObject> OnConnect(const AAFwk::Want &want) override;

    /**
     * @brief The OnDisconnect callback.
     *
     * @param want The want.
     */
    void OnDisconnect(const AAFwk::Want &want) override;

    /**
     * @brief The OnStop callback.
     */
    void OnStop() override;

    /**
     * @brief The OnWorkStart callback.
     *
     * @param workInfo The info of work.
     */
    void OnWorkStart(WorkInfo& workInfo) override;

    /**
     * @brief The OnWorkStop callback.
     *
     * @param workInfo The info of work.
     */
    void OnWorkStop(WorkInfo& workInfo) override;

private:
    struct WorkInfoSnapshot {
        int32_t workId = 0;
        std::string bundleName;
        std::string abilityName;
        bool isPersisted = false;
        bool isPerformanceSensitive = false;
        WorkCondition::Network networkType = WorkCondition::Network::NETWORK_UNKNOWN;
        WorkCondition::Charger charger = WorkCondition::Charger::CHARGING_UNKNOWN;
        int32_t batteryLevel = 0;
        WorkCondition::BatteryStatus batteryStatus = WorkCondition::BatteryStatus::BATTERY_UNKNOWN;
        WorkCondition::Storage storageLevel = WorkCondition::Storage::STORAGE_UNKNOWN;
        uint32_t timeInterval = 0;
        bool isRepeat = false;
        int32_t cycleCount = 0;
        WorkCondition::DeepIdle deepIdle = WorkCondition::DeepIdle::DEEP_IDLE_UNKNOWN;
        std::string extrasStr;
        bool getExtrasRet = false;
    };

    void OnWorkEventImpl(WorkInfo& workInfo, const char* event);
    WorkInfoSnapshot BuildSnapshot(const WorkInfo& workInfo);
    void DispatchWorkEvent(const WorkInfoSnapshot& snapshot, const std::string& traceName, const char* event);
    void BindContext(napi_env env, napi_value obj);
    void GetSrcPath(std::string &srcPath);
    bool GetExtrasJsonStr(const WorkInfo& workInfo, std::string& extrasStr);
    AbilityRuntime::JsRuntime &jsRuntime_;
    std::unique_ptr<NativeReference> jsObj_;
    std::shared_ptr<NativeReference> shellContextRef_ = nullptr;
};
}  // namespace WorkScheduler
}  // namespace OHOS
#endif  // JS_WORKSCHED_EXTENSION_H