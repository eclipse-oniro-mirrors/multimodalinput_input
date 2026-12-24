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

#include "multi_touch_motion_accumulator.h"
#include <linux/input.h>
#include "raw_event_handler.h"
#include "pointer_event.h"

#undef MMI_LOG_TAG
#define MMI_LOG_TAG "HdfDeviceRawEventManager"

namespace OHOS {
namespace MMI {
MultiTouchMotionAccumulator::MultiTouchMotionAccumulator()
{
    mSlots = std::vector<Slot>(defaultSlotCount);
    mCurrentSlot = 0;
    mUsingSlotsProtocol = false;
}

void MultiTouchMotionAccumulator::Configure(size_t slotCount, bool usingSlotsProtocol)
{
    if (slotCount == 0 || slotCount > maxSlotCount) {
        return;
    }
    mSlots.resize(slotCount);
    mUsingSlotsProtocol = usingSlotsProtocol;
    ResetSlots();
}

void MultiTouchMotionAccumulator::Reset(bool resetCurrentSlot)
{
    const int32_t previousSlot = mCurrentSlot;
    ResetSlots();
    if (!resetCurrentSlot && mUsingSlotsProtocol) {
        mCurrentSlot = previousSlot;
    }
}

void MultiTouchMotionAccumulator::Process(const RawEvent *rawEvent)
{
    if (rawEvent == nullptr) {
        return;
    }

    if (rawEvent->type == EV_ABS) {
        ProcessAbsEvent(rawEvent);
    } else if (rawEvent->type == EV_SYN) {
        ProcessSynEvent(rawEvent);
    }
}

void MultiTouchMotionAccumulator::FinishSync()
{
    for (auto &slot : mSlots) {
        slot.mUpdated = false;
    }
}

void MultiTouchMotionAccumulator::ResetSlots()
{
    for (auto &slot : mSlots) {
        slot.Clear();
    }
    mCurrentSlot = 0;
}

int32_t MultiTouchMotionAccumulator::Slot::GetToolType() const
{
    if (mHaveAbsMtToolType) {
        switch (mAbsMtToolType) {
            case MT_TOOL_FINGER:
                return PointerEvent::TOOL_TYPE_FINGER;
            case MT_TOOL_PEN:
                return PointerEvent::TOOL_TYPE_PEN;
            case MT_TOOL_PALM:
                return PointerEvent::TOOL_TYPE_PALM;
            default:
                return PointerEvent::TOOL_TYPE_FINGER;
        }
    }
    return PointerEvent::TOOL_TYPE_FINGER;
}

// 处理EV_ABS事件：槽位更新 + 触摸数据分发
void MultiTouchMotionAccumulator::ProcessAbsEvent(const RawEvent *rawEvent)
{
    const uint16_t code = rawEvent->code;
    const int32_t value = rawEvent->value;
    if (mUsingSlotsProtocol && (code == ABS_X || code == ABS_Y)) {
        return;
    }

    // 单独处理SLOT切换指令
    if (code == ABS_MT_SLOT) {
        if (mUsingSlotsProtocol) {
            // An invalid selection must not let later fields overwrite the previous slot.
            mCurrentSlot = value >= 0 && value < static_cast<int32_t>(mSlots.size()) ? value : -1;
        }
        return;
    }

    // 校验槽位合法性
    const size_t index = static_cast<size_t>(mCurrentSlot);
    if (index >= mSlots.size()) {
        MMI_HILOGD("slot size is too small, can't process data");
        return;
    }

    // 剩余所有ABS_MT字段统一交给子函数处理，砍掉超长switch
    Slot &slot = mSlots[index];
    if (!mUsingSlotsProtocol && (code == ABS_MT_POSITION_X || code == ABS_MT_POSITION_Y ||
        code == ABS_X || code == ABS_Y) && slot.mAbsMtTrackingId < 0) {
        // Protocol A may omit tracking IDs; the bounded frame slot identifies the contact.
        slot.mInUse = true;
        slot.mAbsMtTrackingId = mCurrentSlot;
    }
    UpdateSlotMtData(slot, code, value);
}

// 仅做触摸字段赋值，switch集中在此，无嵌套，复杂度可控
void MultiTouchMotionAccumulator::UpdateSlotMtData(Slot &slot, uint16_t code, int32_t value)
{
    switch (code) {
        case ABS_MT_TRACKING_ID:
            UpdateSlotTrackingId(slot, value);
            break;
        case ABS_X:
        case ABS_MT_POSITION_X:
            slot.mAbsMtPositionX = value;
            break;
        case ABS_Y:
        case ABS_MT_POSITION_Y:
            slot.mAbsMtPositionY = value;
            break;
        case ABS_MT_TOUCH_MAJOR:
            slot.mAbsMtTouchMajor = value;
            break;
        case ABS_MT_TOUCH_MINOR:
            slot.mAbsMtTouchMinor = value;
            slot.mHaveAbsMtTouchMinor = true;
            break;
        case ABS_MT_WIDTH_MAJOR:
            slot.mAbsMtWidthMajor = value;
            break;
        case ABS_MT_WIDTH_MINOR:
            slot.mAbsMtWidthMinor = value;
            slot.mHaveAbsMtWidthMinor = true;
            break;
        case ABS_MT_ORIENTATION:
            slot.mAbsMtOrientation = value;
            break;
        case ABS_MT_PRESSURE:
            slot.mAbsMtPressure = value;
            break;
        case ABS_MT_DISTANCE:
            slot.mAbsMtDistance = value;
            break;
        case ABS_MT_TOOL_TYPE:
            slot.mAbsMtToolType = value;
            slot.mHaveAbsMtToolType = true;
            break;
        default:
            return;
    }
    slot.mUpdated = true;
}

void MultiTouchMotionAccumulator::UpdateSlotTrackingId(Slot &slot, int32_t value)
{
    if (value >= 0) {
        if (mUsingSlotsProtocol && (!slot.mInUse || slot.mAbsMtTrackingId != value)) {
            slot.Clear();
        }
        slot.mInUse = true;
        slot.mAbsMtTrackingId = value;
    } else {
        slot.mInUse = false;
        slot.mAbsMtTrackingId = -1;
        slot.mAbsMtPressure = 0;
    }
}

// 处理EV_SYN同步上报，分支极少
void MultiTouchMotionAccumulator::ProcessSynEvent(const RawEvent *rawEvent)
{
    const uint16_t code = rawEvent->code;
    if (code == SYN_MT_REPORT && !mUsingSlotsProtocol) {
        if (mCurrentSlot < static_cast<int32_t>(mSlots.size())) {
            ++mCurrentSlot;
        }
    } else if (code == SYN_REPORT) {
        if (mUsingSlotsProtocol) {
            FinishSync();
        } else {
            ResetSlots();
        }
    }
}
} // namespace MMI
} // namespace OHOS
