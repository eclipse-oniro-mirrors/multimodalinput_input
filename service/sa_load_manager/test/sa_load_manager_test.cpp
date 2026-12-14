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

#include <gtest/gtest.h>
 
#include "mmi_log.h"
#include "sa_load_manager.h"
#include "system_ability_definition.h"
 
#undef MMI_LOG_TAG
#define MMI_LOG_TAG "SaLoadManagerTest"
 
namespace OHOS {
namespace MMI {
namespace {
using namespace testing::ext;
constexpr int32_t AUDIO_SA_ID { AUDIO_POLICY_SERVICE_ID };
} // namespace
 
class SaLoadManagerTest : public testing::Test {
public:
    static void SetUpTestCase(void) {}
    static void TearDownTestCase(void) {}
    void SetUp() {}
    void TearDown() {}
};
 
/**
 * @tc.name: SaLoadManagerTest_GetInstance_001
 * @tc.desc: SaLoadManager is a singleton, GetInstance returns the same object
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SaLoadManagerTest, SaLoadManagerTest_GetInstance_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    SaLoadManager& firstInstance = SaLoadManager::GetInstance();
    SaLoadManager& secondInstance = SaLoadManager::GetInstance();
    EXPECT_EQ(&firstInstance, &secondInstance);
    firstInstance.OnVolumeKeyDown();
    SaLoadManager& thirdInstance = SaLoadManager::GetInstance();
    EXPECT_EQ(&firstInstance, &thirdInstance);
}
 
/**
 * @tc.name: SaLoadManagerTest_OnVolumeKeyDown_001
 * @tc.desc: Volume key down in host UT (samgr absent) does not block or crash
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SaLoadManagerTest, SaLoadManagerTest_OnVolumeKeyDown_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    SaLoadManager& instance = SaLoadManager::GetInstance();
    instance.OnVolumeKeyDown();
    SaLoadManager& instanceAfterCall = SaLoadManager::GetInstance();
    instanceAfterCall.OnVolumeKeyDown();
    EXPECT_EQ(&instance, &instanceAfterCall);
}
 
/**
 * @tc.name: SaLoadManagerTest_OnAccessibilityComboTimeout_001
 * @tc.desc: Combination timeout in host UT (samgr absent) does not block or crash
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SaLoadManagerTest, SaLoadManagerTest_OnAccessibilityComboTimeout_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    SaLoadManager& instance = SaLoadManager::GetInstance();
    instance.OnAccessibilityComboTimeout();
    SaLoadManager& instanceAfterCall = SaLoadManager::GetInstance();
    instanceAfterCall.OnAccessibilityComboTimeout();
    EXPECT_EQ(&instance, &instanceAfterCall);
}
 
/**
 * @tc.name: SaLoadManagerTest_LoadCallback_001
 * @tc.desc: Load callback success/fail only reports logs
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SaLoadManagerTest, SaLoadManagerTest_LoadCallback_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    SaLoadManager::SaLoadCallback callback;
    sptr<IRemoteObject> remoteObject = nullptr;
    callback.OnLoadSystemAbilitySuccess(AUDIO_SA_ID, remoteObject);
    callback.OnLoadSystemAbilityFail(AUDIO_SA_ID, -1);
    EXPECT_TRUE(true);
}
} // namespace MMI
} // namespace OHOS