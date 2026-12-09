/*
 * Copyright (c) 2022 Huawei Device Co., Ltd.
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
#include "workinfo_test.h"
#include <message_parcel.h>

#include "work_info.h"
#include "work_sched_common.h"
#include "work_sched_utils.h"
#include "string_wrapper.h"

using namespace std;
using namespace testing::ext;

namespace OHOS {
namespace WorkScheduler {
const int32_t INVALID_VALUE = -1;
void WorkInfoTest::SetUpTestCase(void)
{
}

void WorkInfoTest::TearDownTestCase(void)
{
}

void WorkInfoTest::SetUp()
{
}

void WorkInfoTest::TearDown()
{
}

/**
 * @tc.name WorkInfoTest001
 * @tc.desc Set WorkId to WorkInfo
 * @tc.type FUNC
 * @tc.require: SR000GGTN6 AR000GH896 AR000GH897 AR000GH898
 */
HWTEST_F (WorkInfoTest, WorkInfoTest001, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    workInfo.SetWorkId(1);
    EXPECT_EQ(workInfo.GetWorkId(), 1);
}

/**
 * @tc.name WorkInfoTest002
 * @tc.desc Set bundleName and abilityName to WorkInfo
 * @tc.type FUNC
 * @tc.require: SR000GGTN6 AR000GH896 AR000GH897 AR000GH898
 */
HWTEST_F (WorkInfoTest, WorkInfoTest002, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    workInfo.SetElement("bundle_name", "ability_name");
    EXPECT_EQ(workInfo.GetBundleName(), "bundle_name");
    EXPECT_EQ(workInfo.GetAbilityName(), "ability_name");
}

/**
 * @tc.name WorkInfoTest003
 * @tc.desc Set workInfo persisted
 * @tc.type FUNC
 * @tc.require: SR000GGTN6 AR000GH896 AR000GH897 AR000GH898
 */
HWTEST_F (WorkInfoTest, WorkInfoTest003, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    workInfo.RequestPersisted(true);
    EXPECT_EQ(workInfo.IsPersisted(), true);
    workInfo.RequestPersisted(false);
    EXPECT_EQ(workInfo.IsPersisted(), false);
}

/**
 * @tc.name WorkInfoTest004
 * @tc.desc Set workInfo charger condition charging
 * @tc.type FUNC
 * @tc.require: SR000GGTN6 AR000GH896 AR000GH897 AR000GH898
 */
HWTEST_F (WorkInfoTest, WorkInfoTest004, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    EXPECT_EQ(workInfo.GetChargerType(), WorkCondition::Charger::CHARGING_UNKNOWN);
    workInfo.RequestChargerType(true, WorkCondition::Charger::CHARGING_PLUGGED_ANY);
    EXPECT_EQ(workInfo.GetChargerType(), WorkCondition::Charger::CHARGING_PLUGGED_ANY);
}

/**
 * @tc.name WorkInfoTest005
 * @tc.desc Set workInfo charger condiiton discharging
 * @tc.type FUNC
 * @tc.require: SR000GGTN6 AR000GH896 AR000GH897 AR000GH898
 */
HWTEST_F (WorkInfoTest, WorkInfoTest005, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    workInfo.RequestChargerType(false, WorkCondition::Charger::CHARGING_UNPLUGGED);
    EXPECT_EQ(workInfo.GetChargerType(), WorkCondition::Charger::CHARGING_UNPLUGGED);
}

/**
 * @tc.name WorkInfoTest006
 * @tc.desc Set workInfo battery condition battery changed
 * @tc.type FUNC
 * @tc.require: SR000GGTN6 AR000GH896 AR000GH897 AR000GH898
 */
HWTEST_F (WorkInfoTest, WorkInfoTest006, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    workInfo.RequestBatteryStatus(WorkCondition::BatteryStatus::BATTERY_STATUS_LOW_OR_OKAY);
    EXPECT_EQ(workInfo.GetBatteryStatus(), WorkCondition::BatteryStatus::BATTERY_STATUS_LOW_OR_OKAY);
}

/**
 * @tc.name WorkInfoTest007
 * @tc.desc Set workInfo battery condition battery low
 * @tc.type FUNC
 * @tc.require: SR000GGTN6 AR000GH896 AR000GH897 AR000GH898
 */
