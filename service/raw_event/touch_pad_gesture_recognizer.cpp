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

#include "touch_pad_gesture_recognizer.h"
#include <cmath>

namespace OHOS {
namespace MMI {
double TouchPadGestureRecognizer::Distance(const TouchPoint &a, const TouchPoint &b)
{
    return std::hypot(static_cast<double>(a.x) - b.x, static_cast<double>(a.y) - b.y);
}

double TouchPadGestureRecognizer::Angle(const TouchPoint &a, const TouchPoint &b)
{
    return std::atan2(static_cast<double>(b.y) - a.y, static_cast<double>(b.x) - a.x);
}

TouchPadEvent TouchPadGestureRecognizer::MakeEvent(TouchPadEventType type, const std::vector<TouchPoint> &points)
{
    TouchPadEvent event;
    event.type = type;
    event.fingerCount = static_cast<int32_t>(points.size());
    int64_t x = 0;
    int64_t y = 0;
    for (const auto &point : points) {
        x += point.x;
        y += point.y;
    }
    if (!points.empty()) {
        event.x = static_cast<int32_t>(x / static_cast<int64_t>(points.size()));
        event.y = static_cast<int32_t>(y / static_cast<int64_t>(points.size()));
    }
    return event;
}

void TouchPadGestureRecognizer::CollectPoints(const TouchPadMotionAccumulator &acc)
{
    currentPoints_.clear();
    for (size_t i = 0; i < acc.GetSlotCount(); ++i) {
        const auto &slot = acc.GetSlot(i);
        if (!slot.IsInUse()) {
            continue;
        }
        if (currentPoints_.size() == maxFingerCount) {
            // End the current gesture instead of interpreting a partial contact set.
            currentPoints_.clear();
            return;
        }
        currentPoints_.push_back({ slot.GetX(), slot.GetY(), slot.GetTrackingId() });
    }
}

bool TouchPadGestureRecognizer::HasSameContacts() const
{
    if (currentPoints_.size() != lastPoints_.size()) {
        return false;
    }
    for (size_t i = 0; i < currentPoints_.size(); ++i) {
        if (currentPoints_[i].id != lastPoints_[i].id) {
            return false;
        }
    }
    return true;
}

void TouchPadGestureRecognizer::EndGesture()
{
    if (lastPoints_.empty()) {
        return;
    }
    TouchPadEventType type = lastPoints_.size() == 1 ? TOUCHPAD_UP :
        (lastPoints_.size() == pinchFingerCount ? GESTURE_PINCH_END : GESTURE_SWIPE_END);
    events_.push_back(MakeEvent(type, lastPoints_));
}

void TouchPadGestureRecognizer::BeginGesture()
{
    if (currentPoints_.empty()) {
        return;
    }
    TouchPadEventType type = currentPoints_.size() == 1 ? TOUCHPAD_DOWN :
        (currentPoints_.size() == pinchFingerCount ? GESTURE_PINCH_BEGIN : GESTURE_SWIPE_BEGIN);
    if (currentPoints_.size() == pinchFingerCount) {
        initialDistance_ = Distance(currentPoints_[0], currentPoints_[1]);
        lastAngle_ = Angle(currentPoints_[0], currentPoints_[1]);
    }
    events_.push_back(MakeEvent(type, currentPoints_));
}

void TouchPadGestureRecognizer::UpdateGesture()
{
    if (currentPoints_.empty()) {
        return;
    }
    TouchPadEventType type = currentPoints_.size() == 1 ? TOUCHPAD_MOTION :
        (currentPoints_.size() == pinchFingerCount ? GESTURE_PINCH_UPDATE : GESTURE_SWIPE_UPDATE);
    auto event = MakeEvent(type, currentPoints_);
    if (currentPoints_.size() == pinchFingerCount) {
        const double distance = Distance(currentPoints_[0], currentPoints_[1]);
        const double angle = Angle(currentPoints_[0], currentPoints_[1]);
        event.scale = initialDistance_ > 0.0 ? distance / initialDistance_ : 1.0;
        event.angleDelta = angle - lastAngle_;
        lastAngle_ = angle;
    }
    events_.push_back(event);
}

const std::vector<TouchPadEvent> &TouchPadGestureRecognizer::Update(const TouchPadMotionAccumulator &acc)
{
    events_.clear();
    CollectPoints(acc);
    if (!HasSameContacts()) {
        EndGesture();
        BeginGesture();
    } else {
        UpdateGesture();
    }
    currentPoints_.swap(lastPoints_);
    return events_;
}

void TouchPadGestureRecognizer::Reset()
{
    currentPoints_.clear();
    lastPoints_.clear();
    events_.clear();
    initialDistance_ = 0.0;
    lastAngle_ = 0.0;
}
} // namespace MMI
} // namespace OHOS
