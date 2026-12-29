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

#include "plugin_lifecycle.h"
#include "plugin_stage.h"

namespace OHOS {
namespace MMI {
namespace {
using namespace testing;
using namespace testing::ext;
} // namespace

class PluginInterfaceTest : public testing::Test {
public:
    static void SetUpTestCase(void) {}
    static void TearDownTestCase(void) {}
};

/**
 * @tc.name: PluginInterfaceTest_EnablePolicyEnum_001
 * @tc.desc: EnablePolicy enum values are distinct and correct
 * @tc.type: FUNC
 */
HWTEST_F(PluginInterfaceTest, PluginInterfaceTest_EnablePolicyEnum_001, TestSize.Level1)
{
    ASSERT_NE(static_cast<int32_t>(IPlugin::EnablePolicy::AUTO),
        static_cast<int32_t>(IPlugin::EnablePolicy::MANUAL));
    EXPECT_EQ(static_cast<int32_t>(IPlugin::EnablePolicy::AUTO), 0);
    EXPECT_EQ(static_cast<int32_t>(IPlugin::EnablePolicy::MANUAL), 1);
}

/**
 * @tc.name: PluginInterfaceTest_PluginStateEnum_002
 * @tc.desc: PluginState enum values are distinct
 * @tc.type: FUNC
 */
HWTEST_F(PluginInterfaceTest, PluginInterfaceTest_PluginStateEnum_002, TestSize.Level1)
{
    ASSERT_NE(static_cast<int32_t>(PluginState::DISABLED), static_cast<int32_t>(PluginState::ENABLED));
}

/**
 * @tc.name: PluginInterfaceTest_ErrorCodes_003
 * @tc.desc: Plugin error codes are distinct and non-zero
 * @tc.type: FUNC
 */
HWTEST_F(PluginInterfaceTest, PluginInterfaceTest_ErrorCodes_003, TestSize.Level1)
{
    EXPECT_NE(ERR_PLUGIN_UNSUPPORTED, 0);
    EXPECT_NE(ERR_PLUGIN_IN_PROGRESS, 0);
    EXPECT_NE(ERR_PLUGIN_LOAD_FAILED, 0);
    EXPECT_NE(ERR_PLUGIN_UNSUPPORTED, ERR_PLUGIN_IN_PROGRESS);
    EXPECT_NE(ERR_PLUGIN_UNSUPPORTED, ERR_PLUGIN_LOAD_FAILED);
    EXPECT_NE(ERR_PLUGIN_IN_PROGRESS, ERR_PLUGIN_LOAD_FAILED);
}

/**
 * @tc.name: PluginInterfaceTest_IPluginFiveMethods_005
 * @tc.desc: IPlugin interface has 5 methods that can be implemented
 * @tc.type: FUNC
 */
HWTEST_F(PluginInterfaceTest, PluginInterfaceTest_IPluginFiveMethods_005, TestSize.Level1)
{
    struct TestPlugin : public IPlugin {
        const std::string& GetId() const override { return id_; }
        EnablePolicy GetEnablePolicy() const override { return EnablePolicy::AUTO; }
        int32_t Enable() override { return RET_OK; }
        int32_t SendMessage(MessageParcel& data) override
        {
            return RET_OK;
        }
        int32_t Disable() override { return RET_OK; }
        std::string id_ { "test-uuid" };
    };
    TestPlugin plugin;
    EXPECT_EQ(plugin.GetId(), "test-uuid");
    EXPECT_EQ(plugin.GetEnablePolicy(), IPlugin::EnablePolicy::AUTO);
    EXPECT_EQ(plugin.Enable(), RET_OK);
    MessageParcel data;
    EXPECT_EQ(plugin.SendMessage(data), RET_OK);
    EXPECT_EQ(plugin.Disable(), RET_OK);
}

/**
 * @tc.name: PluginInterfaceTest_IPluginContextAppend_006
 * @tc.desc: IPluginContext appended GetWindowTypeById has the expected signature
 * @tc.type: FUNC
 */
HWTEST_F(PluginInterfaceTest, PluginInterfaceTest_IPluginContextAppend_006, TestSize.Level1)
{
    // Compile-time signature check of the appended default method.
    int32_t (IPluginContext::*getWindowType)(int32_t, int32_t, int32_t&) = &IPluginContext::GetWindowTypeById;
    EXPECT_NE(getWindowType, nullptr);
}
} // namespace MMI
} // namespace OHOS
