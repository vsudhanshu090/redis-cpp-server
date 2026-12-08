#include <gtest/gtest.h>
#include <kvcore/server.h>

TEST(Smoke, MathWorking) {
    EXPECT_EQ(1+1, 2);
}

TEST(Smoke, answerIs10) {
    EXPECT_EQ(kv::answer(), 10);
}