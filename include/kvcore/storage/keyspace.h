#pragma once

#include "kvcore/storage/hash_map.h"

#include <cstddef>
#include <string>
#include <cstdint>

using namespace std;

namespace kv {

// Milliseconds since 1 Jan 1970 (UNIX time)
int64_t now_ms();

// All keys and values stored on the server
class Keyspace {
private:
    HashMap<string, string> db;
    HashMap<string, int64_t> expires;

    // Lazy expiry
    void delete_if_expired(const string& key);

public:
    explicit Keyspace(Clock clock_function = now_ms);

    // Pointer to the value, or nullptr if the key is missing
    string* get(const string& key);

    // Inserts the key or overwrites its value
    void set(const string& key, string value);

    // Returns true if the key existed and deleted, otherwise false
    bool erase(const string& key);

    // Returns true if the key exists, otherwise false
    bool contains(const string& key);

    // Number of keys stored
    size_t size() const;

    // True when the hash table is still rehashing
    bool is_rehashing() const;

    // Continues the rehash for at most 1ms
    void rehash_when_idle();

    // Makes the key expire in ttl_ms from now, returns false if the key is missing
    bool expire_in(const string& key, int64_t ttl_ms);

    // Milliseconds left, -1 if the key has no TTL, -2 if the key doesn't exist
    int64_t ttl(const string& key);

    // Removes the TTL, returns false if there was none
    bool persist(const string& key);

    // Clears the redis db
    void clear();

};

}

