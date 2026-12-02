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

#include "app_state_observer.h"

#include "bytrace_adapter.h"

#undef MMI_LOG_DOMAIN
#define MMI_LOG_DOMAIN MMI_LOG_SERVER
#undef MMI_LOG_TAG
#define MMI_LOG_TAG "AppStateObserver"

namespace OHOS {
namespace MMI {
namespace {
std::mutex mutex_;
} // namespace
AppObserverManager::AppObserverManager() {}
AppObserverManager::~AppObserverManager() {}

void AppStateObserverDeathRecipient::OnRemoteDied(const wptr<IRemoteObject> &)
{
    MMI_HILOGI("App mgr remote died, reset app state observer");
    APP_OBSERVER_MGR->OnAppMgrDied();
}

void ApplicationStateObserver::OnProcessStateChanged(const AppExecFwk::ProcessData &processData)
{
    CALL_DEBUG_ENTER;
    MMI_HILOGD("Process state change app name:%{public}s, uid:%{public}d, state:%{public}d",
        processData.bundleName.c_str(),
        processData.uid,
        processData.state);
    std::vector<AppExecFwk::AppStateData> list {};
    GetForegroundApplicationInfo(list);
}

OHOS::sptr<OHOS::AppExecFwk::IAppMgr> ApplicationStateObserver::GetAppMgr()
{
    if (appManager_) {
        return appManager_;
    }

    OHOS::sptr<ISystemAbilityManager> systemAbilityManager =
        OHOS::SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    if (!systemAbilityManager) {
        MMI_HILOGE("Get system ability manager failed");
        return nullptr;
    }
    OHOS::sptr<OHOS::IRemoteObject> object = systemAbilityManager->CheckSystemAbility(OHOS::APP_MGR_SERVICE_ID);
    appManager_ = OHOS::iface_cast<OHOS::AppExecFwk::IAppMgr>(object);
    return appManager_;
}

int32_t ApplicationStateObserver::GetForegroundApplicationInfo(std::vector<AppExecFwk::AppStateData> &list)
{
    CALL_DEBUG_ENTER;
    auto appMgr = GetAppMgr();
    CHKPR(appMgr, RET_ERR);
    int32_t ret = appMgr->GetForegroundApplications(list);
    if (ret == RET_OK) {
        MMI_HILOGD("GetForegroundApplications success");
        APP_OBSERVER_MGR->SetForegroundAppData(list);
    }
    return ret;
}

std::vector<AppExecFwk::AppStateData> AppObserverManager::GetForegroundAppData()
{
    BytraceAdapter::StartForegroundAppData("GetForegroundAppData", foregroundAppData_.size());
    std::lock_guard<std::mutex> guard(mutex_);
    BytraceAdapter::StopForegroundAppData();
    return foregroundAppData_;
}

void AppObserverManager::SetForegroundAppData(const std::vector<AppExecFwk::AppStateData> &list)
{
    CALL_DEBUG_ENTER;
    BytraceAdapter::StartForegroundAppData("SetForegroundAppData", list.size());
    std::lock_guard<std::mutex> guard(mutex_);
    foregroundAppData_ = list;
    MMI_HILOGD("The foregroundAppData_.size():%{public}zu", foregroundAppData_.size());
    BytraceAdapter::StopForegroundAppData();
}

void AppObserverManager::InitAppStateObserver()
{
    CALL_DEBUG_ENTER;
    std::lock_guard<std::mutex> observerLock(observerMutex_);
    if (hasInit_) {
        MMI_HILOGI("App state observer has init");
        return;
    }
    OHOS::sptr<ISystemAbilityManager> systemAbilityManager =
        OHOS::SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    if (!systemAbilityManager) {
        MMI_HILOGE("Get system ability manager failed");
        return;
    }
    OHOS::sptr<OHOS::IRemoteObject> object = systemAbilityManager->CheckSystemAbility(OHOS::APP_MGR_SERVICE_ID);
    CHKPV(object);
    sptr<AppExecFwk::IAppMgr> appMgr = OHOS::iface_cast<OHOS::AppExecFwk::IAppMgr>(object);
    CHKPV(appMgr);
    int32_t ret = appMgr->RegisterApplicationStateObserver(new ApplicationStateObserver());
    if (ret != RET_OK) {
        MMI_HILOGE("Register app state observer failed, ret:%{public}d", ret);
        return;
    }
    PostRegisterSetup(object, appMgr);
}

void AppObserverManager::PostRegisterSetup(const OHOS::sptr<OHOS::IRemoteObject> &object,
    const OHOS::sptr<AppExecFwk::IAppMgr> &appMgr)
{
    if (appMgrDeathRecipient_ == nullptr) {
        appMgrDeathRecipient_ = new AppStateObserverDeathRecipient();
    }
    if (!object->AddDeathRecipient(appMgrDeathRecipient_)) {
        MMI_HILOGE("Add app mgr death recipient failed");
    } else {
        appMgrObject_ = object;
    }
    hasInit_ = true;
    MMI_HILOGI("Register app success");
    std::vector<AppExecFwk::AppStateData> list {};
    if (appMgr->GetForegroundApplications(list) == RET_OK) {
        SetForegroundAppData(list);
        MMI_HILOGI("Init foreground app size:%{public}zu", list.size());
    }
}

void AppObserverManager::EnsureAppStateObserver()
{
    {
        std::lock_guard<std::mutex> observerLock(observerMutex_);
        if (hasInit_) {
            return;
        }
    }
    MMI_HILOGI("App state observer not ready, try to register again");
    InitAppStateObserver();
}

void AppObserverManager::OnAppMgrDied()
{
    CALL_DEBUG_ENTER;
    std::lock_guard<std::mutex> observerLock(observerMutex_);
    if (appMgrObject_ != nullptr && appMgrDeathRecipient_ != nullptr) {
        appMgrObject_->RemoveDeathRecipient(appMgrDeathRecipient_);
    }
    appMgrObject_ = nullptr;
    hasInit_ = false;
    std::vector<AppExecFwk::AppStateData> emptyList {};
    SetForegroundAppData(emptyList);
    MMI_HILOGI("App state observer reset after app mgr died");
}
} // namespace MMI
} // namespace OHOS
