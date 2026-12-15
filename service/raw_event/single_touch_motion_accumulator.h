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

#ifndef SINGLE_TOUCH_MOTION_ACCUMULATOR_H
#define SINGLE_TOUCH_MOTION_ACCUMULATOR_H
#include <cstdint>

namespace OHOS {
namespace MMI {
struct RawEvent;

class SingleTouchMotionAccumulator {
public:
    SingleTouchMotionAccumulator();

    void Process(const RawEvent *rawEvent);
    void Reset();

    inline int32_t GetAbsoluteX() const
    {
        return mAbsX;
    }
    inline int32_t GetAbsoluteY() const
    {
        return mAbsY;
    }
    inline int32_t GetAbsolutePressure() const
    {
        return mAbsPressure;
    }
    inline int32_t GetAbsoluteToolWidth() const
    {
        return mAbsToolWidth;
    }
    inline int32_t GetAbsoluteDistance() const
    {
        return mAbsDistance;
    }
    inline int32_t GetAbsoluteTiltX() const
    {
        return mAbsTiltX;
    }
    inline int32_t GetAbsoluteTiltY() const
    {
        return mAbsTiltY;
    }

private:
    int32_t mAbsX;
    int32_t mAbsY;
    int32_t mAbsPressure;
    int32_t mAbsToolWidth;
    int32_t mAbsDistance;
    int32_t mAbsTiltX;
    int32_t mAbsTiltY;

    void ClearAbsoluteAxes();
    bool UpdateAbsoluteAxis(int32_t code, int32_t value);
};
} // namespace MMI
} // namespace OHOS
#endif
