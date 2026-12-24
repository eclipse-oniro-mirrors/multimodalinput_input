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


#include "joystick_input_mapper.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <linux/input-event-codes.h>

#include "hdf_device_raw_event_manager.h"
#include "raw_event_handler.h"
#include "raw_gamepad_event.h"

#undef MMI_LOG_TAG
#define MMI_LOG_TAG "JoystickInputMapper"

namespace OHOS {
namespace MMI {
void JoystickInputMapper::OnRawEvent(void *event, int64_t time)
{
    if (event == nullptr) {
        MMI_HILOGE("OnRawEvent: event is nullptr");
        return;
    }

    auto *inputEvent = static_cast<HdfRawInputEvent *>(event);
    if (inputEvent->type == EV_SYN && inputEvent->code == SYN_DROPPED) {
        CancelInputEvents(inputEvent->deviceId, time);
        dropped_ = true;
        return;
    }
    if (dropped_) {
        if (inputEvent->type == EV_SYN && inputEvent->code == SYN_REPORT) {
            dropped_ = false;
        }
        return;
    }

    // Store deviceId for later use
    deviceId_ = inputEvent->deviceId;

    RawEvent rawEvent{};
    rawEvent.deviceId = inputEvent->deviceId;
    rawEvent.code = inputEvent->code;
    rawEvent.type = inputEvent->type;
    rawEvent.value = inputEvent->value;
    rawEvent.when = time;
    rawEvent.readTime = time;

    if (inputEvent->type == EV_SYN && inputEvent->code == SYN_REPORT) {
        if (inputEventFrame_.hasAxisEvent || inputEventFrame_.hasKeyEvent) {
            Sync(rawEvent.when, rawEvent.readTime, &rawEvent);
            ResetInputFrame();
        }
    } else {
        CollectInputEvent(&rawEvent);
    }
}

void JoystickInputMapper::CancelInputEvents(int32_t deviceId, int64_t time)
{
    if (deviceId != deviceId_) {
        return;
    }
    auto handler = RAW_EVENT_HANDLER->GetRawEventTransProcess();
    if (handler != nullptr) {
#ifdef OHOS_BUILD_ENABLE_KEYBOARD
        buttonChanges_.clear();
        for (const auto &entry : std::as_const(buttonDownTimes_)) {
            buttonChanges_.push_back({ entry.first, false, false, time });
        }
        while (!buttonChanges_.empty()) {
            auto key = OnJoystickKeyEvent(time, time);
            if (key != nullptr) {
                handler->HandleKeyEvent(key);
            }
        }
#endif // OHOS_BUILD_ENABLE_KEYBOARD
#ifdef OHOS_BUILD_ENABLE_POINTER
        CancelAxisPointerEvent(time, handler);
#endif // OHOS_BUILD_ENABLE_POINTER
    }
    ClearDeviceCache(deviceId);
}

#ifdef OHOS_BUILD_ENABLE_POINTER
void JoystickInputMapper::CancelAxisPointerEvent(int64_t time,
    const std::shared_ptr<RawEventTransferProcess> &handler)
{
    if (!joystickState_.axesActive) {
        return;
    }
    auto pointer = CreateAxisPointerEvent(time, PointerEvent::POINTER_ACTION_CANCEL, false);
    if (pointer == nullptr) {
        return;
    }
    for (const auto &entry : std::as_const(joystickState_.normalizedAxes)) {
        for (const auto *axis = entry.second.Begin(); axis != entry.second.End(); ++axis) {
            pointer->SetAxisValue(axis->axis, 0.0);
        }
    }
    handler->HandlePointerEvent(pointer);
}
#endif // OHOS_BUILD_ENABLE_POINTER

void JoystickInputMapper::ClearDeviceCache(int32_t deviceId)
{
    gamepadLayout_.ClearDeviceCache(deviceId);
    if (deviceId != deviceId_) {
        return;
    }
    joystickState_ = {};
    inputEventFrame_ = {};
    buttonChanges_.clear();
    buttonDownTimes_.clear();
    pointerEvent_.reset();
    axisStartTime_ = 0;
    dropped_ = false;
}

std::shared_ptr<KeyEvent> JoystickInputMapper::OnJoystickKeyEvent(int64_t when, int64_t readtime)
{
    if (buttonChanges_.empty()) {
        return nullptr;
    }
    ButtonChange change = buttonChanges_.front();
    buttonChanges_.pop_front();
    joystickState_.buttonPrevStates[change.code] = change.pressed;
    int32_t mappedKeyCode = MapButtonCodeToKeyCode(change.code);
    if (mappedKeyCode == KeyEvent::KEYCODE_UNKNOWN) {
        return nullptr;
    }

    auto keyEvent = KeyEvent::Create();
    if (keyEvent == nullptr) {
        MMI_HILOGE("Failed to create KeyEvent");
        return nullptr;
    }
    int64_t actionTime = change.time;
    if (actionTime <= 0) {
        actionTime = when > 0 ? when : readtime;
    }
    if (actionTime <= 0) {
        actionTime = GetSysClockTime();
    }
    int64_t downTime = UpdateButtonDownTime(change, actionTime);

    SetRawGamepadKeyData(*keyEvent,
        { deviceId_, mappedKeyCode, actionTime, downTime, change.pressed, change.repeat });
    return keyEvent;
}

int64_t JoystickInputMapper::UpdateButtonDownTime(const ButtonChange &change, int64_t actionTime)
{
    int64_t downTime = actionTime;
    auto down = std::as_const(buttonDownTimes_).find(change.code);
    if (down != buttonDownTimes_.end()) {
        downTime = down->second;
        if (!change.pressed) {
            buttonDownTimes_.erase(down);
        }
    } else if (change.pressed) {
        buttonDownTimes_[change.code] = actionTime;
    }

    return downTime;
}

int32_t JoystickInputMapper::MapButtonCodeToKeyCode(uint16_t buttonCode)
{
    auto configuredKey = gamepadLayout_.MapKey(deviceId_, buttonCode);
    return configuredKey ? *configuredKey : RawGamepadLayout::MapDefaultKey(buttonCode);
}

void JoystickInputMapper::UpdateHatPrevValues()
{
    joystickState_.prevHatX = joystickState_.hatX;
    joystickState_.prevHatY = joystickState_.hatY;
}

void JoystickInputMapper::Sync(int64_t when, int64_t readtime, void *event)
{
    if (!joystickState_.hasAxisChanged && !joystickState_.hasButtonChanged && !joystickState_.hasHatChanged) {
        return;
    }

    auto rawEventTransferHandler = RAW_EVENT_HANDLER->GetRawEventTransProcess();
    if (rawEventTransferHandler == nullptr) {
        MMI_HILOGE("rawEventTransferHandler is null");
        return;
    }

    ProcessAxisEvents(readtime, rawEventTransferHandler);
#ifdef OHOS_BUILD_ENABLE_KEYBOARD
    ProcessButtonEvents(when, readtime, rawEventTransferHandler);
#else
    buttonChanges_.clear();
#endif // OHOS_BUILD_ENABLE_KEYBOARD
    ResetJoystickStateFlags(readtime);
}

void JoystickInputMapper::ProcessAxisEvents(int64_t readtime,
    std::shared_ptr<RawEventTransferProcess> rawEventTransferHandler)
{
    bool hasRealChange = joystickState_.hasAxisChanged || joystickState_.hasHatChanged;
    if (!hasRealChange) {
        return;
    }

    bool wasActive = joystickState_.axesActive;
    bool isActive = HasActiveAxes();
    int32_t pointerAction = PointerEvent::POINTER_ACTION_AXIS_UPDATE;
    if (!wasActive && isActive) {
        pointerAction = PointerEvent::POINTER_ACTION_AXIS_BEGIN;
        axisStartTime_ = readtime;
    } else if (wasActive && !isActive) {
        pointerAction = PointerEvent::POINTER_ACTION_AXIS_END;
    }

#ifdef OHOS_BUILD_ENABLE_POINTER
    auto pointerEvent = CreateAxisPointerEvent(readtime, pointerAction, isActive);
    if (pointerEvent != nullptr) {
        for (const auto &entry : std::as_const(joystickState_.normalizedAxes)) {
            for (const auto *axis = entry.second.Begin(); axis != entry.second.End(); ++axis) {
                pointerEvent->SetAxisValue(axis->axis, axis->value);
            }
        }

        rawEventTransferHandler->HandlePointerEvent(pointerEvent);
    } else {
        MMI_HILOGE("Failed to create PointerEvent");
    }
#endif // OHOS_BUILD_ENABLE_POINTER

    joystickState_.axesActive = isActive;
    if (!isActive) {
        axisStartTime_ = 0;
    }

    if (joystickState_.hasHatChanged) {
        UpdateHatPrevValues();
    }
}

bool JoystickInputMapper::HasActiveAxes() const
{
    for (const auto &entry : std::as_const(joystickState_.normalizedAxes)) {
        for (const auto *axis = entry.second.Begin(); axis != entry.second.End(); ++axis) {
            if (std::abs(axis->value) > 0.0) {
                return true;
            }
        }
    }
    return false;
}

std::shared_ptr<PointerEvent> JoystickInputMapper::CreateAxisPointerEvent(int64_t readtime,
    int32_t pointerAction, bool isActive)
{
    if (pointerEvent_ == nullptr) {
        pointerEvent_ = PointerEvent::Create();
    } else {
        pointerEvent_->Reset();
        pointerEvent_->RemoveAllPointerItems();
    }
    if (pointerEvent_ == nullptr) {
        return nullptr;
    }
    pointerEvent_->SetPointerAction(pointerAction);
    pointerEvent_->SetAction(pointerAction);
    pointerEvent_->SetActionStartTime(axisStartTime_);
    pointerEvent_->SetDeviceId(deviceId_);
    pointerEvent_->SetSourceType(PointerEvent::SOURCE_TYPE_JOYSTICK);
    pointerEvent_->SetActionTime(readtime != 0 ? readtime : GetSysClockTime());

    PointerEvent::PointerItem pointerItem;
    SetRawGamepadPointerItem(pointerItem, deviceId_, pointerEvent_->GetActionStartTime(), isActive);
    pointerEvent_->AddPointerItem(pointerItem);
    pointerEvent_->SetPointerId(0);
    pointerEvent_->UpdateId();
    return pointerEvent_;
}

#ifdef OHOS_BUILD_ENABLE_KEYBOARD
void JoystickInputMapper::ProcessButtonEvents(int64_t when, int64_t readtime,
    std::shared_ptr<RawEventTransferProcess> rawEventTransferHandler)
{
    if (!joystickState_.hasButtonChanged) {
        return;
    }

    while (!buttonChanges_.empty()) {
        std::shared_ptr<KeyEvent> keyEvent = OnJoystickKeyEvent(when, readtime);
        if (keyEvent != nullptr) {
            rawEventTransferHandler->HandleKeyEvent(keyEvent);
        }
    }
}
#endif // OHOS_BUILD_ENABLE_KEYBOARD

void JoystickInputMapper::ResetJoystickStateFlags(int64_t readtime)
{
    joystickState_.hasAxisChanged = false;
    joystickState_.hasButtonChanged = false;
    joystickState_.hasHatChanged = false;
    joystickState_.lastUpdateTime = readtime;
}

void JoystickInputMapper::CollectInputEvent(void *event)
{
    RawEvent *rawEvent = (RawEvent *)event;
    if (rawEvent == nullptr) {
        return;
    }

    if (inputEventFrame_.frameStartTime == 0) {
        inputEventFrame_.frameStartTime = GetSysClockTime();
    }

    if (rawEvent->type == EV_SYN && rawEvent->code == SYN_REPORT) {
        inputEventFrame_.hasSynReport = true;
        return;
    }

    switch (rawEvent->type) {
        case EV_KEY:
            if (IsValidButtonEvent(rawEvent->code)) {
                inputEventFrame_.hasKeyEvent = true;
                inputEventFrame_.keyCode = rawEvent->code;
                inputEventFrame_.keyPressed = (rawEvent->value != 0);
                inputEventFrame_.keyEventCount++;
                UpdateButtonState(rawEvent->code, rawEvent->value, rawEvent->when);
            }
            break;
        case EV_ABS:
            if ((rawEvent->code == ABS_HAT0X || rawEvent->code == ABS_HAT0Y) && rawEvent->value == 0) {
                if ((rawEvent->code == ABS_HAT0X && joystickState_.hatX == 0) ||
                    (rawEvent->code == ABS_HAT0Y && joystickState_.hatY == 0)) {
                    MMI_HILOGD("HAT event filtered");
                    return;
                }
            }

            if (IsValidAxisEvent(rawEvent->code) || rawEvent->code == ABS_HAT0X || rawEvent->code == ABS_HAT0Y) {
                inputEventFrame_.hasAxisEvent = true;
                inputEventFrame_.axisCode = rawEvent->code;
                inputEventFrame_.axisValue = rawEvent->value;
                inputEventFrame_.axisEventCount++;

                UpdateAxisState(rawEvent->code, rawEvent->value);
            }
            break;
        default:
            MMI_HILOGD("event ignored");
            return;
    }
}

void JoystickInputMapper::UpdateAxisState(uint16_t code, int32_t value)
{
    if (!IsValidAxisEvent(code) && code != ABS_HAT0X && code != ABS_HAT0Y) {
        MMI_HILOGD("invalid axis");
        return;
    }

    auto it = joystickState_.axisValues.find(code);
    if (it != joystickState_.axisValues.end() && it->second == value) {
        MMI_HILOGD("no change");
        return;
    }

    bool hasPreviousValue = it != joystickState_.axisValues.end();
    const auto normalized = gamepadLayout_.MapAxis(deviceId_, code, value);
    if (normalized.Empty()) {
        return;
    }
    auto isActiveValue = [](const auto &axis) { return std::abs(axis.value) > 0.0; };
    auto previous = joystickState_.normalizedAxes.find(code);
    bool wasActive = previous != joystickState_.normalizedAxes.end() &&
        std::any_of(previous->second.Begin(), previous->second.End(), isActiveValue);
    bool isActive = std::any_of(normalized.Begin(), normalized.End(), isActiveValue);
    int32_t actionState = AxisEvent::AXIS_ACTION_UPDATE;
    if (!wasActive && isActive) {
        actionState = AxisEvent::AXIS_ACTION_START;
    } else if (wasActive && !isActive) {
        actionState = AxisEvent::AXIS_ACTION_END;
    }

    int32_t oldValue = hasPreviousValue ? it->second : 0;
    int32_t threshold = AXIS_THRESHOLD_DEFAULT;
    if (code == ABS_RX || code == ABS_RY) {
        threshold = AXIS_THRESHOLD_PRECISION;
    }

    bool isHat = code >= ABS_HAT0X && code <= ABS_HAT3Y;
    int64_t difference = std::abs(static_cast<int64_t>(value) - oldValue);
    if (hasPreviousValue && !isHat && wasActive == isActive && difference < threshold) {
        return;
    }
    joystickState_.normalizedAxes[code] = normalized;
    StoreAxisState(code, value, actionState);
}

void JoystickInputMapper::StoreAxisState(uint16_t code, int32_t value, int32_t actionState)
{
    joystickState_.axisValues[code] = value;
    joystickState_.axisActionState[code] = actionState;
    if (code == ABS_HAT0X) {
        joystickState_.hatX = value;
        joystickState_.hasHatChanged = true;
    } else if (code == ABS_HAT0Y) {
        joystickState_.hatY = value;
        joystickState_.hasHatChanged = true;
    } else {
        joystickState_.hasAxisChanged = true;
    }
}

void JoystickInputMapper::UpdateButtonState(uint16_t code, int32_t value, int64_t time)
{
    constexpr int32_t repeatValue { 2 };
    if (value < 0 || value > repeatValue) {
        return;
    }
    bool pressed = value != 0;
    bool repeat = value == repeatValue;
    auto previous = joystickState_.buttonStates.find(code);
    bool wasPressed = previous != joystickState_.buttonStates.end() && previous->second;
    if (wasPressed == pressed && !repeat) {
        return;
    }
    joystickState_.buttonStates[code] = pressed;
    buttonChanges_.push_back({ code, pressed, repeat, time });
    joystickState_.hasButtonChanged = true;
}

void JoystickInputMapper::ResetInputFrame()
{
    inputEventFrame_.hasAxisEvent = false;
    inputEventFrame_.axisCode = 0;
    inputEventFrame_.axisValue = 0;
    inputEventFrame_.hasKeyEvent = false;
    inputEventFrame_.keyCode = 0;
    inputEventFrame_.keyPressed = false;
    inputEventFrame_.hasSynReport = false;
    inputEventFrame_.hasSynCancel = false;
    inputEventFrame_.axisEventCount = 0;
    inputEventFrame_.keyEventCount = 0;
    inputEventFrame_.frameStartTime = 0;
    joystickState_.hasAxisChanged = false;
    joystickState_.hasButtonChanged = false;
    joystickState_.hasHatChanged = false;

    joystickState_.axisActionState.clear();
}

bool JoystickInputMapper::IsValidAxisEvent(uint16_t code)
{
    bool isValid = (code >= ABS_X && code <= ABS_MAX) && (code != ABS_HAT0X && code != ABS_HAT0Y);
    return isValid;
}

bool JoystickInputMapper::IsValidButtonEvent(uint16_t code)
{
    if (gamepadLayout_.MapKey(deviceId_, code)) {
        return true;
    }
    return RawGamepadLayout::MapDefaultKey(code) != KeyEvent::KEYCODE_UNKNOWN;
}
} // namespace MMI
} // namespace OHOS
