/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#include "plugin_recovery_manager.h"

#include <chrono>
#include <thread>

#undef MMI_LOG_TAG
#define MMI_LOG_TAG "PluginRecovery"

#include "mmi_log.h"
#include "multimodal_input_connect_manager.h"

namespace OHOS {
namespace MMI {
namespace {
constexpr int32_t RECOVERY_MAX_RETRY { 50 };
constexpr int32_t RECOVERY_RETRY_INTERVAL_MS { 1000 };
} // namespace

std::shared_ptr<PluginRecoveryManager>& PluginRecoveryManager::GetInstance()
{
    // Lazy init: the object (and the death watcher registration below) only
    // comes alive when the first plugin in this process is enabled.
    static std::shared_ptr<PluginRecoveryManager> instance = std::make_shared<PluginRecoveryManager>(
        ConstructorTag());
    return instance;
}

void PluginRecoveryManager::Track(const std::string &uuid)
{
    auto &instance = GetInstance();
    if (!instance->started_.exchange(true)) {
        // First tracked plugin in this process: register the death watcher once.
        MULTIMODAL_INPUT_CONNECT_MGR->AddServiceWatcher(instance);
    }
    instance->Insert(uuid);
}

void PluginRecoveryManager::Untrack(const std::string &uuid)
{
    // Keep the watcher registered once started: the singleton is tiny and
    // the tracked set check below keeps OnServiceDied O(1) when empty.
    GetInstance()->Erase(uuid);
}

void PluginRecoveryManager::Insert(const std::string &uuid)
{
    std::lock_guard<std::mutex> guard(mutex_);
    trackedPlugins_.insert(uuid);
}

void PluginRecoveryManager::Erase(const std::string &uuid)
{
    std::lock_guard<std::mutex> guard(mutex_);
    trackedPlugins_.erase(uuid);
}

void PluginRecoveryManager::OnServiceDied()
{
    std::lock_guard<std::mutex> guard(mutex_);
    if (trackedPlugins_.empty()) {
        return;
    }
    // The connect manager is already reconnecting in its own thread; the
    // recovery thread only re-enables plugins once the connection is back.
    std::thread([self = shared_from_this()]() { self->RecoverAll(); }).detach();
}

void PluginRecoveryManager::RecoverAll()
{
    for (int32_t retry = 0; retry < RECOVERY_MAX_RETRY; ++retry) {
        std::this_thread::sleep_for(std::chrono::milliseconds(RECOVERY_RETRY_INTERVAL_MS));
        std::set<std::string> snapshot;
        {
            std::lock_guard<std::mutex> guard(mutex_);
            snapshot = trackedPlugins_;
        }
        if (snapshot.empty()) {
            return;
        }
        bool allRecovered = true;
        for (const auto &uuid : snapshot) {
            // Idempotent server side: already-enabled plugins return RET_OK.
            int32_t ret = MULTIMODAL_INPUT_CONNECT_MGR->EnablePluginById(uuid);
            if (ret != RET_OK) {
                allRecovered = false;
                MMI_HILOGI("Recovery retry %{public}d for plugin failed, ret:%{public}d", retry, ret);
            }
        }
        if (allRecovered) {
            MMI_HILOGI("All tracked plugins recovered after retry %{public}d", retry);
            return;
        }
    }
    MMI_HILOGE("Plugin recovery gave up after %{public}d retries", RECOVERY_MAX_RETRY);
}
} // namespace MMI
} // namespace OHOS
