#pragma once

#include "kvcore/storage/hash_map.h"

#include <cstddef>
#include <string>

using namespace std;

namespace kv {

// All keys and values stored on the server
class Keyspace {
private:
    HashMap<string, string> db;

public:
    // Pointer to the value, or nullptr if the key is missing
    string* get(const string& key);

    // Inserts the key or overwrites its value
    void set(const string& key, string value);

    // Returns true if the key existed and deleted, otherwise false
    bool erase(const string& key);

    // Returns true if the key exists, otherwise false
    bool contains(const string& key) const;

    // Number of keys stored
    size_t size() const;

    // True when the hash table is still rehashing
    bool is_rehashing() const;

    // Continues the rehash for at most 1ms
    void rehash_when_idle();

    // Clears the redis db
    void clear();

};

}

