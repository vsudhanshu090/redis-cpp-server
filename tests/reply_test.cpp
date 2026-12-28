#include <gtest/gtest.h>
#include <kvcore/protocol/reply.h>

#include <string>

using namespace std;

TEST(Reply, Simple) {
    string out;
    kv::write_simple(out, "OK");
    EXPECT_EQ(out, "+OK\r\n");
}

TEST(Reply, Error) {
    string out;
    kv::write_error(out, "ERR bad");
    EXPECT_EQ(out, "-ERR bad\r\n");
}

TEST(Reply, Integer) {
    string out;
    kv::write_integer(out, 42);
    kv::write_integer(out, -7);
    EXPECT_EQ(out, ":42\r\n:-7\r\n");
}

TEST(Reply, Bulk) {
    string out;
    kv::write_bulk(out, "hello");
    EXPECT_EQ(out, "$5\r\nhello\r\n");
}

TEST(Reply, BulkWithBinaryData) {
    string out;
    kv::write_bulk(out, string_view("a\0b", 3));
    EXPECT_EQ(out, string("$3\r\na\0b\r\n", 9));
}

TEST(Reply, Null) {
    string out;
    kv::write_null(out);
    EXPECT_EQ(out, "$-1\r\n");
}

TEST(Reply, ArrayHeader) {
    string out;
    kv::write_array_header(out, 3);
    EXPECT_EQ(out, "*3\r\n");
}

TEST(Reply, AppendsToExistingOutput) {
    string out = "+A\r\n";
    kv::write_simple(out, "B");
    EXPECT_EQ(out, "+A\r\n+B\r\n");
}
