#include "kvcore/command.h"
#include "kvcore/reply.h"

#include <algorithm>
#include <string>
#include <vector>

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

void dispatch_command(const vector<string>& args, string& out) {
    string command = to_upper(args[0]);
    if (command == "PING") {
        if (args.size() == 1)
            write_simple(out, "PONG");
        else if (args.size() == 2) 
            write_bulk(out, args[1]);
        else
            write_error(out, "ERR wrong number of arguments for 'ping' command");
    }
    else if (command == "ECHO") {
        if (args.size() != 2) {
            write_error(out, "ERR wrong number of arguments for 'echo' command");
            return;
        }
        write_bulk(out, args[1]);
    }
    else {
        write_error(out, "ERR unknown command '" + args[0] + "'");
    }
}

}