HWTEST_F (WorkInfoTest, WorkInfoTest007, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    workInfo.RequestBatteryStatus(WorkCondition::BatteryStatus::BATTERY_STATUS_LOW);
    EXPECT_EQ(workInfo.GetBatteryStatus(), WorkCondition::BatteryStatus::BATTERY_STATUS_LOW);
}

/**
 * @tc.name WorkInfoTest008
 * @tc.desc Set workInfo battery condition battery okey
 * @tc.type FUNC
 * @tc.require: SR000GGTN6 AR000GH896 AR000GH897 AR000GH898
 */
HWTEST_F (WorkInfoTest, WorkInfoTest008, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    EXPECT_EQ(workInfo.GetBatteryStatus(), WorkCondition::BatteryStatus::BATTERY_UNKNOWN);
    workInfo.RequestBatteryStatus(WorkCondition::BatteryStatus::BATTERY_STATUS_OKAY);
    EXPECT_EQ(workInfo.GetBatteryStatus(), WorkCondition::BatteryStatus::BATTERY_STATUS_OKAY);
}

/**
 * @tc.name WorkInfoTest009
 * @tc.desc Set workInfo storage condition storage change
 * @tc.type FUNC
 * @tc.require: SR000GGTN9 AR000GH89M
 */
HWTEST_F (WorkInfoTest, WorkInfoTest009, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    EXPECT_EQ(workInfo.GetStorageLevel(), WorkCondition::Storage::STORAGE_UNKNOWN);
    workInfo.RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_LOW_OR_OKAY);
    EXPECT_EQ(workInfo.GetStorageLevel(), WorkCondition::Storage::STORAGE_LEVEL_LOW_OR_OKAY);
}

/**
 * @tc.name WorkInfoTest010
 * @tc.desc Set workInfo storage condition storage low
 * @tc.type FUNC
 * @tc.require: SR000GGTN8 AR000GH89J AR000GH89K AR000GH89L
 */
HWTEST_F (WorkInfoTest, WorkInfoTest010, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    workInfo.RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_LOW);
    EXPECT_EQ(workInfo.GetStorageLevel(), WorkCondition::Storage::STORAGE_LEVEL_LOW);
}

/**
 * @tc.name WorkInfoTest011
 * @tc.desc Set workInfo storage condition storage ok
 * @tc.type FUNC
 * @tc.require: SR000GGTNB AR000GH89Q
 */
HWTEST_F (WorkInfoTest, WorkInfoTest011, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    workInfo.RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_OKAY);
    EXPECT_EQ(workInfo.GetStorageLevel(), WorkCondition::Storage::STORAGE_LEVEL_OKAY);
}

/**
 * @tc.name WorkInfoTest012
 * @tc.desc Set workInfo network condition
 * @tc.type FUNC
 * @tc.require: SR000GGTNA AR000GH89P AR000GH89N AR000GH89O
 */
HWTEST_F (WorkInfoTest, WorkInfoTest012, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    EXPECT_EQ(workInfo.GetNetworkType(), WorkCondition::Network::NETWORK_UNKNOWN);
    workInfo.RequestNetworkType(WorkCondition::Network::NETWORK_TYPE_ANY);
    EXPECT_EQ(workInfo.GetNetworkType(), WorkCondition::Network::NETWORK_TYPE_ANY);
}

/**
 * @tc.name WorkInfoTest013
 * @tc.desc Set workInfo repeat time condition repeat count 3
 * @tc.type FUNC
 * @tc.require: SR000GGTNA AR000GH89P AR000GH89N AR000GH89O
 */
HWTEST_F (WorkInfoTest, WorkInfoTest013, Function | MediumTest | Level2)
{
    uint32_t timeInterval = 120;
    WorkInfo workInfo = WorkInfo();
    EXPECT_EQ(workInfo.GetTimeInterval(), 0);
    EXPECT_EQ(workInfo.GetCycleCount(), INVALID_VALUE);
    workInfo.RequestRepeatCycle(timeInterval, 3);
    EXPECT_EQ(workInfo.GetTimeInterval(), timeInterval);
    EXPECT_EQ(workInfo.IsRepeat(), false);
    EXPECT_EQ(workInfo.GetCycleCount(), 3);
}

/**
 * @tc.name WorkInfoTest014
 * @tc.desc Set workInfo repeat time condition repeat
 * @tc.type FUNC
 * @tc.require: SR000GGTNA AR000GH89P AR000GH89N AR000GH89O
 */
