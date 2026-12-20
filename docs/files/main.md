# `main`: starting the server

**File:** `src/main.cpp` · **Uses:** [`net`](net.md), [`server`](server.md)

## What it does

1. Ignores `SIGPIPE`, so writing to a client that already left cannot kill the process.
2. Creates the listening socket on `127.0.0.1:6380`. Port 6380 keeps 6379 free for the real Redis used for
   comparisons.
3. Prints `Listening on 127.0.0.1:6380`.
4. Loops forever: `accept_client`, skip it if the result is invalid, otherwise call `handle_client` and wait for
   that client to finish.

Startup errors (for example the port is taken) arrive as exceptions from `create_listener`; they are printed to
`stderr` and `main` returns `1`.

## Notes

- The loop is sequential: a second client waits in the kernel's accept queue until the first one disconnects.
- The client's `Fd` lives inside the loop body, so the connection is closed automatically as soon as
  `handle_client` returns.
