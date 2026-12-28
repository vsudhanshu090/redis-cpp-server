# `hash_map`: a hash table that grows a little at a time

**Files:** `include/kvcore/storage/hash_map.h` (a template, so there is no `.cpp`) · **Used by:** [`keyspace`](keyspace.md)

## Purpose

Replaces `unordered_map` for the stored data. `unordered_map` moves every key in one go when it grows, and on a
single-threaded server every client waits for that. `HashMap` spreads the move over many operations.

## API

| Method | Result |
| --- | --- |
| `find(key)` | Pointer to the value, or `nullptr` |
| `contains(key)` | Whether the key exists |
| `insert_or_assign(key, value)` | Adds the key or overwrites its value |
| `erase(key)` | `true` if the key existed |
| `size()` | Number of keys |
| `clear()` | Deletes everything and goes back to 16 buckets |
| `is_rehashing()` | `true` while keys are still in the old table |
| `rehash_for(limit)` | Moves buckets until done or until the time is up |

## State

| Field | Meaning |
| --- | --- |
| `buckets` | The current table. Every new key goes here |
| `old_buckets` | The table being emptied. No buckets when no rehash is running |
| `rehash_index` | The next old bucket to move |
| `count` | Keys in both tables together |

## How it works

**Separate chaining.** A bucket is a linked list of nodes. The number of buckets is a power of two, so
`hash & (size - 1)` picks a bucket and gives the same answer as `hash % size`.

**A table in the middle of a rehash:**

```
old_buckets (size 4)          buckets (size 8)
[0] moved                     [0] -> A
[1] moved                     [1] -> D
[2] -> B   <- rehash_index    [4] -> C
[3] -> E
```

| Moment | What happens |
| --- | --- |
| More than 75% full | A table twice the size is created. No key moves yet |
| Less than 10% full | The same, with a table half the size (never below 16) |
| `find`, `insert_or_assign`, `erase` | First move 2 old buckets, then do their own work |
| Server is idle | `rehash_for` moves buckets in groups of 100 |
| Last old bucket moved | The old table's memory is freed |

**Lookups check both tables.** New keys go only to the current table, so the old one can only get emptier.

**Why 2 buckets per operation.** Growing from `N` buckets starts at about `0.75N` keys, and the next growth is at
`1.5N`. That is about `0.75N` inserts away. Moving 2 buckets each time takes `N/2` operations, so the move is finished
first. One bucket at a time would need `N` operations, which is too late.

**Why the wide gap between 75% and 10%.** With close limits, a few inserts and erases around them would make the table
grow and shrink again and again.

**Why `rehash_for` also checks for shrinking.** `erase` cannot start a shrink while a rehash is running. If the erases
then stop, nothing else would notice that the table is much too big. Growing needs no such check: only an insert adds
keys, and every insert of a new key checks.

## Gotchas

- A pointer from `find` stays valid during a rehash, because nodes are relinked and never copied. It becomes invalid
  when that key is erased or the table is cleared.
- `contains` is `const`, so it does not move any buckets.
- Creating a very large table still causes a pause, because `vector` writes `nullptr` into every bucket. See the
  numbers in [Phase 4](../phases/phase-4.md).
- `std::hash` is not keyed. Someone who can choose the keys could pick ones that all land in one bucket. Redis uses
  SipHash with a secret key to prevent this.

## Tests (`tests/hash_map_test.cpp`)

Insert, overwrite and erase in both tables, clear during a rehash, shrinking, keys that all collide, and 600,000 random
operations compared with `unordered_map`.
