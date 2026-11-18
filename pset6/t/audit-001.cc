// Test: Threads can read records from a shared file with `io61_read`
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("accounts.fdb", 512);
    t.run("ftxblockchain -j 1 -n 5000 accounts.fdb new.fdb ledger.fdb"
          " && ftxaudit -j 4 ledger.fdb");
    assert(t.stderr().find("10000 records") != std::string::npos);
}
