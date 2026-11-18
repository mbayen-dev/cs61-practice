// Test: `ftxxfer` works with a single thread
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("accounts.fdb", 512);
    t.run("ftxxfer -j 1 -n 5000 accounts.fdb new.fdb");
    t.check_accounts("accounts.fdb", "new.fdb");
}
