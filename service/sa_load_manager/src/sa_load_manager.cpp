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

#include "sa_load_manager.h"

#ifdef OHOS_BUILD_ENABLE_SA_LAUNCH_ON_DEMAND
#include "iservice_registry.h"
#include "mmi_log.h"
#include "system_ability_definition.h"
#include "timer_manager.h"

#undef MMI_LOG_DOMAIN
#define MMI_LOG_DOMAIN MMI_LOG_HANDLER
#undef MMI_LOG_TAG
#define MMI_LOG_TAG "SaLoadManager"

namespace OHOS {
namespace MMI {
namespace {
constexpr int32_t REPEAT_ONCE { 1 };
constexpr int32_t LOAD_SA_FAIL { -1 };
// Acc manager SA id, aligned with the samgr system ability definition.
constexpr int32_t ACC_MANAGER_SERVICE_ID { 801 };
const std::string POST_TASK_NAME { "SaLoadManager" };
} // namespace

SaLoadManager& SaLoadManager::GetInstance()
{
    static SaLoadManager instance;
    return instance;
}

SaLoadManager::SaLoadManager()
{
    checkSaPresentFunc_ = [](int32_t saId) {
        auto samgr = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
        if (samgr == nullptr) {
            MMI_HILOGE("[SaLoadManager] Get samgr fail");
            return false;
        }
        return samgr->CheckSystemAbility(saId) != nullptr;
    };
    loadSaFunc_ = [](int32_t saId, const sptr<ISystemAbilityLoadCallback>& callback) {
        auto samgr = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
        if (samgr == nullptr) {
            MMI_HILOGE("[SaLoadManager] Get samgr fail");
            return LOAD_SA_FAIL;
        }
        return samgr->LoadSystemAbility(saId, callback);
    };
    postTaskFunc_ = [](std::function<void()> task) {
        // Post the load action out of the key dispatch path.
        // Timer manager clamps interval to its minimum, the task runs on next timer loop.
        int32_t timerId = TimerMgr->AddTimer(0, REPEAT_ONCE, task, POST_TASK_NAME);
        if (timerId < 0) {
            MMI_HILOGE("[SaLoadManager] Post load task fail");
        }
    };
}

void SaLoadManager::OnVolumeKeyDown()
{
    MMI_HILOGI("[SaLoadManager] Volume key down, check audio SA");
    postTaskFunc_([this]() {
        LoadSa(AUDIO_POLICY_SERVICE_ID);
    });
}

void SaLoadManager::OnAccessibilityComboTimeout()
{
    MMI_HILOGI("[SaLoadManager] Acc combination timeout, check Acc SA");
    postTaskFunc_([this]() {
        LoadSa(ACC_MANAGER_SERVICE_ID);
    });
}

void SaLoadManager::LoadSa(int32_t saId)
{
    std::lock_guard<std::mutex> lock(mtx_);
    if (loadingSaIds_.find(saId) != loadingSaIds_.end()) {
        MMI_HILOGI("[SaLoadManager] SA %{public}d is being loaded, skip", saId);
        return;
    }
    if (checkSaPresentFunc_(saId)) {
        MMI_HILOGI("[SaLoadManager] SA %{public}d already present", saId);
        return;
    }
    MMI_HILOGI("[SaLoadManager] SA %{public}d absent, start to load", saId);
    loadingSaIds_.insert(saId);
    sptr<ISystemAbilityLoadCallback> callback = new (std::nothrow) SaLoadCallback();
    if (callback == nullptr) {
        MMI_HILOGE("[SaLoadManager] New load callback fail");
        loadingSaIds_.erase(saId);
        return;
    }
    int32_t ret = loadSaFunc_(saId, callback);
    constexpr int32_t LOAD_REQUEST_ACCEPTED { 0 };
    if (ret != LOAD_REQUEST_ACCEPTED) {
        MMI_HILOGE("[SaLoadManager] Load SA %{public}d fail, ret:%{public}d", saId, ret);
        loadingSaIds_.erase(saId);
        return;
    }
    MMI_HILOGI("[SaLoadManager] Load SA %{public}d request accepted", saId);
}

void SaLoadManager::ClearLoading(int32_t saId)
{
    std::lock_guard<std::mutex> lock(mtx_);
    loadingSaIds_.erase(saId);
}

void SaLoadManager::SaLoadCallback::OnLoadSystemAbilitySuccess(int32_t systemAbilityId,
    const sptr<IRemoteObject>& remoteObject)
{
    MMI_HILOGI("[SaLoadManager] Load SA %{public}d success", systemAbilityId);
    SaLoadManager::GetInstance().ClearLoading(systemAbilityId);
}

void SaLoadManager::SaLoadCallback::OnLoadSystemAbilityFail(int32_t systemAbilityId, int32_t errCode)
{
    MMI_HILOGI("[SaLoadManager] Load SA %{public}d fail, errCode:%{public}d", systemAbilityId, errCode);
    SaLoadManager::GetInstance().ClearLoading(systemAbilityId);
}
} // namespace MMI
} // namespace OHOS
#endif // OHOS_BUILD_ENABLE_SA_LAUNCH_ON_DEMAND
