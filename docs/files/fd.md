# `fd`: owning a file descriptor

**Files:** `include/kvcore/net/fd.h`, `src/net/fd.cpp` · **Used by:** [`net`](net.md), [`server`](server.md), [`main`](main.md)

## Purpose

On Linux a socket is a file descriptor: a small `int` the kernel uses as an index into the process's table of open
files. It must be closed exactly once.

- Forget to close it and the descriptor leaks. A server that leaks one per client eventually hits the per-process
  limit and `accept` starts failing.
- Close it twice and it is worse than a leak. After the first close the kernel may hand the same number to a new
  connection, so the second close silently kills someone else's socket.

`Fd` removes both problems with RAII: the object owns the descriptor and its destructor closes it.

## API

| Member | What it does |
| --- | --- |
| `Fd()` | Owns nothing (`-1`). |
| `explicit Fd(int fd)` | Takes ownership of `fd`. `explicit` prevents `Fd f = 5;` by accident. |
| `~Fd()` | Closes the descriptor if it owns one. |
| `Fd(Fd&&)`, `operator=(Fd&&)` | Move: take the other's descriptor, leave it empty. |
| copy constructor, copy assignment | Deleted. |
| `get()` | The raw `int`, for passing to system calls. Ownership stays with the `Fd`. |
| `valid()` | True when `fd >= 0`. |
| `release()` | Gives up ownership and returns the raw `int` without closing it. |
| `reset(int new_fd = -1)` | Closes the current descriptor (if any) and takes `new_fd`. |

## How it works

- Empty means `-1`. `reset` only calls `::close` when the value is `>= 0`, so an empty `Fd` is harmless.
- The move constructor is `fd(other.release())`: take the number and leave `-1` behind. The source's destructor then
  does nothing.
- Move assignment guards against `x = std::move(x)`, then does `reset(other.release())`, which closes whatever this
  object held before.
- The destructor is just `reset()`.

## Why it is designed this way

- **Copying is deleted** because two owners of one descriptor means two closes.
- **Moves are `noexcept`** so containers such as `std::vector<Fd>` use them when growing instead of falling back to
  something slower or unsafe.
- **Failure paths clean up for free.** In [`net`](net.md), `create_listener` can throw halfway through; the `Fd` local
  closes the socket on the way out.

## Tests (`tests/fd_test.cpp`)

Uses `pipe()` for real descriptors and `fcntl(fd, F_GETFD)` to check whether one is still open.

- destructor closes the descriptor
- move construction transfers ownership and empties the source
- move assignment closes the old descriptor and keeps the new one
- `release()` leaves the descriptor open
