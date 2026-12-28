#include "kvcore/keyspace.h"

#include <utility>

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

void Keyspace::clear() {
    db.clear();
}

}