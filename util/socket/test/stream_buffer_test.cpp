/*
 * Copyright (c) 2021-2022 Huawei Device Co., Ltd.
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

#include <cstring>

#include "stream_buffer.h"

namespace OHOS {
namespace MMI {
namespace {
using namespace testing::ext;
} // namespace

class StreamBufferTest : public testing::Test {
public:
    static void SetUpTestCase(void) {}
    static void TearDownTestCase(void) {}
};

class StreamBufferUnitTest : public StreamBuffer {
public:
    const char *ReadBufUnitTest() const
    {
        return ReadBuf();
    }
    const char *WriteBufUnitTest() const
    {
        return WriteBuf();
    }
    bool CloneUnitTest(const StreamBuffer& buf)
    {
        return Clone(buf);
    }
    void SetPositions(int32_t readPos, int32_t writePos)
    {
        rPos_ = readPos;
        wPos_ = writePos;
    }
};


/**
 * @tc.name:read_Type1_001
 * @tc.desc:Verify stream buffer read
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, read_Type1_001, TestSize.Level1)
{
    char buf[] = "";
    size_t size = 4;

    StreamBuffer bufObj;
    StreamBuffer bufObjTmp(bufObj);
    bool retResult = bufObj.Read(buf, size);
    EXPECT_FALSE(retResult);
}

/**
 * @tc.name:read_Type1_002
 * @tc.desc:Verify stream buffer read
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, read_Type1_002, TestSize.Level1)
{
    char buf[] = "1234";
    size_t size = 4;

    StreamBuffer bufObj;
    StreamBuffer bufObjTmp(bufObj);
    bool retResult = bufObj.Read(buf, size);
    EXPECT_FALSE(retResult);
}

/**
 * @tc.name:read_Type2_001
 * @tc.desc:Verify stream buffer read
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, read_Type2_001, TestSize.Level1)
{
    std::string buf = "";

    StreamBuffer bufObj;
    StreamBuffer bufObjTmp(bufObj);
    bool retResult = bufObj.Read(buf);
    ASSERT_FALSE(retResult);
}

/**
 * @tc.name:read_Type2_002
 * @tc.desc:Verify stream buffer read
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, read_Type2_002, TestSize.Level1)
{
    std::string buf = "Stream Data";

    StreamBuffer bufObj;
    StreamBuffer bufObjTmp(bufObj);
    bool retResult = bufObj.Read(buf);
    ASSERT_FALSE(retResult);
}

/**
 * @tc.name:read_Type3_001
 * @tc.desc:Verify stream buffer read
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, read_Type3_001, TestSize.Level1)
{
    StreamBuffer buf;

    StreamBuffer bufObj;
    StreamBuffer bufObjTmp(bufObj);
    bool retResult = bufObj.Read(buf);
    ASSERT_FALSE(retResult);
}

/**
 * @tc.name:write_Type1_001
 * @tc.desc:Verify stream buffer write
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, write_Type1_001, TestSize.Level1)
{
    std::string buf;

    StreamBuffer streamBuffer;
    bool retResult = streamBuffer.Write(buf);
    ASSERT_TRUE(retResult);
}

/**
 * @tc.name:write_Type1_002
 * @tc.desc:Verify stream buffer write
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, write_Type1_002, TestSize.Level1)
{
    std::string buf = "stream data";

    StreamBuffer streamBuffer;
    bool retResult = streamBuffer.Write(buf);
    ASSERT_TRUE(retResult);
}

/**
 * @tc.name:write_Type2_001
 * @tc.desc:Verify stream buffer write
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, write_Type2_001, TestSize.Level1)
{
    StreamBuffer buf;
    StreamBuffer streamBuffer;
    bool retResult = streamBuffer.Write(buf);
    ASSERT_FALSE(retResult);
}

/**
 * @tc.name:write_Type3_001
 * @tc.desc:Verify stream buffer write
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, write_Type3_001, TestSize.Level1)
{
    char buf[100];
    size_t size = 0;

    StreamBuffer streamBuffer;
    bool retResult = streamBuffer.Write(buf, size);
    EXPECT_FALSE(retResult);
}

/**
 * @tc.name:write_Type3_002
 * @tc.desc:Verify stream buffer write
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, write_Type3_002, TestSize.Level1)
{
    char buf[100] = "stream data type3 001";
    size_t size = 10;

    StreamBuffer streamBuffer;
    bool retResult = streamBuffer.Write(buf, size);
    EXPECT_TRUE(retResult);
}

/**
 * @tc.name:Data
 * @tc.desc:Verify stream buffer data
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, Data, TestSize.Level1)
{
    StreamBuffer bufObj;
    const char *retResult = bufObj.Data();
    EXPECT_TRUE(retResult);
}

/**
 * @tc.name:Size_001
 * @tc.desc:Verify stream buffer size
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, Size_001, TestSize.Level1)
{
    StreamBuffer streamBuffer;
    ASSERT_FALSE(streamBuffer.Size() != 0);
}

/**
 * @tc.name:operatorLeft
 * @tc.desc:Verify stream buffer operator left
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, operatorLeft, TestSize.Level1)
{
    int32_t val = 111;
    StreamBuffer buf;
    StreamBuffer streamBufferSrc;
    bool retResult = streamBufferSrc.Write(buf);
    ASSERT_FALSE(retResult);
    streamBufferSrc << val;
}

/**
 * @tc.name:operatorRight
 * @tc.desc:Verify stream buffer operator right
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, operatorRight, TestSize.Level1)
{
    int32_t val = 111;
    StreamBuffer buf;
    StreamBuffer streamBufferSrc;
    bool retResult = streamBufferSrc.Write(buf);
    ASSERT_FALSE(retResult);
    streamBufferSrc << val;
    streamBufferSrc >> val;
}

/**
 * @tc.name:ReadBuf
 * @tc.desc:Verify stream buffer read buffer
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, ReadBuf, TestSize.Level1)
{
    StreamBufferUnitTest bufObj;
    const char *retResult = bufObj.ReadBufUnitTest();
    EXPECT_NE(retResult, nullptr);
}

/**
 * @tc.name:WriteBuf
 * @tc.desc:Verify stream buffer write buffer
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, WriteBuf, TestSize.Level1)
{
    StreamBufferUnitTest bufObj;
    const char *retResult = bufObj.WriteBufUnitTest();
    EXPECT_NE(retResult, nullptr);
}

/**
 * @tc.name:Clone
 * @tc.desc:Verify stream buffer clone
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, Clone, TestSize.Level1)
{
    const StreamBuffer buf;

    StreamBufferUnitTest bufObj;
    bool retResult = bufObj.CloneUnitTest(buf);
    EXPECT_FALSE(retResult);
}
/**
 * @tc.name:DefaultState_001
 * @tc.desc:Verify the initial state of an empty stream buffer.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, DefaultState_001, TestSize.Level1)
{
    StreamBuffer buffer;
    EXPECT_TRUE(buffer.IsEmpty());
    EXPECT_EQ(buffer.Size(), 0U);
    EXPECT_EQ(buffer.UnreadSize(), 0);
    EXPECT_EQ(buffer.GetAvailableBufSize(), MAX_STREAM_BUF_SIZE);
    EXPECT_FALSE(buffer.ChkRWError());
    EXPECT_EQ(buffer.GetErrorStatusRemark(), "OK");
    EXPECT_NE(buffer.Data(), nullptr);
    EXPECT_NE(buffer.ReadBuf(), nullptr);
    EXPECT_NE(buffer.WriteBuf(), nullptr);
}

/**
 * @tc.name:WriteReadCharBuffer_001
 * @tc.desc:Verify raw character data can be written and read without loss.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, WriteReadCharBuffer_001, TestSize.Level1)
{
    const char input[] = { 'a', '\0', 'b', 'c', static_cast<char>(0xFF) };
    char output[sizeof(input)] = {};
    StreamBuffer buffer;
    ASSERT_TRUE(buffer.Write(input, sizeof(input)));
    EXPECT_EQ(buffer.Size(), sizeof(input));
    EXPECT_EQ(buffer.UnreadSize(), sizeof(input));
    ASSERT_TRUE(buffer.Read(output, sizeof(output)));
    EXPECT_EQ(std::memcmp(input, output, sizeof(input)), 0);
    EXPECT_TRUE(buffer.IsEmpty());
    EXPECT_EQ(buffer.UnreadSize(), 0);
}

/**
 * @tc.name:WriteReadString_001
 * @tc.desc:Verify string write includes the terminator and string read consumes it.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, WriteReadString_001, TestSize.Level1)
{
    const std::string input = "stream-buffer";
    std::string output;
    StreamBuffer buffer;
    ASSERT_TRUE(buffer.Write(input));
    EXPECT_EQ(buffer.Size(), input.size() + 1);
    ASSERT_TRUE(buffer.Read(output));
    EXPECT_EQ(output, input);
    EXPECT_TRUE(buffer.IsEmpty());
}

/**
 * @tc.name:WriteEmptyString_001
 * @tc.desc:Verify an empty string is serialized as one terminator byte.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, WriteEmptyString_001, TestSize.Level1)
{
    std::string output = "old-value";
    StreamBuffer buffer;
    ASSERT_TRUE(buffer.Write(std::string()));
    EXPECT_EQ(buffer.Size(), 1U);
    EXPECT_EQ(buffer.Data()[0], '\0');
    ASSERT_TRUE(buffer.Read(output));
    EXPECT_TRUE(output.empty());
    EXPECT_TRUE(buffer.IsEmpty());
}

/**
 * @tc.name:SequentialStringReads_001
 * @tc.desc:Verify multiple strings can be read sequentially and consumed exactly.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, SequentialStringReads_001, TestSize.Level1)
{
    const std::string first = "first";
    const std::string second = "second";
    StreamBuffer buffer;
    ASSERT_TRUE(buffer.Write(first));
    ASSERT_TRUE(buffer.Write(second));
    std::string output;
    ASSERT_TRUE(buffer.Read(output));
    EXPECT_EQ(output, first);
    EXPECT_EQ(buffer.UnreadSize(), static_cast<int32_t>(second.size() + 1));
    ASSERT_TRUE(buffer.Read(output));
    EXPECT_EQ(output, second);
    EXPECT_TRUE(buffer.IsEmpty());
}

/**
 * @tc.name:ReadStringStopsAtEmbeddedNull_001
 * @tc.desc:Verify string read stops at the first embedded null byte.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, ReadStringStopsAtEmbeddedNull_001, TestSize.Level1)
{
    const std::string input("abc\0def", 7);
    std::string output;
    StreamBuffer buffer;
    ASSERT_TRUE(buffer.Write(input));
    ASSERT_TRUE(buffer.Read(output));
    EXPECT_EQ(output, "abc");
    EXPECT_EQ(buffer.UnreadSize(), 4);
}

/**
 * @tc.name:ResetClearsErrorAndPositions_001
 * @tc.desc:Verify reset restores an error buffer to a reusable empty state.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, ResetClearsErrorAndPositions_001, TestSize.Level1)
{
    StreamBuffer buffer;
    char output[4] = {};
    EXPECT_FALSE(buffer.Read(output, sizeof(output)));
    ASSERT_TRUE(buffer.ChkRWError());
    buffer.Reset();
    EXPECT_FALSE(buffer.ChkRWError());
    EXPECT_EQ(buffer.GetErrorStatusRemark(), "OK");
    EXPECT_TRUE(buffer.IsEmpty());
    EXPECT_EQ(buffer.Size(), 0U);
    EXPECT_EQ(buffer.UnreadSize(), 0);
    EXPECT_EQ(buffer.GetAvailableBufSize(), MAX_STREAM_BUF_SIZE);
    ASSERT_TRUE(buffer.Write("ok", 3));
}

/**
 * @tc.name:CleanClearsData_001
 * @tc.desc:Verify clean clears both buffer metadata and stored bytes.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, CleanClearsData_001, TestSize.Level1)
{
    StreamBuffer buffer;
    ASSERT_TRUE(buffer.Write("data", 5));
    buffer.Clean();
    EXPECT_TRUE(buffer.IsEmpty());
    EXPECT_EQ(buffer.Size(), 0U);
    EXPECT_EQ(buffer.GetAvailableBufSize(), MAX_STREAM_BUF_SIZE);
    for (size_t i = 0; i < 16; ++i) {
        EXPECT_EQ(buffer.Data()[i], '\0');
    }
}

/**
 * @tc.name:SeekReadPosValid_001
 * @tc.desc:Verify valid forward, backward and zero read-position seeks.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, SeekReadPosValid_001, TestSize.Level1)
{
    StreamBuffer buffer;
    ASSERT_TRUE(buffer.Write("0123456789", 11));
    EXPECT_TRUE(buffer.SeekReadPos(3));
    EXPECT_EQ(buffer.UnreadSize(), 8);
    EXPECT_TRUE(buffer.SeekReadPos(2));
    EXPECT_EQ(buffer.UnreadSize(), 6);
    EXPECT_TRUE(buffer.SeekReadPos(-4));
    EXPECT_EQ(buffer.UnreadSize(), 10);
    EXPECT_TRUE(buffer.SeekReadPos(0));
    EXPECT_EQ(buffer.UnreadSize(), 10);
}

/**
 * @tc.name:SeekReadPosInvalid_001
 * @tc.desc:Verify invalid read-position seeks do not change the position.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, SeekReadPosInvalid_001, TestSize.Level1)
{
    StreamBuffer buffer;
    ASSERT_TRUE(buffer.Write("1234", 5));
    ASSERT_TRUE(buffer.SeekReadPos(2));
    EXPECT_FALSE(buffer.SeekReadPos(-3));
    EXPECT_EQ(buffer.UnreadSize(), 3);
    EXPECT_FALSE(buffer.SeekReadPos(4));
    EXPECT_EQ(buffer.UnreadSize(), 3);
}

/**
 * @tc.name:ReadInvalidParameters_001
 * @tc.desc:Verify null, zero-size and out-of-range reads return failure.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, ReadInvalidParameters_001, TestSize.Level1)
{
    char output[8] = {};
    StreamBuffer nullBuffer;
    EXPECT_FALSE(nullBuffer.Read(nullptr, 1));
    EXPECT_EQ(nullBuffer.GetErrorStatusRemark(), "READ_ERROR");

    StreamBuffer zeroBuffer;
    EXPECT_FALSE(zeroBuffer.Read(output, 0));
    EXPECT_EQ(zeroBuffer.GetErrorStatusRemark(), "READ_ERROR");

    StreamBuffer shortBuffer;
    ASSERT_TRUE(shortBuffer.Write("abc", 3));
    EXPECT_FALSE(shortBuffer.Read(output, 4));
    EXPECT_EQ(shortBuffer.GetErrorStatusRemark(), "READ_ERROR");
}

/**
 * @tc.name:WriteInvalidParameters_001
 * @tc.desc:Verify null, zero-size and oversized writes return failure.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, WriteInvalidParameters_001, TestSize.Level1)
{
    StreamBuffer nullBuffer;
    EXPECT_FALSE(nullBuffer.Write(nullptr, 1));
    EXPECT_EQ(nullBuffer.GetErrorStatusRemark(), "WRITE_ERROR");

    StreamBuffer zeroBuffer;
    EXPECT_FALSE(zeroBuffer.Write("x", 0));
    EXPECT_EQ(zeroBuffer.GetErrorStatusRemark(), "WRITE_ERROR");

    std::vector<char> oversized(MAX_STREAM_BUF_SIZE + 1, 'x');
    StreamBuffer fullBuffer;
    EXPECT_FALSE(fullBuffer.Write(oversized.data(), oversized.size()));
    EXPECT_EQ(fullBuffer.GetErrorStatusRemark(), "WRITE_ERROR");
}

/**
 * @tc.name:WriteExactlyCapacity_001
 * @tc.desc:Verify a write that exactly fills the buffer succeeds.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, WriteExactlyCapacity_001, TestSize.Level1)
{
    std::vector<char> input(MAX_STREAM_BUF_SIZE, 'c');
    StreamBuffer buffer;
    ASSERT_TRUE(buffer.Write(input.data(), input.size()));
    EXPECT_EQ(buffer.Size(), static_cast<size_t>(MAX_STREAM_BUF_SIZE));
    EXPECT_EQ(buffer.GetAvailableBufSize(), 0);
    EXPECT_EQ(buffer.UnreadSize(), MAX_STREAM_BUF_SIZE);
    EXPECT_FALSE(buffer.Write("x", 1));
    EXPECT_EQ(buffer.GetErrorStatusRemark(), "WRITE_ERROR");
}

/**
 * @tc.name:CopyConstructorCopiesData_001
 * @tc.desc:Verify copy construction clones bytes and resets the read position.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, CopyConstructorCopiesData_001, TestSize.Level1)
{
    StreamBuffer source;
    ASSERT_TRUE(source.Write("copy-data", 10));
    ASSERT_TRUE(source.SeekReadPos(3));
    StreamBuffer copy(source);
    EXPECT_EQ(copy.Size(), source.Size());
    EXPECT_EQ(copy.UnreadSize(), source.Size());
    EXPECT_EQ(std::memcmp(copy.Data(), source.Data(), source.Size()), 0);
    EXPECT_FALSE(copy.ChkRWError());
}

/**
 * @tc.name:AssignmentCopiesDataAndClearsError_001
 * @tc.desc:Verify assignment replaces old bytes and clears a previous error.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, AssignmentCopiesDataAndClearsError_001, TestSize.Level1)
{
    StreamBuffer destination;
    EXPECT_FALSE(destination.Write(nullptr, 1));
    StreamBuffer source;
    ASSERT_TRUE(source.Write("assigned", 9));
    destination = source;
    EXPECT_FALSE(destination.ChkRWError());
    EXPECT_EQ(destination.Size(), source.Size());
    EXPECT_EQ(std::memcmp(destination.Data(), source.Data(), source.Size()), 0);
}

/**
 * @tc.name:CloneEmptyFails_001
 * @tc.desc:Verify cloning an empty buffer reports a write error.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, CloneEmptyFails_001, TestSize.Level1)
{
    const StreamBuffer empty;
    StreamBufferUnitTest destination;
    EXPECT_FALSE(destination.CloneUnitTest(empty));
    EXPECT_TRUE(destination.ChkRWError());
    EXPECT_EQ(destination.GetErrorStatusRemark(), "WRITE_ERROR");
}

/**
 * @tc.name:StreamBufferWriteRead_001
 * @tc.desc:Verify one stream buffer can copy raw bytes into another.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, StreamBufferWriteRead_001, TestSize.Level1)
{
    StreamBuffer source;
    const char input[] = "buffer-copy";
    ASSERT_TRUE(source.Write(input, sizeof(input)));
    StreamBuffer destination;
    ASSERT_TRUE(destination.Write(source));
    EXPECT_EQ(destination.Size(), source.Size());
    EXPECT_EQ(std::memcmp(destination.Data(), source.Data(), source.Size()), 0);

    StreamBuffer readTarget;
    ASSERT_TRUE(source.Read(readTarget));
    EXPECT_EQ(readTarget.Size(), source.Size());
    EXPECT_EQ(std::memcmp(readTarget.Data(), source.Data(), source.Size()), 0);
}

/**
 * @tc.name:EmptyStreamBufferWriteFails_001
 * @tc.desc:Verify writing an empty stream buffer is rejected.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, EmptyStreamBufferWriteFails_001, TestSize.Level1)
{
    StreamBuffer empty;
    StreamBuffer destination;
    EXPECT_FALSE(destination.Write(empty));
    EXPECT_EQ(destination.GetErrorStatusRemark(), "WRITE_ERROR");
    destination.Reset();
    EXPECT_FALSE(empty.Read(destination));
    EXPECT_EQ(destination.GetErrorStatusRemark(), "WRITE_ERROR");
}

/**
 * @tc.name:TemplateArithmeticRoundTrip_001
 * @tc.desc:Verify common arithmetic types retain their values after serialization.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, TemplateArithmeticRoundTrip_001, TestSize.Level1)
{
    StreamBuffer buffer;
    const int32_t signedValue = -123456;
    const uint32_t unsignedValue = 3456789;
    const int64_t longValue = -1234567890123LL;
    const double doubleValue = 3.141592653589793;
    const bool boolValue = true;
    ASSERT_TRUE(buffer.Write(signedValue));
    ASSERT_TRUE(buffer.Write(unsignedValue));
    ASSERT_TRUE(buffer.Write(longValue));
    ASSERT_TRUE(buffer.Write(doubleValue));
    ASSERT_TRUE(buffer.Write(boolValue));

    int32_t signedResult = 0;
    uint32_t unsignedResult = 0;
    int64_t longResult = 0;
    double doubleResult = 0.0;
    bool boolResult = false;
    ASSERT_TRUE(buffer.Read(signedResult));
    ASSERT_TRUE(buffer.Read(unsignedResult));
    ASSERT_TRUE(buffer.Read(longResult));
    ASSERT_TRUE(buffer.Read(doubleResult));
    ASSERT_TRUE(buffer.Read(boolResult));
    EXPECT_EQ(signedResult, signedValue);
    EXPECT_EQ(unsignedResult, unsignedValue);
    EXPECT_EQ(longResult, longValue);
    EXPECT_DOUBLE_EQ(doubleResult, doubleValue);
    EXPECT_EQ(boolResult, boolValue);
}

/**
 * @tc.name:TemplatePodRoundTrip_001
 * @tc.desc:Verify a trivially copyable struct can be serialized by the template API.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, TemplatePodRoundTrip_001, TestSize.Level1)
{
    struct PacketHeader {
        uint32_t magic;
        uint16_t version;
        uint16_t flags;
    };
    const PacketHeader input { 0x4D4D49u, 1, 0x8000u };
    StreamBuffer buffer;
    ASSERT_TRUE(buffer.Write(input));
    PacketHeader output {};
    ASSERT_TRUE(buffer.Read(output));
    EXPECT_EQ(output.magic, input.magic);
    EXPECT_EQ(output.version, input.version);
    EXPECT_EQ(output.flags, input.flags);
}

/**
 * @tc.name:VectorRoundTrip_001
 * @tc.desc:Verify vector size and all elements are serialized and restored.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, VectorRoundTrip_001, TestSize.Level1)
{
    const std::vector<int32_t> input { 7, -3, 0, 1024 };
    StreamBuffer buffer;
    ASSERT_TRUE(buffer.Write(input));
    std::vector<int32_t> output;
    ASSERT_TRUE(buffer.Read(output));
    EXPECT_EQ(output, input);
    EXPECT_TRUE(buffer.IsEmpty());
}

/**
 * @tc.name:EmptyVectorRoundTrip_001
 * @tc.desc:Verify an empty vector round-trip uses only the size field.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, EmptyVectorRoundTrip_001, TestSize.Level1)
{
    const std::vector<int32_t> input;
    StreamBuffer buffer;
    ASSERT_TRUE(buffer.Write(input));
    EXPECT_EQ(buffer.Size(), sizeof(int32_t));
    std::vector<int32_t> output;
    ASSERT_TRUE(buffer.Read(output));
    EXPECT_TRUE(output.empty());
}

/**
 * @tc.name:VectorInvalidSize_001
 * @tc.desc:Verify negative and oversized vector length prefixes are rejected.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, VectorInvalidSize_001, TestSize.Level1)
{
    StreamBuffer negativeBuffer;
    ASSERT_TRUE(negativeBuffer.Write(static_cast<int32_t>(-1)));
    std::vector<int32_t> negativeOutput;
    EXPECT_FALSE(negativeBuffer.Read(negativeOutput));
    EXPECT_TRUE(negativeOutput.empty());

    StreamBuffer oversizedBuffer;
    ASSERT_TRUE(oversizedBuffer.Write(static_cast<int32_t>(MAX_VECTOR_SIZE + 1)));
    std::vector<int32_t> oversizedOutput;
    EXPECT_FALSE(oversizedBuffer.Read(oversizedOutput));
    EXPECT_TRUE(oversizedOutput.empty());
}

/**
 * @tc.name:VectorPartialReadFails_001
 * @tc.desc:Verify a truncated vector reports failure after available elements.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, VectorPartialReadFails_001, TestSize.Level1)
{
    StreamBuffer buffer;
    ASSERT_TRUE(buffer.Write(static_cast<int32_t>(3)));
    ASSERT_TRUE(buffer.Write(static_cast<int32_t>(11)));
    std::vector<int32_t> output;
    EXPECT_FALSE(buffer.Read(output));
    ASSERT_EQ(output.size(), 1U);
    EXPECT_EQ(output[0], 11);
    EXPECT_TRUE(buffer.ChkRWError());
}

/**
 * @tc.name:OperatorsRoundTrip_001
 * @tc.desc:Verify stream insertion and extraction operators chain correctly.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, OperatorsRoundTrip_001, TestSize.Level1)
{
    StreamBuffer buffer;
    buffer << static_cast<int32_t>(42) << static_cast<int16_t>(7) << "operator";
    int32_t intValue = 0;
    int16_t shortValue = 0;
    std::string stringValue;
    buffer >> intValue >> shortValue >> stringValue;
    EXPECT_EQ(intValue, 42);
    EXPECT_EQ(shortValue, 7);
    EXPECT_EQ(stringValue, "operator");
    EXPECT_TRUE(buffer.IsEmpty());
}

/**
 * @tc.name:ErrorStatusTransitions_001
 * @tc.desc:Verify read and write errors are sticky until reset or clean.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, ErrorStatusTransitions_001, TestSize.Level1)
{
    StreamBuffer buffer;
    char output[1] = {};
    EXPECT_FALSE(buffer.Read(output, sizeof(output)));
    EXPECT_EQ(buffer.GetErrorStatusRemark(), "READ_ERROR");
    EXPECT_FALSE(buffer.Write("x", 1));
    EXPECT_EQ(buffer.GetErrorStatusRemark(), "READ_ERROR");
    buffer.Reset();
    EXPECT_EQ(buffer.GetErrorStatusRemark(), "OK");
    EXPECT_FALSE(buffer.Write(nullptr, 1));
    EXPECT_EQ(buffer.GetErrorStatusRemark(), "WRITE_ERROR");
    EXPECT_FALSE(buffer.Read(output, sizeof(output)));
    EXPECT_EQ(buffer.GetErrorStatusRemark(), "WRITE_ERROR");
    buffer.Clean();
    EXPECT_EQ(buffer.GetErrorStatusRemark(), "OK");
}

/**
 * @tc.name:ReadBufBounds_001
 * @tc.desc:Verify ReadBuf returns null at and beyond the internal array boundary.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, ReadBufBounds_001, TestSize.Level1)
{
    StreamBufferUnitTest buffer;
    buffer.SetPositions(MAX_STREAM_BUF_SIZE, 0);
    EXPECT_NE(buffer.ReadBufUnitTest(), nullptr);
    buffer.SetPositions(MAX_STREAM_BUF_SIZE + 1, 0);
    EXPECT_EQ(buffer.ReadBufUnitTest(), nullptr);
    buffer.SetPositions(MAX_STREAM_BUF_SIZE + 2, 0);
    EXPECT_EQ(buffer.ReadBufUnitTest(), nullptr);
}

/**
 * @tc.name:UnreadAndAvailableBounds_001
 * @tc.desc:Verify unread and available sizes saturate at zero for invalid positions.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, UnreadAndAvailableBounds_001, TestSize.Level1)
{
    StreamBufferUnitTest buffer;
    buffer.SetPositions(10, 5);
    EXPECT_EQ(buffer.UnreadSize(), 0);
    buffer.SetPositions(0, MAX_STREAM_BUF_SIZE + 10);
    EXPECT_EQ(buffer.GetAvailableBufSize(), 0);
}

/**
 * @tc.name:WriteBufTracksWritePosition_001
 * @tc.desc:Verify WriteBuf always points to the current write position.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, WriteBufTracksWritePosition_001, TestSize.Level1)
{
    StreamBuffer buffer;
    EXPECT_EQ(buffer.WriteBuf(), buffer.Data());
    ASSERT_TRUE(buffer.Write("abc", 3));
    EXPECT_EQ(buffer.WriteBuf(), buffer.Data() + 3);
    ASSERT_TRUE(buffer.Write("de", 2));
    EXPECT_EQ(buffer.WriteBuf(), buffer.Data() + 5);
}

/**
 * @tc.name:SequentialReads_001
 * @tc.desc:Verify multiple values can be read sequentially from one buffer.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(StreamBufferTest, SequentialReads_001, TestSize.Level1)
{
    StreamBuffer buffer;
    ASSERT_TRUE(buffer.Write(static_cast<int32_t>(1)));
    ASSERT_TRUE(buffer.Write(static_cast<int32_t>(2)));
    ASSERT_TRUE(buffer.Write(static_cast<int32_t>(3)));
    for (int32_t expected = 1; expected <= 3; ++expected) {
        int32_t actual = 0;
        ASSERT_TRUE(buffer.Read(actual));
        EXPECT_EQ(actual, expected);
    }
    EXPECT_TRUE(buffer.IsEmpty());
    int32_t unused = 0;
    EXPECT_FALSE(buffer.Read(unused));
}
} // namespace MMI
} // namespace OHOS
