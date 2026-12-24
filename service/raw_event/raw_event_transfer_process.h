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
#ifndef RAW_EVENT_TRANSFER_PROCESS_H
#define RAW_EVENT_TRANSFER_PROCESS_H

#include <queue>
#include <mutex>
#include <map>
#include <memory>
#include <functional>
#include <linux/input-event-codes.h>
#include "pointer_event.h"
#include "multi_touch_motion_accumulator.h"
#include "single_touch_motion_accumulator.h"

#include "input_mapper.h"
#ifdef OHOS_BUILD_ENABLE_TOUCH
#include "single_touch_input_mapper.h"
#include "multi_touch_input_mapper.h"
#endif // OHOS_BUILD_ENABLE_TOUCH
#ifdef OHOS_BUILD_ENABLE_POINTER
#include "mouse_input_mapper.h"
#include "touch_pad_mapper.h"
#endif // OHOS_BUILD_ENABLE_POINTER
#ifdef OHOS_BUILD_ENABLE_GAMEPAD
#include "joystick_input_mapper.h"
#include "gamepad_input_mapper.h"
#endif // OHOS_BUILD_ENABLE_GAMEPAD
#ifdef OHOS_BUILD_ENABLE_KEYBOARD
#include "keyboard_input_mapper.h"
#endif // OHOS_BUILD_ENABLE_KEYBOARD
#include "v1_0/iinput_interfaces.h"
#include "i_input_event_handler.h"

namespace OHOS {
namespace MMI {
struct RawEvent;

using DeviceInfo = HDI::Input::V1_0::DeviceInfo;

enum class RawInputDeviceClass : uint32_t {
    DEVICE_UNKNOWN = 0x00000000,
    /* The input device is a keyboard or has buttons. */
    KEYBOARD = 0x00000001,

    TOUCH = 0x00000002,
    /* The input device is a touchscreen or a touchpad (either single-touch or multi-touch). */

    TOUCH_MT = 0x00000004,
    /* The input device is a multi-touch touchscreen or touchpad. */

    /* The input device is a cursor device such as a trackball or mouse. */
    CURSOR = 0x00000008,

    /* The input device is a gamepad (implies keyboard, has BUTTON keys). */
    GAMEPAD = 0x00000010,

    /* The input device is a joystick (implies gamepad, has joystick absolute axes). */
    JOYSTICK = 0x00000020,

    /* The input device is a touchpad, requiring an on-screen cursor. */
    TOUCHPAD = 0x00000040,
};

class RawEventTransferProcess : public IInputEventHandler {
public:
    RawEventTransferProcess() = default;
    ~RawEventTransferProcess() = default;

    void OnRawEvent(void *event, RawInputDeviceClass deviceType);

    // void SetNext(std::shared_ptr<IInputEventHandler> nextHandler) override;

    RawInputDeviceClass GetInputDeviceTypeByCapality(const DeviceInfo &devInfo) const;

#ifdef OHOS_BUILD_ENABLE_KEYBOARD
    virtual void HandleKeyEvent(const std::shared_ptr<KeyEvent> keyEvent) override;
#endif // OHOS_BUILD_ENABLE_KEYBOARD
#ifdef OHOS_BUILD_ENABLE_POINTER
    virtual void HandlePointerEvent(const std::shared_ptr<PointerEvent> pointerEvent) override;
#endif // OHOS_BUILD_ENABLE_POINTER
#ifdef OHOS_BUILD_ENABLE_TOUCH
    virtual void HandleTouchEvent(const std::shared_ptr<PointerEvent> pointerEvent) override;
#endif // OHOS_BUILD_ENABLE_TOUCH
#ifdef OHOS_BUILD_ENABLE_GAMEPAD
    virtual void HandleAxisEvent(const std::shared_ptr<AxisEvent> axisEvent) override;
#endif // OHOS_BUILD_ENABLE_GAMEPAD

    void RegisterRawEventInputMapper();
    void ClearDeviceCache(int32_t deviceId);

private:
    static RawInputDeviceClass CheckKeyboard(const DeviceInfo &devInfo, const std::string &devName);
    static RawInputDeviceClass CheckCursor(const DeviceInfo &devInfo, const std::string &devName);
    static RawInputDeviceClass CheckTouchPad(const DeviceInfo &devInfo, const std::string &devName);
    static RawInputDeviceClass CheckTouchMT(const DeviceInfo &devInfo, const std::string &devName);
    static RawInputDeviceClass CheckTouch(const DeviceInfo &devInfo, const std::string &devName);
    static RawInputDeviceClass CheckGamepad(const DeviceInfo &devInfo, const std::string &devName);
    static RawInputDeviceClass CheckJoystick(const DeviceInfo &devInfo, const std::string &devName);
    using MapperFactory = std::function<std::unique_ptr<InputMapper>()>;
    std::map<RawInputDeviceClass, MapperFactory> mapperFactories_;
    std::map<int32_t, std::unique_ptr<InputMapper>> deviceMappers_;
};
} // namespace MMI
} // namespace OHOS
#endif
