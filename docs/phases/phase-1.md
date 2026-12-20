# Phase 1: TCP server and RESP parser

**Goal:** a server that real Redis clients can talk to. `redis-cli -p 6380 PING` gets `PONG`, `ECHO` works, and
several commands sent in one packet are all answered. One client is served at a time.

## The big picture

```
 client                       kernel                    your process
 ------                       ------                    ------------
 redis-cli  --- bytes --->  TCP socket  --- read_some --->  Buffer
                                                              |
                                                       parse_command (resp)
                                                              |
                                                   parse_command_args + dispatch_command
                                                              |
                            TCP socket  <-- write_all ---  output string (reply)
```

| Layer | Source | Responsibility |
| --- | --- | --- |
| Resource ownership | [`fd`](../files/fd.md) | Never leak or double-close a descriptor |
| Sockets | [`net`](../files/net.md) | Listen, accept, read, write |
| Byte storage | [`buffer`](../files/buffer.md) | Hold bytes until a whole command has arrived |
| Protocol in | [`resp`](../files/resp.md) | Bytes to a `RespValue` tree |
| Protocol out | [`reply`](../files/reply.md) | Reply values to bytes |
| Behavior | [`command`](../files/command.md) | Which command runs, with which arguments |
| Glue | [`server`](../files/server.md), [`main`](../files/main.md) | Connection loop and startup |

## What one request looks like

Take the command `ECHO hi`. On the wire it is an array of two bulk strings:

```
*2\r\n          an array of 2 elements
$4\r\nECHO\r\n  a bulk string of 4 bytes
$2\r\nhi\r\n    a bulk string of 2 bytes
```

1. `read_some` pulls whatever bytes are available (up to 4096) from the socket.
2. They are appended to the connection's `Buffer`.
3. `parse_command(buffer.view())` is called. It returns `Complete` with a tree and a `consumed` count.
4. `parse_command_args` flattens the tree to `["ECHO", "hi"]`. `dispatch_command` appends `$2\r\nhi\r\n` to the
   output string.
5. `consume(consumed)` removes those bytes from the `Buffer`, and the loop parses again.
6. When nothing more can be parsed, the whole output string goes out in one `write_all`.

### Trace: a command split across two reads

The client sends `*1\r\n$4\r\nPING\r\n*1\r\n$4\r\nPI` and then, a moment later, `NG\r\n`.

| Step | Buffer holds | Parser says | Server does |
| --- | --- | --- | --- |
| First read | `PING` command and half of the next | `Complete` for the first (`consumed` 14) | Reply `+PONG`, consume 14 |
| Parse again | `*1\r\n$4\r\nPI` | `Incomplete` | Stop parsing, send `+PONG`, wait |
| Second read | `*1\r\n$4\r\nPING\r\n` | `Complete` | Reply `+PONG`, consume, buffer is empty |

Nothing was lost between reads because the unparsed half stayed in the `Buffer`.

## Key ideas

**TCP is a byte stream, not a message stream.** The kernel guarantees order and delivery, but not where one `read`
ends. A single `read` may return half a command, exactly one, or several. Everything in this phase (the `Buffer`, the
`Incomplete` status, the parse loop) exists because of this one fact.

