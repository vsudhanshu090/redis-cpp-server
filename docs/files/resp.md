# `resp`: parsing RESP2

**Files:** `include/kvcore/protocol/resp.h`, `src/protocol/resp.cpp` · **Used by:** [`server`](server.md), [`command`](command.md)

## Purpose

RESP is the protocol Redis clients speak. `parse_command` turns the bytes at the front of a buffer into a tree of
values, or says it cannot yet, or says the bytes are invalid.

## The wire format

Every element starts with a type byte and ends its header line with `\r\n` (CRLF):

| First byte | Type | Example |
| --- | --- | --- |
| `+` | Simple string | `+OK\r\n` |
| `-` | Error | `-ERR unknown command\r\n` |
| `:` | Integer | `:1000\r\n` |
| `$` | Bulk string (length-prefixed) | `$5\r\nhello\r\n` |
| `*` | Array | `*2\r\n$3\r\nGET\r\n$3\r\nkey\r\n` |

A client command is always an array of bulk strings. `SET user:1 Alice` is sent as:

```
*3\r\n$3\r\nSET\r\n$6\r\nuser:1\r\n$5\r\nAlice\r\n
```

Bulk strings carry their length first, so the payload may hold any bytes (even `\r\n` or `\0`) and the parser never
scans it.

## API

```cpp
ParseResult parse_command(string_view input);
```

| Type | Fields |
| --- | --- |
| `ParseStatus` | `Complete`, `Incomplete`, `Error` |
| `RespType` | `SimpleString`, `Error`, `Integer`, `BulkString`, `Array` |
| `RespValue` | `type`, `str` (simple, error and bulk strings), `integer`, `elements` (array items) |
| `ParseResult` | `status`, `consumed` (bytes used when `Complete`), `value`, `error` (message slot, not filled yet) |
| constants | `maxBulkLength` = 512 MB, `maxArrayLength` = 1,000,000 |

The function parses **one** value from the start of `input` and ignores whatever follows. The caller removes
`consumed` bytes and calls it again, which is how pipelined commands are handled.

## How it works

`parse_command` calls `parse_value(input, pos)` with `pos = 0`. `parse_value` looks at the byte at `pos` and hands
off to one function per type. All of them follow the same shape: check the prefix, read one line, validate, build the
value, advance `pos`, and report `pos - start` as `consumed`.

| Function | Notes |
| --- | --- |
| `parse_simple_string` | Used for both `+` and `-`; the line becomes `str`. |
| `parse_integer` | The line must be a valid `int64`, otherwise `Error`. |
| `parse_bulk_string` | Reads the length, rejects negative or over 512 MB, needs `length + 2` more bytes (payload plus CRLF), checks the trailing `\r\n`. |
| `parse_array` | Reads the count, rejects negative or over 1,000,000, then calls `parse_value` that many times. |

`parse_value` and `parse_array` call each other (an array can contain an array), so one of them needs a forward
declaration. They are all declared at the top of the file.

### Telling `Incomplete` from `Error`

- Bytes are **missing** (no CRLF yet, or fewer payload bytes than the length announced): `Incomplete`, nothing consumed.
  A child that is incomplete makes the whole array incomplete.
- Bytes are **present but wrong** (unknown type byte, non-numeric length, negative length, no CRLF after the
  payload): `Error`.

### Helpers in the anonymous namespace

- `read_line` finds the next `\r\n` from a position. If none exists and more than 64 bytes are waiting, it reports
  `TooLong`, so endless digits cannot stall the parser. Otherwise `Incomplete`.
- `parse_int64` uses `std::from_chars`. Unlike `stoll`, it does not throw and does not accept trailing junk: the
  parse only counts if no error was reported (`ec` is the default `errc{}`) **and** the end pointer reached the end
  of the text. `"123abc"` is rejected, `"123"` is accepted.

## Gotchas

- Recursion has no depth limit, so a deeply nested hostile message uses a lot of stack.
- `*0` and `*-1` are rejected here or by [`command`](command.md); real Redis would ignore an empty command.
- `ParseResult` has four fields; returning a partly filled braced list trips `-Wextra`, which is why the file has a
  small `make_result(status)` helper.

## Tests (`tests/resp_parser_test.cpp`)

- cut a valid command at every byte: every proper prefix is `Incomplete`, the whole is `Complete`
- three pipelined commands parse one by one with the right `consumed`
- trailing bytes after a command are not consumed
- a bulk string containing `\r\n` and `\0` round-trips
- empty input is `Incomplete`
- malformed inputs (bad type byte, bad count, negative or huge length, missing CRLF, endless digits) are `Error`
