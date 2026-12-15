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


#ifndef JOYSTICK_INPUT_MAPPER_H
#define JOYSTICK_INPUT_MAPPER_H

#include "input_mapper.h"
#include <deque>
#include <unordered_map>
#include "key_event.h"
#include <cstdint>
#include "pointer_event.h"
#include "raw_gamepad_layout.h"
#include "mmi_log.h"
#undef MMI_LOG_TAG
#define MMI_LOG_TAG "JoystickInputMapper"

#include "v1_0/iinput_interfaces.h"

namespace OHOS {
namespace MMI {
class RawEventTransferProcess;
constexpr int32_t AXIS_THRESHOLD_DEFAULT = 5;
constexpr int32_t AXIS_THRESHOLD_PRECISION = 3;

class JoystickInputMapper : public InputMapper {
public:
    JoystickInputMapper() = default;
    ~JoystickInputMapper() override = default;

    struct AxisInfo {
        int32_t minimum = 0;
        int32_t maximum = 0;
        int32_t flat = 0;
    };

    struct JoystickState {
        std::unordered_map<uint16_t, int32_t> axisValues;
        std::unordered_map<uint16_t, RawGamepadLayout::AxisValues> normalizedAxes;
        bool axesActive { false };
        std::unordered_map<uint16_t, AxisInfo> axisInfo;

        std::unordered_map<uint16_t, bool> buttonStates;
        std::unordered_map<uint16_t, bool> buttonPrevStates;

        int32_t hatX = 0;
        int32_t hatY = 0;
        int32_t prevHatX = 0;
        int32_t prevHatY = 0;

        bool hasAxisChanged = false;
        bool hasButtonChanged = false;
        bool hasHatChanged = false;

        int64_t lastUpdateTime = 0;

        std::vector<uint16_t> supportedAxes;
        std::vector<uint16_t> supportedButtons;

        std::unordered_map<uint16_t, int32_t> axisActionState;
    };

    struct InputEventFrame {
        bool hasAxisEvent = false;
        uint16_t axisCode = 0;
        int32_t axisValue = 0;

        bool hasKeyEvent = false;
        uint16_t keyCode = 0;
        bool keyPressed = false;

        bool hasSynReport = false;
        bool hasSynCancel = false;

        int axisEventCount = 0;
        int keyEventCount = 0;
        int64_t frameStartTime = 0;
    };

    void OnRawEvent(void *event, int64_t time) override;
    void ClearDeviceCache(int32_t deviceId) override;
    std::shared_ptr<KeyEvent> OnJoystickKeyEvent(int64_t when, int64_t readtime);
    void Sync(int64_t when, int64_t readtime, void *event);

    void ResetInputFrame();
    void CollectInputEvent(void *event);

private:
    void CancelInputEvents(int32_t deviceId, int64_t time);
#ifdef OHOS_BUILD_ENABLE_POINTER
    void CancelAxisPointerEvent(int64_t time, const std::shared_ptr<RawEventTransferProcess> &handler);
#endif // OHOS_BUILD_ENABLE_POINTER
    struct ButtonChange {
        uint16_t code { 0 };
        bool pressed { false };
        bool repeat { false };
        int64_t time { 0 };
    };

    bool IsValidAxisEvent(uint16_t code);
    bool IsValidButtonEvent(uint16_t code);
    void UpdateButtonState(uint16_t code, int32_t value, int64_t time);
    void UpdateAxisState(uint16_t code, int32_t value);
    void StoreAxisState(uint16_t code, int32_t value, int32_t actionState);
    int64_t UpdateButtonDownTime(const ButtonChange &change, int64_t actionTime);

    int32_t MapButtonCodeToKeyCode(uint16_t buttonCode);

    bool HasActiveAxes() const;
    std::shared_ptr<PointerEvent> CreateAxisPointerEvent(int64_t readtime, int32_t pointerAction, bool isActive);
    void ProcessAxisEvents(int64_t readtime, std::shared_ptr<RawEventTransferProcess> rawEventTransferHandler);
#ifdef OHOS_BUILD_ENABLE_KEYBOARD
    void ProcessButtonEvents(int64_t when, int64_t readtime,
        std::shared_ptr<RawEventTransferProcess> rawEventTransferHandler);
#endif // OHOS_BUILD_ENABLE_KEYBOARD
    void ResetJoystickStateFlags(int64_t readtime);
    void UpdateHatPrevValues();

    JoystickState joystickState_;
    InputEventFrame inputEventFrame_;
    std::shared_ptr<PointerEvent> pointerEvent_;
    std::deque<ButtonChange> buttonChanges_;
    std::unordered_map<uint16_t, int64_t> buttonDownTimes_;
    RawGamepadLayout gamepadLayout_;

    int32_t deviceId_ { -1 };
    bool dropped_ { false };
    int64_t axisStartTime_ { 0 };
};
} // namespace MMI
} // namespace OHOS

#endif // JOYSTICK_INPUT_MAPPER_H
