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

#include "multi_touch_input_mapper.h"
#include "raw_event_handler.h"
#include "raw_input_capability.h"
#include <cstdint>
#include <limits>
#include <map>

#undef MMI_LOG_TAG
#define MMI_LOG_TAG "MultiTouchInputMapper"

namespace OHOS {
namespace MMI {
namespace {
constexpr uint32_t TOUCH_CANCEL_MASK = 1U << 29U;
constexpr int32_t INVALID_MOVE_FLAG = -1;
} // namespace

bool MultiTouchInputMapper::ConfigureDevice(int32_t deviceId)
{
    if (configured_) {
        return deviceId_ == deviceId;
    }
    DeviceInfo devInfo{};
    if (!RAW_EVENT_HANDLER->GetDeviceInfo(deviceId, devInfo)) {
        return false;
    }
    const bool usingSlotsProtocol = RawInputCapability::IsBitSet(devInfo.abilitySet.absCode, ABS_MT_SLOT);
    size_t slotCount = MultiTouchMotionAccumulator::defaultSlotCount;
    if (usingSlotsProtocol) {
        if (devInfo.attrSet.axisInfo.size() <= ABS_MT_SLOT) {
            return false;
        }
        const auto &slotInfo = devInfo.attrSet.axisInfo[ABS_MT_SLOT];
        if (slotInfo.min != 0 || slotInfo.max < 0 ||
            static_cast<size_t>(slotInfo.max) >= MultiTouchMotionAccumulator::maxSlotCount) {
            return false;
        }
        slotCount = static_cast<size_t>(slotInfo.max) + 1;
    }
    multiTouchMotionAccumulator_.Configure(slotCount, usingSlotsProtocol);
    deviceId_ = deviceId;
    configured_ = true;
    return true;
}

void MultiTouchInputMapper::OnRawEvent(void *event, int64_t time)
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
    if (HandleDroppedEvent(rawEvent)) {
        return;
    }

