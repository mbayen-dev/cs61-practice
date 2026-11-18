// Test: 16 threads read a ledger with `io61_read`
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("accounts.fdb", 512);
    t.run("ftxblockchain -n 2000 accounts.fdb new.fdb ledger.fdb"
          " && ftxaudit -j 16 ledger.fdb");
    t.check_accounts("accounts.fdb", "new.fdb", "ledger.fdb");
    assert(t.stderr().find("16000 records") != std::string::npos);
}
