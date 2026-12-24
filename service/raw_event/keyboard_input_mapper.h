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
#ifndef KEYBOARD_INPUT_MAPPER_H
#define KEYBOARD_INPUT_MAPPER_H

#include "input_mapper.h"
#include "key_event.h"
#include <linux/input-event-codes.h>
#include <vector>
#include <unordered_map>

namespace OHOS {
namespace MMI {
// Shared raw event type from RawEventReader / HdfEventCallback.
struct HdfRawInputEvent;

class KeyboardInputMapper : public InputMapper {
public:
    KeyboardInputMapper() = default;
    ~KeyboardInputMapper() override = default;

    // Called by RawEventTransferProcess::OnRawEvent for KEYBOARD devices
    void OnRawEvent(void *event, int64_t time) override;

private:
    // Translate linux keycode → OHOS KeyEvent keycode and dispatch
    void HandleKey(const HdfRawInputEvent &inputEvent, int64_t time);
    bool IsLockKey(int32_t keyCode) const;
    bool UpdateLockKeyState(int32_t keyCode);
    std::shared_ptr<KeyEvent> CreateKeyEvent(int32_t keyCode, int32_t keyAction, int64_t time,
        int32_t deviceId, bool isRepeat) const;
    void DispatchKeyEvent(int32_t keyCode, int32_t keyAction, int64_t time, int32_t deviceId, bool isRepeat);
    int32_t FindPressedKeyIndex(int32_t keyCode) const;
    void UpdateLockKeyLed(int32_t deviceId, int32_t keyCode, bool enable);
    void FillPressedKeyItems(const std::shared_ptr<KeyEvent> &keyEvent) const;
    void UpdatePressedKeyState(const KeyEvent::KeyItem &item, int32_t keyAction);

    std::vector<KeyEvent::KeyItem> pressedKeyItems_{};
    bool capsLockEnabled_{ false };
    bool numLockEnabled_{ false };
    bool scrollLockEnabled_{ false };

    void HandleLockKey(int32_t keyCode, int32_t keyValue, int64_t time, int32_t deviceId);
};
} // namespace MMI
} // namespace OHOS
#endif // KEYBOARD_INPUT_MAPPER_H
