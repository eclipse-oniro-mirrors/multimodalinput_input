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

#ifndef RAW_GAMEPAD_LAYOUT_H
#define RAW_GAMEPAD_LAYOUT_H

#include <array>
#include <cstdint>
#include <initializer_list>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <vector>

#include "joystick_layout_map.h"
#include "v1_0/iinput_interfaces.h"

namespace OHOS {
namespace MMI {
class RawGamepadLayout final {
public:
    struct AxisValue {
        PointerEvent::AxisType axis { PointerEvent::AXIS_TYPE_UNKNOWN };
        double value { 0.0 };
    };

    // An evdev axis maps to at most two logical axes (split trigger layout).
    class AxisValues {
    public:
        AxisValues() = default;
        explicit AxisValues(std::initializer_list<AxisValue> values)
        {
            for (const auto &value : values) {
                if (count_ == values_.size()) {
                    break;
                }
                values_[count_++] = value;
            }
        }
        bool Empty() const { return count_ == 0; }
        size_t Size() const { return count_; }
        const AxisValue *Begin() const { return values_.data(); }
        const AxisValue *End() const { return Begin() + count_; }
        const AxisValue &operator[](size_t index) const { return values_[index]; }

    private:
        static constexpr size_t maxAxisCount { 2 };
        std::array<AxisValue, maxAxisCount> values_ {};
        size_t count_ { 0 };
    };

    static int32_t MapDefaultKey(int32_t rawCode);
    AxisValues MapAxis(int32_t deviceId, int32_t rawCode, int32_t rawValue);
    std::optional<int32_t> MapKey(int32_t deviceId, int32_t rawCode);
    bool IsAxisActive(int32_t deviceId, int32_t rawCode, int32_t rawValue);
    void ClearDeviceCache(int32_t deviceId);

private:
    struct CachedDevice {
        uint64_t topologyEpoch { 0 };
        OHOS::HDI::Input::V1_0::DeviceInfo info;
        std::shared_ptr<JoystickLayoutMap> layout;
        std::unordered_map<int32_t, JoystickLayoutMap::AxisInfo> axes;
    };

    std::shared_ptr<const CachedDevice> GetDevice(int32_t deviceId);
    static void InitializeAxes(CachedDevice &device);

    std::mutex mutex_;
    std::unordered_map<int32_t, std::shared_ptr<const CachedDevice>> devices_;
};
} // namespace MMI
} // namespace OHOS
#endif // RAW_GAMEPAD_LAYOUT_H
