#pragma once

#include <cstddef>
#include <string>
#include <unordered_map>

using namespace std;

namespace kv {

// All keys and values stored on the server
class Keyspace {
private:
    unordered_map<string, string> db;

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

    // Clears the redis db
    void clear();

};

}

