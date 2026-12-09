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
#ifndef FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_WORKSCHEDDULER_SRV_CLIENT_H
#define FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_WORKSCHEDDULER_SRV_CLIENT_H

#include <list>
#include <string>

#include <singleton.h>

#include "iwork_sched_service.h"
#include "sa_work_info.h"

namespace OHOS {
namespace WorkScheduler {
constexpr int32_t DEFAULT_CLIENT_ERR_CODE = 970000301;
class WorkSchedulerSrvClient final : public DelayedRefSingleton<WorkSchedulerSrvClient> {
    DECLARE_DELAYED_REF_SINGLETON(WorkSchedulerSrvClient)
public:
    DISALLOW_COPY_AND_MOVE(WorkSchedulerSrvClient);

    /**
     * @brief Start work.
     *
     * @param workInfo The info of work.
     * @return ERR_OK on success, others on failure.
     */
    ErrCode StartWork(WorkInfo& workInfo);
    /**
     * @brief Start work for inner.
     *
     * @param workInfo The info of work.
     * @return ERR_OK on success, others on failure.
     */
    ErrCode StartWorkForInner(WorkInfo& workInfo);
    /**
     * @brief Stop work.
     *
     * @param workInfo The info of work.
     * @return ERR_OK on success, others on failure.
     */
    ErrCode StopWork(WorkInfo& workInfo);
    /**
     * @brief Stop work for inner.
     *
     * @param workInfo The info of work.
     * @param needCancel True if force stop the work that is being executed, else false.
     * @return ERR_OK on success, others on failure.
     */
    ErrCode StopWorkForInner(WorkInfo& workInfo, bool needCancel = false);
    /**
     * @brief Stop and cancel work.
     *
     * @param workInfo The info of work.
     * @return ERR_OK on success, others on failure.
     */
    ErrCode StopAndCancelWork(WorkInfo& workInfo);
    /**
     * @brief Stop and clear works.
     *
     * @return ERR_OK on success, others on failure.
     */
    ErrCode StopAndClearWorks();
    /**
     * @brief The last work time out.
     *
     * @param workId The id of work.
     * @param result True if the work executed time out, else false.
     * @return ERR_OK on success, others on failure.
     */
    ErrCode IsLastWorkTimeout(int32_t workId, bool &result);
    /**
     * @brief Get the status of work.
     *
     * @param workId The id of work.
     * @param workInfo The info of work.
     * @return ERR_OK on success, others on failure.
     */
    ErrCode GetWorkStatus(int32_t workId, std::shared_ptr<WorkInfo> &workInfo);
    /**
     * @brief Obtain all works.
     *
     * @param workInfos The infos of work.
     * @return ERR_OK on success, others on failure.
     */
    ErrCode ObtainAllWorks(std::list<std::shared_ptr<WorkInfo>> &workInfos);

    /**
     * @brief Obtain works by uid and workId for inner.
     * @param uid The uid.
     * @param workInfos The infos of work.
     * @param workId The id of work.
     * @return error code, ERR_OK if success.
     */
    ErrCode ObtainWorksByUidAndWorkIdForInner(int32_t uid,
        std::list<std::shared_ptr<WorkInfo>> &workInfos, int32_t workId = -1);

    /**
     * @brief Get the Running Work Scheduler Work object
     *
     * @param workInfos The infos of work.
     * @return ErrCode ERR_OK on success, others on failure
     */
    ErrCode GetAllRunningWorks(std::list<std::shared_ptr<WorkInfo>>& workInfos);
        
    /**
     * @brief Pause Running Works.
     *
     * @param uid The uid.
     * @return The errcode. ERR_OK on success, others on failure.
     */
    ErrCode PauseRunningWorks(int32_t uid);

    /**
     * @brief Resume Paused works.
     *
     * @param uid The uid.
     * @return ErrCode ERR_OK on success, others on failure
     */
    ErrCode ResumePausedWorks(int32_t uid);

    /**
     * @brief Set work scheduler config.
     *
     * @param configData config param.
     * @param sourceType data source.
     * @return ErrCode ERR_OK on success, others on failure
     */
    ErrCode SetWorkSchedulerConfig(const std::string &configData, int32_t sourceType);

    /**
     * @brief Start work for SA.
     *
     * @param workInfo The info of SA work.
     * @return ErrCode ERR_OK on success, others on failure
     */
    ErrCode StartWorkForSA(const SaWorkInfo& workInfo);

    /**
     * @brief Stop work for SA.
     *
     * @param workInfo The info of SA work.
     * @param needCancel True if force stop.
     * @param workDone True if work is done.
     * @return ErrCode ERR_OK on success, others on failure
     */
    ErrCode StopWorkForSA(const SaWorkInfo& workInfo, bool needCancel, bool workDone);

    /**
     * @brief Register background loader task.
     *
     * @param taskInfo The info of background loader task.
     * @return ErrCode ERR_OK on success, others on failure
     */
    ErrCode RegisterTask(BackgroundLoaderTaskInfo& taskInfo);

    /**
     * @brief Unregister background loader task.
     *
     * @param taskInfo The info of background loader task.
     * @return ErrCode ERR_OK on success, others on failure
     */
    ErrCode UnregisterTask(BackgroundLoaderTaskInfo& taskInfo);

    /**
     * @brief Finish background loader task.
     *
     * @param taskInfo The info of background loader task.
     * @return ErrCode ERR_OK on success, others on failure
     */
    ErrCode FinishTask(BackgroundLoaderTaskInfo& taskInfo);

    /**
     * @brief Get background loader task.
     *
     * @param taskId The id of background loader task.
     * @param taskInfo The info of background loader task.
     * @return ErrCode ERR_OK on success, others on failure
     */
    ErrCode GetTaskInfo(int32_t taskId, BackgroundLoaderTaskInfo& taskInfo);

    /**
     * @brief Set exec frequency for work.
     *
     * @param frequencyInfo The info of frequency.
     * @return ErrCode ERR_OK on success, others on failure.
     */
    ErrCode SetExecFrequency(const FrequencyInfo& frequencyInfo);

    /**
     * @brief Reset exec frequency for work.
     *
     * @param uid The uid.
     * @return ErrCode ERR_OK on success, others on failure.
     */
    ErrCode ResetExecFrequency(const int32_t uid);
private:
    class WorkSchedulerDeathRecipient : public IRemoteObject::DeathRecipient {
    public:
        explicit WorkSchedulerDeathRecipient(WorkSchedulerSrvClient &workSchedulerSrvClient);
        ~WorkSchedulerDeathRecipient() override = default;
        void OnRemoteDied(const wptr<IRemoteObject>& remote) override;
    private:
        WorkSchedulerSrvClient &workSchedulerSrvClient_;
    };

    ErrCode Connect(int32_t errCode = DEFAULT_CLIENT_ERR_CODE);
    sptr<IWorkSchedService> iWorkSchedService_ {nullptr};
    sptr<IRemoteObject::DeathRecipient> deathRecipient_ {nullptr};
    void ResetProxy();
    std::mutex mutex_;
};
} // namespace WorkScheduler
} // namespace OHOS
#endif // FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_WORKSCHEDDULER_SRV_CLIENT_H