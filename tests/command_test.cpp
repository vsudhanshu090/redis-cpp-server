#include <gtest/gtest.h>
#include <kvcore/commands/command.h>
#include <kvcore/protocol/resp.h>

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

// Runs commands one after another on the same keyspace and returns the last reply
string run_all(const vector<vector<string>>& commands) {
    kv::Keyspace keyspace;
    string out;
    for (const vector<string>& args : commands) {
        out.clear();
        kv::dispatch_command(args, keyspace, out);
    }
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
    EXPECT_EQ(run({"PING", "a", "b"}), "-ERR wrong number of arguments for 'PING' command\r\n");
}

TEST(Command, Echo) {
    EXPECT_EQ(run({"ECHO", "hey"}), "$3\r\nhey\r\n");
}

TEST(Command, EchoWithoutArgument) {
    EXPECT_EQ(run({"ECHO"}), "-ERR wrong number of arguments for 'ECHO' command\r\n");
}

TEST(Command, UnknownCommand) {
    EXPECT_EQ(run({"FOO"}), "-ERR unknown command 'FOO'\r\n");
}

TEST(Command, GetMissingKeyIsNull) {
    EXPECT_EQ(run({"GET", "nope"}), "$-1\r\n");
}

TEST(Command, SetThenGet) {
    EXPECT_EQ(run({"SET", "name", "redis"}), "+OK\r\n");
    EXPECT_EQ(run_all({{"SET", "name", "redis"}, {"GET", "name"}}), "$5\r\nredis\r\n");
}

TEST(Command, SetOverwrites) {
    EXPECT_EQ(run_all({{"SET", "k", "old"}, {"SET", "k", "new"}, {"GET", "k"}}), "$3\r\nnew\r\n");
}

TEST(Command, EmptyValueIsNotNull) {
    EXPECT_EQ(run_all({{"SET", "k", ""}, {"GET", "k"}}), "$0\r\n\r\n");
}

TEST(Command, KeysAreCaseSensitive) {
    EXPECT_EQ(run_all({{"SET", "name", "redis"}, {"GET", "NAME"}}), "$-1\r\n");
}

TEST(Command, DelCountsRemovedKeys) {
    EXPECT_EQ(run_all({{"SET", "a", "1"}, {"SET", "b", "2"}, {"DEL", "a", "a", "b", "nope"}}), ":2\r\n");
    EXPECT_EQ(run_all({{"SET", "a", "1"}, {"DEL", "a"}, {"GET", "a"}}), "$-1\r\n");
}

TEST(Command, ExistsCountsRepeatedKeys) {
    EXPECT_EQ(run_all({{"SET", "a", "1"}, {"EXISTS", "a", "a", "nope"}}), ":2\r\n");
}

TEST(Command, DbsizeAndFlushall) {
    EXPECT_EQ(run_all({{"SET", "a", "1"}, {"SET", "b", "2"}, {"DBSIZE"}}), ":2\r\n");
    EXPECT_EQ(run_all({{"SET", "a", "1"}, {"FLUSHALL"}}), "+OK\r\n");
    EXPECT_EQ(run_all({{"SET", "a", "1"}, {"FLUSHALL"}, {"DBSIZE"}}), ":0\r\n");
    EXPECT_EQ(run_all({{"SET", "a", "1"}, {"DEL", "a"}, {"DBSIZE"}}), ":0\r\n");
}

TEST(Command, CommandReturnsEmptyArray) {
    EXPECT_EQ(run({"COMMAND", "DOCS"}), "*0\r\n");
}

// One error and nothing else: the handler must not run after an arity error
TEST(Command, WrongArityOnlyWritesTheError) {
    EXPECT_EQ(run({"GET"}), "-ERR wrong number of arguments for 'GET' command\r\n");
    EXPECT_EQ(run({"SET", "a"}), "-ERR wrong number of arguments for 'SET' command\r\n");
    EXPECT_EQ(run({"SET", "a", "1", "extra"}), "-ERR wrong number of arguments for 'SET' command\r\n");
    EXPECT_EQ(run({"DEL"}), "-ERR wrong number of arguments for 'DEL' command\r\n");
    EXPECT_EQ(run({"DBSIZE", "extra"}), "-ERR wrong number of arguments for 'DBSIZE' command\r\n");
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
