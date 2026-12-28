# `net`: sockets

**Files:** `include/kvcore/net/net.h`, `src/net/net.cpp` · **Uses:** [`fd`](fd.md) · **Used by:** [`server`](server.md), [`main`](main.md)

## Purpose

Small functions that wrap the socket system calls, so the rest of the code never touches `sockaddr`,
`errno`, or retry loops.

| Function | Returns | Failure behavior |
| --- | --- | --- |
| `create_listener(port)` | `Fd` of a listening socket | Throws `std::runtime_error` |
| `accept_client(listener)` | `Fd` of a connected client | Returns an invalid `Fd` |
| `read_some(fd, buf, cap)` | Bytes read, `0` on EOF, `-1` on error | Retries on `EINTR` |
| `write_all(fd, data)` | `true` when every byte was sent | Returns `false` on error, retries on `EINTR` |
| `set_nonblocking(fd)` | Nothing | Throws `std::runtime_error` |
| `write_some(fd, data)` | Bytes sent, `-1` on error | Retries on `EINTR` |

## Two kinds of socket

The **listening socket** only accepts new connections. Each successful `accept` returns a **new connection socket**
for that one client. Reads and writes happen on the connection socket. This is how a server talks to many clients
without them sharing one stream.

## `create_listener`

The standard five-step sequence:

1. **`socket(AF_INET, SOCK_STREAM, 0)`**: `AF_INET` is IPv4, `SOCK_STREAM` is a TCP-style byte stream, and `0` lets
   Linux pick the default protocol, which is TCP.
2. **`setsockopt(SO_REUSEADDR)`**: after a server exits, its closed connections linger in `TIME_WAIT` for about a
   minute. Without this option, restarting immediately fails with "Address already in use".
3. **`bind`**: attach an address and port. The address goes in a `sockaddr_in`:
   `sin_family = AF_INET`, `sin_port = htons(port)`, `sin_addr.s_addr = htonl(INADDR_LOOPBACK)`.
   `htons`/`htonl` convert to network byte order (big-endian), because the CPU is little-endian.
   `INADDR_LOOPBACK` is `127.0.0.1`, reachable only from this machine. `INADDR_ANY` (`0.0.0.0`) would listen on every
   network interface. The cast to `sockaddr*` is required because the API takes the generic address type.
4. **`listen(fd, SOMAXCONN)`**: switch the socket to accepting mode. The kernel now completes TCP handshakes
   (SYN, SYN-ACK, ACK) by itself and queues connected clients, up to the backlog size, until we call `accept`.
5. **Return the `Fd`.** If any step throws, the `Fd` local closes the socket automatically.

## `accept_client`

Calls `::accept(listener, nullptr, nullptr)`. The two `nullptr`s mean "we do not need the client's address". The call
**blocks**: the kernel puts the process to sleep until a client arrives. A `-1` result with `errno == EINTR` means a
signal interrupted the call, so we loop and retry. Any other failure returns an invalid `Fd` and the caller skips it.

## `read_some`

A loop around `::read`. The result means:

| Result | Meaning |
| --- | --- |
| `> 0` | That many bytes arrived. It may be fewer than `cap`. |
| `0` | End of stream: the client closed its side. |
| `-1` | Error. `EINTR` is retried here, anything else is returned. |

It reads *some* bytes, deliberately not "one message". See the byte-stream note in
[Phase 1](../phases/phase-1.md).

## `write_all`

`::send` may write fewer bytes than requested when the kernel's send buffer is full. So the function loops, advancing
by however many bytes `send` accepted, until everything is sent. It passes `MSG_NOSIGNAL`, which turns "write to a
closed peer" into an error return instead of a `SIGPIPE` signal that would kill the whole server.

## Non-blocking sockets

`set_nonblocking` reads the file status flags with `fcntl(F_GETFL)` and writes them back with `O_NONBLOCK` added. After
that, `accept`, `read` and `send` never put the process to sleep. When there is nothing to do they return `-1` with
`errno == EAGAIN` (or `EWOULDBLOCK`), which means "try later", not "broken".

## `write_some`

One `send` that reports how much the kernel took, which may be less than asked. The caller keeps the rest and waits for
`EPOLLOUT`. The server uses this instead of `write_all`, which would treat `EAGAIN` as a failure.

## Gotchas

- `write_all` is only for blocking sockets. The tests use it on the client side.
- If `listen` fails, its error text currently says "bind failed" (a copy-paste slip in the message).
- The function names `read_some` and `write_all` reflect their guarantees: "some" and "all".

## Testing

`tests/net_test.cpp` covers `EAGAIN` and partial sends on a socket pair. Listening and accepting are covered through
`tests/server_test.cpp`.
