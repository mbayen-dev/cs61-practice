// Test: `ftxblockchain` writes a correct ledger with 16 threads
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("accounts.fdb", 512);
    t.run("ftxblockchain -j 16 -n 500 accounts.fdb new.fdb ledger.fdb");
    t.check_accounts("accounts.fdb", "new.fdb", "ledger.fdb");
    assert(t.file_contents("ledger.fdb").size() == 16 * 500 * 32);
}
