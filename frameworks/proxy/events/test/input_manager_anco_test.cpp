/*
 * Copyright (c) 2024 Huawei Device Co., Ltd.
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

#include "define_multimodal.h"
#include "input_manager.h"
#include "anco_channel.h"

#undef MMI_LOG_TAG
#define MMI_LOG_TAG "InputManagerAncoTest"

namespace OHOS {
namespace MMI {
using namespace testing::ext;

class InputManagerAncoTest : public testing::Test {
public:
    static void SetUpTestCase(void) {}
    static void TearDownTestCase(void) {}
};

class AncoMonitor final : public IAncoConsumer {
public:
    AncoMonitor() = default;
    ~AncoMonitor() override = default;

    int32_t SyncInputEvent(std::shared_ptr<PointerEvent> pointerEvent) override;
    int32_t SyncInputEvent(std::shared_ptr<KeyEvent> keyEvent) override;
    int32_t UpdateWindowInfo(std::shared_ptr<AncoWindows> windows) override;
    int32_t SyncKnuckleStatus(bool isKnuckleEnable) override;
    int32_t UpdateOneHandData(const AncoOneHandData &oneHandData) override;
    int32_t UpdateExcludedKeyEventWindow(
        const AncoExcludedKeyEventWindow &excludedKeyEventWindow) override;
    int32_t UpdateTripleFingerSnapshotState(
        const AncoTripleFingerSnapshotState &snapshotState) override;
    int32_t SendCustomMessage(const CustomMessage &message) override;
};

int32_t AncoMonitor::SyncInputEvent(std::shared_ptr<PointerEvent> pointerEvent)
{
    std::cout << "No:" << pointerEvent->GetId() << ",S:" << pointerEvent->GetSourceType()
        << ",A:" << pointerEvent->GetPointerAction() << std::endl;
    return RET_OK;
}

int32_t AncoMonitor::SyncInputEvent(std::shared_ptr<KeyEvent> keyEvent)
{
    std::cout << "No:" << keyEvent->GetId() << ",K:" << keyEvent->GetKeyCode()
        << ",A:" << keyEvent->GetKeyAction() << std::endl;
    return RET_OK;
}

int32_t AncoMonitor::UpdateWindowInfo(std::shared_ptr<AncoWindows> windows)
{
    return RET_OK;
}

int32_t AncoMonitor::SyncKnuckleStatus(bool isKnuckleEnable)
{
    return RET_OK;
}

int32_t AncoMonitor::UpdateOneHandData(const AncoOneHandData &oneHandData)
{
    return RET_OK;
}

int32_t AncoMonitor::UpdateExcludedKeyEventWindow(
    const AncoExcludedKeyEventWindow &excludedKeyEventWindow)
{
    return RET_OK;
}

int32_t AncoMonitor::UpdateTripleFingerSnapshotState(
    const AncoTripleFingerSnapshotState &snapshotState)
{
    return RET_OK;
}

int32_t AncoMonitor::SendCustomMessage(const CustomMessage &message)
{
    return RET_OK;
}

/**
 * @tc.name: InputManagerAncoTest_SyncPointerEvent_001
 * @tc.desc: Verify key event
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_SyncPointerEvent_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    auto monitor = std::make_shared<AncoMonitor>();
    ASSERT_EQ(InputManager::GetInstance()->AncoAddConsumer(monitor), RET_OK);
    ASSERT_EQ(InputManager::GetInstance()->AncoRemoveConsumer(monitor), RET_OK);
}

/**
 * @tc.name: InputManagerAncoTest_UpdateExcludedKeyEventWindow_001
 * @tc.desc: UpdateExcludedKeyEventWindow
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_UpdateExcludedKeyEventWindow_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    auto monitor = std::make_shared<AncoMonitor>();
    AncoExcludedKeyEventWindow data;
    data.windowIds = {1001, 1002, 1003};
    ASSERT_EQ(monitor->UpdateExcludedKeyEventWindow(data), RET_OK);
}

/**
 * @tc.name: InputManagerAncoTest_AncoExcludedKeyEventWindow_001
 * @tc.desc: MarshallingAndUnmarshallingTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_AncoExcludedKeyEventWindow_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    AncoExcludedKeyEventWindow originalWindow;
    originalWindow.windowIds = {1001, 1002, 1003};

    Parcel parcel;
    ASSERT_TRUE(originalWindow.Marshalling(parcel));

    auto decodedWindow = AncoExcludedKeyEventWindow::Unmarshalling(parcel);
    ASSERT_NE(decodedWindow, nullptr);

    ASSERT_EQ(decodedWindow->windowIds.size(), 3);
    ASSERT_EQ(decodedWindow->windowIds[0], 1001);
    ASSERT_EQ(decodedWindow->windowIds[1], 1002);
    ASSERT_EQ(decodedWindow->windowIds[2], 1003);

    delete decodedWindow;
}

/**
 * @tc.name: InputManagerAncoTest_AncoExcludedKeyEventWindow_002
 * @tc.desc: EmptyWindowIdsTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_AncoExcludedKeyEventWindow_002, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    AncoExcludedKeyEventWindow emptyWindow;
    Parcel parcel;

    ASSERT_TRUE(emptyWindow.Marshalling(parcel));
    auto decodedWindow = AncoExcludedKeyEventWindow::Unmarshalling(parcel);

    ASSERT_NE(decodedWindow, nullptr);
    ASSERT_TRUE(decodedWindow->windowIds.empty());

    delete decodedWindow;
}

/**
 * @tc.name: InputManagerAncoTest_AncoExcludedKeyEventWindow_003
 * @tc.desc: ReadFromParcelFailureTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_AncoExcludedKeyEventWindow_003, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    Parcel testParcel;
    testParcel.WriteInt32(1);
    auto failedWindow = AncoExcludedKeyEventWindow::Unmarshalling(testParcel);

    ASSERT_EQ(failedWindow, nullptr);
}

/**
 * @tc.name: InputManagerAncoTest_AncoChannel_001
 * @tc.desc: UpdateExcludedKeyEventWindowNormalTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_AncoChannel_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    AncoExcludedKeyEventWindow testWindow;
    testWindow.windowIds = {1001, 1002, 1003};
    auto ancoMonitor = std::make_shared<AncoMonitor>();
    sptr<IAncoChannel> channel = sptr<AncoChannel>::MakeSptr(ancoMonitor);
    auto result = channel->UpdateExcludedKeyEventWindow(testWindow);
    ASSERT_EQ(result, RET_OK);
}

/**
 * @tc.name: InputManagerAncoTest_AncoChannel_002
 * @tc.desc: UpdateExcludedKeyEventWindowNullConsumerTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_AncoChannel_002, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    sptr<IAncoChannel> channel = sptr<AncoChannel>::MakeSptr(nullptr);
    AncoExcludedKeyEventWindow testWindow;
    auto result = channel->UpdateExcludedKeyEventWindow(testWindow);
    ASSERT_EQ(result, RET_ERR);
}

/**
 * @tc.name: InputManagerAncoTest_AncoMetaState_Marshalling_001
 * @tc.desc: AncoMetaState marshalling and parse back
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_AncoMetaState_Marshalling_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    AncoMetaState state;
    state.metaState = 0x4018;
    std::vector<uint8_t> payload;
    ASSERT_TRUE(state.Marshalling(payload));
    ASSERT_EQ(payload.size(), sizeof(uint32_t));

    Parcel parcel;
    ASSERT_TRUE(parcel.WriteBuffer(payload.data(), payload.size()));
    uint32_t metaState { 0 };
    ASSERT_TRUE(parcel.ReadUint32(metaState));
    ASSERT_EQ(metaState, 0x4018);
}

/**
 * @tc.name: InputManagerAncoTest_AncoMetaState_Marshalling_002
 * @tc.desc: AncoMetaState marshalling with zero meta state
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_AncoMetaState_Marshalling_002, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    AncoMetaState state;
    std::vector<uint8_t> payload;
    ASSERT_TRUE(state.Marshalling(payload));
    ASSERT_EQ(payload.size(), sizeof(uint32_t));

    Parcel parcel;
    ASSERT_TRUE(parcel.WriteBuffer(payload.data(), payload.size()));
    uint32_t metaState { 0xFF };
    ASSERT_TRUE(parcel.ReadUint32(metaState));
    ASSERT_EQ(metaState, 0u);
}

/**
 * @tc.name: InputManagerAncoTest_AncoMetaState_CustomMessage_003
 * @tc.desc: PUBLISH_META_STATE custom message round trip with meta state payload
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_AncoMetaState_CustomMessage_003, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    AncoMetaState state;
    state.metaState = 0x4018;
    CustomMessage message;
    message.msgType = static_cast<uint32_t>(AncoCustomMessageType::PUBLISH_META_STATE);
    ASSERT_TRUE(state.Marshalling(message.payload));

    Parcel parcel;
    ASSERT_TRUE(message.Marshalling(parcel));
    auto decoded = CustomMessage::Unmarshalling(parcel);
    ASSERT_NE(decoded, nullptr);
    ASSERT_EQ(decoded->msgType, static_cast<uint32_t>(AncoCustomMessageType::PUBLISH_META_STATE));
    ASSERT_EQ(decoded->payload.size(), sizeof(uint32_t));

    Parcel payloadParcel;
    ASSERT_TRUE(payloadParcel.WriteBuffer(decoded->payload.data(), decoded->payload.size()));
    uint32_t metaState { 0 };
    ASSERT_TRUE(payloadParcel.ReadUint32(metaState));
    ASSERT_EQ(metaState, 0x4018);
    delete decoded;
}

/**
 * @tc.name: InputManagerAncoTest_CustomMessage_001
 * @tc.desc: CustomMessageMarshallingAndUnmarshallingTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_CustomMessage_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    CustomMessage original;
    original.msgType = static_cast<uint32_t>(AncoCustomMessageType::PUBLISH_DISABLE_DISPATCH_STATE);
    original.payload = { 0x01, 0x02, 0x03 };

    Parcel parcel;
    ASSERT_TRUE(original.Marshalling(parcel));

    CustomMessage *decoded = CustomMessage::Unmarshalling(parcel);
    ASSERT_NE(decoded, nullptr);
    EXPECT_EQ(decoded->msgType, original.msgType);
    EXPECT_EQ(decoded->payload, original.payload);

    delete decoded;
}

/**
 * @tc.name: InputManagerAncoTest_CustomMessage_002
 * @tc.desc: CustomMessagePayloadAtLimitTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_CustomMessage_002, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    CustomMessage original;
    original.msgType = static_cast<uint32_t>(AncoCustomMessageType::PUBLISH_DISABLE_DISPATCH_STATE);
    original.payload.assign(MAX_CUSTOM_MESSAGE_PAYLOAD_SIZE, 0xAB);

    Parcel parcel;
    ASSERT_TRUE(original.Marshalling(parcel));

    CustomMessage *decoded = CustomMessage::Unmarshalling(parcel);
    ASSERT_NE(decoded, nullptr);
    EXPECT_EQ(decoded->payload.size(), MAX_CUSTOM_MESSAGE_PAYLOAD_SIZE);
    EXPECT_EQ(decoded->payload, original.payload);

    delete decoded;
}

/**
 * @tc.name: InputManagerAncoTest_CustomMessage_003
 * @tc.desc: CustomMessagePayloadExceedsLimitTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_CustomMessage_003, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    CustomMessage message;
    message.msgType = static_cast<uint32_t>(AncoCustomMessageType::PUBLISH_DISABLE_DISPATCH_STATE);
    message.payload.assign(MAX_CUSTOM_MESSAGE_PAYLOAD_SIZE + 1, 0xCD);

    Parcel parcel;
    ASSERT_FALSE(message.Marshalling(parcel));
}

/**
 * @tc.name: InputManagerAncoTest_CustomMessage_004
 * @tc.desc: CustomMessageEmptyPayloadTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_CustomMessage_004, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    CustomMessage original;
    original.msgType = static_cast<uint32_t>(AncoCustomMessageType::PUBLISH_DISABLE_DISPATCH_STATE);

    Parcel parcel;
    ASSERT_TRUE(original.Marshalling(parcel));

    CustomMessage decoded;
    ASSERT_TRUE(decoded.ReadFromParcel(parcel));
    EXPECT_EQ(decoded.msgType, original.msgType);
    EXPECT_TRUE(decoded.payload.empty());
}
// Parcel 的写接口为非虚成员函数，无法子类覆写注入；Parcel 构造支持自定义
// Allocator，容量不足时的扩容经 allocator_->Realloc，按调用计数失败即可命中
// 写失败分支。注意 Parcel 析构会 delete allocator_，替身必须堆分配。
class CountFailAllocator : public Allocator {
public:
    // 第 failFromAlloc 次 Realloc 起返回 nullptr，之前透传 DefaultAllocator
    explicit CountFailAllocator(uint32_t failFromAlloc)
        : failFromAlloc_(failFromAlloc), default_(new DefaultAllocator()) {}
    ~CountFailAllocator() override
    {
        delete default_;
    }

    void *Realloc(void *data, size_t newSize) override
    {
        ++reallocCalls_;
        if (reallocCalls_ >= failFromAlloc_) {
            return nullptr;
        }
        return default_->Realloc(data, newSize);
    }

    void *Alloc(size_t size) override
    {
        return default_->Alloc(size);
    }

    void Dealloc(void *data) override
    {
        default_->Dealloc(data);
    }

private:
    uint32_t failFromAlloc_;
    uint32_t reallocCalls_ { 0 };
    // 基类指针：DefaultAllocator::Realloc 为 private，须经 public 的 Allocator::Realloc 虚派发
    Allocator *default_;
};

/**
 * @tc.name: InputManagerAncoTest_CustomMessage_005
 * @tc.desc: CustomMessageWriteMsgTypeFailedTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_CustomMessage_005, TestSize.Level2)
{
    CALL_TEST_DEBUG;
    CustomMessage message;
    message.msgType = static_cast<uint32_t>(AncoCustomMessageType::PUBLISH_DISABLE_DISPATCH_STATE);
    message.payload = { 0x01 };

    // 首次扩容分配即 msgType 写入时触发，返回 nullptr 使 msgType 写失败
    Parcel parcel(new CountFailAllocator(1));
    ASSERT_FALSE(message.Marshalling(parcel));
}

/**
 * @tc.name: InputManagerAncoTest_CustomMessage_006
 * @tc.desc: CustomMessageWriteBufferFailedTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_CustomMessage_006, TestSize.Level2)
{
    CALL_TEST_DEBUG;
    CustomMessage message;
    message.msgType = static_cast<uint32_t>(AncoCustomMessageType::PUBLISH_DISABLE_DISPATCH_STATE);
    // 100 字节 payload 超出首次扩容的 64 字节余量，WriteBuffer 触发第二次扩容
    message.payload.assign(100, 0x2A);

    // 第二次扩容分配失败使 WriteBuffer 写失败
    Parcel parcel(new CountFailAllocator(2));
    ASSERT_FALSE(message.Marshalling(parcel));
}

/**
 * @tc.name: InputManagerAncoTest_CustomMessage_008
 * @tc.desc: CustomMessageReadFromEmptyParcelTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_CustomMessage_008, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    Parcel parcel;
    CustomMessage message;
    ASSERT_FALSE(message.ReadFromParcel(parcel));
}

/**
 * @tc.name: InputManagerAncoTest_CustomMessage_009
 * @tc.desc: CustomMessageReadMissingPayloadSizeTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_CustomMessage_009, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    Parcel parcel;
    ASSERT_TRUE(parcel.WriteUint32(0));

    CustomMessage message;
    ASSERT_FALSE(message.ReadFromParcel(parcel));
}

/**
 * @tc.name: InputManagerAncoTest_CustomMessage_010
 * @tc.desc: CustomMessageZeroPayloadSizeClearTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_CustomMessage_010, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    Parcel parcel;
    ASSERT_TRUE(parcel.WriteUint32(
        static_cast<uint32_t>(AncoCustomMessageType::PUBLISH_DISABLE_DISPATCH_STATE)));
    ASSERT_TRUE(parcel.WriteUint32(0));

    CustomMessage message;
    message.payload = { 0x01, 0x02, 0x03 };
    ASSERT_TRUE(message.ReadFromParcel(parcel));
    EXPECT_EQ(message.msgType,
        static_cast<uint32_t>(AncoCustomMessageType::PUBLISH_DISABLE_DISPATCH_STATE));
    EXPECT_TRUE(message.payload.empty());
}

/**
 * @tc.name: InputManagerAncoTest_CustomMessage_011
 * @tc.desc: CustomMessageReadPayloadSizeExceedsLimitTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_CustomMessage_011, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    Parcel parcel;
    ASSERT_TRUE(parcel.WriteUint32(0));
    ASSERT_TRUE(parcel.WriteUint32(MAX_CUSTOM_MESSAGE_PAYLOAD_SIZE + 1));

    CustomMessage message;
    ASSERT_FALSE(message.ReadFromParcel(parcel));
}

/**
 * @tc.name: InputManagerAncoTest_CustomMessage_012
 * @tc.desc: CustomMessageReadBufferNullTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_CustomMessage_012, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    Parcel parcel;
    ASSERT_TRUE(parcel.WriteUint32(0));
    ASSERT_TRUE(parcel.WriteUint32(5));

    CustomMessage message;
    ASSERT_FALSE(message.ReadFromParcel(parcel));
}

/**
 * @tc.name: InputManagerAncoTest_CustomMessage_013
 * @tc.desc: CustomMessageUnmarshallingTruncatedTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_CustomMessage_013, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    Parcel parcel;
    ASSERT_TRUE(parcel.WriteUint32(0));

    CustomMessage *decoded = CustomMessage::Unmarshalling(parcel);
    ASSERT_EQ(decoded, nullptr);
}
class RecordingConsumer final : public IAncoConsumer {
public:
    RecordingConsumer() = default;
    ~RecordingConsumer() override = default;

    int32_t SyncInputEvent(std::shared_ptr<PointerEvent> pointerEvent) override
    {
        return RET_OK;
    }
    int32_t SyncInputEvent(std::shared_ptr<KeyEvent> keyEvent) override
    {
        return RET_OK;
    }
    int32_t UpdateWindowInfo(std::shared_ptr<AncoWindows> windows) override
    {
        return RET_OK;
    }
    int32_t SyncKnuckleStatus(bool isKnuckleEnable) override
    {
        return RET_OK;
    }
    int32_t UpdateOneHandData(const AncoOneHandData &oneHandData) override
    {
        return RET_OK;
    }
    int32_t UpdateExcludedKeyEventWindow(
        const AncoExcludedKeyEventWindow &excludedKeyEventWindow) override
    {
        return RET_OK;
    }
    int32_t UpdateTripleFingerSnapshotState(
        const AncoTripleFingerSnapshotState &snapshotState) override
    {
        return RET_OK;
    }
    int32_t SendCustomMessage(const CustomMessage &message) override
    {
        lastMessage = message;
        return nextRet;
    }

    CustomMessage lastMessage;
    int32_t nextRet { RET_OK };
};

/**
 * @tc.name: InputManagerAncoTest_AncoDisableState_001
 * @tc.desc: AncoDisableStateMarshallingPayloadTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_AncoDisableState_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    for (bool disable : { false, true }) {
        AncoDisableState state;
        state.disable = disable;

        std::vector<uint8_t> payload;
        ASSERT_TRUE(state.Marshalling(payload));

        Parcel expectParcel;
        ASSERT_TRUE(expectParcel.WriteBool(disable));
        std::vector<uint8_t> expectPayload(
            reinterpret_cast<const uint8_t *>(expectParcel.GetData()),
            reinterpret_cast<const uint8_t *>(expectParcel.GetData()) + expectParcel.GetDataSize());
        EXPECT_EQ(payload, expectPayload);
    }
}

/**
 * @tc.name: InputManagerAncoTest_SendCustomMessage_001
 * @tc.desc: SendCustomMessageNullConsumerTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_SendCustomMessage_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    sptr<IAncoChannel> channel = sptr<AncoChannel>::MakeSptr(nullptr);
    CustomMessage message;
    message.msgType = static_cast<uint32_t>(AncoCustomMessageType::PUBLISH_DISABLE_DISPATCH_STATE);
    ASSERT_EQ(channel->SendCustomMessage(message), RET_ERR);
}

/**
 * @tc.name: InputManagerAncoTest_SendCustomMessage_002
 * @tc.desc: SendCustomMessageForwardToConsumerTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InputManagerAncoTest, InputManagerAncoTest_SendCustomMessage_002, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    auto consumer = std::make_shared<RecordingConsumer>();
    sptr<IAncoChannel> channel = sptr<AncoChannel>::MakeSptr(consumer);

    CustomMessage message;
    message.msgType = static_cast<uint32_t>(AncoCustomMessageType::PUBLISH_DISABLE_DISPATCH_STATE);
    message.payload = { 0x01, 0x02 };

    ASSERT_EQ(channel->SendCustomMessage(message), RET_OK);
    EXPECT_EQ(consumer->lastMessage.msgType, message.msgType);
    EXPECT_EQ(consumer->lastMessage.payload, message.payload);
}
} // namespace MMI
} // namespace OHOS
