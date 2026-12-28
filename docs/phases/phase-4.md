# Phase 4: our own hash table

**Goal:** store the data in a hash table that never makes clients wait while all of its keys are moved.

## The problem

One thread serves every client. When `unordered_map` grows, it moves all of its keys inside a single insert. With
millions of keys that takes about a second, and nobody gets a reply until it is done. The average insert still looks
fast, which is why the slowest one has to be measured.

## The big picture

```
Server -- idle? --> Keyspace::rehash_when_idle
   |                        |
   +-> commands -> Keyspace -> HashMap: buckets + old_buckets
```

| Layer | Source | Change in this phase |
| --- | --- | --- |
| Storage | [`hash_map`](../files/hash_map.md) | New: the table itself |
| Storage | [`keyspace`](../files/keyspace.md) | Uses `HashMap`, passes on the idle work |
| Connections | [`server`](../files/server.md) | Moves buckets when no client needs anything |

The commands did not change at all, because they only know `Keyspace`.

## Key ideas

**Two tables during a resize.** Growing only creates the new table. The keys follow a few buckets at a time, and until
then lookups check both.

**Everyone pays a little.** Each operation moves 2 buckets. That is enough to finish before the next growth is due.

**Idle time is free.** When no events are waiting, the server moves buckets for up to 1 ms and then looks for clients
again. The total work is the same, but nobody is waiting for it.

**Shrinking works the same way.** Below 10% full, the keys move to a table half the size.

## Results

Slowest and average single insert while adding 10 million keys, from one run of `bench/latency_bench.cpp` on the
project laptop (WSL2, release build):

| Table | Slowest | Average |
| --- | --- | --- |
| `unordered_map` | about 1200 ms | 833 ns |
| `HashMap` | 138 ms | 734 ns |

The pause that remains comes from creating the largest bucket array. `vector` writes `nullptr` into 16 million buckets,
which is 128 MB. `calloc` avoids this, because Linux hands out zeroed memory page by page on first use. In a trial it
brought the slowest insert down to 1 to 2.5 ms, compared with 50 to 60 ms for `vector` on the same machine. It needs a
small memory-owning class in place of `vector`, so it was left out to keep the code simple.

To repeat the measurement (one table per run, because memory freed by one slows down the other):

```
cmake --preset release && cmake --build --preset release
./build/release/latency_bench std
./build/release/latency_bench
```

## Tests

| Test file | What it protects |
| --- | --- |
| `hash_map_test.cpp` | The table on its own, including every operation during a rehash |
| `keyspace_test.cpp`, `command_test.cpp` | Same answers as before, and the right size after a delete |

## Left out on purpose

- `calloc` for the bucket array, as explained above
- A keyed hash function to resist chosen keys
- Open addressing, which is kinder to the CPU cache but makes erasing and incremental rehashing harder

## Glossary

| Term | Meaning |
| --- | --- |
| Bucket | One slot of the table, holding a list of keys |
| Collision | Two keys that land in the same bucket |
| Load factor | Keys divided by buckets |
| Rehash | Moving keys to a table of another size |
| Incremental rehash | A rehash done in small steps |
