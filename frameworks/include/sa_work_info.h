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
#ifndef FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_SA_WORK_INFO_H
#define FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_SA_WORK_INFO_H

#include <cstdint>
#include <string>
#include <parcel.h>
#include "nlohmann/json.hpp"
#include "base_work_info.h"

namespace OHOS {
namespace WorkScheduler {

enum SaStrategyLevel {
    WORK_START,                      // 任务被拉起
    WORK_EXECUTE_TIMEOUT,            // 执行超时通知，可以继续运行
    WORK_STOP_BY_CONDITION,          // 条件不满足，停止任务
    WORK_STOP_BY_REACH_THRESHOLD,    // 达到停止门限，停止任务
    WORK_STOP_BY_PREEMPTED,          // 被其他任务抢占，停止当前任务
    WORK_STOP_BY_TIMEOUT,            // 执行超时时有其他任务排队，停止当前任务
    WORK_STOP_BY_SA,                 // SA通知停止任务
    WORK_STOP_BY_SA_LOAD_FAIL,       // SA加载失败，停止任务
    WORK_STOP_BY_DEPEND_START,       // 依赖任务开始运行，停止当前任务
    WORK_STOP_BY_CLOUD_UPDATE,       // 云推配置更新，停止任务
};

class SaWorkInfo : public BaseWorkInfo {
public:
    SaWorkInfo();
    ~SaWorkInfo() override;

    bool Marshalling(Parcel &parcel) const override;
    static SaWorkInfo* Unmarshalling(Parcel &parcel);
    void ConvertToJson(nlohmann::json &root);
    bool ParseFromJson(const nlohmann::json &value);

private:
    bool ReadFromParcel(Parcel &parcel);
};
} // namespace WorkScheduler
} // namespace OHOS
#endif // FOUNDATION_RESOURCESCHEDULE_WORKSCHEDULER_SA_WORK_INFO_H