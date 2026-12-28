# `event_loop`: waiting on many descriptors

**Files:** `include/kvcore/net/event_loop.h`, `src/net/event_loop.cpp` · **Uses:** [`fd`](fd.md) · **Used by:** [`server`](server.md)

## Purpose

A thin wrapper around `epoll`. You give it descriptors and the events you care about, and `wait` sleeps until at
least one of them is ready.

| Member | System call | Failure behavior |
| --- | --- | --- |
| `EventLoop(max_events)` | `epoll_create1(EPOLL_CLOEXEC)` | Throws `std::runtime_error` |
| `add(fd, events)` | `epoll_ctl(ADD)` | Throws |
| `modify(fd, events)` | `epoll_ctl(MOD)` | Throws |
| `remove(fd)` | `epoll_ctl(DEL)` | Ignored |
| `wait(timeout_ms)` | `epoll_wait` | Returns nothing on timeout or `EINTR`, throws otherwise |

## How it works

- The epoll instance is itself a descriptor, so an `Fd` owns it and closes it.
- `epoll_event.data` is a slot the kernel hands back untouched. We store the fd there, so each event says which socket
  it is about.
- `ready` is a scratch array that `epoll_wait` fills. `max_events` caps how many events one call returns. Anything
  left over is returned by the next call.
- `wait` copies the results into `Event { fd, events }`, so callers do not depend on `epoll_event`.

## Level-triggered

We do not pass `EPOLLET`, so epoll keeps reporting a descriptor for as long as it is ready. Leaving bytes unread is
safe: the next `wait` reports it again.

## Testing

`tests/event_loop_test.cpp` uses pipes: timeout, level-triggered reporting, `modify`, `remove`, and a bad fd.
