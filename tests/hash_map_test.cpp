#include <gtest/gtest.h>
#include <kvcore/storage/hash_map.h>

#include <chrono>
#include <random>
#include <string>
#include <unordered_map>

using namespace std;

namespace {

// Every key gets the same hash, so they all share one bucket
struct SameHashKey {
    int id;

    bool operator==(const SameHashKey& other) const {
        return id == other.id;
    }
};

void insert_range(kv::HashMap<string, int>& table, int from, int to) {
    for (int i=from;i<to;i++) {
        table.insert_or_assign("key:" + to_string(i), i);
    }
}

void expect_range(kv::HashMap<string, int>& table, int from, int to) {
    for (int i=from;i<to;i++) {
        int* value = table.find("key:" + to_string(i));
        ASSERT_NE(value, nullptr) << "key:" << i;
        ASSERT_EQ(*value, i);
    }
}

// Adds keys until a rehash starts and returns how many keys there are
int insert_until_rehash(kv::HashMap<string, int>& table) {
    int count = 0;
    while (!table.is_rehashing()) {
        insert_range(table, count, count + 1);
        count++;
    }
    return count;
}

void finish_rehash(kv::HashMap<string, int>& table) {
    while (table.is_rehashing()) {
        table.rehash_for(chrono::milliseconds(1));
    }
}

}

template <>
struct std::hash<SameHashKey> {
    size_t operator()(const SameHashKey&) const {
        return 7;
    }
};

TEST(HashMap, StartsEmpty) {
    kv::HashMap<string, int> table;
    EXPECT_EQ(table.size(), 0u);
    EXPECT_EQ(table.find("missing"), nullptr);
    EXPECT_FALSE(table.contains("missing"));
    EXPECT_FALSE(table.erase("missing"));
    EXPECT_FALSE(table.is_rehashing());
}

TEST(HashMap, AssignKeepsOneKey) {
    kv::HashMap<string, int> table;
    table.insert_or_assign("a", 1);
    table.insert_or_assign("a", 2);
    ASSERT_NE(table.find("a"), nullptr);
    EXPECT_EQ(*table.find("a"), 2);
    EXPECT_EQ(table.size(), 1u);
}

TEST(HashMap, EraseUpdatesSize) {
    kv::HashMap<string, int> table;
    insert_range(table, 0, 3);
    EXPECT_TRUE(table.erase("key:1"));
    EXPECT_FALSE(table.erase("key:1"));
    EXPECT_EQ(table.size(), 2u);
}

TEST(HashMap, FindsEveryKeyDuringAndAfterARehash) {
    kv::HashMap<string, int> table;
    int count = insert_until_rehash(table);
    for (int i=0;i<count;i++) {
        ASSERT_TRUE(table.contains("key:" + to_string(i)));
    }
    ASSERT_TRUE(table.is_rehashing());      // contains() does not move buckets
    finish_rehash(table);
    expect_range(table, 0, count);
}

TEST(HashMap, AssignsAndErasesKeysStillInTheOldTable) {
    kv::HashMap<string, int> table;
    insert_range(table, 0, 100);
    finish_rehash(table);
    int next = 100;
    while (!table.is_rehashing()) {
        insert_range(table, next, next + 1);
        next++;
    }

    // The rehash has only just started, so nearly every key is in the old table
    table.insert_or_assign("key:5", 500);
    EXPECT_TRUE(table.erase("key:6"));
    ASSERT_TRUE(table.is_rehashing());
    EXPECT_EQ(table.size(), static_cast<size_t>(next - 1));

    finish_rehash(table);
    ASSERT_NE(table.find("key:5"), nullptr);
    EXPECT_EQ(*table.find("key:5"), 500);
    EXPECT_FALSE(table.contains("key:6"));
}

TEST(HashMap, PointerSurvivesARehash) {
    kv::HashMap<string, int> table;
    table.insert_or_assign("stable", 42);
    int* before = table.find("stable");
    insert_range(table, 0, 1000);
    finish_rehash(table);
    EXPECT_EQ(table.find("stable"), before);
}

TEST(HashMap, OperationsAloneFinishARehash) {
    kv::HashMap<string, int> table;
    insert_range(table, 0, 1000);
    for (int i=0;i<2048 && table.is_rehashing();i++) {
        table.find("missing");
    }
    EXPECT_FALSE(table.is_rehashing());
    expect_range(table, 0, 1000);
}

TEST(HashMap, ShrinksAfterManyErases) {
    kv::HashMap<string, int> table;
    insert_range(table, 0, 1000);
    finish_rehash(table);

    bool shrinking = false;
    for (int i=0;i<990;i++) {
        ASSERT_TRUE(table.erase("key:" + to_string(i)));
        shrinking = shrinking || table.is_rehashing();
    }
    EXPECT_TRUE(shrinking);

    finish_rehash(table);
    EXPECT_EQ(table.size(), 10u);
    expect_range(table, 990, 1000);
}

TEST(HashMap, ClearDuringARehash) {
    kv::HashMap<string, int> table;
    insert_until_rehash(table);
    table.clear();
    EXPECT_EQ(table.size(), 0u);
    EXPECT_FALSE(table.is_rehashing());
    insert_range(table, 0, 100);
    expect_range(table, 0, 100);
}

TEST(HashMap, WorksWhenEveryKeyCollides) {
    kv::HashMap<SameHashKey, int> table;
    for (int i=0;i<300;i++) {
        table.insert_or_assign({i}, i);
    }
    for (int i=0;i<300;i+=2) {
        ASSERT_TRUE(table.erase({i}));
    }
    EXPECT_EQ(table.size(), 150u);
    for (int i=0;i<300;i++) {
        ASSERT_EQ(table.contains({i}), i % 2 == 1);
    }
}

// Runs the same random operations on our table and on unordered_map
TEST(HashMap, MatchesUnorderedMap) {
    for (unsigned seed : {1u, 2u, 3u}) {
        mt19937 random(seed);
        kv::HashMap<string, int> ours;
        unordered_map<string, int> expected;

        for (int i=0;i<200000;i++) {
            string key = to_string(random() % 5000);
            // Mostly inserts, then mostly erases, so the table grows and shrinks
            bool growing = (i / 20000) % 2 == 0;
            unsigned action = random() % 10;

            if (action < 2) {
                int* found = ours.find(key);
                auto it = expected.find(key);
                ASSERT_EQ(found != nullptr, it != expected.end());
                if (found != nullptr) {
                    ASSERT_EQ(*found, it->second);
                }
            }
            else if ((action < 9) == growing) {
                ours.insert_or_assign(key, i);
                expected[key] = i;
            }
            else {
                ASSERT_EQ(ours.erase(key), expected.erase(key) == 1);
            }
            ASSERT_EQ(ours.size(), expected.size());
        }

        for (const auto& [key, value] : expected) {
            int* found = ours.find(key);
            ASSERT_NE(found, nullptr);
            ASSERT_EQ(*found, value);
        }
    }
}
