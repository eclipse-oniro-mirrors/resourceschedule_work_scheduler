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
#ifndef FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_BACKGROUND_LOADER_ERRORS_H
#define FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_BACKGROUND_LOADER_ERRORS_H

#include <cstdint>
#include <map>
#include <string>

namespace OHOS {
namespace WorkScheduler {
namespace BackgroundLoader {
constexpr int32_t BACKGROUND_LOADER_ERR_OFFSET = 100;
constexpr int32_t BACKGROUND_LOADER_ERR_THRESHOLD = 1000;

enum BackgroundLoaderError : int32_t {
    E_PERMISSION_DENIED = 201,
    E_PARAM_ERROR = 401,
    E_MEMORY_OPERATION_FAILED = 971000101,
    E_PARCEL_OPERATION_FAILED = 971000201,
    E_BACKGROUND_LOADER_SERVICE_FAILED = 971000301,
    E_SYSTEM_SERVICE_NOT_READY,
    E_SYSTEM_SERVICE_EXCEPTION,
    E_TASK_EXCEED_UPPER_LIMIT,
    E_PARAM_NUMBER_ERR = 971000401,
    E_ABILITY_NAME_INCONFORMITY,
    E_NOT_SPECIFIED_ABILITY_NAME,
    E_INVALID_TASK_ID,
    E_TASK_ID_NOT_EXIST,
    E_BACKGROUND_LOADER_FAILED = 971000501,
    E_TASK_NOT_EXIST,
    E_TASK_IS_RUNNING,
    E_ADD_REPEAT_TASK_ERR,
    E_TASK_STATUS_NOT_RUNNING,
    E_TASK_IS_FINISHING,
    E_BACKGROUND_LOADER_PROHIBITED = 971000601,
    E_TASK_EXECUTE_PERCEPTIBLE_TASK,
    E_TASK_HAS_PERCEPTIBLE_PERMISSIONS,
    E_BUNDLE_IN_BLOCK_LIST,
    E_BACKGROUND_LOAD_NOT_ALLOWED,
};

const inline std::map<int32_t, std::string> backgroundLoaderMsgMap = {
    {E_PERMISSION_DENIED, "Permission verification failed. "
        "The application does not have the permission required to call the API."},
    {E_PARAM_ERROR, "Parameter error. Possible causes: 1. Mandatory parameters are left unspecified; "
        "2. Incorrect parameter types; 3. Parameter verification failed."},
    {E_MEMORY_OPERATION_FAILED, "Memory operation failed. Failed to allocate the memory."},
    {E_PARCEL_OPERATION_FAILED, "Parcel operation failed. Failed to read or write the parcel."},
    {E_BACKGROUND_LOADER_SERVICE_FAILED, "Background loader service operation failed."},
    {E_SYSTEM_SERVICE_NOT_READY, "Background loader service operation failed. "
        "The background loader service has not started yet."},
    {E_SYSTEM_SERVICE_EXCEPTION, "Background loader service operation failed. System service exception."},
    {E_TASK_EXCEED_UPPER_LIMIT, "Background loader service operation failed. "
        "The number of tasks exceeds the upper limit."},
    {E_PARAM_NUMBER_ERR, "Parameter error. The number of arguments is wrong."},
    {E_ABILITY_NAME_INCONFORMITY, "Parameter error. The ability name does not comply with the standards."},
    {E_NOT_SPECIFIED_ABILITY_NAME, "Parameter error. The ability name is not the main ability of the application."},
    {E_INVALID_TASK_ID, "Parameter error. The task ID is invalid."},
    {E_TASK_ID_NOT_EXIST, "Parameter error. The task ID does not exist."},
    {E_BACKGROUND_LOADER_FAILED, "Background load failed."},
    {E_TASK_NOT_EXIST, "Background load failed. The task does not exist."},
    {E_TASK_IS_RUNNING, "Background load failed. The task is running, which is not allowed for this operation."},
    {E_ADD_REPEAT_TASK_ERR, "Background load failed. The task has already been registered."},
    {E_TASK_STATUS_NOT_RUNNING, "Background load failed. The task is not in the running state. "
        "Finish is allowed only when the task is running."},
    {E_TASK_IS_FINISHING, "Background load failed. The task is being finished. "
        "Wait for the previous finish request to complete."},
    {E_BACKGROUND_LOADER_PROHIBITED, "Background load prohibited."},
    {E_TASK_EXECUTE_PERCEPTIBLE_TASK, "Background load prohibited. The task tried to do a disabled sensitive action, "
        "like playing or recording audio, or using the torch."},
    {E_TASK_HAS_PERCEPTIBLE_PERMISSIONS, "Background load prohibited. The task has requested sensitive permissions."},
    {E_BUNDLE_IN_BLOCK_LIST, "Background load prohibited. The application does not comply with the specification "
        "and has been detected and blocked by the system."},
    {E_BACKGROUND_LOAD_NOT_ALLOWED, "Background load prohibited. "
        "Background load is not allowed under current conditions."},
};

/**
 * Translate a sub error code into the public error code. The public error code is
 * the sub error code divided by BACKGROUND_LOADER_ERR_OFFSET, for example,
 * 971000302 -> 9710003
 */
inline int32_t GetBackgroundLoaderPublicCode(int32_t errCode)
{
    return errCode > BACKGROUND_LOADER_ERR_THRESHOLD ? errCode / BACKGROUND_LOADER_ERR_OFFSET : errCode;
}

/**
 * Get the public error code and the error message of the error code. If the error
 * code is not defined in this module, E_BACKGROUND_LOADER_FAILED is returned.
 *
 * The message of every sub code starts with the message declared for its public
 * code, followed by the specific reason, so that the error info carries both
 * "what" (which kind of failure) and "why" (the specific reason), and stays
 * consistent with the declaration.
 */
inline bool ResolveErrorInfo(int32_t errCode, int32_t &publicCode, std::string &errMsg)
{
    publicCode = GetBackgroundLoaderPublicCode(errCode);
    auto iter = backgroundLoaderMsgMap.find(errCode);
    if (iter != backgroundLoaderMsgMap.end()) {
        errMsg = iter->second;
        return true;
    }
    publicCode = GetBackgroundLoaderPublicCode(E_BACKGROUND_LOADER_FAILED);
    auto failedIter = backgroundLoaderMsgMap.find(E_BACKGROUND_LOADER_FAILED);
    errMsg = failedIter != backgroundLoaderMsgMap.end() ? failedIter->second : "Background load failed.";
    return false;
}
} // BackgroundLoader
} // WorkScheduler
} // OHOS

#endif // FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_BACKGROUND_LOADER_ERRORS_H