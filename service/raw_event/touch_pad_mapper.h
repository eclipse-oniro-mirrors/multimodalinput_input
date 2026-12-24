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

#ifndef TOUCH_PAD_MAPPER_H
#define TOUCH_PAD_MAPPER_H

#include "input_mapper.h"
#include "pointer_event.h"
#include "touch_pad_gesture_recognizer.h"

namespace OHOS {
namespace MMI {
class TouchPadMapper : public InputMapper {
public:
    void OnRawEvent(void *event, int64_t time) override;
    void ClearDeviceCache(int32_t deviceId) override;

private:
    bool ConfigureDevice(int32_t deviceId);
    void FlushSync(int64_t sensorTime, int64_t readTime);
    bool ShouldDispatch(const TouchPadEvent &event);
    void OnGestureEvent(const TouchPadEvent &event, int64_t sensorTime, int64_t readTime);
    int32_t GetPointerAction(TouchPadEventType type) const;
    void SetPointerItem(const TouchPadEvent &event, int32_t action, int64_t readTime);
    TouchPadGestureRecognizer touchPadGestureRecognizer_;
    TouchPadMotionAccumulator touchPadMotionAccumulator_;
    std::shared_ptr<PointerEvent> pointerEvent_;
    int32_t deviceId_{ -1 };
    int64_t lastEventTime_{ 0 };
    int64_t actionStartTime_{ 0 };
    bool configured_{ false };
    bool swipeDispatched_{ false };
    bool pinchDispatched_{ false };
    bool frameChanged_{ false };
    bool dropped_{ false };
    bool canceling_{ false };
};
} // namespace MMI
} // namespace OHOS
#endif // TOUCH_PAD_MAPPER_H
