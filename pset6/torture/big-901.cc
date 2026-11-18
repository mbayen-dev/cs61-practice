// Test: `ftxrocket` on a database larger than the IO61 cache
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("bigaccounts.fdb", 20000);
    t.run("ftxrocket -J2 -n 2000 bigaccounts.fdb new.fdb");
    t.check_accounts("bigaccounts.fdb", "new.fdb");
}
