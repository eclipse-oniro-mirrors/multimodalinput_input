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
#include "mouse_motion_accumulator.h"

#include <algorithm>
#include <limits>
#include <linux/input-event-codes.h>
#include "mouse_button_mapping.h"
#include "raw_event_handler.h"

namespace OHOS {
namespace MMI {
namespace {
int32_t AddDelta(int32_t current, int32_t delta)
{
    int64_t sum = static_cast<int64_t>(current) + delta;
    return static_cast<int32_t>(std::clamp(sum, static_cast<int64_t>(std::numeric_limits<int32_t>::min()),
        static_cast<int64_t>(std::numeric_limits<int32_t>::max())));
}
} // namespace

void MouseInputMotionAccumulator::Process(const RawEvent *rawEvent)
{
    if (rawEvent == nullptr) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (rawEvent->type == EV_REL) {
        switch (rawEvent->code) {
            case REL_X:
                frame_.relX = AddDelta(frame_.relX, rawEvent->value);
                break;
            case REL_Y:
                frame_.relY = AddDelta(frame_.relY, rawEvent->value);
                break;
            case REL_WHEEL:
                frame_.wheel += rawEvent->value;
                break;
            case REL_HWHEEL:
                frame_.hWheel += rawEvent->value;
                break;
            case REL_WHEEL_HI_RES:
                highResWheel_ = AddDelta(highResWheel_, rawEvent->value);
                hasHighResWheel_ = true;
                break;
            case REL_HWHEEL_HI_RES:
                highResHWheel_ = AddDelta(highResHWheel_, rawEvent->value);
                hasHighResHWheel_ = true;
                break;
            default:
                break;
        }
    } else if (rawEvent->type == EV_KEY) {
        int32_t buttonId = MapMouseButton(rawEvent->code);
        if (buttonId == PointerEvent::BUTTON_NONE) {
            return;
        }
        if (rawEvent->value == 1) {
            frame_.pressedButtons.insert(buttonId);
        } else if (rawEvent->value == 0) {
            frame_.pressedButtons.erase(buttonId);
        }
    }
}

void MouseInputMotionAccumulator::Reset()
{
    std::lock_guard<std::mutex> lock(mutex_);
    frame_ = {};
    highResWheel_ = 0;
    highResHWheel_ = 0;
    hasHighResWheel_ = false;
    hasHighResHWheel_ = false;
}

MouseInputMotionAccumulator::Frame MouseInputMotionAccumulator::TakeFrame()
{
    constexpr double wheelUnitsPerDetent = 120.0;
    std::lock_guard<std::mutex> lock(mutex_);
    Frame result = frame_;
    if (hasHighResWheel_) {
        result.wheel = highResWheel_ / wheelUnitsPerDetent;
    }
    if (hasHighResHWheel_) {
        result.hWheel = highResHWheel_ / wheelUnitsPerDetent;
    }
    frame_.relX = 0;
    frame_.relY = 0;
    frame_.wheel = 0;
    frame_.hWheel = 0;
    highResWheel_ = 0;
    highResHWheel_ = 0;
    hasHighResWheel_ = false;
    hasHighResHWheel_ = false;
    return result;
}
} // namespace MMI
} // namespace OHOS
