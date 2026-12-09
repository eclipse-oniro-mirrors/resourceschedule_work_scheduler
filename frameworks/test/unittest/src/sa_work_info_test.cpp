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

#include <gtest/gtest.h>
#include <message_parcel.h>

#include "nlohmann/json.hpp"
#include "sa_work_info.h"
#include "work_sched_hilog.h"

using namespace testing::ext;

namespace OHOS {
namespace WorkScheduler {

class SaWorkInfoTest : public testing::Test {
public:
    static void SetUpTestCase() {};
    static void TearDownTestCase() {};
    void SetUp() {};
    void TearDown() {};
};

/**
 * @tc.name: SetWorkId_001
 * @tc.desc: Test SaWorkInfo set and get workId, uid, saId.
 * @tc.type: FUNC
 */
HWTEST_F(SaWorkInfoTest, SetWorkId_001, TestSize.Level1)
{
    SaWorkInfo workInfo;
    workInfo.SetWorkId(42);
    EXPECT_EQ(workInfo.GetWorkId(), 42);

    workInfo.RefreshUid(1001);
    EXPECT_EQ(workInfo.GetUid(), 1001);

    workInfo.RefreshSaId(2001);
    EXPECT_EQ(workInfo.GetSaId(), 2001);
}

/**
 * @tc.name: ParseFromJson_001
 * @tc.desc: Test SaWorkInfo ParseFromJson with base fields.
 * @tc.type: FUNC
 */
HWTEST_F(SaWorkInfoTest, ParseFromJson_001, TestSize.Level1)
{
    nlohmann::json jsonValue;
    jsonValue["workId"] = 10;
    jsonValue["uid"] = 200;
    jsonValue["saId"] = 300;
    jsonValue["residentSa"] = true;

    SaWorkInfo workInfo;
    bool ret = workInfo.ParseFromJson(jsonValue);
    EXPECT_TRUE(ret);
    EXPECT_EQ(workInfo.GetWorkId(), 10);
    EXPECT_EQ(workInfo.GetUid(), 200);
    EXPECT_EQ(workInfo.GetSaId(), 300);
}

/**
 * @tc.name: ParseFromJson_002
 * @tc.desc: Test SaWorkInfo ParseFromJson with missing required field.
 * @tc.type: FUNC
 */
HWTEST_F(SaWorkInfoTest, ParseFromJson_002, TestSize.Level1)
{
    nlohmann::json jsonValue;
    SaWorkInfo workInfo;
    bool ret = workInfo.ParseFromJson(jsonValue);
    EXPECT_FALSE(ret);
}

/**
 * @tc.name: Marshalling_001
 * @tc.desc: Test SaWorkInfo Marshalling and Unmarshalling.
 * @tc.type: FUNC
 */
HWTEST_F(SaWorkInfoTest, Marshalling_001, TestSize.Level1)
{
    SaWorkInfo workInfo;
    workInfo.SetWorkId(55);
    workInfo.RefreshUid(300);
    workInfo.RefreshSaId(400);

    MessageParcel parcel;
    bool marshalRet = workInfo.Marshalling(parcel);
    EXPECT_TRUE(marshalRet);

    SaWorkInfo* unmarshalled = SaWorkInfo::Unmarshalling(parcel);
    ASSERT_NE(unmarshalled, nullptr);
    EXPECT_EQ(unmarshalled->GetWorkId(), 55);
    EXPECT_EQ(unmarshalled->GetUid(), 300);
    EXPECT_EQ(unmarshalled->GetSaId(), 400);
    delete unmarshalled;
}

/**
 * @tc.name: ConvertToJson_001
 * @tc.desc: Test SaWorkInfo ConvertToJson produces correct field keys.
 * @tc.type: FUNC
 */
HWTEST_F(SaWorkInfoTest, ConvertToJson_001, TestSize.Level1)
{
    SaWorkInfo workInfo;
    workInfo.SetWorkId(77);
    workInfo.RefreshUid(500);

    nlohmann::json root;
    workInfo.ConvertToJson(root);
    EXPECT_TRUE(root.contains("workId"));
    EXPECT_EQ(root["workId"].get<int32_t>(), 77);
    EXPECT_TRUE(root.contains("uid"));
    EXPECT_EQ(root["uid"].get<int32_t>(), 500);
}
} // namespace WorkScheduler
} // namespace OHOS