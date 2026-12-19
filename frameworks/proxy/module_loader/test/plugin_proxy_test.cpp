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

#include "define_multimodal.h"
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
    PacMap data;
    EXPECT_EQ(proxy.SendMessage(data), ERR_SERVICE_EXCEPTION);
    EXPECT_EQ(proxy.SendMessage(data, nullptr), ERR_SERVICE_EXCEPTION);
}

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

/**
 * @tc.name: PluginProxyTest_MakeMessageStub_001
 * @tc.desc: MakeMessageStub rejects a null handler.
 */
HWTEST_F(PluginProxyTest, PluginProxyTest_MakeMessageStub_001, TestSize.Level1)
{
    EXPECT_EQ(MakeMessageStub(nullptr), nullptr);
}

/**
 * @tc.name: PluginProxyTest_MessageHandlerStub_Wire_001
 * @tc.desc: The stub dispatches a well-formed OnMessage transaction to the
 *           wrapped handler (wire: interface code + PacMap body).
 */
HWTEST_F(PluginProxyTest, MessageHandlerStub_Wire_001, TestSize.Level1)
{
    int32_t received = 0;
    sptr<IRemoteObject> stub = MakeMessageStub(std::make_shared<CountingHandler>(received));
    ASSERT_NE(stub, nullptr);

    PacMap data;
    data.PutIntValue("cmd", 11);
    MessageParcel parcel;
    ASSERT_TRUE(parcel.WriteParcelable(&data));
    MessageParcel reply;
    MessageOption option(MessageOption::TF_ASYNC);
    // Local in-process dispatch goes straight into OnRemoteRequest.
    int32_t ret = stub->SendRequest(static_cast<uint32_t>(IMessageBroker::MESSAGE_TRANSACT_CODE),
        parcel, reply, option);
    EXPECT_EQ(ret, ERR_NONE);
    EXPECT_EQ(received, 11);
}

/**
 * @tc.name: PluginProxyTest_MessageHandlerStub_Wire_002
 * @tc.desc: Unknown transaction codes are rejected without touching the
 *           handler.
 */
HWTEST_F(PluginProxyTest, MessageHandlerStub_Wire_002, TestSize.Level1)
{
    int32_t received = 0;
    sptr<IRemoteObject> stub = MakeMessageStub(std::make_shared<CountingHandler>(received));
    ASSERT_NE(stub, nullptr);
    MessageParcel parcel;
    MessageParcel reply;
    MessageOption option(MessageOption::TF_SYNC);
    int32_t ret = stub->SendRequest(0xDEAD, parcel, reply, option);
    EXPECT_NE(ret, ERR_NONE);
    EXPECT_EQ(received, 0);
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
} // namespace MMI
} // namespace OHOS
