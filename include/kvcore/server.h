#pragma once 

#include "kvcore/fd.h"
#include "kvcore/event_loop.h"
#include "kvcore/buffer.h"
#include "kvcore/keyspace.h"

#include <cstdint>
#include <unordered_map>

using namespace std;

namespace kv {

// Everything the server remembers about one client
struct Connection {
    Fd fd;
    Buffer in;
    Buffer out;
    bool closing = false;
};

class Server {
private:
    Fd listener;
    EventLoop loop;
    Keyspace keyspace;
    unordered_map<int, Connection> connections;     // [client_fd , Connection]
    
    void accept_clients();
    void handle_event(const Event& event);

    // They return false when the connection must be closed now
    bool read_input(Connection& conn);
    bool flush_output(Connection& conn);
    bool update_interest(Connection& conn);

    void process_input(Connection& conn);
    void close_connection(int fd);

public:
    explicit Server(uint16_t port);

    // Runs the event loop forever
    void run();
};

}
