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

#ifndef PLUGIN_RECOVERY_MANAGER_H
#define PLUGIN_RECOVERY_MANAGER_H

#include <atomic>
#include <memory>
#include <mutex>
#include <set>
#include <string>

#include "i_input_service_watcher.h"

namespace OHOS {
namespace MMI {
/**
 * @brief Per-process lazy singleton that re-enables plugins after mmi SA restart.
 * PluginProxy::Enable/Disable/dtor track/untrack the uuid; on service death
 * a detached thread re-enables every tracked plugin with bounded backoff.
 */
class PluginRecoveryManager final : public IInputServiceWatcher,
    public std::enable_shared_from_this<PluginRecoveryManager> {
public:
    class ConstructorTag {
        friend class PluginRecoveryManager;
        ConstructorTag() = default;
    };
    explicit PluginRecoveryManager(ConstructorTag) {}
    ~PluginRecoveryManager() override = default;

    static void Track(const std::string &uuid);
    static void Untrack(const std::string &uuid);
    static std::shared_ptr<PluginRecoveryManager>& GetInstance();

    void OnServiceDied() override;

private:

    void Insert(const std::string &uuid);
    void Erase(const std::string &uuid);
    void RecoverAll();

    std::mutex mutex_;
    std::set<std::string> trackedPlugins_;
    std::atomic<bool> started_ { false };
    std::atomic<bool> recovering_ { false };
};
} // namespace MMI
} // namespace OHOS
#endif // PLUGIN_RECOVERY_MANAGER_H
