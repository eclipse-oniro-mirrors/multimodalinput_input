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

#ifndef PLUGIN_LIFECYCLE_H
#define PLUGIN_LIFECYCLE_H

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "error_multimodal.h"
#include "message_parcel.h"
namespace OHOS {
namespace MMI {

enum class PluginState {
    DISABLED = 0,
    ENABLED = 1,
};

/**
 * @brief Plugin lifecycle and message communication interface.
 *
 * Obtained via InputManager::GetPlugin. Each method wraps an IPC call
 * to the mmi service process.
 */
struct IPlugin {
    enum class EnablePolicy {
        AUTO = 0,
        MANUAL = 1,
    };

    /**
     * @brief Get the plugin UUID.
     * @return Reference valid only while the proxy object is alive.
     * @since 26.1.0
     */
    virtual const std::string& GetId() const = 0;

    /**
     * @brief Get the plugin enable policy (autorun→Auto, dynamic→Manual).
     * @since 26.1.0
     */
    virtual EnablePolicy GetEnablePolicy() const = 0;

    /**
     * @brief Enable the plugin (Disabled→Enabled).
     *
     * Synchronous: returns after the plugin is loaded and the result is known.
     *
     * @return 0 on success (idempotent); PARAM_INPUT_INVALID on invalid id;
     *         ERR_PLUGIN_LOAD_FAILED on load failure;
     *         ERR_PLUGIN_IN_PROGRESS if another plugin operation is in flight;
     *         ERROR_NO_PERMISSION if uid check fails;
     *         ERR_SERVICE_EXCEPTION on timeout or IPC failure.
     * @since 26.1.0
     */
    virtual int32_t Enable() = 0;

    /**
     * @brief Send a custom message to the plugin.
     *
     * The parcel content is a protocol between the caller and the plugin;
     * the framework relays the bytes without parsing them.
     *
     * @param data MessageParcel body.
     * @return 0 on success; PARAM_INPUT_INVALID on invalid id;
     *         ERR_PLUGIN_UNSUPPORTED when not enabled or for autorun plugins;
     *         ERROR_NO_PERMISSION if uid check fails;
     *         ERR_SERVICE_EXCEPTION on IPC or dispatch failure.
     * @since 26.1.0
     */
    virtual int32_t SendMessage(MessageParcel& data) = 0;

    /**
     * @brief Disable the plugin (Enabled→Disabled, releases the shared library).
     *
     * Synchronous: returns after the plugin is fully unloaded.
     *
     * @return 0 on success (idempotent); PARAM_INPUT_INVALID on invalid id;
     *         ERR_PLUGIN_UNSUPPORTED for autorun plugins;
     *         ERR_PLUGIN_IN_PROGRESS if another plugin operation is in flight;
     *         ERROR_NO_PERMISSION if uid check fails.
     * @since 26.1.0
     */
    virtual int32_t Disable() = 0;

    virtual ~IPlugin() = default;
};

} // namespace MMI
} // namespace OHOS
#endif // PLUGIN_LIFECYCLE_H
