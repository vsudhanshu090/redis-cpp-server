#include "kvcore/storage/hash_map.h"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <string>
#include <unordered_map>

template <typename Map>
void measure(const string& name, int key_count) {
    Map table;
    double best_ms = 1e18;
    double worst_ms = 0;
    double total_ms = 0;

    for (int i=0;i<key_count;i++) {
        string key = "key:" + to_string(i);
        string value = "value" + to_string(i);

        auto start = chrono::steady_clock::now();
        table.insert_or_assign(key, value);
        auto end = chrono::steady_clock::now();

        double ms = chrono::duration<double, milli>(end - start).count();
        total_ms += ms;
        best_ms = min(best_ms, ms);
        worst_ms = max(worst_ms, ms);
    }

    cout << "--- " << name << " Performance ---\n";
    cout << "Slowest: " << worst_ms << " ms\n";
    cout << "Best: " << best_ms * 1e6 << " ns\n";
    cout << "Average: " << total_ms * 1e6 / key_count << " ns\n";
}

// Each table gets its own run (not together), because memory freed by one would slow down the other
int main(int argc, char* argv[]) {
    const int key_count = 10'000'000;
    if (argc == 2 && string(argv[1]) == "std")
        measure<unordered_map<string, string>>("unordered_map", key_count);
    else
        measure<kv::HashMap<string,string>>("our HashMap", key_count);
}