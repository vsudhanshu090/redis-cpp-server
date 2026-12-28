#pragma once 

#include <cstddef>
#include <functional>
#include <chrono>
#include <vector>

using namespace std;

namespace kv {

/* 
Hashtable with separate chaining (each bucket is a linked list of nodes)
In open addressing hashtable, we keep one Node per bucket, and use the next bucket if previous one is filled.
It requires special handling for deletion case, and separate chaining is simpler and convenient
*/
template <typename K, typename V>
class HashMap {
private:
    struct Node {
        K key;
        V value;
        Node* next;
    };

    vector<Node*> buckets;          // current table, all new keys go here
    vector<Node*> old_buckets;      // table being incrementally rehashed, has 0 buckets when rehash is not running
    
    size_t rehash_index = 0;        // next bucket of old_buckets to move
    size_t count = 0;               // number of keys in both tables together

    static size_t bucket_index(const K& key, size_t bucket_count) {
        return hash<K>{}(key) & (bucket_count - 1);         // equivalent to (hash % bucket_count) as we are using powers of 2
    }

    // Finds the node for a key in one table
    static Node* find_in(const vector<Node*>& table, const K& key) {
        if (table.empty())
            return nullptr;
        
        size_t index = bucket_index(key, table.size());
        Node* node = table[index];
        while (node != nullptr) {
            if (node->key == key)
                return node;
            node = node->next;
        }
        return nullptr;
    }

    // Finds the node for a key in the hashmap - during rehash it could be in either table
    Node* find_node(const K& key) const {
        Node* node = find_in(buckets, key);
        if (node == nullptr)
            node = find_in(old_buckets, key);
        return node;
    }

    // Removes the key from one table, returns true if it was there
    static bool erase_from(vector<Node*>& table, const K& key) {
        if (table.empty())
            return false;
        
        size_t index = bucket_index(key, table.size());
        Node* cur = table[index];
        Node* prev = nullptr;
        while (cur != nullptr) {
            if (cur->key == key) {
                if (prev == nullptr)
                    table[index] = cur->next;
                else
                    prev->next = cur->next;
                delete cur;
                return true;
            }
            prev = cur;
            cur = cur->next;
        }
        return false;
    }

    // Deletes all the nodes from the given table
    static void delete_nodes(vector<Node*>& table) {
        for (Node* node : table) {
            while (node != nullptr) {
                Node* next = node->next;
                delete node;
                node = next;
            }
        }
    }

    // Starts a rehash - moves all the elements to old_buckets and buckets start from new and [K,V] are transferred incrementally
    void start_rehash(size_t new_size) {
        old_buckets = move(buckets);
        buckets.assign(new_size, nullptr);
        rehash_index = 0;
    }

    // Moves bucket_count buckets from the old table to the current one
    void rehash_step(size_t bucket_count) {
        while (is_rehashing() && bucket_count>0) {
            Node* node = old_buckets[rehash_index];
            while (node != nullptr) {
                Node* next = node->next;
                size_t index = bucket_index(node->key, buckets.size());
                node->next = buckets[index];
                buckets[index] = node;
                node = next;
            }
            old_buckets[rehash_index] = nullptr;
            rehash_index++;
            bucket_count--;

            // Everything has moved, free the old table
            if (rehash_index == old_buckets.size()) 
                old_buckets = vector<Node*>();
        }
    }

    // Shrink the buckets if load factor is less than 10%
    void shrink_if_sparse() {
        if (!is_rehashing() && buckets.size() > 16 && count < 0.1 * buckets.size())
            start_rehash(buckets.size()/2);
    }

public:
    explicit HashMap() : buckets(16, nullptr) {}

    HashMap(const HashMap&) = delete;
    HashMap& operator=(const HashMap&) = delete;

    V* find(const K& key) {
        rehash_step(2);
        Node* node = find_node(key);
        if (node == nullptr)
            return nullptr;
        return &node->value;
    }

    bool contains(const K& key) const {
        return find_node(key) != nullptr;
    }

    bool is_rehashing() const {
        return old_buckets.empty() == false;
    }

    void insert_or_assign(const K& key, V value) {
        rehash_step(2);
        Node* node = find_node(key);
        if (node != nullptr) {
            node->value = move(value);
            return;
        }

        // Load factor = 0.75, rehash when it exceeds that
        // Load factor = (number of elements) / (number of buckets)
        if (is_rehashing()==false && count > 0.75 * buckets.size()) 
            start_rehash(buckets.size()*2);
        
        size_t index = bucket_index(key, buckets.size());
        buckets[index] = new Node{key, move(value), buckets[index]};
        count++;
    }

    bool erase(const K& key) {
        rehash_step(2);
        if (erase_from(buckets, key) || erase_from(old_buckets, key)) {
            count--;
            shrink_if_sparse();
            return true;
        }
        return false;
    }

    void rehash_for(chrono::milliseconds limit) {
        auto deadline = chrono::steady_clock::now() + limit;
        while (is_rehashing() && chrono::steady_clock::now() < deadline)
            rehash_step(100);
        shrink_if_sparse();
    }

    // Number of elements in the hashmap
    size_t size() const {
        return count;
    }

    // Deletes every node and goes back to 16 empty buckets (default)
    void clear() {
        delete_nodes(buckets);
        delete_nodes(old_buckets);
        buckets.assign(16, nullptr);
        old_buckets = vector<Node*>();
        count = 0;
    }

    ~HashMap() {
        clear();
    }
};

}