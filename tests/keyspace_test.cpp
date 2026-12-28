#include <gtest/gtest.h>
#include <kvcore/storage/keyspace.h>

#include <string>

using namespace std;

TEST(Keyspace, StartsEmpty) {
    kv::Keyspace keyspace;
    EXPECT_EQ(keyspace.size(), 0u);
    EXPECT_EQ(keyspace.get("missing"), nullptr);
    EXPECT_FALSE(keyspace.contains("missing"));
}

TEST(Keyspace, SetThenGet) {
    kv::Keyspace keyspace;
    keyspace.set("name", "redis");
    ASSERT_NE(keyspace.get("name"), nullptr);
    EXPECT_EQ(*keyspace.get("name"), "redis");
    EXPECT_TRUE(keyspace.contains("name"));
}

TEST(Keyspace, SetOverwritesWithoutAddingAKey) {
    kv::Keyspace keyspace;
    keyspace.set("name", "old");
    keyspace.set("name", "new");
    ASSERT_NE(keyspace.get("name"), nullptr);
    EXPECT_EQ(*keyspace.get("name"), "new");
    EXPECT_EQ(keyspace.size(), 1u);
}

TEST(Keyspace, EmptyValueIsNotAMissingKey) {
    kv::Keyspace keyspace;
    keyspace.set("empty", "");
    ASSERT_NE(keyspace.get("empty"), nullptr);
    EXPECT_EQ(*keyspace.get("empty"), "");
}

TEST(Keyspace, EraseReportsWhetherTheKeyExisted) {
    kv::Keyspace keyspace;
    keyspace.set("name", "redis");
    EXPECT_TRUE(keyspace.erase("name"));
    EXPECT_FALSE(keyspace.erase("name"));
    EXPECT_EQ(keyspace.size(), 0u);
    EXPECT_EQ(keyspace.get("name"), nullptr);
}

TEST(Keyspace, ClearRemovesEverything) {
    kv::Keyspace keyspace;
    keyspace.set("a", "1");
    keyspace.set("b", "2");
    keyspace.clear();
    EXPECT_EQ(keyspace.size(), 0u);
    EXPECT_FALSE(keyspace.contains("a"));
}
