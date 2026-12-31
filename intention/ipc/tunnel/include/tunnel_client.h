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

// Implementation of client side of IPC.

#ifndef TUNNEL_CLIENT_H
#define TUNNEL_CLIENT_H

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

#include "event_handler.h"
#include "i_tunnel_client.h"
#include "i_intention.h"

namespace OHOS {
namespace Msdp {
namespace DeviceStatus {
/*
 * TunnelClient keeps a binder connection to the IntentionService (DeviceStatus
 * service, a.k.a. msdp). Besides marshalling requests, it owns the death
 * recipient installed on the service remote object.
 *
 * Death recovery:
 * All server-side per-client states (watches added via AddWatch, services
 * enabled via Enable) are dropped when the service process dies. Client
 * modules typically guard their registration with one-shot flags
 * (e.g. CooperateClient::isListeningProcess_, DragClient::hasRegistered_),
 * so a plain lazy reconnect on the next IPC call is not enough: those flags
 * would permanently suppress re-registration and the client would never
 * receive events again (e.g. cooperate state changes required by the next
 * crossover session).
 *
 * Therefore, on the death notice the tunnel:
 *  1. resets the stale proxy (removing the old death recipient binding);
 *  2. starts a recovery loop on a dedicated event handler thread, which
 *     first invokes the registered death callbacks once (fail fast of
 *     in-flight rounds that the dead service can never answer);
 *  3. keeps retrying (with an exponentially backed-off cooling time) until
 *     the service is republished by SAMgr and the proxy is re-created (the
 *     death recipient is stateless and gets re-bound to the new remote);
 *  4. invokes the registered recovery callbacks so the owners of the lost
 *     server-side states can rebuild them. A callback returns RET_OK when
 *     everything it owns is rebuilt; the loop keeps retrying until all
 *     callbacks succeed.
 *
 * Threading:
 *  - Request entries are called from arbitrary user threads.
 *  - OnRemoteDied runs on a binder thread.
 *  - Recovery callbacks run on the dedicated recovery thread. They are
 *    allowed to issue requests back through this tunnel (the tunnel mutex
 *    is never held while callbacks are executing).
 */
class TunnelClient final : public ITunnelClient, public std::enable_shared_from_this<TunnelClient> {
public:
    // Base cooling time between recovery rounds, aligned with the socket
    // client reconnect cooling time. The DeviceStatus service needs time to
    // be republished by SAMgr after being killed.
    static constexpr int64_t RECOVERY_RETRY_BASE_DELAY_MS { 800 };
    // Upper bound of the exponential backoff between recovery rounds.
    static constexpr int64_t RECOVERY_RETRY_MAX_DELAY_MS { 10240 };
    // Backoff factor between two consecutive recovery rounds (delay is
    // doubled on every failed round until the upper bound is reached).
    static constexpr int64_t RECOVERY_BACKOFF_MULTIPLIER { 2 };
    // Callback invoked once the service has restarted and the tunnel is
    // re-established. Rebuilds the server-side states owned by the registrant.
    // Returns RET_OK on success, or an error code to schedule a retry.
    using ServiceRecoveryCallback = std::function<int32_t()>;
    // Callback invoked right after the death notice is processed, before the
    // reconnect retries start. Used to fail fast whatever the client owns
    // that can never complete against the dead service (in-flight request
    // callbacks, pending states). Runs on the recovery thread; must not
    // issue requests through this tunnel (the proxy is already gone).
    using ServiceDeathCallback = std::function<void()>;

    TunnelClient() = default;
    ~TunnelClient();
    DISALLOW_COPY_AND_MOVE(TunnelClient);

    // Register a callback to be invoked after the DeviceStatus service is
    // detected restarted. Register before the first request to avoid missing
    // a recovery round. Callbacks are invoked in registration order.
    void AddServiceRecoveryCallback(ServiceRecoveryCallback callback);
    // Register a callback to be invoked when the DeviceStatus service dies.
    // At most one death round is active at a time: a second death notice
    // arriving before the previous recovery chain finished does not trigger
    // another round, the running chain simply keeps retrying.
    void AddServiceDeathCallback(ServiceDeathCallback callback);

