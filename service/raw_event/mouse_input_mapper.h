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
#ifndef MOUSE_INPUT_MAPPER_H
#define MOUSE_INPUT_MAPPER_H

#include "input_mapper.h"
#include <queue>
#include <mutex>
#include <condition_variable>
#include "mouse_motion_accumulator.h"
#include "pointer_event.h"

namespace OHOS {
namespace MMI {
class MouseInputMapper : public InputMapper {
public:
    explicit MouseInputMapper();
    ~MouseInputMapper() override;

    void OnRawEvent(void *event, int64_t time) override;

private:
    std::shared_ptr<PointerEvent> OnMouseEvent(int64_t when, int32_t action, int32_t triggerBtn);
    void Sync(int64_t when, int64_t readtime);

    void HandleMotion(PointerEvent::PointerItem &pointerItem);
    void HandleButton(PointerEvent::PointerItem &pointerItem, int32_t triggerBtn);
    void HandleAxis(PointerEvent::PointerItem &pointerItem);
    void HandlePost(PointerEvent::PointerItem &pointerItem, int64_t when);

    int32_t MapButton(int32_t button);
    void DispatchAxisEnd();
    void StartAxisTimer();
    void ResetAxisTimer();

    void SetAxisValues(double wheel, double hwheel, int32_t rows);
    bool IsScrollDirectionChanged(double wheel, double hwheel) const;
    void ResetScrollState();
    void UpdateScrollState(double wheel, double hwheel);

    std::recursive_mutex mutex_;
    MouseInputMotionAccumulator mouseInputMotionAccumulator_;
    MouseInputMotionAccumulator::Frame frame_;
    std::shared_ptr<PointerEvent> pointerEvent_;
    std::unordered_set<int32_t> lastPressedButtons_;
    int32_t deviceId_;
    int64_t downTime_;
    bool isScrolling_;
    int32_t axisTimerId_;
    double lastWheel_;
    double lastHWheel_;
};
} // namespace MMI
} // namespace OHOS

#endif // MOUSE_INPUT_MAPPER_H
