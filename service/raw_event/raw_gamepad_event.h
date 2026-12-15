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
#ifndef RAW_GAMEPAD_EVENT_H
#define RAW_GAMEPAD_EVENT_H

#include "key_event.h"
#include "pointer_event.h"

namespace OHOS {
namespace MMI {
struct RawGamepadKeyData {
    int32_t deviceId;
    int32_t keyCode;
    int64_t time;
    int64_t downTime;
    bool pressed;
    bool repeat;
};

void SetRawGamepadKeyData(KeyEvent &event, const RawGamepadKeyData &data);

inline void SetRawGamepadPointerItem(PointerEvent::PointerItem &item, int32_t deviceId,
    int64_t downTime, bool active)
{
    item.SetPointerId(0);
    item.SetOriginPointerId(0);
    item.SetDeviceId(deviceId);
    item.SetToolType(PointerEvent::TOOL_TYPE_MOUSE);
    item.SetPressed(active);
    item.SetDownTime(downTime);
    item.SetTargetWindowId(-1);
}
} // namespace MMI
} // namespace OHOS
#endif // RAW_GAMEPAD_EVENT_H
