// Test: `ftxxfer` with 8 threads and only 2 accounts
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("accounts.fdb", 2);
    t.run("ftxxfer -j 8 -n 1000 accounts.fdb new.fdb");
    t.check_accounts("accounts.fdb", "new.fdb");
}
