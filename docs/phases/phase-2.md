# Phase 2: event loop

**Goal:** serve many clients at the same time on one thread. An idle or slow client must not delay anyone else.

## The problem

In [Phase 1](phase-1.md) the server called `read` on one client and slept until that client sent something. Everyone
else waited in the accept queue. Two changes fix this:

| Change | Effect |
| --- | --- |
| Non-blocking sockets | `accept`, `read` and `send` return at once, with `EAGAIN` if they cannot proceed. |
| `epoll` | The process sleeps until any of its sockets is ready, and is told which ones. |

## The big picture

```
                 +--------------------- epoll_wait <--------------------+
                 |                                                      |
        listener ready                 client ready                     |
              |                              |                          |
        accept, add to map        read -> in -> parse -> run -> out     |
              |                              |                          |
              |                       send what fits                    |
              |                              |                          |
              +------------------------------+---- update interest -----+
```

| Layer | Source | Responsibility |
| --- | --- | --- |
| Readiness | [`event_loop`](../files/event_loop.md) | Which descriptors are ready |
| Connections | [`server`](../files/server.md) | State and lifetime of each client |
| Sockets | [`net`](../files/net.md) | Non-blocking mode, partial sends |

The parser, buffer, reply writers and command dispatch are unchanged from Phase 1. They never touched a socket, so
they did not care that the I/O model changed.

## Key ideas

**State moves out of the stack.** `handle_client` remembered a client in its local variables. An event loop cannot
stay inside one client, so that memory becomes a `Connection` object, one per client.

**Every read and write can be partial.** Input waits in `in` until a whole command has arrived. Output waits in `out`
until the kernel has room.

**`EPOLLIN` and `EPOLLOUT`.** We always want to know about input. We ask about writability only while `out` has data,
because an idle socket is always writable.

**Level-triggered.** epoll repeats an event while the condition holds, so doing a little work per event is safe.

**One thread.** No locks are needed because only one command runs at a time. The cost is that a slow command delays
every client.

### Trace: a reply too big for the kernel

A client sends `ECHO` with an 8 MB payload.

| Step | What happens |
| --- | --- |
| Many `EPOLLIN` events | 4096 bytes are appended to `in` each time. The parser says `Incomplete`. |
| Last `EPOLLIN` | The command is complete. The reply goes to `out`. |
| Same event | `send` takes part of it, then returns `EAGAIN`. |
| `update_interest` | Watch `EPOLLIN` and `EPOLLOUT`. |
| `EPOLLOUT` events | Send more each time the kernel has room. Other clients are served in between. |
| `out` empty | Stop watching `EPOLLOUT`. |

## Tests

| Test file | What it protects |
| --- | --- |
| `event_loop_test.cpp` | Timeout, level-triggered reporting, `modify`, `remove`, bad fd. |
| `net_test.cpp` | `EAGAIN` on an empty non-blocking socket, partial and full send buffer. |
| `server_test.cpp` | Idle client, split and pipelined commands, protocol error, half-close, 8 MB reply, client leaving mid-command. |

## Checking it by hand

```
./build/asan/redis-server
nc localhost 6380                                   # leave it connected and idle
redis-cli -p 6380 PING                              # still answers
```

Measure speed with the release build, because the sanitizers slow everything down:

```
cmake --preset release && cmake --build --preset release
./build/release/redis-server
redis-benchmark -p 6380 -n 100000 -c 50 PING
redis-benchmark -p 6380 -n 1000000 -c 50 -P 16 PING
```

Type `PING` as the command. `-t ping` also sends the inline form, which this server does not support.

## Left out on purpose

- **Clean shutdown.** Ctrl+C kills the process. The kernel closes the sockets, and there is no data to save yet. This
  matters once writes are persisted to disk.
- **Output buffer limit** and **idle timeouts.**
- **Edge-triggered mode** and **multiple threads.**

## Glossary

| Term | Meaning |
| --- | --- |
| Non-blocking | A call returns immediately instead of sleeping. |
| `EAGAIN` | "Nothing to do right now, try later." |
| Readiness | The kernel says a call would make progress, not that it has been done. |
| Level-triggered | Events repeat while the condition is true. |
| Backpressure | Slowing or refusing input because output is piling up. |
