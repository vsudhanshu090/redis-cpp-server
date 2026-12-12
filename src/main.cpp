#include <iostream>
#include "kvcore/server.h"
#include "kvcore/net.h"

using namespace std;

int main() {
    try {
        kv::Fd listener = kv::create_listener(6380);
        cout<<"Listening on 127.0.0.1:6380";
        while(true) {
            kv::Fd client = kv::accept_client(listener);
            if (!client.valid())
                continue;
        }
    } 
    catch(const exception& e) {
        cerr<<e.what();
        return 1;
    }
}