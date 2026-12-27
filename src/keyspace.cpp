#include "kvcore/keyspace.h"

#include <utility>

namespace kv {

string* Keyspace::get(const string& key) {
    auto it = db.find(key);
    if (it == db.end()) {
        return nullptr;
    }
    return &it->second;
}

void Keyspace::set(const string& key, string value) {
    db.insert_or_assign(key, move(value));
}

bool Keyspace::erase(const string& key) {
    return db.erase(key) == 1;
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