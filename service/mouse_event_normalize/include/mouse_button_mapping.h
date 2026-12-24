/*
 * Copyright (c) 2021-2026 Huawei Device Co., Ltd.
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

#ifndef MOUSE_BUTTON_MAPPING_H
#define MOUSE_BUTTON_MAPPING_H

#include <array>
#include <cstdint>
#include <utility>
#include <linux/input-event-codes.h>
#include "pointer_event.h"

namespace OHOS {
namespace MMI {
#ifdef OHOS_BUILD_ENABLE_WATCH
inline constexpr std::array<std::pair<uint32_t, int32_t>, 0> MOUSE_BUTTON_MAPPINGS {};
#else
inline constexpr std::array<std::pair<uint32_t, int32_t>, 8> MOUSE_BUTTON_MAPPINGS {{
    { BTN_LEFT, PointerEvent::MOUSE_BUTTON_LEFT },
    { BTN_RIGHT, PointerEvent::MOUSE_BUTTON_RIGHT },
    { BTN_MIDDLE, PointerEvent::MOUSE_BUTTON_MIDDLE },
    { BTN_SIDE, PointerEvent::MOUSE_BUTTON_SIDE },
    { BTN_EXTRA, PointerEvent::MOUSE_BUTTON_EXTRA },
    { BTN_FORWARD, PointerEvent::MOUSE_BUTTON_FORWARD },
    { BTN_BACK, PointerEvent::MOUSE_BUTTON_BACK },
    { BTN_TASK, PointerEvent::MOUSE_BUTTON_TASK },
}};
#endif // OHOS_BUILD_ENABLE_WATCH

// Pure conversion shared by the RAW path and the lazily loaded mouse module.
inline int32_t MapMouseButton(uint32_t nativeCode)
{
    for (const auto &mapping : MOUSE_BUTTON_MAPPINGS) {
        if (mapping.first == nativeCode) {
            return mapping.second;
        }
    }
    return PointerEvent::BUTTON_NONE;
}
} // namespace MMI
} // namespace OHOS
#endif // MOUSE_BUTTON_MAPPING_H
