#include "kvcore/net/event_loop.h"

#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <string>

namespace kv {

EventLoop::EventLoop(int max_events) {
    epfd = Fd(::epoll_create1(EPOLL_CLOEXEC));
    ready.resize(max_events);
    if (!epfd.valid()) {
        throw runtime_error("epoll_create1 failed: " + string(strerror(errno)));
    }
}

void EventLoop::add(int fd, uint32_t events) {
    epoll_event ev{};
    ev.events = events;
    ev.data.fd = fd;
    if (::epoll_ctl(epfd.get(), EPOLL_CTL_ADD, fd, &ev) == -1) {
        throw runtime_error("epoll_ctl ADD failed: " + string(strerror(errno)));
    }
}

void EventLoop::modify(int fd, uint32_t events) {
    epoll_event ev{};
    ev.events = events;
    ev.data.fd = fd;
    if (::epoll_ctl(epfd.get(), EPOLL_CTL_MOD, fd, &ev) == -1) {
        throw runtime_error("epoll_ctl MOD failed: " + string(strerror(errno)));
    }
}

void EventLoop::remove(int fd) {
    ::epoll_ctl(epfd.get(), EPOLL_CTL_DEL, fd, nullptr);
}

vector<Event> EventLoop::wait(int timeout_ms) {
    vector<Event> events;
    int n = ::epoll_wait(epfd.get(), ready.data(), static_cast<int>(ready.size()), timeout_ms);
    if (n == -1) {
        if (errno == EINTR)
            return events;
        throw runtime_error("epoll_wait failed: " + string(strerror(errno)));
    }
    for (int i{};i<n;i++) {
        events.push_back({ready[i].data.fd, ready[i].events});
    }
    return events;
}

}
