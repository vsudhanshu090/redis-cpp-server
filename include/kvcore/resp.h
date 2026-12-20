#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

using namespace std;

/*
RESP = Redis serialization protocol
Parses incoming RESP bytes

$5\r\nHELLO\r\n
---RESP2 PARSER---
1. Take input from Buffer::view()
2. Read the prefix ($ OR * etc.) so we know its a bulk string
3. Read the bytes until CRLF (\r\n), we obtain 5
4. Validate the length (is it a valid integer?)
5. Check wheter the payload is complete (HELLO) + 2 trailing bytes for CRLF (\r\n)
6. Consume the payload and return the value (HELLO)

IMPORTANT: If the payload is incomplete (HEL), it should return Incomplete and we will wait for more bytes
*/

namespace kv {

enum class ParseStatus {
    Complete,
    Incomplete,
    Error
};

enum class RespType {
    SimpleString,
    Error,
    Integer,
    BulkString,
    Array
};

struct RespValue {
    RespType type;
    string str;
    int64_t integer = 0;
    vector<RespValue> elements;
};

struct ParseResult {
    ParseStatus status = ParseStatus::Incomplete;
    size_t consumed = 0;
    RespValue value;
    string error;
};

constexpr int64_t maxBulkLength = 512 * 1024 * 1024;
constexpr long long maxArrayLength = 1'000'000;

ParseResult parse_command(string_view input);

}