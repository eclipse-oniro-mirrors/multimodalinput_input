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

#include <cstdint>
#include <memory>
#include <vector>

#include <gtest/gtest.h>

#include "error_multimodal.h"
#include "input_windows_manager_mock.h"
#include "mmi_log.h"
#include "pixel_map.h"
// Private members are exposed through the -Dprivate=public -Dprotected=public
// cflags of the PointerDrawingManagerGpcTest target, defining a lowercase macro
// here would violate the UPPER_CASE macro naming rule.
#include "pointer_drawing_manager.h"
#include "global_priority_cursor_persistence.h"

#undef MMI_LOG_TAG
#define MMI_LOG_TAG "PointerDrawingManagerGpcTest"

namespace OHOS {
namespace MMI {
namespace {
using namespace testing;
using namespace testing::ext;

constexpr int32_t GPC_TEST_PID { 200 };
constexpr int32_t GPC_OTHER_PID { 300 };
constexpr int32_t GPC_ICON_SIZE { 64 };
constexpr int32_t GPC_FOCUS_X { 7 };
constexpr int32_t GPC_FOCUS_Y { 8 };
constexpr int32_t THIRD_PARTY_ICON_SIZE { 48 };
constexpr int32_t SECOND_THIRD_PARTY_ICON_SIZE { 32 };
constexpr int32_t SMALL_ICON_SIZE { 40 };
// The implementation limit of a custom cursor pixel map is 256.
constexpr int32_t OVERSIZED_ICON_SIZE { 300 };
constexpr int32_t SLOT_WIDTH { 48 };
constexpr int32_t SLOT_HEIGHT { 48 };
constexpr int32_t SLOT_FOCUS_X { 5 };
constexpr int32_t SLOT_FOCUS_Y { 6 };
constexpr int32_t SLOT_HOT_SPOT_X { 7 };
constexpr int32_t SLOT_HOT_SPOT_Y { 8 };
constexpr int32_t TEST_WINDOW_ID { 1 };
constexpr int32_t TEST_HOT_SPOT_X { 12 };
constexpr int32_t TEST_HOT_SPOT_Y { 13 };
constexpr int32_t DEFAULT_GPC_PID { -1 };
constexpr uint32_t PIXEL_COLOR { 0xFF };
constexpr int32_t NORMAL_STYLE_ID { 5 };
// System cursor size gears used to drive GetPointerSize() through the cached config.
constexpr int32_t SYSTEM_SIZE_DEFAULT { 1 };
constexpr int32_t SYSTEM_SIZE_LEVEL2 { 2 };
constexpr int32_t SYSTEM_SIZE_MAX { 7 };
constexpr int32_t TEST_USER_ID { 100 };
// A 200 px icon at gear 7 crosses the 256 px cap, so the axis is clamped to 256 / 200.
constexpr int32_t CLAMP_ICON_SIZE { 200 };
constexpr int32_t SA_ICON_SIZE { 40 };
// 1.22 * 64 -> 78, axis 78 / 64 = 1.21875: 64 -> 78, 7 -> 8, 8 -> 9.
constexpr int32_t GPC_SCALED_SIZE { 78 };
constexpr int32_t GPC_SCALED_HOT_SPOT_X { 8 };
constexpr int32_t GPC_SCALED_HOT_SPOT_Y { 9 };
// Clamped axis 1.28: 200 -> 256, 7 -> 8, 8 -> 10.
constexpr int32_t GPC_CLAMPED_SIZE { 256 };
constexpr int32_t GPC_CLAMPED_HOT_SPOT_X { 8 };
constexpr int32_t GPC_CLAMPED_HOT_SPOT_Y { 10 };
// 1.22 * 48 = 58.56 -> 58; 5 * (58 / 48) -> 6, 6 * (58 / 48) -> 7.
constexpr int32_t THIRD_SCALED_WIDTH { 58 };
constexpr int32_t THIRD_SCALED_HOT_SPOT_X { 6 };
constexpr int32_t THIRD_SCALED_HOT_SPOT_Y { 7 };

CustomCursor MakeGpcCursor(const std::shared_ptr<Media::PixelMap> &icon, int32_t focusX, int32_t focusY)
{
    CustomCursor cursor;
    cursor.pixelMap = static_cast<void *>(icon.get());
    cursor.focusX = focusX;
    cursor.focusY = focusY;
    return cursor;
}

std::shared_ptr<Media::PixelMap> CreateGpcPixelMap(int32_t width, int32_t height)
{
    if (width <= 0 || height <= 0) {
        return nullptr;
    }
    Media::InitializationOptions opts;
    opts.size.width = width;
    opts.size.height = height;
    opts.pixelFormat = Media::PixelFormat::BGRA_8888;
    opts.alphaType = Media::AlphaType::IMAGE_ALPHA_TYPE_OPAQUE;
    opts.scaleMode = Media::ScaleMode::FIT_TARGET_SIZE;
    const uint32_t colorLen = static_cast<uint32_t>(width * height);
    std::vector<uint32_t> colors(colorLen, PIXEL_COLOR);
    std::shared_ptr<Media::PixelMap> pixelMap = Media::PixelMap::Create(colors.data(), colorLen, opts);
    return pixelMap;
}
} // namespace

class PointerDrawingManagerGpcTest : public testing::Test {
public:
    static void SetUpTestCase(void) {}
    static void TearDownTestCase(void)
    {
        // Destroy the WIN_MGR_MOCK singleton while gmock internals are alive, otherwise the
        // exit-time leak check of gmock fails the test binary.
        InputWindowsManagerMock::ReleaseInstance();
    }
    void SetUp(void)
    {
        auto pointerEvent = PointerEvent::Create();
        if (pointerEvent != nullptr) {
            EXPECT_CALL(*WIN_MGR_MOCK, GetLastPointerEvent).WillRepeatedly(Return(pointerEvent));
        }
        EXPECT_CALL(*WIN_MGR_MOCK, FindDisplayUserId).WillRepeatedly(Return(TEST_USER_ID));
        ResetGpcState();
    }
    void TearDown(void)
    {
        ResetGpcState();
    }

    // Clears every GPC field of the shared CursorDrawingInformation singleton and removes the
    // persisted record, so each case starts from a well defined state.
    static void ResetGpcState()
    {
        GlobalPriorityCursorPersistence::Remove();
        auto &info = CursorDrawingInformation::GetInstance();
        info.globalPriorityIcon_ = nullptr;
        info.globalPriorityFocusX_ = 0;
        info.globalPriorityFocusY_ = 0;
        info.globalPriorityActive_ = false;
        info.customCursorIconBackup_ = nullptr;
        info.backupCursorWidth_ = 0;
        info.backupCursorHeight_ = 0;
        info.backupFocusX_ = 0;
        info.backupFocusY_ = 0;
        info.backupHotSpotX_ = 0;
        info.backupHotSpotY_ = 0;
        info.hasCustomCursorBackup_ = false;
        info.userIcon_ = nullptr;
        info.SetCustomCursorProperty(0, 0, 0, 0, 0, 0);
        info.pidInfos_.clear();
        info.hapPidInfos_.clear();
    }

    // Fills the GPC slot with a distinguishable icon, keeping the third-party slot untouched.
    static void PrepareGpcSlot(int32_t gpcSize)
    {
        auto &info = CursorDrawingInformation::GetInstance();
        auto gpcIcon = CreateGpcPixelMap(gpcSize, gpcSize);
        info.SetUserIconPixelMap(gpcIcon.get());
        info.SetCustomCursorProperty(gpcSize, gpcSize, GPC_FOCUS_X, GPC_FOCUS_Y, GPC_FOCUS_X, GPC_FOCUS_Y);
        info.SaveGlobalPriorityCursorInfo();
    }

    static void MakePointerInvisible(int32_t pid)
    {
        PidInfo info = { pid, false };
        CursorDrawingInformation::GetInstance().pidInfos_.push_back(info);
    }

