/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd.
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
#include <string>
#include <errors.h>

#include "common.h"
#include "work_sched_hilog.h"
#include "work_sched_errors.h"
#include "background_loader/background_loader_errors.h"
#include "background_loader_napi_helper.h"
#include "background_loader_task_info.h"
#include "workscheduler_srv_client.h"

#include "background_loader_task.h"

namespace {
constexpr uint32_t TASK_INFO_INDEX = 0;
constexpr uint32_t TASK_INFO_PARAMS = 1;

const char* ABILITY_NAME = "abilityName";
const char* TASK_ID = "taskId";
const char* ASYNC_WORK_NAME = "BackgroundLoaderTask";
}

namespace OHOS {
namespace WorkScheduler {
using namespace BackgroundLoader;

enum class BackgroundLoaderOp : int32_t {
    REGISTER,
    UNREGISTER,
    FINISH,
    GET_TASK_INFO,
};

struct BackgroundLoaderAsyncContext : public AsyncWorkData {
    explicit BackgroundLoaderAsyncContext(napi_env env) : AsyncWorkData(env) {}
    BackgroundLoaderTaskInfo taskInfo;
    BackgroundLoaderOp op {BackgroundLoaderOp::REGISTER};
};

napi_value RunTaskAsync(napi_env env, BackgroundLoaderOp op, const BackgroundLoaderTaskInfo& taskInfo);

bool GetTaskInfo(napi_env env, napi_callback_info info, BackgroundLoaderTaskInfo& taskInfo)
{
    size_t argc = TASK_INFO_PARAMS;
    napi_value argv[TASK_INFO_PARAMS] = {nullptr};
    napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (argc != TASK_INFO_PARAMS) {
        BackgroundLoaderNapiHelper::HandleBackgroundLoaderError(env, BackgroundLoader::E_PARAM_ERROR);
        return false;
    }
    if (!Common::MatchValueType(env, argv[TASK_INFO_INDEX], napi_object)) {
        BackgroundLoaderNapiHelper::HandleBackgroundLoaderError(env, BackgroundLoader::E_PARAM_ERROR);
        return false;
    }

    int32_t taskId = BackgroundLoaderNapiHelper::GetIntProperty(env, argv[TASK_INFO_INDEX], TASK_ID,
        BackgroundLoader::E_PARAM_ERROR);
    std::string abilityName = BackgroundLoaderNapiHelper::GetStringProperty(env, argv[TASK_INFO_INDEX], ABILITY_NAME,
        BackgroundLoader::E_PARAM_ERROR);
    if (abilityName == "") {
        WS_HILOGE("abilityName is invalid, failed.");
        BackgroundLoaderNapiHelper::HandleBackgroundLoaderError(env, BackgroundLoader::E_ABILITY_NAME_INCONFORMITY);
        return false;
    }
    taskInfo.SetAbilityName(abilityName);
    taskInfo.SetTaskId(taskId);
    return true;
}

napi_value RegisterTask(napi_env env, napi_callback_info info)
{
    WS_HILOGD("Register task napi begin.");
    BackgroundLoaderTaskInfo taskInfo;
    if (!GetTaskInfo(env, info, taskInfo)) {
        return Common::NapiGetNull(env);
    }
    return RunTaskAsync(env, BackgroundLoaderOp::REGISTER, taskInfo);
}

napi_value UnregisterTask(napi_env env, napi_callback_info info)
{
    WS_HILOGD("Unregister task napi begin.");
    BackgroundLoaderTaskInfo taskInfo;
    if (!GetTaskInfo(env, info, taskInfo)) {
        return Common::NapiGetNull(env);
    }
    return RunTaskAsync(env, BackgroundLoaderOp::UNREGISTER, taskInfo);
}

napi_value FinishTask(napi_env env, napi_callback_info info)
{
    WS_HILOGD("Finish task napi begin.");
    BackgroundLoaderTaskInfo taskInfo;
    if (!GetTaskInfo(env, info, taskInfo)) {
        return Common::NapiGetNull(env);
    }
    return RunTaskAsync(env, BackgroundLoaderOp::FINISH, taskInfo);
}

void BackgroundLoaderExecute(napi_env env, void* data)
{
    auto* context = static_cast<BackgroundLoaderAsyncContext*>(data);
    if (context == nullptr) {
        return;
    }
    switch (context->op) {
        case BackgroundLoaderOp::REGISTER:
            context->errorCode = WorkSchedulerSrvClient::GetInstance().RegisterTask(context->taskInfo);
            break;
        case BackgroundLoaderOp::UNREGISTER:
            context->errorCode = WorkSchedulerSrvClient::GetInstance().UnregisterTask(context->taskInfo);
            break;
        case BackgroundLoaderOp::FINISH:
            context->errorCode = WorkSchedulerSrvClient::GetInstance().FinishTask(context->taskInfo);
            break;
        case BackgroundLoaderOp::GET_TASK_INFO:
            context->errorCode = WorkSchedulerSrvClient::GetInstance().GetTaskInfo(context->taskInfo.GetTaskId(),
                context->taskInfo);
            break;
        default:
            break;
    }
}

napi_value CreateTaskInfoResult(napi_env env, const BackgroundLoaderTaskInfo& taskInfo)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));

    napi_value taskIdValue = nullptr;
    NAPI_CALL(env, napi_create_int32(env, taskInfo.GetTaskId(), &taskIdValue));
    NAPI_CALL(env, napi_set_named_property(env, result, TASK_ID, taskIdValue));

    napi_value abilityNameValue = nullptr;
    NAPI_CALL(env, napi_create_string_utf8(env, taskInfo.GetAbilityName().c_str(),
        NAPI_AUTO_LENGTH, &abilityNameValue));
    NAPI_CALL(env, napi_set_named_property(env, result, ABILITY_NAME, abilityNameValue));

    return result;
}

