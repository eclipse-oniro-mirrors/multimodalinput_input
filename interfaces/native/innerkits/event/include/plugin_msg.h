/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef PLUGIN_MSG_H
#define PLUGIN_MSG_H

#include <cstdint>
#include <vector>

#include "parcel.h"

namespace OHOS {
namespace MMI {
// Wire carrier for plugin messages: raw bytes of the business-side
// MessageParcel. Content is opaque — the read/write order is the custom
// protocol between the business and the plugin; the framework only copies
// and rebuilds the byte stream.
struct PluginMsgParcel : public Parcelable {
    std::vector<uint8_t> raw;

    bool ReadFromParcel(Parcel &parcel)
    {
        int32_t size = 0;
        if (!parcel.ReadInt32(size) || size < 0) {
            return false;
        }
        if (size == 0) {
            raw.clear();
            return true;
        }
        const uint8_t *data = parcel.ReadBuffer(static_cast<size_t>(size));
        if (data == nullptr) {
            return false;
        }
        raw.assign(data, data + size);
        return true;
    }

    bool Marshalling(Parcel &parcel) const override
    {
        if (!parcel.WriteInt32(static_cast<int32_t>(raw.size()))) {
            return false;
        }
        if (raw.empty()) {
            return true;
        }
        return parcel.WriteBuffer(raw.data(), raw.size());
    }

    static PluginMsgParcel *Unmarshalling(Parcel &parcel)
    {
        auto *msg = new (std::nothrow) PluginMsgParcel();
        if (msg == nullptr) {
            return nullptr;
        }
        if (!msg->ReadFromParcel(parcel)) {
            delete msg;
            return nullptr;
        }
        return msg;
    }
};
} // namespace MMI
} // namespace OHOS
#endif // PLUGIN_MSG_H