HWTEST_F (WorkInfoTest, WorkInfoTest014, Function | MediumTest | Level2)
{
    uint32_t timeInterval = 120;
    WorkInfo workInfo = WorkInfo();
    EXPECT_EQ(workInfo.IsRepeat(), false);
    workInfo.RequestRepeatCycle(timeInterval);
    EXPECT_EQ(workInfo.GetTimeInterval(), timeInterval);
    EXPECT_EQ(workInfo.IsRepeat(), true);
    EXPECT_EQ(workInfo.GetCycleCount(), INVALID_VALUE);
}

/**
 * @tc.name WorkInfoTest015
 * @tc.desc Set workInfo battery level
 * @tc.type FUNC
 * @tc.require: issueI5Y6YK
 */
HWTEST_F (WorkInfoTest, WorkInfoTest015, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    EXPECT_EQ(workInfo.GetBatteryLevel(), INVALID_VALUE);
    workInfo.RequestBatteryLevel(1);
    EXPECT_EQ(workInfo.GetBatteryLevel(), 1);
}

/**
 * @tc.name WorkInfoTest016
 * @tc.desc Set workInfo RefreshUid
 * @tc.type FUNC
 * @tc.require: issueI5Y6YK
 */
HWTEST_F (WorkInfoTest, WorkInfoTest016, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    workInfo.RefreshUid(0);
    EXPECT_EQ(workInfo.GetUid(), 0);
}

/**
 * @tc.name WorkInfoTest018
 * @tc.desc Set workInfo Dump
 * @tc.type FUNC
 * @tc.require: issueI5Y6YK
 */
HWTEST_F (WorkInfoTest, WorkInfoTest018, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    int32_t workId = 1;
    workInfo.SetWorkId(workId);
    workInfo.RequestPersisted(true);
    std::string result;
    workInfo.Dump(result);
    nlohmann::json parsed = nlohmann::json::parse(result);
    EXPECT_EQ(parsed["workId"].get<int32_t>(), workId);
    EXPECT_EQ(parsed["persisted"].get<bool>(), true);
}

/**
 * @tc.name WorkInfoTestJson001
 * @tc.desc Set workInfo json func
 * @tc.type FUNC
 * @tc.require: issueI5Y6YK
 */
HWTEST_F (WorkInfoTest, WorkInfoTestJson001, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    workInfo.SetWorkId(1);
    workInfo.RequestBatteryStatus(WorkCondition::BatteryStatus::BATTERY_STATUS_OKAY);
    std::string res = workInfo.ParseToJsonStr();
    nlohmann::json parsed = nlohmann::json::parse(res);
    EXPECT_EQ(parsed["workId"].get<int32_t>(), 1);
    EXPECT_EQ(parsed["conditions"]["batteryStatus"].get<int32_t>(),
        WorkCondition::BatteryStatus::BATTERY_STATUS_OKAY);
}

/**
 * @tc.name WorkInfoTestJson002
 * @tc.desc Set workInfo json func
 * @tc.type FUNC
 * @tc.require: issueI5Y6YK
 */
HWTEST_F (WorkInfoTest, WorkInfoTestJson002, Function | MediumTest | Level2)
{
    using namespace OHOS::WorkScheduler;
    WorkInfo workInfo = WorkInfo();
    nlohmann::json root;
    bool res = workInfo.ParseFromJson(root);
    EXPECT_FALSE(res);

    root["workId"] = 1;
    res = workInfo.ParseFromJson(root);
    EXPECT_FALSE(res);

    root.clear();
    root["bundleName"] = "bundleName";
    res = workInfo.ParseFromJson(root);
    EXPECT_FALSE(res);

    root.clear();
    root["abilityName"] = "abilityName";
    res = workInfo.ParseFromJson(root);
    EXPECT_FALSE(res);

    root.clear();
    root["workId"] = 1;
    root["bundleName"] = "bundleName";
    res = workInfo.ParseFromJson(root);
    EXPECT_FALSE(res);

    root.clear();
    root["workId"] = 1;
    root["abilityName"] = "abilityName";
    res = workInfo.ParseFromJson(root);
    EXPECT_FALSE(res);

    root.clear();
    root["bundleName"] = "bundleName";
    root["abilityName"] = "abilityName";
    res = workInfo.ParseFromJson(root);
    EXPECT_FALSE(res);

    root.clear();
    root["workId"] = 1;
    root["bundleName"] = "bundleName";
    root["abilityName"] = "abilityName";
    root["persisted"] = false;
    root["uriKey"] = "uriKey";
    root["callBySystemApp"] = false;
    res = workInfo.ParseFromJson(root);
    EXPECT_TRUE(res);
}

