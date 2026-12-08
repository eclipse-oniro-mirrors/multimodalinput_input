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
 * @tc.desc: Undeclared uuid (no config entry) is rejected — the declaration
 *           domain boundary (Z plan).
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_GetPluginPolicy_002, TestSize.Level1)
{
    int32_t policy = -1;
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    EXPECT_EQ(mgr->GetPluginPolicy(TEST_UID, TEST_UUID, policy), PARAM_INPUT_INVALID);
}

/**
 * @tc.name: PluginFrameworkTest_EnablePluginById_001
 * @tc.desc: Enable with undeclared uuid fails synchronously with
 *           PARAM_INPUT_INVALID (no in-flight side effect).
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_EnablePluginById_001, TestSize.Level1)
{
    auto result = std::make_shared<std::promise<int32_t>>();
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    EXPECT_EQ(mgr->EnablePluginById(TEST_UID, TEST_UUID, result), PARAM_INPUT_INVALID);
    // The promise is settled inline on failure paths — the binder thread
    // would observe the same code after (or without) waiting.
    EXPECT_EQ(result->get_future().get(), PARAM_INPUT_INVALID);
}

/**
 * @tc.name: PluginFrameworkTest_DisablePluginById_001
 * @tc.desc: Disable with undeclared uuid is rejected.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_DisablePluginById_001, TestSize.Level1)
{
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    EXPECT_EQ(mgr->DisablePluginById(TEST_UID, TEST_UUID), PARAM_INPUT_INVALID);
}

/**
 * @tc.name: PluginFrameworkTest_SendPluginMessage_001
 * @tc.desc: Message to an unloaded plugin is unreachable: delivery lookup
 *           guard returns ERR_PLUGIN_MESSAGE_SEND_FAILED.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_SendPluginMessage_001, TestSize.Level1)
{
    PacMap data;
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    EXPECT_EQ(mgr->SendPluginMessage(TEST_UID, TEST_UUID, data, nullptr),
        ERR_PLUGIN_MESSAGE_SEND_FAILED);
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
} // namespace MMI
} // namespace OHOS
