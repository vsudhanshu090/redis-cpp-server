#include "kvcore/storage/keyspace.h"

#include <chrono>

namespace kv {

int64_t now_ms() {
    auto now = chrono::system_clock::now().time_since_epoch();
    return chrono::duration_cast<chrono::milliseconds>(now).count();
}

string* Keyspace::get(const string& key) {
    delete_if_expired(key);
    return db.find(key);
}

void Keyspace::set(const string& key, string value) {
    db.insert_or_assign(key, move(value));
    expires.erase(key);
}

bool Keyspace::erase(const string& key) {
    delete_if_expired(key);
    expires.erase(key);
    return db.erase(key);
}

bool Keyspace::contains(const string& key) {
    delete_if_expired(key);
    return db.contains(key);
}

size_t Keyspace::size() const {
    return db.size();
}

bool Keyspace::is_rehashing() const {
    return db.is_rehashing() || expires.is_rehashing();
}

void Keyspace::rehash_when_idle() {
    if (db.is_rehashing())
        db.rehash_for(chrono::milliseconds(1));
    else
        expires.rehash_for(chrono::milliseconds(1));
}

void Keyspace::delete_if_expired(const string& key) {
    const int64_t* deadline = expires.find(key);
    if (deadline == nullptr || now_ms() < *deadline) 
        return;
    db.erase(key);
    expires.erase(key);
}

bool Keyspace::expire_in(const string& key, int64_t ttl_ms) {
    if (!contains(key))
        return false;
    expires.insert_or_assign(key, now_ms() + ttl_ms);
    delete_if_expired(key);
    return true;
}

int64_t Keyspace::ttl(const string& key) {
    if (!contains(key))
        return -2;
    const int64_t* deadline = expires.find(key);
    if (deadline == nullptr)
        return -1;
    return max<int64_t>(*deadline - now_ms(), 0);
}

bool Keyspace::persist(const string& key) {
    delete_if_expired(key);
    return expires.erase(key);
}

void Keyspace::clear() {
    db.clear();
    expires.clear();
}

}