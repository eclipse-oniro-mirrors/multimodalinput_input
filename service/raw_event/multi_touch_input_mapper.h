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

#ifndef MULTI_TOUCH_INPUT_MAPPER_H
#define MULTI_TOUCH_INPUT_MAPPER_H
#include "input_mapper.h"
#include <map>
#include <unordered_set>
#include "multi_touch_motion_accumulator.h"

#include "pointer_event.h"

namespace OHOS {
namespace MMI {
struct RawEvent;

class MultiTouchInputMapper : public InputMapper {
public:
    void OnRawEvent(void *event, int64_t time) override;
    void ClearDeviceCache(int32_t deviceId) override;

private:
    bool ConfigureDevice(int32_t deviceId);
    bool HandleDroppedEvent(const RawEvent &event);
    void Sync(int64_t sensorTime, int64_t readTime);
    bool CollectContacts(std::map<int32_t, size_t> &contacts) const;
    void SyncActiveContact(int32_t pointerId, size_t slotIndex, int64_t sensorTime, int64_t readTime);
    void DispatchTouchEvent(int32_t pointerId, int32_t action, int64_t sensorTime, int64_t readTime);
    void FillPointerItemFromSlot(const MultiTouchMotionAccumulator::Slot &slot, PointerEvent::PointerItem &item);

    MultiTouchMotionAccumulator multiTouchMotionAccumulator_;
    std::shared_ptr<PointerEvent> pointerEvent_;
    std::unordered_set<int32_t> canceledPointerIds_;
    int32_t deviceId_{ -1 };
    int64_t lastEventTime_{ 0 };
    int64_t actionStartTime_{ 0 };
    bool configured_{ false };
    bool frameChanged_{ false };
    bool releaseAll_{ false };
    bool dropped_{ false };
};
} // namespace MMI
} // namespace OHOS

#endif
