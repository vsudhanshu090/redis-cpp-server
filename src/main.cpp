#include <iostream>
#include "kvcore/server/server.h"
#include "kvcore/net/net.h"

#include <csignal>

using namespace std;

int main() {
    signal(SIGPIPE, SIG_IGN);
    try {
        kv::Server server(6380);
        cout<<"Listening on 127.0.0.1:6380"<<endl;
        server.run();
    } 
    catch(const exception& e) {
        cerr<<e.what()<<endl;
        return 1;
    }
}