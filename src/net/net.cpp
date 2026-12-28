#include "kvcore/net/net.h"
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <fcntl.h>

#include <cerrno>
#include <stdexcept>
#include <string>
#include <cstring>

namespace kv {

Fd create_listener(uint16_t port) {
    // socket() : create a socket fd
    Fd fd(::socket(AF_INET, SOCK_STREAM, 0));
    if (!fd.valid()) {
        throw runtime_error("socket failed: " + string(strerror(errno)));
    }
    
    // setsocketopt() : configure socket behavior
    int opt = 1;
    if (setsockopt(fd.get(), SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        throw runtime_error("setsocketopt failed: " + string(strerror(errno)));
    }
    
    // bind() : assign an IP and port
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::bind(fd.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == -1) {
        throw runtime_error("bind failed: " + string(strerror(errno)));
    }

    // listen() : make it a listening socket
    if (::listen(fd.get(), SOMAXCONN) == -1) {
        throw runtime_error("bind failed: " + string(strerror(errno)));
    }

    return fd;
}

Fd accept_client(const Fd& listener) {
    while(true) {
        Fd client_fd(::accept(listener.get(), nullptr, nullptr));
        if (!client_fd.valid()) {
            if (errno == EINTR)     //system interrupt - we should retry
                continue;
            return Fd(-1);
        }
        return client_fd;
    }
}

ssize_t read_some(const Fd& fd, char* buf, size_t cap) {
    while(true) {
        ssize_t n = ::read(fd.get(), buf, cap);
        if (n == -1) {
            if (errno == EINTR)     //system interrupt - we should retry
                continue;
            return -1;
        }
        return n;
    }
}

bool write_all(const Fd& fd, string_view data) {
    size_t sent = 0;
    while(sent < data.size()) {
        ssize_t n = ::send(fd.get(), data.data()+sent, data.size()-sent, MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EINTR)     //system interrupt - we should retry
                continue;
            return false;
        }
        sent += static_cast<size_t>(n);
    }
    return true;
}

void set_nonblocking(const Fd& fd) {
    int flags = ::fcntl(fd.get(), F_GETFL, 0);
    if (flags == -1) {
        throw runtime_error("fcntl F_GETFL failed: " + string(strerror(errno)));
    }
    if (::fcntl(fd.get(), F_SETFL, flags | O_NONBLOCK) == -1) {
        throw runtime_error("fcntl F_SETFL failed: " + string(strerror(errno)));
    }
}

ssize_t write_some(const Fd& fd, string_view data) {
    while(true) {
        ssize_t n = ::send(fd.get(), data.data(), data.size(), MSG_NOSIGNAL);
        if (n == -1 && errno == EINTR)
            continue;
        return n;
    }
}

}