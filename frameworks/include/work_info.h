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
#ifndef FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_WORK_INFO_H
#define FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_WORK_INFO_H

#include <list>
#include <string>

#include "want_params.h"
#include "refbase.h"
#include "base_work_info.h"

namespace OHOS {
namespace WorkScheduler {
class WorkInfo : public BaseWorkInfo {
public:
    explicit WorkInfo();
    ~WorkInfo() override;
    void SetElement(std::string bundleName, std::string abilityName);
    void RequestPersisted(bool persisted);
    void RequestExtras(AAFwk::WantParams extras);
    void RefreshAppIndex(int32_t appIndex);
    void SetCallBySystemApp(bool callBySystemApp);
    std::string GetBundleName() const;
    std::string GetAbilityName() const;
    bool IsPersisted() const;
    std::shared_ptr<std::map<WorkCondition::Type, std::shared_ptr<Condition>>> GetConditionMap();
    std::shared_ptr<AAFwk::WantParams> GetExtras() const;
    bool IsCallBySystemApp();
    bool Marshalling(Parcel &parcel) const override;
    static WorkInfo* Unmarshalling(Parcel &parcel);
    void Dump(std::string &result);
    std::string ParseToJsonStr();
    bool ParseFromJson(const nlohmann::json &value);
    bool ParseElementFromJson(const nlohmann::json &value);
    void SetPreinstalled(bool preinstalled);
    bool IsPreinstalled();
    std::string GetUriKey();
    int32_t GetAppIndex() const;
    std::string GetBriefInfo();
    void SetIsInnerApply(bool isInnerApply);
    bool GetIsInnerApply() const;
    void SetTriggerType(const int32_t triggerType);
    int32_t GetTriggerType() const;
    void RequestPerformanceSensitive(bool isPerformanceSensitive);
    bool IsPerformanceSensitive() const;

private:
    void ParseParametersFromJsonStr(const nlohmann::json &value);
    bool ReadFromParcel(Parcel &parcel);
    bool IsHasBoolProp(const nlohmann::json &value, const std::string &key);

    bool persisted_ = false;
    bool callBySystemApp_ = false;
    bool preinstalled_ = false;
    bool isPerformanceSensitive_ = false;
    bool isInnerApply_ = false;
    int32_t appIndex_ = 0;
    int32_t triggerType_ = WorkCondition::Type::UNKNOWN;
    std::shared_ptr<AAFwk::WantParams> extras_ = nullptr;
    std::string bundleName_;
    std::string abilityName_;
    std::string uriKey_;
};
} // namespace WorkScheduler
} // namespace OHOS
#endif // FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_WORK_INFO_H