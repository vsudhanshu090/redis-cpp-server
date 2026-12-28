# File notes

One document per source file: what it is for, its API, how it works, and the gotchas. For the bigger picture of a
phase, see [`docs/phases`](../phases/README.md).

The code is split into one folder per layer, with the same folders in `include/kvcore/` and `src/`:

| Folder | Files | Job |
| --- | --- | --- |
| `net/` | `fd`, `net`, `event_loop`, `buffer` | Sockets, `epoll` and raw bytes |
| `protocol/` | `resp`, `reply` | Turning bytes into commands, and results into bytes |
| `storage/` | `hash_map`, `keyspace` | Where the keys and values live |
| `commands/` | `command` | What each command does. Uses `protocol` and `storage` |
| `server/` | `server` | Connects all the layers. `main.cpp` stays directly in `src/` |

`net`, `protocol` and `storage` do not include each other, so each one can be read and tested alone.

| File | Phase | One-line summary |
| --- | --- | --- |
| [`fd`](fd.md) | 1 | RAII owner of a file descriptor |
| [`net`](net.md) | 1 | Socket helpers: listen, accept, read, write, non-blocking |
| [`buffer`](buffer.md) | 1 | Per-connection input bytes |
| [`resp`](resp.md) | 1 | RESP2 parser |
| [`reply`](reply.md) | 1 | RESP reply writers |
| [`command`](command.md) | 1, 3 | Command table, dispatch and handlers |
| [`keyspace`](keyspace.md) | 3 | The stored keys and values |
| [`hash_map`](hash_map.md) | 4 | Hash table that grows a few buckets at a time |
| [`event_loop`](event_loop.md) | 2 | `epoll` wrapper |
| [`server`](server.md) | 2 | Connections, and the read, parse, reply cycle |
| [`main`](main.md) | 1 | Program entry point |
