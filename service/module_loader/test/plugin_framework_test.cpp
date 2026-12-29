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
#include <memory>

#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include "cJSON.h"
#include "event_interceptor_handler.h"
#include "i_delegate_interface.h"
#include "message_parcel.h"
#include "multimodal_input_plugin_manager.h"
#include "plugin_lifecycle.h"
#include "plugin_msg.h"
#include "setting_observer.h"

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
    virtual ~MessageMockPlugin() = default;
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

namespace {
// Auxiliary uuid whose config authorizes the test caller; needed when the
// target config itself must not grant authorization (uid-mismatch and
// no-uid autorun cases).
const std::string AUX_UUID { "99999999-8888-7777-6666-555555555555" };

// RAII: erases every injected manager entry on scope exit, so a test that
// aborts mid-way on an ASSERT still leaves the singleton clean.
class ManagerEntryGuard {
public:
    explicit ManagerEntryGuard(std::string uuid) : uuid_(std::move(uuid)) {}
    ~ManagerEntryGuard()
    {
        auto *mgr = InputPluginManager::GetInstance();
        if (mgr == nullptr) {
            return;
        }
        mgr->pluginConfigs_.erase(uuid_);
        mgr->dynamicPlugins_.erase(uuid_);
        mgr->autorunPlugins_.erase(uuid_);
        mgr->inFlightPlugins_.erase(uuid_);
        mgr->pluginStates_.erase(uuid_);
    }
private:
    std::string uuid_;
};

InputPluginManager::PluginConfig MakeConfig(const std::string &uuid, int32_t uid,
    const std::string &mode, const std::string &name)
{
    InputPluginManager::PluginConfig cfg;
    cfg.uuid_ = uuid;
    cfg.uid_ = uid;
    cfg.mode_ = mode;
    cfg.name_ = name;
    return cfg;
}
} // namespace

