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

#include "linux/input.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include "raw_event_handler.h"
#include "hdf_device_raw_event_manager.h"
#include "mmi_log.h"
#include "gamepad_input_mapper.h"
#include "raw_input_capability.h"
#include "raw_gamepad_event.h"

namespace OHOS {
namespace MMI {
struct KeyEventContext {
    int32_t keyCode;
    int32_t keyAction;
    int64_t time;
    int64_t downTime;
    bool repeat;
    bool pressed;
};

struct KeyActionResult {
    int32_t keyAction;
    bool pressed;
    bool repeat;
};

const int32_t KEY_VALUE_MIN = 0;
const int32_t KEY_VALUE_MAX = 2;
const int32_t KEY_CODE_MIN = 0;
const int32_t HAT_CENTER_VALUE = 128;
const int32_t HAT_VALUE_MAX = 1;
const int32_t HAT_VALUE_MIN = -1;
const int32_t HAT_VALUE_DEF = 0;
constexpr uint32_t DEVICEID_SHIFT = std::numeric_limits<uint32_t>::digits;
constexpr uint64_t CODE_MASK = std::numeric_limits<uint32_t>::max();
const int32_t KEY_VALUE_UP = 0;
const int32_t KEY_VALUE_DOWN = 1;

namespace {
constexpr int64_t MakeDeviceCodeKey(int32_t deviceId, int32_t code)
{
    uint64_t devicePart = static_cast<uint64_t>(static_cast<uint32_t>(deviceId)) << DEVICEID_SHIFT;
    uint64_t codePart = static_cast<uint64_t>(static_cast<uint32_t>(code)) & CODE_MASK;
    return static_cast<int64_t>(devicePart | codePart);
}

static_assert(MakeDeviceCodeKey(0x12345678, 0x1234) == 0x1234567800001234LL);
static_assert(MakeDeviceCodeKey(1, -1) == 0x1FFFFFFFFLL);

bool IsKeyForDevice(int64_t key, int32_t deviceId)
{
    return (static_cast<uint64_t>(key) >> DEVICEID_SHIFT) == static_cast<uint32_t>(deviceId);
}

int32_t NormalizeHatValue(int32_t value)
{
    if (value == HAT_VALUE_DEF) {
        return HAT_VALUE_DEF;
    }
    if (value > HAT_VALUE_MAX || value < HAT_VALUE_MIN) {
        if (value == HAT_CENTER_VALUE) {
            return HAT_VALUE_DEF;
        }
        return (value > HAT_CENTER_VALUE) ? HAT_VALUE_MAX : HAT_VALUE_MIN;
    }
    return (value > HAT_VALUE_DEF) ? HAT_VALUE_MAX : HAT_VALUE_MIN;
}

} // namespace

void GamepadInputMapper::OnRawEvent(void *event, int64_t time)
{
    if (event == nullptr) {
        return;
    }
    auto *inputEvent = static_cast<HdfRawInputEvent *>(event);
    if (inputEvent->type == EV_SYN && inputEvent->code == SYN_DROPPED) {
        CancelInputEvents(inputEvent->deviceId, time);
        std::lock_guard<std::mutex> guard(stateMutex_);
        droppedDevices_.insert(inputEvent->deviceId);
        return;
    }
    {
        std::lock_guard<std::mutex> guard(stateMutex_);
        auto dropped = droppedDevices_.find(inputEvent->deviceId);
        if (dropped != droppedDevices_.end()) {
            if (inputEvent->type == EV_SYN && inputEvent->code == SYN_REPORT) {
                droppedDevices_.erase(dropped);
            }
            return;
        }
    }

    if (inputEvent->type == EV_SYN && inputEvent->code == SYN_REPORT) {
#ifdef OHOS_BUILD_ENABLE_GAMEPAD
        FlushAxisSnapshotToPointerEvent(inputEvent->deviceId, time);
#endif
        // OHOS_BUILD_ENABLE_GAMEPAD
        return;
    }

    ComsumeEvent(event, time);
}

void GamepadInputMapper::CancelInputEvents(int32_t deviceId, int64_t time)
{
    auto handler = RAW_EVENT_HANDLER->GetRawEventTransProcess();
    if (handler != nullptr) {
#ifdef OHOS_BUILD_ENABLE_KEYBOARD
        CancelKeyEvents(deviceId, time, handler);
#endif // OHOS_BUILD_ENABLE_KEYBOARD
#ifdef OHOS_BUILD_ENABLE_GAMEPAD
        CancelAxisEvents(deviceId, time, handler);
#endif // OHOS_BUILD_ENABLE_GAMEPAD
    }
    ClearDeviceCache(deviceId);
}

#ifdef OHOS_BUILD_ENABLE_KEYBOARD
void GamepadInputMapper::CancelKeyEvents(int32_t deviceId, int64_t time,
    const std::shared_ptr<RawEventTransferProcess> &handler)
{
    std::vector<std::pair<int32_t, int64_t>> pressedKeys;
    {
        std::lock_guard<std::mutex> guard(stateMutex_);
        for (const auto &entry : std::as_const(keyDownTimes_)) {
            if (IsKeyForDevice(entry.first, deviceId)) {
                pressedKeys.emplace_back(
                    static_cast<int32_t>(static_cast<uint64_t>(entry.first) & CODE_MASK), entry.second);
            }
        }
    }
    for (const auto &[keyCode, downTime] : std::as_const(pressedKeys)) {
        auto key = KeyEvent::Create();
        if (key == nullptr) {
            continue;
        }
        SetRawGamepadKeyData(*key, { deviceId, keyCode, time, downTime, false, false });
        handler->HandleKeyEvent(key);
    }
}
#endif // OHOS_BUILD_ENABLE_KEYBOARD

#ifdef OHOS_BUILD_ENABLE_GAMEPAD
void GamepadInputMapper::CancelAxisEvents(int32_t deviceId, int64_t time,
    const std::shared_ptr<RawEventTransferProcess> &handler)
{
    std::vector<int32_t> activeCodes;

    {
        std::lock_guard<std::mutex> guard(stateMutex_);
        for (const auto &entry : std::as_const(activeAxes_)) {
            if (entry.second && IsKeyForDevice(entry.first, deviceId)) {
                activeCodes.push_back(static_cast<int32_t>(static_cast<uint64_t>(entry.first) & CODE_MASK));
            }
        }
    }
    for (int32_t code : std::as_const(activeCodes)) {
        auto axis = AxisEvent::Create();
        if (axis == nullptr) {
            continue;
        }
        axis->SetAxisAction(AxisEvent::AXIS_ACTION_CANCEL);
        axis->SetAxisType(code);
        axis->SetAxisValue(0);
        axis->SetAction(AxisEvent::AXIS_ACTION_CANCEL);
        axis->SetActionTime(time);
        axis->SetDeviceId(deviceId);
        axis->SetSourceType(InputEvent::SOURCE_TYPE_JOYSTICK);
        axis->UpdateId();
        handler->HandleAxisEvent(axis);
    }
#ifdef OHOS_BUILD_ENABLE_POINTER
    CancelAxisPointerEvent(deviceId, time, handler);
#endif // OHOS_BUILD_ENABLE_POINTER
}

#ifdef OHOS_BUILD_ENABLE_POINTER
void GamepadInputMapper::CancelAxisPointerEvent(int32_t deviceId, int64_t time,
    const std::shared_ptr<RawEventTransferProcess> &handler)
{
    AxisSnapshotState frame;
    {
        std::lock_guard<std::mutex> guard(stateMutex_);
        auto snapshot = axisSnapshots_.find(deviceId);
        if (snapshot == axisSnapshots_.end()) {
            return;
        }
        frame = snapshot->second;
    }
    if (frame.active && PrepareAxisPointerEvent()) {
        frame.axisValues.fill(0.0);
        SetPointerEventAttr(PointerEvent::POINTER_ACTION_CANCEL, frame, time, frame.actionStartTime, deviceId);
        PointerEvent::PointerItem item;
        SetPointerEventItemAttr(item, false, frame.actionStartTime, deviceId);
        pointerEvent_->AddPointerItem(item);
        pointerEvent_->UpdateId();
        handler->HandlePointerEvent(pointerEvent_);
    }
}
#endif // OHOS_BUILD_ENABLE_POINTER
#endif // OHOS_BUILD_ENABLE_GAMEPAD

void GamepadInputMapper::ClearDeviceCache(int32_t deviceId)
{
    {
        std::lock_guard<std::mutex> guard(dpadKeyCacheMutex_);
        dpadKeyCache_.erase(deviceId);
    }
    {
        std::lock_guard<std::mutex> guard(stateMutex_);
        hatStates_.erase(deviceId);
        for (auto it = keyDownTimes_.begin(); it != keyDownTimes_.end();) {
            if (IsKeyForDevice(it->first, deviceId)) {
                it = keyDownTimes_.erase(it);
            } else {
                ++it;
            }
        }
        for (auto it = activeAxes_.begin(); it != activeAxes_.end();) {
            if (IsKeyForDevice(it->first, deviceId)) {
                it = activeAxes_.erase(it);
            } else {
                ++it;
            }
        }
        for (auto it = axisStartTimes_.begin(); it != axisStartTimes_.end();) {
            if (IsKeyForDevice(it->first, deviceId)) {
                it = axisStartTimes_.erase(it);
            } else {
                ++it;
            }
        }
        for (auto it = axisFilterStates_.begin(); it != axisFilterStates_.end();) {
            if (IsKeyForDevice(it->first, deviceId)) {
                it = axisFilterStates_.erase(it);
            } else {
                ++it;
            }
        }
        axisSnapshots_.erase(deviceId);
        droppedDevices_.erase(deviceId);
    }
    layout_.ClearDeviceCache(deviceId);
}

bool GamepadInputMapper::HasDpadKeyDevice(int32_t deviceId)
{
    {
        std::lock_guard<std::mutex> guard(dpadKeyCacheMutex_);
        auto it = dpadKeyCache_.find(deviceId);
        if (it != dpadKeyCache_.end()) {
            return it->second.hasDpadKey;
        }
    }
    DeviceInfo devInfo;
    bool ok = RAW_EVENT_HANDLER->GetDeviceInfo(deviceId, devInfo);
    if (!ok) {
        std::lock_guard<std::mutex> guard(dpadKeyCacheMutex_);
        dpadKeyCache_.erase(deviceId);
        return false;
    }
    const auto &keys = devInfo.abilitySet.keyCode;
    bool hasDpadKey = RawInputCapability::IsBitSet(keys, BTN_DPAD_UP) ||
        RawInputCapability::IsBitSet(keys, BTN_DPAD_DOWN) ||
        RawInputCapability::IsBitSet(keys, BTN_DPAD_LEFT) ||
        RawInputCapability::IsBitSet(keys, BTN_DPAD_RIGHT) ||
        RawInputCapability::IsBitSet(keys, KEY_UP) ||
        RawInputCapability::IsBitSet(keys, KEY_DOWN) ||
        RawInputCapability::IsBitSet(keys, KEY_LEFT) ||
        RawInputCapability::IsBitSet(keys, KEY_RIGHT) ||
        RawInputCapability::IsBitSet(keys, BTN_TRIGGER_HAPPY1) ||
        RawInputCapability::IsBitSet(keys, BTN_TRIGGER_HAPPY2) ||
        RawInputCapability::IsBitSet(keys, BTN_TRIGGER_HAPPY3) ||
        RawInputCapability::IsBitSet(keys, BTN_TRIGGER_HAPPY4);

    {
        std::lock_guard<std::mutex> guard(dpadKeyCacheMutex_);
        dpadKeyCache_[deviceId] = { hasDpadKey, devInfo.attrSet.devName };
    }
    return hasDpadKey;
}
#ifdef OHOS_BUILD_ENABLE_GAMEPAD
void PopulateAxisEvent(const std::shared_ptr<AxisEvent> &axisEvent, int32_t axisAction, int32_t axisType,
    int32_t axisValue, int64_t time, int64_t startTime, int32_t deviceId)
{
    if (axisEvent == nullptr) {
        return;
    }
    axisEvent->SetAxisAction(axisAction);
    axisEvent->SetAxisType(axisType);
    axisEvent->SetAxisValue(axisValue);
    axisEvent->SetAction(axisAction);
    axisEvent->SetActionTime(time);
    axisEvent->SetActionStartTime(startTime);
    axisEvent->SetDeviceId(deviceId);
    axisEvent->SetSourceType(InputEvent::SOURCE_TYPE_JOYSTICK);
    axisEvent->UpdateId();
}
bool GamepadInputMapper::CreateOrResetAxisEvent()
{
    if (axisEvent_ == nullptr) {
        axisEvent_ = AxisEvent::Create();
    } else {
        axisEvent_->Reset();
    }
    return axisEvent_ != nullptr;
}

std::shared_ptr<AxisEvent> GamepadInputMapper::CreateAxisEvent(const HdfRawInputEvent &inputEvent, int64_t time,
    const RawGamepadLayout::AxisValues &values)
{
    if (!CreateOrResetAxisEvent()) {
        return nullptr;
    }
    int32_t axisType = inputEvent.code;
    int32_t axisValue = inputEvent.value;
    int64_t axisKey = MakeDeviceCodeKey(inputEvent.deviceId, axisType);

    int32_t axisAction = AxisEvent::AXIS_ACTION_UPDATE;
    int64_t startTime = time;
    {
        std::lock_guard<std::mutex> guard(stateMutex_);
        auto itVal = activeAxes_.find(axisKey);
        bool prevActive = itVal != activeAxes_.end() && itVal->second;
        bool currActive = std::any_of(values.Begin(), values.End(),
            [](const auto &axis) { return std::abs(axis.value) > 0.0; });
        if (!prevActive && currActive) {
            axisAction = AxisEvent::AXIS_ACTION_START;
            axisStartTimes_[axisKey] = time;
        } else if (prevActive && !currActive) {
            axisAction = AxisEvent::AXIS_ACTION_END;
        }
        activeAxes_[axisKey] = currActive;

        auto itStart = axisStartTimes_.find(axisKey);
        if (itStart != axisStartTimes_.end()) {
            startTime = itStart->second;
            if (axisAction == AxisEvent::AXIS_ACTION_END) {
                axisStartTimes_.erase(itStart);
            }
        }
    }

    PopulateAxisEvent(axisEvent_, axisAction, axisType, axisValue, time, startTime, inputEvent.deviceId);
    return axisEvent_;
}

void GamepadInputMapper::UpdateAxisSnapshot(int32_t deviceId, const RawGamepadLayout::AxisValues &values)
{
    std::lock_guard<std::mutex> guard(stateMutex_);
    auto &snapshot = axisSnapshots_[deviceId];
    for (const auto *value = values.Begin(); value != values.End(); ++value) {
        auto axis = static_cast<size_t>(value->axis);
        if (axis >= snapshot.axisValues.size()) {
            continue;
        }
        snapshot.axisValues[axis] = value->value;
        snapshot.present.set(axis);
    }
    snapshot.dirty = true;
}

void GamepadInputMapper::SetPointerEventAttr(int32_t pointerAction,
    const AxisSnapshotState &snapshot, int64_t time, int64_t actionStartTime, int32_t deviceId)
{
    if (pointerEvent_ == nullptr) {
        return;
    }
    pointerEvent_->SetPointerAction(pointerAction);
    for (size_t axis = 0; axis < snapshot.axisValues.size(); ++axis) {
        if (snapshot.present.test(axis)) {
            pointerEvent_->SetAxisValue(static_cast<PointerEvent::AxisType>(axis), snapshot.axisValues[axis]);
        }
    }
    pointerEvent_->SetAction(pointerAction);
    pointerEvent_->SetActionTime(time);
    pointerEvent_->SetActionStartTime(actionStartTime);
    pointerEvent_->SetDeviceId(deviceId);
    pointerEvent_->SetSourceType(PointerEvent::SOURCE_TYPE_JOYSTICK);
    pointerEvent_->SetPointerId(0);
}

void GamepadInputMapper::SetPointerEventItemAttr(PointerEvent::PointerItem &item, bool active,
    int64_t actionStartTime, int32_t deviceId)
{
    SetRawGamepadPointerItem(item, deviceId, actionStartTime, active);
}

#ifdef OHOS_BUILD_ENABLE_POINTER
bool GamepadInputMapper::PrepareAxisPointerEvent()
{
    if (pointerEvent_ == nullptr) {
        pointerEvent_ = PointerEvent::Create();
        return pointerEvent_ != nullptr;
    }
    pointerEvent_->Reset();
    pointerEvent_->RemoveAllPointerItems();
    return true;
}
#endif // OHOS_BUILD_ENABLE_POINTER

void GamepadInputMapper::FlushAxisSnapshotToPointerEvent(int32_t deviceId, int64_t time)
{
#ifdef OHOS_BUILD_ENABLE_POINTER
    AxisSnapshotState frame;
    int32_t pointerAction = PointerEvent::POINTER_ACTION_AXIS_UPDATE;
    int64_t actionStartTime = 0;
    bool active = false;
    {
        std::lock_guard<std::mutex> guard(stateMutex_);
        auto it = axisSnapshots_.find(deviceId);
        if (it == axisSnapshots_.end() || !it->second.dirty) {
            return;
        }
        auto &snapshot = it->second;
        active = std::any_of(snapshot.axisValues.cbegin(), snapshot.axisValues.cend(),
            [](double value) { return std::abs(value) > 0.0; });
        if (!snapshot.active && active) {
            pointerAction = PointerEvent::POINTER_ACTION_AXIS_BEGIN;
            snapshot.actionStartTime = time;
        } else if (snapshot.active && !active) {
            pointerAction = PointerEvent::POINTER_ACTION_AXIS_END;
        }
        actionStartTime = snapshot.actionStartTime;
        frame = snapshot;
        snapshot.active = active;
        snapshot.dirty = false;
        if (!active) {
            snapshot.actionStartTime = 0;
        }
    }
    auto rawEventTranssferHandler = RAW_EVENT_HANDLER->GetRawEventTransProcess();
    if (rawEventTranssferHandler == nullptr) {
        return;
    }
    if (!PrepareAxisPointerEvent()) {
        return;
    }
    SetPointerEventAttr(pointerAction, frame, time, actionStartTime, deviceId);
    PointerEvent::PointerItem item;
    SetPointerEventItemAttr(item, active, actionStartTime, deviceId);

    pointerEvent_->AddPointerItem(item);
    pointerEvent_->UpdateId();
    rawEventTranssferHandler->HandlePointerEvent(pointerEvent_);
#else
    (void)deviceId;
    (void)time;
#endif
    // OHOS_BUILD_ENABLE_POINTER
}

// Suppress identical samples only; a small change can release a trigger or center a stick.
bool GamepadInputMapper::FilterAnalogAxisEvent(HdfRawInputEvent *inputEvent)
{
    if (inputEvent == nullptr) {
        return false;
    }
    int64_t axisKey = MakeDeviceCodeKey(inputEvent->deviceId, inputEvent->code);
    std::lock_guard<std::mutex> guard(stateMutex_);
    auto it = axisFilterStates_.find(axisKey);
    if (it != axisFilterStates_.end() && inputEvent->value == it->second.lastValue) {
        return true;
    }
    axisFilterStates_[axisKey] = AxisFilterState{ inputEvent->value };
    return false;
}

void GamepadInputMapper::HandleEVAbsEvent(HdfRawInputEvent *inputEvent, int64_t time,
    const std::shared_ptr<RawEventTransferProcess> &rawEventTranssferHandler)
{
    if (inputEvent->type != EV_ABS || FilterAnalogAxisEvent(inputEvent)) {
        return;
    }
#ifdef OHOS_BUILD_ENABLE_KEYBOARD
    if (HandleHatDpadEvent(inputEvent, time, rawEventTranssferHandler)) {
        return;
    }
#endif // OHOS_BUILD_ENABLE_KEYBOARD
    const auto values = layout_.MapAxis(inputEvent->deviceId, inputEvent->code, inputEvent->value);
    if (values.Empty()) {
        return;
    }
    auto axisEvent = CreateAxisEvent(*inputEvent, time, values);
    if (axisEvent == nullptr) {
        return;
    }
    rawEventTranssferHandler->HandleAxisEvent(axisEvent);
    UpdateAxisSnapshot(inputEvent->deviceId, values);
}

#endif
// OHOS_BUILD_ENABLE_GAMEPAD

#ifdef OHOS_BUILD_ENABLE_KEYBOARD
void GamepadInputMapper::HandleEVKeyEvent(HdfRawInputEvent *inputEvent, int64_t time,
    std::shared_ptr<RawEventTransferProcess> rawEventTranssferHandler)
{
    auto keyEvent = CreateKeyEvent(inputEvent, time);
    if (keyEvent != nullptr) {
        rawEventTranssferHandler->HandleKeyEvent(keyEvent);
    }
}

bool CheckBeforeCreateKeyEvent(HdfRawInputEvent *inputEvent)
{
    MMI_HILOGD("GPD GamepadInputMapper CreateKeyEvent called");
    if (inputEvent == nullptr) {
        return false;
    }
    if (inputEvent->type != EV_KEY) {
        MMI_HILOGW("GPD GamepadInputMapper CreateKeyEvent: unsupported event type %{public}d", inputEvent->type);
        return false;
    }

    if (inputEvent->value < KEY_VALUE_MIN || inputEvent->value > KEY_VALUE_MAX) {
        return false;
    }

    if (inputEvent->code < KEY_CODE_MIN) {
        return false;
    }
    return true;
}

void PopulateKeyEventFromInput(const std::shared_ptr<KeyEvent> &keyEvent, const HdfRawInputEvent &inputEvent,
    const KeyEventContext &ctx)
{
    if (keyEvent == nullptr) {
        return;
    }

    SetRawGamepadKeyData(*keyEvent,
        { inputEvent.deviceId, ctx.keyCode, ctx.time, ctx.downTime, ctx.pressed, ctx.repeat });
}

KeyActionResult ResolveKeyAction(int32_t value)
{
    KeyActionResult result;
    if (value == KEY_VALUE_UP) {
        result.keyAction = KeyEvent::KEY_ACTION_UP;
        result.pressed = false;
        result.repeat = false;
    } else if (value == KEY_VALUE_DOWN) {
        result.keyAction = KeyEvent::KEY_ACTION_DOWN;
        result.pressed = true;
        result.repeat = false;
    } else {
        result.keyAction = KeyEvent::KEY_ACTION_DOWN;
        result.pressed = true;
        result.repeat = true;
    }

    return result;
}

std::shared_ptr<KeyEvent> GamepadInputMapper::CreateKeyEvent(void *event, int64_t time)
{
    auto *inputEvent = static_cast<HdfRawInputEvent *>(event);
    if (!CheckBeforeCreateKeyEvent(inputEvent)) {
        return nullptr;
    }

    int32_t keyCode = MapGamepadCodeToKeyCode(inputEvent->deviceId, inputEvent->code);
    if (keyCode == KeyEvent::KEYCODE_UNKNOWN) {
        return nullptr;
    }

    if (keyEvent_ == nullptr) {
        keyEvent_ = KeyEvent::Create();
        if (keyEvent_ == nullptr) {
            return nullptr;
        }
    } else {
        keyEvent_->Reset();
    }
    auto res = ResolveKeyAction(inputEvent->value);
    int32_t keyAction = res.keyAction;
    bool pressed = res.pressed;
    bool repeat = res.repeat;
    int64_t downTime = time;
    int64_t keyDownKey = MakeDeviceCodeKey(inputEvent->deviceId, keyCode);
    std::lock_guard<std::mutex> guard(stateMutex_);
    auto it = keyDownTimes_.find(keyDownKey);
    if (keyAction == KeyEvent::KEY_ACTION_DOWN && it == keyDownTimes_.end()) {
        keyDownTimes_[keyDownKey] = time;
        downTime = time;
    } else if (it != keyDownTimes_.end()) {
        downTime = it->second;
        if (keyAction == KeyEvent::KEY_ACTION_UP) {
            keyDownTimes_.erase(it);
        }
    }
    KeyEventContext ctx{ keyCode, keyAction, time, downTime, repeat, pressed };
    PopulateKeyEventFromInput(keyEvent_, *inputEvent, ctx);
    return keyEvent_;
}

inline int32_t GetHatDpadKeyCode(int32_t axisCode, int32_t value)
{
    if (axisCode == ABS_HAT0X) {
        return (value < 0) ? BTN_DPAD_LEFT : BTN_DPAD_RIGHT;
    }
    return (value < 0) ? BTN_DPAD_UP : BTN_DPAD_DOWN;
}

void GamepadInputMapper::DispatchHatDpadKeyEvent(HdfRawInputEvent *inputEvent, int32_t keyCode, int32_t value,
    int64_t time, std::shared_ptr<RawEventTransferProcess> rawEventTranssferHandler)
{
    HdfRawInputEvent keyEvent{ inputEvent->deviceId, EV_KEY, keyCode, value };
    auto keyEventPtr = CreateKeyEvent(&keyEvent, time);
    if (keyEventPtr != nullptr) {
        rawEventTranssferHandler->HandleKeyEvent(keyEventPtr);
    }
}

bool GamepadInputMapper::HandleHatDpadEvent(HdfRawInputEvent *inputEvent, int64_t time,
    std::shared_ptr<RawEventTransferProcess> rawEventTranssferHandler)
{
    if (inputEvent->code != ABS_HAT0X && inputEvent->code != ABS_HAT0Y) {
        return false;
    }
    if (HasDpadKeyDevice(inputEvent->deviceId)) {
        return true;
    }

    int32_t prevHatX = 0;
    int32_t prevHatY = 0;
    {
        std::lock_guard<std::mutex> guard(stateMutex_);
        auto &hatState = hatStates_[inputEvent->deviceId];
        prevHatX = hatState.x;
        prevHatY = hatState.y;
    }

    const int32_t normalized = NormalizeHatValue(inputEvent->value);
    const bool isHatX = (inputEvent->code == ABS_HAT0X);
    const int32_t prevHatValue = isHatX ? prevHatX : prevHatY;
    if (normalized == prevHatValue) {
        return true;
    }

    if (prevHatValue != 0) {
        DispatchHatDpadKeyEvent(inputEvent, GetHatDpadKeyCode(inputEvent->code, prevHatValue), 0, time,
            rawEventTranssferHandler);
    }
    if (normalized != 0) {
        DispatchHatDpadKeyEvent(inputEvent, GetHatDpadKeyCode(inputEvent->code, normalized), 1, time,
            rawEventTranssferHandler);
    }

    std::lock_guard<std::mutex> guard(stateMutex_);
    auto &hatState = hatStates_[inputEvent->deviceId];
    if (isHatX) {
        hatState.x = normalized;
    } else {
        hatState.y = normalized;
    }
    return true;
}
#endif

void GamepadInputMapper::ComsumeEvent(void *event, int64_t time)
{
    if (event == nullptr) {
        MMI_HILOGE("GPD GamepadInputMapper ComsumeEvent: event is null");
        return;
    }
    auto *inputEvent = static_cast<HdfRawInputEvent *>(event);
    auto rawEventTranssferHandler = RAW_EVENT_HANDLER->GetRawEventTransProcess();
    if (rawEventTranssferHandler == nullptr) {
        return;
    }
    switch (inputEvent->type) {
        case EV_MSC:
            MMI_HILOGD("GPD GamepadInputMapper ComsumeEvent: received SCAN event, ignoring");
            return;
        case EV_KEY:
#ifdef OHOS_BUILD_ENABLE_KEYBOARD
            HandleEVKeyEvent(inputEvent, time, rawEventTranssferHandler);
#else
            MMI_HILOGE("GPD GamepadInputMapper ComsumeEvent: keyboard support disabled");
#endif
            return;
        default:
            break;
    }

    if (inputEvent->type == EV_ABS || inputEvent->type == EV_REL) {
#ifdef OHOS_BUILD_ENABLE_GAMEPAD
        HandleEVAbsEvent(inputEvent, time, rawEventTranssferHandler);
#else
        MMI_HILOGW("GPD GamepadInputMapper ComsumeEvent: gamepad axis support disabled");
#endif
        return;
    }
    MMI_HILOGW("GPD GamepadInputMapper ComsumeEvent: unsupported input type %{public}d", inputEvent->type);
}

int32_t GamepadInputMapper::MapGamepadCodeToKeyCode(int32_t deviceId, int32_t code)
{
    auto mapped = layout_.MapKey(deviceId, code);
    if (mapped) {
        return *mapped;
    }
    return RawGamepadLayout::MapDefaultKey(code);
}
} // namespace MMI
} // namespace OHOS
