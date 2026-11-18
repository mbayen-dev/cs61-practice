// Test: `ftxxfer` with 16 threads and only 4 accounts
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("accounts.fdb", 4);
    t.run("ftxxfer -j 16 -n 500 accounts.fdb new.fdb");
    t.check_accounts("accounts.fdb", "new.fdb");
}
