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
#include "work_info.h"

#include "work_sched_constants.h"
#include "work_sched_hilog.h"

namespace OHOS {
namespace WorkScheduler {

WorkInfo::WorkInfo() {}

WorkInfo::~WorkInfo() {}

void WorkInfo::SetElement(std::string bundleName, std::string abilityName)
{
    bundleName_ = bundleName;
    abilityName_ = abilityName;
}

void WorkInfo::RequestPersisted(bool persisted)
{
    persisted_ = persisted;
}

void WorkInfo::RequestExtras(AAFwk::WantParams extras)
{
    extras_ = std::make_shared<AAFwk::WantParams>(extras);
}

void WorkInfo::RefreshAppIndex(int32_t appIndex)
{
    appIndex_ = appIndex;
}

void WorkInfo::SetCallBySystemApp(bool callBySystemApp)
{
    callBySystemApp_ = callBySystemApp;
}

void WorkInfo::SetPreinstalled(bool preinstalled)
{
    preinstalled_ = preinstalled;
}

bool WorkInfo::IsPreinstalled()
{
    return preinstalled_;
}

std::string WorkInfo::GetUriKey()
{
    return uriKey_;
}

std::string WorkInfo::GetBundleName() const
{
    return bundleName_;
}

std::string WorkInfo::GetAbilityName() const
{
    return abilityName_;
}

bool WorkInfo::IsPersisted() const
{
    return persisted_;
}

int32_t WorkInfo::GetAppIndex() const
{
    return appIndex_;
}

std::shared_ptr<std::map<WorkCondition::Type, std::shared_ptr<Condition>>> WorkInfo::GetConditionMap()
{
    return std::make_shared<std::map<WorkCondition::Type, std::shared_ptr<Condition>>>(conditionMap_);
}

std::shared_ptr<AAFwk::WantParams> WorkInfo::GetExtras() const
{
    return extras_;
}

bool WorkInfo::IsCallBySystemApp()
{
    return callBySystemApp_;
}

bool WorkInfo::Marshalling(Parcel &parcel) const
{
    if (!MarshallingBase(parcel)) {
        return false;
    }
    bool ret = parcel.WriteString(bundleName_);
    ret = ret && parcel.WriteString(abilityName_);
    ret = ret && parcel.WriteBool(persisted_);
    ret = ret && parcel.WriteInt32(triggerType_);
    ret = ret && parcel.WriteBool(isPerformanceSensitive_);
    ret = ret && parcel.WriteBool(extras_ ? true : false);
    if (extras_) {
        ret = ret && extras_->Marshalling(parcel);
    }
    return ret;
}

bool WorkInfo::ReadFromParcel(Parcel &parcel)
{
    if (!UnmarshallingBase(parcel)) {
        return false;
    }
    if (!parcel.ReadString(bundleName_) || !parcel.ReadString(abilityName_) ||
        !parcel.ReadBool(persisted_) || !parcel.ReadInt32(triggerType_) ||
        !parcel.ReadBool(isPerformanceSensitive_)) {
        WS_HILOGE("Failed to read WorkInfo specific fields.");
        return false;
    }
    bool hasExtras = false;
    if (!parcel.ReadBool(hasExtras)) {
        WS_HILOGE("Failed to read the extras existence.");
        return false;
    }
    if (!hasExtras) {
        return true;
    }
    sptr<AAFwk::WantParams> wantParams = AAFwk::WantParams::Unmarshalling(parcel);
    if (wantParams != nullptr) {
        extras_ = std::make_shared<AAFwk::WantParams>(*wantParams);
    }
    return true;
}

WorkInfo* WorkInfo::Unmarshalling(Parcel &parcel)
{
    auto read = new (std::nothrow) WorkInfo();
    if (read == nullptr) {
        WS_HILOGE("read is nullptr.");
        return nullptr;
    }
    if (!read->ReadFromParcel(parcel)) {
        delete read;
        return nullptr;
    }
    return read;
}

std::string WorkInfo::ParseToJsonStr()
{
    nlohmann::json root;
    BaseWorkInfo::ConvertToJsonBase(root);
    if (!IsSA()) {
        root["bundleName"] = bundleName_;
        root["abilityName"] = abilityName_;
        root["callBySystemApp"] = callBySystemApp_;
        root["appIndex"] = appIndex_;
    }
    root["persisted"] = persisted_;
    root["preinstalled"] = preinstalled_;
    root["uriKey"] = uriKey_;
    root["isPerformanceSensitive"] = isPerformanceSensitive_;
    if (extras_) {
        nlohmann::json extras;
        nlohmann::json extrasType;
        std::map<std::string, sptr<AAFwk::IInterface>> extrasMap = extras_->GetParams();
        int typeId = INVALID_VALUE;
        for (const auto &param : extrasMap) {
            if (param.second == nullptr) {
                WS_HILOGE("extrasMap value is nullptr, key: %{public}s", param.first.c_str());
                continue;
            }
            typeId = AAFwk::WantParams::GetDataType(param.second);
            extrasType[param.first] = typeId;
            if (typeId != INVALID_VALUE) {
                std::string value = AAFwk::WantParams::GetStringByType(param.second, typeId);
                extras[param.first] = value;
            } else {
                WS_HILOGE("parameters: type error.");
            }
        }
        root["parameters"] = extras;
        root["parametersType"] = extrasType;
    }
    std::string result = root.dump(JSON_INDENT_WIDTH, ' ', false, nlohmann::json::error_handler_t::replace);
    return result;
}

bool WorkInfo::ParseFromJson(const nlohmann::json &value)
{
    if (!ParseFromJsonBase(value)) {
        return false;
    }
    if (!ParseElementFromJson(value)) {
        return false;
    }
    if (IsHasBoolProp(value, "persisted")) {
        this->persisted_ = value["persisted"].get<bool>();
    }
    if (IsHasBoolProp(value, "preinstalled")) {
        this->preinstalled_ = value["preinstalled"].get<bool>();
    }
    if (value.contains("uriKey") && value["uriKey"].is_string()) {
        this->uriKey_ = value["uriKey"].get<std::string>();
    }
    if (IsHasBoolProp(value, "callBySystemApp")) {
        this->callBySystemApp_ = value["callBySystemApp"].get<bool>();
    }
    if (IsHasBoolProp(value, "isPerformanceSensitive")) {
        this->isPerformanceSensitive_ = value["isPerformanceSensitive"].get<bool>();
    }
    if (value.contains("appIndex") && value["appIndex"].is_number_integer()) {
        this->appIndex_ = value["appIndex"].get<int32_t>();
    }
    if (!value.contains("parameters")) {
        return true;
    }
    ParseParametersFromJsonStr(value);
    return true;
}

bool WorkInfo::ParseElementFromJson(const nlohmann::json &value)
{
    if (!IsSA()) {
        if (!value.contains("bundleName") || !value["bundleName"].is_string() ||
            !value.contains("abilityName") || !value["abilityName"].is_string()) {
            WS_HILOGE("workinfo json is invalid, bundleName or abilityName is missing or not string");
            return false;
        }
        this->bundleName_ = value["bundleName"].get<std::string>();
        this->abilityName_ = value["abilityName"].get<std::string>();
    }
    return true;
}

void WorkInfo::ParseParametersFromJsonStr(const nlohmann::json &value)
{
    if (!value.is_object()) {
        WS_HILOGE("value is not object");
        return;
    }
    auto paramsIt = value.find("parameters");
    auto typeIt = value.find("parametersType");
    if (paramsIt == value.end() || !paramsIt->is_object() ||
        typeIt == value.end() || !typeIt->is_object()) {
        WS_HILOGE("invalid parameters json");
        return;
    }
    const nlohmann::json &extrasJson = paramsIt.value();        // 引用，避免拷贝
    const nlohmann::json &extrasType = typeIt.value();
    AAFwk::WantParams extras;
    int typeId = INVALID_VALUE;
    for (const auto &[key, parameter] : extrasJson.items()) {
        typeId = INVALID_VALUE;                                 // 每轮重置，避免脏值残留
        if (extrasType.contains(key) && extrasType[key].is_number_integer()) {
            typeId = extrasType[key].get<int32_t>();
        }
        if (typeId != INVALID_VALUE && parameter.is_string()) {
            sptr<AAFwk::IInterface> exInterface = AAFwk::WantParams::GetInterfaceByType(typeId,
                parameter.get<std::string>());
            extras.SetParam(key, exInterface);
        }
    }
    this->RequestExtras(extras);
}

void WorkInfo::Dump(std::string &result)
{
    result.append(ParseToJsonStr());
}

bool WorkInfo::IsHasBoolProp(const nlohmann::json &value, const std::string &key)
{
    if (value.contains(key) && value[key].is_boolean()) {
        return true;
    }
    return false;
}

std::string WorkInfo::GetBriefInfo()
{
    if (IsSA()) {
        return std::to_string(GetSaId()) + "_" + std::to_string(GetWorkId());
    } else {
        return GetBundleName() + "_" + std::to_string(GetWorkId());
    }
}

void WorkInfo::SetIsInnerApply(bool isInnerApply)
{
    isInnerApply_ = isInnerApply;
}

bool WorkInfo::GetIsInnerApply() const
{
    return isInnerApply_;
}

void WorkInfo::SetTriggerType(const int32_t triggerType)
{
    triggerType_ = triggerType;
}

int32_t WorkInfo::GetTriggerType() const
{
    return triggerType_;
}

void WorkInfo::RequestPerformanceSensitive(bool isPerformanceSensitive)
{
    isPerformanceSensitive_ = isPerformanceSensitive;
}

bool WorkInfo::IsPerformanceSensitive() const
{
    return isPerformanceSensitive_;
}
} // namespace WorkScheduler
} // namespace OHOS
