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

#ifndef TOUCH_PAD_MOTION_ACCUMULATOR_H
#define TOUCH_PAD_MOTION_ACCUMULATOR_H

#include "multi_touch_motion_accumulator.h"

namespace OHOS {
namespace MMI {
// Both raw touch devices use the same bounded Linux multi-touch slot protocol.
using TouchPadMotionAccumulator = MultiTouchMotionAccumulator;
} // namespace MMI
} // namespace OHOS
#endif // TOUCH_PAD_MOTION_ACCUMULATOR_H
