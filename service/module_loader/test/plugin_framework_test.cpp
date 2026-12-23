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
    PluginMsgParcel msg;
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    EXPECT_EQ(mgr->SendPluginMessage(TEST_UID, TEST_UUID, msg), ERROR_NO_PERMISSION);
}

/**
 * @tc.name: PluginFrameworkTest_InputPluginDeliverMessage_001
 * @tc.desc: Delivery without an initialized plugin object fails cleanly.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_InputPluginDeliverMessage_001, TestSize.Level1)
{
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_NE(plugin, nullptr);
    MessageParcel data;
    EXPECT_EQ(plugin->DeliverMessage(data), ERR_SERVICE_EXCEPTION);
}

namespace {
class MessageMockPlugin : public IInputPlugin {
public:
    int32_t GetPriority() const override { return 200; }
    const std::string GetVersion() const override { return "1.0"; }
    const std::string GetName() const override { return "msg-mock"; }
    InputPluginStage GetStage() const override { return InputPluginStage::INPUT_BEFORE_INTERCEPT; }
    PluginResult HandleEvent(libinput_event *event, std::shared_ptr<IPluginData> data) const override
    {
        return PluginResult::UseNoNeedReissue;
    }
    PluginResult HandleEvent(std::shared_ptr<PointerEvent> event, std::shared_ptr<IPluginData> data) const override
    {
        return PluginResult::UseNoNeedReissue;
    }
    PluginResult HandleEvent(std::shared_ptr<KeyEvent> event, std::shared_ptr<IPluginData> data) const override
    {
        return PluginResult::UseNoNeedReissue;
    }
    PluginResult HandleEvent(std::shared_ptr<AxisEvent> event, std::shared_ptr<IPluginData> data) const override
    {
        return PluginResult::UseNoNeedReissue;
    }
    void HandleMonitorStatus(bool monitorStatus, const std::string &monitorType) const override {}
    int32_t OnMessage(MessageParcel &data) const override
    {
        int32_t cmd = 0;
        if (!data.ReadInt32(cmd)) {
            return ERR_INVALID_VALUE;
        }
        received = cmd;
        return RET_OK;
    }
    mutable int32_t received = 0;
};
} // namespace

/**
 * @tc.name: PluginFrameworkTest_InputPluginDeliverMessage_002
 * @tc.desc: The plugin's OnMessage override receives the rebuilt parcel and
 *           reads the custom protocol (business writes, plugin reads).
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_InputPluginDeliverMessage_002, TestSize.Level1)
{
    auto mock = std::make_shared<MessageMockPlugin>();
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_NE(plugin, nullptr);
    ASSERT_EQ(plugin->Init(mock), RET_OK);
    // Business side: write the protocol stream (plugin reads in the same order).
    MessageParcel out;
    ASSERT_TRUE(out.WriteInt32(42));
    PluginMsgParcel msg;
    msg.raw.assign(reinterpret_cast<const uint8_t *>(out.GetData()),
        reinterpret_cast<const uint8_t *>(out.GetData()) + out.GetDataSize());
    // Manager-side rebuild path: raw bytes back into a fresh parcel.
    MessageParcel in;
    ASSERT_TRUE(in.WriteBuffer(msg.raw.data(), msg.raw.size()));
    EXPECT_EQ(plugin->DeliverMessage(in), RET_OK);
    EXPECT_EQ(mock->received, 42);
}

/**
 * @tc.name: PluginFrameworkTest_InputPluginDeliverMessage_003
 * @tc.desc: A plugin that does not override OnMessage gets the default
 *           (accept-and-ignore) — dispatch is success, no crash.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_InputPluginDeliverMessage_003, TestSize.Level1)
{
    class DefaultPlugin : public MessageMockPlugin {
    public:
        int32_t OnMessage(MessageParcel &data) const override
        {
            return IInputPlugin::OnMessage(data); // explicit default
        }
    };
    auto mock = std::make_shared<DefaultPlugin>();
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_NE(plugin, nullptr);
    ASSERT_EQ(plugin->Init(mock), RET_OK);
    MessageParcel in;
    ASSERT_TRUE(in.WriteInt32(7));
    EXPECT_EQ(plugin->DeliverMessage(in), RET_OK);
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
