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

#include "raw_event_reader.h"

#include <algorithm>
#include <linux/input-event-codes.h>
#include "raw_event_handler.h"

namespace OHOS {
namespace MMI {
RawEventReader::~RawEventReader()
{
    Stop();
}

// Called with state.mutex held, after rejecting the whole incoming batch.
void RawEventReader::MarkOverflow(QueueState &state, const HdfRawInputEvent &first, const HdfRawInputEvent &last)
{
    if (!state.dropQueued[first.deviceId]) {
        HdfRawInputEvent dropped = first;
        dropped.type = EV_SYN;
        dropped.code = SYN_DROPPED;
        dropped.value = 0;
        state.events.push_back(dropped);
        // The reader discards the damaged frame; the boundary resumes mapper delivery.
        dropped.code = SYN_REPORT;
        state.events.push_back(dropped);
        state.dropQueued[first.deviceId] = true;
        MMI_HILOGW("Raw input queue full, resetting device:%{public}d", first.deviceId);
    }
    state.dropping[first.deviceId] = last.type != EV_SYN || last.code != SYN_REPORT;
    state.condition.notify_all();
}

bool RawEventReader::WriteEvents(const std::vector<HdfRawInputEvent> &events)
{
    if (events.empty()) {
        return true;
    }
    const auto &first = events.front();
    if (first.deviceId < 0 || first.deviceId >= MAX_INPUT_DEV_NUM) {
        return false;
    }
    auto state = state_;
    std::lock_guard<std::mutex> lock(state->mutex);
    if (!state->running) {
        return false;
    }
    ++state->ingressEpoch;
    auto begin = events.begin();
    if (state->dropping[first.deviceId]) {
        begin = std::find_if(begin, events.end(), [](const auto &event) {
            return event.type == EV_SYN && event.code == SYN_REPORT;
        });
        if (begin == events.end()) {
            state->condition.notify_all();
            return false;
        }
        state->dropping[first.deviceId] = false;
        ++begin;
    }
    const size_t count = static_cast<size_t>(events.end() - begin);
    const size_t available = maxPendingEvents - std::min(state->events.size(), maxPendingEvents);
    if (count > available) {
        MarkOverflow(*state, first, events.back());
        return false;
    }
    if (count != 0) {
        state->events.insert(state->events.end(), begin, events.end());
        state->dropQueued[first.deviceId] = false;
    }
    state->condition.notify_all();
    return true;
}

void RawEventReader::ConsumerFunc()
{
    auto state = state_;
    std::unique_lock<std::mutex> lock(state->mutex);
    while (state->running) {
        state->condition.wait(lock, [&state] { return !state->running || !state->events.empty(); });
        if (!state->running) {
            return;
        }
        size_t count = std::min(state->events.size(), maxBatchEvents);
        std::vector<HdfRawInputEvent> events;
        events.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            events.push_back(state->events.front());
            state->events.pop_front();
        }
        PostBatchWithRetry(state, lock, events);
        // At most one delegate task is in flight. Stop also releases this wait.
        state->condition.wait(lock, [&state] { return !state->running || state->batchComplete; });
    }
}

// The caller retains the same lock and batch until it is accepted or stopped.
void RawEventReader::PostBatchWithRetry(const std::shared_ptr<QueueState> &state,
    std::unique_lock<std::mutex> &lock, const std::vector<HdfRawInputEvent> &events)
{
    bool posted = false;
    while (state->running && !posted) {
        uint64_t ingressEpoch = state->ingressEpoch;
        state->batchComplete = false;
        lock.unlock();
        posted = RAW_EVENT_HANDLER->PostEvents(events, [state] {
            std::lock_guard<std::mutex> guard(state->mutex);
            state->batchComplete = true;
            state->condition.notify_all();
        });
        lock.lock();
        if (!posted) {
            // Keep this bounded batch in order; retry only after ingress or shutdown.
            state->condition.wait(lock, [&state, ingressEpoch] {
                return !state->running || state->ingressEpoch != ingressEpoch;
            });
        }
    }
}

void RawEventReader::Stop()
{
    auto state = state_;
    std::lock_guard<std::mutex> guard(state->mutex);
    state->running = false;
    state->events.clear();
    state->condition.notify_all();
}
} // namespace MMI
} // namespace OHOS
