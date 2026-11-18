// Test: `ftxblockchain` on a database larger than the IO61 cache
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("bigaccounts.fdb", 20000);
    t.run("ftxblockchain -n 1000 bigaccounts.fdb new.fdb ledger.fdb");
    t.check_accounts("bigaccounts.fdb", "new.fdb", "ledger.fdb");
    assert(t.file_contents("ledger.fdb").size() == 4 * 1000 * 32);
}