    if (rawEvent.type == EV_KEY && rawEvent.code == BTN_TOUCH &&
        (rawEvent.value == 0 || rawEvent.value == 1)) {
        releaseAll_ = rawEvent.value == 0;
        frameChanged_ = true;
    } else if (rawEvent.type == EV_ABS ||
        (rawEvent.type == EV_SYN && rawEvent.code == SYN_MT_REPORT)) {
        frameChanged_ = true;
    }
    if (rawEvent.type == EV_SYN && rawEvent.code == SYN_REPORT) {
        Sync(rawEvent.when, rawEvent.readTime);
        frameChanged_ = false;
        releaseAll_ = false;
    }
    multiTouchMotionAccumulator_.Process(&rawEvent);
    if (rawEvent.type == EV_ABS && rawEvent.code == ABS_MT_TOUCH_MAJOR &&
        (static_cast<uint32_t>(rawEvent.value) & TOUCH_CANCEL_MASK) != 0) {
        const int32_t pointerId = multiTouchMotionAccumulator_.GetCurrentTrackingId();
        PointerEvent::PointerItem item;
        if (pointerId >= 0 && pointerEvent_ != nullptr && pointerEvent_->GetPointerItem(pointerId, item)) {
            canceledPointerIds_.insert(pointerId);
        }
    }
}

bool MultiTouchInputMapper::HandleDroppedEvent(const RawEvent &event)
{
    if (event.type == EV_SYN && event.code == SYN_DROPPED) {
        ClearDeviceCache(deviceId_);
        dropped_ = true;
        return true;
    }
    if (!dropped_) {
        return false;
    }
    if (event.type == EV_SYN && event.code == SYN_REPORT) {
        dropped_ = false;
    }
    return true;
}

void MultiTouchInputMapper::Sync(int64_t sensorTime, int64_t readTime)
{
    if (!frameChanged_) {
        return;
    }
    if (pointerEvent_ == nullptr) {
        pointerEvent_ = PointerEvent::Create();
        if (pointerEvent_ == nullptr) {
            return;
        }
    }
    std::map<int32_t, size_t> contacts;
    if (!CollectContacts(contacts)) {
        return;
    }
    // Preserve the previous items until their own UP/CANCEL has reached the existing transfer chain.
    for (int32_t pointerId : pointerEvent_->GetPointerIds()) {
        if (contacts.find(pointerId) == contacts.end()) {
            int32_t action = canceledPointerIds_.erase(pointerId) > 0 ?
                PointerEvent::POINTER_ACTION_CANCEL : PointerEvent::POINTER_ACTION_UP;
            DispatchTouchEvent(pointerId, action, sensorTime, readTime);
            pointerEvent_->RemovePointerItem(pointerId);
        }
    }
    for (const auto &[pointerId, slotIndex] : contacts) {
        SyncActiveContact(pointerId, slotIndex, sensorTime, readTime);
    }
    if (releaseAll_) {
        multiTouchMotionAccumulator_.Reset(false);
    }
    for (auto it = canceledPointerIds_.begin(); it != canceledPointerIds_.end();) {
        PointerEvent::PointerItem item;
        if (!pointerEvent_->GetPointerItem(*it, item)) {
            it = canceledPointerIds_.erase(it);
        } else {
            ++it;
        }
    }
    if (pointerEvent_->GetPointerCount() == 0) {
        pointerEvent_->Reset();
        actionStartTime_ = 0;
    }
}

bool MultiTouchInputMapper::CollectContacts(std::map<int32_t, size_t> &contacts) const
{
    if (releaseAll_) {
        return true;
    }
    for (size_t i = 0; i < multiTouchMotionAccumulator_.GetSlotCount(); ++i) {
        const auto &slot = multiTouchMotionAccumulator_.GetSlot(i);
        if (slot.IsInUse() && slot.GetTrackingId() >= 0 &&
            !contacts.emplace(slot.GetTrackingId(), i).second) {
            // Duplicate tracking IDs cannot identify separate contacts safely.
            return false;
        }
    }
    return true;
}

void MultiTouchInputMapper::SyncActiveContact(int32_t pointerId, size_t slotIndex,
    int64_t sensorTime, int64_t readTime)
{
    const auto &slot = multiTouchMotionAccumulator_.GetSlot(slotIndex);
    PointerEvent::PointerItem item;
    const bool exists = pointerEvent_->GetPointerItem(pointerId, item);
    if (exists && !slot.IsUpdated()) {
        return;
    }
    if (!exists) {
        canceledPointerIds_.erase(pointerId);
        if (pointerEvent_->GetPointerCount() == 0) {
            pointerEvent_->Reset();
            actionStartTime_ = readTime;
        }
        item.SetDownTime(readTime);
    }
    FillPointerItemFromSlot(slot, item);
    if (exists && (static_cast<uint32_t>(slot.GetTouchMajor()) & TOUCH_CANCEL_MASK) != 0) {
        canceledPointerIds_.insert(pointerId);
    }
    pointerEvent_->UpdatePointerItem(pointerId, item);
    DispatchTouchEvent(pointerId, exists ? PointerEvent::POINTER_ACTION_MOVE :
        PointerEvent::POINTER_ACTION_DOWN, sensorTime, readTime);
}

void MultiTouchInputMapper::DispatchTouchEvent(int32_t pointerId, int32_t action,
    int64_t sensorTime, int64_t readTime)
{
    PointerEvent::PointerItem item;
    if (!pointerEvent_->GetPointerItem(pointerId, item)) {
        return;
    }
    item.SetPressed(action != PointerEvent::POINTER_ACTION_UP && action != PointerEvent::POINTER_ACTION_CANCEL);
    pointerEvent_->UpdatePointerItem(pointerId, item);
    pointerEvent_->SetDeviceId(deviceId_);
    pointerEvent_->SetSensorInputTime(sensorTime);
    pointerEvent_->SetActionTime(readTime);
    pointerEvent_->SetActionStartTime(actionStartTime_);
    pointerEvent_->SetSourceType(PointerEvent::SOURCE_TYPE_TOUCHSCREEN);
    pointerEvent_->SetPointerId(pointerId);
    pointerEvent_->SetPointerAction(action);
    pointerEvent_->UpdateId();
    auto transfer = RAW_EVENT_HANDLER->GetRawEventTransProcess();
    if (transfer != nullptr) {
        transfer->HandleTouchEvent(pointerEvent_);
    }
}

void MultiTouchInputMapper::FillPointerItemFromSlot(const MultiTouchMotionAccumulator::Slot &slot,
    PointerEvent::PointerItem &item)
{
    item.SetPointerId(slot.GetTrackingId());
    item.SetPressed(slot.IsInUse());
    item.SetOrientation(slot.GetOrientation());
    item.SetDisplayX(slot.GetX());
    item.SetDisplayY(slot.GetY());
    item.SetWindowX(slot.GetX());
    item.SetWindowY(slot.GetY());
    item.SetWindowXPos(static_cast<double>(slot.GetX()));
    item.SetWindowYPos(static_cast<double>(slot.GetY()));
    item.SetRawDisplayX(slot.GetX());
    item.SetRawDisplayY(slot.GetY());
    item.SetLongAxis(slot.GetTouchMajor());
    item.SetShortAxis(slot.GetTouchMinor());
    item.SetWidth(slot.GetTouchMajor());
    item.SetHeight(slot.GetTouchMinor());
    item.SetToolWidth(slot.GetToolMajor());
    item.SetToolHeight(slot.GetToolMinor());
    item.SetToolDisplayX(slot.GetX());
    item.SetToolDisplayY(slot.GetY());
    item.SetToolWindowX(slot.GetX());
    item.SetToolWindowY(slot.GetY());
    item.SetPressure(static_cast<double>(slot.GetPressure()));
    item.SetToolType(slot.GetToolType());
    item.SetDeviceId(deviceId_);
    item.SetCanceled(false);
    item.SetMoveFlag(INVALID_MOVE_FLAG);
}

void MultiTouchInputMapper::ClearDeviceCache(int32_t deviceId)
{
    if (deviceId != deviceId_) {
        return;
    }
    if (pointerEvent_ != nullptr) {
        for (int32_t pointerId : pointerEvent_->GetPointerIds()) {
            DispatchTouchEvent(pointerId, PointerEvent::POINTER_ACTION_CANCEL, lastEventTime_, lastEventTime_);
            pointerEvent_->RemovePointerItem(pointerId);
        }
    }
    pointerEvent_.reset();
    canceledPointerIds_.clear();
    multiTouchMotionAccumulator_.Reset();
    deviceId_ = -1;
    actionStartTime_ = 0;
    configured_ = false;
    frameChanged_ = false;
    releaseAll_ = false;
    dropped_ = false;
}
} // namespace MMI
} // namespace OHOS
