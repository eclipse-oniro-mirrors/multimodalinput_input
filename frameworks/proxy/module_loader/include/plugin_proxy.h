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

#ifndef PLUGIN_PROXY_H
#define PLUGIN_PROXY_H

#include <string>

#include "iremote_stub.h"
#include "message_parcel.h"
#include "plugin_lifecycle.h"

namespace OHOS {
namespace MMI {
/**
 * @brief Client-side IPlugin implementation obtained via InputManager::GetPlugin.
 *
 * Holds only the plugin uuid and the cached enable policy; every operation
 * goes through the shared MultimodalInputConnectManager binder channel.
 */
class PluginProxy final : public IPlugin {
public:
    PluginProxy(const std::string &uuid, IPlugin::EnablePolicy policy);
    ~PluginProxy() override;

    const std::string& GetId() const override;
    IPlugin::EnablePolicy GetEnablePolicy() const override;
    int32_t Enable() override;
    int32_t SendMessage(PacMap data, const sptr<IRemoteObject> &reply = nullptr) override;
    int32_t Disable() override;

private:
    std::string id_;
    IPlugin::EnablePolicy cachedPolicy_;
};

/**
 * @brief Binder stub wrapping a local IMessageHandler as an IMessageBroker.
 *
 * Created via MakeMessageStub; passed in the reply slot of IPlugin::SendMessage.
 * The IMessageBroker wire interface lives in plugin_lifecycle.h (shared with
 * the server-side forward path).
 */
class MessageHandlerStub : public IRemoteStub<IMessageBroker> {
public:
    explicit MessageHandlerStub(const std::shared_ptr<IMessageHandler> &handler);
    ~MessageHandlerStub() override = default;

    int32_t OnRemoteRequest(uint32_t code, MessageParcel &data, MessageParcel &reply,
        MessageOption &option) override;

private:
    std::weak_ptr<IMessageHandler> handler_;
};
} // namespace MMI
} // namespace OHOS
#endif // PLUGIN_PROXY_H
