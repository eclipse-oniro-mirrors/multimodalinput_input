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
#include "raw_gamepad_event.h"

namespace OHOS {
namespace MMI {
void SetRawGamepadKeyData(KeyEvent &event, const RawGamepadKeyData &data)
{
    int32_t action = data.pressed ? KeyEvent::KEY_ACTION_DOWN : KeyEvent::KEY_ACTION_UP;
    event.SetKeyCode(data.keyCode);
    event.SetKeyAction(action);
    event.SetAction(action);
    event.SetActionTime(data.time);
    event.SetActionStartTime(data.downTime);
    event.SetDeviceId(data.deviceId);
    event.SetSourceType(InputEvent::SOURCE_TYPE_JOYSTICK);
    event.SetRepeat(data.repeat);
    event.SetRepeatKey(data.repeat);
    KeyEvent::KeyItem item;
    item.SetKeyCode(data.keyCode);
    item.SetDeviceId(data.deviceId);
    item.SetDownTime(data.downTime);
    item.SetPressed(data.pressed);
    event.AddKeyItem(item);
    event.UpdateId();
}

} // namespace MMI
} // namespace OHOS
