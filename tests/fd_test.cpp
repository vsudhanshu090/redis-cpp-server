#include <gtest/gtest.h>
#include <kvcore/net/fd.h>

#include <utility>
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>

namespace {
    bool is_open(int fd) {
        return fcntl(fd, F_GETFD) != -1;
    }
}

TEST(Fd, DestructorCloses) {
    int fds[2];
    ASSERT_EQ(::pipe(fds), 0);
    ::close(fds[1]);
    {
        kv::Fd f(fds[0]);
        EXPECT_TRUE(is_open(fds[0]));
    }
    EXPECT_FALSE(is_open(fds[0]));
}

TEST(Fd, MoveConstructorTransfers) {
    int fds[2];
    ASSERT_EQ(::pipe(fds), 0);
    ASSERT_EQ(::close(fds[1]), 0);

    kv::Fd fd1(fds[0]);
    EXPECT_TRUE(is_open(fds[0]));
    EXPECT_TRUE(fd1.valid());

    kv::Fd fd2(std::move(fd1));
    EXPECT_TRUE(is_open(fds[0]));
    EXPECT_TRUE(fd2.valid());
    EXPECT_FALSE(fd1.valid());
}

TEST(Fd, MoveAssignClosesOld) {
    int fds[2];
    ASSERT_EQ(::pipe(fds), 0);

    kv::Fd fd1(fds[0]);
    kv::Fd fd2(fds[1]);
    EXPECT_TRUE(is_open(fds[0]));
    EXPECT_TRUE(is_open(fds[1]));
    EXPECT_TRUE(fd1.valid());
    EXPECT_TRUE(fd2.valid());

    fd2 = std::move(fd1);
    EXPECT_TRUE(is_open(fds[0]));
    EXPECT_FALSE(is_open(fds[1]));
    EXPECT_TRUE(fd2.valid());
    EXPECT_FALSE(fd1.valid());
}

TEST(Fd, ReleaseDoesNotClose) {
    int fds[2];
    ASSERT_EQ(::pipe(fds), 0);
    ::close(fds[1]);
    kv::Fd fd(fds[0]);
    fd.release();
    EXPECT_TRUE(is_open(fds[0]));
    EXPECT_FALSE(fd.valid());
    ::close(fds[0]);
}
