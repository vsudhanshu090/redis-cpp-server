#include <gtest/gtest.h>
#include <kvcore/protocol/resp.h>

#include <string>
#include <string_view>

using namespace std;

TEST(RespParser, SplitAtEveryPoint) {
    const string cmd = "*2\r\n$4\r\nECHO\r\n$5\r\nhello\r\n";

    for (size_t i = 0; i < cmd.size(); i++) {
        kv::ParseResult partial = kv::parse_command(string_view(cmd).substr(0, i));
        EXPECT_EQ(partial.status, kv::ParseStatus::Incomplete) << "split at " << i;
    }

    kv::ParseResult full = kv::parse_command(cmd);
    ASSERT_EQ(full.status, kv::ParseStatus::Complete);
    EXPECT_EQ(full.consumed, cmd.size());
    ASSERT_EQ(full.value.type, kv::RespType::Array);
    ASSERT_EQ(full.value.elements.size(), 2u);
    EXPECT_EQ(full.value.elements[0].str, "ECHO");
    EXPECT_EQ(full.value.elements[1].str, "hello");
}

TEST(RespParser, Pipelining) {
    const string first = "*1\r\n$4\r\nPING\r\n";
    const string second = "*2\r\n$4\r\nECHO\r\n$2\r\nhi\r\n";
    const string third = "*1\r\n$4\r\nPING\r\n";
    string input = first + second + third;
    string_view rest = input;

    kv::ParseResult a = kv::parse_command(rest);
    ASSERT_EQ(a.status, kv::ParseStatus::Complete);
    EXPECT_EQ(a.consumed, first.size());
    rest.remove_prefix(a.consumed);

    kv::ParseResult b = kv::parse_command(rest);
    ASSERT_EQ(b.status, kv::ParseStatus::Complete);
    EXPECT_EQ(b.consumed, second.size());
    EXPECT_EQ(b.value.elements[1].str, "hi");
    rest.remove_prefix(b.consumed);

    kv::ParseResult c = kv::parse_command(rest);
    ASSERT_EQ(c.status, kv::ParseStatus::Complete);
    EXPECT_EQ(c.consumed, third.size());
    rest.remove_prefix(c.consumed);

    EXPECT_TRUE(rest.empty());
}

TEST(RespParser, TrailingBytesNotConsumed) {
    const string first = "*1\r\n$4\r\nPING\r\n";
    string input = first + "*1\r\n$4\r\nPI";

    kv::ParseResult result = kv::parse_command(input);
    ASSERT_EQ(result.status, kv::ParseStatus::Complete);
    EXPECT_EQ(result.consumed, first.size());
}

TEST(RespParser, BinarySafety) {
    const string payload("a\r\n\0b", 5);
    string input = "*1\r\n$5\r\n" + payload + "\r\n";

    kv::ParseResult result = kv::parse_command(input);
    ASSERT_EQ(result.status, kv::ParseStatus::Complete);
    ASSERT_EQ(result.value.elements.size(), 1u);
    EXPECT_EQ(result.value.elements[0].str, payload);
}

TEST(RespParser, EmptyInputIncomplete) {
    kv::ParseResult result = kv::parse_command("");
    EXPECT_EQ(result.status, kv::ParseStatus::Incomplete);
}

TEST(RespParser, MalformedInputIsError) {
    const string cases[] = {
        "x",
        "*abc\r\n",
        "*-1\r\n",
        "*2000000\r\n",
        "*1\r\n?5\r\n",
        "*1\r\n$-1\r\n",
        "*1\r\n$600000000\r\n",
        "*1\r\n$3\r\nabcXY",
        string("*") + string(100, '1'),
    };

    for (const string& input : cases) {
        kv::ParseResult result = kv::parse_command(input);
        EXPECT_EQ(result.status, kv::ParseStatus::Error) << "input: " << input;
    }
}
