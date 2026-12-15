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
#include "keyboard_input_mapper.h"
#include "hdf_device_raw_event_manager.h"
#include "key_event_value_transformation.h"
#include "key_event_normalize.h"
#include "key_map_manager.h"
#include "input_device_manager.h"
#include "mmi_log.h"
#include "raw_event_handler.h"
#include <linux/input-event-codes.h>
#include <algorithm>
#include <map>

#undef MMI_LOG_DOMAIN
#define MMI_LOG_DOMAIN MMI_LOG_HANDLER
#undef MMI_LOG_TAG
#define MMI_LOG_TAG "KeyboardInputMapper"
#define KEY_VALUE_RELEASE 0
#define KEY_VALUE_DOWN 1
#define KEY_VALUE_REPEAT 2
#define INVALID_KEY_CODE (-1)
#define INVALID_LED_CODE (-1)
namespace OHOS {
namespace MMI {
namespace {
constexpr uint32_t DEFAULT_UNICODE = 0x0000;
constexpr int32_t UNKNOWN_KEY_INDEX = -1;

int32_t LockKeyToFunctionKey(int32_t keyCode)
{
    if (keyCode == KeyEvent::KEYCODE_CAPS_LOCK) {
        return KeyEvent::CAPS_LOCK_FUNCTION_KEY;
    }
    if (keyCode == KeyEvent::KEYCODE_NUM_LOCK) {
        return KeyEvent::NUM_LOCK_FUNCTION_KEY;
    }
    if (keyCode == KeyEvent::KEYCODE_SCROLL_LOCK) {
        return KeyEvent::SCROLL_LOCK_FUNCTION_KEY;
    }
    return KeyEvent::UNKNOWN_FUNCTION_KEY;
}

int32_t LockKeyToLedCode(int32_t keyCode)
{
    if (keyCode == KeyEvent::KEYCODE_CAPS_LOCK) {
        return LED_CAPSL;
    }
    if (keyCode == KeyEvent::KEYCODE_NUM_LOCK) {
        return LED_NUML;
    }
    if (keyCode == KeyEvent::KEYCODE_SCROLL_LOCK) {
        return LED_SCROLLL;
    }
    return INVALID_LED_CODE;
}

void SyncLocalLockKeyStateFromShared(bool &capsLockEnabled, bool &numLockEnabled, bool &scrollLockEnabled)
{
    auto sharedKeyEvent = KeyEventHdr->GetKeyEvent();
    if (sharedKeyEvent == nullptr) {
        return;
    }

    bool sharedCapsState = sharedKeyEvent->GetFunctionKey(KeyEvent::CAPS_LOCK_FUNCTION_KEY);
    bool sharedNumState = sharedKeyEvent->GetFunctionKey(KeyEvent::NUM_LOCK_FUNCTION_KEY);
    bool sharedScrollState = sharedKeyEvent->GetFunctionKey(KeyEvent::SCROLL_LOCK_FUNCTION_KEY);
    if (capsLockEnabled != sharedCapsState || numLockEnabled != sharedNumState ||
        scrollLockEnabled != sharedScrollState) {
        MMI_HILOGD("[LOCK_DIAG] sync raw lock state from shared caps:%{public}d->%{public}d "
            "num:%{public}d->%{public}d scroll:%{public}d->%{public}d",
            static_cast<int32_t>(capsLockEnabled), static_cast<int32_t>(sharedCapsState),
            static_cast<int32_t>(numLockEnabled), static_cast<int32_t>(sharedNumState),
            static_cast<int32_t>(scrollLockEnabled), static_cast<int32_t>(sharedScrollState));
    }
    capsLockEnabled = sharedCapsState;
    numLockEnabled = sharedNumState;
    scrollLockEnabled = sharedScrollState;
}

void SyncSharedKeyEventState(const std::vector<KeyEvent::KeyItem> &allPressedItems, bool capsLockEnabled,
    bool numLockEnabled, bool scrollLockEnabled)
{
    auto sharedKeyEvent = KeyEventHdr->GetKeyEvent();
    if (sharedKeyEvent == nullptr) {
        return;
    }
    sharedKeyEvent->SetKeyItem(allPressedItems);
    sharedKeyEvent->SetFunctionKey(KeyEvent::CAPS_LOCK_FUNCTION_KEY, capsLockEnabled);
    sharedKeyEvent->SetFunctionKey(KeyEvent::NUM_LOCK_FUNCTION_KEY, numLockEnabled);
    sharedKeyEvent->SetFunctionKey(KeyEvent::SCROLL_LOCK_FUNCTION_KEY, scrollLockEnabled);
    sharedKeyEvent->SetKeyIntention(KeyItemsTransKeyIntention(allPressedItems));
}

} // namespace

void KeyboardInputMapper::OnRawEvent(void *event, int64_t time)
{
    if (event == nullptr) {
        MMI_HILOGE("OnRawEvent: event is nullptr");
        return;
    }

    const HdfRawInputEvent *inputEvent = static_cast<const HdfRawInputEvent *>(event);

    if (inputEvent->type == EV_SYN && inputEvent->code == SYN_DROPPED) {
        const auto pressed = pressedKeyItems_;
        for (const auto &item : pressed) {
            DispatchKeyEvent(item.GetKeyCode(), KeyEvent::KEY_ACTION_UP, time, inputEvent->deviceId, false);
        }
        return;
    }
    if (inputEvent->type != EV_KEY) {
        return;
    }

    HandleKey(*inputEvent, time);
}

bool KeyboardInputMapper::IsLockKey(int32_t keyCode) const
{
    return (keyCode == KeyEvent::KEYCODE_CAPS_LOCK) || (keyCode == KeyEvent::KEYCODE_NUM_LOCK) ||
        (keyCode == KeyEvent::KEYCODE_SCROLL_LOCK);
}

bool KeyboardInputMapper::UpdateLockKeyState(int32_t keyCode)
{
    bool *lockState = nullptr;
    if (keyCode == KeyEvent::KEYCODE_CAPS_LOCK) {
        lockState = &capsLockEnabled_;
    } else if (keyCode == KeyEvent::KEYCODE_NUM_LOCK) {
        lockState = &numLockEnabled_;
    } else if (keyCode == KeyEvent::KEYCODE_SCROLL_LOCK) {
        lockState = &scrollLockEnabled_;
    } else {
        return false;
    }

    *lockState = !(*lockState);
    auto sharedKeyEvent = KeyEventHdr->GetKeyEvent();
    if (sharedKeyEvent != nullptr) {
        sharedKeyEvent->SetFunctionKey(LockKeyToFunctionKey(keyCode), *lockState);
    }
    return *lockState;
}

void KeyboardInputMapper::HandleKey(const HdfRawInputEvent &inputEvent, int64_t time)
{
    if (inputEvent.value != KEY_VALUE_RELEASE && inputEvent.value != KEY_VALUE_DOWN &&
        inputEvent.value != KEY_VALUE_REPEAT) {
        return;
    }

    if (inputEvent.code < 0 || inputEvent.code > KEY_MAX) {
        return;
    }
    int32_t keyCode = KeyMapMgr->TransferDeviceKeyValue(
        INPUT_DEV_MGR->GetLibinputDevice(inputEvent.deviceId), inputEvent.code);
    if (keyCode == INVALID_KEY_CODE) {
        return;
    }

    if (inputEvent.value == KEY_VALUE_REPEAT && FindPressedKeyIndex(keyCode) == UNKNOWN_KEY_INDEX) {
        return;
    }

    SyncLocalLockKeyStateFromShared(capsLockEnabled_, numLockEnabled_, scrollLockEnabled_);

    int32_t keyAction = (inputEvent.value == KEY_VALUE_RELEASE) ? KeyEvent::KEY_ACTION_UP : KeyEvent::KEY_ACTION_DOWN;
    bool isRepeat = (inputEvent.value == KEY_VALUE_REPEAT);

    if (IsLockKey(keyCode)) {
        HandleLockKey(keyCode, inputEvent.value, time, inputEvent.deviceId);
        return;
    }

    DispatchKeyEvent(keyCode, keyAction, time, inputEvent.deviceId, isRepeat);
}

void KeyboardInputMapper::HandleLockKey(int32_t keyCode, int32_t keyValue, int64_t time, int32_t deviceId)
{
    if (keyValue == KEY_VALUE_REPEAT) {
        return;
    }

    if (keyValue == KEY_VALUE_DOWN) {
        bool newState = UpdateLockKeyState(keyCode);
        UpdateLockKeyLed(deviceId, keyCode, newState);
        DispatchKeyEvent(keyCode, KeyEvent::KEY_ACTION_DOWN, time, deviceId, false);
        return;
    }

    if (keyValue == KEY_VALUE_RELEASE) {
        DispatchKeyEvent(keyCode, KeyEvent::KEY_ACTION_UP, time, deviceId, false);
        return;
    }
}

void KeyboardInputMapper::UpdateLockKeyLed(int32_t deviceId, int32_t keyCode, bool enable)
{
    int32_t ledCode = LockKeyToLedCode(keyCode);
    if (ledCode == INVALID_LED_CODE) {
        return;
    }

    int32_t ret = RAW_EVENT_HANDLER->SetLedState(deviceId,
        static_cast<uint32_t>(ledCode), enable);
    if (ret != HDF_SUCCESS) {
        MMI_HILOGD("Failed to sync lock-key LED, deviceId:%{public}d ret:%{public}d", deviceId, ret);
    }
}

std::shared_ptr<KeyEvent> KeyboardInputMapper::CreateKeyEvent(int32_t keyCode, int32_t keyAction,
    int64_t time, int32_t deviceId, bool isRepeat) const
{
    auto keyEvent = KeyEvent::Create();
    if (keyEvent == nullptr) {
        return nullptr;
    }

    keyEvent->UpdateId();
    keyEvent->SetKeyCode(keyCode);
    keyEvent->SetKeyAction(keyAction);
    keyEvent->SetAction(keyAction);
    keyEvent->SetActionTime(time);
    keyEvent->SetDeviceId(deviceId);
    keyEvent->SetSourceType(InputEvent::SOURCE_TYPE_UNKNOWN);
    // Hardware repeat events must not start injected-key auto repeat.
    keyEvent->SetRepeatKey(isRepeat);

    int64_t actionStartTime = time;
    if (!pressedKeyItems_.empty()) {
        auto firstPressedKey = std::min_element(pressedKeyItems_.cbegin(), pressedKeyItems_.cend(),
            [](const KeyEvent::KeyItem &lhs, const KeyEvent::KeyItem &rhs) {
                return lhs.GetDownTime() < rhs.GetDownTime();
            });
        actionStartTime = firstPressedKey->GetDownTime();
    }
    keyEvent->SetActionStartTime(actionStartTime);
    keyEvent->SetFunctionKey(KeyEvent::CAPS_LOCK_FUNCTION_KEY, capsLockEnabled_);
    keyEvent->SetFunctionKey(KeyEvent::NUM_LOCK_FUNCTION_KEY, numLockEnabled_);
    keyEvent->SetFunctionKey(KeyEvent::SCROLL_LOCK_FUNCTION_KEY, scrollLockEnabled_);
    return keyEvent;
}

void KeyboardInputMapper::DispatchKeyEvent(int32_t keyCode, int32_t keyAction, int64_t time, int32_t deviceId,
    bool isRepeat)
{
    auto keyEvent = CreateKeyEvent(keyCode, keyAction, time, deviceId, isRepeat);
    if (keyEvent == nullptr) {
        return;
    }
    auto sharedKeyEvent = KeyEventHdr->GetKeyEvent();
    std::vector<KeyEvent::KeyItem> allPressedItems;
    if (sharedKeyEvent != nullptr) {
        allPressedItems = sharedKeyEvent->GetKeyItems();
        allPressedItems.erase(std::remove_if(allPressedItems.begin(), allPressedItems.end(),
            [deviceId](const auto &entry) { return entry.GetDeviceId() == deviceId; }), allPressedItems.end());
    }
    keyEvent->SetKeyItem(allPressedItems);
    FillPressedKeyItems(keyEvent);

    KeyEvent::KeyItem item;
    item.SetKeyCode(keyCode);
    item.SetDeviceId(deviceId);
    int32_t pressedKeyIndex = FindPressedKeyIndex(keyCode);
    int64_t downTime = (pressedKeyIndex == UNKNOWN_KEY_INDEX) ? time : pressedKeyItems_[pressedKeyIndex].GetDownTime();
    item.SetDownTime(downTime);
    item.SetPressed(keyAction == KeyEvent::KEY_ACTION_DOWN);
    item.SetUnicode((keyAction == KeyEvent::KEY_ACTION_DOWN) ?
        KeyMapMgr->KeyCodeToUnicode(keyCode, keyEvent) : DEFAULT_UNICODE);
    if (keyAction == KeyEvent::KEY_ACTION_DOWN) {
        keyEvent->AddPressedKeyItems(item);
    } else {
        keyEvent->RemoveReleasedKeyItems(item);
        keyEvent->AddPressedKeyItems(item);
    }

    keyEvent->SetKeyIntention(KeyItemsTransKeyIntention(keyEvent->GetKeyItems()));
    UpdatePressedKeyState(item, keyAction);
    allPressedItems.insert(allPressedItems.end(), pressedKeyItems_.begin(), pressedKeyItems_.end());
    SyncSharedKeyEventState(allPressedItems, capsLockEnabled_, numLockEnabled_, scrollLockEnabled_);
    auto rawEventTransferProcess = RAW_EVENT_HANDLER->GetRawEventTransProcess();
    if (rawEventTransferProcess == nullptr) {
        return;
    }
    rawEventTransferProcess->HandleKeyEvent(keyEvent);
}

int32_t KeyboardInputMapper::FindPressedKeyIndex(int32_t keyCode) const
{
    auto iter = std::find_if(pressedKeyItems_.cbegin(), pressedKeyItems_.cend(),
        [keyCode](const KeyEvent::KeyItem &item) { return item.GetKeyCode() == keyCode; });
    if (iter == pressedKeyItems_.cend()) {
        return UNKNOWN_KEY_INDEX;
    }
    return static_cast<int32_t>(std::distance(pressedKeyItems_.cbegin(), iter));
}

void KeyboardInputMapper::FillPressedKeyItems(const std::shared_ptr<KeyEvent> &keyEvent) const
{
    if (keyEvent == nullptr) {
        return;
    }

    for (const auto &item : pressedKeyItems_) {
        keyEvent->AddKeyItem(item);
    }
}

void KeyboardInputMapper::UpdatePressedKeyState(const KeyEvent::KeyItem &item, int32_t keyAction)
{
    int32_t pressedKeyIndex = FindPressedKeyIndex(item.GetKeyCode());
    if (keyAction == KeyEvent::KEY_ACTION_DOWN) {
        if (pressedKeyIndex == UNKNOWN_KEY_INDEX) {
            pressedKeyItems_.push_back(item);
        }
        return;
    }

    if (pressedKeyIndex != UNKNOWN_KEY_INDEX) {
        pressedKeyItems_.erase(pressedKeyItems_.begin() + pressedKeyIndex);
    }
}

} // namespace MMI
} // namespace OHOS
