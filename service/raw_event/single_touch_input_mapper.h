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

#ifndef SINGLE_TOUCH_INPUT_MAPPER_H
#define SINGLE_TOUCH_INPUT_MAPPER_H

#include "input_mapper.h"
#include "single_touch_motion_accumulator.h"
#include "pointer_event.h"

namespace OHOS {
namespace MMI {
class SingleTouchInputMapper : public InputMapper {
public:
    void OnRawEvent(void *event, int64_t time) override;
    void ClearDeviceCache(int32_t deviceId) override;

    std::shared_ptr<PointerEvent> OnTouchEvent(int64_t when, int64_t readtime);

    void Sync(int64_t when, int64_t readtime);

private:
    void SetPointerPositionData(PointerEvent::PointerItem &item, int32_t absX, int32_t absY, int32_t toolWidth);
    void SetPointerPressureData(PointerEvent::PointerItem &item, int32_t toolWidth, int32_t pressure);
    void SetPointerMiscData(PointerEvent::PointerItem &item);
    int32_t deviceId_{ -1 };
    int64_t lastEventTime_{ 0 };
    bool pressed_{ false };
    bool dispatchedPressed_{ false };
    bool frameChanged_{ false };
    bool dropped_{ false };
    int64_t downTime_{ 0 };
    SingleTouchMotionAccumulator singleTouchMotionAccumulator_;
    std::shared_ptr<PointerEvent> pointerEvent_;
};
} // namespace MMI
} // namespace OHOS
#endif