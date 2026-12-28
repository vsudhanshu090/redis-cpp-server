# `reply`: writing RESP replies

**Files:** `include/kvcore/protocol/reply.h`, `src/protocol/reply.cpp` · **Used by:** [`command`](command.md), [`server`](server.md)

## Purpose

The opposite of [`resp`](resp.md): functions that turn values into the exact bytes a client expects. Every function
**appends** to a `std::string& out`, so several replies can be built up and sent with one write.

## API

| Function | Appends | Example result |
| --- | --- | --- |
| `write_simple(out, "OK")` | `+<text>\r\n` | `+OK\r\n` |
| `write_error(out, "ERR bad")` | `-<text>\r\n` | `-ERR bad\r\n` |
| `write_integer(out, 42)` | `:<number>\r\n` | `:42\r\n` |
| `write_bulk(out, "hello")` | `$<length>\r\n<data>\r\n` | `$5\r\nhello\r\n` |
| `write_null(out)` | `$-1\r\n` | `$-1\r\n` (a missing value) |
| `write_array_header(out, 3)` | `*<count>\r\n` | `*3\r\n` |

An array reply is the header followed by that many other replies.

## How it works

- Integers and array counts are converted with `std::to_chars` (no allocation, no locale). The bulk length uses
  `std::to_string`.
- `write_bulk` uses the `string_view` size, never a C-string length, so data containing `\0` is sent intact.
- All functions only append, so they compose: `write_array_header(out, 2)` then `write_bulk(out, "a")` then
  `write_bulk(out, "b")` yields a valid two-element array.

## Conventions

- Error replies start with `ERR` (for example `-ERR unknown command 'FOO'`). Clients treat any reply that begins
  with `-` as an error, and `ERR` is the generic code Redis uses.

## Tests (`tests/reply_test.cpp`)

- the exact bytes for every function in the table
- a bulk string with an embedded `\0`
- writes append to what is already in `out`
