/*
 * Copyright (c) 2025 Huawei Device Co., Ltd.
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

#include <fstream>
#include <memory>

#include <sys/syscall.h>
#include <unistd.h>

#include <cJSON.h>

#include "config_policy_utils.h"
#include "util.h"

#include "accesstoken_kit.h"

auto g_mockTokenTypeFlag = OHOS::Security::AccessToken::ATokenTypeEnum::TOKEN_INVALID;
std::string g_mockBundleName = "";
int32_t g_mockHapTokenInfoResult = 0;

namespace OHOS {
namespace Security {
namespace AccessToken {
ATokenTypeEnum AccessTokenKit::GetTokenTypeFlag(AccessTokenID callerToken)
{
    return g_mockTokenTypeFlag;
}

int AccessTokenKit::GetHapTokenInfo(AccessTokenID callerToken, HapTokenInfo& hapTokenInfoRes)
{
    hapTokenInfoRes.bundleName = g_mockBundleName;
    return g_mockHapTokenInfoResult;
}
} // namespace AccessToken
} // namespace Security
} // namespace OHOS

namespace OHOS {
namespace MMI {
namespace {
using namespace testing;
using namespace testing::ext;
char g_cfgName[] { "custom_config.json" };
constexpr std::uintmax_t MAX_SIZE_OF_CONFIG_FILE { 524288 }; // 512KB
} // namespace

class UtilCommonTest : public testing::Test {
public:
    static void SetUpTestCase(void) {}
    static void TearDownTestCase(void) {}

private:
    void SerializeConfig(cJSON *jsonConfig);
    void BuildConfig4();
    void BuildConfig5();
};

/**
 * @tc.name:IsInteger_001
 * @tc.desc:Verify enum add
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(UtilCommonTest, IsInteger_001, TestSize.Level1)
{
    EXPECT_TRUE(IsInteger("0"));
    EXPECT_TRUE(IsInteger("123456"));
    EXPECT_TRUE(IsInteger("-0"));
    EXPECT_TRUE(IsInteger("-1"));
    EXPECT_TRUE(IsInteger("-918273645"));
    EXPECT_TRUE(IsInteger("  -918273645   "));
    EXPECT_FALSE(IsInteger("a  -918273645   "));
    EXPECT_FALSE(IsInteger("  -918273645   b"));
    EXPECT_FALSE(IsInteger("-"));
    EXPECT_FALSE(IsInteger("-918273645a"));
    EXPECT_FALSE(IsInteger("b-918273645"));
    EXPECT_FALSE(IsInteger("-91827a3645"));
    EXPECT_FALSE(IsInteger(".1"));
    EXPECT_FALSE(IsInteger("1."));
    EXPECT_FALSE(IsInteger("1.0"));
    EXPECT_FALSE(IsInteger("-1.0"));
}

/**
 * @tc.name: GetBundleName_001
 * @tc.desc: Verify that GetBundleName returns an empty string for a invalid TokenType
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(UtilCommonTest, GetBundleName_001, TestSize.Level1)
{
    g_mockTokenTypeFlag = Security::AccessToken::ATokenTypeEnum::TOKEN_INVALID;
    uint32_t tokenId = 1;
    std::string ret = GetBundleName(tokenId);
    EXPECT_TRUE(ret.empty());
}

/**
 * @tc.name: GetBundleName_002
 * @tc.desc: Verify that GetBundleName returns an empty string for a HAP token with an error result
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(UtilCommonTest, GetBundleName_002, TestSize.Level1)
{
    g_mockTokenTypeFlag = Security::AccessToken::ATokenTypeEnum::TOKEN_HAP;
    g_mockHapTokenInfoResult = RET_ERR;
    uint32_t tokenId = 1;
    std::string ret = GetBundleName(tokenId);
    EXPECT_TRUE(ret.empty());
}

/**
 * @tc.name: GetBundleName_003
 * @tc.desc: Verify that GetBundleName returns the correct bundle name
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(UtilCommonTest, GetBundleName_003, TestSize.Level1)
{
    g_mockTokenTypeFlag = Security::AccessToken::ATokenTypeEnum::TOKEN_HAP;
    g_mockHapTokenInfoResult = RET_OK;
    g_mockBundleName = "TestBundleName";
    uint32_t tokenId = 1;
    std::string ret = GetBundleName(tokenId);
    EXPECT_EQ(ret, g_mockBundleName);
}

void UtilCommonTest::BuildConfig4()
{
    const std::ofstream::pos_type tailPos { MAX_SIZE_OF_CONFIG_FILE };
    std::ofstream ofs(g_cfgName, std::ios_base::out);
    if (ofs.is_open()) {
        ofs.seekp(tailPos);
        ofs << "tail";
        ofs.flush();
        ofs.close();
    }
}

void UtilCommonTest::SerializeConfig(cJSON *jsonConfig)
{
    if (jsonConfig == nullptr) {
        return;
    }
    auto sConfig = std::unique_ptr<char, std::function<void(char *)>>(
        cJSON_Print(jsonConfig),
        [](char *object) {
            if (object != nullptr) {
                cJSON_free(object);
            }
        });
    std::ofstream ofs(g_cfgName, std::ios_base::out);
    if (ofs.is_open()) {
        ofs << sConfig.get();
        ofs.flush();
        ofs.close();
    }
}

void UtilCommonTest::BuildConfig5()
{
    auto jsonConfig = std::unique_ptr<cJSON, std::function<void(cJSON *)>>(
        cJSON_CreateObject(),
        [](cJSON *object) {
            if (object != nullptr) {
                cJSON_Delete(object);
            }
        });
    if (jsonConfig == nullptr) {
        return;
    }
    auto jsonTouchscreen = cJSON_CreateObject();
    if (jsonTouchscreen == nullptr) {
        return;
    }
    if (!cJSON_AddItemToObject(jsonConfig.get(), "touchscreen", jsonTouchscreen)) {
        cJSON_Delete(jsonTouchscreen);
        return;
    }
    SerializeConfig(jsonConfig.get());
}
/**
 * @tc.name: GetTimeToMilli_001
 * @tc.desc: Verify GetTimeToMilli rounds up to the next millisecond
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(UtilCommonTest, GetTimeToMilli_001, TestSize.Level1)
{
    EXPECT_EQ(GetTimeToMilli(0), 0);
    EXPECT_EQ(GetTimeToMilli(1), 1);
    EXPECT_EQ(GetTimeToMilli(999), 1);
    EXPECT_EQ(GetTimeToMilli(1000), 1);
    EXPECT_EQ(GetTimeToMilli(1001), 2);
    EXPECT_EQ(GetTimeToMilli(12345678), 12346);
    EXPECT_EQ(GetTimeToMilli(-1), 0);
    EXPECT_EQ(GetTimeToMilli(-1000), 0);
}

/**
 * @tc.name: GetThisThreadIdAndGetPid_001
 * @tc.desc: Verify GetThisThreadId matches the current tid and GetPid matches getpid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(UtilCommonTest, GetThisThreadIdAndGetPid_001, TestSize.Level1)
{
    uint64_t tid = GetThisThreadId();
    EXPECT_EQ(tid, static_cast<uint64_t>(syscall(SYS_gettid)));
    EXPECT_EQ(GetPid(), static_cast<int32_t>(getpid()));
    int64_t usFirst = GetSysClockTime();
    int64_t msFirst = GetMillisTime();
    EXPECT_GE(usFirst, 0);
    EXPECT_GE(msFirst, 0);
    EXPECT_GE(GetSysClockTime(), usFirst);
    EXPECT_GE(GetMillisTime(), msFirst);
}

/**
 * @tc.name: StringSplit_001
 * @tc.desc: Verify StringSplit with plain and continuous separators
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(UtilCommonTest, StringSplit_001, TestSize.Level1)
{
    std::vector<std::string> vecList;
    size_t size = StringSplit("a,b,c", ",", vecList);
    EXPECT_EQ(size, 3u);
    EXPECT_EQ(vecList.size(), 3u);
    EXPECT_EQ(vecList[0], "a");
    EXPECT_EQ(vecList[1], "b");
    EXPECT_EQ(vecList[2], "c");

    vecList.clear();
    size = StringSplit(",a,,b,", ",", vecList);
    EXPECT_EQ(size, 2u);
    EXPECT_EQ(vecList[0], "a");
    EXPECT_EQ(vecList[1], "b");

    vecList.clear();
    size = StringSplit("abc", ",", vecList);
    EXPECT_EQ(size, 1u);
    EXPECT_EQ(vecList[0], "abc");

    vecList.clear();
    size = StringSplit("", ",", vecList);
    EXPECT_EQ(size, 0u);
}

/**
 * @tc.name: IdsListToString_001
 * @tc.desc: Verify IdsListToString joins ids with the default and a custom separator
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(UtilCommonTest, IdsListToString_001, TestSize.Level1)
{
    EXPECT_EQ(IdsListToString({ 1, 2, 3 }), "1, 2, 3");
    EXPECT_EQ(IdsListToString({ 5 }), "5");
    EXPECT_EQ(IdsListToString({}), "");
    EXPECT_EQ(IdsListToString({ 1, 2 }, "-"), "1-2");
}

/**
 * @tc.name: IsNumeric_001
 * @tc.desc: Verify IsNumeric accepts digit-only strings
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(UtilCommonTest, IsNumeric_001, TestSize.Level1)
{
    EXPECT_TRUE(IsNumeric("123"));
    EXPECT_TRUE(IsNumeric("0"));
    EXPECT_TRUE(IsNumeric("007"));
    EXPECT_FALSE(IsNumeric("12a3"));
    EXPECT_FALSE(IsNumeric("-5"));
    EXPECT_FALSE(IsNumeric(""));
    EXPECT_FALSE(IsNumeric("1 2"));
}

/**
 * @tc.name: IntToHexRGB_001
 * @tc.desc: Verify IntToHexRGB formats colors as "#RRGGBB"
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(UtilCommonTest, IntToHexRGB_001, TestSize.Level1)
{
    EXPECT_EQ(IntToHexRGB(0xFF00FF), "#FF00FF");
    EXPECT_EQ(IntToHexRGB(0), "#000000");
    EXPECT_EQ(IntToHexRGB(0x1234), "#001234");
    EXPECT_EQ(IntToHexRGB(0xFFFFFF), "#FFFFFF");
}

/**
 * @tc.name: StringReplace_001
 * @tc.desc: Verify StringReplace replaces all matched substrings
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(UtilCommonTest, StringReplace_001, TestSize.Level1)
{
    std::string str = "hello world";
    StringReplace(str, "world", "ohos");
    EXPECT_EQ(str, "hello ohos");

    str = "aaa";
    StringReplace(str, "a", "b");
    EXPECT_EQ(str, "bbb");

    str = "untouched";
    StringReplace(str, "no-match", "x");
    EXPECT_EQ(str, "untouched");
}

/**
 * @tc.name: StringPrintf_001
 * @tc.desc: Verify StringPrintf formats arguments into a string
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(UtilCommonTest, StringPrintf_001, TestSize.Level1)
{
    EXPECT_EQ(StringPrintf("%d-%s", 5, "abc"), "5-abc");
    EXPECT_EQ(StringPrintf("plain"), "plain");
    EXPECT_EQ(StringPrintf(""), "");
}

/**
 * @tc.name: AddIntOverflow_001
 * @tc.desc: Verify AddInt32/AddInt64 detect overflow on both ends
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(UtilCommonTest, AddIntOverflow_001, TestSize.Level1)
{
    int32_t res32 = 0;
    EXPECT_TRUE(AddInt32(1, 2, res32));
    EXPECT_EQ(res32, 3);
    EXPECT_TRUE(AddInt32(-5, 3, res32));
    EXPECT_EQ(res32, -2);
    EXPECT_FALSE(AddInt32(INT32_MAX, 1, res32));
    EXPECT_FALSE(AddInt32(INT32_MIN, -1, res32));
    EXPECT_TRUE(AddInt32(INT32_MAX, 0, res32));
    EXPECT_EQ(res32, INT32_MAX);

    int64_t res64 = 0;
    EXPECT_TRUE(AddInt64(2, 3, res64));
    EXPECT_EQ(res64, 5);
    EXPECT_FALSE(AddInt64(INT64_MAX, 1, res64));
    EXPECT_FALSE(AddInt64(INT64_MIN, -1, res64));
    EXPECT_TRUE(AddInt64(INT64_MIN, INT64_MAX, res64));
    EXPECT_EQ(res64, -1);
}

/**
 * @tc.name: MMICompare_001
 * @tc.desc: Verify MMI_EQ/MMI_LNE/MMI_GNE/MMI_GE/MMI_LE comparison helpers
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(UtilCommonTest, MMICompare_001, TestSize.Level1)
{
    EXPECT_TRUE(MMI_EQ(1, 1));
    EXPECT_FALSE(MMI_EQ(1, 2));
    EXPECT_TRUE(MMI_EQ(1.5, 1.5));
    EXPECT_FALSE(MMI_EQ(1.0, 1.1));
    EXPECT_TRUE(MMI_EQ(0.1 + 0.2, 0.3));
    EXPECT_TRUE(MMI_EQ(1.0, 1.4, 0.5));
    EXPECT_FALSE(MMI_EQ(1.0, 2.0, 0.5));

    auto sharedInt = std::make_shared<int32_t>(1);
    std::weak_ptr<int32_t> w1 = sharedInt;
    std::weak_ptr<int32_t> w2 = sharedInt;
    EXPECT_TRUE(MMI_EQ(w1, w2));
    std::weak_ptr<int32_t> w3 = std::make_shared<int32_t>(2);
    EXPECT_FALSE(MMI_EQ(w1, w3));

    EXPECT_TRUE(MMI_LNE(1.0f, 2.0f));
    EXPECT_FALSE(MMI_LNE(1.0f, 1.0f));
    EXPECT_TRUE(MMI_GNE(2.0f, 1.0f));
    EXPECT_FALSE(MMI_GNE(1.0f, 1.0f));
    EXPECT_TRUE(MMI_GE(1.0f, 1.0f));
    EXPECT_TRUE(MMI_LE(1.0f, 1.0f));
    EXPECT_TRUE(MMI_DOUBLE_LNE(1.0, 2.0));
    EXPECT_TRUE(MMI_DOUBLE_GNE(2.0, 1.0));
    EXPECT_TRUE(MMI_DOUBLE_GE(1.0, 1.0));
    EXPECT_TRUE(MMI_DOUBLE_LE(1.0, 1.0));
}

/**
 * @tc.name: MS2US_001
 * @tc.desc: Verify MS2US converts milliseconds to microseconds
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(UtilCommonTest, MS2US_001, TestSize.Level1)
{
    EXPECT_EQ(MS2US(5), 5000);
    EXPECT_EQ(MS2US(0), 0);
    EXPECT_EQ(MS2US(-1), -1000);
}

/**
 * @tc.name: DumpSetAndDumpVec_001
 * @tc.desc: Verify DumpSet and DumpVec join items with commas
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(UtilCommonTest, DumpSetAndDumpVec_001, TestSize.Level1)
{
    EXPECT_EQ(DumpSet(std::set<int32_t>({ 1, 2, 3 })), "1,2,3");
    EXPECT_EQ(DumpSet(std::set<int32_t>()), "");
    EXPECT_EQ(DumpVec(std::vector<std::string>({ "a", "b" })), "a,b");
    EXPECT_EQ(DumpVec(std::vector<std::string>()), "");
    EXPECT_EQ(DumpVec(std::vector<int32_t>({ 7 })), "7");
}

/**
 * @tc.name: IsValidJsonPath_001
 * @tc.desc: Verify IsValidJsonPath accepts only the whitelisted root directories
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(UtilCommonTest, IsValidJsonPath_001, TestSize.Level1)
{
    EXPECT_TRUE(IsValidJsonPath("/data/xxx.json"));
    EXPECT_TRUE(IsValidJsonPath("/system/etc/a.json"));
    EXPECT_TRUE(IsValidJsonPath("/sys_prod/a.json"));
    EXPECT_FALSE(IsValidJsonPath("/tmp/a.json"));
    EXPECT_FALSE(IsValidJsonPath(""));
}

} // namespace MMI
} // namespace OHOS