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

#ifndef MULTI_TOUCH_MOTION_ACCUMULATOR_H
#define MULTI_TOUCH_MOTION_ACCUMULATOR_H
#include <linux/input-event-codes.h>
#include <cstdint>
#include <cstddef>
#include <vector>

namespace OHOS {
namespace MMI {
struct RawEvent;

class MultiTouchMotionAccumulator {
public:
    static constexpr size_t maxSlotCount = 256;
    static constexpr size_t defaultSlotCount = 40;

    class Slot {
    public:
        inline bool IsUpdated() const
        {
            return mUpdated;
        }
        inline bool IsInUse() const
        {
            return mInUse;
        }
        inline int32_t GetX() const
        {
            return mAbsMtPositionX;
        }
        inline int32_t GetY() const
        {
            return mAbsMtPositionY;
        }
        inline int32_t GetTouchMajor() const
        {
            return mAbsMtTouchMajor;
        }
        inline int32_t GetTouchMinor() const
        {
            return mHaveAbsMtTouchMinor ? mAbsMtTouchMinor : mAbsMtTouchMajor;
        }
        inline int32_t GetToolMajor() const
        {
            return mAbsMtWidthMajor;
        }
        inline int32_t GetToolMinor() const
        {
            return mHaveAbsMtWidthMinor ? mAbsMtWidthMinor : mAbsMtWidthMajor;
        }
        inline int32_t GetOrientation() const
        {
            return mAbsMtOrientation;
        }
        inline int32_t GetTrackingId() const
        {
            return mAbsMtTrackingId;
        }
        inline int32_t GetPressure() const
        {
            return mAbsMtPressure;
        }
        int32_t GetToolType() const;

    private:
        friend class MultiTouchMotionAccumulator;

        bool mInUse = false;
        bool mUpdated = false;
        bool mHaveAbsMtTouchMinor = false;
        bool mHaveAbsMtWidthMinor = false;
        bool mHaveAbsMtToolType = false;

        int32_t mAbsMtPositionX = 0;
        int32_t mAbsMtPositionY = 0;
        int32_t mAbsMtTouchMajor = 0;
        int32_t mAbsMtTouchMinor = 0;
        int32_t mAbsMtWidthMajor = 0;
        int32_t mAbsMtWidthMinor = 0;
        int32_t mAbsMtOrientation = 0;
        int32_t mAbsMtTrackingId = -1; /* trackid, 及pointid，表示是一次按压 */
        int32_t mAbsMtPressure = 0;
        int32_t mAbsMtDistance = 0;
        int32_t mAbsMtToolType = 0;

        void Clear()
        {
            *this = Slot();
        }
    };

    MultiTouchMotionAccumulator();

    void Configure(size_t slotCount, bool usingSlotsProtocol);
    void Reset(bool resetCurrentSlot = true);
    void Process(const RawEvent *rawEvent);
    // 处理 EV_ABS 类型事件
    void ProcessAbsEvent(const RawEvent *rawEvent);
    // 根据 code 更新单个slot触摸字段
    void UpdateSlotMtData(Slot &slot, uint16_t code, int32_t value);
    // 处理 EV_SYN 同步事件
    void ProcessSynEvent(const RawEvent *rawEvent);
    void FinishSync();

    inline size_t GetSlotCount() const
    {
        if (mUsingSlotsProtocol || mCurrentSlot >= static_cast<int32_t>(mSlots.size())) {
            return mSlots.size();
        }
        return mCurrentSlot < 0 ? 0 : static_cast<size_t>(mCurrentSlot) + 1;
    }
    inline int32_t GetCurrentTrackingId() const
    {
        if (mCurrentSlot < 0 || mCurrentSlot >= static_cast<int32_t>(mSlots.size()) ||
            !mSlots[mCurrentSlot].IsInUse()) {
            return -1;
        }
        return mSlots[mCurrentSlot].GetTrackingId();
    }
    inline const Slot &GetCurrentSlot(void) const
    {
        return GetSlot(static_cast<size_t>(mCurrentSlot));
    }
    inline const Slot &GetSlot(size_t index) const
    {
        if (index >= mSlots.size()) {
            static const Slot emptySlot;
            return emptySlot;
        }
        return mSlots[index];
    }

private:
    int32_t mCurrentSlot;
    std::vector<Slot> mSlots;
    bool mUsingSlotsProtocol;

    void ResetSlots();
    void UpdateSlotTrackingId(Slot &slot, int32_t value);
};
} // namespace MMI
} // namespace OHOS
#endif
