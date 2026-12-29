#include "kvcore/commands/command.h"
#include "kvcore/protocol/reply.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <vector>
#include <charconv>

namespace {

string to_upper(string command) {
    transform(
        command.begin(), 
        command.end(), 
        command.begin(), 
        [](unsigned char c) {
            return static_cast<char>(toupper(c));
        }
    );
    return command;
}

void write_wrong_arity(string& out, const string& name) {
    kv::write_error(out, "ERR wrong number of arguments for '" + name + "' command");
}

void write_invalid_expire(string& out, const string& name) {
    kv::write_error(out, "ERR invalid expire time in '" + name + "' command");
}

bool parse_integer(const string& text, int64_t& value) {
    const char* end = text.data() + text.size();
    auto [ptr, ec] = from_chars(text.data(), end, value);
    return ec == errc{} && ptr == end;
}

bool to_ttl_ms(int64_t amount, int64_t unit_ms, int64_t& ttl_ms) {
    if (amount > kv::max_ttl_ms/unit_ms || amount < -kv::max_ttl_ms/unit_ms)
        return false;
    ttl_ms = amount * unit_ms;
    return true;
}

void ping_command(kv::Context& ctx, const vector<string>& args) {
    if (args.size() > 2) {
        write_wrong_arity(ctx.out, "PING");
        return;
    }
    if (args.size() == 2) {
        kv::write_bulk(ctx.out, args[1]);
        return;
    }
    kv::write_simple(ctx.out, "PONG");
}

void echo_command(kv::Context& ctx, const vector<string>& args) {
    if (args.size() != 2) {
        write_wrong_arity(ctx.out, "ECHO");
        return;
    }
    kv::write_bulk(ctx.out, args[1]);
}

void get_command(kv::Context& ctx, const vector<string>& args) {
    const string* value = ctx.keyspace.get(args[1]);
    if (value == nullptr) {
        kv::write_null(ctx.out);
        return;
    }
    kv::write_bulk(ctx.out, *value);
}

void set_command(kv::Context& ctx, const vector<string>& args) {
    if (args.size() == 3) {
        ctx.keyspace.set(args[1], args[2]);
        kv::write_simple(ctx.out, "OK");
        return;
    }

    string option = to_upper(args[3]);
    if (args.size() != 5 || (option!="EX" && option!="PX")) {
        kv::write_error(ctx.out, "ERR syntax error");
        return;
    }

    int64_t amount = 0;
    if (!parse_integer(args[4], amount)) {
        kv::write_error(ctx.out, "ERR value is not an integer or out of range");
        return;
    }

    int64_t unit_ms = 1;
    if (option == "EX")
        unit_ms = 1000;

    int64_t ttl_ms = 0;
    if (amount<=0 || !to_ttl_ms(amount, unit_ms, ttl_ms)) {
        write_invalid_expire(ctx.out, "SET");
        return;
    }
    
    ctx.keyspace.set(args[1], args[2]);
    ctx.keyspace.expire_in(args[1], ttl_ms);
    kv::write_simple(ctx.out, "OK");
}

void expire_key(kv::Context& ctx, const vector<string>& args, const string& name, int64_t unit_ms) {
    int64_t amount = 0;
    if (!parse_integer(args[4], amount)) {
        kv::write_error(ctx.out, "ERR value is not an integer or out of range");
        return;
    }

    int64_t ttl_ms = 0;
    if (amount<=0 || !to_ttl_ms(amount, unit_ms, ttl_ms)) {
        write_invalid_expire(ctx.out, "SET");
        return;
    }

    int64_t changed = 0;
    if (ctx.keyspace.expire_in(args[1], ttl_ms))
        changed = 1;
    kv::write_integer(ctx.out, changed);
}

void expire_command(kv::Context& ctx, const vector<string>& args) {
    expire_key(ctx, args, "EXPIRE", 1000);
}

void pexpire_command(kv::Context& ctx, const vector<string>& args) {
    expire_key(ctx, args, "PEXPIRE", 1);
}

void ttl_command(kv::Context& ctx, const vector<string>& args) {
    int64_t left_ms = ctx.keyspace.ttl(args[1]);
    if (left_ms < 0)
        kv::write_integer(ctx.out, left_ms);
    else
        kv::write_integer(ctx.out, (left_ms + 500) / 1000);
}

void pttl_command(kv::Context& ctx, const vector<string>& args) {
    kv::write_integer(ctx.out, ctx.keyspace.ttl(args[1]));
}

void persist_command(kv::Context& ctx, const vector<string>& args) {
    int64_t removed = 0;
    if (ctx.keyspace.persist(args[1]))
        removed = 1;
    kv::write_integer(ctx.out, removed);
}

void del_command(kv::Context& ctx, const vector<string>& args) {
    int64_t removed = 0;
    for (size_t i=1;i<args.size();i++) {
        if (ctx.keyspace.erase(args[i]))
            removed++;
    }
    kv::write_integer(ctx.out, removed);
}

void exists_command(kv::Context& ctx, const vector<string>& args) {
    int64_t found = 0;
    for (size_t i=1;i<args.size();i++) {
        if (ctx.keyspace.contains(args[i]))
            found++;
    }
    kv::write_integer(ctx.out, found);
}

void dbsize_command(kv::Context& ctx, const vector<string>&) {
    kv::write_integer(ctx.out, static_cast<int64_t>(ctx.keyspace.size()));
}

void flushall_command(kv::Context& ctx, const vector<string>&) {
    ctx.keyspace.clear();
    kv::write_simple(ctx.out, "OK");
}

void command_command(kv::Context& ctx, const vector<string>&) {
    kv::write_array_header(ctx.out, 0);
}

vector<kv::Command> commands = {
    {"PING", ping_command, -1, false},
    {"GET", get_command, 2, false},
    {"SET", set_command, 3, true},
    {"DEL", del_command, -2, true},
    {"EXPIRE", expire_command, 3, true},
    {"PEXPIRE", pexpire_command, 3, true},
    {"TTL", ttl_command, 2, false},
    {"PTTL", pttl_command, 2, false},
    {"PERSIST", persist_command, 2, false},
    {"EXISTS", exists_command, -2, false},
    {"ECHO", echo_command, 2, false},
    {"DBSIZE", dbsize_command, 1, false},
    {"FLUSHALL", flushall_command, 1, true},
    {"COMMAND", command_command, -1, false}
};

bool arity_matches(int expected, size_t actual) {
    if (expected >= 0)
        return static_cast<size_t>(expected) == actual;
    return actual >= static_cast<size_t>(-expected);
}

}

namespace kv {

bool parse_command_args(const RespValue& value, vector<string>& args, string& error) {
    args.clear();
    error.clear();

    if (value.type != RespType::Array) {
        error = "Command must be an array";
        return false;
    }

    if (value.elements.empty()) {
        error = "Empty command";
        return false;
    }

    for (const RespValue& element : value.elements) {
        if (element.type != RespType::BulkString) {
            error = "Command arguments must be bulk strings";
            return false;
        }
        args.push_back(element.str);
    }
    return true;
}

void dispatch_command(const vector<string>& args, Keyspace& keyspace, string& out) {
    string name = to_upper(args[0]);
    for (Command& command : commands) {
        if (name == command.command_name) {
            if (!arity_matches(command.arity, args.size())) {
                write_wrong_arity(out, name);
                return;
            }
            Context ctx{keyspace, out};
            command.handler(ctx, args);
            return;
        }
    }
    write_error(out, "ERR unknown command '" + args[0] + "'");
}

}