/**
 * @tc.name WorkInfoTestJson003
 * @tc.desc Set workInfo json func
 * @tc.type FUNC
 * @tc.require: issueI5Y6YK
 */
HWTEST_F (WorkInfoTest, WorkInfoTestJson003, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    nlohmann::json root;
    root["workId"] = 1;
    root["bundleName"] = "bundleName";
    root["abilityName"] = "abilityName";
    root["uid"] = 1;
    nlohmann::json conditions;
    conditions["network"] = 0;
    conditions["isCharging"] = true;
    conditions["batteryLevel"] = 0;
    conditions["batteryStatus"] = 0;
    conditions["storage"] = 0;
    conditions["timer"] = 0;
    root["conditions"] = conditions;
    bool res = workInfo.ParseFromJson(root);
    EXPECT_TRUE(res);

    conditions.clear();
    conditions["chargerType"] = 0;
    conditions["repeat"] = true;
    root["conditions"] = conditions;
    res = workInfo.ParseFromJson(root);
    EXPECT_TRUE(res);

    conditions.clear();
    conditions["isCharging"] = true;
    conditions["chargerType"] = 0;
    conditions["timer"] = 0;
    conditions["repeat"] = true;
    conditions["cycle"] = 0;
    root["conditions"] = conditions;
    res = workInfo.ParseFromJson(root);
    EXPECT_TRUE(res);

    conditions.clear();
    conditions["timer"] = 0;
    conditions["repeat"] = true;
    root["conditions"] = conditions;
    res = workInfo.ParseFromJson(root);
    EXPECT_TRUE(res);

    conditions.clear();
    conditions["timer"] = 0;
    conditions["repeat"] = false;
    root["conditions"] = conditions;
    res = workInfo.ParseFromJson(root);
    EXPECT_TRUE(res);
}

/**
 * @tc.name WorkInfoTestJson004
 * @tc.desc Set workInfo json func
 * @tc.type FUNC
 * @tc.require: issueI5Y6YK
 */
HWTEST_F (WorkInfoTest, WorkInfoTestJson004, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    nlohmann::json root;
    root["workId"] = 1;
    root["bundleName"] = "bundleName";
    root["abilityName"] = "abilityName";
    root["uid"] = 1;
    nlohmann::json extrasJson;
    extrasJson["key1"] = "value1";
    extrasJson["key2"] = "value2";
    root["parameters"] = extrasJson;
    nlohmann::json extrasType;
    extrasType["key1"] = 9;
    extrasType["key2"] = -1;
    root["parametersType"] = extrasType;
    bool res = workInfo.ParseFromJson(root);
    EXPECT_TRUE(res);
}

/**
 * @tc.name WorkInfoTestJson005
 * @tc.desc Set workInfo json func
 * @tc.type FUNC
 * @tc.require: issueI5Y6YK
 */
HWTEST_F (WorkInfoTest, WorkInfoTestJson005, Function | MediumTest | Level2)
{
    using namespace OHOS::WorkScheduler;
    WorkInfo workInfo = WorkInfo();
    nlohmann::json root;
    root.clear();
    root["workId"] = "1";
    bool res = workInfo.ParseFromJson(root);
    EXPECT_FALSE(res);

    root.clear();
    root["bundleName"] = 1;
    res = workInfo.ParseFromJson(root);
    EXPECT_FALSE(res);

    root.clear();
    root["abilityName"] = 1;
    res = workInfo.ParseFromJson(root);
    EXPECT_FALSE(res);
}

/**
 * @tc.name WorkInfoTestJson006
 * @tc.desc Set workInfo json func
 * @tc.type FUNC
 * @tc.require: issueI5Y6YK
 */
