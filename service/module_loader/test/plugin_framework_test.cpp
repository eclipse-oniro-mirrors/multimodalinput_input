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
#include <gmock/gmock.h>

#include "message_parcel.h"
#include "multimodal_input_plugin_manager.h"
#include "plugin_lifecycle.h"

#undef MMI_LOG_TAG
#define MMI_LOG_TAG "PluginFrameworkTest"

namespace OHOS {
namespace MMI {
namespace {
using namespace testing;
using namespace testing::ext;
} // namespace

const std::string TEST_UUID { "11111111-2222-3333-4444-555555555555" };
constexpr int32_t TEST_UID { 6696 };

class PluginFrameworkTest : public testing::Test {
public:
    static void SetUpTestCase(void) {}
    static void TearDownTestCase(void) {}
};

/**
 * @tc.name: PluginFrameworkTest_GetPluginPolicy_001
 * @tc.desc: Empty uuid is rejected with PARAM_INPUT_INVALID.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_GetPluginPolicy_001, TestSize.Level1)
{
    int32_t policy = -1;
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    EXPECT_EQ(mgr->GetPluginPolicy(TEST_UID, "", policy), PARAM_INPUT_INVALID);
}

/**
 * @tc.name: PluginFrameworkTest_GetPluginPolicy_002
 * @tc.desc: The caller-level gate rejects uids not declared in any plugin
 *           config (BR-4 probe-surface closure): with an empty config table
 *           every caller is unauthorized — ERROR_NO_PERMISSION comes before
 *           uuid validation.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_GetPluginPolicy_002, TestSize.Level1)
{
    int32_t policy = -1;
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    EXPECT_EQ(mgr->GetPluginPolicy(TEST_UID, TEST_UUID, policy), ERROR_NO_PERMISSION);
}

/**
 * @tc.name: PluginFrameworkTest_EnablePluginById_001
 * @tc.desc: Enable with an unauthorized caller (uid not in any config)
 *           fails synchronously with ERROR_NO_PERMISSION (no in-flight side
 *           effect); the promise settles with the same code.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_EnablePluginById_001, TestSize.Level1)
{
    auto result = std::make_shared<std::promise<int32_t>>();
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    EXPECT_EQ(mgr->EnablePluginById(TEST_UID, TEST_UUID, result), ERROR_NO_PERMISSION);
    // The promise is settled inline on failure paths — the binder thread
    // would observe the same code after (or without) waiting.
    EXPECT_EQ(result->get_future().get(), ERROR_NO_PERMISSION);
}

/**
 * @tc.name: PluginFrameworkTest_DisablePluginById_001
 * @tc.desc: Disable with an unauthorized caller is rejected with
 *           ERROR_NO_PERMISSION (caller-level gate precedes uuid checks).
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_DisablePluginById_001, TestSize.Level1)
{
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    EXPECT_EQ(mgr->DisablePluginById(TEST_UID, TEST_UUID), ERROR_NO_PERMISSION);
}

/**
 * @tc.name: PluginFrameworkTest_SendPluginMessage_001
 * @tc.desc: Message from an unauthorized caller is rejected with
 *           ERROR_NO_PERMISSION before any routing checks.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_SendPluginMessage_001, TestSize.Level1)
{
    PacMap data;
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    EXPECT_EQ(mgr->SendPluginMessage(TEST_UID, TEST_UUID, data, nullptr),
        ERROR_NO_PERMISSION);
}

/**
 * @tc.name: PluginFrameworkTest_InputPluginMessageCallback_001
 * @tc.desc: RegisterMessageCallback rejects a null callback.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_InputPluginMessageCallback_001, TestSize.Level1)
{
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_NE(plugin, nullptr);
    EXPECT_EQ(plugin->RegisterMessageCallback(nullptr), PARAM_INPUT_INVALID);
    // Unregistered callback = plugin does not support messages.
    PacMap data;
    EXPECT_EQ(plugin->DeliverMessage(data, nullptr), ERR_PLUGIN_MESSAGE_SEND_FAILED);
}

/**
 * @tc.name: PluginFrameworkTest_InputPluginMessageCallback_002
 * @tc.desc: A registered callback receives the delivered payload; in-process
 *           message round-trip (business -> plugin) works end to end.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_InputPluginMessageCallback_002, TestSize.Level1)
{
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_NE(plugin, nullptr);
    PacMap data;
    data.PutIntValue("cmd", 42);
    int32_t received = 0;
    auto callback = [&received](const PacMap &msg, const sptr<IRemoteObject> &reply) {
        received = msg.GetIntValue("cmd");
    };
    EXPECT_EQ(plugin->RegisterMessageCallback(callback), RET_OK);
    EXPECT_EQ(plugin->DeliverMessage(data, nullptr), RET_OK);
    EXPECT_EQ(received, 42);
}

/**
 * @tc.name: PluginFrameworkTest_InputPluginSendPluginMessage_001
 * @tc.desc: Plugin -> business forwarding rejects a null target.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_InputPluginSendPluginMessage_001, TestSize.Level1)
{
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_NE(plugin, nullptr);
    PacMap data;
    EXPECT_EQ(plugin->SendPluginMessage(nullptr, data), ERR_PLUGIN_MESSAGE_SEND_FAILED);
}

/**
 * @tc.name: PluginFrameworkTest_InputPluginSendPluginMessage_002
 * @tc.desc: Plugin -> business forwarding reaches a MessageHandlerStub in the
 *           same process via the OnMessage wire convention (binder local
 *           dispatch), covering the full dumb-pipe forward path.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_InputPluginSendPluginMessage_002, TestSize.Level1)
{
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_NE(plugin, nullptr);
    int32_t received = 0;
    // Build a concrete handler via a small local stub.
    class CountingHandler : public IMessageHandler {
    public:
        explicit CountingHandler(int32_t &sink) : sink_(sink) {}
        int32_t OnMessage(PacMap data) override
        {
            sink_ = data.GetIntValue("cmd");
            return RET_OK;
        }
    private:
        int32_t &sink_;
    };
    std::shared_ptr<IMessageHandler> handler2 = std::make_shared<CountingHandler>(received);
    sptr<IRemoteObject> target = MakeMessageStub(handler2);
    ASSERT_NE(target, nullptr);
    PacMap data;
    data.PutIntValue("cmd", 7);
    EXPECT_EQ(plugin->SendPluginMessage(target, data), RET_OK);
    // Local binder dispatch is synchronous in-process: the handler has run.
    EXPECT_EQ(received, 7);
}

/**
 * @tc.name: PluginFrameworkTest_InputPluginGetWindowTypeById_001
 * @tc.desc: Window-id lookup of an unknown window returns PARAM_INPUT_INVALID
 *           (the WMS-assigned windowType is a pure passthrough; with an empty
 *           window table in the test environment the lookup must fail cleanly).
 *           displayId is required (from the event); an unknown display falls
 *           back to the default group and still fails cleanly.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_InputPluginGetWindowTypeById_001, TestSize.Level1)
{
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_NE(plugin, nullptr);
    int32_t windowType = 0;
    EXPECT_EQ(plugin->GetWindowTypeById(-1, 0, windowType), PARAM_INPUT_INVALID);
    EXPECT_EQ(plugin->GetWindowTypeById(12345, 0, windowType), PARAM_INPUT_INVALID);
    EXPECT_EQ(plugin->GetWindowTypeById(12345, 1, windowType), PARAM_INPUT_INVALID);
}
} // namespace MMI
} // namespace OHOS
