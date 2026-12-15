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
#include "mouse_input_mapper.h"
#include "raw_event_handler.h"
#include "mouse_event_interface.h"
#include "mmi_transform.h"
#include "input_windows_manager.h"
#include <ctime>
#include <cstdint>
#include <linux/input-event-codes.h>
#include <cmath>
#include <mutex>
#include <algorithm>
#include <limits>

#undef MMI_LOG_TAG
#define MMI_LOG_TAG "MouseInputMapper"

namespace OHOS {
namespace MMI {
namespace {
constexpr int32_t POINTER_ID_MOUSE = 0;

int32_t ClampRawDelta(double value)
{
    return static_cast<int32_t>(std::clamp(value, static_cast<double>(std::numeric_limits<int32_t>::min()),
        static_cast<double>(std::numeric_limits<int32_t>::max())));
}
} // namespace

MouseInputMapper::MouseInputMapper()
    : pointerEvent_(nullptr),
      deviceId_(0),
      downTime_(0),
      isScrolling_(false),
      axisTimerId_(-1),
      lastWheel_(0),
      lastHWheel_(0)
{
    lastPressedButtons_.clear();
}

MouseInputMapper::~MouseInputMapper()
{
    ResetAxisTimer();
}

void MouseInputMapper::OnRawEvent(void *event, int64_t time)
{
    if (event == nullptr) {
        return;
    }

    HdfRawInputEvent *inputEvent = static_cast<HdfRawInputEvent *>(event);

    RawEvent rawEvent{};
    rawEvent.deviceId = inputEvent->deviceId;
    rawEvent.code = inputEvent->code;
    rawEvent.type = inputEvent->type;
    rawEvent.value = inputEvent->value;
    rawEvent.when = GetSysClockTime();
    rawEvent.readTime = rawEvent.when;
    deviceId_ = inputEvent->deviceId;

    if (inputEvent->type == EV_SYN && inputEvent->code == SYN_DROPPED) {
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        mouseInputMotionAccumulator_.Reset();
        frame_ = {};
        auto handler = RAW_EVENT_HANDLER->GetRawEventTransProcess();
        for (int32_t button : lastPressedButtons_) {
            auto released = OnMouseEvent(time, PointerEvent::POINTER_ACTION_BUTTON_UP, button);
            if (released != nullptr && handler != nullptr) {
                handler->HandlePointerEvent(released);
            }
        }
        lastPressedButtons_.clear();
        ResetAxisTimer();
        DispatchAxisEnd();
        return;
    }
    mouseInputMotionAccumulator_.Process(&rawEvent);
    if (inputEvent->type == EV_SYN && inputEvent->code == SYN_REPORT) {
        Sync(rawEvent.when, rawEvent.readTime);
    }
}

std::shared_ptr<PointerEvent> MouseInputMapper::OnMouseEvent(int64_t when, int32_t action, int32_t triggerBtn)
{
    if (pointerEvent_ == nullptr) {
        pointerEvent_ = PointerEvent::Create();
        if (pointerEvent_ == nullptr) {
            return nullptr;
        }
    }
    pointerEvent_->Reset();

    PointerEvent::PointerItem item;
    item.SetPointerId(POINTER_ID_MOUSE);

    pointerEvent_->SetPointerAction(action);

    HandleMotion(item);
    HandleButton(item, triggerBtn);
    if (action == PointerEvent::POINTER_ACTION_AXIS_BEGIN || action == PointerEvent::POINTER_ACTION_AXIS_UPDATE) {
        HandleAxis(item);
    }
    HandlePost(item, when);
    pointerEvent_->AddPointerItem(item);

    return pointerEvent_;
}

void MouseInputMapper::HandleMotion(PointerEvent::PointerItem &pointerItem)
{
    int32_t pressedButtonId = frame_.pressedButtons.empty() ?
        PointerEvent::BUTTON_NONE : *frame_.pressedButtons.begin();
    pointerEvent_->SetButtonId(MapButton(pressedButtonId));
    pointerItem.SetPressed(!frame_.pressedButtons.empty());
    CursorPosition cursorPos = WIN_MGR->GetCursorPos();
    auto displayInfo = WIN_MGR->GetPhysicalDisplay(cursorPos.displayId);
    if (displayInfo == nullptr) {
        return;
    }
    auto delta = SimpleTransform<double>::RotateDirection(displayInfo->direction).Reset(
        { static_cast<double>(frame_.relX), static_cast<double>(frame_.relY) });
    int32_t currentDisplayId = cursorPos.displayId;
    double absX = cursorPos.cursorPos.x + delta.x;
    double absY = cursorPos.cursorPos.y + delta.y;
    WIN_MGR->UpdateAndAdjustMouseLocation(currentDisplayId, absX, absY);
    pointerItem.SetRawDx(ClampRawDelta(delta.x));
    pointerItem.SetRawDy(ClampRawDelta(delta.y));
    frame_.relX = 0;
    frame_.relY = 0;
}

int32_t MouseInputMapper::MapButton(int32_t button)
{
    int32_t userId = WIN_MGR->FindDisplayUserId(WIN_MGR->GetCursorPos().displayId);
    int32_t primaryButton = MouseEventHdr->GetMousePrimaryButton(userId);
    if (primaryButton == RIGHT_BUTTON) {
        if (button == PointerEvent::MOUSE_BUTTON_LEFT) {
            return PointerEvent::MOUSE_BUTTON_RIGHT;
        }
        if (button == PointerEvent::MOUSE_BUTTON_RIGHT) {
            return PointerEvent::MOUSE_BUTTON_LEFT;
        }
    }
    return button;
}

void MouseInputMapper::HandleButton(PointerEvent::PointerItem &pointerItem, int32_t triggerBtn)
{
    constexpr int32_t validDisplayIdStart = 0;
    pointerEvent_->ClearButtonPressed();

    const auto &currentButtons = frame_.pressedButtons;
    for (auto btn : currentButtons) {
        pointerEvent_->SetButtonPressed(MapButton(btn));
    }
    if (triggerBtn != PointerEvent::BUTTON_NONE) {
        pointerEvent_->SetButtonId(MapButton(triggerBtn));
    }

    if (triggerBtn != PointerEvent::BUTTON_NONE) {
        CursorPosition cursorPos = WIN_MGR->GetCursorPos();
        if (cursorPos.displayId >= validDisplayIdStart) {
            auto displayInfo = WIN_MGR->GetPhysicalDisplay(cursorPos.displayId);
            if (displayInfo != nullptr && cursorPos.direction != displayInfo->direction) {
                WIN_MGR->UpdateAndAdjustMouseLocation(cursorPos.displayId, cursorPos.cursorPos.x,
                    cursorPos.cursorPos.y);
            }
        }
    }
}

void MouseInputMapper::DispatchAxisEnd()
{
    if (!isScrolling_) {
        return;
    }
    if (pointerEvent_ == nullptr) {
        return;
    }

    pointerEvent_->SetPointerAction(PointerEvent::POINTER_ACTION_AXIS_END);
    pointerEvent_->SetAxisEventType(PointerEvent::AXIS_EVENT_TYPE_SCROLL);
    pointerEvent_->SetAxisValue(PointerEvent::AXIS_TYPE_SCROLL_VERTICAL, 0);
    pointerEvent_->SetAxisValue(PointerEvent::AXIS_TYPE_SCROLL_HORIZONTAL, 0);
    pointerEvent_->SetSourceType(PointerEvent::SOURCE_TYPE_MOUSE);
    pointerEvent_->SetDeviceId(deviceId_);
    pointerEvent_->UpdateId();

    auto handler = RAW_EVENT_HANDLER->GetRawEventTransProcess();
    if (handler != nullptr) {
        handler->HandlePointerEvent(pointerEvent_);
    }

    isScrolling_ = false;
    lastWheel_ = 0;
    lastHWheel_ = 0;
}

void MouseInputMapper::StartAxisTimer()
{
    constexpr int32_t axisTimerTimeoutMs = 100;
    constexpr int32_t timerOnce = 1;
    if (axisTimerId_ < 0) {
        axisTimerId_ = TimerMgr->AddTimer(axisTimerTimeoutMs, timerOnce, [this]() {
            std::lock_guard<std::recursive_mutex> lock(mutex_);
            axisTimerId_ = -1;
            DispatchAxisEnd();
        });
    } else {
        TimerMgr->ResetTimer(axisTimerId_);
    }
}

void MouseInputMapper::ResetAxisTimer()
{
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (axisTimerId_ >= 0) {
        TimerMgr->RemoveTimer(axisTimerId_);
        axisTimerId_ = -1;
    }
}

void MouseInputMapper::HandleAxis(PointerEvent::PointerItem &pointerItem)
{
    constexpr int32_t minRows = 1;
    constexpr int32_t maxRows = 100;
    int32_t userId = WIN_MGR->FindDisplayUserId(WIN_MGR->GetCursorPos().displayId);
    int32_t rows = std::clamp(MouseEventHdr->GetMouseScrollRows(userId), minRows, maxRows);
    double wheel = frame_.wheel * rows;
    double hwheel = frame_.hWheel * rows;
    if (wheel == 0 && hwheel == 0) {
        return;
    }

    SetAxisValues(wheel, hwheel, rows);

    if (IsScrollDirectionChanged(wheel, hwheel)) {
        ResetScrollState();
    }

    UpdateScrollState(wheel, hwheel);
}

void MouseInputMapper::SetAxisValues(double wheel, double hwheel, int32_t rows)
{
    pointerEvent_->ClearAxisValue();
    pointerEvent_->SetAxisEventType(PointerEvent::AXIS_EVENT_TYPE_SCROLL);
    pointerEvent_->SetScrollRows(rows);
    if (wheel != 0) {
        pointerEvent_->SetAxisValue(PointerEvent::AXIS_TYPE_SCROLL_VERTICAL, wheel);
    }
    if (hwheel != 0) {
        pointerEvent_->SetAxisValue(PointerEvent::AXIS_TYPE_SCROLL_HORIZONTAL, hwheel);
    }
}

bool MouseInputMapper::IsScrollDirectionChanged(double wheel, double hwheel) const
{
    int32_t signY = (wheel > 0) - (wheel < 0);
    int32_t signX = (hwheel > 0) - (hwheel < 0);
    int32_t lastSignY = (lastWheel_ > 0) - (lastWheel_ < 0);
    int32_t lastSignX = (lastHWheel_ > 0) - (lastHWheel_ < 0);
    return (signY != 0 && lastSignY != 0 && signY != lastSignY) || (signX != 0 && lastSignX != 0 && signX != lastSignX);
}

void MouseInputMapper::ResetScrollState()
{
    MMI_HILOGD("Scroll direction changed");
    isScrolling_ = false;
    lastWheel_ = 0;
    lastHWheel_ = 0;
    ResetAxisTimer();
}

void MouseInputMapper::UpdateScrollState(double wheel, double hwheel)
{
    if (!isScrolling_) {
        isScrolling_ = true;
    }
    StartAxisTimer();
    if (wheel != 0) {
        lastWheel_ = wheel;
    }
    if (hwheel != 0) {
        lastHWheel_ = hwheel;
    }
}

void MouseInputMapper::HandlePost(PointerEvent::PointerItem &pointerItem, int64_t when)
{
    constexpr int32_t invalidWindowId = -1;
    auto mouseInfo = WIN_MGR->GetMouseInfo();
    pointerItem.SetDisplayX(mouseInfo.physicalX);
    pointerItem.SetDisplayY(mouseInfo.physicalY);
    pointerItem.SetDisplayXPos(static_cast<double>(mouseInfo.physicalX));
    pointerItem.SetDisplayYPos(static_cast<double>(mouseInfo.physicalY));
    pointerItem.SetWindowX(0);
    pointerItem.SetWindowY(0);
    pointerItem.SetWindowXPos(0.0);
    pointerItem.SetWindowYPos(0.0);

    pointerItem.SetPressed(!frame_.pressedButtons.empty());
    int64_t now = GetSysClockTime();
    if (pointerEvent_->GetPointerAction() == PointerEvent::POINTER_ACTION_BUTTON_DOWN) {
        downTime_ = now;
    }
    pointerItem.SetDownTime(downTime_);
    pointerItem.SetWidth(0);
    pointerItem.SetHeight(0);
    pointerItem.SetPressure(0);
    pointerItem.SetToolType(PointerEvent::TOOL_TYPE_MOUSE);

    pointerEvent_->UpdateId();
    pointerEvent_->SetSourceType(PointerEvent::SOURCE_TYPE_MOUSE);
    pointerEvent_->SetActionTime(now);
    pointerEvent_->SetActionStartTime(now);
    pointerEvent_->SetDeviceId(deviceId_);
    pointerEvent_->SetPointerId(POINTER_ID_MOUSE);
    pointerEvent_->SetTargetDisplayId(mouseInfo.displayId);
    pointerEvent_->SetTargetWindowId(invalidWindowId);
    pointerEvent_->SetAgentWindowId(invalidWindowId);
    pointerEvent_->SetSensorInputTime(when);
}

void MouseInputMapper::Sync(int64_t when, int64_t readtime)
{
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    frame_ = mouseInputMotionAccumulator_.TakeFrame();
    auto handler = RAW_EVENT_HANDLER->GetRawEventTransProcess();
    if (handler == nullptr) {
        lastPressedButtons_ = frame_.pressedButtons;
        return;
    }
    auto dispatch = [this, when, &handler](int32_t action, int32_t button) {
        auto event = OnMouseEvent(when, action, button);
        if (event == nullptr) {
            return;
        }
#ifdef OHOS_BUILD_ENABLE_KEYBOARD
        auto keyEvent = KeyEventHdr->GetKeyEvent();
        if (keyEvent != nullptr) {
            event->SetPressedKeys(keyEvent->GetPressedKeys());
        }
#endif // OHOS_BUILD_ENABLE_KEYBOARD
        handler->HandlePointerEvent(event);
    };
    for (int32_t button : frame_.pressedButtons) {
        if (lastPressedButtons_.count(button) == 0) {
            dispatch(PointerEvent::POINTER_ACTION_BUTTON_DOWN, button);
        }
    }
    for (int32_t button : lastPressedButtons_) {
        if (frame_.pressedButtons.count(button) == 0) {
            dispatch(PointerEvent::POINTER_ACTION_BUTTON_UP, button);
        }
    }
    lastPressedButtons_ = frame_.pressedButtons;
    if (frame_.wheel != 0 || frame_.hWheel != 0) {
        if (IsScrollDirectionChanged(frame_.wheel, frame_.hWheel)) {
            DispatchAxisEnd();
        }
        dispatch(isScrolling_ ? PointerEvent::POINTER_ACTION_AXIS_UPDATE : PointerEvent::POINTER_ACTION_AXIS_BEGIN,
            PointerEvent::BUTTON_NONE);
    } else if (frame_.relX != 0 || frame_.relY != 0) {
        dispatch(PointerEvent::POINTER_ACTION_MOVE, PointerEvent::BUTTON_NONE);
    }
}
} // namespace MMI
} // namespace OHOS