HWTEST_F (WorkInfoTest, WorkInfoTestJson006, Function | MediumTest | Level2)
{
    using namespace OHOS::WorkScheduler;
    nlohmann::json root;
    root.clear();
    root["workId"] = 1;
    root["bundleName"] = "bundleName";
    root["abilityName"] = "abilityName";
    root["saId"] = "1";
    root["residentSa"] = true;
    WorkInfo workInfo = WorkInfo();
    bool res = workInfo.ParseFromJson(root);
    EXPECT_TRUE(res);

    root.clear();
    root["workId"] = 1;
    root["bundleName"] = "bundleName";
    root["abilityName"] = "abilityName";
    root["saId"] = 1;
    root["residentSa"] = "true";
    WorkInfo workInfo1 = WorkInfo();
    res = workInfo1.ParseFromJson(root);
    EXPECT_TRUE(res);

    root.clear();
    root["workId"] = 1;
    root["bundleName"] = "bundleName";
    root["abilityName"] = "abilityName";
    root["saId"] = 1;
    root["residentSa"] = true;
    WorkInfo workInfo2 = WorkInfo();
    res = workInfo2.ParseFromJson(root);
    EXPECT_TRUE(res);
}

/**
 * @tc.name WorkInfoTest019
 * @tc.desc Set workInfo Marshalling and Unmarshalling
 * @tc.type FUNC
 * @tc.require: issueI5Y6YK
 */
HWTEST_F (WorkInfoTest, WorkInfoTest019, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    workInfo.SetElement("bundle_name", "ability_name");
    workInfo.RequestBatteryStatus(WorkCondition::BatteryStatus::BATTERY_STATUS_OKAY);
    MessageParcel data;
    WRITE_PARCEL_WITHOUT_RET(data, Parcelable, &workInfo);
    sptr<WorkInfo> workInfoRead = data.ReadStrongParcelable<WorkInfo>();
    EXPECT_EQ(workInfo.GetBatteryStatus(), workInfoRead->GetBatteryStatus());

    workInfo.RequestChargerType(true, WorkCondition::Charger::CHARGING_PLUGGED_ANY);
    WRITE_PARCEL_WITHOUT_RET(data, Parcelable, &workInfo);
    workInfoRead = data.ReadStrongParcelable<WorkInfo>();
    EXPECT_EQ(workInfo.GetChargerType(), workInfoRead->GetChargerType());

    workInfo.RequestStorageLevel(WorkCondition::Storage::STORAGE_LEVEL_LOW);
    WRITE_PARCEL_WITHOUT_RET(data, Parcelable, &workInfo);
    workInfoRead = data.ReadStrongParcelable<WorkInfo>();
    EXPECT_EQ(workInfo.GetStorageLevel(), workInfoRead->GetStorageLevel());

    workInfo.RequestNetworkType(WorkCondition::Network::NETWORK_TYPE_ANY);
    WRITE_PARCEL_WITHOUT_RET(data, Parcelable, &workInfo);
    workInfoRead = data.ReadStrongParcelable<WorkInfo>();
    EXPECT_EQ(workInfo.GetNetworkType(), workInfoRead->GetNetworkType());

    workInfo.RequestBatteryLevel(1);
    WRITE_PARCEL_WITHOUT_RET(data, Parcelable, &workInfo);
    workInfoRead = data.ReadStrongParcelable<WorkInfo>();
    EXPECT_EQ(workInfo.GetBatteryLevel(), workInfoRead->GetBatteryLevel());

    uint32_t timeInterval = 120;
    workInfo.RequestRepeatCycle(timeInterval);
    WRITE_PARCEL_WITHOUT_RET(data, Parcelable, &workInfo);
    workInfoRead = data.ReadStrongParcelable<WorkInfo>();
    EXPECT_EQ(workInfo.GetTimeInterval(), workInfoRead->GetTimeInterval());

    workInfo.RequestRepeatCycle(timeInterval, 3);
    WRITE_PARCEL_WITHOUT_RET(data, Parcelable, &workInfo);
    workInfoRead = data.ReadStrongParcelable<WorkInfo>();
    EXPECT_EQ(workInfo.GetTimeInterval(), workInfoRead->GetTimeInterval());
}

/**
 * @tc.name WorkInfoTest020
 * @tc.desc Set workInfo Marshalling and Unmarshalling with extras.
 * @tc.type FUNC
 * @tc.require: issueI5Y6YK
 */
