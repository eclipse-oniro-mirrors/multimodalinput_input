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

#ifndef RAW_INPUT_CAPABILITY_H
#define RAW_INPUT_CAPABILITY_H

#include <cstdint>
#include <limits>
#include <vector>

namespace OHOS {
namespace MMI {
namespace RawInputCapability {
// HDI serializes capability words as uint64_t, independently of userspace long.
inline bool IsBitSet(const std::vector<uint64_t> &words, int32_t bit)
{
    if (bit < 0) {
        return false;
    }
    constexpr uint32_t wordBits = std::numeric_limits<uint64_t>::digits;
    const auto index = static_cast<uint32_t>(bit) / wordBits;
    return index < words.size() && (words[index] & (uint64_t { 1 } << (bit % wordBits))) != 0;
}
} // namespace RawInputCapability
} // namespace MMI
} // namespace OHOS
#endif // RAW_INPUT_CAPABILITY_H
