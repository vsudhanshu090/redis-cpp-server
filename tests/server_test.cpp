#include <gtest/gtest.h>
#include <kvcore/net/fd.h>
#include <kvcore/net/net.h>
#include <kvcore/server/server.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <csignal>
#include <string>
#include <thread>

namespace {

const std::string PING = "*1\r\n$4\r\nPING\r\n";
const std::string PONG = "+PONG\r\n";

// Server::run() never returns, so each test runs it in a child process and kills it afterwards.
// Every test uses its own port because ctest may run them in parallel
class ServerProcess {
private:
    pid_t pid = -1;
    uint16_t port;

public:
    explicit ServerProcess(uint16_t port) : port(port) {
        pid = ::fork();
        if (pid == 0) {
            try {
                kv::Server server(port);
                server.run();
            }
            catch (...) {
            }
            ::_exit(1);
        }
    }

    ~ServerProcess() {
        if (pid > 0) {
            ::kill(pid, SIGKILL);
            ::waitpid(pid, nullptr, 0);
        }
    }

    ServerProcess(const ServerProcess&) = delete;
    ServerProcess& operator=(const ServerProcess&) = delete;

    bool running() const {
        return ::waitpid(pid, nullptr, WNOHANG) == 0;
    }

    // Connects, retrying while the child is still starting up
    kv::Fd connect() const {
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

        for (int attempt = 0; attempt < 200; attempt++) {
            kv::Fd fd(::socket(AF_INET, SOCK_STREAM, 0));
            if (::connect(fd.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0) {
                // A broken server should fail the test, not hang it
                timeval timeout{5, 0};
                ::setsockopt(fd.get(), SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
                return fd;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return kv::Fd();
    }
};

// Reads until size bytes arrived, the server closed, or the timeout hit
std::string receive(const kv::Fd& fd, size_t size) {
    std::string result;
    char buf[4096];
    while (result.size() < size) {
        ssize_t n = kv::read_some(fd, buf, sizeof(buf));
        if (n <= 0) {
            break;
        }
        result.append(buf, static_cast<size_t>(n));
    }
    return result;
}

bool closed_by_server(const kv::Fd& fd) {
    char c;
    return kv::read_some(fd, &c, 1) == 0;
}

}

TEST(Server, IdleClientDoesNotBlockOthers) {
    ServerProcess server(17101);
    kv::Fd idle = server.connect();
    kv::Fd active = server.connect();
    ASSERT_TRUE(idle.valid());
    ASSERT_TRUE(active.valid());

    ASSERT_TRUE(kv::write_all(active, PING));
    EXPECT_EQ(receive(active, PONG.size()), PONG);
    ASSERT_TRUE(kv::write_all(idle, PING));
    EXPECT_EQ(receive(idle, PONG.size()), PONG);
}

TEST(Server, CommandSplitAcrossWritesIsJoined) {
    ServerProcess server(17102);
    kv::Fd client = server.connect();
    ASSERT_TRUE(client.valid());

    ASSERT_TRUE(kv::write_all(client, "*1\r\n$4\r\nPI"));
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    ASSERT_TRUE(kv::write_all(client, "NG\r\n"));
    EXPECT_EQ(receive(client, PONG.size()), PONG);
}

TEST(Server, AnswersPipelinedCommandsInOrder) {
    ServerProcess server(17103);
    kv::Fd client = server.connect();
    ASSERT_TRUE(client.valid());

    ASSERT_TRUE(kv::write_all(client, PING + "*2\r\n$4\r\nECHO\r\n$2\r\nhi\r\n"));
    const std::string expected = PONG + "$2\r\nhi\r\n";
    EXPECT_EQ(receive(client, expected.size()), expected);
}

TEST(Server, ProtocolErrorIsReportedThenConnectionClosed) {
    ServerProcess server(17104);
    kv::Fd client = server.connect();
    ASSERT_TRUE(client.valid());

    ASSERT_TRUE(kv::write_all(client, "garbage\r\n"));
    const std::string expected = "-ERR Protocol error\r\n";
    EXPECT_EQ(receive(client, expected.size()), expected);
    EXPECT_TRUE(closed_by_server(client));
}

TEST(Server, RepliesAfterClientStopsSending) {
    ServerProcess server(17105);
    kv::Fd client = server.connect();
    ASSERT_TRUE(client.valid());

    ASSERT_TRUE(kv::write_all(client, PING));
    ASSERT_EQ(::shutdown(client.get(), SHUT_WR), 0);
    EXPECT_EQ(receive(client, PONG.size()), PONG);
    EXPECT_TRUE(closed_by_server(client));
}

TEST(Server, LargeReplyArrivesWhole) {
    ServerProcess server(17106);
    kv::Fd client = server.connect();
    ASSERT_TRUE(client.valid());

    const std::string payload(8 * 1024 * 1024, 'x');
    const std::string bulk = "$" + std::to_string(payload.size()) + "\r\n" + payload + "\r\n";
    ASSERT_TRUE(kv::write_all(client, "*2\r\n$4\r\nECHO\r\n" + bulk));

    // Let the server fill the send buffer before we start reading, so it has to use EPOLLOUT
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    EXPECT_EQ(receive(client, bulk.size()), bulk);
}

TEST(Server, ClientsShareOneKeyspace) {
    ServerProcess server(17108);
    kv::Fd writer = server.connect();
    kv::Fd reader = server.connect();
    ASSERT_TRUE(writer.valid());
    ASSERT_TRUE(reader.valid());

    const std::string ok = "+OK\r\n";
    ASSERT_TRUE(kv::write_all(writer, "*3\r\n$3\r\nSET\r\n$1\r\nk\r\n$2\r\nhi\r\n"));
    ASSERT_EQ(receive(writer, ok.size()), ok);

    const std::string value = "$2\r\nhi\r\n";
    ASSERT_TRUE(kv::write_all(reader, "*2\r\n$3\r\nGET\r\n$1\r\nk\r\n"));
    EXPECT_EQ(receive(reader, value.size()), value);
}

TEST(Server, SurvivesClientLeavingMidCommand) {
    ServerProcess server(17107);
    {
        kv::Fd client = server.connect();
        ASSERT_TRUE(client.valid());
        ASSERT_TRUE(kv::write_all(client, "*2\r\n$4\r\nEC"));
    }
    kv::Fd next = server.connect();
    ASSERT_TRUE(next.valid());
    ASSERT_TRUE(kv::write_all(next, PING));
    EXPECT_EQ(receive(next, PONG.size()), PONG);
    EXPECT_TRUE(server.running());
}
