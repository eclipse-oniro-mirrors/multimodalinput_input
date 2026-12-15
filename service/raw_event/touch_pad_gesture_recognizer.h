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

#ifndef TOUCHPAD_GESTURE_RECOGNIZER_H
#define TOUCHPAD_GESTURE_RECOGNIZER_H

#include <cstddef>
#include <vector>
#include "touch_pad_motion_accumulator.h"

namespace OHOS {
namespace MMI {
enum TouchPadEventType {
    TOUCHPAD_DOWN,
    TOUCHPAD_UP,
    TOUCHPAD_MOTION,
    GESTURE_SWIPE_BEGIN,
    GESTURE_SWIPE_UPDATE,
    GESTURE_SWIPE_END,
    GESTURE_PINCH_BEGIN,
    GESTURE_PINCH_UPDATE,
    GESTURE_PINCH_END
};

struct TouchPadEvent {
    TouchPadEventType type = {};
    int32_t fingerCount = 0;
    int32_t x = 0;
    int32_t y = 0;
    double scale = 1.0;
    double angleDelta = 0.0;
};

class TouchPadGestureRecognizer {
public:
    static constexpr size_t maxFingerCount = 5;
    static constexpr size_t pinchFingerCount = 2;
    const std::vector<TouchPadEvent> &Update(const TouchPadMotionAccumulator &acc);
    void Reset();

private:
    struct TouchPoint {
        int32_t x = 0;
        int32_t y = 0;
        int32_t id = -1;
    };
    void CollectPoints(const TouchPadMotionAccumulator &acc);
    bool HasSameContacts() const;
    void EndGesture();
    void BeginGesture();
    void UpdateGesture();
    static double Distance(const TouchPoint &a, const TouchPoint &b);
    static double Angle(const TouchPoint &a, const TouchPoint &b);
    static TouchPadEvent MakeEvent(TouchPadEventType type, const std::vector<TouchPoint> &points);
    std::vector<TouchPoint> currentPoints_;
    std::vector<TouchPoint> lastPoints_;
    std::vector<TouchPadEvent> events_;
    double initialDistance_{ 0.0 };
    double lastAngle_{ 0.0 };
};
} // namespace MMI
} // namespace OHOS
#endif // TOUCHPAD_GESTURE_RECOGNIZER_H