HWTEST_F (WorkInfoTest, WorkInfoTest020, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    workInfo.SetElement("bundle_name", "ability_name");
    workInfo.RequestBatteryStatus(WorkCondition::BatteryStatus::BATTERY_STATUS_OKAY);
    MessageParcel data;
    AAFwk::WantParams extras;
    workInfo.RequestExtras(extras);
    WRITE_PARCEL_WITHOUT_RET(data, Parcelable, &workInfo);
    sptr<WorkInfo> workInfoRead = data.ReadStrongParcelable<WorkInfo>();
    EXPECT_EQ(workInfo.GetBundleName(), workInfoRead->GetBundleName());

    extras.SetParam("key1", OHOS::AAFwk::String::Box("value1"));
    workInfo.RequestExtras(extras);
    WRITE_PARCEL_WITHOUT_RET(data, Parcelable, &workInfo);
    workInfoRead = data.ReadStrongParcelable<WorkInfo>();
    std::string valueRead = workInfoRead->GetExtras()->GetStringParam("key1");
    EXPECT_EQ(valueRead, "value1");

    std::shared_ptr<Condition> condNetWork = std::make_shared<Condition>();
    condNetWork->enumVal = WorkCondition::Network::NETWORK_TYPE_ANY;
    workInfo.conditionMap_.emplace(WorkCondition::Type::NETWORK, condNetWork);
    WRITE_PARCEL_WITHOUT_RET(data, Parcelable, &workInfo);
    workInfoRead = data.ReadStrongParcelable<WorkInfo>();
    auto condRead = workInfoRead->GetConditionMap();
    EXPECT_EQ(workInfoRead->GetConditionMap()->size(), 2);
}
/**
 * @tc.name WorkInfoTest021
 * @tc.desc test SetCallBySystemApp.
 * @tc.type FUNC
 * @tc.require: issueI5Y6YK
 */
HWTEST_F (WorkInfoTest, WorkInfoTest021, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    workInfo.SetCallBySystemApp(true);
    EXPECT_TRUE(workInfo.IsCallBySystemApp());
}

/**
 * @tc.name WorkInfoTest022
 * @tc.desc test SetCallBySystemApp.
 * @tc.type FUNC
 * @tc.require: issueI5Y6YK
 */
HWTEST_F (WorkInfoTest, WorkInfoTest022, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    time_t result;
    time(&result);
    workInfo.RequestRepeatCycle(20000);
    workInfo.RequestBaseTimeAndCycle(result, 20);
    EXPECT_TRUE(workInfo.IsRepeat());
}

/**
 * @tc.name WorkInfoTest023
 * @tc.desc test SetIsInnerApply and GetIsInnerApply.
 * @tc.type FUNC
 * @tc.require: issue:#ICBWOI
 */
HWTEST_F (WorkInfoTest, WorkInfoTest023, Function | MediumTest | Level2)
{
    WorkInfo workInfo = WorkInfo();
    workInfo.SetIsInnerApply(true);
    EXPECT_TRUE(workInfo.GetIsInnerApply());
}

/**
 * @tc.name WorkSchedUtils001
 * @tc.desc test GetCurrentAccountId
 * @tc.type FUNC
 * @tc.require: issueI5Y6YK
 */
HWTEST_F (WorkInfoTest, WorkSchedUtils001, Function | MediumTest | Level2)
{
    int32_t res = WorkSchedUtils::GetCurrentAccountId();
    EXPECT_EQ(res, 100);
}

/**
 * @tc.name WorkSchedUtils002
 * @tc.desc test IsIdActive
 * @tc.type FUNC
 * @tc.require: issueI5Y6YK
 */
HWTEST_F (WorkInfoTest, WorkSchedUtils002, Function | MediumTest | Level2)
{
    bool res = WorkSchedUtils::IsIdActive(0);
    EXPECT_FALSE(res);
}

/**
 * @tc.name WorkSchedUtils003
 * @tc.desc test GetUserIdByUid
 * @tc.type FUNC
 * @tc.require: issueI5Y6YK
 */
HWTEST_F (WorkInfoTest, WorkSchedUtils003, Function | MediumTest | Level2)
{
    int32_t res = WorkSchedUtils::GetUserIdByUid(1);
    EXPECT_EQ(res, 0);
    res = WorkSchedUtils::GetUserIdByUid(INVALID_VALUE);
    EXPECT_EQ(res, INVALID_VALUE);
}

/**
 * @tc.name WorkSchedUtils004
 * @tc.desc test ConvertFullPath
 * @tc.type FUNC
 * @tc.require: issueI5Y6YK
 */
