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
constexpr int32_t ACC_SA_ID { 801 }; // Acc manager SA id

int32_t g_loadCallCount { 0 };
int32_t g_loadRet { 0 };
int32_t g_lastSaId { -1 };
bool g_saPresent { false };
} // namespace

class SaLoadManagerTest : public testing::Test {
public:
    static void SetUpTestCase(void) {}
    static void TearDownTestCase(void) {}

    void SetUp()
    {
        auto &mgr = SaLoadManager::GetInstance();
        mgr.loadingSaIds_.clear();
        g_loadCallCount = 0;
        g_loadRet = 0;
        g_lastSaId = -1;
        g_saPresent = false;
        mgr.checkSaPresentFunc_ = [](int32_t saId) {
            return g_saPresent;
        };
        mgr.loadSaFunc_ = [](int32_t saId, const sptr<ISystemAbilityLoadCallback> &callback) {
            ++g_loadCallCount;
            g_lastSaId = saId;
            return g_loadRet;
        };
        mgr.postTaskFunc_ = [](std::function<void()> task) {
            task();
        };
    }
};

/**
 * @tc.name: SaLoadManagerTest_OnVolumeKeyDown_001
 * @tc.desc: Volume key down, audio SA present, no load request
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SaLoadManagerTest, SaLoadManagerTest_OnVolumeKeyDown_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    g_saPresent = true;
    SaLoadManager::GetInstance().OnVolumeKeyDown();
    EXPECT_EQ(g_loadCallCount, 0);
}

/**
 * @tc.name: SaLoadManagerTest_OnVolumeKeyDown_002
 * @tc.desc: Volume key down, audio SA absent, load audio SA
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SaLoadManagerTest, SaLoadManagerTest_OnVolumeKeyDown_002, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    g_saPresent = false;
    SaLoadManager::GetInstance().OnVolumeKeyDown();
    EXPECT_EQ(g_loadCallCount, 1);
    EXPECT_EQ(g_lastSaId, AUDIO_SA_ID);
}

/**
 * @tc.name: SaLoadManagerTest_OnVolumeKeyDown_003
 * @tc.desc: Volume key down twice in a row while load in progress, only one load request
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SaLoadManagerTest, SaLoadManagerTest_OnVolumeKeyDown_003, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    g_saPresent = false;
    auto &mgr = SaLoadManager::GetInstance();
    mgr.OnVolumeKeyDown();
    mgr.OnVolumeKeyDown();
    EXPECT_EQ(g_loadCallCount, 1);
}

/**
 * @tc.name: SaLoadManagerTest_OnVolumeKeyDown_004
 * @tc.desc: Load request rejected, loading mark cleared, next key down can load again
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SaLoadManagerTest, SaLoadManagerTest_OnVolumeKeyDown_004, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    g_saPresent = false;
    g_loadRet = -1;
    auto &mgr = SaLoadManager::GetInstance();
    mgr.OnVolumeKeyDown();
    mgr.OnVolumeKeyDown();
    EXPECT_EQ(g_loadCallCount, 2);
}

/**
 * @tc.name: SaLoadManagerTest_OnAccessibilityComboTimeout_001
 * @tc.desc: Combination timeout, Acc SA absent, load Acc SA
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SaLoadManagerTest, SaLoadManagerTest_OnAccessibilityComboTimeout_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    g_saPresent = false;
    SaLoadManager::GetInstance().OnAccessibilityComboTimeout();
    EXPECT_EQ(g_loadCallCount, 1);
    EXPECT_EQ(g_lastSaId, ACC_SA_ID);
}

/**
 * @tc.name: SaLoadManagerTest_OnAccessibilityComboTimeout_002
 * @tc.desc: Combination timeout, Acc SA present, no load request
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SaLoadManagerTest, SaLoadManagerTest_OnAccessibilityComboTimeout_002, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    g_saPresent = true;
    SaLoadManager::GetInstance().OnAccessibilityComboTimeout();
    EXPECT_EQ(g_loadCallCount, 0);
}

/**
 * @tc.name: SaLoadManagerTest_LoadCallback_001
 * @tc.desc: Load callback success/fail clears loading mark
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SaLoadManagerTest, SaLoadManagerTest_LoadCallback_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    auto &mgr = SaLoadManager::GetInstance();
    mgr.loadingSaIds_.insert(AUDIO_SA_ID);
    SaLoadManager::SaLoadCallback callback;
    sptr<IRemoteObject> remoteObject = nullptr;
    callback.OnLoadSystemAbilitySuccess(AUDIO_SA_ID, remoteObject);
    EXPECT_TRUE(mgr.loadingSaIds_.empty());

    mgr.loadingSaIds_.insert(AUDIO_SA_ID);
    callback.OnLoadSystemAbilityFail(AUDIO_SA_ID, -1);
    EXPECT_TRUE(mgr.loadingSaIds_.empty());
}
} // namespace MMI
} // namespace OHOS
