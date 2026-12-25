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
#include <errors.h>

#include "ohos.resourceschedule.backgroundLoader.impl.hpp"
#include "common.h"
#include "taihe/runtime.hpp"
#include "workscheduler_srv_client.h"
#include "background_loader_task_info.h"
#include "work_sched_hilog.h"
#include "background_loader/background_loader_errors.h"

using namespace taihe;
using namespace ohos::resourceschedule::backgroundLoader;
using namespace OHOS::WorkScheduler;
using namespace OHOS;

namespace {

// 统一处理客户端调用失败：errCode 为 ERR_OK 时直接返回，否则翻译错误码、记日志并上报 business error。
void HandleTaskError(const char* op, ErrCode errCode)
{
    if (errCode == ERR_OK) {
        return;
    }
    int32_t publicCode = errCode;
    std::string errMsg = "";
    BackgroundLoader::ResolveErrorInfo(errCode, publicCode, errMsg);
    WS_HILOGE("%{public}s fail, code: %{public}d, msg: %{public}s", op, publicCode, errMsg.c_str());
    set_business_error(publicCode, errMsg);
}

void RegisterTaskPromise(const ::ohos::resourceschedule::backgroundLoader::TaskInfo& taskInfo)
{
    if (!BackgroundLoader::Common::CheckTaskParams(taskInfo)) {
        return;
    }
    BackgroundLoaderTaskInfo info(taskInfo.taskId, std::string(taskInfo.abilityName));
    ErrCode errCode = WorkSchedulerSrvClient::GetInstance().RegisterTask(info);
    HandleTaskError("RegisterTask", errCode);
}

void UnregisterTaskPromise(const ::ohos::resourceschedule::backgroundLoader::TaskInfo& taskInfo)
{
    if (!BackgroundLoader::Common::CheckTaskParams(taskInfo)) {
        return;
    }
    BackgroundLoaderTaskInfo info(taskInfo.taskId, std::string(taskInfo.abilityName));
    ErrCode errCode = WorkSchedulerSrvClient::GetInstance().UnregisterTask(info);
    HandleTaskError("UnregisterTask", errCode);
}

void FinishTaskPromise(const ::ohos::resourceschedule::backgroundLoader::TaskInfo& taskInfo)
{
    if (!BackgroundLoader::Common::CheckTaskParams(taskInfo)) {
        return;
    }
    BackgroundLoaderTaskInfo info(taskInfo.taskId, std::string(taskInfo.abilityName));
    ErrCode errCode = WorkSchedulerSrvClient::GetInstance().FinishTask(info);
    HandleTaskError("FinishTask", errCode);
}

::ohos::resourceschedule::backgroundLoader::TaskInfo GetTaskInfoPromise(int32_t taskId)
{
    BackgroundLoaderTaskInfo info;
    ErrCode errCode = WorkSchedulerSrvClient::GetInstance().GetTaskInfo(taskId, info);
    HandleTaskError("GetTaskInfoPromise", errCode);
    ::ohos::resourceschedule::backgroundLoader::TaskInfo taskInfo{info.GetTaskId(),
        ::taihe::string(info.GetAbilityName())};
    return taskInfo;
}

} // namespace

TH_EXPORT_CPP_API_RegisterTaskPromise(RegisterTaskPromise);
TH_EXPORT_CPP_API_UnregisterTaskPromise(UnregisterTaskPromise);
TH_EXPORT_CPP_API_FinishTaskPromise(FinishTaskPromise);
TH_EXPORT_CPP_API_GetTaskInfoPromise(GetTaskInfoPromise);