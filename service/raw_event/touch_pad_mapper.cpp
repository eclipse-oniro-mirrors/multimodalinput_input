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

#include "touch_pad_mapper.h"
#include <limits>
#include <linux/input-event-codes.h>
#include "raw_event_handler.h"
#include "raw_input_capability.h"
#include "touchpad_transform_processor.h"

namespace OHOS {
namespace MMI {
bool TouchPadMapper::ConfigureDevice(int32_t deviceId)
{
    if (configured_) {
        return deviceId_ == deviceId;
    }
    DeviceInfo deviceInfo{};
    if (!RAW_EVENT_HANDLER->GetDeviceInfo(deviceId, deviceInfo)) {
        return false;
    }
    bool usingSlotsProtocol = RawInputCapability::IsBitSet(deviceInfo.abilitySet.absCode, ABS_MT_SLOT);
    size_t slotCount = TouchPadMotionAccumulator::defaultSlotCount;
    if (usingSlotsProtocol) {
        if (deviceInfo.attrSet.axisInfo.size() <= ABS_MT_SLOT) {
            return false;
        }
        const auto &axis = deviceInfo.attrSet.axisInfo[ABS_MT_SLOT];
        if (axis.min != 0 || axis.max < 0 ||
            static_cast<size_t>(axis.max) >= TouchPadMotionAccumulator::maxSlotCount) {
            return false;
        }
        slotCount = static_cast<size_t>(axis.max) + 1;
    }
    touchPadMotionAccumulator_.Configure(slotCount, usingSlotsProtocol);
    deviceId_ = deviceId;
    configured_ = true;
    return true;
}

void TouchPadMapper::OnRawEvent(void *event, int64_t time)
{
    const auto *inputEvent = static_cast<const HdfRawInputEvent *>(event);
    if (inputEvent == nullptr || !ConfigureDevice(inputEvent->deviceId)) {
        return;
    }
    lastEventTime_ = time;
    RawEvent rawEvent{};
    rawEvent.deviceId = deviceId_;
    rawEvent.code = inputEvent->code;
    rawEvent.type = inputEvent->type;
    rawEvent.value = inputEvent->value;
    rawEvent.when = inputEvent->sensorTime > 0 &&
        inputEvent->sensorTime <= static_cast<uint64_t>(std::numeric_limits<int64_t>::max()) ?
        static_cast<int64_t>(inputEvent->sensorTime) : time;
    rawEvent.readTime = time;
    if (rawEvent.type == EV_SYN && rawEvent.code == SYN_DROPPED) {
        ClearDeviceCache(deviceId_);
        dropped_ = true;
    }
    if (dropped_) {
        if (rawEvent.type == EV_SYN && rawEvent.code == SYN_REPORT) {
            FlushSync(rawEvent.when, time);
            dropped_ = false;
            frameChanged_ = false;
        }
        return;
    }
    if (rawEvent.type == EV_KEY && rawEvent.code == BTN_TOUCH && rawEvent.value == 0) {
        touchPadMotionAccumulator_.Reset(false);
        frameChanged_ = true;
    } else if (rawEvent.type == EV_ABS || (rawEvent.type == EV_SYN && rawEvent.code == SYN_MT_REPORT)) {
        touchPadMotionAccumulator_.Process(&rawEvent);
        frameChanged_ = true;
    }
    if (rawEvent.type == EV_SYN && rawEvent.code == SYN_REPORT) {
        if (frameChanged_) {
            FlushSync(rawEvent.when, time);
        }
        touchPadMotionAccumulator_.Process(&rawEvent);
        frameChanged_ = false;
    }
}

void TouchPadMapper::FlushSync(int64_t sensorTime, int64_t readTime)
{
    const auto &events = touchPadGestureRecognizer_.Update(touchPadMotionAccumulator_);
    for (const auto &event : events) {
        if (ShouldDispatch(event)) {
            OnGestureEvent(event, sensorTime, readTime);
        }
    }
}

bool TouchPadMapper::ShouldDispatch(const TouchPadEvent &event)
{
    auto mouseInfo = WIN_MGR->GetMouseInfo();
    int32_t userId = WIN_MGR->FindDisplayUserId(mouseInfo.displayId);
    switch (event.type) {
        case GESTURE_SWIPE_BEGIN:
            TouchPadTransformProcessor::GetTouchpadSwipeSwitch(userId, swipeDispatched_);
            return swipeDispatched_;
        case GESTURE_SWIPE_UPDATE:
            return swipeDispatched_;
        case GESTURE_SWIPE_END: {
            bool dispatched = swipeDispatched_;
            swipeDispatched_ = false;
            return dispatched;
        }
        case GESTURE_PINCH_BEGIN:
            TouchPadTransformProcessor::GetTouchpadPinchSwitch(userId, pinchDispatched_);
            return pinchDispatched_;
        case GESTURE_PINCH_UPDATE:
            return pinchDispatched_;
        case GESTURE_PINCH_END: {
            bool dispatched = pinchDispatched_;
            pinchDispatched_ = false;
            return dispatched;
        }
        default:
            return true;
    }
}

int32_t TouchPadMapper::GetPointerAction(TouchPadEventType type) const
{
    switch (type) {
        case TOUCHPAD_DOWN:
            return PointerEvent::POINTER_ACTION_DOWN;
        case TOUCHPAD_UP:
            return canceling_ ? PointerEvent::POINTER_ACTION_CANCEL : PointerEvent::POINTER_ACTION_UP;
        case TOUCHPAD_MOTION:
            return PointerEvent::POINTER_ACTION_MOVE;
        case GESTURE_SWIPE_BEGIN:
            return PointerEvent::POINTER_ACTION_SWIPE_BEGIN;
        case GESTURE_SWIPE_UPDATE:
            return PointerEvent::POINTER_ACTION_SWIPE_UPDATE;
        case GESTURE_SWIPE_END:
            return PointerEvent::POINTER_ACTION_SWIPE_END;
        case GESTURE_PINCH_BEGIN:
            return PointerEvent::POINTER_ACTION_AXIS_BEGIN;
        case GESTURE_PINCH_UPDATE:
            return PointerEvent::POINTER_ACTION_AXIS_UPDATE;
        case GESTURE_PINCH_END:
            return PointerEvent::POINTER_ACTION_AXIS_END;
        default:
            return PointerEvent::POINTER_ACTION_UNKNOWN;
    }
}

void TouchPadMapper::OnGestureEvent(const TouchPadEvent &event, int64_t sensorTime, int64_t readTime)
{
    if (pointerEvent_ == nullptr) {
        pointerEvent_ = PointerEvent::Create();
        if (pointerEvent_ == nullptr) {
            return;
        }
    }
    int32_t action = GetPointerAction(event.type);
    if (action == PointerEvent::POINTER_ACTION_UNKNOWN) {
        return;
    }
    if (event.type == TOUCHPAD_DOWN || event.type == GESTURE_SWIPE_BEGIN || event.type == GESTURE_PINCH_BEGIN) {
        actionStartTime_ = readTime;
    }
    pointerEvent_->Reset();
    pointerEvent_->SetDeviceId(deviceId_);
    pointerEvent_->SetSensorInputTime(sensorTime);
    pointerEvent_->SetActionTime(readTime);
    pointerEvent_->SetActionStartTime(actionStartTime_);
    pointerEvent_->SetPointerId(0);
    pointerEvent_->SetPointerAction(action);
    pointerEvent_->SetFingerCount(event.fingerCount);
    pointerEvent_->SetTargetDisplayId(WIN_MGR->GetMouseInfo().displayId);
    pointerEvent_->SetSourceType(PointerEvent::SOURCE_TYPE_TOUCHPAD);
    if (event.type >= GESTURE_PINCH_BEGIN && event.type <= GESTURE_PINCH_END) {
        pointerEvent_->SetSourceType(PointerEvent::SOURCE_TYPE_MOUSE);
        pointerEvent_->SetAxisEventType(PointerEvent::AXIS_EVENT_TYPE_PINCH);
        pointerEvent_->SetAxisValue(PointerEvent::AXIS_TYPE_PINCH, event.scale);
        pointerEvent_->SetAxisValue(PointerEvent::AXIS_TYPE_ROTATE, event.angleDelta);
    }
    SetPointerItem(event, action, readTime);
    pointerEvent_->UpdateId();
    auto transfer = RAW_EVENT_HANDLER->GetRawEventTransProcess();
    if (transfer != nullptr) {
        transfer->HandlePointerEvent(pointerEvent_);
    }
}

void TouchPadMapper::SetPointerItem(const TouchPadEvent &event, int32_t action, int64_t readTime)
{
    PointerEvent::PointerItem item;
    item.SetPointerId(0);
    item.SetDeviceId(deviceId_);
    item.SetDownTime(actionStartTime_ > 0 ? actionStartTime_ : readTime);
    item.SetPressed(action != PointerEvent::POINTER_ACTION_UP && action != PointerEvent::POINTER_ACTION_CANCEL &&
        action != PointerEvent::POINTER_ACTION_SWIPE_END && action != PointerEvent::POINTER_ACTION_AXIS_END);
    item.SetToolType(PointerEvent::TOOL_TYPE_TOUCHPAD);
    item.SetDisplayX(event.x);
    item.SetDisplayY(event.y);
    item.SetDisplayXPos(event.x);
    item.SetDisplayYPos(event.y);
    item.SetWindowX(event.x);
    item.SetWindowY(event.y);
    item.SetWindowXPos(event.x);
    item.SetWindowYPos(event.y);
    item.SetRawDisplayX(event.x);
    item.SetRawDisplayY(event.y);
    pointerEvent_->UpdatePointerItem(0, item);
}

void TouchPadMapper::ClearDeviceCache(int32_t deviceId)
{
    if (deviceId_ != deviceId) {
        return;
    }
    touchPadMotionAccumulator_.Reset();
    canceling_ = true;
    FlushSync(lastEventTime_, lastEventTime_);
    canceling_ = false;
    pointerEvent_.reset();
    touchPadGestureRecognizer_.Reset();
    touchPadMotionAccumulator_.Reset();
    deviceId_ = -1;
    actionStartTime_ = 0;
    configured_ = false;
    swipeDispatched_ = false;
    pinchDispatched_ = false;
    frameChanged_ = false;
    dropped_ = false;
}
} // namespace MMI
} // namespace OHOS
