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

#include <mutex>
#include <string>

#include "nlohmann/json.hpp"

namespace OHOS {
namespace WorkScheduler {
namespace TestStub {
struct ReportDataState {
    std::mutex mutex;
    int32_t callCount = 0;
    uint32_t resType = 0;
    int64_t value = 0;
    std::string payload = "{}";
};

static ReportDataState &GetReportDataState()
{
    static ReportDataState state;
    return state;
}

void ResetReportData()
{
    auto &state = GetReportDataState();
    std::lock_guard<std::mutex> lock(state.mutex);
    state.callCount = 0;
    state.resType = 0;
    state.value = 0;
    state.payload = "{}";
}

int32_t GetReportDataCallCount()
{
    auto &state = GetReportDataState();
    std::lock_guard<std::mutex> lock(state.mutex);
    return state.callCount;
}

uint32_t GetReportDataResType()
{
    auto &state = GetReportDataState();
    std::lock_guard<std::mutex> lock(state.mutex);
    return state.resType;
}

int64_t GetReportDataValue()
{
    auto &state = GetReportDataState();
    std::lock_guard<std::mutex> lock(state.mutex);
    return state.value;
}

std::string GetReportDataPayload()
{
    auto &state = GetReportDataState();
    std::lock_guard<std::mutex> lock(state.mutex);
    return state.payload;
}
} // namespace TestStub
} // namespace WorkScheduler
} // namespace OHOS

#ifdef CAR_PLATFORM
extern "C" void ReportDataInProcess(uint32_t resType, int64_t value, const nlohmann::json &payload)
{
    auto &state = OHOS::WorkScheduler::TestStub::GetReportDataState();
    std::lock_guard<std::mutex> lock(state.mutex);
    state.callCount++;
    state.resType = resType;
    state.value = value;
    state.payload = payload.dump();
}
#endif // CAR_PLATFORM
