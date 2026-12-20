#include "kvcore/resp.h"

#include <charconv>
#include <string>

/*
RESP = Resis serialization protocol
It is the protocol redis uses to communicate between clients and servers
"SET 101:username Sudhanshu" in RESP is:
*3\r\n
$3\r\n
SET\r\n
$12\r\n
101:username\r\n
$9\r\n
Sudhanshu\r\n

RESP2 has 5 fundamental types
1. + Simple string
+OK\r\n

2. - Error
-ERR unknown command\r\n

3. : Integer
:1000\r\n

4. $ Bulk string
$5\r\nHello\r\n

5. * Array
*2\r\n$3\r\nGET\r\n$3\r\nkey\r\n

\r = carriage return (CR)
\n = line feed (LF)
*/

namespace {

enum class LineStatus {
    Found,
    Incomplete,
    TooLong
};

LineStatus read_line(string_view input, size_t pos, string_view& line, size_t& next) {
    constexpr size_t MAX_LINE_LENGTH = 64;
    size_t found = input.find("\r\n", pos);
    
    // No complete CRLF found
    if (found == string_view::npos) {       
        if (input.size()-pos > MAX_LINE_LENGTH)
            return LineStatus::TooLong;
        return LineStatus::Incomplete;
    }

    // CRLF was found
    line = input.substr(pos, found-pos);
    next = found + 2;
    return LineStatus::Found;
}

/* 
stoll has drawbacks, throws itself and can parse "123abc" to 123

errc{} means success
errc::invalid_argument means no valid integer was found
errc::result_out_of_range means the number is out of destination range (int64_t in our case)

ptr is the pointer where parsing stops
*/
bool parse_int64(string_view input, int64_t& value){
    if (input.empty())
        return false;
    auto [ptr, ec] = from_chars(input.data(), input.data()+input.size(), value);
    return ec == errc{} && ptr == input.data()+input.size();
}

};

namespace kv {

ParseResult parse_value(string_view input, size_t& pos);
ParseResult parse_simple_string(string_view input, size_t& pos, RespType type, char expected_prefix);
ParseResult parse_integer(string_view input, size_t& pos);
ParseResult parse_bulk_string(string_view input, size_t& pos);
ParseResult parse_array(string_view input, size_t& pos);

ParseResult make_result(ParseStatus status) {
    ParseResult result;
    result.status = status;
    return result;
}

ParseResult parse_value(string_view input, size_t& pos) {
    if (input.empty() || pos >= input.size())
        return make_result(ParseStatus::Incomplete);
    
    switch (input[pos]) {
        case '+':
            return parse_simple_string(input, pos, RespType::SimpleString, '+');
        case '-':
            return parse_simple_string(input, pos, RespType::Error, '-');
        case ':':
            return parse_integer(input, pos);
        case '$':
            return parse_bulk_string(input, pos);
        case '*':
            return parse_array(input, pos);
        default:
            return make_result(ParseStatus::Error);
    }
}

ParseResult parse_command(string_view input) {
    size_t pos = 0;
    return parse_value(input, pos);
}

ParseResult parse_simple_string(string_view input, size_t& pos, RespType type, char expected_prefix) {
    size_t start = pos;
    string_view line;
    size_t next = 0;

    if (input[pos] != expected_prefix)
        return make_result(ParseStatus::Error);

    LineStatus result = read_line(input, pos+1, line, next);
    if (result == LineStatus::TooLong)
        return make_result(ParseStatus::Error);
    if (result == LineStatus::Incomplete)
        return make_result(ParseStatus::Incomplete);
    
    RespValue value;
    value.type = type;
    value.str = string(line);

    pos = next;
    return {
        ParseStatus::Complete,
        pos-start,
        move(value),
        {}
    };
}

ParseResult parse_integer(string_view input, size_t& pos) {
    size_t start = pos;
    string_view line;
    size_t next = 0;

    if (input[pos] != ':')
        return make_result(ParseStatus::Error);

    LineStatus result = read_line(input, pos+1, line, next);
    if (result == LineStatus::TooLong)
        return make_result(ParseStatus::Error);
    if (result == LineStatus::Incomplete)
        return make_result(ParseStatus::Incomplete);
    
    int64_t number = 0;
    if (!parse_int64(line, number))
        return make_result(ParseStatus::Error);
    
    RespValue value;
    value.type = RespType::Integer;
    value.integer = number;

    pos = next;
    return {
        ParseStatus::Complete,
        pos - start,
        move(value),
        {}
    };
}

ParseResult parse_bulk_string(string_view input, size_t& pos) {
    size_t start = pos;
    string_view line;
    size_t next = 0;

    if (input[pos] != '$')
        return make_result(ParseStatus::Error);

    LineStatus result = read_line(input, pos+1, line, next);
    if (result == LineStatus::TooLong)
        return make_result(ParseStatus::Error);
    if (result == LineStatus::Incomplete)
        return make_result(ParseStatus::Incomplete);
    
    int64_t length = 0;
    if (!parse_int64(line, length) || length<0 || length>maxBulkLength)
        return make_result(ParseStatus::Error);

    size_t available = input.size() - next;
    size_t payload_length = static_cast<size_t>(length);
    if (available < payload_length || available - payload_length < 2)
        return make_result(ParseStatus::Incomplete);
    
    size_t payload_end = next + payload_length;
    if (input[payload_end]!='\r' || input[payload_end+1]!='\n')
        return make_result(ParseStatus::Error);
    
    RespValue value;
    value.type = RespType::BulkString;
    value.str = string(input.substr(next, payload_length));

    pos = payload_end + 2;
    return {
        ParseStatus::Complete,
        pos - start,
        move(value),
        {}
    };
}

ParseResult parse_array(string_view input, size_t& pos) {
    size_t start = pos;
    string_view line;
    size_t next = 0;

    if (input[pos] != '*')
        return make_result(ParseStatus::Error);

    LineStatus result = read_line(input, pos+1, line, next);
    if (result == LineStatus::TooLong)
        return make_result(ParseStatus::Error);
    if (result == LineStatus::Incomplete)
        return make_result(ParseStatus::Incomplete);

    int64_t count = 0;
    if (!parse_int64(line, count) || count<0 || count>maxArrayLength)
        return make_result(ParseStatus::Error);
    
    RespValue value;
    value.type = RespType::Array;

    size_t cursor = next;
    //Parse exactly count elements
    for (int i{};i<count;i++) {
        ParseResult child = parse_value(input, cursor);
        if (child.status != ParseStatus::Complete)
            return child;
        value.elements.push_back(move(child.value));
    }
    
    pos = cursor;
    return {
        ParseStatus::Complete,
        pos - start,
        move(value),
        {}
    };
}

}