napi_value CreateBusinessErrorValue(napi_env env, int32_t publicCode, const std::string& errMsg)
{
    napi_value error = nullptr;
    napi_value eMsg = nullptr;
    if (napi_create_string_utf8(env, errMsg.c_str(), NAPI_AUTO_LENGTH, &eMsg) != napi_ok ||
        napi_create_error(env, nullptr, eMsg, &error) != napi_ok) {
        return nullptr;
    }
    napi_value eCode = nullptr;
    if (napi_create_int32(env, publicCode, &eCode) == napi_ok) {
        napi_set_named_property(env, error, "code", eCode);
    }
    return error;
}

void RejectDeferredWithError(napi_env env, napi_deferred deferred, int32_t errCode, const char* reason)
{
    int32_t publicCode = 0;
    std::string errMsg = "";
    ResolveErrorInfo(errCode, publicCode, errMsg);
    BL_HILOGE("%{public}s, code: %{public}d, msg: %{public}s", reason, publicCode, errMsg.c_str());
    napi_value error = CreateBusinessErrorValue(env, publicCode, errMsg);
    if (error == nullptr) {
        BL_HILOGE("build business error failed, reject with undefined");
        napi_get_undefined(env, &error);
    }
    napi_reject_deferred(env, deferred, error);
}

void HandlePromiseMode(napi_env env, BackgroundLoaderAsyncContext* context, napi_value result)
{
    if (context->deferred == nullptr) {
        return;
    }
    if (context->errorCode == ERR_OK) {
        napi_resolve_deferred(env, context->deferred, result);
    } else {
        RejectDeferredWithError(env, context->deferred, context->errorCode, "Background loader async task failed");
    }
}

