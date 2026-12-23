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
#include "ffrt.h"
#include "iservice_registry.h"
#include "mmi_log.h"
#include "system_ability_definition.h"
 
#undef MMI_LOG_DOMAIN
#define MMI_LOG_DOMAIN MMI_LOG_HANDLER
#undef MMI_LOG_TAG
#define MMI_LOG_TAG "SaLoadManager"
 
namespace OHOS {
namespace MMI {
namespace {
constexpr int32_t LOAD_REQUEST_ACCEPTED { 0 };
// Acc manager SA id, aligned with the samgr system ability definition.
constexpr int32_t ACC_MANAGER_SERVICE_ID { 801 };
 
const char* SaName(int32_t saId)
{
    switch (saId) {
        case AUDIO_POLICY_SERVICE_ID:
            return "audio_server";
        case ACC_MANAGER_SERVICE_ID:
            return "Acc";
        default:
            return "unknown SA";
    }
}
} // namespace
 
SaLoadManager& SaLoadManager::GetInstance()
{
    static SaLoadManager instance;
    return instance;
}
 
SaLoadManager::SaLoadManager() {}
 
void SaLoadManager::OnVolumeKeyDown()
{
    MMI_HILOGI("[SaLoadManager] Volume key down, check audio SA");
    LoadSa(AUDIO_POLICY_SERVICE_ID);
}
 
void SaLoadManager::OnAccessibilityComboTimeout()
{
    MMI_HILOGI("[SaLoadManager] Acc combination long-press timeout");
    LoadSa(ACC_MANAGER_SERVICE_ID);
}
 
void SaLoadManager::LoadSa(int32_t saId)
{
    ffrt::submit([saId]() {
        auto samgr = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
        if (samgr == nullptr) {
            MMI_HILOGE("[SaLoadManager] Get samgr fail");
            return;
        }
        if (samgr->CheckSystemAbility(saId) != nullptr) {
            MMI_HILOGI("[SaLoadManager] %{public}s (SA: %{public}d) already present",
                SaName(saId), saId);
            return;
        }
        MMI_HILOGI("[SaLoadManager] %{public}s (SA: %{public}d) absent, start to load",
            SaName(saId), saId);
        sptr<ISystemAbilityLoadCallback> callback = new (std::nothrow) SaLoadCallback();
        if (callback == nullptr) {
            MMI_HILOGE("[SaLoadManager] New load callback fail");
            return;
        }
        int32_t ret = samgr->LoadSystemAbility(saId, callback);
        if (ret != LOAD_REQUEST_ACCEPTED) {
            MMI_HILOGE("[SaLoadManager] Load %{public}s (SA: %{public}d) fail, ret:%{public}d",
                SaName(saId), saId, ret);
            return;
        }
        MMI_HILOGI("[SaLoadManager] Load %{public}s (SA: %{public}d) request accepted",
            SaName(saId), saId);
    });
}
 
void SaLoadManager::SaLoadCallback::OnLoadSystemAbilitySuccess(int32_t systemAbilityId,
    const sptr<IRemoteObject>& remoteObject)
{
    MMI_HILOGI("[SaLoadManager] Load %{public}s (SA: %{public}d) pulled up successfully",
        SaName(systemAbilityId), systemAbilityId);
}
 
void SaLoadManager::SaLoadCallback::OnLoadSystemAbilityFail(int32_t systemAbilityId, int32_t errCode)
{
    MMI_HILOGI("[SaLoadManager] Load %{public}s (SA: %{public}d) fail, errCode:%{public}d",
        SaName(systemAbilityId), systemAbilityId, errCode);
}
} // namespace MMI
} // namespace OHOS
#endif // OHOS_BUILD_ENABLE_SA_LAUNCH_ON_DEMAND