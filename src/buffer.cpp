#include "kvcore/buffer.h"

#include <stdexcept>
#include <string_view>

/*
Now, we have to turn the bytes received from a TCP connection into redis commands
TCP guarentees ordered stream of bytes, but isn't responsible for message boundaries

Now since the messages come in multiple reads, we need to store the previous bytes somewhere
Thats where Buffer comes in
*/

namespace kv {

void Buffer::append(const char* bytes, size_t len) {
    if (len == 0)
        return;
    data.append(bytes, len);
}

void Buffer::consume(size_t n) {
    if (n > readable_size()) {
        throw out_of_range("Buffer::consume() too many bytes");
    }
    read_pos += n;
    compact();
}

string_view Buffer::view() const {
    return string_view(data.data()+read_pos, readable_size());
}

size_t Buffer::readable_size() const {
    return data.size() - read_pos;
}

bool Buffer::empty() const {
    return readable_size() == 0;
}

void Buffer::compact() {
    if (read_pos == 0)
        return;

    //everything has been read
    if (read_pos == data.size()) {
        data.clear();
        read_pos = 0;
    }
    //atleast 4KB has been consumed OR atleast half of the stored data is consumed
    else if (read_pos >= 4096 && read_pos >= data.size()/2) {
        data.erase(0, read_pos);
        read_pos = 0;
    }
}

}