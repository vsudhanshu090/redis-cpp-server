#include "kvcore/server.h"
#include "kvcore/buffer.h"
#include "kvcore/net.h"
#include "kvcore/resp.h"
#include "kvcore/reply.h"
#include "kvcore/command.h"

#include <array>

namespace kv {
    
void handle_client(const Fd& client) {
    Buffer buffer;
    array<char, 4096> temp{};

    while(true) {
        // read from client
        ssize_t n = read_some(client, temp.data(), temp.size());

        if (n == 0)   // client disconnected
            break;
        if (n < 0)    // error
            break;

        // append received bytes
        buffer.append(temp.data(), static_cast<size_t>(n));

        // collect responses for this read
        string output;

        // parse all complete RESP values
        while (!buffer.empty()) {
            ParseResult result = parse_command(buffer.view());
            if (result.status == ParseStatus::Incomplete)
                break;
            if (result.status == ParseStatus::Error) {
                write_error(output, "ERROR Protocol error");
                write_all(client, output);
                break;
            }

            vector<string> args;
            string error;

            if (!parse_command_args(result.value, args, error)) {
                write_error(output, "ERROR Protocol error: " + error);
                write_all(client, output);
                break;
            }

            dispatch_command(args, output);
            buffer.consume(result.consumed);
        }

        // send all responses together
        if (!output.empty()) {
            if (!write_all(client, output))
                break;
        }
    }
}

}

