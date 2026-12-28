#include <gtest/gtest.h>
#include <kvcore/net/buffer.h>

#include <string>

using namespace std;

TEST(Buffer, AppendThenView) {
    kv::Buffer buffer;
    buffer.append("hello", 5);
    EXPECT_EQ(buffer.view(), "hello");
    EXPECT_EQ(buffer.readable_size(), 5u);
    EXPECT_FALSE(buffer.empty());
}

TEST(Buffer, ConsumePartial) {
    kv::Buffer buffer;
    buffer.append("hello", 5);
    buffer.consume(2);
    EXPECT_EQ(buffer.view(), "llo");
    EXPECT_EQ(buffer.readable_size(), 3u);
}

TEST(Buffer, ConsumeAllResets) {
    kv::Buffer buffer;
    buffer.append("hello", 5);
    buffer.consume(5);
    EXPECT_TRUE(buffer.empty());
    buffer.append("x", 1);
    EXPECT_EQ(buffer.view(), "x");
}

TEST(Buffer, AppendAfterConsume) {
    kv::Buffer buffer;
    buffer.append("abc", 3);
    buffer.consume(1);
    buffer.append("def", 3);
    EXPECT_EQ(buffer.view(), "bcdef");
}

TEST(Buffer, CompactionKeepsData) {
    string data;
    for (int i = 0; i < 10000; i++) {
        data.push_back(static_cast<char>('a' + i % 26));
    }

    kv::Buffer buffer;
    buffer.append(data.data(), data.size());
    buffer.consume(6000);

    EXPECT_EQ(buffer.readable_size(), 4000u);
    EXPECT_EQ(buffer.view(), string_view(data).substr(6000));
}
