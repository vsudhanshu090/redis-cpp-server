# `command`: from parsed value to reply

**Files:** `include/kvcore/commands/command.h`, `src/commands/command.cpp` · **Uses:** [`resp`](resp.md), [`reply`](reply.md),
[`keyspace`](keyspace.md) · **Used by:** [`server`](server.md)

## Purpose

Three jobs: check that a parsed value is a valid command, find it in the command table, and run its handler.

## API

```cpp
bool parse_command_args(const RespValue& value, vector<string>& args, string& error);
void dispatch_command(const vector<string>& args, Keyspace& keyspace, string& out);
```

| Type | Meaning |
| --- | --- |
| `Context` | What a handler may touch: the keyspace and the reply string `out` |
| `Handler` | Pointer to a function taking a `Context&` and the arguments |
| `Command` | One table row: name, handler, arity, `is_write` |

## `parse_command_args`

Flattens a `RespValue` into a plain list of strings. It fails, setting `error`, when:

| Problem | `error` text |
| --- | --- |
| The value is not an array | `Command must be an array` |
| The array is empty | `Empty command` |
| An element is not a bulk string | `Command arguments must be bulk strings` |

On success `args[0]` is the command name and the rest are its arguments, and `args` is never empty. That guarantee is
why `dispatch_command` can read `args[0]` without checking.

## `dispatch_command`

1. Upper-case the name, so `get`, `Get` and `GET` are the same command. Keys keep their case.
2. Look for the name in `commands`, one row at a time.
3. Check the arity. On a mismatch, write the error and **return**. Handlers read `args[1]` and `args[2]` without
   checking, so running one after a failed check would read past the end of the vector.
4. Call the handler.

### Arity

Arity counts the command name too. A positive number is exact and a negative number is a minimum.

| Arity | Meaning | Example |
| --- | --- | --- |
| `2` | exactly 2 | `GET key` |
| `-2` | 2 or more | `DEL key [key ...]` |
| `-1` | anything | `PING`, which checks its own upper limit |

## Commands

| Command | Arity | Reply |
| --- | --- | --- |
| `PING [message]` | -1 | `+PONG`, or the message as a bulk string |
| `ECHO message` | 2 | the message as a bulk string |
| `GET key` | 2 | the value, or null if the key is missing |
| `SET key value` | 3 | `+OK` |
| `DEL key [key ...]` | -2 | how many keys were removed |
| `EXISTS key [key ...]` | -2 | how many of the names exist, counting repeats |
| `DBSIZE` | 1 | number of keys |
| `FLUSHALL` | 1 | `+OK` |
| `COMMAND` | -1 | an empty array, which is enough for `redis-cli` to start |

`EXISTS a a` returns 2 because it only looks. `DEL a a` returns 1 because the key is gone by the second time.

## Adding a command

Write the handler and add one row to `commands`. Nothing else changes.

## Differences from Redis

- Arity errors print the command name in upper case. Redis prints it in lower case.
- The unknown command error does not list the arguments that were sent.

## Tests (`tests/command_test.cpp`)

- each command's normal reply
- missing key, empty value, overwriting, case-sensitive keys
- a wrong argument count produces the error and nothing else
- `parse_command_args` accepts an array of bulk strings and rejects anything else