    // Drives GetPointerSize() to the given system cursor size gear through the cached
    // config, which is the fallback used when the settings provider is unavailable.
    static void SetSystemPointerSize(PointerDrawingManager &mgr, int32_t size)
    {
        mgr.cachedPointerConfig_.size = size;
        mgr.cachedPointerConfig_.isValid = true;
    }
};

/**
 * @tc.name: PointerDrawingManagerGpcTest_Slot_SetCustomCursorProperty_001
 * @tc.desc: SetCustomCursorProperty stores every field, zero and negative values included
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_Slot_SetCustomCursorProperty_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    auto &info = CursorDrawingInformation::GetInstance();
    info.SetCustomCursorProperty(SLOT_WIDTH, SLOT_HEIGHT, SLOT_FOCUS_X, SLOT_FOCUS_Y,
        SLOT_HOT_SPOT_X, SLOT_HOT_SPOT_Y);
    EXPECT_EQ(info.GetCustomCursorWidth(), SLOT_WIDTH);
    EXPECT_EQ(info.GetCustomCursorHeight(), SLOT_HEIGHT);
    EXPECT_EQ(info.GetCustomCursorFocusX(), SLOT_FOCUS_X);
    EXPECT_EQ(info.GetCustomCursorFocusY(), SLOT_FOCUS_Y);
    EXPECT_EQ(info.GetCustomCursorHotSpotX(), SLOT_HOT_SPOT_X);
    EXPECT_EQ(info.GetCustomCursorHotSpotY(), SLOT_HOT_SPOT_Y);
    info.SetCustomCursorProperty(-1, -2, -3, -4, -5, -6);
    EXPECT_EQ(info.GetCustomCursorWidth(), -1);
    EXPECT_EQ(info.GetCustomCursorFocusX(), -3);
    EXPECT_EQ(info.GetCustomCursorHotSpotY(), -6);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_Slot_BackupCustomCursorState_001
 * @tc.desc: BackupCustomCursorState snapshots the slot including the icon
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_Slot_BackupCustomCursorState_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    auto &info = CursorDrawingInformation::GetInstance();
    auto icon = CreateGpcPixelMap(THIRD_PARTY_ICON_SIZE, THIRD_PARTY_ICON_SIZE);
    ASSERT_NE(icon, nullptr);
    info.SetUserIconPixelMap(icon.get());
    info.SetCustomCursorProperty(SLOT_WIDTH, SLOT_HEIGHT, SLOT_FOCUS_X, SLOT_FOCUS_Y,
        SLOT_HOT_SPOT_X, SLOT_HOT_SPOT_Y);
    info.BackupCustomCursorState();
    EXPECT_TRUE(info.hasCustomCursorBackup_);
    EXPECT_NE(info.customCursorIconBackup_, nullptr);
    EXPECT_EQ(info.customCursorIconBackup_->GetWidth(), THIRD_PARTY_ICON_SIZE);
    EXPECT_EQ(info.backupCursorWidth_, SLOT_WIDTH);
    EXPECT_EQ(info.backupCursorHeight_, SLOT_HEIGHT);
    EXPECT_EQ(info.backupFocusX_, SLOT_FOCUS_X);
    EXPECT_EQ(info.backupHotSpotX_, SLOT_HOT_SPOT_X);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_Slot_BackupCustomCursorState_002
 * @tc.desc: Backup with skipIfGpcActive is taken while GPC is inactive, a null icon is allowed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_Slot_BackupCustomCursorState_002, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    auto &info = CursorDrawingInformation::GetInstance();
    info.SetCustomCursorProperty(SLOT_WIDTH, SLOT_HEIGHT, SLOT_FOCUS_X, SLOT_FOCUS_Y,
        SLOT_HOT_SPOT_X, SLOT_HOT_SPOT_Y);
    info.BackupCustomCursorState(true);
    EXPECT_TRUE(info.hasCustomCursorBackup_);
    EXPECT_EQ(info.customCursorIconBackup_, nullptr);
    EXPECT_EQ(info.backupCursorWidth_, SLOT_WIDTH);
    EXPECT_EQ(info.backupFocusX_, SLOT_FOCUS_X);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_Slot_BackupCustomCursorState_003
 * @tc.desc: Backup with skipIfGpcActive is skipped while GPC is active
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_Slot_BackupCustomCursorState_003, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    auto &info = CursorDrawingInformation::GetInstance();
    PrepareGpcSlot(GPC_ICON_SIZE);
    info.SetCustomCursorProperty(SLOT_WIDTH, SLOT_HEIGHT, SLOT_FOCUS_X, SLOT_FOCUS_Y,
        SLOT_HOT_SPOT_X, SLOT_HOT_SPOT_Y);
    info.BackupCustomCursorState(true);
    EXPECT_FALSE(info.hasCustomCursorBackup_);
    EXPECT_EQ(info.customCursorIconBackup_, nullptr);
    EXPECT_EQ(info.backupCursorWidth_, 0);
    EXPECT_EQ(info.backupCursorHeight_, 0);
    EXPECT_EQ(info.backupFocusX_, 0);
    EXPECT_EQ(info.backupHotSpotY_, 0);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_Slot_RestoreCustomCursorState_001
 * @tc.desc: RestoreCustomCursorState recovers the backed up slot and consumes the backup
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_Slot_RestoreCustomCursorState_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    auto &info = CursorDrawingInformation::GetInstance();
    auto icon = CreateGpcPixelMap(THIRD_PARTY_ICON_SIZE, THIRD_PARTY_ICON_SIZE);
    ASSERT_NE(icon, nullptr);
    info.SetUserIconPixelMap(icon.get());
    info.SetCustomCursorProperty(SLOT_WIDTH, SLOT_HEIGHT, SLOT_FOCUS_X, SLOT_FOCUS_Y,
        SLOT_HOT_SPOT_X, SLOT_HOT_SPOT_Y);
    info.BackupCustomCursorState();
    info.SetCustomCursorProperty(GPC_ICON_SIZE, GPC_ICON_SIZE, GPC_FOCUS_X, GPC_FOCUS_Y,
        GPC_FOCUS_X, GPC_FOCUS_Y);
    CursorDrawingInformation::CustomCursorProp prop;
    info.RestoreCustomCursorState(prop);
    EXPECT_EQ(prop.width, SLOT_WIDTH);
    EXPECT_EQ(prop.height, SLOT_HEIGHT);
    EXPECT_EQ(prop.focusX, SLOT_FOCUS_X);
    EXPECT_EQ(prop.hotSpotX, SLOT_HOT_SPOT_X);
    EXPECT_EQ(info.GetCustomCursorWidth(), SLOT_WIDTH);
    EXPECT_EQ(info.GetCustomCursorFocusX(), SLOT_FOCUS_X);
    EXPECT_EQ(info.GetCustomCursorHotSpotX(), SLOT_HOT_SPOT_X);
    EXPECT_NE(info.GetUserIconPixelMap(), nullptr);
    EXPECT_EQ(info.GetUserIconPixelMap()->GetWidth(), THIRD_PARTY_ICON_SIZE);
    EXPECT_FALSE(info.hasCustomCursorBackup_);
    EXPECT_EQ(info.customCursorIconBackup_, nullptr);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_Slot_RestoreCustomCursorState_002
 * @tc.desc: Restore without a backup reports current slot values and keeps the icon
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_Slot_RestoreCustomCursorState_002, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    auto &info = CursorDrawingInformation::GetInstance();
    auto icon = CreateGpcPixelMap(SMALL_ICON_SIZE, SMALL_ICON_SIZE);
    ASSERT_NE(icon, nullptr);
    info.SetUserIconPixelMap(icon.get());
    info.SetCustomCursorProperty(SMALL_ICON_SIZE, SMALL_ICON_SIZE, SLOT_FOCUS_X, SLOT_FOCUS_Y,
        SLOT_HOT_SPOT_X, SLOT_HOT_SPOT_Y);
    EXPECT_FALSE(info.hasCustomCursorBackup_);
    CursorDrawingInformation::CustomCursorProp prop;
    info.RestoreCustomCursorState(prop);
    EXPECT_EQ(prop.width, SMALL_ICON_SIZE);
    EXPECT_EQ(prop.focusX, SLOT_FOCUS_X);
    EXPECT_EQ(info.GetCustomCursorWidth(), SMALL_ICON_SIZE);
    EXPECT_NE(info.GetUserIconPixelMap(), nullptr);
    EXPECT_EQ(info.GetUserIconPixelMap()->GetWidth(), SMALL_ICON_SIZE);
    EXPECT_FALSE(info.hasCustomCursorBackup_);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_Slot_SaveGlobalPriorityCursorInfo_001
 * @tc.desc: SaveGlobalPriorityCursorInfo copies the slot icon and focus into the GPC slot
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_Slot_SaveGlobalPriorityCursorInfo_001,
    TestSize.Level1)
{
    CALL_TEST_DEBUG;
    auto &info = CursorDrawingInformation::GetInstance();
    PrepareGpcSlot(GPC_ICON_SIZE);
    EXPECT_TRUE(info.globalPriorityActive_);
    EXPECT_NE(info.globalPriorityIcon_, nullptr);
    EXPECT_EQ(info.globalPriorityIcon_->GetWidth(), GPC_ICON_SIZE);
    EXPECT_EQ(info.globalPriorityFocusX_, GPC_FOCUS_X);
    info.SetCustomCursorProperty(GPC_ICON_SIZE, GPC_ICON_SIZE, SLOT_FOCUS_X, SLOT_FOCUS_Y,
        SLOT_HOT_SPOT_X, SLOT_HOT_SPOT_Y);
    info.SaveGlobalPriorityCursorInfo();
    EXPECT_EQ(info.globalPriorityFocusX_, SLOT_FOCUS_X);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_Slot_ClearGlobalPriorityCursorInfo_001
 * @tc.desc: ClearGlobalPriorityCursorInfo drops the GPC icon and deactivates the GPC slot
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_Slot_ClearGlobalPriorityCursorInfo_001,
    TestSize.Level1)
{
    CALL_TEST_DEBUG;
    auto &info = CursorDrawingInformation::GetInstance();
    PrepareGpcSlot(GPC_ICON_SIZE);
    EXPECT_TRUE(info.globalPriorityActive_);
    info.ClearGlobalPriorityCursorInfo();
    EXPECT_FALSE(info.globalPriorityActive_);
    EXPECT_EQ(info.globalPriorityIcon_, nullptr);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_Slot_ReapplyGlobalPriorityCursorIfActive_001
 * @tc.desc: Reapply does nothing when the GPC slot is inactive or its icon is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_Slot_ReapplyGlobalPriorityCursorIfActive_001,
    TestSize.Level1)
{
    CALL_TEST_DEBUG;
    auto &info = CursorDrawingInformation::GetInstance();
    auto icon = CreateGpcPixelMap(THIRD_PARTY_ICON_SIZE, THIRD_PARTY_ICON_SIZE);
    ASSERT_NE(icon, nullptr);
    info.SetUserIconPixelMap(icon.get());
    info.SetCustomCursorProperty(SLOT_WIDTH, SLOT_HEIGHT, SLOT_FOCUS_X, SLOT_FOCUS_Y,
        SLOT_HOT_SPOT_X, SLOT_HOT_SPOT_Y);
    info.ReapplyGlobalPriorityCursorIfActive();
    EXPECT_EQ(info.GetCustomCursorWidth(), SLOT_WIDTH);
    EXPECT_EQ(info.GetCustomCursorFocusX(), SLOT_FOCUS_X);
    EXPECT_EQ(info.GetUserIconPixelMap()->GetWidth(), THIRD_PARTY_ICON_SIZE);
    EXPECT_FALSE(info.hasCustomCursorBackup_);
    info.globalPriorityActive_ = true;
    info.globalPriorityIcon_ = nullptr;
    info.ReapplyGlobalPriorityCursorIfActive();
    EXPECT_EQ(info.GetCustomCursorWidth(), SLOT_WIDTH);
    EXPECT_EQ(info.GetCustomCursorFocusX(), SLOT_FOCUS_X);
    EXPECT_EQ(info.GetCustomCursorHotSpotX(), SLOT_HOT_SPOT_X);
    EXPECT_FALSE(info.hasCustomCursorBackup_);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_Slot_ReapplyGlobalPriorityCursorIfActive_002
 * @tc.desc: Reapply restores the GPC icon into the slot and backs the third-party slot up
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_Slot_ReapplyGlobalPriorityCursorIfActive_002,
    TestSize.Level1)
{
    CALL_TEST_DEBUG;
    auto &info = CursorDrawingInformation::GetInstance();
    PrepareGpcSlot(GPC_ICON_SIZE);
    auto thirdIcon = CreateGpcPixelMap(THIRD_PARTY_ICON_SIZE, THIRD_PARTY_ICON_SIZE);
    ASSERT_NE(thirdIcon, nullptr);
    info.SetUserIconPixelMap(thirdIcon.get());
    info.SetCustomCursorProperty(THIRD_PARTY_ICON_SIZE, THIRD_PARTY_ICON_SIZE, SLOT_FOCUS_X,
        SLOT_FOCUS_Y, SLOT_HOT_SPOT_X, SLOT_HOT_SPOT_Y);
    info.ReapplyGlobalPriorityCursorIfActive();
    EXPECT_NE(info.GetUserIconPixelMap(), nullptr);
    EXPECT_EQ(info.GetUserIconPixelMap()->GetWidth(), GPC_ICON_SIZE);
    EXPECT_EQ(info.GetCustomCursorWidth(), GPC_ICON_SIZE);
    EXPECT_EQ(info.GetCustomCursorFocusX(), GPC_FOCUS_X);
    EXPECT_EQ(info.GetCustomCursorHotSpotX(), GPC_FOCUS_X);
    EXPECT_TRUE(info.hasCustomCursorBackup_);
    EXPECT_EQ(info.backupCursorWidth_, THIRD_PARTY_ICON_SIZE);
    EXPECT_EQ(info.backupFocusX_, SLOT_FOCUS_X);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_Slot_SaveHotSpotToBackupIfGpcActive_001
 * @tc.desc: Hot spot saving is rejected while inactive and written to the backup while active
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_Slot_SaveHotSpotToBackupIfGpcActive_001,
    TestSize.Level1)
{
    CALL_TEST_DEBUG;
    auto &info = CursorDrawingInformation::GetInstance();
    EXPECT_FALSE(info.SaveHotSpotToBackupIfGpcActive(TEST_HOT_SPOT_X, TEST_HOT_SPOT_Y));
    EXPECT_EQ(info.backupHotSpotX_, 0);
    EXPECT_EQ(info.backupHotSpotY_, 0);
    EXPECT_EQ(info.backupFocusX_, 0);
    EXPECT_EQ(info.backupFocusY_, 0);
    PrepareGpcSlot(GPC_ICON_SIZE);
    EXPECT_TRUE(info.SaveHotSpotToBackupIfGpcActive(TEST_HOT_SPOT_X, TEST_HOT_SPOT_Y));
    EXPECT_EQ(info.backupHotSpotX_, TEST_HOT_SPOT_X);
    EXPECT_EQ(info.backupHotSpotY_, TEST_HOT_SPOT_Y);
    EXPECT_EQ(info.backupFocusX_, TEST_HOT_SPOT_X);
    EXPECT_EQ(info.backupFocusY_, TEST_HOT_SPOT_Y);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_SetGlobalPriorityCursor_001
 * @tc.desc: SetGlobalPriorityCursor rejects a cursor without a pixel map
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_SetGlobalPriorityCursor_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    CustomCursor cursor;
    EXPECT_EQ(pointerDrawingManager.SetGlobalPriorityCursor(cursor, GPC_TEST_PID), RET_ERR);
    EXPECT_FALSE(pointerDrawingManager.HasGlobalPriorityCursor());
    EXPECT_FALSE(CursorDrawingInformation::GetInstance().globalPriorityActive_);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_SetGlobalPriorityCursor_002
 * @tc.desc: SetGlobalPriorityCursor activates the GPC and occupies the icon slot
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_SetGlobalPriorityCursor_002, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    auto icon = CreateGpcPixelMap(GPC_ICON_SIZE, GPC_ICON_SIZE);
    ASSERT_NE(icon, nullptr);
    CustomCursor cursor = MakeGpcCursor(icon, GPC_FOCUS_X, GPC_FOCUS_Y);
    EXPECT_EQ(pointerDrawingManager.SetGlobalPriorityCursor(cursor, GPC_TEST_PID), RET_OK);
    EXPECT_TRUE(pointerDrawingManager.HasGlobalPriorityCursor());
    EXPECT_EQ(pointerDrawingManager.GetGlobalPriorityCursor().pid, GPC_TEST_PID);
    auto &info = CursorDrawingInformation::GetInstance();
    EXPECT_TRUE(info.globalPriorityActive_);
    EXPECT_NE(info.globalPriorityIcon_, nullptr);
    EXPECT_EQ(info.globalPriorityIcon_->GetWidth(), GPC_ICON_SIZE);
    EXPECT_EQ(info.GetCustomCursorWidth(), GPC_ICON_SIZE);
    EXPECT_EQ(info.GetCustomCursorFocusX(), GPC_FOCUS_X);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_SetGlobalPriorityCursor_003
 * @tc.desc: SetGlobalPriorityCursor rejects an invalid focus and an oversized pixel map
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_SetGlobalPriorityCursor_003, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    auto icon = CreateGpcPixelMap(SMALL_ICON_SIZE, SMALL_ICON_SIZE);
    ASSERT_NE(icon, nullptr);
    EXPECT_EQ(pointerDrawingManager.SetGlobalPriorityCursor(
        MakeGpcCursor(icon, OVERSIZED_ICON_SIZE, GPC_FOCUS_Y), GPC_TEST_PID), RET_ERR);
    EXPECT_FALSE(pointerDrawingManager.HasGlobalPriorityCursor());
    EXPECT_FALSE(CursorDrawingInformation::GetInstance().globalPriorityActive_);
    auto bigIcon = CreateGpcPixelMap(OVERSIZED_ICON_SIZE, OVERSIZED_ICON_SIZE);
    ASSERT_NE(bigIcon, nullptr);
    EXPECT_EQ(pointerDrawingManager.SetGlobalPriorityCursor(
        MakeGpcCursor(bigIcon, GPC_FOCUS_X, GPC_FOCUS_Y), GPC_TEST_PID), RET_ERR);
    EXPECT_FALSE(pointerDrawingManager.HasGlobalPriorityCursor());
    EXPECT_FALSE(CursorDrawingInformation::GetInstance().globalPriorityActive_);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_SetGlobalPriorityCursor_004
 * @tc.desc: Setting again while active replaces the GPC without a second backup
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_SetGlobalPriorityCursor_004, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    auto firstIcon = CreateGpcPixelMap(GPC_ICON_SIZE, GPC_ICON_SIZE);
    ASSERT_NE(firstIcon, nullptr);
    EXPECT_EQ(pointerDrawingManager.SetGlobalPriorityCursor(
        MakeGpcCursor(firstIcon, GPC_FOCUS_X, GPC_FOCUS_Y), GPC_TEST_PID), RET_OK);
    auto &info = CursorDrawingInformation::GetInstance();
    EXPECT_TRUE(info.hasCustomCursorBackup_);
    int32_t backupWidthBefore = info.backupCursorWidth_;
    auto secondIcon = CreateGpcPixelMap(THIRD_PARTY_ICON_SIZE, THIRD_PARTY_ICON_SIZE);
    ASSERT_NE(secondIcon, nullptr);
    EXPECT_EQ(pointerDrawingManager.SetGlobalPriorityCursor(
        MakeGpcCursor(secondIcon, SLOT_FOCUS_X, SLOT_FOCUS_Y), GPC_OTHER_PID), RET_OK);
    EXPECT_EQ(pointerDrawingManager.GetGlobalPriorityCursor().pid, GPC_OTHER_PID);
    EXPECT_TRUE(info.globalPriorityActive_);
    EXPECT_EQ(info.globalPriorityIcon_->GetWidth(), THIRD_PARTY_ICON_SIZE);
    // The second backup attempt is skipped, the first backup stays in place.
    EXPECT_EQ(info.backupCursorWidth_, backupWidthBefore);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_UnsetGlobalPriorityCursor_001
 * @tc.desc: Unset succeeds directly without a GPC and is denied for a foreign pid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_UnsetGlobalPriorityCursor_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    EXPECT_EQ(pointerDrawingManager.UnsetGlobalPriorityCursor(GPC_TEST_PID), RET_OK);
    auto icon = CreateGpcPixelMap(GPC_ICON_SIZE, GPC_ICON_SIZE);
    ASSERT_NE(icon, nullptr);
    EXPECT_EQ(pointerDrawingManager.SetGlobalPriorityCursor(
        MakeGpcCursor(icon, GPC_FOCUS_X, GPC_FOCUS_Y), GPC_TEST_PID), RET_OK);
    EXPECT_EQ(pointerDrawingManager.UnsetGlobalPriorityCursor(GPC_OTHER_PID), ERROR_NO_PERMISSION);
    EXPECT_TRUE(pointerDrawingManager.HasGlobalPriorityCursor());
    EXPECT_TRUE(CursorDrawingInformation::GetInstance().globalPriorityActive_);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_UnsetGlobalPriorityCursor_002
 * @tc.desc: Unset by the owner clears the GPC state and the GPC slot
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_UnsetGlobalPriorityCursor_002, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    auto icon = CreateGpcPixelMap(GPC_ICON_SIZE, GPC_ICON_SIZE);
    ASSERT_NE(icon, nullptr);
    EXPECT_EQ(pointerDrawingManager.SetGlobalPriorityCursor(
        MakeGpcCursor(icon, GPC_FOCUS_X, GPC_FOCUS_Y), GPC_TEST_PID), RET_OK);
    EXPECT_EQ(pointerDrawingManager.UnsetGlobalPriorityCursor(GPC_TEST_PID), RET_OK);
    EXPECT_FALSE(pointerDrawingManager.HasGlobalPriorityCursor());
    EXPECT_EQ(pointerDrawingManager.GetGlobalPriorityCursor().pid, DEFAULT_GPC_PID);
    auto &info = CursorDrawingInformation::GetInstance();
    EXPECT_FALSE(info.globalPriorityActive_);
    EXPECT_EQ(info.globalPriorityIcon_, nullptr);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_HasAndGetGlobalPriorityCursor_001
 * @tc.desc: Has/GetGlobalPriorityCursor follow the set and unset lifecycle
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_HasAndGetGlobalPriorityCursor_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    EXPECT_FALSE(pointerDrawingManager.HasGlobalPriorityCursor());
    EXPECT_EQ(pointerDrawingManager.GetGlobalPriorityCursor().pid, DEFAULT_GPC_PID);
    auto icon = CreateGpcPixelMap(GPC_ICON_SIZE, GPC_ICON_SIZE);
    ASSERT_NE(icon, nullptr);
    CustomCursor cursor = MakeGpcCursor(icon, GPC_FOCUS_X, GPC_FOCUS_Y);
    ASSERT_EQ(pointerDrawingManager.SetGlobalPriorityCursor(cursor, GPC_TEST_PID), RET_OK);
    GlobalPriorityCursor globalCursor = pointerDrawingManager.GetGlobalPriorityCursor();
    EXPECT_EQ(globalCursor.pid, GPC_TEST_PID);
    EXPECT_EQ(globalCursor.cursor.focusX, GPC_FOCUS_X);
    ASSERT_EQ(pointerDrawingManager.UnsetGlobalPriorityCursor(GPC_TEST_PID), RET_OK);
    EXPECT_FALSE(pointerDrawingManager.HasGlobalPriorityCursor());
    EXPECT_EQ(pointerDrawingManager.GetGlobalPriorityCursor().pid, DEFAULT_GPC_PID);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_RestoreOnServiceStart_001
 * @tc.desc: RestoreOnServiceStart without a persisted record is a repeatable no-op
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_RestoreOnServiceStart_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    EXPECT_EQ(pointerDrawingManager.RestoreOnServiceStart(), RET_OK);
    EXPECT_EQ(pointerDrawingManager.RestoreOnServiceStart(), RET_OK);
    EXPECT_FALSE(pointerDrawingManager.HasGlobalPriorityCursor());
    EXPECT_EQ(pointerDrawingManager.GetGlobalPriorityCursor().pid, DEFAULT_GPC_PID);
    EXPECT_FALSE(CursorDrawingInformation::GetInstance().globalPriorityActive_);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_SlotIsolation_001
 * @tc.desc: Third-party cursor and GPC do not leak into each other's slot
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_SlotIsolation_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    auto &info = CursorDrawingInformation::GetInstance();
    auto thirdIcon = CreateGpcPixelMap(THIRD_PARTY_ICON_SIZE, THIRD_PARTY_ICON_SIZE);
    ASSERT_NE(thirdIcon, nullptr);
    ASSERT_EQ(pointerDrawingManager.UpdateCursorProperty(
        MakeGpcCursor(thirdIcon, SLOT_FOCUS_X, SLOT_FOCUS_Y)), RET_OK);
    EXPECT_EQ(info.GetUserIconPixelMap()->GetWidth(), THIRD_PARTY_ICON_SIZE);
    auto gpcIcon = CreateGpcPixelMap(GPC_ICON_SIZE, GPC_ICON_SIZE);
    ASSERT_NE(gpcIcon, nullptr);
    ASSERT_EQ(pointerDrawingManager.SetGlobalPriorityCursor(
        MakeGpcCursor(gpcIcon, GPC_FOCUS_X, GPC_FOCUS_Y), GPC_TEST_PID), RET_OK);
    EXPECT_EQ(info.GetUserIconPixelMap()->GetWidth(), GPC_ICON_SIZE);
    auto secondThirdIcon = CreateGpcPixelMap(SECOND_THIRD_PARTY_ICON_SIZE, SECOND_THIRD_PARTY_ICON_SIZE);
    ASSERT_NE(secondThirdIcon, nullptr);
    // A third-party cursor update during an active GPC must not change the displayed icon.
    ASSERT_EQ(pointerDrawingManager.UpdateCursorProperty(
        MakeGpcCursor(secondThirdIcon, 1, 2)), RET_OK);
    EXPECT_EQ(info.GetUserIconPixelMap()->GetWidth(), GPC_ICON_SIZE);
    EXPECT_EQ(info.GetCustomCursorWidth(), GPC_ICON_SIZE);
    EXPECT_TRUE(info.hasCustomCursorBackup_);
    EXPECT_EQ(info.backupCursorWidth_, SECOND_THIRD_PARTY_ICON_SIZE);
    // Unsetting the GPC restores the third-party cursor which was set last.
    ASSERT_EQ(pointerDrawingManager.UnsetGlobalPriorityCursor(GPC_TEST_PID), RET_OK);
    EXPECT_EQ(info.GetUserIconPixelMap()->GetWidth(), SECOND_THIRD_PARTY_ICON_SIZE);
    EXPECT_EQ(info.GetCustomCursorWidth(), SECOND_THIRD_PARTY_ICON_SIZE);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_SetCustomCursorDuringGpc_001
 * @tc.desc: SetCustomCursor during an active GPC keeps the GPC icon displayed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_SetCustomCursorDuringGpc_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    auto &info = CursorDrawingInformation::GetInstance();
    auto gpcIcon = CreateGpcPixelMap(GPC_ICON_SIZE, GPC_ICON_SIZE);
    ASSERT_NE(gpcIcon, nullptr);
    ASSERT_EQ(pointerDrawingManager.SetGlobalPriorityCursor(
        MakeGpcCursor(gpcIcon, GPC_FOCUS_X, GPC_FOCUS_Y), GPC_TEST_PID), RET_OK);
    auto thirdIcon = CreateGpcPixelMap(THIRD_PARTY_ICON_SIZE, THIRD_PARTY_ICON_SIZE);
    ASSERT_NE(thirdIcon, nullptr);
    CustomCursor cursor = MakeGpcCursor(thirdIcon, SLOT_FOCUS_X, SLOT_FOCUS_Y);
    CursorOptions options;
    int32_t ret = pointerDrawingManager.SetCustomCursor(GPC_TEST_PID, TEST_WINDOW_ID, cursor,
        options, nullptr);
    EXPECT_NE(ret, RET_ERR);
    // The shared slot still shows the GPC icon, the third-party icon only reaches the backup.
    EXPECT_EQ(info.GetUserIconPixelMap()->GetWidth(), GPC_ICON_SIZE);
    EXPECT_TRUE(info.hasCustomCursorBackup_);
    EXPECT_EQ(info.backupCursorWidth_, THIRD_PARTY_ICON_SIZE);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_SetMouseHotSpotDuringGpc_001
 * @tc.desc: SetMouseHotSpot during an active GPC only updates the backup slot
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_SetMouseHotSpotDuringGpc_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    auto &info = CursorDrawingInformation::GetInstance();
    auto gpcIcon = CreateGpcPixelMap(GPC_ICON_SIZE, GPC_ICON_SIZE);
    ASSERT_NE(gpcIcon, nullptr);
    ASSERT_EQ(pointerDrawingManager.SetGlobalPriorityCursor(
        MakeGpcCursor(gpcIcon, GPC_FOCUS_X, GPC_FOCUS_Y), GPC_TEST_PID), RET_OK);
    EXPECT_CALL(*WIN_MGR_MOCK, CheckWindowIdPermissionByPid).WillRepeatedly(Return(RET_OK));
    PointerStyle pointerStyle;
    pointerStyle.id = MOUSE_ICON::DEVELOPER_DEFINED_ICON;
    EXPECT_CALL(*WIN_MGR_MOCK, GetPointerStyle).WillRepeatedly(
        DoAll(SetArgReferee<2>(pointerStyle), Return(RET_OK)));
    EXPECT_EQ(pointerDrawingManager.SetMouseHotSpot(GPC_TEST_PID, TEST_WINDOW_ID,
        TEST_HOT_SPOT_X, TEST_HOT_SPOT_Y), RET_OK);
    // The GPC rendering properties stay untouched.
    EXPECT_EQ(info.GetCustomCursorHotSpotX(), GPC_FOCUS_X);
    EXPECT_EQ(info.GetCustomCursorHotSpotY(), GPC_FOCUS_Y);
    EXPECT_EQ(info.GetCustomCursorFocusX(), GPC_FOCUS_X);
    // The new hot spot is stored in the backup instead.
    EXPECT_EQ(info.backupHotSpotX_, TEST_HOT_SPOT_X);
    EXPECT_EQ(info.backupHotSpotY_, TEST_HOT_SPOT_Y);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_SetMouseHotSpotNormal_001
 * @tc.desc: SetMouseHotSpot without a GPC updates the visible slot properties
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_SetMouseHotSpotNormal_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    auto &info = CursorDrawingInformation::GetInstance();
    auto thirdIcon = CreateGpcPixelMap(THIRD_PARTY_ICON_SIZE, THIRD_PARTY_ICON_SIZE);
    ASSERT_NE(thirdIcon, nullptr);
    ASSERT_EQ(pointerDrawingManager.UpdateCursorProperty(
        MakeGpcCursor(thirdIcon, SLOT_FOCUS_X, SLOT_FOCUS_Y)), RET_OK);
    EXPECT_CALL(*WIN_MGR_MOCK, CheckWindowIdPermissionByPid).WillRepeatedly(Return(RET_OK));
    PointerStyle pointerStyle;
    pointerStyle.id = MOUSE_ICON::DEVELOPER_DEFINED_ICON;
    EXPECT_CALL(*WIN_MGR_MOCK, GetPointerStyle).WillRepeatedly(
        DoAll(SetArgReferee<2>(pointerStyle), Return(RET_OK)));
    EXPECT_EQ(pointerDrawingManager.SetMouseHotSpot(GPC_TEST_PID, TEST_WINDOW_ID,
        TEST_HOT_SPOT_X, TEST_HOT_SPOT_Y), RET_OK);
    EXPECT_EQ(info.GetCustomCursorFocusX(), TEST_HOT_SPOT_X);
    EXPECT_EQ(info.GetCustomCursorFocusY(), TEST_HOT_SPOT_Y);
    EXPECT_EQ(info.GetCustomCursorHotSpotX(), TEST_HOT_SPOT_X);
    EXPECT_EQ(info.GetCustomCursorHotSpotY(), TEST_HOT_SPOT_Y);
    EXPECT_EQ(info.backupHotSpotX_, 0);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_SetMouseHotSpotInvalid_001
 * @tc.desc: SetMouseHotSpot rejects an invalid pid, window id and hot spot
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_SetMouseHotSpotInvalid_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    EXPECT_EQ(pointerDrawingManager.SetMouseHotSpot(-1, TEST_WINDOW_ID,
        TEST_HOT_SPOT_X, TEST_HOT_SPOT_Y), RET_ERR);
    EXPECT_EQ(pointerDrawingManager.SetMouseHotSpot(GPC_TEST_PID, -1,
        TEST_HOT_SPOT_X, TEST_HOT_SPOT_Y), RET_ERR);
    EXPECT_EQ(pointerDrawingManager.SetMouseHotSpot(GPC_TEST_PID, TEST_WINDOW_ID,
        -TEST_HOT_SPOT_X, -TEST_HOT_SPOT_Y), RET_ERR);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_PrepareDrawStyle_001
 * @tc.desc: PrepareDrawStyle forces the developer defined icon while GPC is active
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_PrepareDrawStyle_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    pointerDrawingManager.hasGlobalPriorityCursor_ = true;
    PointerStyle pointerStyle;
    pointerStyle.id = NORMAL_STYLE_ID;
    int32_t physicalX = 100;
    int32_t physicalY = 100;
    PointerStyle drawStyle = pointerDrawingManager.PrepareDrawStyle(1, physicalX, physicalY,
        DIRECTION0, pointerStyle);
    EXPECT_EQ(drawStyle.id, MOUSE_ICON::DEVELOPER_DEFINED_ICON);
    EXPECT_EQ(pointerDrawingManager.currentMouseStyle_.id, MOUSE_ICON::DEVELOPER_DEFINED_ICON);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_PrepareDrawStyle_002
 * @tc.desc: PrepareDrawStyle keeps the window style while the pointer is invisible
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_PrepareDrawStyle_002, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    pointerDrawingManager.hasGlobalPriorityCursor_ = true;
    MakePointerInvisible(GPC_TEST_PID);
    PointerStyle pointerStyle;
    pointerStyle.id = NORMAL_STYLE_ID;
    int32_t physicalX = 100;
    int32_t physicalY = 100;
    PointerStyle drawStyle = pointerDrawingManager.PrepareDrawStyle(1, physicalX, physicalY,
        DIRECTION0, pointerStyle);
    EXPECT_EQ(drawStyle.id, NORMAL_STYLE_ID);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_PrepareDrawStyle_003
 * @tc.desc: PrepareDrawStyle keeps the window style when GPC is inactive
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_PrepareDrawStyle_003, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    PointerStyle pointerStyle;
    pointerStyle.id = NORMAL_STYLE_ID;
    int32_t physicalX = 100;
    int32_t physicalY = 100;
    PointerStyle drawStyle = pointerDrawingManager.PrepareDrawStyle(1, physicalX, physicalY,
        DIRECTION0, pointerStyle);
    EXPECT_EQ(drawStyle.id, NORMAL_STYLE_ID);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_DrawPointerStyle_001
 * @tc.desc: DrawPointerStyle with an active GPC draws the GPC icon
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_DrawPointerStyle_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    pointerDrawingManager.hasGlobalPriorityCursor_ = true;
    PointerStyle pointerStyle;
    pointerStyle.id = NORMAL_STYLE_ID;
    ASSERT_NO_FATAL_FAILURE(pointerDrawingManager.DrawPointerStyle(pointerStyle));
    pointerDrawingManager.hasDisplay_ = true;
    pointerDrawingManager.hasPointerDevice_ = true;
    pointerDrawingManager.lastPhysicalX_ = 2;
    pointerDrawingManager.lastPhysicalY_ = 2;
    ASSERT_NO_FATAL_FAILURE(pointerDrawingManager.DrawPointerStyle(pointerStyle));
    EXPECT_EQ(pointerDrawingManager.currentMouseStyle_.id, MOUSE_ICON::DEVELOPER_DEFINED_ICON);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_DrawPointerStyle_002
 * @tc.desc: DrawPointerStyle keeps the window style when GPC is inactive
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_DrawPointerStyle_002, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    pointerDrawingManager.hasDisplay_ = true;
    pointerDrawingManager.hasPointerDevice_ = true;
    pointerDrawingManager.lastPhysicalX_ = 2;
    pointerDrawingManager.lastPhysicalY_ = 2;
    PointerStyle pointerStyle;
    pointerStyle.id = NORMAL_STYLE_ID;
    ASSERT_NO_FATAL_FAILURE(pointerDrawingManager.DrawPointerStyle(pointerStyle));
    EXPECT_EQ(pointerDrawingManager.currentMouseStyle_.id, NORMAL_STYLE_ID);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_DrawManager_001
 * @tc.desc: DrawManager selects the GPC style for the redraw path while GPC is active
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_DrawManager_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    pointerDrawingManager.hasDisplay_ = true;
    pointerDrawingManager.hasPointerDevice_ = true;
    pointerDrawingManager.hasGlobalPriorityCursor_ = true;
    PointerStyle pointerStyle;
    pointerStyle.id = NORMAL_STYLE_ID;
    EXPECT_CALL(*WIN_MGR_MOCK, GetPointerStyle).WillRepeatedly(
        DoAll(SetArgReferee<2>(pointerStyle), Return(RET_OK)));
    ASSERT_NO_FATAL_FAILURE(pointerDrawingManager.DrawManager());
    EXPECT_EQ(pointerDrawingManager.lastDrawPointerStyle_.id, MOUSE_ICON::DEVELOPER_DEFINED_ICON);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_DrawManager_002
 * @tc.desc: DrawManager keeps the focus window style when GPC is inactive
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_DrawManager_002, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    pointerDrawingManager.hasDisplay_ = true;
    pointerDrawingManager.hasPointerDevice_ = true;
    PointerStyle pointerStyle;
    pointerStyle.id = NORMAL_STYLE_ID;
    EXPECT_CALL(*WIN_MGR_MOCK, GetPointerStyle).WillRepeatedly(
        DoAll(SetArgReferee<2>(pointerStyle), Return(RET_OK)));
    ASSERT_NO_FATAL_FAILURE(pointerDrawingManager.DrawManager());
    EXPECT_EQ(pointerDrawingManager.lastDrawPointerStyle_.id, NORMAL_STYLE_ID);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_Component_GpcWrappers_001
 * @tc.desc: CursorDrawingComponent rejects the GPC requests without a pointer instance
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_Component_GpcWrappers_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    CursorDrawingComponent component;
    component.isLoaded_ = 1;
    component.soHandle_ = reinterpret_cast<void *>(1);
    component.pointerInstance_ = nullptr;
    CustomCursor cursor;
    EXPECT_EQ(component.SetGlobalPriorityCursor(cursor, GPC_TEST_PID), RET_ERR);
    EXPECT_EQ(component.UnsetGlobalPriorityCursor(GPC_TEST_PID), RET_ERR);
    EXPECT_EQ(component.RestoreOnServiceStart(), RET_ERR);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_Component_GpcQueries_001
 * @tc.desc: CursorDrawingComponent reports no GPC without a pointer instance
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_Component_GpcQueries_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    CursorDrawingComponent component;
    component.isLoaded_ = 1;
    component.soHandle_ = reinterpret_cast<void *>(1);
    component.pointerInstance_ = nullptr;
    EXPECT_FALSE(component.HasGlobalPriorityCursor());
    GlobalPriorityCursor globalCursor = component.GetGlobalPriorityCursor();
    EXPECT_EQ(globalCursor.pid, DEFAULT_GPC_PID);
    EXPECT_EQ(globalCursor.cursor.pixelMap, nullptr);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_Component_OnSessionLost_001
 * @tc.desc: OnSessionLost is harmless without a loaded adapter and with a clean GPC state
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest, PointerDrawingManagerGpcTest_Component_OnSessionLost_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    CursorDrawingComponent component;
    component.isLoaded_ = 1;
    component.soHandle_ = reinterpret_cast<void *>(1);
    component.pointerInstance_ = nullptr;
    ASSERT_NO_FATAL_FAILURE(component.OnSessionLost(GPC_TEST_PID));
    component.isLoaded_ = 0;
    component.soHandle_ = nullptr;
    ASSERT_NO_FATAL_FAILURE(component.OnSessionLost(GPC_TEST_PID));
    EXPECT_FALSE(CursorDrawingInformation::GetInstance().globalPriorityActive_);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_GetUserIconCopy_GpcFollowsSystemSize_001
 * @tc.desc: While the GPC is active its icon follows the system cursor size on its own
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest,
    PointerDrawingManagerGpcTest_GetUserIconCopy_GpcFollowsSystemSize_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    SetSystemPointerSize(pointerDrawingManager, SYSTEM_SIZE_LEVEL2);
    auto gpcIcon = CreateGpcPixelMap(GPC_ICON_SIZE, GPC_ICON_SIZE);
    ASSERT_NE(gpcIcon, nullptr);
    ASSERT_EQ(pointerDrawingManager.SetGlobalPriorityCursor(
        MakeGpcCursor(gpcIcon, GPC_FOCUS_X, GPC_FOCUS_Y), GPC_TEST_PID), RET_OK);
    auto iconCopy = pointerDrawingManager.GetUserIconCopy();
    ASSERT_NE(iconCopy, nullptr);
    // 1.22 * 64 -> 78, axis 78 / 64 = 1.21875, 64 * 1.21875 = 78.
    EXPECT_EQ(iconCopy->GetWidth(), GPC_SCALED_SIZE);
    EXPECT_EQ(pointerDrawingManager.cursorWidth_, GPC_SCALED_SIZE);
    EXPECT_EQ(pointerDrawingManager.cursorHeight_, GPC_SCALED_SIZE);
    // The hot spot is derived from the GPC's own focus: 7 * 1.21875 -> 8, 8 * 1.21875 -> 9.
    EXPECT_EQ(pointerDrawingManager.userIconHotSpotX_, GPC_SCALED_HOT_SPOT_X);
    EXPECT_EQ(pointerDrawingManager.userIconHotSpotY_, GPC_SCALED_HOT_SPOT_Y);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_GetUserIconCopy_GpcSystemSizeDefault_001
 * @tc.desc: The GPC keeps its natural size and focus at the default system cursor size
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest,
    PointerDrawingManagerGpcTest_GetUserIconCopy_GpcSystemSizeDefault_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    SetSystemPointerSize(pointerDrawingManager, SYSTEM_SIZE_DEFAULT);
    auto gpcIcon = CreateGpcPixelMap(GPC_ICON_SIZE, GPC_ICON_SIZE);
    ASSERT_NE(gpcIcon, nullptr);
    ASSERT_EQ(pointerDrawingManager.SetGlobalPriorityCursor(
        MakeGpcCursor(gpcIcon, GPC_FOCUS_X, GPC_FOCUS_Y), GPC_TEST_PID), RET_OK);
    auto iconCopy = pointerDrawingManager.GetUserIconCopy();
    ASSERT_NE(iconCopy, nullptr);
    EXPECT_EQ(iconCopy->GetWidth(), GPC_ICON_SIZE);
    EXPECT_EQ(pointerDrawingManager.cursorWidth_, GPC_ICON_SIZE);
    EXPECT_EQ(pointerDrawingManager.cursorHeight_, GPC_ICON_SIZE);
    EXPECT_EQ(pointerDrawingManager.userIconHotSpotX_, GPC_FOCUS_X);
    EXPECT_EQ(pointerDrawingManager.userIconHotSpotY_, GPC_FOCUS_Y);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_GetUserIconCopy_ThirdPartyFollowSystemNotAffectGpc_001
 * @tc.desc: A third-party cursor selecting follow-system-size never grows the active GPC
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest,
    PointerDrawingManagerGpcTest_GetUserIconCopy_ThirdPartyFollowSystemNotAffectGpc_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    SetSystemPointerSize(pointerDrawingManager, SYSTEM_SIZE_LEVEL2);
    auto gpcIcon = CreateGpcPixelMap(GPC_ICON_SIZE, GPC_ICON_SIZE);
    ASSERT_NE(gpcIcon, nullptr);
    ASSERT_EQ(pointerDrawingManager.SetGlobalPriorityCursor(
        MakeGpcCursor(gpcIcon, GPC_FOCUS_X, GPC_FOCUS_Y), GPC_TEST_PID), RET_OK);
    auto baseline = pointerDrawingManager.GetUserIconCopy();
    ASSERT_NE(baseline, nullptr);
    EXPECT_EQ(baseline->GetWidth(), GPC_SCALED_SIZE);
    int32_t hotSpotX = pointerDrawingManager.userIconHotSpotX_;
    int32_t hotSpotY = pointerDrawingManager.userIconHotSpotY_;

    // App A sets a third-party cursor which selects follow-system-size during the active GPC.
    EXPECT_CALL(*WIN_MGR_MOCK, CheckWindowIdPermissionByPid).WillRepeatedly(Return(RET_OK));
    auto thirdIcon = CreateGpcPixelMap(THIRD_PARTY_ICON_SIZE, THIRD_PARTY_ICON_SIZE);
    ASSERT_NE(thirdIcon, nullptr);
    CursorOptions options;
    options.followSystem = true;
    int32_t ret = pointerDrawingManager.SetCustomCursor(GPC_TEST_PID, TEST_WINDOW_ID,
        MakeGpcCursor(thirdIcon, SLOT_FOCUS_X, SLOT_FOCUS_Y), options, nullptr);
    EXPECT_NE(ret, RET_ERR);

    // The GPC keeps exactly the same size and hot spot: the third-party followSystem
    // choice and focus must not make the GPC grow.
    auto after = pointerDrawingManager.GetUserIconCopy();
    ASSERT_NE(after, nullptr);
    EXPECT_EQ(after->GetWidth(), GPC_SCALED_SIZE);
    EXPECT_EQ(pointerDrawingManager.cursorWidth_, GPC_SCALED_SIZE);
    EXPECT_EQ(pointerDrawingManager.userIconHotSpotX_, hotSpotX);
    EXPECT_EQ(pointerDrawingManager.userIconHotSpotY_, hotSpotY);
    // The shared slot still displays the GPC icon, the third-party icon only reaches the backup.
    EXPECT_EQ(CursorDrawingInformation::GetInstance().GetUserIconPixelMap()->GetWidth(), GPC_ICON_SIZE);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_GetUserIconCopy_GpcDimensionClamp_001
 * @tc.desc: The GPC scaling result is clamped to the 256 px custom cursor dimension cap
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest,
    PointerDrawingManagerGpcTest_GetUserIconCopy_GpcDimensionClamp_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    SetSystemPointerSize(pointerDrawingManager, SYSTEM_SIZE_MAX);
    auto gpcIcon = CreateGpcPixelMap(CLAMP_ICON_SIZE, CLAMP_ICON_SIZE);
    ASSERT_NE(gpcIcon, nullptr);
    ASSERT_EQ(pointerDrawingManager.SetGlobalPriorityCursor(
        MakeGpcCursor(gpcIcon, GPC_FOCUS_X, GPC_FOCUS_Y), GPC_TEST_PID), RET_OK);
    auto iconCopy = pointerDrawingManager.GetUserIconCopy();
    ASSERT_NE(iconCopy, nullptr);
    // 1.22^6 * 200 exceeds the 256 px cap, so the axis is clamped to 256 / 200 = 1.28.
    EXPECT_EQ(pointerDrawingManager.cursorWidth_, GPC_CLAMPED_SIZE);
    EXPECT_EQ(pointerDrawingManager.cursorHeight_, GPC_CLAMPED_SIZE);
    EXPECT_EQ(pointerDrawingManager.userIconHotSpotX_, GPC_CLAMPED_HOT_SPOT_X);
    EXPECT_EQ(pointerDrawingManager.userIconHotSpotY_, GPC_CLAMPED_HOT_SPOT_Y);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_GetUserIconCopy_ThirdPartyFollowSystem_001
 * @tc.desc: Without the GPC the third-party followSystem choice still scales its own icon
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest,
    PointerDrawingManagerGpcTest_GetUserIconCopy_ThirdPartyFollowSystem_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    SetSystemPointerSize(pointerDrawingManager, SYSTEM_SIZE_LEVEL2);
    auto thirdIcon = CreateGpcPixelMap(THIRD_PARTY_ICON_SIZE, THIRD_PARTY_ICON_SIZE);
    ASSERT_NE(thirdIcon, nullptr);
    ASSERT_EQ(pointerDrawingManager.UpdateCursorProperty(
        MakeGpcCursor(thirdIcon, SLOT_FOCUS_X, SLOT_FOCUS_Y)), RET_OK);
    pointerDrawingManager.followSystem_ = true;
    auto iconCopy = pointerDrawingManager.GetUserIconCopy();
    ASSERT_NE(iconCopy, nullptr);
    // 1.22 * 48 = 58.56 -> 58; 5 * (58 / 48) -> 6, 6 * (58 / 48) -> 7.
    EXPECT_EQ(pointerDrawingManager.cursorWidth_, THIRD_SCALED_WIDTH);
    EXPECT_EQ(pointerDrawingManager.cursorHeight_, THIRD_SCALED_WIDTH);
    EXPECT_EQ(pointerDrawingManager.userIconHotSpotX_, THIRD_SCALED_HOT_SPOT_X);
    EXPECT_EQ(pointerDrawingManager.userIconHotSpotY_, THIRD_SCALED_HOT_SPOT_Y);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_GetUserIconCopy_ThirdPartyNoFollowSystem_001
 * @tc.desc: Without the GPC and the followSystem choice the third-party icon is unscaled
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest,
    PointerDrawingManagerGpcTest_GetUserIconCopy_ThirdPartyNoFollowSystem_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    auto thirdIcon = CreateGpcPixelMap(THIRD_PARTY_ICON_SIZE, THIRD_PARTY_ICON_SIZE);
    ASSERT_NE(thirdIcon, nullptr);
    ASSERT_EQ(pointerDrawingManager.UpdateCursorProperty(
        MakeGpcCursor(thirdIcon, SLOT_FOCUS_X, SLOT_FOCUS_Y)), RET_OK);
    pointerDrawingManager.followSystem_ = false;
    auto iconCopy = pointerDrawingManager.GetUserIconCopy();
    ASSERT_NE(iconCopy, nullptr);
    EXPECT_EQ(iconCopy->GetWidth(), THIRD_PARTY_ICON_SIZE);
    EXPECT_EQ(pointerDrawingManager.cursorWidth_, THIRD_PARTY_ICON_SIZE);
    EXPECT_EQ(pointerDrawingManager.userIconHotSpotX_, SLOT_FOCUS_X);
    EXPECT_EQ(pointerDrawingManager.userIconHotSpotY_, SLOT_FOCUS_Y);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_GetUserIconCopy_NoIcon_001
 * @tc.desc: GetUserIconCopy returns nullptr when the shared icon slot is empty
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest,
    PointerDrawingManagerGpcTest_GetUserIconCopy_NoIcon_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    EXPECT_EQ(pointerDrawingManager.GetUserIconCopy(), nullptr);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_GetUserIconCopy_AfterUnsetThirdPartyFollowsSystem_001
 * @tc.desc: After the GPC is unset the restored third-party cursor follows the system again
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest,
    PointerDrawingManagerGpcTest_GetUserIconCopy_AfterUnsetThirdPartyFollowsSystem_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    PointerDrawingManager pointerDrawingManager;
    SetSystemPointerSize(pointerDrawingManager, SYSTEM_SIZE_LEVEL2);
    auto gpcIcon = CreateGpcPixelMap(GPC_ICON_SIZE, GPC_ICON_SIZE);
    ASSERT_NE(gpcIcon, nullptr);
    ASSERT_EQ(pointerDrawingManager.SetGlobalPriorityCursor(
        MakeGpcCursor(gpcIcon, GPC_FOCUS_X, GPC_FOCUS_Y), GPC_TEST_PID), RET_OK);
    auto thirdIcon = CreateGpcPixelMap(THIRD_PARTY_ICON_SIZE, THIRD_PARTY_ICON_SIZE);
    ASSERT_NE(thirdIcon, nullptr);
    ASSERT_EQ(pointerDrawingManager.UpdateCursorProperty(
        MakeGpcCursor(thirdIcon, SLOT_FOCUS_X, SLOT_FOCUS_Y)), RET_OK);
    CursorDrawingInformation::GetInstance().ReapplyGlobalPriorityCursorIfActive();
    pointerDrawingManager.followSystem_ = true;
    ASSERT_EQ(pointerDrawingManager.UnsetGlobalPriorityCursor(GPC_TEST_PID), RET_OK);
    auto iconCopy = pointerDrawingManager.GetUserIconCopy();
    ASSERT_NE(iconCopy, nullptr);
    // The restored third-party cursor honours its own followSystem choice again.
    EXPECT_EQ(pointerDrawingManager.cursorWidth_, THIRD_SCALED_WIDTH);
    EXPECT_EQ(CursorDrawingInformation::GetInstance().GetUserIconPixelMap()->GetWidth(),
        THIRD_PARTY_ICON_SIZE);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_SetMouseIconDuringGpc_001
 * @tc.desc: An SA icon set while the GPC is active never replaces it on the shared slot
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest,
    PointerDrawingManagerGpcTest_SetMouseIconDuringGpc_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    auto &info = CursorDrawingInformation::GetInstance();
    PointerDrawingManager pointerDrawingManager;
    auto gpcIcon = CreateGpcPixelMap(GPC_ICON_SIZE, GPC_ICON_SIZE);
    ASSERT_NE(gpcIcon, nullptr);
    ASSERT_EQ(pointerDrawingManager.SetGlobalPriorityCursor(
        MakeGpcCursor(gpcIcon, GPC_FOCUS_X, GPC_FOCUS_Y), GPC_TEST_PID), RET_OK);
    EXPECT_CALL(*WIN_MGR_MOCK, CheckWindowIdPermissionByPid).WillRepeatedly(Return(RET_OK));
    // The SA path adopts the raw pixel map, so hand it an exclusive deep copy.
    auto source = CreateGpcPixelMap(SA_ICON_SIZE, SA_ICON_SIZE);
    ASSERT_NE(source, nullptr);
    Media::PixelMap* saIcon = new Media::PixelMap(*source);
    ASSERT_NE(saIcon, nullptr);
    CursorPixelMap curPixelMap;
    curPixelMap.pixelMap = saIcon;
    int32_t ret = info.SetMouseIcon(TEST_USER_ID, GPC_TEST_PID, TEST_WINDOW_ID, curPixelMap);
    EXPECT_NE(ret, RET_ERR);
    // The shared slot still displays the GPC icon, the SA icon only reaches the backup.
    EXPECT_EQ(info.GetUserIconPixelMap()->GetWidth(), GPC_ICON_SIZE);
    EXPECT_EQ(info.GetCustomCursorWidth(), GPC_ICON_SIZE);
    EXPECT_TRUE(info.hasCustomCursorBackup_);
    EXPECT_EQ(info.backupCursorWidth_, SA_ICON_SIZE);
}

/**
 * @tc.name: PointerDrawingManagerGpcTest_SetMouseIconNoGpc_001
 * @tc.desc: Without the GPC the SA icon is displayed on the shared slot directly
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(PointerDrawingManagerGpcTest,
    PointerDrawingManagerGpcTest_SetMouseIconNoGpc_001, TestSize.Level1)
{
    CALL_TEST_DEBUG;
    auto &info = CursorDrawingInformation::GetInstance();
    EXPECT_CALL(*WIN_MGR_MOCK, CheckWindowIdPermissionByPid).WillRepeatedly(Return(RET_OK));
    auto source = CreateGpcPixelMap(SA_ICON_SIZE, SA_ICON_SIZE);
    ASSERT_NE(source, nullptr);
    Media::PixelMap* saIcon = new Media::PixelMap(*source);
    ASSERT_NE(saIcon, nullptr);
    CursorPixelMap curPixelMap;
    curPixelMap.pixelMap = saIcon;
    int32_t ret = info.SetMouseIcon(TEST_USER_ID, GPC_TEST_PID, TEST_WINDOW_ID, curPixelMap);
    EXPECT_NE(ret, RET_ERR);
    EXPECT_EQ(info.GetUserIconPixelMap()->GetWidth(), SA_ICON_SIZE);
}
} // namespace MMI
} // namespace OHOS
