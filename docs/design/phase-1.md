# Phase 1: TCP server and RESP parser

Phase 1 makes the server speak real Redis protocol. `redis-cli -p 6380 PING` gets `+PONG`
back, and `ECHO` and pipelined commands work. It serves one client at a time.

## Components

| Piece | Files | Job |
| --- | --- | --- |
| `Fd` | `fd.h`, `fd.cpp` | RAII owner of a file descriptor. Movable, not copyable, closes in the destructor. |
| `net` | `net.h`, `net.cpp` | `create_listener`, `accept_client`, `read_some`, `write_all`. Thin wrappers over the socket syscalls. |
| `Buffer` | `buffer.h`, `buffer.cpp` | Per-connection input bytes: `append`, `view`, `consume`. |
| `resp` | `resp.h`, `resp.cpp` | `parse_command` turns bytes into a `RespValue` tree. |
| `reply` | `reply.h`, `reply.cpp` | `write_*` functions that append RESP replies to an output string. |
| `command` | `command.h`, `command.cpp` | Checks a parsed value is an array of bulk strings, runs `PING` and `ECHO`. |
| `server` | `server.h`, `server.cpp` | `handle_client`: the read, parse, reply loop for one connection. |

## Request flow

1. `read_some` reads up to 4096 bytes from the client socket.
2. The bytes are appended to that connection's `Buffer`.
3. `parse_command(buffer.view())` runs in a loop.
4. On `Complete`, the command runs, its reply is appended to one output string, and the parsed bytes are consumed.
5. When the loop stops, the whole output string is sent with one `write_all`.

Sending one write per read, not one per command, is what makes pipelining cheap. A client that sends 100 commands in
one packet gets 100 replies in one packet.

## The parser

`parse_command` is a pure function of its input: no I/O, no state. It returns one of three statuses.

| Status | Meaning | What `handle_client` does |
| --- | --- | --- |
| `Complete` | One whole value parsed. `consumed` is the number of bytes it used. | Run it, `consume(consumed)`, parse again. |
| `Incomplete` | The bytes so far are a valid prefix. More are needed. Nothing is consumed. | Stop parsing and wait for the next read. |
| `Error` | The bytes can never become valid RESP. | Reply `-ERR Protocol error` and close the connection. |

The parser handles all five RESP2 types and nests arrays by recursion (`parse_value` calls `parse_array`, which calls
`parse_value` for each element). A request must be an array of bulk strings, which `parse_command_args` checks.

### Why `Incomplete` and not blocking

TCP is a byte stream. One `read` can hold half a command, exactly one, or several. If the parser waited inside itself
for the rest, a single slow client would freeze a server that handles one client at a time. Returning `Incomplete`
keeps the parser easy to test (cut a valid command at every byte and check each prefix) and lets Phase 2 reuse it
unchanged with many clients, because the leftover bytes simply stay in that client's `Buffer`.

### Limits

- A bulk string is at most 512 MB and an array at most 1,000,000 elements.
- A length line longer than 64 bytes without a CRLF is an `Error`, so a client cannot keep us waiting forever.

## Design decisions

- **`Buffer` is a string plus a read offset.** `consume` just moves the offset. The string is cleared when everything
  was read, and compacted once at least 4 KB, or half of the data, is already consumed. This avoids shifting bytes on
  every command.
- **Errors close the connection.** After a protocol error the position of the next command is unknown, so the server
  sends the error and hangs up.
- **`MSG_NOSIGNAL` and `SIGPIPE` ignored.** Writing to a client that disconnected returns an error instead of killing
  the whole server.
- **`parse_command` returns a `RespValue` tree.** It is more general than "array of strings", which will help when
  we write replies and test clients later.

## Tests

`ctest --preset asan` runs everything under AddressSanitizer and UBSan.

| File | What it covers |
| --- | --- |
| `fd_test.cpp` | Destructor closes, move transfers ownership, move assignment closes the old fd, `release` does not close. |
| `buffer_test.cpp` | Append, partial consume, consume-all reset, append after consume, compaction keeps data. |
| `resp_parser_test.cpp` | Split at every byte, pipelining, trailing bytes, binary-safe bulk strings, empty input, malformed input. |
| `reply_test.cpp` | Exact bytes for every `write_*` function. |
| `command_test.cpp` | `PING`, `ECHO`, case-insensitivity, argument errors, unknown command, argument extraction. |

## Manual checks

```
./build/asan/redis-server
redis-cli -p 6380 PING                           # PONG
redis-cli -p 6380 ECHO "hello world"             # "hello world"
redis-cli -p 6380 FOO                            # (error) ERR unknown command 'FOO'
printf '*1\r\n$4\r\nPING\r\n*2\r\n$4\r\nECHO\r\n$2\r\nhi\r\n' | nc -q1 localhost 6380   # two replies
printf '*2\r\n$4\r\nEC' | nc -q1 localhost 6380                                            # server stays alive
```

## Known gaps (on purpose)

- One client at a time. A second client waits in the listen queue. Phase 2 fixes this with an event loop.
- No inline commands (`PING\r\n` typed into `nc`).
- `*0` (an empty command) is treated as a protocol error. Real Redis ignores it.
- Parsing is recursive with no depth limit, so a deeply nested message can use a lot of stack. Not hardened for
  production.

## Appendix: study notes from the source files

These explanations were written as comments in the `.cpp` files. They moved here unchanged so the source stays
clean. The notes inside the header files stayed where they were.

### Buffer (`buffer.cpp`)

~~~text
Now, we have to turn the bytes received from a TCP connection into redis commands
TCP guarentees ordered stream of bytes, but isn't responsible for message boundaries

Now since the messages come in multiple reads, we need to store the previous bytes somewhere
Thats where Buffer comes in
~~~

### Sockets (`net.cpp`)

~~~text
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
~~~

### RESP types (`resp.cpp`)

~~~text
RESP = Resis serialization protocol
It is the protocol redis uses to communicate between clients and servers
"SET 101:username Sudhanshu" in RESP is:
*3\r\n
$3\r\n
SET\r\n
$12\r\n
101:username\r\n
$9\r\n
Sudhanshu\r\n

RESP2 has 5 fundamental types
1. + Simple string
+OK\r\n

2. - Error
-ERR unknown command\r\n

3. : Integer
:1000\r\n

4. $ Bulk string
$5\r\nHello\r\n

5. * Array
*2\r\n$3\r\nGET\r\n$3\r\nkey\r\n

\r = carriage return (CR)
\n = line feed (LF)
~~~

### Integer parsing (`resp.cpp`)

~~~text
 
stoll has drawbacks, throws itself and can parse "123abc" to 123

errc{} means success
errc::invalid_argument means no valid integer was found
errc::result_out_of_range means the number is out of destination range (int64_t in our case)

ptr is the pointer where parsing stops
~~~
