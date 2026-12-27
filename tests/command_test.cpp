#include <gtest/gtest.h>
#include <kvcore/command.h>
#include <kvcore/resp.h>

#include <string>
#include <vector>

using namespace std;

namespace {

string run(const vector<string>& args) {
    kv::Keyspace keyspace;
    string out;
    kv::dispatch_command(args, keyspace, out);
    return out;
}

}

TEST(Command, Ping) {
    EXPECT_EQ(run({"PING"}), "+PONG\r\n");
}

TEST(Command, PingIsCaseInsensitive) {
    EXPECT_EQ(run({"ping"}), "+PONG\r\n");
}

TEST(Command, PingWithArgumentEchoesIt) {
    EXPECT_EQ(run({"PING", "hi"}), "$2\r\nhi\r\n");
}

TEST(Command, PingWithTooManyArguments) {
    EXPECT_EQ(run({"PING", "a", "b"}), "-ERR wrong number of arguments for 'ping' command\r\n");
}

TEST(Command, Echo) {
    EXPECT_EQ(run({"ECHO", "hey"}), "$3\r\nhey\r\n");
}

TEST(Command, EchoWithoutArgument) {
    EXPECT_EQ(run({"ECHO"}), "-ERR wrong number of arguments for 'echo' command\r\n");
}

TEST(Command, UnknownCommand) {
    EXPECT_EQ(run({"FOO"}), "-ERR unknown command 'FOO'\r\n");
}

TEST(CommandArgs, AcceptsArrayOfBulkStrings) {
    kv::ParseResult parsed = kv::parse_command("*2\r\n$4\r\nECHO\r\n$2\r\nhi\r\n");
    ASSERT_EQ(parsed.status, kv::ParseStatus::Complete);

    vector<string> args;
    string error;
    ASSERT_TRUE(kv::parse_command_args(parsed.value, args, error));
    EXPECT_EQ(args, (vector<string>{"ECHO", "hi"}));
}

TEST(CommandArgs, RejectsNonArray) {
    kv::ParseResult parsed = kv::parse_command("+OK\r\n");
    ASSERT_EQ(parsed.status, kv::ParseStatus::Complete);

    vector<string> args;
    string error;
    EXPECT_FALSE(kv::parse_command_args(parsed.value, args, error));
}

TEST(CommandArgs, RejectsNonBulkElement) {
    kv::ParseResult parsed = kv::parse_command("*1\r\n:5\r\n");
    ASSERT_EQ(parsed.status, kv::ParseStatus::Complete);

    vector<string> args;
    string error;
    EXPECT_FALSE(kv::parse_command_args(parsed.value, args, error));
}
