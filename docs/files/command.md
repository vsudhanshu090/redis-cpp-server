# `command`: from parsed value to reply

**Files:** `include/kvcore/command.h`, `src/command.cpp` · **Uses:** [`resp`](resp.md), [`reply`](reply.md) · **Used by:** [`server`](server.md)

## Purpose

Two jobs: check that a parsed value is a valid command, and run it. Phase 3 grows this file into the full command
table, so it is deliberately small and tidy now.

## API

```cpp
bool parse_command_args(const RespValue& value, vector<string>& args, string& error);
void dispatch_command(const vector<string>& args, string& out);
```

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

The name is upper-cased first, so `ping`, `Ping` and `PING` are the same command. The conversion goes through
`static_cast<unsigned char>` before `toupper`, because passing a negative `char` to `toupper` is undefined behavior.

| Command | Arguments | Reply |
| --- | --- | --- |
| `PING` | none | `+PONG` |
| `PING` | one | the argument as a bulk string |
| `PING` | more | `-ERR wrong number of arguments for 'ping' command` |
| `ECHO` | exactly one | the argument as a bulk string |
| `ECHO` | any other count | `-ERR wrong number of arguments for 'echo' command` |
| anything else | any | `-ERR unknown command '<name as sent>'` |

## Why it looks like this

The reply goes into an `out` string supplied by the caller instead of being returned or sent. That lets
[`server`](server.md) collect all replies from one read and send them with a single write.

## Tests (`tests/command_test.cpp`)

- `PING`, `ping`, `PING hi`, `PING a b`
- `ECHO hey`, `ECHO` with no argument
- unknown command, including the name in the message
- `parse_command_args` accepts an array of bulk strings, rejects a non-array, rejects a non-bulk element