void BackgroundLoaderComplete(napi_env env, napi_status status, void* data)
{
    auto* context = static_cast<BackgroundLoaderAsyncContext*>(data);
    if (context == nullptr) {
        return;
    }
    std::unique_ptr<BackgroundLoaderAsyncContext> callbackPtr {context};
    if (status != napi_ok) {
        // 任务被取消/执行异常（Execute 可能未运行），errorCode 仍是默认 ERR_OK，不能走成功分支 resolve
        RejectDeferredWithError(env, context->deferred, BackgroundLoader::E_SYSTEM_SERVICE_EXCEPTION,
            "async work cancelled or aborted");
        return;  // callbackPtr 析构照常释放 context 与 async_work
    }

    napi_value result = nullptr;
    if (context->op == BackgroundLoaderOp::GET_TASK_INFO && context->errorCode == ERR_OK) {
        result = CreateTaskInfoResult(env, context->taskInfo);
    } else {
        NAPI_CALL_RETURN_VOID(env, napi_get_undefined(env, &result));
    }
    if (result == nullptr) {
        // 结果为空（CreateTaskInfoResult 构造失败等）。pending exception 的清理与 reject 统一由
        // RejectDeferredWithError 处理，避免把 nullptr 传给 napi_resolve_deferred，也不在 pending 状态下违规调 napi。
        RejectDeferredWithError(env, context->deferred, BackgroundLoader::E_MEMORY_OPERATION_FAILED,
            "result is null before resolve");
        return;
    }
    HandlePromiseMode(env, context, result);
}

napi_value RunTaskAsync(napi_env env, BackgroundLoaderOp op, const BackgroundLoaderTaskInfo& taskInfo)
{
    auto* context = new (std::nothrow) BackgroundLoaderAsyncContext(env);
    if (context == nullptr) {
        napi_value promise = nullptr;
        napi_deferred deferred = nullptr;
        NAPI_CALL(env, napi_create_promise(env, &deferred, &promise));
        RejectDeferredWithError(env, deferred, BackgroundLoader::E_MEMORY_OPERATION_FAILED,
            "create async context failed, reject promise");
        return promise;
    }
    std::unique_ptr<BackgroundLoaderAsyncContext> contextPtr {context};
    context->taskInfo = taskInfo;
    context->op = op;

    napi_value promise = nullptr;
    NAPI_CALL(env, napi_create_promise(env, &context->deferred, &promise));

    napi_value resource = nullptr;
    NAPI_CALL(env, napi_create_string_utf8(env, ASYNC_WORK_NAME, NAPI_AUTO_LENGTH, &resource));
    NAPI_CALL(env, napi_create_async_work(env, nullptr, resource, BackgroundLoaderExecute, BackgroundLoaderComplete,
        static_cast<void*>(context), &context->asyncWork));
    NAPI_CALL(env, napi_queue_async_work(env, context->asyncWork));
    contextPtr.release();

    return promise;
}

napi_value GetTaskInfo(napi_env env, napi_callback_info info)
{
    WS_HILOGD("Get task info begin.");
    constexpr uint32_t taskIdIndex = 0;
    constexpr uint32_t getTaskInfoMaxParams = 1;
    size_t argc = getTaskInfoMaxParams;
    napi_value argv[getTaskInfoMaxParams] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    if (argc != getTaskInfoMaxParams) {
        BackgroundLoaderNapiHelper::HandleBackgroundLoaderError(env, BackgroundLoader::E_PARAM_ERROR);
        return Common::NapiGetNull(env);
    }
    if (!Common::MatchValueType(env, argv[taskIdIndex], napi_number)) {
        BackgroundLoaderNapiHelper::HandleBackgroundLoaderError(env, BackgroundLoader::E_PARAM_ERROR);
        return Common::NapiGetNull(env);
    }

    int32_t taskId = 0;
    NAPI_CALL(env, napi_get_value_int32(env, argv[taskIdIndex], &taskId));
    return RunTaskAsync(env, BackgroundLoaderOp::GET_TASK_INFO, BackgroundLoaderTaskInfo(taskId, ""));
}
}  // namespace WorkScheduler
}  // namespace OHOS
