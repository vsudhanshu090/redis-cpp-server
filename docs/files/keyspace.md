# `keyspace`: the stored keys and values

**Files:** `include/kvcore/storage/keyspace.h`, `src/storage/keyspace.cpp` · **Uses:** [`hash_map`](hash_map.md) ·
**Used by:** [`command`](command.md), [`server`](server.md)

## Purpose

Holds the data. It knows nothing about RESP, sockets or commands, so the container inside can change without touching
the rest of the server.

## API

| Method | Result |
| --- | --- |
| `get(key)` | Pointer to the value, or `nullptr` if the key is missing |
| `set(key, value)` | Inserts the key or overwrites its value |
| `erase(key)` | `true` if the key existed |
| `contains(key)` | Whether the key exists |
| `size()` | Number of keys |
| `is_rehashing()` | `true` while the table is still moving keys |
| `rehash_when_idle()` | Continues that move for at most 1 ms |
| `clear()` | Removes everything |

## How it works

The data is a [`HashMap<string, string>`](hash_map.md) called `db`, so each operation takes constant time on average.

- **`get` returns a pointer** because a missing key and an empty value are different answers. `GET` replies `$-1` for
  the first and `$0` for the second.
- **`set` takes the value by value** and moves it into the map. It uses `insert_or_assign`, which covers both the new
  key and the existing key.

## Gotchas

The pointer from `get` is valid only until that key is erased or the keyspace is cleared. Use it at once and do not
store it.

## Tests (`tests/keyspace_test.cpp`)

Empty keyspace, set and get, overwrite, empty value, erase twice, size after an erase, clear.
