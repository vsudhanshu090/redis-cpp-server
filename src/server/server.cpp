#include "kvcore/server/server.h"
#include "kvcore/net/buffer.h"
#include "kvcore/net/net.h"
#include "kvcore/protocol/resp.h"
#include "kvcore/protocol/reply.h"
#include "kvcore/commands/command.h"

#include <array>
#include <cerrno>
#include <string>
#include <utility>
#include <vector>

namespace kv {

Server::Server(uint16_t port) : listener(create_listener(port)) {
    set_nonblocking(listener);
    loop.add(listener.get(), EPOLLIN);
}

void Server::run() {
    while(true) {
        // Dont sleep while there are still buckets to move
        int timeout_ms = -1;
        if (keyspace.is_rehashing())
            timeout_ms = 0;

        vector<Event> events = loop.wait(timeout_ms);
        if (events.empty())
            keyspace.rehash_when_idle();
        
        for (const Event& event : events) {
            if (event.fd == listener.get())
                accept_clients();
            else
                handle_event(event);
        }
    }
}

void Server::accept_clients() {
    while(true) {
        Fd client = accept_client(listener);
        if (!client.valid())
            return;
        set_nonblocking(client);

        int fd = client.get();
        loop.add(fd, EPOLLIN);
        Connection& conn = connections[fd];
        conn.fd = move(client);
    }
}

void Server::handle_event(const Event& event) {
    auto it = connections.find(event.fd);
    if (it == connections.end())
        return;
    Connection& conn = it->second;
    
    bool alive = (event.events & EPOLLERR) == 0;
    if (alive && !conn.closing && (event.events & (EPOLLIN | EPOLLHUP)))
        alive = read_input(conn);
    if (alive)
        alive = flush_output(conn);
    if (alive)
        alive = update_interest(conn);
    if (!alive)
        close_connection(event.fd);
}

bool Server::read_input(Connection& conn) {
    array<char, 4096> chunk{};
    ssize_t n = read_some(conn.fd, chunk.data(), chunk.size());

    if (n > 0) {
        conn.in.append(chunk.data(), static_cast<size_t>(n));
        process_input(conn);
        return true;
    }

    if (n == 0) {
        conn.closing = true;    //client finished sending, we may still owe replies
        return true;
    }
    return (errno == EAGAIN || errno == EWOULDBLOCK);
}

void Server::process_input(Connection& conn) {
    string output;

    while(!conn.in.empty()) {
        ParseResult result = parse_command(conn.in.view());
        if (result.status == ParseStatus::Incomplete)
            break;
        if (result.status == ParseStatus::Error) {
            write_error(output, "ERR Protocol error");
            conn.closing = true;
            break;
        }

        vector<string> args;
        string error;
        if (!parse_command_args(result.value, args, error)) {
            write_error(output, "ERR Protocol error : " + error);
            conn.closing = true;
            break;
        }

        dispatch_command(args, keyspace, output);
        conn.in.consume(result.consumed);        
    }
    conn.out.append(output.data(), output.size());
}

bool Server::flush_output(Connection& conn) {
    while(!conn.out.empty()) {
        ssize_t n = write_some(conn.fd, conn.out.view());
        if (n == -1) {
            return errno == EAGAIN || errno == EWOULDBLOCK;
        }
        conn.out.consume(static_cast<size_t>(n));
    }
    return true;
}

bool Server::update_interest(Connection& conn) {
    uint32_t events = 0;
    if (!conn.closing) 
        events |= EPOLLIN;
    if (!conn.out.empty())
        events |= EPOLLOUT;
    if (events == 0)
        return false;       // NOTING LEFT TO SEND - close it
    loop.modify(conn.fd.get(), events);
    return true;
}

void Server::close_connection(int fd) {
    loop.remove(fd);
    connections.erase(fd);
}

}

