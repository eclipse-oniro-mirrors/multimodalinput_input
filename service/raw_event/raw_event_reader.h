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

#ifndef RAW_EVENT_READER_H
#define RAW_EVENT_READER_H

#include <array>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <vector>
#include "device_event_lable.h"

namespace OHOS {
namespace MMI {
struct HdfRawInputEvent {
    // HDI index in the reader queue; replaced with a confirmed MMI ID before mapper dispatch.
    int32_t deviceId{ 0 };
    int32_t type{ 0 };
    int32_t code{ 0 };
    int32_t value{ 0 };
    uint64_t sensorTime{ 0 };
    int64_t readTime{ 0 };
    uint64_t deviceGeneration{ 0 };
};

class RawEventReader {
public:
    RawEventReader() = default;
    ~RawEventReader();

    bool WriteEvents(const std::vector<HdfRawInputEvent> &events);
    void ConsumerFunc();
    void Stop();

private:
    // Reserve at most one DROPPED/REPORT pair per HDI device beyond this normal queue budget.
    static constexpr size_t maxPendingEvents = 4096;
    static constexpr size_t maxBatchEvents = 256;
    struct QueueState {
        std::mutex mutex;
        std::condition_variable condition;
        std::deque<HdfRawInputEvent> events;
        std::array<bool, MAX_INPUT_DEV_NUM> dropping{};
        std::array<bool, MAX_INPUT_DEV_NUM> dropQueued{};
        uint64_t ingressEpoch{ 0 };
        bool running{ true };
        bool batchComplete{ true };
    };
    static void MarkOverflow(QueueState &state, const HdfRawInputEvent &first, const HdfRawInputEvent &last);
    static void PostBatchWithRetry(const std::shared_ptr<QueueState> &state,
        std::unique_lock<std::mutex> &lock, const std::vector<HdfRawInputEvent> &events);
    std::shared_ptr<QueueState> state_{ std::make_shared<QueueState>() };
};
} // namespace MMI
} // namespace OHOS
#endif // RAW_EVENT_READER_H
