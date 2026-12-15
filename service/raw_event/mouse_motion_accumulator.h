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
#ifndef MOUSE_MOTION_ACCUMULATOR_H
#define MOUSE_MOTION_ACCUMULATOR_H

#include <cstdint>
#include <mutex>
#include <unordered_set>

namespace OHOS {
namespace MMI {
struct RawEvent;

class MouseInputMotionAccumulator {
public:
    struct Frame {
        int32_t relX{ 0 };
        int32_t relY{ 0 };
        double wheel{ 0 };
        double hWheel{ 0 };
        std::unordered_set<int32_t> pressedButtons;
    };

    void Process(const RawEvent *rawEvent);
    Frame TakeFrame();
    void Reset();

private:
    std::mutex mutex_;
    Frame frame_;
    int32_t highResWheel_{ 0 };
    int32_t highResHWheel_{ 0 };
    bool hasHighResWheel_{ false };
    bool hasHighResHWheel_{ false };
};
} // namespace MMI
} // namespace OHOS
#endif // MOUSE_MOTION_ACCUMULATOR_H
