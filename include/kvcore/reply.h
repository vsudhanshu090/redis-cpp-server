#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

using namespace std;

/*
Serializes outgoing RESP bytes
*/

namespace kv {

// +<text>\r\n
void write_simple(string& out, string_view text);

// -<text>\r\n
void write_error(string& out, string_view text);

// :<value>\r\n
void write_integer(string& out, int64_t value);

// $5\r\nHELLO\r\n
void write_bulk(string& out, string_view data);

// $-1\r\n
void write_null(string& out);

// *2\r\n$3\r\nGET\r\n$3\r\nkey\r\n
void write_array_header(string& out, size_t count);

}