HWTEST_F (WorkInfoTest, WorkSchedUtils004, Function | MediumTest | Level2)
{
    std::string partialPath;
    std::string fullPath;
    bool res = WorkSchedUtils::ConvertFullPath(partialPath, fullPath);
    EXPECT_FALSE(res);

    std::string partialPathLong(4097, 'c');
    res = WorkSchedUtils::ConvertFullPath(partialPathLong, fullPath);
    EXPECT_FALSE(res);

    partialPath = "partialPath";
    res = WorkSchedUtils::ConvertFullPath(partialPath, fullPath);
    EXPECT_FALSE(res);

    partialPath = "/data";
    res = WorkSchedUtils::ConvertFullPath(partialPath, fullPath);
    EXPECT_TRUE(res);
}

/**
 * @tc.name WorkSchedUtils006
 * @tc.desc test IsSystemApp
 * @tc.type FUNC
 * @tc.require: issueI5Y6YK
 */
HWTEST_F (WorkInfoTest, WorkSchedUtils006, Function | MediumTest | Level2)
{
    bool res = WorkSchedUtils::IsSystemApp();
    EXPECT_EQ(res, false);
}

/**
 * @tc.name GetSaId001
 * @tc.desc test GetSaId and IsResidentSa
 * @tc.type FUNC
 * @tc.require: issueIAHY0B
 */
HWTEST_F (WorkInfoTest, GetSaId001, Function | MediumTest | Level2)
{
    int32_t saId = 5300;
    WorkInfo workInfo = WorkInfo();
    workInfo.RefreshSaId(saId);
    int32_t id = workInfo.GetSaId();
    EXPECT_EQ(id, saId);

    bool residentSa = workInfo.IsResidentSa();
    EXPECT_FALSE(residentSa);
}

/**
 * @tc.name EarliestStartTime001
 * @tc.desc test EarliestStartTime
 * @tc.type FUNC
 * @tc.require: issueIAHY0B
 */
HWTEST_F (WorkInfoTest, EarliestStartTime001, Function | MediumTest | Level2)
{
    WorkInfo workInfo;
    EXPECT_EQ(workInfo.GetEarliestStartTime(), 0);
    workInfo.SetEarliestStartTime(1000);
    EXPECT_EQ(workInfo.GetEarliestStartTime(), 1000);
}

/**
 * @tc.name ParseToJsonStr001
 * @tc.desc test ParseToJsonStr
 * @tc.type FUNC
 * @tc.require: issueIAHY0B
 */
HWTEST_F (WorkInfoTest, ParseToJsonStr001, Function | MediumTest | Level2)
{
    uint64_t before = WorkSchedUtils::GetCurrentTimeMs();
    WorkInfo workInfo;
    uint64_t after = WorkSchedUtils::GetCurrentTimeMs();
    workInfo.RefreshUid(100);
    std::string result = workInfo.ParseToJsonStr();
    nlohmann::json parsed = nlohmann::json::parse(result);
    EXPECT_EQ(parsed["earliestStartTime"].get<int32_t>(), 0);
    EXPECT_GE(parsed["createTime"].get<uint64_t>(), before);
    EXPECT_LE(parsed["createTime"].get<uint64_t>(), after);
    EXPECT_EQ(parsed["uid"].get<int32_t>(), 100);
}

/**
 * @tc.name ParseFromJson001
 * @tc.desc test ParseToJsonStr
 * @tc.type FUNC
 * @tc.require: issueIAHY0B
 */
HWTEST_F (WorkInfoTest, ParseFromJson001, Function | MediumTest | Level2)
{
    nlohmann::json root;
    WorkInfo workInfo;
    uint64_t createTime = workInfo.GetCreateTime();
    root["workId"] = 1;
    root["bundleName"] = "bundleName";
    root["abilityName"] = "abilityName";
    root["saId"] = 1;
    root["residentSa"] = true;
    bool res = workInfo.ParseFromJson(root);
    EXPECT_TRUE(res);
    EXPECT_EQ(workInfo.GetCreateTime(), createTime);
    EXPECT_EQ(workInfo.GetEarliestStartTime(), 0);
    root["earliestStartTime"] = "a";
    root["createTime"] = "b";
    res = workInfo.ParseFromJson(root);
    EXPECT_TRUE(res);
    EXPECT_EQ(workInfo.GetCreateTime(), createTime);
    EXPECT_EQ(workInfo.GetEarliestStartTime(), 0);
    root["earliestStartTime"] = 1000;
    root["createTime"] = 2000;
    res = workInfo.ParseFromJson(root);
    EXPECT_TRUE(res);
    EXPECT_EQ(workInfo.GetCreateTime(), 2000);
    EXPECT_EQ(workInfo.GetEarliestStartTime(), 1000);
}

