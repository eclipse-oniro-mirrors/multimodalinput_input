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

#ifndef SA_LOAD_MANAGER_H
#define SA_LOAD_MANAGER_H
 
#ifdef OHOS_BUILD_ENABLE_SA_LAUNCH_ON_DEMAND
#include "iremote_object.h"
#include "isystem_ability_load_callback.h"
#include "system_ability_load_callback_stub.h"
#endif // OHOS_BUILD_ENABLE_SA_LAUNCH_ON_DEMAND
 
namespace OHOS {
namespace MMI {
#ifdef OHOS_BUILD_ENABLE_SA_LAUNCH_ON_DEMAND
 
class SaLoadManager final {
public:
    static SaLoadManager& GetInstance();
    ~SaLoadManager() = default;
    DISALLOW_COPY_AND_MOVE(SaLoadManager);
 
    // Volume key pressed (down edge). Check and load audio SA if absent.
    void OnVolumeKeyDown();
    // Volume-up + volume-down combination long-press timeout reached,
    // with both keys still pressed. Check and load the Acc manager SA if absent.
    void OnAccessibilityComboTimeout();
 
private:
    SaLoadManager();
    void LoadSa(int32_t saId);
 
    class SaLoadCallback final : public SystemAbilityLoadCallbackStub {
    public:
        SaLoadCallback() = default;
        ~SaLoadCallback() = default;
 
        void OnLoadSystemAbilitySuccess(int32_t systemAbilityId,
            const sptr<IRemoteObject>& remoteObject) override;
        void OnLoadSystemAbilityFail(int32_t systemAbilityId, int32_t errCode) override;
    };
};
 
#define SA_LOAD_MGR (::OHOS::MMI::SaLoadManager::GetInstance())
#endif // OHOS_BUILD_ENABLE_SA_LAUNCH_ON_DEMAND
} // namespace MMI
} // namespace OHOS
#endif // SA_LOAD_MANAGER_H