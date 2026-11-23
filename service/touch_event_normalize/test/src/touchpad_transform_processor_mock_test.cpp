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
#include <cstdio>
#include <linux/input.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "define_multimodal.h"
#include "libinput_mock.h"
#include "pointer_event.h"
#include "preferences_manager_mock.h"
#include "touchpad_transform_processor.h"

#include "input_device_manager.h"

#undef MMI_LOG_TAG
#define MMI_LOG_TAG "TouchPadTransformProcessorMockTest"

namespace OHOS {
namespace MMI {
using namespace testing;
using namespace testing::ext;

class TouchPadTransformProcessorMockTest : public testing::Test {
public:
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp();
    void TearDown();
};

void TouchPadTransformProcessorMockTest::SetUpTestCase(void)
{}

void TouchPadTransformProcessorMockTest::TearDownTestCase(void)
{}

void TouchPadTransformProcessorMockTest::SetUp()
{}

void TouchPadTransformProcessorMockTest::TearDown()
{}

/**
 * @tc.name: TouchPadTransformProcessorMockTest_OnEvent_01
 * @tc.desc: OnEvent
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TouchPadTransformProcessorMockTest, TouchPadTransformProcessorMockTest_OnEvent_01, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    int32_t deviceId = 2;
    TouchPadTransformProcessor processor(deviceId);
    processor.pointerEvent_ = PointerEvent::Create();
    ASSERT_TRUE(processor.pointerEvent_ != nullptr);
    libinput_event event {};
    
    NiceMock<LibinputInterfaceMock> libinputMock;
    EXPECT_CALL(libinputMock, GetEventType).WillRepeatedly(testing::Return(LIBINPUT_EVENT_TOUCHPAD_DOWN));

    auto pointerEvent = processor.OnEvent(&event);
    ASSERT_TRUE(pointerEvent == nullptr);
}

/**
 * @tc.name: TouchPadTransformProcessorMockTest_OnEvent_02
 * @tc.desc: OnEvent
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TouchPadTransformProcessorMockTest, TouchPadTransformProcessorMockTest_OnEvent_02, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    int32_t deviceId = 2;
    TouchPadTransformProcessor processor(deviceId);
    processor.pointerEvent_ = PointerEvent::Create();
    ASSERT_TRUE(processor.pointerEvent_ != nullptr);
    libinput_event event {};
    
    NiceMock<LibinputInterfaceMock> libinputMock;
    EXPECT_CALL(libinputMock, GetEventType).WillRepeatedly(testing::Return(LIBINPUT_EVENT_TOUCHPAD_UP));

    auto pointerEvent = processor.OnEvent(&event);
    ASSERT_TRUE(pointerEvent == nullptr);
}

/**
 * @tc.name: TouchPadTransformProcessorMockTest_OnEvent_03
 * @tc.desc: OnEvent
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TouchPadTransformProcessorMockTest, TouchPadTransformProcessorMockTest_OnEvent_03, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    int32_t deviceId = 2;
    TouchPadTransformProcessor processor(deviceId);
    processor.pointerEvent_ = PointerEvent::Create();
    ASSERT_TRUE(processor.pointerEvent_ != nullptr);
    libinput_event event {};
    
    NiceMock<LibinputInterfaceMock> libinputMock;
    EXPECT_CALL(libinputMock, GetEventType).WillRepeatedly(testing::Return(LIBINPUT_EVENT_TOUCHPAD_MOTION));

    auto pointerEvent = processor.OnEvent(&event);
    ASSERT_TRUE(pointerEvent == nullptr);
}

/**
 * @tc.name: TouchPadTransformProcessorMockTest_OnEvent_04
 * @tc.desc: OnEvent
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TouchPadTransformProcessorMockTest, TouchPadTransformProcessorMockTest_OnEvent_04, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    int32_t deviceId = 2;
    TouchPadTransformProcessor processor(deviceId);
    processor.pointerEvent_ = PointerEvent::Create();
    ASSERT_TRUE(processor.pointerEvent_ != nullptr);
    libinput_event event {};
    
    NiceMock<LibinputInterfaceMock> libinputMock;
    EXPECT_CALL(libinputMock, GetEventType).WillRepeatedly(testing::Return(LIBINPUT_EVENT_GESTURE_SWIPE_BEGIN));

    auto pointerEvent = processor.OnEvent(&event);
    ASSERT_TRUE(pointerEvent == nullptr);
}

/**
 * @tc.name: TouchPadTransformProcessorMockTest_OnEvent_05
 * @tc.desc: OnEvent
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TouchPadTransformProcessorMockTest, TouchPadTransformProcessorMockTest_OnEvent_05, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    int32_t deviceId = 2;
    TouchPadTransformProcessor processor(deviceId);
    processor.pointerEvent_ = PointerEvent::Create();
    ASSERT_TRUE(processor.pointerEvent_ != nullptr);
    libinput_event event {};
    
    NiceMock<LibinputInterfaceMock> libinputMock;
    EXPECT_CALL(libinputMock, GetEventType).WillRepeatedly(testing::Return(LIBINPUT_EVENT_GESTURE_SWIPE_UPDATE));

    auto pointerEvent = processor.OnEvent(&event);
    ASSERT_TRUE(pointerEvent == nullptr);
}

/**
 * @tc.name: TouchPadTransformProcessorMockTest_OnEvent_06
 * @tc.desc: OnEvent
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TouchPadTransformProcessorMockTest, TouchPadTransformProcessorMockTest_OnEvent_06, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    int32_t deviceId = 2;
    TouchPadTransformProcessor processor(deviceId);
    processor.pointerEvent_ = PointerEvent::Create();
    ASSERT_TRUE(processor.pointerEvent_ != nullptr);
    libinput_event event {};
    
    NiceMock<LibinputInterfaceMock> libinputMock;
    EXPECT_CALL(libinputMock, GetEventType).WillRepeatedly(testing::Return(LIBINPUT_EVENT_GESTURE_SWIPE_END));

    auto pointerEvent = processor.OnEvent(&event);
    ASSERT_TRUE(pointerEvent == nullptr);
}

/**
 * @tc.name: TouchPadTransformProcessorMockTest_OnEvent_07
 * @tc.desc: OnEvent
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TouchPadTransformProcessorMockTest, TouchPadTransformProcessorMockTest_OnEvent_07, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    int32_t deviceId = 2;
    TouchPadTransformProcessor processor(deviceId);
    processor.pointerEvent_ = PointerEvent::Create();
    ASSERT_TRUE(processor.pointerEvent_ != nullptr);
    libinput_event event {};
    
    NiceMock<LibinputInterfaceMock> libinputMock;
    EXPECT_CALL(libinputMock, GetEventType).WillRepeatedly(testing::Return(LIBINPUT_EVENT_GESTURE_PINCH_BEGIN));

    auto pointerEvent = processor.OnEvent(&event);
    ASSERT_TRUE(pointerEvent == nullptr);
}

/**
 * @tc.name: TouchPadTransformProcessorMockTest_OnEvent_08
 * @tc.desc: OnEvent
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TouchPadTransformProcessorMockTest, TouchPadTransformProcessorMockTest_OnEvent_08, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    int32_t deviceId = 2;
    TouchPadTransformProcessor processor(deviceId);
    processor.pointerEvent_ = PointerEvent::Create();
    ASSERT_TRUE(processor.pointerEvent_ != nullptr);
    libinput_event event {};
    
    NiceMock<LibinputInterfaceMock> libinputMock;
    EXPECT_CALL(libinputMock, GetEventType).WillRepeatedly(testing::Return(LIBINPUT_EVENT_GESTURE_PINCH_UPDATE));

    auto pointerEvent = processor.OnEvent(&event);
    ASSERT_TRUE(pointerEvent == nullptr);
}

/**
 * @tc.name: TouchPadTransformProcessorMockTest_OnEvent_09
 * @tc.desc: OnEvent
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TouchPadTransformProcessorMockTest, TouchPadTransformProcessorMockTest_OnEvent_09, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    int32_t deviceId = 2;
    TouchPadTransformProcessor processor(deviceId);
    processor.pointerEvent_ = PointerEvent::Create();
    ASSERT_TRUE(processor.pointerEvent_ != nullptr);
    libinput_event event {};
    
    NiceMock<LibinputInterfaceMock> libinputMock;
    EXPECT_CALL(libinputMock, GetEventType).WillRepeatedly(testing::Return(LIBINPUT_EVENT_GESTURE_PINCH_END));

    auto pointerEvent = processor.OnEvent(&event);
    ASSERT_TRUE(pointerEvent == nullptr);
}

/**
 * @tc.name: TouchPadTransformProcessorMock_SetTouchPadSwipeData_01
 * @tc.desc: SetTouchPadSwipeData
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TouchPadTransformProcessorMockTest, TouchPadTransformProcessorMock_SetTouchPadSwipeData_01, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    int32_t deviceId = 2;
    TouchPadTransformProcessor processor(deviceId);
    int32_t action = PointerEvent::POINTER_ACTION_SWIPE_UPDATE;
    processor.pointerEvent_ = PointerEvent::Create();
    ASSERT_TRUE(processor.pointerEvent_ != nullptr);

    libinput_event_gesture gestureevent {};
    libinput_event event {};
    NiceMock<LibinputInterfaceMock> libinputMock;
    EXPECT_CALL(libinputMock, GetGestureEvent).WillRepeatedly(Return(&gestureevent));
    EXPECT_CALL(libinputMock, GestureEventGetTime).WillRepeatedly(Return(1000));
    EXPECT_CALL(libinputMock, GestureEventGetFingerCount).WillRepeatedly(Return(-1));

    int32_t ret = processor.SetTouchPadSwipeData(&event, action);
    EXPECT_EQ(ret, RET_ERR);
}

/**
 * @tc.name: TouchPadTransformProcessorMock_SetTouchPadSwipeData_02
 * @tc.desc: SetTouchPadSwipeData
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TouchPadTransformProcessorMockTest, TouchPadTransformProcessorMock_SetTouchPadSwipeData_02, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    int32_t deviceId = 2;
    TouchPadTransformProcessor processor(deviceId);
    int32_t action = PointerEvent::POINTER_ACTION_SWIPE_UPDATE;
    processor.pointerEvent_ = PointerEvent::Create();
    ASSERT_TRUE(processor.pointerEvent_ != nullptr);

    libinput_event_gesture gestureevent {};
    libinput_event event {};
    NiceMock<LibinputInterfaceMock> libinputMock;
    EXPECT_CALL(libinputMock, GetGestureEvent).WillRepeatedly(Return(&gestureevent));
    EXPECT_CALL(libinputMock, GestureEventGetTime).WillRepeatedly(Return(1000));
    EXPECT_CALL(libinputMock, GestureEventGetFingerCount).WillRepeatedly(Return(0));

    int32_t ret = processor.SetTouchPadSwipeData(&event, action);
    EXPECT_EQ(ret, RET_ERR);
}

/**
 * @tc.name: TouchPadTransformProcessorMock_SetTouchPadSwipeData_03
 * @tc.desc: SetTouchPadSwipeData
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TouchPadTransformProcessorMockTest, TouchPadTransformProcessorMock_SetTouchPadSwipeData_03, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    int32_t deviceId = 2;
    TouchPadTransformProcessor processor(deviceId);
    int32_t action = PointerEvent::POINTER_ACTION_SWIPE_UPDATE;
    processor.pointerEvent_ = PointerEvent::Create();
    ASSERT_TRUE(processor.pointerEvent_ != nullptr);

    libinput_event_gesture gestureevent {};
    libinput_event event {};
    NiceMock<LibinputInterfaceMock> libinputMock;
    EXPECT_CALL(libinputMock, GetGestureEvent).WillRepeatedly(Return(&gestureevent));
    EXPECT_CALL(libinputMock, GestureEventGetTime).WillRepeatedly(Return(1000));
    EXPECT_CALL(libinputMock, GestureEventGetFingerCount).WillRepeatedly(Return(7));

    int32_t ret = processor.SetTouchPadSwipeData(&event, action);
    EXPECT_EQ(ret, RET_ERR);
}

/**
 * @tc.name: TouchPadTransformProcessorMock_FillPinchRawExt_01
 * @tc.desc: Two-finger pinch raw extension is filled with mm coordinates and the touchpad size
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TouchPadTransformProcessorMockTest, TouchPadTransformProcessorMock_FillPinchRawExt_01, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    int32_t deviceId = 2;
    TouchPadTransformProcessor processor(deviceId);
    processor.pointerEvent_ = PointerEvent::Create();
    ASSERT_TRUE(processor.pointerEvent_ != nullptr);

    libinput_event_gesture gestureevent {};
    libinput_event event {};
    struct libinput_device deviceObj {};
    NiceMock<LibinputInterfaceMock> libinputMock;
    EXPECT_CALL(libinputMock, GetDevice).WillRepeatedly(Return(&deviceObj));
    EXPECT_CALL(libinputMock, DeviceGetSize).WillRepeatedly(
        DoAll(SetArgPointee<1>(120.0), SetArgPointee<2>(80.0), Return(0)));
    // The MT axes report resolution 40 units/mm; raw coords convert to mm
    EXPECT_CALL(libinputMock, DeviceGetAxisMin).WillRepeatedly(Return(0));
    EXPECT_CALL(libinputMock, DeviceGetAxisResolution).WillRepeatedly(Return(40));
    EXPECT_CALL(libinputMock, GestureEventGetDevCoordsX).WillRepeatedly(
        Invoke([](struct libinput_event_gesture *, uint32_t idx) { return (idx == 0) ? 800 : 1600; }));
    EXPECT_CALL(libinputMock, GestureEventGetDevCoordsY).WillRepeatedly(
        Invoke([](struct libinput_event_gesture *, uint32_t idx) { return (idx == 0) ? 400 : 800; }));

    processor.FillPinchRawExt(&event, &gestureevent, 2);
    EXPECT_TRUE(processor.pointerEvent_->HasTouchpadRawExt());
    const auto &ext = processor.pointerEvent_->GetTouchpadRawExt();
    EXPECT_EQ(ext.GetDeviceWidth(), 120.0);
    EXPECT_EQ(ext.GetDeviceHeight(), 80.0);
    EXPECT_EQ(ext.GetSeatSlot(), -1);
    ASSERT_EQ(ext.GetRawPoints().size(), 2u);
    EXPECT_EQ(ext.GetRawPoints()[0].GetX(), 20.0);
    EXPECT_EQ(ext.GetRawPoints()[0].GetY(), 10.0);
    EXPECT_EQ(ext.GetRawPoints()[1].GetX(), 40.0);
    EXPECT_EQ(ext.GetRawPoints()[1].GetY(), 20.0);
}

/**
 * @tc.name: TouchPadTransformProcessorMock_FillPinchRawExt_02
 * @tc.desc: Missing MT axes fall back to the plain axes; size failure reports zero size
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TouchPadTransformProcessorMockTest, TouchPadTransformProcessorMock_FillPinchRawExt_02, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    int32_t deviceId = 2;
    TouchPadTransformProcessor processor(deviceId);
    processor.pointerEvent_ = PointerEvent::Create();
    ASSERT_TRUE(processor.pointerEvent_ != nullptr);

    libinput_event_gesture gestureevent {};
    libinput_event event {};
    struct libinput_device deviceObj {};
    NiceMock<LibinputInterfaceMock> libinputMock;
    EXPECT_CALL(libinputMock, GetDevice).WillRepeatedly(Return(&deviceObj));
    EXPECT_CALL(libinputMock, DeviceGetSize).WillRepeatedly(Return(-1));
    EXPECT_CALL(libinputMock, DeviceGetAxisMin).WillRepeatedly(
        Invoke([](struct libinput_device *, int32_t code) {
            return (code == ABS_MT_POSITION_X || code == ABS_MT_POSITION_Y) ? -1 : 0;
        }));
    EXPECT_CALL(libinputMock, DeviceGetAxisResolution).WillRepeatedly(Return(40));
    EXPECT_CALL(libinputMock, GestureEventGetDevCoordsX).WillRepeatedly(Return(800));
    EXPECT_CALL(libinputMock, GestureEventGetDevCoordsY).WillRepeatedly(Return(400));

    processor.FillPinchRawExt(&event, &gestureevent, 1);
    EXPECT_TRUE(processor.pointerEvent_->HasTouchpadRawExt());
    const auto &ext = processor.pointerEvent_->GetTouchpadRawExt();
    EXPECT_EQ(ext.GetDeviceWidth(), 0.0);
    EXPECT_EQ(ext.GetDeviceHeight(), 0.0);
    ASSERT_EQ(ext.GetRawPoints().size(), 1u);
    EXPECT_EQ(ext.GetRawPoints()[0].GetX(), 20.0);
    EXPECT_EQ(ext.GetRawPoints()[0].GetY(), 10.0);
}

/**
 * @tc.name: TouchPadTransformProcessorMock_FillPinchRawExt_03
 * @tc.desc: Non-positive axis resolution zeroes the coordinate and keeps the event dispatchable
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TouchPadTransformProcessorMockTest, TouchPadTransformProcessorMock_FillPinchRawExt_03, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    int32_t deviceId = 2;
    TouchPadTransformProcessor processor(deviceId);
    processor.pointerEvent_ = PointerEvent::Create();
    ASSERT_TRUE(processor.pointerEvent_ != nullptr);

    libinput_event_gesture gestureevent {};
    libinput_event event {};
    struct libinput_device deviceObj {};
    NiceMock<LibinputInterfaceMock> libinputMock;
    EXPECT_CALL(libinputMock, GetDevice).WillRepeatedly(Return(&deviceObj));
    EXPECT_CALL(libinputMock, DeviceGetSize).WillRepeatedly(
        DoAll(SetArgPointee<1>(120.0), SetArgPointee<2>(80.0), Return(0)));
    EXPECT_CALL(libinputMock, DeviceGetAxisMin).WillRepeatedly(Return(0));
    EXPECT_CALL(libinputMock, DeviceGetAxisResolution).WillRepeatedly(Return(0));
    EXPECT_CALL(libinputMock, GestureEventGetDevCoordsX).WillRepeatedly(Return(800));
    EXPECT_CALL(libinputMock, GestureEventGetDevCoordsY).WillRepeatedly(Return(400));

    processor.FillPinchRawExt(&event, &gestureevent, 2);
    EXPECT_TRUE(processor.pointerEvent_->HasTouchpadRawExt());
    const auto &ext = processor.pointerEvent_->GetTouchpadRawExt();
    ASSERT_EQ(ext.GetRawPoints().size(), 2u);
    EXPECT_EQ(ext.GetRawPoints()[0].GetX(), 0.0);
    EXPECT_EQ(ext.GetRawPoints()[0].GetY(), 0.0);
}

/**
 * @tc.name: TouchPadTransformProcessorMock_FillPinchRawExt_04
 * @tc.desc: Missing device skips the fill without marking the extension
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TouchPadTransformProcessorMockTest, TouchPadTransformProcessorMock_FillPinchRawExt_04, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    int32_t deviceId = 2;
    TouchPadTransformProcessor processor(deviceId);
    processor.pointerEvent_ = PointerEvent::Create();
    ASSERT_TRUE(processor.pointerEvent_ != nullptr);

    libinput_event_gesture gestureevent {};
    libinput_event event {};
    NiceMock<LibinputInterfaceMock> libinputMock;
    EXPECT_CALL(libinputMock, GetDevice).WillRepeatedly(Return(nullptr));

    processor.FillPinchRawExt(&event, &gestureevent, 2);
    EXPECT_FALSE(processor.pointerEvent_->HasTouchpadRawExt());
}

} // namespace MMI
} // namespace OHOS