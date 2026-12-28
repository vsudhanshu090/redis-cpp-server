#include <gtest/gtest.h>
#include <kvcore/net/event_loop.h>
#include <kvcore/net/fd.h>

#include <unistd.h>

namespace {

struct Pipe {
    kv::Fd read_end;
    kv::Fd write_end;

    Pipe() {
        int fds[2];
        EXPECT_EQ(::pipe(fds), 0);
        read_end.reset(fds[0]);
        write_end.reset(fds[1]);
    }
};

}

TEST(EventLoop, NothingReadyTimesOut) {
    Pipe p;
    kv::EventLoop loop;
    loop.add(p.read_end.get(), EPOLLIN);
    EXPECT_TRUE(loop.wait(0).empty());
}

TEST(EventLoop, ReportsReadableFdUntilDrained) {
    Pipe p;
    kv::EventLoop loop;
    loop.add(p.read_end.get(), EPOLLIN);
    ASSERT_EQ(::write(p.write_end.get(), "ab", 2), 2);

    auto events = loop.wait(100);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].fd, p.read_end.get());
    EXPECT_TRUE(events[0].events & EPOLLIN);

    // Level-triggered: one unread byte is enough to be reported again
    char c;
    ASSERT_EQ(::read(p.read_end.get(), &c, 1), 1);
    EXPECT_EQ(loop.wait(0).size(), 1u);
    ASSERT_EQ(::read(p.read_end.get(), &c, 1), 1);
    EXPECT_TRUE(loop.wait(0).empty());
}

TEST(EventLoop, ModifyAndRemoveChangeWhatIsReported) {
    Pipe p;
    kv::EventLoop loop;
    loop.add(p.write_end.get(), EPOLLIN);
    EXPECT_TRUE(loop.wait(0).empty());

    loop.modify(p.write_end.get(), EPOLLOUT);
    EXPECT_EQ(loop.wait(0).size(), 1u);

    loop.remove(p.write_end.get());
    EXPECT_TRUE(loop.wait(0).empty());
}

TEST(EventLoop, AddingBadFdThrows) {
    kv::EventLoop loop;
    EXPECT_THROW(loop.add(-1, EPOLLIN), std::runtime_error);
}
