# Phase 3: keyspace and commands

**Goal:** turn the server into a key-value store that a normal Redis client can use.

## The big picture

```
Server -> dispatch_command -> command table -> handler -> Keyspace
                                                  |
                                                  +-> reply written to out
```

| Layer | Source | Responsibility |
| --- | --- | --- |
| Connections | [`server`](../files/server.md) | Bytes in, bytes out. Owns the keyspace |
| Commands | [`command`](../files/command.md) | Which handler runs, with how many arguments |
| Storage | [`keyspace`](../files/keyspace.md) | Keys and values |

Each layer knows only the one below it. The server does not know what `SET` means, and a handler does not know that
sockets exist. That is why the handlers can be tested by calling a function and comparing strings.

## Key ideas

**A table instead of `if/else`.** Each command is a row holding a name, a function pointer, an arity and a write flag.
The argument count check is written once, and a new command is one handler plus one row.

**One keyspace for all clients.** It belongs to `Server`, not to `Connection`. A value set by one client is visible to
every other client.

**No locks.** One thread runs one command at a time, so no client can see a command half done.

**Missing is not empty.** `get` returns a pointer so that "no such key" and "the value is an empty string" stay
different all the way to the client.

### Trace: `SET name redis`, then `GET name`

| Step | What happens |
| --- | --- |
| Parse | The first command becomes `args = {"SET", "name", "redis"}` |
| Look up | The `SET` row has arity 3, and `args` has 3 entries |
| Run | `set_command` stores the pair and writes `+OK\r\n` |
| Parse | `args = {"GET", "name"}` |
| Run | `get_command` finds the value and writes `$5\r\nredis\r\n` |

## Tests

| Test file | What it protects |
| --- | --- |
| `keyspace_test.cpp` | Storage on its own: overwrite, empty value, erase, clear |
| `command_test.cpp` | Every command's reply, and that a wrong argument count gives only the error |
| `server_test.cpp` | Two clients share the same data |

## Checking it by hand

```
./build/asan/redis-server
redis-cli -p 6380
SET name redis
GET name
EXISTS name name nope
DEL name
GET name
```

With the release build:

```
redis-benchmark -p 6380 -t set,get -n 200000 -q
```

It warns that it cannot fetch the server's `CONFIG`. That command is not supported, and the benchmark still runs.

## Left out on purpose

- `SET` options, counters (`INCR` and friends), `APPEND`, `STRLEN`, `MGET`, `MSET`
- `KEYS` patterns
- A command-line flag for the port, which is fixed at 6380
- Hashing the command name. The table is a `vector` searched row by row, which is fine for a handful of commands

`is_write` is stored but not used yet. Persistence will use it to decide which commands must be saved.

## Glossary

| Term | Meaning |
| --- | --- |
| Keyspace | All keys and values held by the server |
| Handler | The function that carries out one command |
| Arity | How many arguments a command takes, counting its name |
| Dispatch | Choosing and calling the handler for a command |
