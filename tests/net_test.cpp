#include <gtest/gtest.h>
#include <kvcore/net/fd.h>
#include <kvcore/net/net.h>

#include <cerrno>
#include <string>
#include <sys/socket.h>

namespace {

void make_pair(kv::Fd& a, kv::Fd& b) {
    int fds[2];
    ASSERT_EQ(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds), 0);
    a.reset(fds[0]);
    b.reset(fds[1]);
}

}

TEST(Net, NonBlockingReadReturnsEagain) {
    kv::Fd a, b;
    make_pair(a, b);
    kv::set_nonblocking(a);

    char buf[16];
    EXPECT_EQ(kv::read_some(a, buf, sizeof(buf)), -1);
    EXPECT_TRUE(errno == EAGAIN || errno == EWOULDBLOCK);
}

TEST(Net, WriteSomeStopsWhenSendBufferIsFull) {
    kv::Fd a, b;
    make_pair(a, b);
    kv::set_nonblocking(a);

    const std::string data(8 * 1024 * 1024, 'x');
    ssize_t first = kv::write_some(a, data);
    ASSERT_GT(first, 0);
    EXPECT_LT(static_cast<size_t>(first), data.size());

    // Nobody reads from b, so the kernel buffer soon has no room at all
    ssize_t n = first;
    while (n > 0) {
        n = kv::write_some(a, data);
    }
    EXPECT_TRUE(errno == EAGAIN || errno == EWOULDBLOCK);
}
