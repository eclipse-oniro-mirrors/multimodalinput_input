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

#ifndef GAMEPAD_INPUT_MAPPER_H
#define GAMEPAD_INPUT_MAPPER_H

#include <array>
#include <bitset>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include "key_event.h"
#include "input_mapper.h"
#include "axis_event.h"
#include "pointer_event.h"
#include "raw_gamepad_layout.h"

#ifndef MMI_LOG_TAG
#define MMI_LOG_TAG "GpdInputMapper"
#endif

namespace OHOS {
namespace MMI {
struct HdfRawInputEvent;
class RawEventTransferProcess;

class GamepadInputMapper final : public InputMapper {
public:
    GamepadInputMapper() = default;

    void OnRawEvent(void *event, int64_t time) override;
    void ClearDeviceCache(int32_t deviceId) override;

private:
    void CancelInputEvents(int32_t deviceId, int64_t time);
    struct AxisSnapshotState {
        std::array<double, PointerEvent::AXIS_TYPE_MAX> axisValues {};
        std::bitset<PointerEvent::AXIS_TYPE_MAX> present;
        bool dirty { false };
        bool active { false };
        int64_t actionStartTime { 0 };
    };

#ifdef OHOS_BUILD_ENABLE_GAMEPAD
    void CancelAxisEvents(int32_t deviceId, int64_t time,
        const std::shared_ptr<RawEventTransferProcess> &handler);
    std::shared_ptr<AxisEvent> CreateAxisEvent(const HdfRawInputEvent &inputEvent, int64_t time,
        const RawGamepadLayout::AxisValues &values);
    void UpdateAxisSnapshot(int32_t deviceId, const RawGamepadLayout::AxisValues &values);
    void FlushAxisSnapshotToPointerEvent(int32_t deviceId, int64_t time);
#ifdef OHOS_BUILD_ENABLE_POINTER
    bool PrepareAxisPointerEvent();
    void CancelAxisPointerEvent(int32_t deviceId, int64_t time,
        const std::shared_ptr<RawEventTransferProcess> &handler);
#endif // OHOS_BUILD_ENABLE_POINTER
    void HandleEVAbsEvent(HdfRawInputEvent *inputEvent, int64_t time,
        const std::shared_ptr<RawEventTransferProcess> &rawEventTranssferHandler);
    bool CreateOrResetAxisEvent();
    bool FilterAnalogAxisEvent(HdfRawInputEvent *inputEvent);
    void SetPointerEventAttr(int32_t pointerAction, const AxisSnapshotState &snapshot, int64_t time,
        int64_t actionStartTime, int32_t deviceId);
    static void SetPointerEventItemAttr(PointerEvent::PointerItem &item, bool active, int64_t actionStartTime,
        int32_t deviceId);
#endif // OHOS_BUILD_ENABLE_GAMEPAD
#ifdef OHOS_BUILD_ENABLE_KEYBOARD
    void CancelKeyEvents(int32_t deviceId, int64_t time,
        const std::shared_ptr<RawEventTransferProcess> &handler);
    std::shared_ptr<KeyEvent> CreateKeyEvent(void *event, int64_t time);
    void HandleEVKeyEvent(HdfRawInputEvent *inputEvent, int64_t time,
        std::shared_ptr<RawEventTransferProcess> rawEventTranssferHandler);
    bool HandleHatDpadEvent(HdfRawInputEvent *inputEvent, int64_t time,
        std::shared_ptr<RawEventTransferProcess> rawEventTranssferHandler);
    void DispatchHatDpadKeyEvent(HdfRawInputEvent *inputEvent, int32_t keyCode, int32_t value, int64_t time,
        std::shared_ptr<RawEventTransferProcess> rawEventTranssferHandler);
#endif // OHOS_BUILD_ENABLE_KEYBOARD
    void ComsumeEvent(void *event, int64_t time);
    int32_t MapGamepadCodeToKeyCode(int32_t deviceId, int32_t code);
    bool HasDpadKeyDevice(int32_t deviceId);

private:
    struct DpadKeyCacheEntry {
        bool hasDpadKey{ false };
        std::string devName;
    };

    struct AxisFilterState {
        int32_t lastValue{ 0 };
    };

    std::unordered_set<int32_t> droppedDevices_;
    RawGamepadLayout layout_;
    std::shared_ptr<KeyEvent> keyEvent_;
    std::shared_ptr<AxisEvent> axisEvent_;
    std::shared_ptr<PointerEvent> pointerEvent_;

    // Protects runtime mutable states that may be touched by event thread and hotplug thread.
    mutable std::mutex stateMutex_;
    std::unordered_map<int64_t, int64_t> keyDownTimes_;
    std::unordered_map<int64_t, bool> activeAxes_;
    std::unordered_map<int64_t, int64_t> axisStartTimes_;
    struct HatState {
        int32_t x{ 0 };
        int32_t y{ 0 };
    };
    std::unordered_map<int32_t, HatState> hatStates_;
    std::mutex dpadKeyCacheMutex_;
    std::unordered_map<int32_t, DpadKeyCacheEntry> dpadKeyCache_;
    std::unordered_map<int64_t, AxisFilterState> axisFilterStates_;
    std::unordered_map<int32_t, AxisSnapshotState> axisSnapshots_;
};
} // namespace MMI
} // namespace OHOS

#endif // GAMEPAD_INPUT_MAPPER_H
