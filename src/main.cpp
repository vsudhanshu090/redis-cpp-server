#include <iostream>
#include "kvcore/server.h"
#include "kvcore/net.h"

#include <csignal>

using namespace std;

int main() {
    signal(SIGPIPE, SIG_IGN);
    try {
        kv::Fd listener = kv::create_listener(6380);
        cout<<"Listening on 127.0.0.1:6380"<<endl;
        while(true) {
            kv::Fd client = kv::accept_client(listener);
            if (!client.valid())
                continue;
            kv::handle_client(client);
        }
    } 
    catch(const exception& e) {
        cerr<<e.what()<<endl;
        return 1;
    }
}