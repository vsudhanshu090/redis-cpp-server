#include "kvcore/storage/keyspace.h"

#include <chrono>

namespace kv {

string* Keyspace::get(const string& key) {
    return db.find(key);
}

void Keyspace::set(const string& key, string value) {
    db.insert_or_assign(key, move(value));
}

bool Keyspace::erase(const string& key) {
    return db.erase(key);
}

bool Keyspace::contains(const string& key) const {
    return db.contains(key);
}

size_t Keyspace::size() const {
    return db.size();
}

bool Keyspace::is_rehashing() const {
    return db.is_rehashing();
}

void Keyspace::rehash_when_idle() {
    db.rehash_for(chrono::milliseconds(1));
}

void Keyspace::clear() {
    db.clear();
}

}