# `main`: starting the server

**File:** `src/main.cpp` · **Uses:** [`server`](server.md)

## What it does

1. Ignores `SIGPIPE`, so writing to a client that already left cannot kill the process.
2. Constructs `kv::Server` on port 6380, which creates the listening socket on `127.0.0.1`. Port 6380 keeps 6379 free
   for the real Redis used for comparisons.
3. Prints `Listening on 127.0.0.1:6380`.
4. Calls `server.run()`, which does not return.

Startup errors (for example the port is taken) arrive as exceptions. They are printed to `stderr` and `main` returns
`1`.
