#pragma once

#include <cstddef>
#include <string>
#include <string_view>

using namespace std;

/*
---THE BUFFER WORKFLOW---
1. read_some() : read some bytes from TCP
2. append() : append received bytes to existing data
3. RESP parser : try to parse a complete command
4. consume() : remove the bytes belonging to the parsed command
5. execute the command
*/

namespace kv {

class Buffer {
private:
    string data;
    size_t read_pos = 0;

    // Remove the consumed prefix to reclaim space
    void compact();

public:
    // Append newly received bytes to the end of the buffer
    void append(const char* bytes, size_t len);

    // Consume n bytes starting from read_pos. Throws out_of_range if n exceeds readable_size()
    void consume(size_t n);

    // Return a non-owning view of unread bytes
    string_view view() const;

    // Number of unread bytes
    size_t readable_size() const;

    // Whether there are any unread bytes
    bool empty() const;
};

}

