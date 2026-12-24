/*
 * Copyright (c) 2026 Hunan OpenValley Digital Industry Development Co., Ltd.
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

#ifndef HDF_EVENT_CALLBCK_H
#define HDF_EVENT_CALLBCK_H

#include "v1_0/iinput_interfaces.h"
#include "raw_event_reader.h"
#include "nocopyable.h"
#include <map>
#include <mutex>

namespace OHOS {
namespace MMI {
using namespace OHOS::HDI::Input::V1_0;

class HdfEventCallback : public IInputCallback {
public:
    HdfEventCallback();
    DISALLOW_COPY_AND_MOVE(HdfEventCallback);

    virtual ~HdfEventCallback() = default;

    int32_t EventPkgCallback(const std::vector<EventPackage> &pkgs, uint32_t devIndex) override;
    int32_t HotPlugCallback(const HotPlugEvent &event) override;
};
}
}
#endif
