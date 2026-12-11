#include "kvcore/net.h"
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <stdexcept>
#include <string>
#include <cstring>

using namespace std;

namespace kv {

/*
::socket(AF_INET, SOCK_STREAM, 0) -> creates a socket and returns its file descriptior
- AF_INET : Tells the OS that we want IPv4 addressing (AF_INET6 -> IPv6)
- SOCK_STREAM : We want stream oriented socket i.e TCP
- 0 : Asks linux to select the default protocol, for IPv4 + SOCK_STREAM, that means TCP

Now lets say, the server starts on 127.0.0.1:8000
And there are 3 clients, they can't use the same socket to communicate with all three clients
Therefore we have:
Listening socket: Accepts incoming connection requests
Connection socket: Communicates with an individual connected client

We created the listening socket via "Fd fd(::socket(AF_INET, SOCK_STREAM, 0));" after "::listen(fd.get, SOMAXCONN);"
Its job is only to accept incoming connections

When the client connects, the server calls accept_client
int client_fd = accept(listener_fd, nullptr, nullptr);
This new fd represents the connection between server and that particular client
Therefore, we can now transfer data independently
read(client_a_fd, ...);
write(client_a_fd, ...);
read(client_b_fd, ...);
write(client_b_fd, ...);

So this is why accept_client is in a while loop -> it blocks until a client arrives

Now after creating a listening socket, we have to provide it IP address and socket -> using bind
- sockaddr_in : A struct that represents an IPv4 socket address
- sockaddr_in6 : A struct that represents an IPv6 socket address
- sockaddr : A generic socket address struct used by socket API

- INADDR_LOOPBACK : 127.0.0.1 : localhost (same machine only)
- INADDR_ANY : 0.0.0.0 : localhost, ethernet, wifi

TCP connection needs both sides to establish connection state before application data can be exchanged
1. client sends SYN
2. server acknowledges and responds SYN + ACK
3. client acknowledges server's reponse and sends ACK
The kernel handles the TCP connection not us, not our accept_client. We just retrieve that connection

::accept(listener.get(), nullptr, nullptr);
Here, we send nullptr twice, because we dont need the client's IP address or port, we only want the connected socket
This is a blocking process, it is put to sleep by the OS until the relevant event occurs

EINTR -> interrupted system call, it doesn't necessarily mean something is fundamentally wrong with the socket
It just means the system call was interrupted, so we should retry

Now, to receive bytes from client/server, we use read_some using linux read() system call
ssize_t n = ::read(int fd, void* buf, size_t count)
- fd : file descriptor to read from
- buf : memory where bytes are stored
- count : maximum number of bytes to read

if n>0, some bytes are read into buffer
if n=0, EOF, no more bytes to receive
if n=-1, error, but check errno if it is not EINTR

Now, to send bytes to client/server, we use write_all using linux send() system call
ssize_t n = ::send(fd.get(), data.data()+sent, data.size()-sent, MSG_NOSIGNAL);
- string_view : basically has a char* data and int size
- MSG_NOSIGNAL : helps prevent termination of process due to SIGPIPE (when client connects, then disconnects, and our server tries to send data to that client, without this SIGPIPE could terminate the process due to a single client)

Similar to read, the bytes can we sent in multiple packets and so we use a while loop

INSPECTING AND TESTING THESE OPERATIONS:
1. ss (socket stats) : inspect sockets and network connections
ss -ltn
l for listening sockets, t for tcp, n for numeric addresses and ports

2. nc (netcat) : act as simple TCP client or server
nc 127.0.0.1 8000
This creates a TCP connection to this IP and port
*/

Fd kv::create_listener(uint16_t port) {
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

Fd kv::accept_client(const Fd& listener) {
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

ssize_t kv::read_some(const Fd& fd, char* buf, size_t cap) {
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

bool kv::write_all(const Fd& fd, string_view data) {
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

}