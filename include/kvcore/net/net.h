#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <sys/types.h>

#include "kvcore/net/fd.h"

using namespace std;

/*
---THE TCP COMMUNICATION---
1. The server creates a socket using create_listener
2. The server associates it with an IP address and port
3. A client connects to that address and port. The server accepts via accept_client
4. The operating system establishes a TCP connection
5. Both sides can send and receive bytes via read_some and write_all
*/

namespace kv {

// Creates a listening socket and throws std::runtime_error on failure
Fd create_listener(uint16_t port);

// Gives a connection socket. Returns an invalid Fd if accept fails for a reason other than EINTR
Fd accept_client(const Fd& listener);

// Returns bytes read, 0 on EOF, -1 on error. Retries on EINTR
ssize_t read_some(const Fd& fd, char* buf, size_t cap);

// Sends bytes, looping over partial writes. Returns false on error
bool write_all(const Fd& fd, string_view data);

// EVENT LOOP : Turns on O_NONBLOCK
void set_nonblocking(const Fd& fd);

// EVENT LOOP : Sends as much as the kernel will take right now
ssize_t write_some(const Fd& fd, string_view data);

}