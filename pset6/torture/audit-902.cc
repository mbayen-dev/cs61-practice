// Test: 8 threads read a large ledger with `io61_read`
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    // A 2 MiB ledger of transfers between pairs of accounts
    std::string ledger;
    char buf[40];
    for (int i = 0; i != 65536; ++i) {
        snprintf(buf, sizeof(buf), "%-7s %+7d\n%-7s %+7d\n",
                 "Alice", -(i % 1000), "Bob", i % 1000);
        ledger += buf;
    }
    t.write_file("ledger.fdb", ledger);
    t.run("ftxaudit -j 8 ledger.fdb");
    assert(t.stderr().find("131072 records") != std::string::npos);
}
