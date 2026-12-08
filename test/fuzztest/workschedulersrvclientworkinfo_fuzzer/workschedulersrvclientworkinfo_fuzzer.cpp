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

#include "workschedulersrvclientworkinfo_fuzzer.h"

#include <cstddef>
#include <cstdint>
#include <ctime>
#include <list>
#include <memory>
#include <string>

#include "work_condition.h"
#include "work_info.h"
#include "sa_work_info.h"
#include "workscheduler_srv_client.h"

using namespace OHOS::WorkScheduler;

namespace OHOS {
constexpr size_t MIN_FUZZ_SIZE = 1;
constexpr size_t MAX_STRING_LENGTH = 64;
constexpr int32_t MIN_UID = -1;
constexpr int32_t MAX_UID = 200000;
constexpr int32_t MIN_WORK_ID = -1;
constexpr int32_t MAX_WORK_ID = 100000;
constexpr int32_t MIN_BATTERY_LEVEL = -1;
constexpr int32_t MAX_BATTERY_LEVEL = 101;
constexpr uint32_t MAX_INTERVAL_MS = 24 * 60 * 60 * 1000;
constexpr int32_t MAX_CYCLE_COUNT = 1000;
constexpr uint32_t BYTE_BITS = 8;

uint8_t ConsumeByte(const uint8_t *data, size_t size, size_t &pos)
{
    if (pos >= size) {
        return 0;
    }
    return data[pos++];
}

int32_t ConsumeInt32(const uint8_t *data, size_t size, size_t &pos)
{
    uint32_t value = 0;
    for (size_t i = 0; i < sizeof(uint32_t); ++i) {
        value |= static_cast<uint32_t>(ConsumeByte(data, size, pos)) << (i * BYTE_BITS);
    }
    return static_cast<int32_t>(value);
}

uint32_t ConsumeUint32(const uint8_t *data, size_t size, size_t &pos)
{
    return static_cast<uint32_t>(ConsumeInt32(data, size, pos));
}

int32_t ConsumeInt32InRange(const uint8_t *data, size_t size, size_t &pos, int32_t min, int32_t max)
{
    uint32_t range = static_cast<uint32_t>(max - min + 1);
    uint32_t value = static_cast<uint32_t>(ConsumeInt32(data, size, pos));
    return min + static_cast<int32_t>(value % range);
}

std::string ConsumeString(const uint8_t *data, size_t size, size_t &pos)
{
    size_t len = ConsumeByte(data, size, pos) % (MAX_STRING_LENGTH + 1);
    if (pos + len > size) {
        len = size - pos;
    }
    std::string value(reinterpret_cast<const char *>(data + pos), len);
    pos += len;
    return value;
}

WorkCondition::Network ConsumeNetwork(const uint8_t *data, size_t size, size_t &pos)
{
    return static_cast<WorkCondition::Network>(
        ConsumeInt32InRange(data, size, pos, WorkCondition::NETWORK_TYPE_ANY, WorkCondition::NETWORK_UNKNOWN));
}

WorkCondition::Charger ConsumeCharger(const uint8_t *data, size_t size, size_t &pos)
{
    return static_cast<WorkCondition::Charger>(
        ConsumeInt32InRange(data, size, pos, WorkCondition::CHARGING_PLUGGED_ANY, WorkCondition::CHARGING_UNKNOWN));
}

WorkCondition::BatteryStatus ConsumeBatteryStatus(const uint8_t *data, size_t size, size_t &pos)
{
    return static_cast<WorkCondition::BatteryStatus>(
        ConsumeInt32InRange(data, size, pos, WorkCondition::BATTERY_STATUS_LOW, WorkCondition::BATTERY_UNKNOWN));
}

WorkCondition::Storage ConsumeStorage(const uint8_t *data, size_t size, size_t &pos)
{
    return static_cast<WorkCondition::Storage>(
        ConsumeInt32InRange(data, size, pos, WorkCondition::STORAGE_LEVEL_LOW, WorkCondition::STORAGE_UNKNOWN));
}

WorkInfo ConsumeWorkInfo(const uint8_t *data, size_t size, size_t &pos)
{
    WorkInfo workInfo;
    workInfo.SetWorkId(ConsumeInt32InRange(data, size, pos, MIN_WORK_ID, MAX_WORK_ID));
    std::string bundleName = ConsumeString(data, size, pos);
    std::string abilityName = ConsumeString(data, size, pos);
    workInfo.SetElement(bundleName, abilityName);
    workInfo.RequestPersisted((ConsumeByte(data, size, pos) & 1U) != 0);
    workInfo.RequestNetworkType(ConsumeNetwork(data, size, pos));
    bool isCharging = (ConsumeByte(data, size, pos) & 1U) != 0;
    WorkCondition::Charger charger = ConsumeCharger(data, size, pos);
    workInfo.RequestChargerType(isCharging, charger);
    workInfo.RequestBatteryLevel(ConsumeInt32InRange(data, size, pos, MIN_BATTERY_LEVEL, MAX_BATTERY_LEVEL));
    workInfo.RequestBatteryStatus(ConsumeBatteryStatus(data, size, pos));
    workInfo.RequestStorageLevel(ConsumeStorage(data, size, pos));
    uint32_t timeInterval = ConsumeUint32(data, size, pos) % (MAX_INTERVAL_MS + 1);
    int32_t cycleCount = ConsumeInt32InRange(data, size, pos, -1, MAX_CYCLE_COUNT);
    workInfo.RequestRepeatCycle(timeInterval, cycleCount);
    workInfo.RequestBaseTime(static_cast<time_t>(ConsumeInt32(data, size, pos)));
    workInfo.RequestDeepIdle((ConsumeByte(data, size, pos) & 1U) != 0);
    workInfo.RefreshUid(ConsumeInt32InRange(data, size, pos, MIN_UID, MAX_UID));
    workInfo.RefreshAppIndex(ConsumeInt32(data, size, pos));
    workInfo.SetCallBySystemApp((ConsumeByte(data, size, pos) & 1U) != 0);
    return workInfo;
}

void FuzzWorkSchedulerClient(const uint8_t *data, size_t size)
{
    size_t pos = 0;
    WorkInfo workInfo = ConsumeWorkInfo(data, size, pos);
    int32_t workId = workInfo.GetWorkId();
    int32_t uid = workInfo.GetUid();
    bool needCancel = (ConsumeByte(data, size, pos) & 1U) != 0;
    int32_t sourceType = ConsumeInt32(data, size, pos);
    std::string configData = ConsumeString(data, size, pos);

    auto &client = WorkSchedulerSrvClient::GetInstance();
    (void)client.StartWork(workInfo);
    (void)client.StartWorkForInner(workInfo);

    bool isTimeout = false;
    std::shared_ptr<WorkInfo> status;
    std::list<std::shared_ptr<WorkInfo>> workInfos;
    (void)client.IsLastWorkTimeout(workId, isTimeout);
    (void)client.GetWorkStatus(workId, status);
    (void)client.ObtainAllWorks(workInfos);
    (void)client.ObtainWorksByUidAndWorkIdForInner(uid, workInfos, workId);
    (void)client.GetAllRunningWorks(workInfos);
    (void)client.PauseRunningWorks(uid);
    (void)client.ResumePausedWorks(uid);
    (void)client.SetWorkSchedulerConfig(configData, sourceType);

    (void)client.StopWorkForInner(workInfo, needCancel);
    (void)client.StopWork(workInfo);
    (void)client.StopAndCancelWork(workInfo);
    SaWorkInfo saWorkInfo;
    saWorkInfo.RefreshSaId(ConsumeInt32(data, size, pos));
    (void)client.StopWorkForSA(saWorkInfo,
        (ConsumeByte(data, size, pos) & 1U) != 0, (ConsumeByte(data, size, pos) & 1U) != 0);
    (void)client.StopAndClearWorks();
}
} // namespace OHOS

/* Fuzzer entry point */
extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (data == nullptr || size < OHOS::MIN_FUZZ_SIZE) {
        return 0;
    }
    OHOS::FuzzWorkSchedulerClient(data, size);
    return 0;
}
