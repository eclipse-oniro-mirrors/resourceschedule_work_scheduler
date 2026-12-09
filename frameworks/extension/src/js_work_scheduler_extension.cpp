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

#include "js_work_scheduler_extension.h"

#include <string>

#include "runtime.h"
#include "js_runtime.h"
#include "js_runtime_utils.h"
#include "work_scheduler_extension.h"
#include "js_work_scheduler_extension_context.h"
#include "work_scheduler_stub_imp.h"
#include "hitrace_meter.h"
#include "work_sched_constants.h"

namespace OHOS {
namespace WorkScheduler {

JsWorkSchedulerExtension* JsWorkSchedulerExtension::Create(const std::unique_ptr<AbilityRuntime::Runtime>& runtime)
{
    return new JsWorkSchedulerExtension(static_cast<AbilityRuntime::JsRuntime&>(*runtime));
}

JsWorkSchedulerExtension::JsWorkSchedulerExtension(AbilityRuntime::JsRuntime& jsRuntime) : jsRuntime_(jsRuntime) {}
JsWorkSchedulerExtension::~JsWorkSchedulerExtension()
{
    WS_HILOGD("Js WorkScheduler extension destructor.");
    auto context = GetContext();
    if (context) {
        context->Unbind();
    }

    jsRuntime_.FreeNativeReference(std::move(jsObj_));
    jsRuntime_.FreeNativeReference(std::move(shellContextRef_));
}

inline void *DetachCallbackFunc(napi_env env, void *value, void *)
{
    return value;
}

napi_value AttachWorkSchedulerExtensionContext(napi_env env, void *value, void *)
{
    WS_HILOGI("AttachWorkSchedulerExtensionContext");
    if (value == nullptr) {
        WS_HILOGE("invalid parameter.");
        return nullptr;
    }
    auto ptr = reinterpret_cast<std::weak_ptr<WorkSchedulerExtensionContext> *>(value)->lock();
    if (ptr == nullptr) {
        WS_HILOGE("invalid context.");
        return nullptr;
    }
    napi_value object = CreateJsWorkSchedulerExtensionContext(env, ptr);
    auto loadObject = AbilityRuntime::JsRuntime::LoadSystemModuleByEngine(env,
        "application.WorkSchedulerExtensionContext", &object, 1);
    if (loadObject == nullptr) {
        return nullptr;
    }
    napi_value contextObj = loadObject->GetNapiValue();
    napi_coerce_to_native_binding_object(env, contextObj, DetachCallbackFunc,
        AttachWorkSchedulerExtensionContext, value, nullptr);
    auto workContext = new (std::nothrow) std::weak_ptr<WorkSchedulerExtensionContext>(ptr);
    if (workContext == nullptr) {
        WS_HILOGE("init WorkSchedulerExtensionContext failed.");
        return nullptr;
    }
    napi_status status = napi_wrap(env, contextObj, workContext,
        [](napi_env env, void *data, void *) {
            WS_HILOGI("AttachWorkSchedulerExtensionContext,"
                "finalizer for weak_ptr WorkSchedulerExtensionContext is called");
            delete static_cast<std::weak_ptr<WorkSchedulerExtensionContext> *>(data);
        }, nullptr, nullptr);
    if (status != napi_ok) {
        WS_HILOGE("WorkSchedulerExtension failed to wrap the context");
        delete workContext;
        workContext = nullptr;
        return nullptr;
    }
    
    return contextObj;
}

void JsWorkSchedulerExtension::Init(const std::shared_ptr<AppExecFwk::AbilityLocalRecord>& record,
    const std::shared_ptr<AppExecFwk::OHOSApplication>& application,
    std::shared_ptr<AppExecFwk::AbilityHandler>& handler,
    const sptr<IRemoteObject>& token)
{
    WS_HILOGD("enter");
    WorkSchedulerExtension::Init(record, application, handler, token);
    std::string srcPath = "";
    GetSrcPath(srcPath);
    if (srcPath.empty()) {
        WS_HILOGE("JsWorkSchedulerExtension Failed to get srcPath");
        return;
    }

    std::string moduleName(Extension::abilityInfo_->moduleName);
    moduleName.append("::").append(abilityInfo_->name);
    WS_HILOGD("moduleName:%{public}s, srcPath:%{private}s.", moduleName.c_str(), srcPath.c_str());
    AbilityRuntime::HandleScope handleScope(jsRuntime_);
    napi_env env = jsRuntime_.GetNapiEnv();

    jsObj_ = jsRuntime_.LoadModule(moduleName, srcPath, abilityInfo_->hapPath,
        abilityInfo_->compileMode == AbilityRuntime::CompileMode::ES_MODULE, false, abilityInfo_->srcEntrance);
    if (jsObj_ == nullptr) {
        WS_HILOGE("WorkSchedulerExtension Failed to get jsObj_");
        return;
    }
    napi_value obj = jsObj_->GetNapiValue();
    if (obj == nullptr) {
        WS_HILOGE("WorkSchedulerExtension Failed to get JsWorkSchedulerExtension object");
        return;
    }
    BindContext(env, obj);
    
    WS_HILOGD("end.");
}

void JsWorkSchedulerExtension::BindContext(napi_env env, napi_value obj)
{
    auto context = GetContext();
    if (context == nullptr) {
        WS_HILOGE("WorkSchedulerExtension Failed to get context");
        return;
    }
    napi_value contextObj = CreateJsWorkSchedulerExtensionContext(env, context);
    shellContextRef_ = jsRuntime_.LoadSystemModule("application.WorkSchedulerExtensionContext",
        &contextObj, 1);
    if (shellContextRef_ == nullptr) {
        WS_HILOGE("WorkSchedulerExtension Failed to get shellContextRef_");
        return;
    }
    contextObj = shellContextRef_->GetNapiValue();

    auto workContext = new (std::nothrow) std::weak_ptr<WorkSchedulerExtensionContext>(context);
    if (workContext == nullptr) {
        WS_HILOGE("init WorkSchedulerExtensionContext failed.");
        return;
    }
    napi_coerce_to_native_binding_object(env, contextObj, DetachCallbackFunc,
        AttachWorkSchedulerExtensionContext, workContext, nullptr);
    WS_HILOGD("JsWorkSchedulerExtension init bind and set property.");
    context->Bind(jsRuntime_, shellContextRef_.get());
    napi_set_named_property(env, obj, "context", contextObj);
    WS_HILOGD("Set JsWorkSchedulerExtension context pointer is nullptr or not:%{public}d",
        context.get() == nullptr);

    napi_status status = napi_wrap(env, contextObj, workContext,
        [](napi_env env, void* data, void*) {
            WS_HILOGI("BindContext, finalizer for weak_ptr WorkSchedulerExtensionContext is called");
            delete static_cast<std::weak_ptr<WorkSchedulerExtensionContext> *>(data);
        }, nullptr, nullptr);
    if (status != napi_ok) {
        WS_HILOGE("WorkSchedulerExtension failed to wrap the context");
        delete workContext;
        workContext = nullptr;
    }
}

void JsWorkSchedulerExtension::OnStart(const AAFwk::Want& want)
{
    WS_HILOGD("begin");
    AbilityRuntime::Extension::OnStart(want);
}

void JsWorkSchedulerExtension::OnStop()
{
    AbilityRuntime::Extension::OnStop();
    WS_HILOGD("end.");
}

__attribute__((no_sanitize("cfi"))) sptr<IRemoteObject> JsWorkSchedulerExtension::OnConnect(const AAFwk::Want& want)
{
    AbilityRuntime::Extension::OnConnect(want);
    WS_HILOGD("begin.");
    sptr<WorkSchedulerStubImp> remoteObject = new (std::nothrow) WorkSchedulerStubImp(
        std::static_pointer_cast<JsWorkSchedulerExtension>(shared_from_this()));
    if (remoteObject == nullptr) {
        WS_HILOGE("OnConnect get null");
        return remoteObject;
    }
    WS_HILOGD("end.");
    return remoteObject->AsObject();
}

void JsWorkSchedulerExtension::OnDisconnect(const AAFwk::Want& want)
{
    WS_HILOGD("begin.");
    AbilityRuntime::Extension::OnDisconnect(want);
}

void SetCommonInfo(napi_env env, napi_value workInfoData, int32_t workId,
    const std::string& bundleName, const std::string& abilityName)
{
    napi_value workIdValue;
    napi_create_int32(env, workId, &workIdValue);
    napi_set_named_property(env, workInfoData, "workId", workIdValue);

    napi_value bundleNameValue;
    napi_create_string_utf8(env, bundleName.c_str(), bundleName.size(), &bundleNameValue);
    napi_set_named_property(env, workInfoData, "bundleName", bundleNameValue);

    napi_value abilityNameValue;
    napi_create_string_utf8(env, abilityName.c_str(), abilityName.size(), &abilityNameValue);
    napi_set_named_property(env, workInfoData, "abilityName", abilityNameValue);
}

void SetPersistedInfo(napi_env env, napi_value workInfoData, bool isPersisted)
{
    napi_value isPersistedValue;
    napi_get_boolean(env, isPersisted, &isPersistedValue);
    napi_set_named_property(env, workInfoData, "isPersisted", isPersistedValue);
}

void SetPerformanceSensitiveInfo(napi_env env, napi_value workInfoData, bool isPerformanceSensitive)
{
    napi_value isPerformanceSensitiveValue;
    napi_get_boolean(env, isPerformanceSensitive, &isPerformanceSensitiveValue);
    napi_set_named_property(env, workInfoData, "isPerformanceSensitive", isPerformanceSensitiveValue);
}

void SetExtrasInfo(napi_env env, napi_value workInfoData, bool getExtrasRet, const std::string& extrasStr)
{
    if (getExtrasRet) {
        napi_value parametersValue;
        napi_create_string_utf8(env, extrasStr.c_str(), extrasStr.size(), &parametersValue);
        napi_set_named_property(env, workInfoData, "parameters", parametersValue);
    }
}

void SetNetWorkInfo(napi_env env, napi_value workInfoData, WorkCondition::Network networkType)
{
    if (networkType != WorkCondition::Network::NETWORK_UNKNOWN) {
        napi_value networkTypeValue;
        napi_create_int32(env, networkType, &networkTypeValue);
        napi_set_named_property(env, workInfoData, "networkType", networkTypeValue);
    }
}

void SetChargerTypeInfo(napi_env env, napi_value workInfoData, WorkCondition::Charger charger)
{
    if (charger != WorkCondition::Charger::CHARGING_UNKNOWN) {
        if (charger == WorkCondition::Charger::CHARGING_UNPLUGGED) {
            napi_value isChargingValue;
            napi_get_boolean(env, false, &isChargingValue);
            napi_set_named_property(env, workInfoData, "isCharging", isChargingValue);
        } else {
            napi_value isChargingValue;
            napi_get_boolean(env, true, &isChargingValue);
            napi_set_named_property(env, workInfoData, "isCharging", isChargingValue);

            napi_value chargerTypeValue;
            napi_create_int32(env, charger, &chargerTypeValue);
            napi_set_named_property(env, workInfoData, "chargerType", chargerTypeValue);
        }
    }
}

void SetBatteryInfo(napi_env env, napi_value workInfoData, int32_t batteryLevel,
    WorkCondition::BatteryStatus batteryStatus)
{
    if (batteryLevel != INVALID_VALUE) {
        napi_value batteryLevelValue;
        napi_create_int32(env, batteryLevel, &batteryLevelValue);
        napi_set_named_property(env, workInfoData, "batteryLevel", batteryLevelValue);
    }
    if (batteryStatus != WorkCondition::BatteryStatus::BATTERY_UNKNOWN) {
        napi_value batteryStatusValue;
        napi_create_int32(env, batteryStatus, &batteryStatusValue);
        napi_set_named_property(env, workInfoData, "batteryStatus", batteryStatusValue);
    }
}

void SetStorageInfo(napi_env env, napi_value workInfoData, WorkCondition::Storage storageLevel)
{
    if (storageLevel != WorkCondition::Storage::STORAGE_UNKNOWN) {
        napi_value storageLevelValue;
        napi_create_int32(env, storageLevel, &storageLevelValue);
        napi_set_named_property(env, workInfoData, "storageRequest", storageLevelValue);
    }
}

void SetRepeatInfo(napi_env env, napi_value workInfoData, bool isRepeat,
    uint32_t timeInterval, int32_t cycleCount)
{
    if (isRepeat) {
        napi_value isRepeatValue;
        napi_get_boolean(env, true, &isRepeatValue);
        napi_set_named_property(env, workInfoData, "isRepeat", isRepeatValue);

        napi_value repeatCycleTimeValue;
        napi_create_uint32(env, timeInterval, &repeatCycleTimeValue);
        napi_set_named_property(env, workInfoData, "repeatCycleTime", repeatCycleTimeValue);
    } else {
        napi_value repeatCycleTimeValue;
        napi_create_uint32(env, timeInterval, &repeatCycleTimeValue);
        napi_set_named_property(env, workInfoData, "repeatCycleTime", repeatCycleTimeValue);

        napi_value repeatCountValue;
        napi_create_int32(env, cycleCount, &repeatCountValue);
        napi_set_named_property(env, workInfoData, "repeatCount", repeatCountValue);
    }
}

void SetDeepIdleInfo(napi_env env, napi_value workInfoData, WorkCondition::DeepIdle value)
{
    if (value == WorkCondition::DeepIdle::DEEP_IDLE_UNKNOWN) {
        return;
    }
    napi_value isDeepIdle;
    napi_get_boolean(env, (value == WorkCondition::DeepIdle::DEEP_IDLE_IN), &isDeepIdle);
    napi_set_named_property(env, workInfoData, "isDeepIdle", isDeepIdle);
}

bool CallFuncation(napi_env env, napi_value workInfoData,
    std::unique_ptr<NativeReference> &jsObj_, const char* functionName)
{
    napi_value argv[] = {workInfoData};
    if (!jsObj_) {
        WS_HILOGE("WorkSchedulerExtension Not found js");
        return false;
    }

    napi_value value = jsObj_->GetNapiValue();
    if (value == nullptr) {
        WS_HILOGE("WorkSchedulerExtension Failed to get WorkSchedulerExtension object");
        return false;
    }

    napi_value method;
    napi_get_named_property(env, value, functionName, &method);
    if (method == nullptr) {
        WS_HILOGE("WorkSchedulerExtension call function %{public}s error, method name is nullptr", functionName);
        return false;
    }

    napi_value callFunctionResult;
    if (napi_call_function(env, value, method, 1, argv, &callFunctionResult) != napi_ok) {
        WS_HILOGE("WorkSchedulerExtension call function %{public}s error", functionName);
        return false;
    }

    return true;
}

void JsWorkSchedulerExtension::OnWorkStart(WorkInfo& workInfo)
{
    if (handler_ == nullptr) {
        return;
    }
    WS_HILOGD("begin.");
    WorkInfo workInfoSnapshot = workInfo;
    WorkSchedulerExtension::OnWorkStart(workInfo);
    std::weak_ptr<JsWorkSchedulerExtension> weakThis =
        std::static_pointer_cast<JsWorkSchedulerExtension>(shared_from_this());
    auto task = [=, workInfo = std::move(workInfoSnapshot)]() {
        auto strongThis = weakThis.lock();
        if (strongThis == nullptr) {
            WS_HILOGE("JsWorkSchedulerExtension has been destroyed, skip onWorkStart");
            return;
        }
        AbilityRuntime::HandleScope handleScope(jsRuntime_);
        napi_env env = jsRuntime_.GetNapiEnv();

        napi_value workInfoData;
        if (napi_create_object(env, &workInfoData) != napi_ok) {
            WS_HILOGE("WorkSchedulerExtension failed to create workInfoData OnWorkStart");
            return;
        }

        std::string extrasStr;
        bool getExtrasRet = GetExtrasJsonStr(workInfo, extrasStr);
        SetCommonInfo(env, workInfoData, workInfo.GetWorkId(),
            workInfo.GetBundleName(), workInfo.GetAbilityName());
        SetExtrasInfo(env, workInfoData, getExtrasRet, extrasStr);
        SetPersistedInfo(env, workInfoData, workInfo.IsPersisted());
        SetPerformanceSensitiveInfo(env, workInfoData, workInfo.IsPerformanceSensitive());
        SetNetWorkInfo(env, workInfoData, workInfo.GetNetworkType());
        SetChargerTypeInfo(env, workInfoData, workInfo.GetChargerType());
        SetBatteryInfo(env, workInfoData, workInfo.GetBatteryLevel(), workInfo.GetBatteryStatus());
        SetStorageInfo(env, workInfoData, workInfo.GetStorageLevel());
        SetDeepIdleInfo(env, workInfoData, workInfo.GetDeepIdle());

        uint32_t timeInterval = workInfo.GetTimeInterval();
        if (timeInterval > 0) {
            SetRepeatInfo(env, workInfoData, workInfo.IsRepeat(), timeInterval, workInfo.GetCycleCount());
        }

        HitraceScoped traceScoped(HITRACE_TAG_OHOS, "JsWorkSchedulerExtension::onWorkStart");
        if (!CallFuncation(env, workInfoData, jsObj_, "onWorkStart")) {
            return;
        }
    };
    handler_->PostTask(task);
}

void JsWorkSchedulerExtension::OnWorkStop(WorkInfo& workInfo)
{
    if (handler_ == nullptr) {
        return;
    }
    WS_HILOGD("begin.");
    WorkInfo workInfoSnapshot = workInfo;
    WorkSchedulerExtension::OnWorkStop(workInfo);
    std::weak_ptr<JsWorkSchedulerExtension> weakThis =
        std::static_pointer_cast<JsWorkSchedulerExtension>(shared_from_this());
    auto task = [=, workInfo = std::move(workInfoSnapshot)]() {
        auto strongThis = weakThis.lock();
        if (strongThis == nullptr) {
            WS_HILOGE("JsWorkSchedulerExtension has been destroyed, skip onWorkStop");
            return;
        }
        AbilityRuntime::HandleScope handleScope(jsRuntime_);
        napi_env env = jsRuntime_.GetNapiEnv();

        napi_value workInfoData;
        if (napi_create_object(env, &workInfoData) != napi_ok) {
            WS_HILOGE("WorkSchedulerExtension failed to create workInfoData OnWorkStop");
            return;
        }

        std::string extrasStr;
        bool getExtrasRet = GetExtrasJsonStr(workInfo, extrasStr);
        SetCommonInfo(env, workInfoData, workInfo.GetWorkId(),
            workInfo.GetBundleName(), workInfo.GetAbilityName());
        SetExtrasInfo(env, workInfoData, getExtrasRet, extrasStr);
        SetPersistedInfo(env, workInfoData, workInfo.IsPersisted());
        SetPerformanceSensitiveInfo(env, workInfoData, workInfo.IsPerformanceSensitive());
        SetNetWorkInfo(env, workInfoData, workInfo.GetNetworkType());
        SetChargerTypeInfo(env, workInfoData, workInfo.GetChargerType());
        SetBatteryInfo(env, workInfoData, workInfo.GetBatteryLevel(), workInfo.GetBatteryStatus());
        SetStorageInfo(env, workInfoData, workInfo.GetStorageLevel());
        SetDeepIdleInfo(env, workInfoData, workInfo.GetDeepIdle());

        uint32_t timeInterval = workInfo.GetTimeInterval();
        if (timeInterval > 0) {
            SetRepeatInfo(env, workInfoData, workInfo.IsRepeat(), timeInterval, workInfo.GetCycleCount());
        }

        HitraceScoped traceScoped(HITRACE_TAG_OHOS, "JsWorkSchedulerExtension::onWorkStop");
        if (!CallFuncation(env, workInfoData, jsObj_, "onWorkStop")) {
            return;
        }
    };
    handler_->PostTask(task);
}

void JsWorkSchedulerExtension::GetSrcPath(std::string &srcPath)
{
    if (!Extension::abilityInfo_->isStageBasedModel) {
        /* temporary compatibility api8 + config.json */
        srcPath.append(Extension::abilityInfo_->package);
        srcPath.append("/assets/js/");
        if (!Extension::abilityInfo_->srcPath.empty()) {
            srcPath.append(Extension::abilityInfo_->srcPath);
        }
        srcPath.append("/").append(Extension::abilityInfo_->name).append(".abc");
        return;
    }

    if (!Extension::abilityInfo_->srcEntrance.empty()) {
        srcPath.append(Extension::abilityInfo_->moduleName + "/");
        srcPath.append(Extension::abilityInfo_->srcEntrance);
        srcPath.erase(srcPath.rfind('.'));
        srcPath.append(".abc");
    }
}

bool JsWorkSchedulerExtension::GetExtrasJsonStr(const WorkInfo& workInfo, std::string& extrasStr)
{
    std::shared_ptr<AAFwk::WantParams> extras = workInfo.GetExtras();
    nlohmann::json extrasJson;
    if (!extras) {
        WS_HILOGD("parameter is null.");
        return false;
    }
    auto extrasMap = extras->GetParams();
    int typeId = INVALID_VALUE;
    bool hasConditionKey = false;
    for (auto it : extrasMap) {
        typeId = AAFwk::WantParams::GetDataType(it.second);
        if (typeId != INVALID_VALUE) {
            std::string value = AAFwk::WantParams::GetStringByType(it.second, typeId);
            extrasJson[it.first] = value;
        } else {
            WS_HILOGE("parameters type not supported.");
        }
        if (it.first == WORK_SCHEDULER_CONDITION) {
            hasConditionKey = true;
        }
    }
    int32_t triggerType = workInfo.GetTriggerType();
    if (!hasConditionKey && triggerType != static_cast<int32_t>(WorkCondition::Type::UNKNOWN)) {
        extrasJson[WORK_SCHEDULER_CONDITION] = triggerType;
        WS_HILOGI("extras parameters triggerType:%{public}d.", triggerType);
    }
    extrasStr = extrasJson.dump(JSON_INDENT_WIDTH);
    return true;
}
} // namespace WorkScheduler
} // namespace OHOS
