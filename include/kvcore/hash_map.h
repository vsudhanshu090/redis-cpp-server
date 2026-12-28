#pragma once 

#include <cstddef>
#include <functional>
#include <utility>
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

    vector<Node*> buckets;
    size_t count = 0;

    static size_t bucket_index(const K& key, size_t bucket_count) {
        return hash<K>{}(key) & (bucket_count - 1);         // equivalent to (hash % bucket_count) as we are using powers of 2
    }

    // Finds the node for a key in the hashmap
    Node* find_node(const K& key) const {
        size_t index = bucket_index(key, buckets.size());
        Node* node = buckets[index];
        while(node != nullptr) {
            if (node->key == key)
                return node;
            node = node->next;
        }
        return nullptr;
    }

    // Rehash - Doubles the buckets and moves every node to its new bucket
    void grow() {
        vector<Node*> bigger(buckets.size()*2, nullptr);
        for (Node* node : buckets) {
            while (node != nullptr) {
                Node* next = node->next;
                size_t index = bucket_index(node->key, bigger.size());
                node->next = bigger[index];
                bigger[index] = node;
                node = next;
            }
        }
        buckets = move(bigger);
    }

public:
    explicit HashMap() : buckets(16, nullptr), count(0) {}

    HashMap(const HashMap&) = delete;
    HashMap& operator=(const HashMap&) = delete;

    V* find(const K& key) {
        Node* node = find_node(key);
        if (node == nullptr)
            return nullptr;
        return &node->value;
    }

    bool contains(const K& key) const {
        return find_node(key) != nullptr;
    }

    void insert_or_assign(const K& key, V value) {
        Node* node = find_node(key);
        if (node != nullptr) {
            node->value = move(value);
            return;
        }

        // Load factor = 0.75, rehash when it exceeds that
        // Load factor = (number of elements) / (number of buckets)
        if (count > 0.75 * buckets.size()) 
            grow();
        
        size_t index = bucket_index(key, buckets.size());
        buckets[index] = new Node{key, move(value), buckets[index]};
        count++;
    }

    bool erase(const K& key) {
        size_t index = bucket_index(key, buckets.size());
        Node* cur = buckets[index];
        Node* prev = nullptr;
        while (cur != nullptr) {
            if (cur->key == key) {
                if (prev == nullptr)
                    buckets[index] = cur->next;
                else
                    prev->next = cur->next;
                delete cur;
                count--;
                return true;
            }
            prev = cur;
            cur = cur->next;
        }
        return false;
    }

    // Number of elements in the hashmap
    size_t size() const {
        return count;
    }

    // Deletes every node and goes back to 16 empty buckets (default)
    void clear() {
        for (Node* node : buckets) {
            while (node != nullptr) {
                Node* next = node->next;
                delete node;
                node = next;
            }
        }
        buckets.assign(16, nullptr);
        count = 0;
    }

    ~HashMap() {
        clear();
    }
};

}