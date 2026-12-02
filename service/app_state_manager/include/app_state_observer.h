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

#ifndef OHOS_APP_STATE_OBSERVER_H
#define OHOS_APP_STATE_OBSERVER_H

#include <mutex>

#include "singleton.h"

#include "app_mgr_interface.h"
#include "application_state_observer_stub.h"
#include "iremote_object.h"
#include "iservice_registry.h"
#include "mmi_log.h"
#include "system_ability_definition.h"

namespace OHOS {
namespace MMI {
class ApplicationStateObserver : public AppExecFwk::ApplicationStateObserverStub {
public:
    ApplicationStateObserver() {};
    ~ApplicationStateObserver() = default;
    void OnProcessStateChanged(const AppExecFwk::ProcessData &processData) override;
    std::vector<AppExecFwk::AppStateData> GetForegroundAppData();
private:
    sptr<AppExecFwk::IAppMgr> appManager_ = nullptr;
    OHOS::sptr<OHOS::AppExecFwk::IAppMgr> GetAppMgr();
    int32_t GetForegroundApplicationInfo(std::vector<AppExecFwk::AppStateData> &list);
};

class AppStateObserverDeathRecipient : public IRemoteObject::DeathRecipient {
public:
    AppStateObserverDeathRecipient() = default;
    ~AppStateObserverDeathRecipient() override = default;
    void OnRemoteDied(const wptr<IRemoteObject> &remote) override;
};

class AppObserverManager final {
    DECLARE_DELAYED_SINGLETON(AppObserverManager);
public:
    DISALLOW_COPY_AND_MOVE(AppObserverManager);
    void InitAppStateObserver();
    void EnsureAppStateObserver();
    void OnAppMgrDied();
    void SetForegroundAppData(const std::vector<AppExecFwk::AppStateData> &list);
    std::vector<AppExecFwk::AppStateData> GetForegroundAppData();
private:
    void PostRegisterSetup(const OHOS::sptr<OHOS::IRemoteObject> &object,
        const OHOS::sptr<AppExecFwk::IAppMgr> &appMgr);
    bool hasInit_ { false };
    std::vector<AppExecFwk::AppStateData> foregroundAppData_ {};
    sptr<IRemoteObject> appMgrObject_ = nullptr;
    sptr<AppStateObserverDeathRecipient> appMgrDeathRecipient_ = nullptr;
    std::mutex observerMutex_;
};

#define APP_OBSERVER_MGR ::OHOS::DelayedSingleton<AppObserverManager>::GetInstance()
} // namespace MMI
} // namespace OHOS
#endif // OHOS_APP_STATE_OBSERVER_H
