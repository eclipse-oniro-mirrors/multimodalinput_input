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
#include "raw_event_transfer_process.h"
#include "bytrace_adapter.h"
#include "dfx_hisysevent.h"
#include "event_log_helper.h"
#include "event_statistic.h"
#include "input_device_manager.h"
#include "input_event_handler.h"
#include "key_auto_repeat.h"
#ifdef SHORTCUT_KEY_MANAGER_ENABLED
#include "key_shortcut_manager.h"
#endif // SHORTCUT_KEY_MANAGER_ENABLED
#include "mmi_log.h"
#include "raw_event_handler.h"
#include "device_event_lable.h"
#include "util.h"
#include "raw_input_capability.h"

#undef MMI_LOG_TAG
#define MMI_LOG_TAG "HdfDeviceRawEventManager"

namespace OHOS {
namespace MMI {
namespace {
constexpr int32_t INVALID_KEY_CODE{ -1 };
}


using RawInputCapability::IsBitSet;

inline bool HasAnyKey(const std::vector<uint64_t> &keyBits, const std::initializer_list<uint32_t> &keys)
{
    for (auto key : keys) {
        if (IsBitSet(keyBits, key)) {
            return true;
        }
    }
    return false;
}

inline bool HasAnyAbs(const std::vector<uint64_t> &absBits, const std::initializer_list<uint32_t> &axes)
{
    for (auto axis : axes) {
        if (IsBitSet(absBits, axis)) {
            return true;
        }
    }
    return false;
}
std::string ToLower(const std::string &str)
{
    std::string lowerStr = str;
    std::transform(lowerStr.begin(), lowerStr.end(), lowerStr.begin(), [](unsigned char c) { return std::tolower(c); });
    return lowerStr;
}
template <typename T> constexpr T BitwiseOr(T a, T b)
{
    return static_cast<T>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
}

std::string InputDeviceTypeToString(RawInputDeviceClass type)
{
    switch (type) {
        case RawInputDeviceClass::TOUCH_MT:
            return "触摸屏";
        case RawInputDeviceClass::TOUCHPAD:
            return "触摸板";
        case RawInputDeviceClass::KEYBOARD:
            return "键盘";
        case RawInputDeviceClass::CURSOR:
            return "鼠标";
        case RawInputDeviceClass::JOYSTICK:
            return "游戏手柄";
        default:
            return "未知设备";
    }
}

RawInputDeviceClass RawEventTransferProcess::GetInputDeviceTypeByCapality(const DeviceInfo &devInfo) const
{
    const auto &ability = devInfo.abilitySet;
    const auto &attr = devInfo.attrSet;
    const std::string devName = ToLower(attr.devName);
    MMI_HILOGD("GPD dev name is %{public}s, devIndex is %{public}u", devName.c_str(), devInfo.devIndex);

    RawInputDeviceClass devClass = CheckTouchPad(devInfo, devName);
    if (devClass != RawInputDeviceClass::DEVICE_UNKNOWN) {
        return devClass;
    }

    devClass = CheckTouchMT(devInfo, devName);
    if (devClass != RawInputDeviceClass::DEVICE_UNKNOWN) {
        return devClass;
    }

    devClass = CheckTouch(devInfo, devName);
    if (devClass != RawInputDeviceClass::DEVICE_UNKNOWN) {
        return devClass;
    }

    devClass = CheckGamepad(devInfo, devName);
    if (devClass != RawInputDeviceClass::DEVICE_UNKNOWN) {
        return devClass;
    }

    devClass = CheckJoystick(devInfo, devName);
    if (devClass != RawInputDeviceClass::DEVICE_UNKNOWN) {
        return devClass;
    }

    devClass = CheckCursor(devInfo, devName);
    if (devClass != RawInputDeviceClass::DEVICE_UNKNOWN) {
        return devClass;
    }

    devClass = CheckKeyboard(devInfo, devName);
    if (devClass != RawInputDeviceClass::DEVICE_UNKNOWN) {
        return devClass;
    }

    MMI_HILOGD("GPD Device %{public}s identified as DEVICE_UNKNOWN", devName.c_str());
    return RawInputDeviceClass::DEVICE_UNKNOWN;
}

RawInputDeviceClass RawEventTransferProcess::CheckKeyboard(const DeviceInfo &devInfo, const std::string &devName)
{
    const auto &ability = devInfo.abilitySet;
    bool hasEvKey = IsBitSet(ability.eventType, EV_KEY);
    bool hasBasicKey = IsBitSet(ability.keyCode, KEY_ENTER) || IsBitSet(ability.keyCode, KEY_0) ||
        IsBitSet(ability.keyCode, KEY_SPACE);
    if (hasEvKey && hasBasicKey) {
        return RawInputDeviceClass::KEYBOARD;
    }
    return RawInputDeviceClass::DEVICE_UNKNOWN;
}

RawInputDeviceClass RawEventTransferProcess::CheckCursor(const DeviceInfo &devInfo, const std::string &devName)
{
    const auto &ability = devInfo.abilitySet;
    bool hasEvRel = IsBitSet(ability.eventType, EV_REL);
    bool hasRelXy = IsBitSet(ability.relCode, REL_X) && IsBitSet(ability.relCode, REL_Y);
    bool hasMouseKey = IsBitSet(ability.keyCode, BTN_LEFT);
    if (hasEvRel && hasRelXy && hasMouseKey) {
        return RawInputDeviceClass::CURSOR;
    }
    return RawInputDeviceClass::DEVICE_UNKNOWN;
}

RawInputDeviceClass RawEventTransferProcess::CheckTouchPad(const DeviceInfo &devInfo, const std::string &devName)
{
    const auto &ability = devInfo.abilitySet;
    bool hasEvAbs = IsBitSet(ability.eventType, EV_ABS);
    bool hasBtnTouch = IsBitSet(ability.keyCode, BTN_TOUCH);
    bool hasAbsXy = IsBitSet(ability.absCode, ABS_X) && IsBitSet(ability.absCode, ABS_Y);
    bool isCursor = CheckCursor(devInfo, devName) != RawInputDeviceClass::DEVICE_UNKNOWN;
    if (hasEvAbs && hasBtnTouch && hasAbsXy && isCursor) {
        return RawInputDeviceClass::TOUCHPAD;
    }
    return RawInputDeviceClass::DEVICE_UNKNOWN;
}

RawInputDeviceClass RawEventTransferProcess::CheckTouchMT(const DeviceInfo &devInfo, const std::string &devName)
{
    const auto &ability = devInfo.abilitySet;
    bool hasEvAbs = IsBitSet(ability.eventType, EV_ABS);
    bool hasEvRel = IsBitSet(ability.eventType, EV_REL);
    bool hasBtnTouch = IsBitSet(ability.keyCode, BTN_TOUCH);
    bool hasAbsMt = IsBitSet(ability.absCode, ABS_MT_POSITION_X) && IsBitSet(ability.absCode, ABS_MT_POSITION_Y);
    if (hasEvAbs && !hasEvRel && hasBtnTouch && hasAbsMt) {
        return BitwiseOr(RawInputDeviceClass::TOUCH, RawInputDeviceClass::TOUCH_MT);
    }
    return RawInputDeviceClass::DEVICE_UNKNOWN;
}

RawInputDeviceClass RawEventTransferProcess::CheckTouch(const DeviceInfo &devInfo, const std::string &devName)
{
    const auto &ability = devInfo.abilitySet;
    bool hasEvAbs = IsBitSet(ability.eventType, EV_ABS);
    bool hasEvRel = IsBitSet(ability.eventType, EV_REL);
    bool hasBtnTouch = IsBitSet(ability.keyCode, BTN_TOUCH);
    bool hasAbsXy = IsBitSet(ability.absCode, ABS_X) && IsBitSet(ability.absCode, ABS_Y);
    if (hasEvAbs && !hasEvRel && hasBtnTouch && hasAbsXy) {
        return RawInputDeviceClass::TOUCH;
    }
    return RawInputDeviceClass::DEVICE_UNKNOWN;
}

RawInputDeviceClass RawEventTransferProcess::CheckGamepad(const DeviceInfo &devInfo, const std::string &devName)
{
    const auto &ability = devInfo.abilitySet;
    bool hasEvKey = IsBitSet(ability.eventType, EV_KEY);
    bool hasBasicKey = IsBitSet(ability.keyCode, KEY_ENTER) || IsBitSet(ability.keyCode, KEY_0) ||
        IsBitSet(ability.keyCode, KEY_SPACE);
    bool hasEvAbs = IsBitSet(ability.eventType, EV_ABS);
    bool hasJoyKey = HasAnyKey(ability.keyCode, { BTN_A, BTN_B, BTN_X, BTN_Y, BTN_TL, BTN_TR, BTN_TL2, BTN_TR2,
        BTN_SELECT, BTN_START, BTN_MODE, BTN_SOUTH, BTN_EAST, BTN_NORTH, BTN_WEST });
    bool hasJoyAbsBasic = HasAnyAbs(ability.absCode, { ABS_X, ABS_Y, ABS_RX, ABS_RY, ABS_HAT0X, ABS_HAT0Y });
    if ((hasEvKey && hasBasicKey && hasJoyKey) || (hasEvKey && hasJoyKey && hasEvAbs && hasJoyAbsBasic)) {
        return RawInputDeviceClass::GAMEPAD;
    }
    return RawInputDeviceClass::DEVICE_UNKNOWN;
}

RawInputDeviceClass RawEventTransferProcess::CheckJoystick(const DeviceInfo &devInfo, const std::string &devName)
{
    const auto &ability = devInfo.abilitySet;
    bool hasEvAbs = IsBitSet(ability.eventType, EV_ABS);
    bool hasJoyAbs = HasAnyAbs(ability.absCode, { ABS_RX, ABS_RY });
    if (hasEvAbs && hasJoyAbs) {
        return RawInputDeviceClass::JOYSTICK;
    }
    return RawInputDeviceClass::DEVICE_UNKNOWN;
}

void RawEventTransferProcess::RegisterRawEventInputMapper()
{
#ifdef OHOS_BUILD_ENABLE_TOUCH
    mapperFactories_[RawInputDeviceClass::TOUCH] = [] { return std::make_unique<SingleTouchInputMapper>(); };
    mapperFactories_[BitwiseOr(RawInputDeviceClass::TOUCH, RawInputDeviceClass::TOUCH_MT)] =
        [] { return std::make_unique<MultiTouchInputMapper>(); };
#endif // OHOS_BUILD_ENABLE_TOUCH
#ifdef OHOS_BUILD_ENABLE_POINTER
    mapperFactories_[RawInputDeviceClass::CURSOR] = [] { return std::make_unique<MouseInputMapper>(); };
    mapperFactories_[RawInputDeviceClass::TOUCHPAD] = [] { return std::make_unique<TouchPadMapper>(); };
#endif // OHOS_BUILD_ENABLE_POINTER
#ifdef OHOS_BUILD_ENABLE_GAMEPAD
    mapperFactories_[RawInputDeviceClass::GAMEPAD] = [] { return std::make_unique<GamepadInputMapper>(); };
    mapperFactories_[RawInputDeviceClass::JOYSTICK] = [] { return std::make_unique<JoystickInputMapper>(); };
#endif // OHOS_BUILD_ENABLE_GAMEPAD
#ifdef OHOS_BUILD_ENABLE_KEYBOARD
    mapperFactories_[RawInputDeviceClass::KEYBOARD] = [] { return std::make_unique<KeyboardInputMapper>(); };
#endif // OHOS_BUILD_ENABLE_KEYBOARD
}

#ifdef OHOS_BUILD_ENABLE_KEYBOARD
void RawEventTransferProcess::HandleKeyEvent(const std::shared_ptr<KeyEvent> keyEvent)
{
    if (nextHandler_ != nullptr && keyEvent != nullptr &&
        RAW_EVENT_HANDLER->IsDeviceMapped(keyEvent->GetDeviceId())) {
        nextHandler_->HandleKeyEvent(keyEvent);
    }
}

#endif // OHOS_BUILD_ENABLE_KEYBOARD

#ifdef OHOS_BUILD_ENABLE_POINTER
void RawEventTransferProcess::HandlePointerEvent(const std::shared_ptr<PointerEvent> pointerEvent)
{
    if (nextHandler_ != nullptr && pointerEvent != nullptr &&
        RAW_EVENT_HANDLER->IsDeviceMapped(pointerEvent->GetDeviceId())) {
        nextHandler_->HandlePointerEvent(pointerEvent);
    }
}

#endif // OHOS_BUILD_ENABLE_POINTER

#ifdef OHOS_BUILD_ENABLE_TOUCH
void RawEventTransferProcess::HandleTouchEvent(const std::shared_ptr<PointerEvent> pointerEvent)
{
    if (nextHandler_ != nullptr && pointerEvent != nullptr &&
        RAW_EVENT_HANDLER->IsDeviceMapped(pointerEvent->GetDeviceId())) {
        nextHandler_->HandleTouchEvent(pointerEvent);
    }
}

#endif // OHOS_BUILD_ENABLE_TOUCH

#ifdef OHOS_BUILD_ENABLE_GAMEPAD
void RawEventTransferProcess::HandleAxisEvent(const std::shared_ptr<AxisEvent> axisEvent)
{
    CHKPV(nextHandler_);
    DfxHisysevent::GetDispStartTime();
    CHKPV(axisEvent);
    if (!RAW_EVENT_HANDLER->IsDeviceMapped(axisEvent->GetDeviceId())) {
        return;
    }
    nextHandler_->HandleAxisEvent(axisEvent);
    DfxHisysevent::CalcGamepadAxisDispTimes();
    DfxHisysevent::ReportGamepadAxisDispTimes();
}

#endif // OHOS_BUILD_ENABLE_GAMEPAD

void RawEventTransferProcess::OnRawEvent(void *event, RawInputDeviceClass deviceType)
{
    auto *rawEvent = static_cast<HdfRawInputEvent *>(event);
    if (rawEvent == nullptr) {
        return;
    }
    auto factory = mapperFactories_.find(deviceType);
    if (factory == mapperFactories_.end()) {
        return;
    }
    auto &mapper = deviceMappers_[rawEvent->deviceId];
    if (mapper == nullptr) {
        mapper = factory->second();
    }
    int64_t now = rawEvent->readTime > 0 ? rawEvent->readTime : GetSysClockTime();
    mapper->OnRawEvent(event, now);
}

void RawEventTransferProcess::ClearDeviceCache(int32_t deviceId)
{
    auto it = deviceMappers_.find(deviceId);
    if (it != deviceMappers_.end()) {
        it->second->ClearDeviceCache(deviceId);
        deviceMappers_.erase(it);
    }
}

} // namespace MMI
} // namespace OHOS
