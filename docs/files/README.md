# File notes

One document per source file: what it is for, its API, how it works, and the gotchas. For the bigger picture of a
phase, see [`docs/phases`](../phases/README.md).

| File | Phase | One-line summary |
| --- | --- | --- |
| [`fd`](fd.md) | 1 | RAII owner of a file descriptor |
| [`net`](net.md) | 1 | Listening socket, accept, read and write helpers |
| [`buffer`](buffer.md) | 1 | Per-connection input bytes |
| [`resp`](resp.md) | 1 | RESP2 parser |
| [`reply`](reply.md) | 1 | RESP reply writers |
| [`command`](command.md) | 1 | Command extraction and dispatch (`PING`, `ECHO`) |
| [`server`](server.md) | 1 | The per-client read, parse, reply loop |
| [`main`](main.md) | 1 | Program entry point |
