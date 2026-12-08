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

#include "plugin_proxy.h"

#undef MMI_LOG_TAG
#define MMI_LOG_TAG "PluginProxy"

#include "input_handler_type.h"
#include "error_multimodal.h"
#include "mmi_log.h"
#include "multimodal_input_connect_manager.h"
#include "plugin_recovery_manager.h"

namespace OHOS {
namespace MMI {
namespace {
// The connect manager reports "no service connection" with its internal
// sentinel INVALID_HANDLER_ID; the public proxy surface maps it to the
// standard service-exception code so callers never see the sentinel.
int32_t TranslateConnectError(int32_t ret)
{
    return (ret == INVALID_HANDLER_ID) ? ERR_SERVICE_EXCEPTION : ret;
}
} // namespace

PluginProxy::PluginProxy(const std::string &uuid, IPlugin::EnablePolicy policy)
    : id_(uuid), cachedPolicy_(policy)
{}

PluginProxy::~PluginProxy()
{
    PluginRecoveryManager::Untrack(id_);
}

const std::string& PluginProxy::GetId() const
{
    return id_;
}

IPlugin::EnablePolicy PluginProxy::GetEnablePolicy() const
{
    return cachedPolicy_;
}

int32_t PluginProxy::Enable()
{
    int32_t ret = MULTIMODAL_INPUT_CONNECT_MGR->EnablePluginById(id_);
    if (ret == RET_OK) {
        PluginRecoveryManager::Track(id_);
    }
    return TranslateConnectError(ret);
}

int32_t PluginProxy::SendMessage(PacMap data, const sptr<IRemoteObject> &reply)
{
    int32_t ret;
    if (reply != nullptr) {
        ret = MULTIMODAL_INPUT_CONNECT_MGR->SendPluginMessageWithReply(id_, data, reply);
    } else {
        ret = MULTIMODAL_INPUT_CONNECT_MGR->SendPluginMessage(id_, data);
    }
    return TranslateConnectError(ret);
}

int32_t PluginProxy::Disable()
{
    int32_t ret = MULTIMODAL_INPUT_CONNECT_MGR->DisablePluginById(id_);
    if (ret == RET_OK) {
        PluginRecoveryManager::Untrack(id_);
    }
    return TranslateConnectError(ret);
}

MessageHandlerStub::MessageHandlerStub(const std::shared_ptr<IMessageHandler> &handler)
    : handler_(handler)
{}

int32_t MessageHandlerStub::OnRemoteRequest(uint32_t code, MessageParcel &data, MessageParcel &reply,
    MessageOption &option)
{
    if (code != IMessageBroker::MESSAGE_TRANSACT_CODE) {
        MMI_HILOGE("Invalid message transact code:%{public}u", code);
        return ERR_INVALID_VALUE;
    }
    std::shared_ptr<IMessageHandler> handler = handler_.lock();
    if (handler == nullptr) {
        MMI_HILOGE("Message handler expired");
        return ERR_INVALID_VALUE;
    }
    std::unique_ptr<PacMap> msgData(data.ReadParcelable<PacMap>());
    if (msgData == nullptr) {
        MMI_HILOGE("Read message data failed");
        return ERR_INVALID_VALUE;
    }
    // oneway dumb-pipe: the return value is not observable by the caller.
    return handler->OnMessage(*msgData);
}

sptr<IRemoteObject> MakeMessageStub(const std::shared_ptr<IMessageHandler>& handler)
{
    if (handler == nullptr) {
        MMI_HILOGE("MakeMessageStub got null handler");
        return nullptr;
    }
    sptr<MessageHandlerStub> stub = new MessageHandlerStub(handler);
    return stub;
}
} // namespace MMI
} // namespace OHOS