/**
 * @tc.name GetDeepIdleTime001
 * @tc.desc test get idleTime
 * @tc.type FUNC
 * @tc.require:
 */
HWTEST_F (WorkInfoTest, GetDeepIdleTime001, Function | MediumTest | Level2)
{
    WorkInfo workInfo;
    EXPECT_EQ(workInfo.GetDeepIdleTime(), 0);
    workInfo.SetDeepIdleTime(1000);
    EXPECT_EQ(workInfo.GetDeepIdleTime(), 1000);
}

/**
 * @tc.name GetTriggerType001
 * @tc.desc test GetTriggerType
 * @tc.type FUNC
 * @tc.require:
 */
HWTEST_F (WorkInfoTest, GetTriggerType001, Function | MediumTest | Level2)
{
    WorkInfo workInfo;
    EXPECT_EQ(workInfo.GetTriggerType(), WorkCondition::Type::UNKNOWN);
}

/**
 * @tc.name SetTriggerType001
 * @tc.desc test SetTriggerType
 * @tc.type FUNC
 * @tc.require:
 */
HWTEST_F (WorkInfoTest, SetTriggerType001, Function | MediumTest | Level2)
{
    WorkInfo workInfo;
    workInfo.SetTriggerType(1);
    EXPECT_EQ(workInfo.GetTriggerType(), 1);
}

/**
 * @tc.name ParseFromJson002
 * @tc.desc Test WorkInfo ParseFromJson with full fields.
 * @tc.type FUNC
 */
HWTEST_F (WorkInfoTest, ParseFromJson002, Function | MediumTest | Level2)
{
    nlohmann::json root;
    root["workId"] = 100;
    root["uid"] = 200;
    root["saId"] = 300;
    root["residentSa"] = true;
    root["bundleName"] = "test_bundle";
    root["abilityName"] = "test_ability";
    root["earliestStartTime"] = 5000;
    root["createTime"] = 9999;
    root["persisted"] = true;

    WorkInfo workInfo;
    bool res = workInfo.ParseFromJson(root);
    EXPECT_TRUE(res);
    EXPECT_EQ(workInfo.GetWorkId(), 100);
    EXPECT_EQ(workInfo.GetUid(), 200);
    EXPECT_EQ(workInfo.GetSaId(), 300);
    EXPECT_TRUE(workInfo.IsResidentSa());
    EXPECT_EQ(workInfo.GetBundleName(), "test_bundle");
    EXPECT_EQ(workInfo.GetAbilityName(), "test_ability");
    EXPECT_EQ(workInfo.GetEarliestStartTime(), 5000);
    EXPECT_EQ(workInfo.GetCreateTime(), 9999);
    EXPECT_TRUE(workInfo.IsPersisted());
}

/**
 * @tc.name WorkInfoTest024
 * @tc.desc Test WorkInfo Marshalling and Unmarshalling with base fields.
 * @tc.type FUNC
 */
HWTEST_F (WorkInfoTest, WorkInfoTest024, Function | MediumTest | Level2)
{
    WorkInfo workInfo;
    workInfo.SetWorkId(111);
    workInfo.RefreshUid(222);
    workInfo.RefreshSaId(333);
    workInfo.SetElement("compat_bundle", "compat_ability");
    workInfo.SetEarliestStartTime(8000);

    MessageParcel data;
    WRITE_PARCEL_WITHOUT_RET(data, Parcelable, &workInfo);
    sptr<WorkInfo> workInfoRead = data.ReadStrongParcelable<WorkInfo>();
    ASSERT_NE(workInfoRead, nullptr);
    EXPECT_EQ(workInfoRead->GetWorkId(), 111);
    EXPECT_EQ(workInfoRead->GetUid(), 222);
    EXPECT_EQ(workInfoRead->GetSaId(), 333);
    EXPECT_EQ(workInfoRead->GetBundleName(), "compat_bundle");
    EXPECT_EQ(workInfoRead->GetAbilityName(), "compat_ability");
    EXPECT_EQ(workInfoRead->GetEarliestStartTime(), 8000);
}
} // namespace WorkScheduler
} // namespace OHOS