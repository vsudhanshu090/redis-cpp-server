# `buffer`: input bytes for one connection

**Files:** `include/kvcore/net/buffer.h`, `src/net/buffer.cpp` · **Used by:** [`server`](server.md), [`resp`](resp.md) (via `view()`)

## Purpose

TCP delivers a stream, so one `read` can contain half a command, one command, or many. Each connection therefore
needs a place to keep bytes that have arrived but have not been parsed yet. That is `Buffer`.

The loop it supports: `read_some` → `append` → parse from the front → `consume` what was parsed → repeat.

## API

| Member | What it does |
| --- | --- |
| `append(bytes, len)` | Adds bytes at the end. `len == 0` is a no-op. |
| `view()` | A `string_view` of all unread bytes. |
| `readable_size()` | Number of unread bytes. |
| `empty()` | True when there are no unread bytes. |
| `consume(n)` | Drops `n` bytes from the front. Throws `std::out_of_range` if `n` is more than `readable_size()`. |

## How it works

The storage is a `std::string data` plus a `size_t read_pos`. The unread bytes are `data[read_pos..data.size())`.

`consume(n)` normally just does `read_pos += n`, which is cheap. Physically removing the consumed bytes is deferred to
a private `compact()` step that `consume` calls:

| Situation | Action | Why |
| --- | --- | --- |
| Everything was consumed | `data.clear()`, `read_pos = 0` | The common case; resets for free. |
| At least 4096 bytes consumed **and** at least half of `data` is consumed | `data.erase(0, read_pos)`, `read_pos = 0` | Reclaims memory, but the shift costs a copy of the rest, so only do it when it pays off. |
| Otherwise | nothing | Avoids shifting bytes on every command. |

## Gotchas

- **`view()` dangles.** The returned `string_view` points into `data`. Any `append` (which can reallocate) or
  `consume` (which can compact) invalidates it. Use it, parse, then discard it before touching the buffer again.
- **Order matters in the server loop.** The parser reports `consumed`; `consume(consumed)` is called only after a
  `Complete` result, never on `Incomplete`.

## Tests (`tests/buffer_test.cpp`)

- append then view and size
- partial consume
- consuming everything resets, and the buffer is reusable
- append after consume keeps byte order
- consuming 6000 of 10000 bytes forces a compaction and leaves the right 4000 bytes
