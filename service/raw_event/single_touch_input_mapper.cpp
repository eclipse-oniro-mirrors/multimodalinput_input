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

#include "single_touch_input_mapper.h"
#include "raw_event_handler.h"
#include <cstdint>
#include <limits>

#undef MMI_LOG_TAG
#define MMI_LOG_TAG "HdfDeviceRawEventManager"

namespace OHOS {
namespace MMI {
void SingleTouchInputMapper::OnRawEvent(void *event, int64_t time)
{
    if (event == nullptr) {
        return;
    }
    const auto *inputEvent = static_cast<const HdfRawInputEvent *>(event);
    deviceId_ = inputEvent->deviceId;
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
        return;
    }
    if (dropped_) {
        // The remainder of a dropped frame cannot be used to update contact state.
        if (rawEvent.type == EV_SYN && rawEvent.code == SYN_REPORT) {
            Sync(rawEvent.when, rawEvent.readTime);
            dropped_ = false;
            frameChanged_ = false;
        }
        return;
    }
    if (rawEvent.type == EV_KEY && rawEvent.code == BTN_TOUCH &&
        (rawEvent.value == 0 || rawEvent.value == 1)) {
        pressed_ = rawEvent.value == 1;
        frameChanged_ = true;
    } else if (rawEvent.type == EV_ABS) {
        singleTouchMotionAccumulator_.Process(&rawEvent);
        frameChanged_ = true;
    }
    if (rawEvent.type == EV_SYN && rawEvent.code == SYN_REPORT) {
        Sync(rawEvent.when, rawEvent.readTime);
        frameChanged_ = false;
    }
}

std::shared_ptr<PointerEvent> SingleTouchInputMapper::OnTouchEvent(int64_t when, int64_t readtime)
{
    if (!frameChanged_ || (!pressed_ && !dispatchedPressed_)) {
        return nullptr;
    }
    if (pointerEvent_ == nullptr) {
        pointerEvent_ = PointerEvent::Create();
        if (pointerEvent_ == nullptr) {
            return nullptr;
        }
    }
    int32_t action = PointerEvent::POINTER_ACTION_MOVE;
    if (!dispatchedPressed_ && pressed_) {
        pointerEvent_->Reset();
        downTime_ = readtime;
        action = PointerEvent::POINTER_ACTION_DOWN;
    } else if (!pressed_) {
        action = dropped_ ? PointerEvent::POINTER_ACTION_CANCEL : PointerEvent::POINTER_ACTION_UP;
    }

    PointerEvent::PointerItem item;
    if (action != PointerEvent::POINTER_ACTION_DOWN) {
        pointerEvent_->GetPointerItem(0, item);
    }
    int32_t absX = singleTouchMotionAccumulator_.GetAbsoluteX();
    int32_t absY = singleTouchMotionAccumulator_.GetAbsoluteY();
    int32_t toolWidth = singleTouchMotionAccumulator_.GetAbsoluteToolWidth();
    int32_t pressure = singleTouchMotionAccumulator_.GetAbsolutePressure();
    item.SetDeviceId(deviceId_);
    item.SetPointerId(0);
    item.SetPressed(pressed_);
    item.SetDownTime(downTime_);
    item.SetToolType(PointerEvent::TOOL_TYPE_FINGER);
    SetPointerPositionData(item, absX, absY, toolWidth);
    SetPointerPressureData(item, toolWidth, pressure);
    SetPointerMiscData(item);

    pointerEvent_->UpdatePointerItem(0, item);
    pointerEvent_->SetSensorInputTime(when);
    pointerEvent_->SetSourceType(PointerEvent::SOURCE_TYPE_TOUCHSCREEN);
    pointerEvent_->SetPointerAction(action);
    pointerEvent_->SetActionTime(readtime);
    pointerEvent_->SetActionStartTime(downTime_);
    pointerEvent_->UpdateId();
    pointerEvent_->SetDeviceId(deviceId_);
    pointerEvent_->SetPointerId(0);
    dispatchedPressed_ = pressed_;
    return pointerEvent_;
}

void SingleTouchInputMapper::SetPointerPositionData(PointerEvent::PointerItem &item,
    int32_t absX, int32_t absY, int32_t toolWidth)
{
    item.SetDisplayX(absX);
    item.SetDisplayXPos(static_cast<double>(absX));
    item.SetDisplayY(absY);
    item.SetDisplayYPos(static_cast<double>(absY));
    item.SetWindowX(absX);
    item.SetWindowXPos(static_cast<double>(absX));
    item.SetWindowY(absY);
    item.SetWindowYPos(static_cast<double>(absY));
    item.SetRawDx(absX);
    item.SetRawDy(absY);
    item.SetRawDisplayX(absX);
    item.SetRawDisplayY(absY);
    item.SetToolDisplayX(absX);
    item.SetToolDisplayY(absY);
    item.SetToolWindowX(absX);
    item.SetToolWindowY(absY);
    item.SetToolHeight(toolWidth);
    item.SetFixedDisplayX(absX);
    item.SetFixedDisplayXPos(static_cast<double>(absX));
    item.SetFixedDisplayY(absY);
    item.SetFixedDisplayYPos(static_cast<double>(absY));
}

void SingleTouchInputMapper::SetPointerPressureData(PointerEvent::PointerItem &item,
    int32_t toolWidth, int32_t pressure)
{
    item.SetPressure(static_cast<double>(pressure));
    item.SetToolWidth(toolWidth);
    item.SetWidth(toolWidth);
    item.SetHeight(toolWidth);
    item.SetLongAxis(toolWidth);
    item.SetShortAxis(toolWidth);
}

void SingleTouchInputMapper::SetPointerMiscData(PointerEvent::PointerItem &item)
{
    item.SetTiltX(static_cast<double>(singleTouchMotionAccumulator_.GetAbsoluteTiltX()));
    item.SetTiltY(static_cast<double>(singleTouchMotionAccumulator_.GetAbsoluteTiltY()));
    item.SetMoveFlag(0);
    item.SetBlobId(0);
    item.SetTwist(0);
    item.SetOrientation(-1);
}

void SingleTouchInputMapper::Sync(int64_t when, int64_t readtime)
{
    std::shared_ptr<PointerEvent> pointEvent = OnTouchEvent(when, readtime);

    auto transfer = RAW_EVENT_HANDLER->GetRawEventTransProcess();
    if (transfer != nullptr && pointEvent != nullptr) {
        transfer->HandleTouchEvent(pointEvent);
    }
}
void SingleTouchInputMapper::ClearDeviceCache(int32_t deviceId)
{
    if (deviceId_ != deviceId) {
        return;
    }
    pressed_ = false;
    frameChanged_ = true;
    dropped_ = true;
    Sync(lastEventTime_, lastEventTime_);
    pointerEvent_.reset();
    singleTouchMotionAccumulator_.Reset();
    deviceId_ = -1;
    downTime_ = 0;
    dispatchedPressed_ = false;
    frameChanged_ = false;
    dropped_ = false;
}

} // namespace MMI
} // namespace OHOS
