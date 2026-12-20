#pragma once

#include "kvcore/resp.h"

#include <string>
#include <vector>

using namespace std;

namespace kv {

bool parse_command_args(const RespValue& value, vector<string>& args, string& error);

void dispatch_command(const vector<string>& args, string& out);

}