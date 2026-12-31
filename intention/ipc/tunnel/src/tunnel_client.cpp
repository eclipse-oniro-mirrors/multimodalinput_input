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

#include "tunnel_client.h"

#include <algorithm>

#include "if_system_ability_manager.h"
#include "iservice_registry.h"
#include "system_ability_definition.h"

#include "iremote_broker.h"
#include "iremote_object.h"

#include "devicestatus_define.h"

#undef LOG_TAG
#define LOG_TAG "TunnelClient"

namespace OHOS {
namespace Msdp {
namespace DeviceStatus {
namespace {
// Dedicated thread name for the service recovery loop, following the
// naming convention of SocketClient ("os_ClientEventHandler").
const std::string RECOVERY_THREAD_NAME { "os_TunnelRecovery" };
// Log the recovery progress on the first failed round and then every
// RECOVERY_LOG_INTERVAL_ROUNDS-th round only.
constexpr int64_t RECOVERY_LOG_INTERVAL_ROUNDS { 10 };
} // namespace

TunnelClient::~TunnelClient()
{
    stopped_.store(true);
    if (devicestatusProxy_ != nullptr) {
        auto remoteObject = devicestatusProxy_->AsObject();
        if (remoteObject != nullptr) {
            remoteObject->RemoveDeathRecipient(deathRecipient_);
        }
    }
    std::lock_guard lock(handlerMutex_);
    if (recoveryHandler_ != nullptr) {
        recoveryHandler_->RemoveAllEvents();
        recoveryHandler_.reset();
    }
}

void TunnelClient::AddServiceRecoveryCallback(ServiceRecoveryCallback callback)
{
    CALL_DEBUG_ENTER;
    if (callback == nullptr) {
        FI_HILOGE("Invalid service recovery callback");
        return;
    }
    std::lock_guard lock(callbackMutex_);
    recoveryCallbacks_.push_back(std::move(callback));
}

void TunnelClient::AddServiceDeathCallback(ServiceDeathCallback callback)
{
    CALL_DEBUG_ENTER;
    if (callback == nullptr) {
        FI_HILOGE("Invalid service death callback");
        return;
    }
    std::lock_guard lock(deathCallbackMutex_);
    deathCallbacks_.push_back(std::move(callback));
}

int32_t TunnelClient::Enable(Intention intention, ParamBase &data, ParamBase &reply)
{
    CALL_DEBUG_ENTER;
    MessageParcel dataParcel;
    if (!dataParcel.WriteInterfaceToken(IIntention::GetDescriptor())) {
        FI_HILOGE("WriteInterfaceToken fail");
        return RET_ERR;
    }
    if (!data.Marshalling(dataParcel)) {
        FI_HILOGE("ParamBase::Marshalling fail");
        return RET_ERR;
    }
    if (Connect() != RET_OK) {
        FI_HILOGE("Can not connect to IntentionService");
        return RET_ERR;
    }
    MessageParcel replyParcel;
    int32_t ret = devicestatusProxy_->Enable(intention, dataParcel, replyParcel);
    if (ret != RET_OK) {
        FI_HILOGE("proxy::Enable fail");
        return RET_ERR;
    }
    if (!reply.Unmarshalling(replyParcel)) {
        FI_HILOGE("ParamBase::Unmarshalling fail");
        return RET_ERR;
    }
    return RET_OK;
}

int32_t TunnelClient::Disable(Intention intention, ParamBase &data, ParamBase &reply)
{
    CALL_DEBUG_ENTER;
    MessageParcel dataParcel;
    if (!dataParcel.WriteInterfaceToken(IIntention::GetDescriptor())) {
        FI_HILOGE("WriteInterfaceToken fail");
        return RET_ERR;
    }
    if (!data.Marshalling(dataParcel)) {
        FI_HILOGE("ParamBase::Marshalling fail");
        return RET_ERR;
    }
    if (Connect() != RET_OK) {
        FI_HILOGE("Can not connect to IntentionService");
        return RET_ERR;
    }
    MessageParcel replyParcel;
    int32_t ret = devicestatusProxy_->Disable(intention, dataParcel, replyParcel);
    if (ret != RET_OK) {
        FI_HILOGE("proxy::Disable fail");
        return RET_ERR;
    }
    if (!reply.Unmarshalling(replyParcel)) {
        FI_HILOGE("ParamBase::Unmarshalling fail");
        return RET_ERR;
    }
    return RET_OK;
}

int32_t TunnelClient::Start(Intention intention, ParamBase &data, ParamBase &reply)
{
    CALL_DEBUG_ENTER;
    MessageParcel dataParcel;
    if (!dataParcel.WriteInterfaceToken(IIntention::GetDescriptor())) {
        FI_HILOGE("WriteInterfaceToken fail");
        return RET_ERR;
    }
    if (!data.Marshalling(dataParcel)) {
        FI_HILOGE("ParamBase::Marshalling fail");
        return RET_ERR;
    }
    if (Connect() != RET_OK) {
        FI_HILOGE("Can not connect to IntentionService");
        return RET_ERR;
    }
    MessageParcel replyParcel;
    int32_t ret = devicestatusProxy_->Start(intention, dataParcel, replyParcel);
    if (ret != RET_OK) {
        FI_HILOGE("proxy::Start fail");
        return ret;
    }
    if (!reply.Unmarshalling(replyParcel)) {
        FI_HILOGE("ParamBase::Unmarshalling fail");
        return RET_ERR;
    }
    return RET_OK;
}

int32_t TunnelClient::Stop(Intention intention, ParamBase &data, ParamBase &reply)
{
    CALL_DEBUG_ENTER;
    MessageParcel dataParcel;
    if (!dataParcel.WriteInterfaceToken(IIntention::GetDescriptor())) {
        FI_HILOGE("WriteInterfaceToken fail");
        return RET_ERR;
    }
    if (!data.Marshalling(dataParcel)) {
        FI_HILOGE("ParamBase::Marshalling fail");
        return RET_ERR;
    }
    if (Connect() != RET_OK) {
        FI_HILOGE("Can not connect to IntentionService");
        return RET_ERR;
    }
    MessageParcel replyParcel;
    int32_t ret = devicestatusProxy_->Stop(intention, dataParcel, replyParcel);
    if (ret != RET_OK) {
        FI_HILOGE("proxy::Stop fail");
        return RET_ERR;
    }
    if (!reply.Unmarshalling(replyParcel)) {
        FI_HILOGE("ParamBase::Unmarshalling fail");
        return RET_ERR;
    }
    return RET_OK;
}

int32_t TunnelClient::AddWatch(Intention intention, uint32_t id, ParamBase &data, ParamBase &reply)
{
    CALL_DEBUG_ENTER;
    MessageParcel dataParcel;
    if (!dataParcel.WriteInterfaceToken(IIntention::GetDescriptor())) {
        FI_HILOGE("WriteInterfaceToken fail");
        return RET_ERR;
    }
    if (!data.Marshalling(dataParcel)) {
        FI_HILOGE("ParamBase::Marshalling fail");
        return RET_ERR;
    }
    if (Connect() != RET_OK) {
        FI_HILOGE("Can not connect to IntentionService");
        return RET_ERR;
    }
    MessageParcel replyParcel;
    int32_t ret = devicestatusProxy_->AddWatch(intention, id, dataParcel, replyParcel);
    if (ret != RET_OK) {
        FI_HILOGE("proxy::AddWatch fail");
        return RET_ERR;
    }
    if (!reply.Unmarshalling(replyParcel)) {
        FI_HILOGE("ParamBase::Unmarshalling fail");
        return RET_ERR;
    }
    return RET_OK;
}

int32_t TunnelClient::RemoveWatch(Intention intention, uint32_t id, ParamBase &data, ParamBase &reply)
{
    CALL_DEBUG_ENTER;
    MessageParcel dataParcel;
    if (!dataParcel.WriteInterfaceToken(IIntention::GetDescriptor())) {
        FI_HILOGE("WriteInterfaceToken fail");
        return RET_ERR;
    }
    if (!data.Marshalling(dataParcel)) {
        FI_HILOGE("ParamBase::Marshalling fail");
        return RET_ERR;
    }
    if (Connect() != RET_OK) {
        FI_HILOGE("Can not connect to IntentionService");
        return RET_ERR;
    }
    MessageParcel replyParcel;
    int32_t ret = devicestatusProxy_->RemoveWatch(intention, id, dataParcel, replyParcel);
    if (ret != RET_OK) {
        FI_HILOGE("proxy::RemoveWatch fail");
        return RET_ERR;
    }
    if (!reply.Unmarshalling(replyParcel)) {
        FI_HILOGE("ParamBase::Unmarshalling fail");
        return RET_ERR;
    }
    return RET_OK;
}

int32_t TunnelClient::SetParam(Intention intention, uint32_t id, ParamBase &data, ParamBase &reply)
{
    CALL_DEBUG_ENTER;
    MessageParcel dataParcel;
    if (!dataParcel.WriteInterfaceToken(IIntention::GetDescriptor())) {
        FI_HILOGE("WriteInterfaceToken fail");
        return RET_ERR;
    }
    if (!data.Marshalling(dataParcel)) {
        FI_HILOGE("ParamBase::Marshalling fail");
        return RET_ERR;
    }
    if (Connect() != RET_OK) {
        FI_HILOGE("Can not connect to IntentionService");
        return RET_ERR;
    }
    MessageParcel replyParcel;
    int32_t ret = devicestatusProxy_->SetParam(intention, id, dataParcel, replyParcel);
    if (ret != RET_OK) {
        FI_HILOGE("proxy::SetParam fail");
        return RET_ERR;
    }
    if (!reply.Unmarshalling(replyParcel)) {
        FI_HILOGE("ParamBase::Unmarshalling fail");
        return RET_ERR;
    }
    return RET_OK;
}

int32_t TunnelClient::GetParam(Intention intention, uint32_t id, ParamBase &data, ParamBase &reply)
{
    CALL_DEBUG_ENTER;
    MessageParcel dataParcel;
    if (!dataParcel.WriteInterfaceToken(IIntention::GetDescriptor())) {
        FI_HILOGE("WriteInterfaceToken fail");
        return RET_ERR;
    }
    if (!data.Marshalling(dataParcel)) {
        FI_HILOGE("ParamBase::Marshalling fail");
        return RET_ERR;
    }
    if (Connect() != RET_OK) {
        FI_HILOGE("Can not connect to IntentionService");
        return RET_ERR;
    }
    MessageParcel replyParcel;
    int32_t ret = devicestatusProxy_->GetParam(intention, id, dataParcel, replyParcel);
    if (ret != RET_OK) {
        FI_HILOGE("proxy::GetParam fail");
        return RET_ERR;
    }
    if (!reply.Unmarshalling(replyParcel)) {
        FI_HILOGE("ParamBase::Unmarshalling fail");
        return RET_ERR;
    }
    return RET_OK;
}

int32_t TunnelClient::Control(Intention intention, uint32_t id, ParamBase &data, ParamBase &reply)
{
    CALL_DEBUG_ENTER;
    MessageParcel dataParcel;
    if (!dataParcel.WriteInterfaceToken(IIntention::GetDescriptor())) {
        FI_HILOGE("WriteInterfaceToken fail");
        return RET_ERR;
    }
    if (!data.Marshalling(dataParcel)) {
        FI_HILOGE("ParamBase::Marshalling fail");
        return RET_ERR;
    }
    if (Connect() != RET_OK) {
        FI_HILOGE("Can not connect to IntentionService");
        return RET_ERR;
    }
    MessageParcel replyParcel;
    int32_t ret = devicestatusProxy_->Control(intention, id, dataParcel, replyParcel);
    if (ret != RET_OK) {
        FI_HILOGE("proxy::Control fail");
        return RET_ERR;
    }
    if (!reply.Unmarshalling(replyParcel)) {
        FI_HILOGE("ParamBase::Unmarshalling fail");
        return RET_ERR;
    }
    return RET_OK;
}

ErrCode TunnelClient::Connect()
{
    CALL_DEBUG_ENTER;
    std::lock_guard lock(mutex_);
    if (devicestatusProxy_ != nullptr) {
        return RET_OK;
    }

    sptr<ISystemAbilityManager> sa = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    CHKPR(sa, E_DEVICESTATUS_GET_SYSTEM_ABILITY_MANAGER_FAILED);

    sptr<IRemoteObject> remoteObject = sa->CheckSystemAbility(MSDP_DEVICESTATUS_SERVICE_ID);
    CHKPR(remoteObject, E_DEVICESTATUS_GET_SERVICE_FAILED);

    // The death recipient is stateless w.r.t. the remote it watches: it can
    // be reused across reconnects, only create it once.
    if (deathRecipient_ == nullptr) {
        deathRecipient_ = sptr<DeathRecipient>::MakeSptr(shared_from_this());
        CHKPR(deathRecipient_, ERR_NO_MEMORY);
    }

    if (remoteObject->IsProxyObject()) {
        if (!remoteObject->AddDeathRecipient(deathRecipient_)) {
            FI_HILOGE("Add death recipient to DeviceStatus service failed");
            return E_DEVICESTATUS_ADD_DEATH_RECIPIENT_FAILED;
        }
    }

    devicestatusProxy_ = iface_cast<IIntention>(remoteObject);
    if (devicestatusProxy_ == nullptr) {
        FI_HILOGE("Cast remote object to IIntention failed");
        return E_DEVICESTATUS_GET_SERVICE_FAILED;
    }
    FI_HILOGD("Connecting IntentionService success");
    return RET_OK;
}

void TunnelClient::ResetProxy(const wptr<IRemoteObject> &remote)
{
    CALL_DEBUG_ENTER;
    std::lock_guard lock(mutex_);
    CHKPV(devicestatusProxy_);
    auto serviceRemote = devicestatusProxy_->AsObject();
    if ((serviceRemote != nullptr) && (serviceRemote == remote.promote())) {
        serviceRemote->RemoveDeathRecipient(deathRecipient_);
        devicestatusProxy_ = nullptr;
    }
}

void TunnelClient::OnServiceDied(const wptr<IRemoteObject> &remote)
{
    CALL_DEBUG_ENTER;
    FI_HILOGI("DeviceStatus service died, tunnel recovery started");
    ResetProxy(remote);
    StartRecovery();
}

void TunnelClient::StartRecovery()
{
    CALL_DEBUG_ENTER;
    if (stopped_.load()) {
        return;
    }
    // Collapse concurrent triggers (e.g. a death notice racing with the
    // previous recovery round) into a single recovery chain.
    if (recovering_.exchange(true)) {
        FI_HILOGD("Recovery is already in progress");
        return;
    }
    {
        std::lock_guard lock(handlerMutex_);
        if (recoveryHandler_ == nullptr) {
            auto runner = AppExecFwk::EventRunner::Create(RECOVERY_THREAD_NAME);
            if (runner == nullptr) {
                FI_HILOGE("Create recovery event runner failed");
                recovering_.store(false);
                return;
            }
            recoveryHandler_ = std::make_shared<AppExecFwk::EventHandler>(runner);
        }
    }
    if (recoveryHandler_ == nullptr || !recoveryHandler_->PostTask([this] { this->Recover(); })) {
        FI_HILOGE("Post recovery task failed");
        recovering_.store(false);
    }
}

void TunnelClient::Recover()
{
    CALL_DEBUG_ENTER;
    if (stopped_.load()) {
        recovering_.store(false);
        return;
    }
    // Fail fast whatever can never complete against the dead service
    // exactly once per death round, before any reconnect attempt.
    if (!deathNotified_.exchange(true)) {
        NotifyServiceDied();
    }
    ++recoveryRounds_;
    // The service may not have been republished by SAMgr yet; Connect()
    // fails in that case and we keep retrying with a backed-off cooling time.
    if (Connect() != RET_OK) {
        if (ShouldLogProgress()) {
            FI_HILOGI("DeviceStatus service not ready yet, rounds:%{public}ld, next retry in %{public}ldms",
                static_cast<long>(recoveryRounds_), static_cast<long>(retryDelayMs_));
        }
        ScheduleRecoveryRetry();
        return;
    }
    std::vector<ServiceRecoveryCallback> callbacks;
    {
        std::lock_guard lock(callbackMutex_);
        callbacks = recoveryCallbacks_;
    }
    // Callbacks are invoked without holding any tunnel lock, so they are
    // free to issue requests back through this tunnel to rebuild the
    // server-side states they own.
    for (const auto &callback : callbacks) {
        if (callback == nullptr) {
            continue;
        }
        int32_t ret = callback();
        if (ret != RET_OK) {
            FI_HILOGE("Rebuild server-side state failed, ret:%{public}d, keep retrying", ret);
            ScheduleRecoveryRetry();
            return;
        }
    }
    // A death notice may have raced this round and reset the proxy while the
    // callbacks were running: in that case the rebuild above may have gone
    // to the already dead instance, so run another round instead of
    // declaring success.
    {
        std::lock_guard lock(mutex_);
        if (devicestatusProxy_ == nullptr) {
            FI_HILOGI("Proxy was reset during recovery, run another round");
            ScheduleRecoveryRetry();
            return;
        }
    }
    FI_HILOGI("DeviceStatus service recovered, all server-side states rebuilt, rounds:%{public}ld",
        static_cast<long>(recoveryRounds_));
    recovering_.store(false);
    deathNotified_.store(false);
    recoveryRounds_ = 0;
    retryDelayMs_ = RECOVERY_RETRY_BASE_DELAY_MS;
}

void TunnelClient::NotifyServiceDied()
{
    CALL_DEBUG_ENTER;
    std::vector<ServiceDeathCallback> callbacks;
    {
        std::lock_guard lock(deathCallbackMutex_);
        callbacks = deathCallbacks_;
    }
    // Invoked without holding any tunnel lock; the proxy is already gone,
    // so callbacks must not (and cannot usefully) issue requests here.
    for (const auto &callback : callbacks) {
        if (callback == nullptr) {
            continue;
        }
        callback();
    }
    FI_HILOGI("Service death notified, %{public}zu callback(s)", callbacks.size());
}

bool TunnelClient::ShouldLogProgress() const
{
    return (recoveryRounds_ == 1) || ((recoveryRounds_ % RECOVERY_LOG_INTERVAL_ROUNDS) == 0);
}

void TunnelClient::ScheduleRecoveryRetry()
{
    if (recoveryHandler_ == nullptr) {
        recovering_.store(false);
        return;
    }
    // Exponential backoff capped at RECOVERY_RETRY_MAX_DELAY_MS; resets on
    // the next successful round.
    int64_t delay = retryDelayMs_;
    retryDelayMs_ = std::min(retryDelayMs_ * RECOVERY_BACKOFF_MULTIPLIER, RECOVERY_RETRY_MAX_DELAY_MS);
    if (!recoveryHandler_->PostTask([this] { this->Recover(); }, delay)) {
        FI_HILOGE("Post recovery retry task failed");
        recovering_.store(false);
    }
}

TunnelClient::DeathRecipient::DeathRecipient(std::shared_ptr<TunnelClient> parent)
    : parent_(parent)
{}

void TunnelClient::DeathRecipient::OnRemoteDied(const wptr<IRemoteObject> &remote)
{
    CALL_DEBUG_ENTER;
    std::shared_ptr<TunnelClient> parent = parent_.lock();
    CHKPV(parent);
    CHKPV(remote);
    parent->OnServiceDied(remote);
    FI_HILOGD("Recv death notice");
}
} // namespace DeviceStatus
} // namespace Msdp
} // namespace OHOS
