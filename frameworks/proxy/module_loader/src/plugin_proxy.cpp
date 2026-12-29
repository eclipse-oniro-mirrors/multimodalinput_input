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
#include "plugin_msg.h"
#include "plugin_recovery_manager.h"

namespace OHOS {
namespace MMI {
namespace {
// Map the connect manager's INVALID_HANDLER_ID sentinel to ERR_SERVICE_EXCEPTION.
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

int32_t PluginProxy::SendMessage(MessageParcel& data)
{
    // Opaque carrier: copy the parcel's raw bytes; the server rebuilds the stream.
    PluginMsgParcel msg;
    size_t size = data.GetDataSize();
    if (size > 0) {
        const uint8_t *raw = reinterpret_cast<const uint8_t *>(data.GetData());
        if (raw == nullptr) {
            MMI_HILOGE("Get parcel raw data failed");
            return ERR_SERVICE_EXCEPTION;
        }
        msg.raw.assign(raw, raw + size);
    }
    int32_t ret = MULTIMODAL_INPUT_CONNECT_MGR->SendPluginMessage(id_, msg);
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
} // namespace MMI
} // namespace OHOS
