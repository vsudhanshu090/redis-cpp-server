#include "kvcore/protocol/reply.h"

#include <charconv>
#include <stdexcept>
#include <string>

namespace kv {

void write_simple(string& out, string_view text) {
    out.push_back('+');
    out.append(text);
    out.append("\r\n");
}

void write_error(string& out, string_view text) {
    out.push_back('-');
    out.append(text);
    out.append("\r\n");
}

void write_integer(string& out, int64_t value) {
    char buffer[64];
    auto [ptr, ec] = to_chars(buffer, buffer+sizeof(buffer), value);
    if (ec != errc{})
        throw runtime_error("integer conversion failed");

    out.push_back(':');
    out.append(buffer, ptr);
    out.append("\r\n");
}

void write_bulk(string& out, string_view data) {
    out.push_back('$');
    out.append(to_string(data.size()));
    out.append("\r\n");
    out.append(data);
    out.append("\r\n");
}

void write_null(string& out) {
    out.append("$-1\r\n");
}

void write_array_header(string& out, size_t count) {
    char buffer[64];
    auto [ptr, ec] = to_chars(buffer, buffer+sizeof(buffer), count);
    if (ec != errc{})
        throw runtime_error("integer conversion failed");

    out.push_back('*');
    out.append(buffer, ptr);
    out.append("\r\n");
}

}