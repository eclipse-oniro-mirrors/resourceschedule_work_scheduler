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
#include "sa_work_info.h"

namespace OHOS {
namespace WorkScheduler {

SaWorkInfo::SaWorkInfo() {}

SaWorkInfo::~SaWorkInfo() {}

bool SaWorkInfo::Marshalling(Parcel &parcel) const
{
    return MarshallingBase(parcel);
}

bool SaWorkInfo::ReadFromParcel(Parcel &parcel)
{
    return UnmarshallingBase(parcel);
}

SaWorkInfo* SaWorkInfo::Unmarshalling(Parcel &parcel)
{
    auto read = new (std::nothrow) SaWorkInfo();
    if (read == nullptr) {
        return nullptr;
    }
    if (!read->ReadFromParcel(parcel)) {
        delete read;
        return nullptr;
    }
    return read;
}

void SaWorkInfo::ConvertToJson(nlohmann::json &root)
{
    BaseWorkInfo::ConvertToJsonBase(root);
}

bool SaWorkInfo::ParseFromJson(const nlohmann::json &value)
{
    return ParseFromJsonBase(value);
}
} // namespace WorkScheduler
} // namespace OHOS