**Framing.** The protocol itself has to say where a message ends. RESP does it with a length prefix (`$4` means "4
bytes follow") plus `\r\n` terminators. Length prefixes are why the payload can contain any byte, including `\r\n`
and `\0`, and why the parser never scans the payload.

**Two kinds of socket.** The listening socket only accepts new connections. `accept` returns a fresh connection
socket for each client. Reads and writes happen on the connection socket, which is why the server holds a listener
and, separately, a `client`.

**The kernel completes the TCP handshake.** The client's SYN, the server's SYN-ACK, and the client's ACK all happen
inside the kernel after `listen`. `accept` only picks an already connected socket off the queue, and blocks until
there is one.

**RAII for descriptors.** A socket is just an `int` that must be closed exactly once. `Fd` owns it, so every early
return and every exception closes it correctly.

**System calls can be interrupted or partial.** `read`, `accept` and `send` can fail with `EINTR` and should be
retried. `send` can write fewer bytes than asked, so `write_all` loops.

**`SIGPIPE`.** Writing to a socket whose peer already closed raises a signal that kills the process by default. We
guard against it twice: `MSG_NOSIGNAL` on every `send`, and `SIGPIPE` ignored in `main`.

## Parser behavior

`parse_command` is a pure function of its input: no I/O and no stored state. It returns one of three statuses.

| Status | Meaning | What the server does |
| --- | --- | --- |
| `Complete` | One whole value was parsed. `consumed` is how many bytes it used. | Run it, `consume(consumed)`, parse again. |
| `Incomplete` | The bytes so far are a valid prefix. More are needed. Nothing is consumed. | Stop parsing, wait for the next read. |
| `Error` | The bytes can never become valid RESP. | Reply `-ERR Protocol error` and close the connection. |

**Why `Incomplete` instead of waiting inside the parser?** A parser that blocks until the rest of a command arrives
lets one slow client freeze everyone. Returning `Incomplete` keeps the parser trivially testable (cut a valid command
at every byte, every prefix must be `Incomplete`) and lets Phase 2 reuse it with many clients, because leftover bytes
simply stay in that client's own `Buffer`.

**Limits.** Bulk strings are capped at 512 MB and arrays at 1,000,000 elements. A length line longer than 64 bytes
with no `\r\n` is an `Error`, so a client cannot keep the parser waiting forever on endless digits.

## Design decisions

| Decision | Why |
| --- | --- |
| One `write_all` per read, not per command | Pipelined commands cost one system call for all replies. |
| `Buffer` is a string plus a read offset | `consume` is just an addition. Bytes are physically removed only occasionally (see [`buffer`](../files/buffer.md)). |
| Protocol errors close the connection | After garbage, there is no way to find the start of the next command. |
| `parse_command` returns a general `RespValue` tree | It handles all five RESP types, not only "array of bulk strings", which will help later with replies and test clients. |
| Listen on `127.0.0.1`, port 6380 | Safe default for a learning server. Port 6379 stays free for the real Redis used in comparisons. |

## Tests

Run everything under AddressSanitizer and UBSan: `ctest --preset asan --output-on-failure`.

| Test file | What it protects |
| --- | --- |
| `fd_test.cpp` | The destructor closes, a move transfers ownership, move assignment closes the old fd, `release` leaves it open. |
| `buffer_test.cpp` | Append, partial consume, reset after consuming everything, compaction keeps the bytes in order. |
| `resp_parser_test.cpp` | Split at every byte, pipelining, trailing bytes, binary-safe payloads, empty input, malformed input. |
| `reply_test.cpp` | The exact bytes of every reply writer. |
| `command_test.cpp` | `PING` and `ECHO` behavior, case-insensitive names, argument errors, unknown commands, argument extraction. |

The socket code (`net`, `server`, `main`) is checked by hand, with the commands below.

## Checking it by hand

```
./build/asan/redis-server
redis-cli -p 6380 PING                          # PONG
redis-cli -p 6380 ECHO "hello world"            # "hello world"
redis-cli -p 6380 FOO                           # (error) ERR unknown command 'FOO'
printf '*1\r\n$4\r\nPING\r\n*2\r\n$4\r\nECHO\r\n$2\r\nhi\r\n' | nc -q1 localhost 6380   # two replies
printf '*2\r\n$4\r\nEC' | nc -q1 localhost 6380 # half a command, server must survive
printf 'garbage\r\n' | nc -q1 localhost 6380    # protocol error, connection closed
redis-cli -p 6380 PING                          # still PONG
```

Handy tools: `ss -ltn` lists listening TCP sockets (`l` listening, `t` TCP, `n` numeric), and `nc` opens a plain TCP
connection you can type into.

## Left out on purpose

- **One client at a time.** A second client waits in the kernel's accept queue until the first disconnects. Phase 2
  replaces this with an event loop.
- **Inline commands** (`PING\r\n` typed straight into `nc`). Real Redis accepts them, we do not.
- **`*0`** (an empty command) is treated as a protocol error. Real Redis ignores it.
- **Recursion depth.** Nested arrays are parsed recursively with no depth limit, so a hostile message could use a lot
  of stack. Not hardened for production.

## Glossary

| Term | Meaning |
| --- | --- |
| fd | File descriptor, an integer the kernel uses to identify an open file or socket. |
| CRLF | The two bytes `\r\n` that end every RESP line. |
| EINTR | "Interrupted system call". Not a real failure, so retry. |
| SIGPIPE | Signal sent when writing to a closed connection. Kills the process unless ignored. |
| Backlog | Queue of completed connections waiting for `accept`. We pass `SOMAXCONN`, the system maximum. |
| TIME_WAIT | State a closed connection lingers in for about a minute. Without `SO_REUSEADDR`, rebinding the port fails during this time. |
| Pipelining | A client sending several commands without waiting for each reply. |
