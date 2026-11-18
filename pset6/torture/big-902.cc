// Test: `ftxxfer` with 8 threads on a database of 100000 accounts
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("hugeaccounts.fdb", 100000);
    t.run("ftxxfer -j 8 -n 1000 hugeaccounts.fdb new.fdb");
    t.check_accounts("hugeaccounts.fdb", "new.fdb");
}