    // Request to enable the service identified by [`intention`].
    int32_t Enable(Intention intention, ParamBase &data, ParamBase &reply) override;
    // Request to disable the service identified by [`intention`].
    int32_t Disable(Intention intention, ParamBase &data, ParamBase &reply) override;
    // Request to start the service identified by [`intention`].
    int32_t Start(Intention intention, ParamBase &data, ParamBase &reply) override;
    // Request to stop the service identified by [`intention`].
    int32_t Stop(Intention intention, ParamBase &data, ParamBase &reply) override;
    // Request to add a watch of state of service, with the service identified by
    // [`intention`], the state to watch identified by [`id`], parameters packed in
    // [`data`] parcel.
    int32_t AddWatch(Intention intention, uint32_t id, ParamBase &data, ParamBase &reply) override;
    // Request to remove a watch of state of service.
    int32_t RemoveWatch(Intention intention, uint32_t id, ParamBase &data, ParamBase &reply) override;
    // Request to set a parameter of service, with the service identified by
    // [`intention`], the parameter identified by [`id`], and values packed in
    // [`data`] parcel.
    int32_t SetParam(Intention intention, uint32_t id, ParamBase &data, ParamBase &reply) override;
    // Request to get a parameter of service, with the service identified by
    // [`intention`], the parameter identified by [`id`].
    int32_t GetParam(Intention intention, uint32_t id, ParamBase &data, ParamBase &reply) override;
    // Request to interact with service identified by [`intention`] for general purpose.
    // This interface supplements functions of previous intefaces. Functionalities of
    // this interface is service spicific.
    int32_t Control(Intention intention, uint32_t id, ParamBase &data, ParamBase &reply) override;

private:
    class DeathRecipient : public IRemoteObject::DeathRecipient {
    public:
        DeathRecipient(std::shared_ptr<TunnelClient> parent);
        ~DeathRecipient() = default;
        void OnRemoteDied(const wptr<IRemoteObject> &remote);

    private:
        std::weak_ptr<TunnelClient> parent_;
    };

    // Death notice entry point: reset the stale proxy and schedule the
    // recovery loop. Called on a binder thread.
    void OnServiceDied(const wptr<IRemoteObject> &remote);
    // Lazily create the recovery event handler and post the first recovery
    // task. Safe to call multiple times: concurrent recovery rounds are
    // collapsed through the recovering_ flag.
    void StartRecovery();
    // One recovery round: run the death callbacks once (fail fast), then
    // (re)connect and invoke all recovery callbacks. Re-posts itself with an
    // exponentially backed-off cooling time while the service is unavailable
    // or any callback still fails. Runs on the recovery thread.
    void Recover();
    // Invoke the registered death callbacks once per death round. Runs on
    // the recovery thread, before the first reconnect attempt.
    void NotifyServiceDied();
    // Post the next recovery round with a cooling time. The delay starts at
    // RECOVERY_RETRY_BASE_DELAY_MS and doubles on every failed round up to
    // RECOVERY_RETRY_MAX_DELAY_MS, and resets after a successful round.
    void ScheduleRecoveryRetry();
    // Progress logging throttle: log the first failed round and then only
    // every RECOVERY_LOG_INTERVAL_ROUNDS-th round, so an indefinitely
    // unavailable service does not flood the log.
    bool ShouldLogProgress() const;

    ErrCode Connect();
    void ResetProxy(const wptr<IRemoteObject> &remote);

private:
    std::mutex mutex_;
    sptr<IIntention> devicestatusProxy_ { nullptr };
    sptr<IRemoteObject::DeathRecipient> deathRecipient_ { nullptr };

    // Guards the recovery callback list; deliberately separate from mutex_
    // so that callbacks (which issue requests through this tunnel) never
    // run under the tunnel lock.
    std::mutex callbackMutex_;
    std::vector<ServiceRecoveryCallback> recoveryCallbacks_;
    // Guards the death callback list, same locking discipline as above.
    std::mutex deathCallbackMutex_;
    std::vector<ServiceDeathCallback> deathCallbacks_;

    // True while a recovery round chain is active on the recovery thread.
    std::atomic_bool recovering_ { false };
    // Set by the destructor to stop pending recovery rounds.
    std::atomic_bool stopped_ { false };
    // True while the current recovery chain has already notified the death
    // callbacks; reset when the chain finishes successfully.
    std::atomic_bool deathNotified_ { false };
    std::mutex handlerMutex_;
    std::shared_ptr<AppExecFwk::EventHandler> recoveryHandler_ { nullptr };
    // Retry state below is only touched on the recovery thread.
    int64_t retryDelayMs_ { RECOVERY_RETRY_BASE_DELAY_MS };
    int64_t recoveryRounds_ { 0 };
};
} // namespace DeviceStatus
} // namespace Msdp
} // namespace OHOS
#endif // TUNNEL_CLIENT_H
