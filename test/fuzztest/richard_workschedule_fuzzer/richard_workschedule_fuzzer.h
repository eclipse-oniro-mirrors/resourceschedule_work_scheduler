/*
 * Copyright (c) 2021 Huawei Device Co., Ltd.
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

#ifndef OHOS_WORKSCHEDULER_TEST_FUZZTEST_RICHARD_WORKSCHEDULE_FUZZER_H
#define OHOS_WORKSCHEDULER_TEST_FUZZTEST_RICHARD_WORKSCHEDULE_FUZZER_H

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <type_traits>

#define FUZZ_PROJECT_NAME "richard_workschedule_fuzzer"

namespace OHOS {
namespace WorkScheduler {
enum class OperationKind : uint8_t {
    REMOTE_REQUEST = 0,
    DIRECT_SERVICE_CALL,
    DUMP_COMMAND,
    LISTENER_TRIGGER,
    POLICY_MUTATION,
    COUNT,
};

enum class ParcelCommandKind : uint8_t {
    START_WORK = 0,
    STOP_WORK,
    STOP_AND_CANCEL_WORK,
    STOP_AND_CLEAR_WORKS,
    GET_WORK_STATUS,
    OBTAIN_ALL_WORKS,
    GET_ALL_RUNNING_WORKS,
    IS_LAST_WORK_TIMEOUT,
    PAUSE_RUNNING_WORKS,
    RESUME_PAUSED_WORKS,
    SET_WORK_SCHEDULER_CONFIG,
    STOP_WORK_FOR_S_A,
    COUNT,
};

enum class DirectCallKind : uint8_t {
    START_WORK_FOR_INNER = 0,
    STOP_WORK_FOR_INNER,
    OBTAIN_WORKS_BY_UID_AND_WORKID_FOR_INNER,
    TRIGGER_WORK_IF_CONDITION_READY,
    CREATE_NODE_FILE,
    STOP_AND_CLEAR_WORKS_BY_UID,
    COUNT,
};

enum class DumpOptionKind : uint8_t {
    SHOW_ALL = 0,
    RESTORE,
    READ_KEY,
    PUBLISH_EVENT,
    TRIGGER_BUNDLE,
    TRIGGER_WORK,
    PAUSE_OR_RESUME,
    LOAD_SA,
    GET_WORKS,
    COUNT,
};

enum class DumpEventKind : uint8_t {
    STORAGE = 0,
    NETWORK,
    CHARGING,
    BATTERY_STATUS,
    COUNT,
};

enum class DumpValueKind : uint8_t {
    STORAGE_INVALID = 0,
    STORAGE_OK,
    STORAGE_LOW,
    NETWORK_INVALID,
    NETWORK_DISCONNECT,
    NETWORK_WIFI,
    CHARGING_NONE,
    CHARGING_USB,
    CHARGING_WIRELESS,
    CHARGING_AC,
    BATTERY_OK,
    BATTERY_LOW,
    RUNNING_PAUSE,
    RUNNING_RESUME,
    COUNT,
};

enum class ConfigKeyKind : uint8_t {
    ACTIVE_GROUP_WHITELIST = 0,
    COUNT,
};

enum class NameTokenKind : uint8_t {
    BUNDLE_ALPHA = 0,
    BUNDLE_BETA,
    BUNDLE_GAMMA,
    BUNDLE_DELTA,
    ABILITY_MAIN,
    ABILITY_SERVICE,
    ABILITY_WORKER,
    ABILITY_SCHEDULER,
    WHITELIST_ALPHA,
    WHITELIST_BETA,
    WHITELIST_GAMMA,
    DATA_SHARE_SUSPEND_SOURCES,
    NET_TYPE_PARAM,
    COUNT,
};

enum class ConditionSeedKind : uint8_t {
    NETWORK = 0,
    CHARGER,
    BATTERY_STATUS,
    BATTERY_LEVEL,
    STORAGE,
    TIMER,
    DEEP_IDLE,
    S_A,
    REPEAT,
    COUNT,
};

enum class ListenerTriggerKind : uint8_t {
    BATTERY_LEVEL = 0,
    BATTERY_STATUS,
    CHARGER,
    SCREEN,
    STORAGE,
    NETWORK,
    BACKGROUND_TASK,
    STANDBY,
    GROUP,
    COUNT,
};

enum class PolicyMutationKind : uint8_t {
    ADD_AND_REMOVE = 0,
    RUNNING_QUERY,
    START_EVENT_REPORT,
    COUNT,
};

enum class NetworkBearerKind : uint8_t {
    CELLULAR = 0,
    WIFI,
    BLUETOOTH,
    ETHERNET,
    WIFI_AWARE,
    INVALID,
    COUNT,
};

class FuzzDataReader final {
public:
    FuzzDataReader(const uint8_t *data, size_t size) : data_(data), size_(size), offset_(0) {}
    ~FuzzDataReader() = default;

    uint8_t NextByte()
    {
        if (data_ == nullptr || size_ == 0) {
            return 0;
        }
        uint8_t value = data_[offset_ % size_];
        ++offset_;
        return value;
    }

    bool NextBool()
    {
        return (NextByte() & 0x1U) != 0;
    }

    size_t NextIndex(size_t upperBound)
    {
        if (upperBound == 0) {
            return 0;
        }
        return static_cast<size_t>(NextByte()) % upperBound;
    }

    template<typename Enum>
    Enum NextEnum(Enum defaultValue = static_cast<Enum>(0))
    {
        static_assert(std::is_enum_v<Enum>, "Enum type required");
        constexpr size_t enumCount = static_cast<size_t>(Enum::COUNT);
        if (enumCount == 0) {
            return defaultValue;
        }
        return static_cast<Enum>(NextIndex(enumCount));
    }

    uint32_t NextUInt32()
    {
        uint32_t result = 0;
        for (size_t i = 0; i < sizeof(uint32_t); ++i) {
            result = (result << 8U) | static_cast<uint32_t>(NextByte());
        }
        return result;
    }

    int32_t NextInt32()
    {
        return static_cast<int32_t>(NextUInt32());
    }

    uint32_t NextUInt32InRange(uint32_t minValue, uint32_t maxValue)
    {
        if (minValue >= maxValue) {
            return minValue;
        }
        uint64_t span = static_cast<uint64_t>(maxValue) - static_cast<uint64_t>(minValue) + 1U;
        return static_cast<uint32_t>(static_cast<uint64_t>(NextUInt32()) % span) + minValue;
    }

    int32_t NextInt32InRange(int32_t minValue, int32_t maxValue)
    {
        if (minValue >= maxValue) {
            return minValue;
        }
        uint64_t minCast = static_cast<uint64_t>(static_cast<int64_t>(minValue) - std::numeric_limits<int32_t>::min());
        uint64_t maxCast = static_cast<uint64_t>(static_cast<int64_t>(maxValue) - std::numeric_limits<int32_t>::min());
        uint64_t span = maxCast - minCast + 1U;
        uint64_t value = static_cast<uint64_t>(NextUInt32()) % span;
        return static_cast<int32_t>(static_cast<int64_t>(value + minCast) + std::numeric_limits<int32_t>::min());
    }

    size_t Remaining() const
    {
        if (offset_ >= size_) {
            return 0;
        }
        return size_ - offset_;
    }

private:
    const uint8_t *data_;
    size_t size_;
    size_t offset_;
};
} // namespace WorkScheduler
} // namespace OHOS

#endif // OHOS_WORKSCHEDULER_TEST_FUZZTEST_RICHARD_WORKSCHEDULE_FUZZER_H
