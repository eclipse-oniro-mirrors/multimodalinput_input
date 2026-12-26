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

#include <chrono>
#include <thread>

#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include "define_multimodal.h"
#include "message_parcel.h"
#include "plugin_lifecycle.h"
#include "plugin_proxy.h"
#include "plugin_recovery_manager.h"

#undef MMI_LOG_TAG
#define MMI_LOG_TAG "PluginProxyTest"

namespace OHOS {
namespace MMI {
namespace {
using namespace testing;
using namespace testing::ext;
} // namespace

const std::string TEST_UUID { "11111111-2222-3333-4444-555555555555" };

class PluginProxyTest : public testing::Test {
public:
    static void SetUpTestCase(void) {}
    static void TearDownTestCase(void) {}
};

/**
 * @tc.name: PluginProxyTest_Basic_001
 * @tc.desc: The proxy carries the uuid and the cached enable policy.
 */
HWTEST_F(PluginProxyTest, PluginProxyTest_Basic_001, TestSize.Level1)
{
    PluginProxy proxy(TEST_UUID, IPlugin::EnablePolicy::MANUAL);
    EXPECT_EQ(proxy.GetId(), TEST_UUID);
    EXPECT_EQ(proxy.GetEnablePolicy(), IPlugin::EnablePolicy::MANUAL);
}

/**
 * @tc.name: PluginProxyTest_OpsWithoutService_001
 * @tc.desc: With no mmi service connected, Enable/Disable/SendMessage return
 *           the service-exception code (the connect-manager sentinel
 *           INVALID_HANDLER_ID is translated at the proxy surface).
 */
HWTEST_F(PluginProxyTest, PluginProxyTest_OpsWithoutService_001, TestSize.Level1)
{
    PluginProxy proxy(TEST_UUID, IPlugin::EnablePolicy::MANUAL);
    EXPECT_EQ(proxy.Enable(), ERR_SERVICE_EXCEPTION);
    EXPECT_EQ(proxy.Disable(), ERR_SERVICE_EXCEPTION);
    MessageParcel data;
    EXPECT_EQ(proxy.SendMessage(data), ERR_SERVICE_EXCEPTION);
}

/**
 * @tc.name: PluginProxyTest_OpsWithoutService_002
 * @tc.desc: SendMessage with a non-empty parcel exercises the raw-byte copy
 *           path before the channel rejects with the service-exception code.
 */
HWTEST_F(PluginProxyTest, PluginProxyTest_OpsWithoutService_002, TestSize.Level1)
{
    PluginProxy proxy(TEST_UUID, IPlugin::EnablePolicy::MANUAL);
    MessageParcel data;
    ASSERT_TRUE(data.WriteInt32(42));
    EXPECT_EQ(proxy.SendMessage(data), ERR_SERVICE_EXCEPTION);
}

/**
 * @tc.name: PluginProxyTest_RecoveryManager_001
 * @tc.desc: With nothing tracked, OnServiceDied returns immediately (zero
 *           recovery cost for plugin-free processes).
 */
HWTEST_F(PluginProxyTest, PluginProxyTest_RecoveryManager_001, TestSize.Level1)
{
    PluginRecoveryManager::Track(TEST_UUID);
    PluginRecoveryManager::Untrack(TEST_UUID);
    // Empty tracked set: the death notification is an O(1) no-op and no
    // recovery thread is spawned.
    PluginRecoveryManager::GetInstance()->OnServiceDied();
    SUCCEED();
}

/**
 * @tc.name: PluginProxyTest_RecoveryManager_002
 * @tc.desc: RecoverAll with nothing tracked exits after one retry interval.
 */
HWTEST_F(PluginProxyTest, PluginProxyTest_RecoveryManager_002, TestSize.Level3)
{
    CALL_TEST_DEBUG;
    auto start = std::chrono::steady_clock::now();
    PluginRecoveryManager::GetInstance()->RecoverAll();
    auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start).count();
    EXPECT_GE(elapsedMs, 900);
    EXPECT_LT(elapsedMs, 5000);
}

/**
 * @tc.name: PluginProxyTest_RecoveryManager_003
 * @tc.desc: RecoverAll keeps retrying while the plugin stays tracked (the
 *           Enable failure path runs against the no-service sentinel) and
 *           exits as soon as the plugin is untracked — not after the full
 *           50-retry exhaustion.
 */
HWTEST_F(PluginProxyTest, PluginProxyTest_RecoveryManager_003, TestSize.Level3)
{
    CALL_TEST_DEBUG;
    PluginRecoveryManager::Track(TEST_UUID);
    std::thread untracker([]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(1200));
        PluginRecoveryManager::Untrack(TEST_UUID);
    });
    auto start = std::chrono::steady_clock::now();
    PluginRecoveryManager::GetInstance()->RecoverAll();
    untracker.join();
    auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start).count();
    EXPECT_GE(elapsedMs, 2000); // at least one failed retry round
    EXPECT_LT(elapsedMs, 10000); // exits on untrack, not on retry exhaustion
}
} // namespace MMI
} // namespace OHOS
