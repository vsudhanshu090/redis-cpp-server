#pragma once

#include "kvcore/storage/keyspace.h"
#include "kvcore/protocol/resp.h"

#include <string>
#include <vector>

using namespace std;

namespace kv {

const int64_t max_ttl_ms = 1'000'000'000'000'000;

// The command handler should use a common context i.e keyspace (db)
struct Context {
    Keyspace& keyspace;
    string& out;
};

using Handler = void (*)(Context& ctx, const vector<string>& args);

// One row of the provided commands eg. SET name sudhanshu
// arity is the number of args, -2 means at least 2
struct Command {
    string command_name;
    Handler handler;
    int arity;
    bool is_write;
};

bool parse_command_args(const RespValue& value, vector<string>& args, string& error);

// Finds the command in the table, checks arity, runs its handler
void dispatch_command(const vector<string>& args, Keyspace& keyspace, string& out);

}