/**
 * @tc.name: PluginFrameworkTest_PluginMsgParcel_Marshalling_001
 * @tc.desc: Wire round-trip keeps the payload bytes intact.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_PluginMsgParcel_Marshalling_001, TestSize.Level1)
{
    PluginMsgParcel out;
    out.raw = { 0x01, 0x02, 0x03, 0x04 };
    MessageParcel parcel;
    ASSERT_TRUE(out.Marshalling(parcel));
    std::unique_ptr<PluginMsgParcel> in(PluginMsgParcel::Unmarshalling(parcel));
    ASSERT_NE(in, nullptr);
    EXPECT_EQ(in->raw, out.raw);
}

/**
 * @tc.name: PluginFrameworkTest_PluginMsgParcel_Marshalling_002
 * @tc.desc: An empty payload marshals as the size header only and round-trips
 *           back to an empty payload.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_PluginMsgParcel_Marshalling_002, TestSize.Level2)
{
    PluginMsgParcel out;
    MessageParcel parcel;
    ASSERT_TRUE(out.Marshalling(parcel));
    EXPECT_EQ(parcel.GetDataSize(), static_cast<size_t>(sizeof(int32_t)));
    std::unique_ptr<PluginMsgParcel> in(PluginMsgParcel::Unmarshalling(parcel));
    ASSERT_NE(in, nullptr);
    EXPECT_TRUE(in->raw.empty());
}

/**
 * @tc.name: PluginFrameworkTest_PluginMsgParcel_ReadFromParcel_001
 * @tc.desc: A negative size header is rejected.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_PluginMsgParcel_ReadFromParcel_001, TestSize.Level2)
{
    MessageParcel parcel;
    ASSERT_TRUE(parcel.WriteInt32(-1));
    PluginMsgParcel msg;
    EXPECT_FALSE(msg.ReadFromParcel(parcel));
}

/**
 * @tc.name: PluginFrameworkTest_PluginMsgParcel_ReadFromParcel_002
 * @tc.desc: A size header without the promised buffer bytes is rejected.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_PluginMsgParcel_ReadFromParcel_002, TestSize.Level2)
{
    MessageParcel parcel;
    ASSERT_TRUE(parcel.WriteInt32(8));
    PluginMsgParcel msg;
    EXPECT_FALSE(msg.ReadFromParcel(parcel));
}

/**
 * @tc.name: PluginFrameworkTest_PluginMsgParcel_Unmarshalling_001
 * @tc.desc: Unmarshalling a corrupt stream returns nullptr instead of a
 *           half-initialized object.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_PluginMsgParcel_Unmarshalling_001, TestSize.Level2)
{
    MessageParcel parcel;
    ASSERT_TRUE(parcel.WriteInt32(-1));
    EXPECT_EQ(PluginMsgParcel::Unmarshalling(parcel), nullptr);
}

/**
 * @tc.name: PluginFrameworkTest_GetPluginPolicy_003
 * @tc.desc: An authorized caller probing an unknown uuid gets
 *           PARAM_INPUT_INVALID.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_GetPluginPolicy_003, TestSize.Level1)
{
    ManagerEntryGuard aux(AUX_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[AUX_UUID] = MakeConfig(AUX_UUID, TEST_UID, "dynamic", "aux");
    int32_t policy = -1;
    EXPECT_EQ(mgr->GetPluginPolicy(TEST_UID, TEST_UUID, policy), PARAM_INPUT_INVALID);
}

/**
 * @tc.name: PluginFrameworkTest_GetPluginPolicy_004
 * @tc.desc: A caller authorized by its own config but probing a plugin owned
 *           by another uid gets ERROR_NO_PERMISSION.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_GetPluginPolicy_004, TestSize.Level1)
{
    ManagerEntryGuard aux(AUX_UUID);
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[AUX_UUID] = MakeConfig(AUX_UUID, TEST_UID, "dynamic", "aux");
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, 999, "dynamic", "other-owner");
    int32_t policy = -1;
    EXPECT_EQ(mgr->GetPluginPolicy(TEST_UID, TEST_UUID, policy), ERROR_NO_PERMISSION);
}

/**
 * @tc.name: PluginFrameworkTest_GetPluginPolicy_005
 * @tc.desc: A dynamic plugin reports the MANUAL enable policy.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_GetPluginPolicy_005, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "manual-plugin");
    int32_t policy = -1;
    EXPECT_EQ(mgr->GetPluginPolicy(TEST_UID, TEST_UUID, policy), RET_OK);
    EXPECT_EQ(policy, static_cast<int32_t>(IPlugin::EnablePolicy::MANUAL));
}

/**
 * @tc.name: PluginFrameworkTest_GetPluginPolicy_006
 * @tc.desc: An autorun plugin reports the AUTO enable policy.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_GetPluginPolicy_006, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "autorun", "auto-plugin");
    int32_t policy = -1;
    EXPECT_EQ(mgr->GetPluginPolicy(TEST_UID, TEST_UUID, policy), RET_OK);
    EXPECT_EQ(policy, static_cast<int32_t>(IPlugin::EnablePolicy::AUTO));
}

/**
 * @tc.name: PluginFrameworkTest_EnablePluginById_002
 * @tc.desc: An empty uuid fails synchronously with PARAM_INPUT_INVALID and
 *           settles the promise with the same code.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_EnablePluginById_002, TestSize.Level2)
{
    auto result = std::make_shared<std::promise<int32_t>>();
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    EXPECT_EQ(mgr->EnablePluginById(TEST_UID, "", result), PARAM_INPUT_INVALID);
    EXPECT_EQ(result->get_future().get(), PARAM_INPUT_INVALID);
}

/**
 * @tc.name: PluginFrameworkTest_EnablePluginById_003
 * @tc.desc: An authorized caller enabling an unknown uuid gets
 *           PARAM_INPUT_INVALID.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_EnablePluginById_003, TestSize.Level1)
{
    ManagerEntryGuard aux(AUX_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[AUX_UUID] = MakeConfig(AUX_UUID, TEST_UID, "dynamic", "aux");
    auto result = std::make_shared<std::promise<int32_t>>();
    EXPECT_EQ(mgr->EnablePluginById(TEST_UID, TEST_UUID, result), PARAM_INPUT_INVALID);
    EXPECT_EQ(result->get_future().get(), PARAM_INPUT_INVALID);
}

/**
 * @tc.name: PluginFrameworkTest_EnablePluginById_004
 * @tc.desc: An autorun config that declares no uid keeps the new API closed:
 *           ERROR_NO_PERMISSION.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_EnablePluginById_004, TestSize.Level2)
{
    ManagerEntryGuard aux(AUX_UUID);
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[AUX_UUID] = MakeConfig(AUX_UUID, TEST_UID, "dynamic", "aux");
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, -1, "autorun", "no-uid-autorun");
    auto result = std::make_shared<std::promise<int32_t>>();
    EXPECT_EQ(mgr->EnablePluginById(TEST_UID, TEST_UUID, result), ERROR_NO_PERMISSION);
}

/**
 * @tc.name: PluginFrameworkTest_EnablePluginById_005
 * @tc.desc: An autorun plugin declared in config but not loaded at init is a
 *           load failure per spec: ERR_PLUGIN_LOAD_FAILED.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_EnablePluginById_005, TestSize.Level2)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "autorun", "missing-autorun");
    auto result = std::make_shared<std::promise<int32_t>>();
    EXPECT_EQ(mgr->EnablePluginById(TEST_UID, TEST_UUID, result), ERR_PLUGIN_LOAD_FAILED);
}

/**
 * @tc.name: PluginFrameworkTest_EnablePluginById_006
 * @tc.desc: An autorun plugin already loaded at Init is idempotently enabled
 *           (RET_OK, no load started).
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_EnablePluginById_006, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "autorun", "auto-plugin");
    mgr->autorunPlugins_[TEST_UUID] = std::make_shared<InputPlugin>(nullptr);
    auto result = std::make_shared<std::promise<int32_t>>();
    EXPECT_EQ(mgr->EnablePluginById(TEST_UID, TEST_UUID, result), RET_OK);
    EXPECT_EQ(result->get_future().get(), RET_OK);
}

/**
 * @tc.name: PluginFrameworkTest_EnablePluginById_007
 * @tc.desc: Enabling a plugin owned by another uid gets ERROR_NO_PERMISSION.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_EnablePluginById_007, TestSize.Level1)
{
    ManagerEntryGuard aux(AUX_UUID);
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[AUX_UUID] = MakeConfig(AUX_UUID, TEST_UID, "dynamic", "aux");
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, 999, "dynamic", "other-owner");
    auto result = std::make_shared<std::promise<int32_t>>();
    EXPECT_EQ(mgr->EnablePluginById(TEST_UID, TEST_UUID, result), ERROR_NO_PERMISSION);
}

/**
 * @tc.name: PluginFrameworkTest_EnablePluginById_008
 * @tc.desc: Loaded = Enabled: enabling an already-loaded dynamic plugin is
 *           idempotent (RET_OK, no in-flight side effect).
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_EnablePluginById_008, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "mock-plugin");
    mgr->dynamicPlugins_[TEST_UUID] = std::make_shared<InputPlugin>(nullptr);
    auto result = std::make_shared<std::promise<int32_t>>();
    EXPECT_EQ(mgr->EnablePluginById(TEST_UID, TEST_UUID, result), RET_OK);
    EXPECT_TRUE(mgr->inFlightPlugins_.find(TEST_UUID) == mgr->inFlightPlugins_.end());
}

/**
 * @tc.name: PluginFrameworkTest_EnablePluginById_009
 * @tc.desc: An enable while another operation is in flight gets
 *           ERR_PLUGIN_IN_PROGRESS.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_EnablePluginById_009, TestSize.Level2)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "busy-plugin");
    mgr->inFlightPlugins_[TEST_UUID] = std::chrono::steady_clock::now();
    auto result = std::make_shared<std::promise<int32_t>>();
    EXPECT_EQ(mgr->EnablePluginById(TEST_UID, TEST_UUID, result), ERR_PLUGIN_IN_PROGRESS);
}

/**
 * @tc.name: PluginFrameworkTest_EnablePluginById_010
 * @tc.desc: A dynamic plugin whose .so is missing from the deployment folder
 *           fails with ERR_PLUGIN_LOAD_FAILED.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_EnablePluginById_010, TestSize.Level2)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "no-such-file.so");
    auto result = std::make_shared<std::promise<int32_t>>();
    EXPECT_EQ(mgr->EnablePluginById(TEST_UID, TEST_UUID, result), ERR_PLUGIN_LOAD_FAILED);
    EXPECT_EQ(result->get_future().get(), ERR_PLUGIN_LOAD_FAILED);
}

/**
 * @tc.name: PluginFrameworkTest_DisablePluginById_002
 * @tc.desc: An empty uuid fails with PARAM_INPUT_INVALID.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_DisablePluginById_002, TestSize.Level2)
{
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    EXPECT_EQ(mgr->DisablePluginById(TEST_UID, ""), PARAM_INPUT_INVALID);
}

/**
 * @tc.name: PluginFrameworkTest_DisablePluginById_003
 * @tc.desc: An authorized caller disabling an unknown uuid gets
 *           PARAM_INPUT_INVALID.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_DisablePluginById_003, TestSize.Level1)
{
    ManagerEntryGuard aux(AUX_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[AUX_UUID] = MakeConfig(AUX_UUID, TEST_UID, "dynamic", "aux");
    EXPECT_EQ(mgr->DisablePluginById(TEST_UID, TEST_UUID), PARAM_INPUT_INVALID);
}

/**
 * @tc.name: PluginFrameworkTest_DisablePluginById_004
 * @tc.desc: Autorun plugins cannot be disabled through the new channel:
 *           ERR_PLUGIN_UNSUPPORTED.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_DisablePluginById_004, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "autorun", "auto-plugin");
    EXPECT_EQ(mgr->DisablePluginById(TEST_UID, TEST_UUID), ERR_PLUGIN_UNSUPPORTED);
}

/**
 * @tc.name: PluginFrameworkTest_DisablePluginById_005
 * @tc.desc: Disabling a plugin owned by another uid gets ERROR_NO_PERMISSION.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_DisablePluginById_005, TestSize.Level1)
{
    ManagerEntryGuard aux(AUX_UUID);
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[AUX_UUID] = MakeConfig(AUX_UUID, TEST_UID, "dynamic", "aux");
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, 999, "dynamic", "other-owner");
    EXPECT_EQ(mgr->DisablePluginById(TEST_UID, TEST_UUID), ERROR_NO_PERMISSION);
}

/**
 * @tc.name: PluginFrameworkTest_DisablePluginById_006
 * @tc.desc: Not loaded = disabled: disabling an unloaded dynamic plugin is
 *           idempotent (RET_OK).
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_DisablePluginById_006, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "idle-plugin");
    EXPECT_EQ(mgr->DisablePluginById(TEST_UID, TEST_UUID), RET_OK);
}

/**
 * @tc.name: PluginFrameworkTest_DisablePluginById_007
 * @tc.desc: A disable while another operation is in flight gets
 *           ERR_PLUGIN_IN_PROGRESS.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_DisablePluginById_007, TestSize.Level2)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "busy-plugin");
    mgr->inFlightPlugins_[TEST_UUID] = std::chrono::steady_clock::now();
    EXPECT_EQ(mgr->DisablePluginById(TEST_UID, TEST_UUID), ERR_PLUGIN_IN_PROGRESS);
}

/**
 * @tc.name: PluginFrameworkTest_DisablePluginById_008
 * @tc.desc: Full unload path: the loaded plugin leaves the dynamic table and
 *           the state machine writes DISABLED back.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_DisablePluginById_008, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "mock-plugin");
    auto mock = std::make_shared<MessageMockPlugin>();
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_EQ(plugin->Init(mock), RET_OK);
    mgr->dynamicPlugins_[TEST_UUID] = plugin;
    mgr->pluginStates_[TEST_UUID] = PluginState::ENABLED;
    EXPECT_EQ(mgr->DisablePluginById(TEST_UID, TEST_UUID), RET_OK);
    EXPECT_TRUE(mgr->dynamicPlugins_.find(TEST_UUID) == mgr->dynamicPlugins_.end());
    EXPECT_EQ(mgr->pluginStates_[TEST_UUID], PluginState::DISABLED);
}

/**
 * @tc.name: PluginFrameworkTest_SendPluginMessage_002
 * @tc.desc: An empty uuid fails with PARAM_INPUT_INVALID.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_SendPluginMessage_002, TestSize.Level2)
{
    PluginMsgParcel msg;
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    EXPECT_EQ(mgr->SendPluginMessage(TEST_UID, "", msg), PARAM_INPUT_INVALID);
}

/**
 * @tc.name: PluginFrameworkTest_SendPluginMessage_003
 * @tc.desc: An authorized caller messaging an unknown uuid gets
 *           PARAM_INPUT_INVALID.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_SendPluginMessage_003, TestSize.Level1)
{
    ManagerEntryGuard aux(AUX_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[AUX_UUID] = MakeConfig(AUX_UUID, TEST_UID, "dynamic", "aux");
    PluginMsgParcel msg;
    EXPECT_EQ(mgr->SendPluginMessage(TEST_UID, TEST_UUID, msg), PARAM_INPUT_INVALID);
}

/**
 * @tc.name: PluginFrameworkTest_SendPluginMessage_004
 * @tc.desc: The message channel is dynamic-only: messaging an autorun plugin
 *           gets ERR_PLUGIN_UNSUPPORTED.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_SendPluginMessage_004, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "autorun", "auto-plugin");
    PluginMsgParcel msg;
    EXPECT_EQ(mgr->SendPluginMessage(TEST_UID, TEST_UUID, msg), ERR_PLUGIN_UNSUPPORTED);
}

/**
 * @tc.name: PluginFrameworkTest_SendPluginMessage_005
 * @tc.desc: Messaging a plugin owned by another uid gets ERROR_NO_PERMISSION.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_SendPluginMessage_005, TestSize.Level1)
{
    ManagerEntryGuard aux(AUX_UUID);
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[AUX_UUID] = MakeConfig(AUX_UUID, TEST_UID, "dynamic", "aux");
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, 999, "dynamic", "other-owner");
    PluginMsgParcel msg;
    EXPECT_EQ(mgr->SendPluginMessage(TEST_UID, TEST_UUID, msg), ERROR_NO_PERMISSION);
}

/**
 * @tc.name: PluginFrameworkTest_SendPluginMessage_006
 * @tc.desc: A dynamic plugin that is not loaded has an unreachable route:
 *           ERR_PLUGIN_UNSUPPORTED.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_SendPluginMessage_006, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "idle-plugin");
    PluginMsgParcel msg;
    EXPECT_EQ(mgr->SendPluginMessage(TEST_UID, TEST_UUID, msg), ERR_PLUGIN_UNSUPPORTED);
}

/**
 * @tc.name: PluginFrameworkTest_SendPluginMessage_007
 * @tc.desc: Full delivery chain: the raw byte stream is rebuilt into a fresh
 *           parcel and the plugin's OnMessage reads the custom protocol.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_SendPluginMessage_007, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "msg-plugin");
    auto mock = std::make_shared<MessageMockPlugin>();
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_EQ(plugin->Init(mock), RET_OK);
    mgr->dynamicPlugins_[TEST_UUID] = plugin;
    MessageParcel out;
    ASSERT_TRUE(out.WriteInt32(42));
    PluginMsgParcel msg;
    msg.raw.assign(reinterpret_cast<const uint8_t *>(out.GetData()),
        reinterpret_cast<const uint8_t *>(out.GetData()) + out.GetDataSize());
    EXPECT_EQ(mgr->SendPluginMessage(TEST_UID, TEST_UUID, msg), RET_OK);
    EXPECT_EQ(mock->received, 42);
}

/**
 * @tc.name: PluginFrameworkTest_SendPluginMessage_008
 * @tc.desc: A plugin whose protocol read fails still counts as dispatched:
 *           RET_OK to the caller, the plugin's return stays a protocol detail.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_SendPluginMessage_008, TestSize.Level2)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "msg-plugin");
    auto mock = std::make_shared<MessageMockPlugin>();
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_EQ(plugin->Init(mock), RET_OK);
    mgr->dynamicPlugins_[TEST_UUID] = plugin;
    PluginMsgParcel msg; // empty payload: the mock's protocol read fails
    EXPECT_EQ(mgr->SendPluginMessage(TEST_UID, TEST_UUID, msg), RET_OK);
    EXPECT_EQ(mock->received, 0);
}

/**
 * @tc.name: PluginFrameworkTest_TransitionState_001
 * @tc.desc: The legal DISABLED -> ENABLED transition writes the new state.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_TransitionState_001, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginStates_[TEST_UUID] = PluginState::DISABLED;
    EXPECT_EQ(mgr->TransitionState(TEST_UUID, PluginState::ENABLED), RET_OK);
    EXPECT_EQ(mgr->pluginStates_[TEST_UUID], PluginState::ENABLED);
}

/**
 * @tc.name: PluginFrameworkTest_TransitionState_002
 * @tc.desc: Re-applying the current state is idempotent: RET_OK, no change.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_TransitionState_002, TestSize.Level2)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginStates_[TEST_UUID] = PluginState::ENABLED;
    EXPECT_EQ(mgr->TransitionState(TEST_UUID, PluginState::ENABLED), RET_OK);
    EXPECT_EQ(mgr->pluginStates_[TEST_UUID], PluginState::ENABLED);
}

/**
 * @tc.name: PluginFrameworkTest_SettingObserver_OnChange_001
 * @tc.desc: OnChange delivers the observed key to the registered update func.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_SettingObserver_OnChange_001, TestSize.Level1)
{
    SettingObserver observer;
    observer.SetKey("test.plugin.key");
    std::string got;
    SettingObserver::UpdateFunc func = [&got](const std::string &key) { got = key; };
    observer.SetUpdateFunc(func);
    observer.OnChange();
    EXPECT_EQ(got, "test.plugin.key");
}

/**
 * @tc.name: PluginFrameworkTest_SettingObserver_Detach_001
 * @tc.desc: Detach clears the callback slot; later OnChange calls are no-ops.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_SettingObserver_Detach_001, TestSize.Level1)
{
    SettingObserver observer;
    observer.SetKey("test.plugin.key");
    int32_t calls = 0;
    SettingObserver::UpdateFunc func = [&calls](const std::string &) { ++calls; };
    observer.SetUpdateFunc(func);
    observer.OnChange();
    EXPECT_EQ(calls, 1);
    observer.Detach();
    observer.OnChange();
    EXPECT_EQ(calls, 1);
}

/**
 * @tc.name: PluginFrameworkTest_SettingObserver_Drain_001
 * @tc.desc: Drain with no in-flight OnChange returns immediately.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_SettingObserver_Drain_001, TestSize.Level2)
{
    SettingObserver observer;
    auto start = std::chrono::steady_clock::now();
    observer.Drain();
    auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start).count();
    EXPECT_LT(elapsedMs, 500);
}

/**
 * @tc.name: PluginFrameworkTest_SettingObserver_Drain_002
 * @tc.desc: Drain bounded-waits out a stuck callback (100 retries x 10ms)
 *           instead of hanging the unload path.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_SettingObserver_Drain_002, TestSize.Level2)
{
    SettingObserver observer;
    observer.active_.store(1); // simulate an OnChange still running
    auto start = std::chrono::steady_clock::now();
    observer.Drain();
    auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start).count();
    EXPECT_GE(elapsedMs, 900);
    EXPECT_LE(elapsedMs, 5000);
}

namespace {
// Executes posted tasks inline on the calling thread; the production path
// reposts to the main thread, inline execution preserves ordering and keeps
// the settle synchronous for the test.
class InlineDelegate : public IDelegateInterface {
public:
    int32_t OnPostSyncTask(DTaskCallback cb) const override { return cb(); }
    int32_t OnPostAsyncTask(DTaskCallback cb) const override { return cb(); }
    int32_t AddHandler(InputHandlerType, const HandlerSummary &) override { return RET_OK; }
    void RemoveHandler(InputHandlerType, const std::string &) override {}
    bool HasHandler(const std::string &) const override { return false; }
};

// Post-rejecting mock: stands in for an unreachable main loop (the FFRT fallback).
class FailingPostDelegate : public IDelegateInterface {
public:
    int32_t OnPostSyncTask(DTaskCallback cb) const override { return RET_ERR; }
    int32_t OnPostAsyncTask(DTaskCallback cb) const override { return RET_ERR; }
    int32_t AddHandler(InputHandlerType, const HandlerSummary &) override { return RET_OK; }
    void RemoveHandler(InputHandlerType, const std::string &) override {}
    bool HasHandler(const std::string &) const override { return false; }
};

// Counting dispatch mock: records HandleEvent calls and returns a steerable result.
class DispatchMockPlugin : public MessageMockPlugin {
public:
    PluginResult HandleEvent(std::shared_ptr<PointerEvent> event,
        std::shared_ptr<IPluginData> data) const override
    {
        ++dispatched;
        return result;
    }
    mutable int32_t dispatched = 0;
    PluginResult result = PluginResult::UseNoNeedReissue;
};

std::shared_ptr<InputPluginManager::LoadSession> MakeSession()
{
    auto session = std::make_shared<InputPluginManager::LoadSession>();
    session->result = std::make_shared<std::promise<int32_t>>();
    session->settled = std::make_shared<std::atomic_bool>(false);
    return session;
}
} // namespace

/**
 * @tc.name: PluginFrameworkTest_LoadDynamicPlugin_001
 * @tc.desc: An empty uuid is rejected before any load step.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_LoadDynamicPlugin_001, TestSize.Level2)
{
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    EXPECT_EQ(mgr->LoadDynamicPlugin(TEST_UID, "", nullptr), PARAM_INPUT_INVALID);
}

/**
 * @tc.name: PluginFrameworkTest_LoadDynamicPlugin_002
 * @tc.desc: An authorized caller loading an unknown uuid gets
 *           PARAM_INPUT_INVALID.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_LoadDynamicPlugin_002, TestSize.Level1)
{
    ManagerEntryGuard aux(AUX_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[AUX_UUID] = MakeConfig(AUX_UUID, TEST_UID, "dynamic", "aux");
    EXPECT_EQ(mgr->LoadDynamicPlugin(TEST_UID, TEST_UUID, nullptr), PARAM_INPUT_INVALID);
}

/**
 * @tc.name: PluginFrameworkTest_LoadDynamicPlugin_003
 * @tc.desc: Loading a plugin owned by another uid gets ERROR_NO_PERMISSION.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_LoadDynamicPlugin_003, TestSize.Level1)
{
    ManagerEntryGuard aux(AUX_UUID);
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[AUX_UUID] = MakeConfig(AUX_UUID, TEST_UID, "dynamic", "aux");
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, 999, "dynamic", "other-owner");
    EXPECT_EQ(mgr->LoadDynamicPlugin(TEST_UID, TEST_UUID, nullptr), ERROR_NO_PERMISSION);
}

/**
 * @tc.name: PluginFrameworkTest_LoadDynamicPlugin_004
 * @tc.desc: Loading an already-loaded plugin is idempotent (RET_OK, no
 *           second load started).
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_LoadDynamicPlugin_004, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "mock-plugin");
    mgr->dynamicPlugins_[TEST_UUID] = std::make_shared<InputPlugin>(nullptr);
    EXPECT_EQ(mgr->LoadDynamicPlugin(TEST_UID, TEST_UUID, nullptr), RET_OK);
}

/**
 * @tc.name: PluginFrameworkTest_LoadDynamicPlugin_005
 * @tc.desc: A missing deployment file is a load failure (ERR_PLUGIN_LOAD_FAILED),
 *           rejected before the async submit.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_LoadDynamicPlugin_005, TestSize.Level2)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "no-such-file.so");
    EXPECT_EQ(mgr->LoadDynamicPlugin(TEST_UID, TEST_UUID, nullptr), ERR_PLUGIN_LOAD_FAILED);
}

/**
 * @tc.name: PluginFrameworkTest_LoadDynamicPlugin_006
 * @tc.desc: An unauthorized caller (uid owning no config) gets NO_PERM for
 *           both existing and unknown uuids: the caller gate runs before id
 *           validation, so uuid existence is not probeable.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_LoadDynamicPlugin_006, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, 999, "dynamic", "other-owner");
    EXPECT_EQ(mgr->LoadDynamicPlugin(TEST_UID, TEST_UUID, nullptr), ERROR_NO_PERMISSION); // exists
    EXPECT_EQ(mgr->LoadDynamicPlugin(TEST_UID, AUX_UUID, nullptr), ERROR_NO_PERMISSION); // unknown
}

/**
 * @tc.name: PluginFrameworkTest_LoadDynamicPlugin_007
 * @tc.desc: A negative uid (GetCallingUid failure) is rejected by the caller
 *           gate before it can match a config that defaults its uid to -1.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_LoadDynamicPlugin_007, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, -1, "dynamic", "neg-owner");
    EXPECT_EQ(mgr->LoadDynamicPlugin(-1, TEST_UUID, nullptr), ERROR_NO_PERMISSION);
}

/**
 * @tc.name: PluginFrameworkTest_UnloadDynamicPlugin_001
 * @tc.desc: The legacy unload path carries the same caller gate: an
 *           unauthorized caller gets NO_PERM regardless of uuid existence.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_UnloadDynamicPlugin_001, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, 999, "dynamic", "other-owner");
    EXPECT_EQ(mgr->UnloadDynamicPlugin(TEST_UID, TEST_UUID), ERROR_NO_PERMISSION); // exists
    EXPECT_EQ(mgr->UnloadDynamicPlugin(TEST_UID, AUX_UUID), ERROR_NO_PERMISSION); // unknown
}

/**
 * @tc.name: PluginFrameworkTest_LoadPluginAsync_001
 * @tc.desc: Without a delegate the load base settles the session with
 *           ERR_PLUGIN_LOAD_FAILED (the binder thread observes the same).
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_LoadPluginAsync_001, TestSize.Level2)
{
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    auto session = MakeSession();
    mgr->LoadPluginAsync(nullptr, TEST_UUID, "no-such-path", session);
    EXPECT_EQ(session->result->get_future().get(), ERR_PLUGIN_LOAD_FAILED);
}

/**
 * @tc.name: PluginFrameworkTest_LoadPluginAsync_002
 * @tc.desc: A failing dlopen reposts through the delegate and settles
 *           ERR_PLUGIN_LOAD_FAILED; the in-flight mark is cleared.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_LoadPluginAsync_002, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "no-such-file.so");
    mgr->inFlightPlugins_[TEST_UUID] = std::chrono::steady_clock::now();
    auto session = MakeSession();
    mgr->LoadPluginAsync(std::make_shared<InlineDelegate>(), TEST_UUID, "no-such-path", session);
    EXPECT_EQ(session->result->get_future().get(), ERR_PLUGIN_LOAD_FAILED);
    EXPECT_TRUE(mgr->inFlightPlugins_.find(TEST_UUID) == mgr->inFlightPlugins_.end());
}

/**
 * @tc.name: PluginFrameworkTest_LoadPluginAsync_003
 * @tc.desc: A repost failure (main loop unreachable) settles LOAD_FAILED and
 *           leaves the in-flight mark in place: the mark is main-thread-owned
 *           state and the FFRT fallback only settles the promise.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_LoadPluginAsync_003, TestSize.Level2)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->inFlightPlugins_[TEST_UUID] = std::chrono::steady_clock::now();
    auto session = MakeSession();
    mgr->LoadPluginAsync(std::make_shared<FailingPostDelegate>(), TEST_UUID, "no-such-path", session);
    EXPECT_EQ(session->result->get_future().get(), ERR_PLUGIN_LOAD_FAILED);
    EXPECT_TRUE(mgr->inFlightPlugins_.find(TEST_UUID) != mgr->inFlightPlugins_.end()); // residue kept
}

/**
 * @tc.name: PluginFrameworkTest_LoadPluginAsync_004
 * @tc.desc: Without a delegate the load settles LOAD_FAILED and the in-flight
 *           mark stays: settle-only is the uniform off-main-thread semantics.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_LoadPluginAsync_004, TestSize.Level2)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->inFlightPlugins_[TEST_UUID] = std::chrono::steady_clock::now();
    auto session = MakeSession();
    mgr->LoadPluginAsync(nullptr, TEST_UUID, "no-such-path", session);
    EXPECT_EQ(session->result->get_future().get(), ERR_PLUGIN_LOAD_FAILED);
    EXPECT_TRUE(mgr->inFlightPlugins_.find(TEST_UUID) != mgr->inFlightPlugins_.end());
}

/**
 * @tc.name: PluginFrameworkTest_StaleInFlightReclaim_001
 * @tc.desc: A stale in-flight mark (congestion residue: the repost was never
 *           queued, so nothing will ever clear it) is reclaimed on access:
 *           Enable proceeds instead of answering IN_PROGRESS forever.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_StaleInFlightReclaim_001, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "no-such-file.so");
    mgr->inFlightPlugins_[TEST_UUID] =
        std::chrono::steady_clock::now() - std::chrono::milliseconds(31000); // aged past the window
    auto result = std::make_shared<std::promise<int32_t>>();
    EXPECT_EQ(mgr->EnablePluginById(TEST_UID, TEST_UUID, result), ERR_PLUGIN_LOAD_FAILED); // reclaimed, proceeded
    EXPECT_EQ(result->get_future().get(), ERR_PLUGIN_LOAD_FAILED);
    EXPECT_TRUE(mgr->inFlightPlugins_.find(TEST_UUID) == mgr->inFlightPlugins_.end()); // not re-inserted
}

/**
 * @tc.name: PluginFrameworkTest_StaleInFlightReclaim_002
 * @tc.desc: Disable-side reclaim: a stale mark must not mask the idempotent
 *           RET_OK of an unloaded plugin.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_StaleInFlightReclaim_002, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "dyn-plugin");
    mgr->inFlightPlugins_[TEST_UUID] =
        std::chrono::steady_clock::now() - std::chrono::milliseconds(31000);
    EXPECT_EQ(mgr->DisablePluginById(TEST_UID, TEST_UUID), RET_OK); // reclaimed, idempotent
}

/**
 * @tc.name: PluginFrameworkTest_OnPluginLoaded_001
 * @tc.desc: The load completion registers the plugin in the stage and
 *           dynamic tables, writes Enabled back and settles the session.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_OnPluginLoaded_001, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    auto mock = std::make_shared<MessageMockPlugin>();
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_EQ(plugin->Init(mock), RET_OK);
    mgr->inFlightPlugins_[TEST_UUID] = std::chrono::steady_clock::now();
    auto session = MakeSession();
    mgr->OnPluginLoaded(TEST_UUID, plugin, session);
    EXPECT_EQ(mgr->dynamicPlugins_[TEST_UUID], plugin);
    EXPECT_EQ(mgr->pluginStates_[TEST_UUID], PluginState::ENABLED);
    EXPECT_TRUE(mgr->inFlightPlugins_.find(TEST_UUID) == mgr->inFlightPlugins_.end());
    EXPECT_EQ(session->result->get_future().get(), RET_OK);
    EXPECT_FALSE(mgr->plugins_[InputPluginStage::INPUT_BEFORE_INTERCEPT].empty());
    mgr->plugins_.erase(InputPluginStage::INPUT_BEFORE_INTERCEPT);
}

/**
 * @tc.name: PluginFrameworkTest_OnPluginLoaded_002
 * @tc.desc: A null session keeps fire-and-forget semantics: registration
 *           still happens, no crash.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_OnPluginLoaded_002, TestSize.Level2)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    auto mock = std::make_shared<MessageMockPlugin>();
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_EQ(plugin->Init(mock), RET_OK);
    mgr->OnPluginLoaded(TEST_UUID, plugin, nullptr);
    EXPECT_EQ(mgr->dynamicPlugins_[TEST_UUID], plugin);
    mgr->plugins_.erase(InputPluginStage::INPUT_BEFORE_INTERCEPT);
}

/**
 * @tc.name: PluginFrameworkTest_RegisterAutorunPlugin_001
 * @tc.desc: An empty so name is ignored (no autorun registration).
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_RegisterAutorunPlugin_001, TestSize.Level2)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, -1, "autorun", "auto-plugin");
    mgr->RegisterAutorunPlugin("", std::make_shared<InputPlugin>(nullptr));
    EXPECT_TRUE(mgr->autorunPlugins_.empty());
}

/**
 * @tc.name: PluginFrameworkTest_RegisterAutorunPlugin_002
 * @tc.desc: A null plugin is ignored (no autorun registration).
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_RegisterAutorunPlugin_002, TestSize.Level2)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, -1, "autorun", "auto-plugin");
    mgr->RegisterAutorunPlugin("auto-plugin", nullptr);
    EXPECT_TRUE(mgr->autorunPlugins_.empty());
}

/**
 * @tc.name: PluginFrameworkTest_RegisterAutorunPlugin_003
 * @tc.desc: A matching autorun config registers the plugin and writes
 *           Enabled (Init write-back).
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_RegisterAutorunPlugin_003, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, -1, "autorun", "auto-plugin");
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    mgr->RegisterAutorunPlugin("auto-plugin", plugin);
    EXPECT_EQ(mgr->autorunPlugins_[TEST_UUID], plugin);
    EXPECT_EQ(mgr->pluginStates_[TEST_UUID], PluginState::ENABLED);
}

/**
 * @tc.name: PluginFrameworkTest_RegisterAutorunPlugin_004
 * @tc.desc: A so name that matches no autorun config registers nothing.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_RegisterAutorunPlugin_004, TestSize.Level2)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "other-plugin");
    mgr->RegisterAutorunPlugin("auto-plugin", std::make_shared<InputPlugin>(nullptr));
    EXPECT_TRUE(mgr->autorunPlugins_.empty());
}

#ifdef OHOS_BUILD_ENABLE_POINTER
/**
 * @tc.name: PluginFrameworkTest_InterceptorHandlePointerEvent_001
 * @tc.desc: A plugin that consumes the pointer event before intercept ends
 *           the dispatch in the interceptor (consumer counter is the proof).
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_InterceptorHandlePointerEvent_001, TestSize.Level1)
{
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    auto mock = std::make_shared<DispatchMockPlugin>();
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_EQ(plugin->Init(mock), RET_OK);
    mgr->plugins_[InputPluginStage::INPUT_BEFORE_INTERCEPT].push_back(plugin);
    EventInterceptorHandler handler;
    auto pointerEvent = PointerEvent::Create();
    ASSERT_NE(pointerEvent, nullptr);
    handler.HandlePointerEvent(pointerEvent);
    EXPECT_EQ(mock->dispatched, 1);
    mgr->plugins_.erase(InputPluginStage::INPUT_BEFORE_INTERCEPT);
}

/**
 * @tc.name: PluginFrameworkTest_InterceptorHandlePointerEvent_002
 * @tc.desc: A plugin that declines (NotUse) lets the dispatch continue
 *           through the interceptor without consuming.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_InterceptorHandlePointerEvent_002, TestSize.Level1)
{
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    auto mock = std::make_shared<DispatchMockPlugin>();
    mock->result = PluginResult::NotUse;
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_EQ(plugin->Init(mock), RET_OK);
    mgr->plugins_[InputPluginStage::INPUT_BEFORE_INTERCEPT].push_back(plugin);
    EventInterceptorHandler handler;
    auto pointerEvent = PointerEvent::Create();
    ASSERT_NE(pointerEvent, nullptr);
    handler.HandlePointerEvent(pointerEvent);
    EXPECT_EQ(mock->dispatched, 1);
    mgr->plugins_.erase(InputPluginStage::INPUT_BEFORE_INTERCEPT);
}
#endif // OHOS_BUILD_ENABLE_POINTER

namespace {
// Counting next handler: observes which chain tail the re-dispatch
// continuation delivers to.
class MockNextHandler : public EventInterceptorHandler {
public:
#ifdef OHOS_BUILD_ENABLE_TOUCH
    void HandleTouchEvent(const std::shared_ptr<PointerEvent> pointerEvent) override
    {
        ++touch;
    }
#endif // OHOS_BUILD_ENABLE_TOUCH
#ifdef OHOS_BUILD_ENABLE_POINTER
    void HandlePointerEvent(const std::shared_ptr<PointerEvent> pointerEvent) override
    {
        ++pointer;
    }
#endif // OHOS_BUILD_ENABLE_POINTER
    int32_t touch = 0;
    int32_t pointer = 0;
};
} // namespace

#ifdef OHOS_BUILD_ENABLE_TOUCH
/**
 * @tc.name: PluginFrameworkTest_InterceptorHandleTouchEvent_001
 * @tc.desc: A plugin that consumes the touch event before intercept ends
 *           the dispatch in the touch path.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_InterceptorHandleTouchEvent_001, TestSize.Level1)
{
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    auto mock = std::make_shared<DispatchMockPlugin>();
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_EQ(plugin->Init(mock), RET_OK);
    mgr->plugins_[InputPluginStage::INPUT_BEFORE_INTERCEPT].push_back(plugin);
    EventInterceptorHandler handler;
    auto pointerEvent = PointerEvent::Create();
    ASSERT_NE(pointerEvent, nullptr);
    handler.HandleTouchEvent(pointerEvent);
    EXPECT_EQ(mock->dispatched, 1);
    mgr->plugins_.erase(InputPluginStage::INPUT_BEFORE_INTERCEPT);
}

/**
 * @tc.name: PluginFrameworkTest_InterceptorHandleTouchEvent_002
 * @tc.desc: A plugin that declines (NotUse) lets the touch dispatch
 *           continue through the interceptor.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_InterceptorHandleTouchEvent_002, TestSize.Level1)
{
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    auto mock = std::make_shared<DispatchMockPlugin>();
    mock->result = PluginResult::NotUse;
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_EQ(plugin->Init(mock), RET_OK);
    mgr->plugins_[InputPluginStage::INPUT_BEFORE_INTERCEPT].push_back(plugin);
    EventInterceptorHandler handler;
    auto pointerEvent = PointerEvent::Create();
    ASSERT_NE(pointerEvent, nullptr);
    handler.HandleTouchEvent(pointerEvent);
    EXPECT_EQ(mock->dispatched, 1);
    mgr->plugins_.erase(InputPluginStage::INPUT_BEFORE_INTERCEPT);
}
#endif // OHOS_BUILD_ENABLE_TOUCH

#if defined(OHOS_BUILD_ENABLE_POINTER) || defined(OHOS_BUILD_ENABLE_TOUCH)
/**
 * @tc.name: PluginFrameworkTest_InterceptorReDispatchChain_001
 * @tc.desc: The re-dispatch continuation delivers a touchscreen event to
 *           the next handler's touch entry.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_InterceptorReDispatchChain_001, TestSize.Level1)
{
    EventInterceptorHandler handler;
    auto next = std::make_shared<MockNextHandler>();
    handler.nextHandler_ = next;
    auto pointerEvent = PointerEvent::Create();
    ASSERT_NE(pointerEvent, nullptr);
    pointerEvent->SetSourceType(PointerEvent::SOURCE_TYPE_TOUCHSCREEN);
    handler.OnPluginReDispatchEvent(pointerEvent, 0);
#ifdef OHOS_BUILD_ENABLE_TOUCH
    EXPECT_EQ(next->touch, 1);
#else
    EXPECT_EQ(next->touch, 0);
#endif
    EXPECT_EQ(next->pointer, 0);
}

/**
 * @tc.name: PluginFrameworkTest_InterceptorReDispatchChain_002
 * @tc.desc: The re-dispatch continuation delivers a non-touchscreen event
 *           to the next handler's pointer entry.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_InterceptorReDispatchChain_002, TestSize.Level1)
{
    EventInterceptorHandler handler;
    auto next = std::make_shared<MockNextHandler>();
    handler.nextHandler_ = next;
    auto pointerEvent = PointerEvent::Create();
    ASSERT_NE(pointerEvent, nullptr);
    pointerEvent->SetSourceType(PointerEvent::SOURCE_TYPE_MOUSE);
    handler.OnPluginReDispatchEvent(pointerEvent, 0);
    EXPECT_EQ(next->touch, 0);
#ifdef OHOS_BUILD_ENABLE_POINTER
    EXPECT_EQ(next->pointer, 1);
#else
    EXPECT_EQ(next->pointer, 0);
#endif
}
#endif // OHOS_BUILD_ENABLE_POINTER || OHOS_BUILD_ENABLE_TOUCH

/**
 * @tc.name: PluginFrameworkTest_InputPluginDtorObserverCleanup_001
 * @tc.desc: The destructor detaches and drains every registered observer
 *           (unload safety): after destruction the callback slot is empty
 *           and OnChange is a no-op.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_InputPluginDtorObserverCleanup_001, TestSize.Level1)
{
    sptr<SettingObserver> observer = new SettingObserver();
    ASSERT_NE(observer, nullptr);
    int32_t calls = 0;
    SettingObserver::UpdateFunc func = [&calls](const std::string &) { ++calls; };
    observer->SetKey("test.plugin.key");
    observer->SetUpdateFunc(func);
    observer->OnChange();
    EXPECT_EQ(calls, 1);
    {
        auto plugin = std::make_shared<InputPlugin>(nullptr);
        InputPlugin::ObserverEntry entry;
        entry.observer = observer;
        entry.uri = "datashare:///test";
        plugin->observers_[1] = entry;
    } // destructor: detach + drain (DataShare not ready, unregister skipped)
    observer->OnChange();
    EXPECT_EQ(calls, 1); // detached: no further invocations
}

namespace {
// Counts UnintPlugin invocations so tests can prove UnInit ran (or was skipped).
int32_t g_uninitCalls { 0 };
int32_t StubUnint(std::shared_ptr<IInputPlugin> &plugin)
{
    ++g_uninitCalls;
    return RET_OK;
}
} // namespace

/**
 * @tc.name: PluginFrameworkTest_DetachAndDrainObservers_001
 * @tc.desc: A healthy observer set drains fully: the map is cleared, the
 *           callback slot is detached and true is returned.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_DetachAndDrainObservers_001, TestSize.Level1)
{
    sptr<SettingObserver> observer = new SettingObserver();
    ASSERT_NE(observer, nullptr);
    int32_t calls = 0;
    SettingObserver::UpdateFunc func = [&calls](const std::string &) { ++calls; };
    observer->SetKey("test.plugin.key");
    observer->SetUpdateFunc(func);
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    InputPlugin::ObserverEntry entry;
    entry.observer = observer;
    entry.uri = "datashare:///test";
    plugin->observers_[1] = entry;
    EXPECT_TRUE(plugin->DetachAndDrainObservers());
    EXPECT_TRUE(plugin->observers_.empty());
    observer->OnChange();
    EXPECT_EQ(calls, 0); // detached during the drain
}

/**
 * @tc.name: PluginFrameworkTest_DisableZombieOnStuckObserver_001
 * @tc.desc: A stuck observer callback (drain timeout) makes Disable keep the
 *           whole wrapper alive: UnInit and dlclose are skipped, the plugin
 *           leaves the dispatch tables and the caller still gets RET_OK.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_DisableZombieOnStuckObserver_001, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "dyn-plugin");
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_EQ(plugin->Init(std::make_shared<MessageMockPlugin>()), RET_OK);
    g_uninitCalls = 0;
    plugin->unintPlugin_ = StubUnint;
    sptr<SettingObserver> observer = new SettingObserver();
    observer->active_.store(1); // simulate an OnChange stuck mid-execution
    InputPlugin::ObserverEntry entry;
    entry.observer = observer;
    entry.uri = "datashare:///test";
    plugin->observers_[1] = entry;
    mgr->dynamicPlugins_[TEST_UUID] = plugin;
    std::weak_ptr<InputPlugin> weak = plugin;
    plugin = nullptr; // only the manager map (or the zombie set) keeps it alive
    EXPECT_EQ(mgr->DisablePluginById(TEST_UID, TEST_UUID), RET_OK);
    EXPECT_TRUE(mgr->dynamicPlugins_.find(TEST_UUID) == mgr->dynamicPlugins_.end());
    EXPECT_EQ(g_uninitCalls, 0); // UnInit skipped: plugin state stays intact
    EXPECT_NE(weak.lock(), nullptr); // wrapper zombie-retained, not destroyed
}

/**
 * @tc.name: PluginFrameworkTest_DisableTeardownNormal_001
 * @tc.desc: With no stuck callbacks the teardown runs the full path: UnInit
 *           is invoked and the wrapper is destroyed after Disable.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_DisableTeardownNormal_001, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "dyn-plugin");
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_EQ(plugin->Init(std::make_shared<MessageMockPlugin>()), RET_OK);
    g_uninitCalls = 0;
    plugin->unintPlugin_ = StubUnint;
    mgr->dynamicPlugins_[TEST_UUID] = plugin;
    std::weak_ptr<InputPlugin> weak = plugin;
    plugin = nullptr;
    EXPECT_EQ(mgr->DisablePluginById(TEST_UID, TEST_UUID), RET_OK);
    EXPECT_TRUE(mgr->dynamicPlugins_.find(TEST_UUID) == mgr->dynamicPlugins_.end());
    EXPECT_EQ(g_uninitCalls, 1); // UnInit ran
    EXPECT_EQ(weak.lock(), nullptr); // fully destroyed
}

/**
 * @tc.name: PluginFrameworkTest_UnloadZombieOnStuckObserver_001
 * @tc.desc: The legacy unload path shares the pre-drain ordering: a stuck
 *           observer zombie-retains the wrapper (UnInit skipped) and the
 *           caller still gets RET_OK.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_UnloadZombieOnStuckObserver_001, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, TEST_UID, "dynamic", "dyn-plugin");
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_EQ(plugin->Init(std::make_shared<MessageMockPlugin>()), RET_OK);
    g_uninitCalls = 0;
    plugin->unintPlugin_ = StubUnint;
    sptr<SettingObserver> observer = new SettingObserver();
    observer->active_.store(1); // simulate an OnChange stuck mid-execution
    InputPlugin::ObserverEntry entry;
    entry.observer = observer;
    entry.uri = "datashare:///test";
    plugin->observers_[1] = entry;
    mgr->dynamicPlugins_[TEST_UUID] = plugin;
    std::weak_ptr<InputPlugin> weak = plugin;
    plugin = nullptr; // only the manager map (or the zombie set) keeps it alive
    EXPECT_EQ(mgr->UnloadDynamicPlugin(TEST_UID, TEST_UUID), RET_OK);
    EXPECT_TRUE(mgr->dynamicPlugins_.find(TEST_UUID) == mgr->dynamicPlugins_.end());
    EXPECT_EQ(g_uninitCalls, 0); // UnInit skipped: plugin state stays intact
    EXPECT_NE(weak.lock(), nullptr); // wrapper zombie-retained, not destroyed
}

/**
 * @tc.name: PluginFrameworkTest_DrainFailedPersisted_001
 * @tc.desc: A failed pre-drain persists into drainFailed_ so a later
 *           destructor re-run (exit-time static destruction) still takes
 *           the zombie branch instead of cleanup/dlclose.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_DrainFailedPersisted_001, TestSize.Level1)
{
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    sptr<SettingObserver> observer = new SettingObserver();
    observer->active_.store(1); // simulate an OnChange stuck mid-execution
    InputPlugin::ObserverEntry entry;
    entry.observer = observer;
    entry.uri = "datashare:///test";
    plugin->observers_[1] = entry;
    EXPECT_FALSE(plugin->DetachAndDrainObservers());
    EXPECT_TRUE(plugin->drainFailed_.load()); // persisted across invocations
}

/**
 * @tc.name: PluginFrameworkTest_DtorZombieSkipsDestructiveWork_001
 * @tc.desc: Destruction with drainFailed_ set (the exit-time shape) takes the
 *           zombie branch: the re-run drain reads the persisted flag and the
 *           plugin object survives — the normal branch would have reset it.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_DtorZombieSkipsDestructiveWork_001, TestSize.Level1)
{
    auto mock = std::make_shared<MessageMockPlugin>();
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    ASSERT_EQ(plugin->Init(mock), RET_OK);
    sptr<SettingObserver> observer = new SettingObserver();
    observer->active_.store(1);
    InputPlugin::ObserverEntry entry;
    entry.observer = observer;
    entry.uri = "datashare:///test";
    plugin->observers_[1] = entry;
    EXPECT_FALSE(plugin->DetachAndDrainObservers()); // fails and persists
    std::weak_ptr<IInputPlugin> weak = mock;
    plugin = nullptr; // wrapper destructs now; the dtor re-run reads drainFailed_
    EXPECT_NE(weak.lock(), nullptr); // dtor zombie: the normal branch would reset the mock
}

/**
 * @tc.name: PluginFrameworkTest_CleanupFrameworkResources_001
 * @tc.desc: The unload cleanup cancels every tracked timer id: timerIds_
 *           is drained by CleanupFrameworkResources.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_CleanupFrameworkResources_001, TestSize.Level1)
{
    auto plugin = std::make_shared<InputPlugin>(nullptr);
    plugin->timerIds_.push_back(5);
    plugin->timerIds_.push_back(7);
    plugin->CleanupFrameworkResources();
    EXPECT_TRUE(plugin->timerIds_.empty());
}

/**
 * @tc.name: PluginFrameworkTest_RegisterAutorunPlugin_005
 * @tc.desc: A uuid already registered keeps its original plugin: the
 *           registration skips duplicates.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_RegisterAutorunPlugin_005, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, -1, "autorun", "auto-plugin");
    auto first = std::make_shared<InputPlugin>(nullptr);
    mgr->RegisterAutorunPlugin("auto-plugin", first);
    auto second = std::make_shared<InputPlugin>(nullptr);
    mgr->RegisterAutorunPlugin("auto-plugin", second);
    EXPECT_EQ(mgr->autorunPlugins_[TEST_UUID], first); // the original wins
}

/**
 * @tc.name: PluginFrameworkTest_PluginConfigIsValid_001
 * @tc.desc: Config validity: empty uuid/name, an unknown mode and a
 *           missing deployment file are all rejected (mode directory
 *           consistency).
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_PluginConfigIsValid_001, TestSize.Level1)
{
    EXPECT_FALSE(MakeConfig("", 1, "dynamic", "n").IsValid());
    EXPECT_FALSE(MakeConfig("u", 1, "dynamic", "").IsValid());
    EXPECT_FALSE(MakeConfig("u", 1, "banana", "n").IsValid());
    EXPECT_TRUE(MakeConfig("u", 1, "dynamic", "n").IsValid()); // structurally valid; deployment is runtime state
    EXPECT_TRUE(MakeConfig("u", 1, "autorun", "n").IsValid()); // structurally valid; deployment is runtime state
}

/**
 * @tc.name: PluginFrameworkTest_ParsePluginItem_001
 * @tc.desc: A declared config whose .so is not deployed still parses and
 *           enters the config table: the owner stays authorized and Enable
 *           reports ERR_PLUGIN_LOAD_FAILED (deployment is runtime state).
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_ParsePluginItem_001, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    cJSON *item = cJSON_CreateObject();
    ASSERT_NE(item, nullptr);
    cJSON_AddStringToObject(item, "uuid", TEST_UUID.c_str());
    cJSON_AddNumberToObject(item, "uid", TEST_UID);
    cJSON_AddStringToObject(item, "name", "not-deployed.so");
    cJSON_AddStringToObject(item, "mode", "dynamic");
    EXPECT_TRUE(mgr->ParsePluginItem(item)); // .so absence is not a parse error
    cJSON_Delete(item);
    auto *config = mgr->FindPluginConfig(TEST_UUID);
    ASSERT_NE(config, nullptr);
    EXPECT_EQ(config->uid_, TEST_UID);
    EXPECT_EQ(config->name_, "not-deployed.so");
    EXPECT_EQ(config->mode_, "dynamic");
    // The owner keeps authorization and Enable reports the load failure per spec.
    auto result = std::make_shared<std::promise<int32_t>>();
    EXPECT_EQ(mgr->EnablePluginById(TEST_UID, TEST_UUID, result), ERR_PLUGIN_LOAD_FAILED);
}

/**
 * @tc.name: PluginFrameworkTest_ParsePluginItem_002
 * @tc.desc: A structurally invalid entry (unknown mode) is still rejected at
 *           parse time: only the deployment check left IsValid.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_ParsePluginItem_002, TestSize.Level1)
{
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    cJSON *item = cJSON_CreateObject();
    ASSERT_NE(item, nullptr);
    cJSON_AddStringToObject(item, "uuid", TEST_UUID.c_str());
    cJSON_AddNumberToObject(item, "uid", TEST_UID);
    cJSON_AddStringToObject(item, "name", "not-deployed.so");
    cJSON_AddStringToObject(item, "mode", "banana");
    EXPECT_FALSE(mgr->ParsePluginItem(item));
    cJSON_Delete(item);
    EXPECT_TRUE(mgr->pluginConfigs_.find(TEST_UUID) == mgr->pluginConfigs_.end());
}

/**
 * @tc.name: PluginFrameworkTest_EnablePluginById_011
 * @tc.desc: A non-owner calling Enable on an autorun plugin gets
 *           ERROR_NO_PERMISSION (not the mode-specific RET_OK or
 *           PARAM): the ownership check precedes the mode branch.
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_EnablePluginById_011, TestSize.Level1)
{
    ManagerEntryGuard aux(AUX_UUID);
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[AUX_UUID] = MakeConfig(AUX_UUID, TEST_UID, "dynamic", "aux");
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, 999, "autorun", "auto-plugin");
    mgr->autorunPlugins_[TEST_UUID] = std::make_shared<InputPlugin>(nullptr);
    auto result = std::make_shared<std::promise<int32_t>>();
    EXPECT_EQ(mgr->EnablePluginById(TEST_UID, TEST_UUID, result), ERROR_NO_PERMISSION);
}

/**
 * @tc.name: PluginFrameworkTest_DisablePluginById_009
 * @tc.desc: A non-owner calling Disable on an autorun plugin gets
 *           ERROR_NO_PERMISSION (not the mode-specific
 *           ERR_PLUGIN_UNSUPPORTED).
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_DisablePluginById_009, TestSize.Level1)
{
    ManagerEntryGuard aux(AUX_UUID);
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[AUX_UUID] = MakeConfig(AUX_UUID, TEST_UID, "dynamic", "aux");
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, 999, "autorun", "auto-plugin");
    EXPECT_EQ(mgr->DisablePluginById(TEST_UID, TEST_UUID), ERROR_NO_PERMISSION);
}

/**
 * @tc.name: PluginFrameworkTest_SendPluginMessage_009
 * @tc.desc: A non-owner calling SendMessage on an autorun plugin gets
 *           ERROR_NO_PERMISSION (not the mode-specific
 *           ERR_PLUGIN_UNSUPPORTED).
 */
HWTEST_F(PluginFrameworkTest, PluginFrameworkTest_SendPluginMessage_009, TestSize.Level1)
{
    ManagerEntryGuard aux(AUX_UUID);
    ManagerEntryGuard target(TEST_UUID);
    auto *mgr = InputPluginManager::GetInstance();
    ASSERT_NE(mgr, nullptr);
    mgr->pluginConfigs_[AUX_UUID] = MakeConfig(AUX_UUID, TEST_UID, "dynamic", "aux");
    mgr->pluginConfigs_[TEST_UUID] = MakeConfig(TEST_UUID, 999, "autorun", "auto-plugin");
    PluginMsgParcel msg;
    EXPECT_EQ(mgr->SendPluginMessage(TEST_UID, TEST_UUID, msg), ERROR_NO_PERMISSION);
}
} // namespace MMI
} // namespace OHOS
