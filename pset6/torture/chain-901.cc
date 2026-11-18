// Test: Threads can write a ledger one byte at a time with `io61_writec`
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("accounts.fdb", 512);
    // `-W` writes each ledger record with 32 `io61_writec` calls, so
    // records from different threads interleave, but no bytes may be lost
    t.run("ftxblockchain -W -n 1000 accounts.fdb new.fdb ledger.fdb");
    t.check_accounts("accounts.fdb", "new.fdb");
    assert(t.file_contents("ledger.fdb").size() == 4 * 1000 * 32);
}
