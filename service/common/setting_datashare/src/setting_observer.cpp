/*
 * Copyright (c) 2023 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "setting_observer.h"

#include <chrono>
#include <thread>

#include "mmi_log.h"

#undef MMI_LOG_DOMAIN
#define MMI_LOG_DOMAIN MMI_LOG_HANDLER

#undef MMI_LOG_TAG
#define MMI_LOG_TAG "SettingObserver"

namespace OHOS {
namespace MMI {
SettingObserver::SettingObserver() = default;
SettingObserver::~SettingObserver() = default;

void SettingObserver::OnChange()
{
    // Copy-execute: the private copy and its destruction stay inside the
    // active_ window, so Drain returning implies all copies are gone too.
    active_.fetch_add(1);
    {
        auto local = std::atomic_load(&update_);
        if ((local != nullptr) && (*local)) {
            (*local)(key_);
        }
    }
    active_.fetch_sub(1);
}

void SettingObserver::SetKey(const std::string& key)
{
    key_ = key;
}

const std::string& SettingObserver::GetKey()
{
    return key_;
}

void SettingObserver::SetUpdateFunc(UpdateFunc& func)
{
    std::atomic_store(&update_, std::make_shared<UpdateFunc>(func));
}

void SettingObserver::Detach()
{
    std::shared_ptr<UpdateFunc> nullFunc;
    std::atomic_store(&update_, nullFunc);
}

void SettingObserver::Drain()
{
    // A stuck callback must not hang the unload path: bounded wait, then give up.
    constexpr int32_t MAX_DRAIN_RETRY { 100 };
    constexpr int32_t DRAIN_INTERVAL_MS { 10 };
    for (int32_t i = 0; i < MAX_DRAIN_RETRY; ++i) {
        if (active_.load() == 0) {
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(DRAIN_INTERVAL_MS));
    }
    MMI_HILOGW("SettingObserver drain timeout, active:%{public}d", active_.load());
}
}
} // namespace OHOS