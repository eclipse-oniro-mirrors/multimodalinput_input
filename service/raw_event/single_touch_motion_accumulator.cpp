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

#include "single_touch_motion_accumulator.h"

#include <algorithm>
#include <array>
#include <linux/input-event-codes.h>
#include "raw_event_handler.h"

#undef MMI_LOG_TAG
#define MMI_LOG_TAG "HdfDeviceRawEventManager"

namespace OHOS {
namespace MMI {
SingleTouchMotionAccumulator::SingleTouchMotionAccumulator()
    : mAbsX(0), mAbsY(0), mAbsPressure(0), mAbsToolWidth(0), mAbsDistance(0), mAbsTiltX(0), mAbsTiltY(0)
{}

void SingleTouchMotionAccumulator::ClearAbsoluteAxes()
{
    mAbsX = 0;
    mAbsY = 0;
    mAbsPressure = 0;
    mAbsToolWidth = 0;
    mAbsDistance = 0;
    mAbsTiltX = 0;
    mAbsTiltY = 0;
}

void SingleTouchMotionAccumulator::Reset()
{
    ClearAbsoluteAxes();
}

void SingleTouchMotionAccumulator::Process(const RawEvent *rawEvent)
{
    if (rawEvent == nullptr) {
        return;
    }
    if (rawEvent->type != EV_ABS) {
        return;
    }
    UpdateAbsoluteAxis(rawEvent->code, rawEvent->value);
}

bool SingleTouchMotionAccumulator::UpdateAbsoluteAxis(int32_t code, int32_t value)
{
    struct AxisBinding {
        int32_t code;
        int32_t SingleTouchMotionAccumulator::*field;
    };

    static constexpr std::array<AxisBinding, 7> ABS_AXIS_BINDINGS {{
        { ABS_X, &SingleTouchMotionAccumulator::mAbsX },
        { ABS_Y, &SingleTouchMotionAccumulator::mAbsY },
        { ABS_PRESSURE, &SingleTouchMotionAccumulator::mAbsPressure },
        { ABS_TOOL_WIDTH, &SingleTouchMotionAccumulator::mAbsToolWidth },
        { ABS_DISTANCE, &SingleTouchMotionAccumulator::mAbsDistance },
        { ABS_TILT_X, &SingleTouchMotionAccumulator::mAbsTiltX },
        { ABS_TILT_Y, &SingleTouchMotionAccumulator::mAbsTiltY },
    }};

    auto iter = std::find_if(ABS_AXIS_BINDINGS.begin(), ABS_AXIS_BINDINGS.end(),
        [code](const AxisBinding &binding) {
            return binding.code == code;
        });
    if (iter == ABS_AXIS_BINDINGS.end()) {
        return false;
    }
    this->*(iter->field) = value;
    return true;
}
} // namespace MMI
} // namespace OHOS
