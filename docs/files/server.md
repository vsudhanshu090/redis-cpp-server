# `server`: one client's conversation

**Files:** `include/kvcore/server.h`, `src/server.cpp` · **Uses:** everything else · **Used by:** [`main`](main.md)

## Purpose

`handle_client(client)` runs the whole life of one connection: it reads bytes, parses commands, executes them, and
writes the replies, until the client disconnects or breaks the protocol.

## The loop

```
loop:
    n = read_some(client)
    n <= 0               -> stop (0 is a disconnect, negative is an error)
    buffer.append(bytes)
    output = ""
    loop while buffer not empty:
        result = parse_command(buffer.view())
        Incomplete       -> leave the loop (wait for more bytes)
        Error            -> reply "-ERR Protocol error", send, close the connection
        Complete:
            parse_command_args fails -> same as Error
            dispatch_command(args, output)
            buffer.consume(result.consumed)
    if output not empty  -> write_all(client, output), stop if it fails
```

## Why it is shaped this way

- **Parse in a loop.** One read can hold several commands (pipelining), so keep parsing until the parser says
  `Incomplete`.
- **Consume only after `Complete`.** An incomplete command must stay in the buffer so the next read can finish it.
- **One write per read.** All replies from this read are joined in `output` and sent once, which is far cheaper than
  one system call per command.
- **Close on protocol errors.** After garbage there is no way to find the next command boundary, so the server sends
  the error and hangs up instead of guessing.
- **A disconnect mid-command is harmless.** `read` returns `0`, the loop ends, and the half-parsed bytes go away with
  the `Buffer` when the function returns.
- **The caller owns the descriptor.** `handle_client` takes a `const Fd&`; [`main`](main.md) holds the `Fd`, so the
  socket is closed when it goes out of scope after the call returns.

## Limits

It handles one client at a time and blocks inside `read_some`. Phase 2 replaces the blocking loop with an event loop,
reusing the same parser, buffer and command code.

## Testing

By hand (`redis-cli`, `nc`); see [Phase 1](../phases/phase-1.md). The pieces it calls are covered by unit tests.
