#include "kvcore/net/fd.h"
#include <unistd.h>

namespace kv {

Fd::Fd(int fd) : fd(fd) {}

Fd::Fd(Fd&& other) noexcept : fd(other.release()) {}

Fd& Fd::operator=(Fd&& other) noexcept {
    if (this == &other)
        return *this;
    reset(other.release());
    return *this;
}

int Fd::get() const {
    return fd;
}

bool Fd::valid() const {
    return fd>=0;
}

int Fd::release() {
    int old_fd = fd;
    fd = -1;
    return old_fd;
}

void Fd::reset(int new_fd) {
    if (fd == new_fd)
        return;
    if (fd >= 0)
        ::close(fd);
    fd = new_fd;
}

Fd::~Fd() {
    reset();
}

}