#pragma once

#include <kvcore/net/fd.h>

#include <cstdint>
#include <vector>
#include <sys/epoll.h>

using namespace std;

namespace kv {

// One ready fd returned by wait()
struct Event {
    int fd;
    uint32_t events;
};

// RAII wrapper for epoll
class EventLoop {
private:
    Fd epfd;
    vector<epoll_event> ready;

public:
    explicit EventLoop(int max_events = 128);

    void add(int fd, uint32_t events);
    void modify(int fd, uint32_t events);
    void remove(int fd);

    // sleeps until some fd is ready or timeout_ms passes (-1 = forever)
    vector<Event> wait(int timeout_ms);
};

}


