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
#include "iremote_broker.h"
#include "iremote_object.h"
#include "pac_map.h"
namespace OHOS {
namespace MMI {
using OHOS::AppExecFwk::PacMap;

enum class PluginState {
    DISABLED = 0,
    ENABLED = 1,
};

/**
 * @brief Message callback interface for plugin-to-business communication.
 *
 * Business party implements this interface and passes it (wrapped as a binder
 * stub) in the reply slot of IPlugin::SendMessage. The framework uses
 * OnMessage as the wire call convention when forwarding messages via
 * oneway binder. Message content is opaque to the framework.
 * @since 26.1.0
 */
struct IMessageHandler {
    virtual int32_t OnMessage(PacMap data) = 0;
    virtual ~IMessageHandler() = default;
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
     * @return 0 on success (idempotent); PARAM_INPUT_INVALID on load failure;
     *         ERR_PLUGIN_STATE_INVALID if state invalid;
     *         ERROR_NO_PERMISSION if uid check fails.
     * @since 26.1.0
     */
    virtual int32_t Enable() = 0;

    /**
     * @brief Send a message to the plugin.
     *
     * The framework relays the message without parsing its content.
     *
     * @param data PacMap message body.
     * @param reply Optional binder reference for reply routing (nullptr = one-way).
     * @return 0 on success; ERR_PLUGIN_MESSAGE_SEND_FAILED on failure.
     * @since 26.1.0
     */
    virtual int32_t SendMessage(PacMap data, const sptr<IRemoteObject>& reply = nullptr) = 0;

    /**
     * @brief Disable the plugin (Enabled→Disabled, releases the shared library).
     *
     * Synchronous: returns after the plugin is fully unloaded.
     *
     * @return 0 on success (idempotent); ERR_PLUGIN_STATE_INVALID if autorun;
     *         ERROR_NO_PERMISSION if uid check fails.
     * @since 26.1.0
     */
    virtual int32_t Disable() = 0;

    virtual ~IPlugin() = default;
};

// PluginMessageCallback is defined in plugin_stage.h (using forward-declared PacMap)
// to avoid ability_base dependency in that core header.

/**
 * @brief Wire convention used by MakeMessageStub and the framework forwarder:
 * OnMessage(PacMap), oneway. The business-side handler is invoked with the
 * message body; the return value is meaningless over an oneway call
 * (dumb-pipe semantics). Shared by the client stub and the server-side
 * plugin forward path.
 */
class IMessageBroker : public IRemoteBroker {
public:
    enum MessageTransactCode {
        MESSAGE_TRANSACT_CODE = 1,
    };
    virtual ~IMessageBroker() = default;
    DECLARE_INTERFACE_DESCRIPTOR(u"OHOS.MMI.IMessageBroker");
};

/**
 * @brief Wrap a local IMessageHandler as an OnMessage wire-convention binder stub,
 * usable in the reply slot of IPlugin::SendMessage.
 * @param handler The business-side message handler.
 * @return The binder stub; nullptr if handler is null.
 * @since 26.1.0
 */
sptr<IRemoteObject> MakeMessageStub(const std::shared_ptr<IMessageHandler>& handler);

} // namespace MMI
} // namespace OHOS
#endif // PLUGIN_LIFECYCLE_H
