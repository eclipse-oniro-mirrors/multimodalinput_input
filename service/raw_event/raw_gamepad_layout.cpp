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

#include "raw_gamepad_layout.h"
#include "raw_input_capability.h"

#include <algorithm>
#include <cmath>
#include <unordered_set>
#include <utility>
#include <linux/input.h>

#include "hdf_device_raw_event_manager.h"
#include "raw_event_handler.h"

namespace OHOS {
namespace MMI {
namespace {
const std::unordered_map<int32_t, int32_t> GAMEPAD_KEY_MAP {
    { BTN_DPAD_UP, KeyEvent::KEYCODE_DPAD_UP },
    { BTN_DPAD_DOWN, KeyEvent::KEYCODE_DPAD_DOWN },
    { BTN_DPAD_LEFT, KeyEvent::KEYCODE_DPAD_LEFT },
    { BTN_DPAD_RIGHT, KeyEvent::KEYCODE_DPAD_RIGHT },

    { KEY_UP, KeyEvent::KEYCODE_DPAD_UP },
    { KEY_DOWN, KeyEvent::KEYCODE_DPAD_DOWN },
    { KEY_LEFT, KeyEvent::KEYCODE_DPAD_LEFT },
    { KEY_RIGHT, KeyEvent::KEYCODE_DPAD_RIGHT },

    { BTN_TRIGGER_HAPPY1, KeyEvent::KEYCODE_DPAD_UP },
    { BTN_TRIGGER_HAPPY2, KeyEvent::KEYCODE_DPAD_DOWN },
    { BTN_TRIGGER_HAPPY3, KeyEvent::KEYCODE_DPAD_LEFT },
    { BTN_TRIGGER_HAPPY4, KeyEvent::KEYCODE_DPAD_RIGHT },

    { BTN_SOUTH, KeyEvent::KEYCODE_BUTTON_A },
    { BTN_EAST, KeyEvent::KEYCODE_BUTTON_B },
    { BTN_NORTH, KeyEvent::KEYCODE_BUTTON_X },
    { BTN_WEST, KeyEvent::KEYCODE_BUTTON_Y },

    { BTN_C, KeyEvent::KEYCODE_BUTTON_C },
    { BTN_Z, KeyEvent::KEYCODE_BUTTON_Z },
    { BTN_TL, KeyEvent::KEYCODE_BUTTON_L1 },
    { BTN_TR, KeyEvent::KEYCODE_BUTTON_R1 },
    { BTN_TL2, KeyEvent::KEYCODE_BUTTON_L2 },
    { BTN_TR2, KeyEvent::KEYCODE_BUTTON_R2 },
    { BTN_SELECT, KeyEvent::KEYCODE_BUTTON_SELECT },
    { BTN_START, KeyEvent::KEYCODE_BUTTON_START },
    { BTN_THUMBL, KeyEvent::KEYCODE_BUTTON_THUMBL },
    { BTN_THUMBR, KeyEvent::KEYCODE_BUTTON_THUMBR },
    { BTN_MODE, KeyEvent::KEYCODE_BUTTON_MODE },
    { KEY_CLEAR, KeyEvent::KEYCODE_CLEAR },
    { BTN_TRIGGER, KeyEvent::KEYCODE_BUTTON_TRIGGER },
    { BTN_THUMB, KeyEvent::KEYCODE_BUTTON_THUMB },
    { BTN_THUMB2, KeyEvent::KEYCODE_BUTTON_THUMB2 },
    { BTN_TOP, KeyEvent::KEYCODE_BUTTON_TOP },
    { BTN_TOP2, KeyEvent::KEYCODE_BUTTON_TOP2 },
    { BTN_PINKIE, KeyEvent::KEYCODE_BUTTON_PINKIE },
    { BTN_BASE, KeyEvent::KEYCODE_BUTTON_BASE1 },
    { BTN_BASE2, KeyEvent::KEYCODE_BUTTON_BASE2 },
    { BTN_BASE3, KeyEvent::KEYCODE_BUTTON_BASE3 },
    { BTN_BASE4, KeyEvent::KEYCODE_BUTTON_BASE4 },
    { BTN_BASE5, KeyEvent::KEYCODE_BUTTON_BASE5 },
    { BTN_BASE6, KeyEvent::KEYCODE_BUTTON_BASE6 },
    { BTN_0, KeyEvent::KEYCODE_BTN_0 },
    { BTN_1, KeyEvent::KEYCODE_BTN_1 },
    { BTN_2, KeyEvent::KEYCODE_BTN_2 },
    { BTN_3, KeyEvent::KEYCODE_BTN_3 },
    { BTN_4, KeyEvent::KEYCODE_BTN_4 },
    { BTN_5, KeyEvent::KEYCODE_BTN_5 },
    { BTN_6, KeyEvent::KEYCODE_BTN_6 },
    { BTN_7, KeyEvent::KEYCODE_BTN_7 },
    { BTN_8, KeyEvent::KEYCODE_BTN_8 },
    { BTN_9, KeyEvent::KEYCODE_BTN_9 },
};

PointerEvent::AxisType NativeHatAxis(int32_t code)
{
    switch (code) {
        case ABS_HAT0X:
            return PointerEvent::AXIS_TYPE_ABS_HAT0X;
        case ABS_HAT0Y:
            return PointerEvent::AXIS_TYPE_ABS_HAT0Y;
        case ABS_HAT1X:
            return PointerEvent::AXIS_TYPE_ABS_HAT1X;
        case ABS_HAT1Y:
            return PointerEvent::AXIS_TYPE_ABS_HAT1Y;
        case ABS_HAT2X:
            return PointerEvent::AXIS_TYPE_ABS_HAT2X;
        case ABS_HAT2Y:
            return PointerEvent::AXIS_TYPE_ABS_HAT2Y;
        case ABS_HAT3X:
            return PointerEvent::AXIS_TYPE_ABS_HAT3X;
        case ABS_HAT3Y:
            return PointerEvent::AXIS_TYPE_ABS_HAT3Y;
        default:
            return PointerEvent::AXIS_TYPE_UNKNOWN;
    }
}

PointerEvent::AxisType NativeAxis(int32_t code)
{
    switch (code) {
        case ABS_X:
            return PointerEvent::AXIS_TYPE_ABS_X;
        case ABS_Y:
            return PointerEvent::AXIS_TYPE_ABS_Y;
        case ABS_Z:
            return PointerEvent::AXIS_TYPE_ABS_Z;
        case ABS_RX:
            return PointerEvent::AXIS_TYPE_ABS_RX;
        case ABS_RY:
            return PointerEvent::AXIS_TYPE_ABS_RY;
        case ABS_RZ:
            return PointerEvent::AXIS_TYPE_ABS_RZ;
        case ABS_THROTTLE:
            return PointerEvent::AXIS_TYPE_ABS_THROTTLE;
        case ABS_RUDDER:
            return PointerEvent::AXIS_TYPE_ABS_RUDDER;
        case ABS_WHEEL:
            return PointerEvent::AXIS_TYPE_ABS_WHEEL;
        case ABS_GAS:
            return PointerEvent::AXIS_TYPE_ABS_GAS;
        case ABS_BRAKE:
            return PointerEvent::AXIS_TYPE_ABS_BRAKE;
        default:
            return NativeHatAxis(code);
    }
}

bool IsCentered(PointerEvent::AxisType axis)
{
    return axis != PointerEvent::AXIS_TYPE_ABS_GAS && axis != PointerEvent::AXIS_TYPE_ABS_BRAKE &&
        axis != PointerEvent::AXIS_TYPE_ABS_THROTTLE;
}

bool HasAxis(const DeviceInfo &info, int32_t code)
{
    return RawInputCapability::IsBitSet(info.abilitySet.absCode, code);
}

double ApplyFlat(double value, int32_t flat, double scale)
{
    constexpr double minFlatValue { 0.01 };
    constexpr double maxFlatValue { 0.1 };
    double threshold = std::clamp(static_cast<double>(std::max(flat, 0)) * scale, minFlatValue, maxFlatValue);
    return std::abs(value) < threshold ? 0.0 : value;
}

RawGamepadLayout::AxisValues NormalizeAxis(const JoystickLayoutMap::AxisInfo &mapping,
    const DimensionInfo &dimension, int32_t rawValue)
{
    if (dimension.max <= dimension.min) {
        return {};
    }
    int32_t flat = mapping.flatOverride_ > 0 ? mapping.flatOverride_ : dimension.flat;
    double value = std::clamp(static_cast<double>(rawValue), static_cast<double>(dimension.min),
        static_cast<double>(dimension.max));
    if (mapping.mode_ == JoystickLayoutMap::AxisMode::AXIS_MODE_SPLIT) {
        if (mapping.splitValue_ <= dimension.min || mapping.splitValue_ >= dimension.max ||
            mapping.highAxis_ == PointerEvent::AXIS_TYPE_UNKNOWN) {
            return {};
        }
        double lowScale = 1.0 / (static_cast<double>(mapping.splitValue_) - dimension.min);
        double highScale = 1.0 / (static_cast<double>(dimension.max) - mapping.splitValue_);
        double low = std::max(0.0, static_cast<double>(mapping.splitValue_) - value) * lowScale;
        double high = std::max(0.0, value - static_cast<double>(mapping.splitValue_)) * highScale;
        return RawGamepadLayout::AxisValues { { mapping.axis_, ApplyFlat(low, flat, lowScale) },
            { mapping.highAxis_, ApplyFlat(high, flat, highScale) } };
    }
    double range = static_cast<double>(dimension.max) - dimension.min;
    double position = mapping.mode_ == JoystickLayoutMap::AxisMode::AXIS_MODE_INVERT ?
        static_cast<double>(dimension.max) - value : value - static_cast<double>(dimension.min);
    double scale = (IsCentered(mapping.axis_) ? 2.0 : 1.0) / range;
    double normalized = position * scale - (IsCentered(mapping.axis_) ? 1.0 : 0.0);
    return RawGamepadLayout::AxisValues { { mapping.axis_, ApplyFlat(normalized, flat, scale) } };
}
} // namespace

std::shared_ptr<const RawGamepadLayout::CachedDevice> RawGamepadLayout::GetDevice(int32_t deviceId)
{
    auto epoch = HdfDeviceRawEventManager::GetInstance().GetTopologyEpoch();
    {
        std::lock_guard guard { mutex_ };
        auto found = devices_.find(deviceId);
        if (found != devices_.end() && found->second->topologyEpoch == epoch) {
            return found->second;
        }
    }
    DeviceInfo info;
    if (!RAW_EVENT_HANDLER->GetDeviceInfo(deviceId, info)) {
        ClearDeviceCache(deviceId);
        return nullptr;
    }
    // Metadata and layout I/O do not hold the cache lock used by input and removal.
    auto device = std::make_shared<CachedDevice>();
    device->topologyEpoch = epoch;
    device->info = std::move(info);
    const auto &identity = device->info.attrSet;
    device->layout = JoystickLayoutMap::Load({ identity.devName, identity.id.vendor,
        identity.id.product, identity.id.version });
    InitializeAxes(*device);
    std::lock_guard guard { mutex_ };
    if (epoch != HdfDeviceRawEventManager::GetInstance().GetTopologyEpoch()) {
        return nullptr;
    }
    auto found = devices_.find(deviceId);
    if (found != devices_.end() && found->second->topologyEpoch == epoch) {
        return found->second;
    }
    devices_.insert_or_assign(deviceId, device);
    return device;
}

void RawGamepadLayout::InitializeAxes(CachedDevice &device)
{
    std::unordered_set<int32_t> configuredAxes;
    for (int32_t code = 0; code < ABS_CNT; ++code) {
        if (device.layout == nullptr || !HasAxis(device.info, code)) {
            continue;
        }
        auto mapping = device.layout->MapAxis(code);
        if (!mapping) {
            continue;
        }
        device.axes.emplace(code, *mapping);
        configuredAxes.insert(mapping->axis_);
        if (mapping->mode_ == JoystickLayoutMap::AxisMode::AXIS_MODE_SPLIT) {
            configuredAxes.insert(mapping->highAxis_);
        }
    }
    for (int32_t code = 0; code < ABS_CNT; ++code) {
        auto axis = NativeAxis(code);
        if (!HasAxis(device.info, code) || device.axes.find(code) != device.axes.end() ||
            axis == PointerEvent::AXIS_TYPE_UNKNOWN || configuredAxes.find(axis) != configuredAxes.end()) {
            continue;
        }
        JoystickLayoutMap::AxisInfo mapping;
        mapping.axis_ = axis;
        device.axes.emplace(code, mapping);
    }
}

int32_t RawGamepadLayout::MapDefaultKey(int32_t rawCode)
{
    auto key = GAMEPAD_KEY_MAP.find(rawCode);
    return key != GAMEPAD_KEY_MAP.end() ? key->second : KeyEvent::KEYCODE_UNKNOWN;
}

RawGamepadLayout::AxisValues RawGamepadLayout::MapAxis(int32_t deviceId, int32_t rawCode, int32_t rawValue)
{
    if (rawCode < 0 || rawCode >= ABS_CNT) {
        return {};
    }
    const auto device = GetDevice(deviceId);
    if (device == nullptr || static_cast<size_t>(rawCode) >= device->info.attrSet.axisInfo.size()) {
        return {};
    }
    auto mapping = device->axes.find(rawCode);
    if (mapping == device->axes.end()) {
        return {};
    }
    return NormalizeAxis(mapping->second, device->info.attrSet.axisInfo[rawCode], rawValue);
}

std::optional<int32_t> RawGamepadLayout::MapKey(int32_t deviceId, int32_t rawCode)
{
    const auto device = GetDevice(deviceId);
    if (device == nullptr || device->layout == nullptr) {
        return std::nullopt;
    }
    auto key = device->layout->MapKey(rawCode);
    return key ? std::optional<int32_t>(key->keyCode_) : std::nullopt;
}

bool RawGamepadLayout::IsAxisActive(int32_t deviceId, int32_t rawCode, int32_t rawValue)
{
    auto values = MapAxis(deviceId, rawCode, rawValue);
    return std::any_of(values.Begin(), values.End(), [](const auto &axis) { return std::abs(axis.value) > 0.0; });
}

void RawGamepadLayout::ClearDeviceCache(int32_t deviceId)
{
    std::lock_guard guard { mutex_ };
    devices_.erase(deviceId);
}
} // namespace MMI
} // namespace OHOS
