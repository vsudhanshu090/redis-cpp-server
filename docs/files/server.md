# `server`: many clients on one thread

**Files:** `include/kvcore/server/server.h`, `src/server/server.cpp` · **Uses:** [`event_loop`](event_loop.md), [`net`](net.md),
[`buffer`](buffer.md), [`resp`](resp.md), [`command`](command.md), [`reply`](reply.md),
[`keyspace`](keyspace.md) · **Used by:** [`main`](main.md)

## Purpose

`Server` owns the listening socket, the event loop and every client connection. `run()` waits for events and handles
each one without ever blocking on a single client.

## State

| Type | Field | Meaning |
| --- | --- | --- |
| `Connection` | `fd` | The client socket. Destroying the connection closes it. |
| | `in` | Bytes received and not yet parsed. |
| | `out` | Replies not yet accepted by the kernel. |
| | `closing` | Read no more. Close once `out` is empty. |
| `Server` | `listener`, `loop` | The listening socket and epoll. |
| | `keyspace` | The stored data, shared by every client. |
| | `connections` | Map from client fd to `Connection`. |

## One event

```
listener ready -> accept until it fails, make each socket non-blocking, watch EPOLLIN

client ready:
    EPOLLERR                 -> close
    EPOLLIN or EPOLLHUP      -> read once, parse and run every complete command into out
    flush_output             -> send until out is empty or the kernel says EAGAIN
    update_interest          -> EPOLLIN unless closing, EPOLLOUT if out has data
    nothing to watch         -> close
```

`read_input`, `flush_output` and `update_interest` return `false` when the connection must be closed now.
`handle_event` is the only place that closes, so no function destroys the `Connection` it is still using.

## Using idle time

`run()` normally sleeps in `epoll_wait` until something happens. While the keyspace is
[rehashing](hash_map.md) it passes a timeout of 0, so the call returns at once. If no event came, it moves buckets for
at most 1 ms and checks for events again. The limit matters because a client that arrives during that time has to wait.
When the rehash is finished the loop goes back to sleeping, so an idle server uses no CPU.

## Why it is shaped this way

- **One read per event.** A client that sends a lot cannot keep the loop to itself. Level-triggered epoll reports the
  socket again if bytes remain.
- **Send first, watch `EPOLLOUT` only when needed.** A socket is writable almost all the time, so watching it
  permanently would wake the loop constantly.
- **Stop watching `EPOLLIN` when closing.** After end of stream the socket stays "readable" forever, which would spin
  the loop while replies are still being sent.
- **Flush before closing.** A client may send commands and then shut down its sending side. It still gets its replies.

## Limits

- `out` has no size cap, so a client that sends commands and never reads makes the server's memory grow.
- Idle clients are never timed out.
- If `accept` fails because the process is out of descriptors, the listener stays ready and the loop spins until one
  is freed.
- `run()` never returns. Stopping the process kills it without running destructors.

## Testing

`tests/server_test.cpp` runs the server in a forked child and talks to it over real sockets.
