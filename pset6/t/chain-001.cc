// Test: `ftxblockchain` writes a correct ledger with 4 threads
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("accounts.fdb", 512);
    t.run("ftxblockchain -n 2000 accounts.fdb new.fdb ledger.fdb");
    t.check_accounts("accounts.fdb", "new.fdb", "ledger.fdb");
    // Each transfer writes two 16-byte ledger lines
    assert(t.file_contents("ledger.fdb").size() == 4 * 2000 * 32);
}
